// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI

#pragma once

#include "ocudu/adt/byte_buffer.h"
#include "ocudu/f1ap/f1ap_message.h"
#include "ocudu/f1ap/f1ap_message_notifier.h"
#include "ocudu/f1ap/gateways/f1c_connection_client.h"
#include "ocudu/gtpu/gtpu_gateway.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

namespace ocudu {

/// Thread-safe, non-blocking FIFO queue that holds items for `delay_us` microseconds
/// before invoking `deliver_fn` on a dedicated background worker thread.
template <typename T>
class isl_delay_queue
{
  struct delayed_item {
    std::chrono::steady_clock::time_point release_time;
    T                                     payload;
  };

public:
  using deliver_cb_t = std::function<void(T)>;

  isl_delay_queue(uint32_t delay_us_, deliver_cb_t deliver_fn_) :
    delay(std::chrono::microseconds(delay_us_)), deliver_fn(std::move(deliver_fn_))
  {
    worker = std::thread([this]() { run(); });
  }

  ~isl_delay_queue() { stop(); }

  isl_delay_queue(const isl_delay_queue&)            = delete;
  isl_delay_queue& operator=(const isl_delay_queue&) = delete;

  void push(T item)
  {
    auto release = std::chrono::steady_clock::now() + delay;
    {
      std::lock_guard<std::mutex> lock(mtx);
      if (stopped) {
        return;
      }
      bool was_empty = queue.empty();
      queue.push_back(delayed_item{release, std::move(item)});
      if (was_empty) {
        cv.notify_one();
      }
    }
  }

  void stop()
  {
    {
      std::lock_guard<std::mutex> lock(mtx);
      if (stopped) {
        return;
      }
      stopped = true;
      queue.clear();
      cv.notify_all();
    }
    if (worker.joinable()) {
      worker.join();
    }
  }

private:
  void run()
  {
    while (true) {
      std::unique_lock<std::mutex> lock(mtx);
      cv.wait(lock, [this]() { return stopped || !queue.empty(); });
      if (stopped) {
        return;
      }

      auto target = queue.front().release_time;
      if (cv.wait_until(lock, target, [this]() { return stopped; })) {
        return;
      }

      if (queue.empty()) {
        continue;
      }
      T item = std::move(queue.front().payload);
      queue.pop_front();
      lock.unlock();

      deliver_fn(std::move(item));
    }
  }

  std::chrono::microseconds delay;
  deliver_cb_t              deliver_fn;
  std::mutex                mtx;
  std::condition_variable   cv;
  std::deque<delayed_item>  queue;
  bool                      stopped = false;
  std::thread               worker;
};

/// Wraps a gtpu_tnl_pdu_session to inject symmetric `delay_us` microseconds on both UL (TX) and DL (RX) F1-U packets.
class isl_delayed_gtpu_session final : public gtpu_tnl_pdu_session
{
  struct packet_item {
    byte_buffer      pdu;
    sockaddr_storage addr;
  };

public:
  isl_delayed_gtpu_session(gtpu_gateway&                                inner_gw,
                           network_gateway_data_notifier_with_src_addr& upper_notifier_,
                           uint32_t                                     delay_us) :
    upper_notifier(upper_notifier_),
    rx_queue(delay_us,
             [this](packet_item item) { upper_notifier.on_new_pdu(std::move(item.pdu), item.addr); }),
    tx_queue(delay_us,
             [this](packet_item item) {
               if (inner_session != nullptr) {
                 inner_session->handle_pdu(std::move(item.pdu), item.addr);
               }
             }),
    inner_session(inner_gw.create(*this))
  {
  }

  ~isl_delayed_gtpu_session() override { stop(); }

  bool valid() const { return inner_session != nullptr; }

  void handle_pdu(byte_buffer pdu, const sockaddr_storage& dest_addr) override
  {
    if (!stopped.load(std::memory_order_relaxed)) {
      tx_queue.push(packet_item{std::move(pdu), dest_addr});
    }
  }

  void on_new_pdu(byte_buffer pdu, const sockaddr_storage& src_addr) override
  {
    if (!stopped.load(std::memory_order_relaxed)) {
      rx_queue.push(packet_item{std::move(pdu), src_addr});
    }
  }

  bool get_bind_address(std::string& ip_address) const override
  {
    return inner_session != nullptr && inner_session->get_bind_address(ip_address);
  }

  std::optional<uint16_t> get_bind_port() const override
  {
    return inner_session != nullptr ? inner_session->get_bind_port() : std::nullopt;
  }

  void stop() override
  {
    if (stopped.exchange(true, std::memory_order_relaxed)) {
      return;
    }
    if (inner_session != nullptr) {
      inner_session->stop();
      inner_session.reset();
    }
    tx_queue.stop();
    rx_queue.stop();
  }

private:
  network_gateway_data_notifier_with_src_addr& upper_notifier;
  std::atomic<bool>                            stopped{false};
  isl_delay_queue<packet_item>                 rx_queue;
  isl_delay_queue<packet_item>                 tx_queue;
  std::unique_ptr<gtpu_tnl_pdu_session>        inner_session;
};

/// Decorator gtpu_gateway wrapping created F1-U sessions with `isl_delayed_gtpu_session`.
class isl_delayed_gtpu_gateway final : public gtpu_gateway
{
public:
  isl_delayed_gtpu_gateway(std::unique_ptr<gtpu_gateway> inner_gw_, uint32_t delay_us_) :
    inner_gw(std::move(inner_gw_)), delay_us(delay_us_)
  {
  }

  std::unique_ptr<gtpu_tnl_pdu_session> create(network_gateway_data_notifier_with_src_addr& data_notifier) override
  {
    if (inner_gw == nullptr) {
      return nullptr;
    }
    auto session = std::make_unique<isl_delayed_gtpu_session>(*inner_gw, data_notifier, delay_us);
    if (!session->valid()) {
      return nullptr;
    }
    return session;
  }

private:
  std::unique_ptr<gtpu_gateway> inner_gw;
  uint32_t                      delay_us;
};

/// Wraps an f1ap_message_notifier to delay every forwarded F1AP message by `delay_us` microseconds.
class isl_delayed_f1ap_notifier final : public f1ap_message_notifier
{
public:
  isl_delayed_f1ap_notifier(std::unique_ptr<f1ap_message_notifier> inner_, uint32_t delay_us) :
    inner(std::move(inner_)),
    queue(delay_us, [this](f1ap_message msg) {
      if (inner != nullptr) {
        inner->on_new_message(msg);
      }
    })
  {
  }

  ~isl_delayed_f1ap_notifier() override { queue.stop(); }

  void on_new_message(const f1ap_message& msg) override { queue.push(msg); }

private:
  std::unique_ptr<f1ap_message_notifier> inner;
  isl_delay_queue<f1ap_message>          queue;
};

/// Decorator f1c_connection_client enforcing symmetric `delay_us` microseconds on F1-C TX and RX paths.
class isl_delayed_f1c_client final : public odu::f1c_connection_client
{
public:
  isl_delayed_f1c_client(std::unique_ptr<odu::f1c_connection_client> inner_client_, uint32_t delay_us_) :
    inner_client(std::move(inner_client_)), delay_us(delay_us_)
  {
  }

  std::unique_ptr<f1ap_message_notifier>
  handle_du_connection_request(std::unique_ptr<f1ap_message_notifier> du_rx_pdu_notifier) override
  {
    if (inner_client == nullptr || du_rx_pdu_notifier == nullptr) {
      return nullptr;
    }
    auto delayed_rx = std::make_unique<isl_delayed_f1ap_notifier>(std::move(du_rx_pdu_notifier), delay_us);
    auto inner_tx   = inner_client->handle_du_connection_request(std::move(delayed_rx));
    if (inner_tx == nullptr) {
      return nullptr;
    }
    return std::make_unique<isl_delayed_f1ap_notifier>(std::move(inner_tx), delay_us);
  }

private:
  std::unique_ptr<odu::f1c_connection_client> inner_client;
  uint32_t                                    delay_us;
};

} // namespace ocudu
