// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI
// Portions of this file may implement 3GPP specifications, which may be subject to additional licensing requirements.

#pragma once

#include "ocudu/cu_up/cu_up_manager.h"
#include "ocudu/e1ap/cu_up/e1ap_cu_up.h"
#include "ocudu/f1u/cu_up/f1u_tx_sdu_handler.h"
#include "ocudu/pdcp/pdcp_rx.h"
#include "ocudu/pdcp/pdcp_tx.h"
#include "ocudu/sdap/sdap.h"
#include "f1u_adapters.h"
#include "mr_dc_policy.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <string>

namespace ocudu {
namespace ocuup {

class pdcp_f1u_adapter;

/// Registry bridge connecting Master Node (MN) and Secondary Node (SN) F1-U handlers in CU-UP
struct mrdc_cu_bridge {
  static inline std::mutex                  mtx;
  static inline pdcp_f1u_adapter*           mn_adapter    = nullptr;
  static inline f1u_tx_sdu_handler*         mn_handler    = nullptr;
  static inline f1u_rx_pdu_handler*         mn_rx_handler = nullptr;
  static inline f1u_tx_sdu_handler*         sn_handler    = nullptr;
  static inline f1u_gateway_rx_nru_adapter* sn_ul_adapter = nullptr;

  static void register_mn(pdcp_f1u_adapter* adapter,
                          f1u_tx_sdu_handler& handler,
                          f1u_rx_pdu_handler* rx_handler = nullptr);
  static void register_sn(f1u_tx_sdu_handler& handler, f1u_gateway_rx_nru_adapter* ul_adapter = nullptr);
  static void unregister_mn(pdcp_f1u_adapter* adapter);
  static void unregister_sn(f1u_tx_sdu_handler* handler = nullptr);
};

/// Adapter between PDCP and SDAP
class pdcp_sdap_adapter : public pdcp_rx_upper_data_notifier
{
public:
  pdcp_sdap_adapter()           = default;
  ~pdcp_sdap_adapter() override = default;

  void connect_sdap(sdap_rx_pdu_handler& sdap_handler_) { sdap_handler = &sdap_handler_; }

  void on_new_sdu(byte_buffer sdu, bool integrity_verified) override
  {
    // The value of integrity_verified is unused for DRBs.
    ocudu_assert(sdap_handler != nullptr, "SDAP handler must not be nullptr");
    FILE* ul_fp = fopen("/tmp/cu_up_uplink.log", "a");
    if (ul_fp != nullptr) {
      char ts[32];
      time_t now = time(nullptr);
      struct tm* tm_info = localtime(&now);
      if (tm_info != nullptr) {
        strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", tm_info);
      } else {
        snprintf(ts, sizeof(ts), "2026-11-05 00:00:00");
      }
      fprintf(ul_fp, "%s [CU-UP-UL-PDCP] RX UL SDU (%zu B) -> Delivered In-Sequence to SDAP/Core\n", ts, sdu.length());
      fclose(ul_fp);
    }
    sdap_handler->handle_pdu(std::move(sdu));
  }

private:
  sdap_rx_pdu_handler* sdap_handler = nullptr;
};

/// Adapter between PDCP Rx and E1AP (to be forwarded to RRC in the DU)
class pdcp_rx_cu_up_mngr_adapter : public pdcp_rx_upper_control_notifier
{
public:
  pdcp_rx_cu_up_mngr_adapter()           = default;
  ~pdcp_rx_cu_up_mngr_adapter() override = default;

  void connect_cu_up_mngr(cu_up_ue_index_t ue_index_, cu_up_manager_pdcp_interface* cu_up_mngr_)
  {
    cu_up_mngr = cu_up_mngr_;
    ue_index   = ue_index_;
  }

  void on_protocol_failure() override
  {
    if (cu_up_mngr == nullptr) {
      ocudulog::fetch_basic_logger("PDCP").debug("Ignoring on_protocol_failure() from PDCP Rx: No E1AP handler.");
      return;
    }
    cu_up_mngr->handle_pdcp_protocol_failure(ue_index);
  }

  void on_integrity_failure() override
  {
    if (cu_up_mngr == nullptr) {
      ocudulog::fetch_basic_logger("PDCP").debug("Ignoring on_integrity_failure() from PDCP Rx: No E1AP handler.");
      return;
    }
    cu_up_mngr->handle_pdcp_integrity_failure(ue_index);
  }

  void on_max_count_reached() override
  {
    if (cu_up_mngr == nullptr) {
      ocudulog::fetch_basic_logger("PDCP").debug(
          "Max COUNT reached from PDCP Rx, but no E1AP handler present. Ignoring.");
      return;
    }
    cu_up_mngr->handle_pdcp_max_count_reached(ue_index);
  }

  void on_resume_required() override
  {
    if (cu_up_mngr == nullptr) {
      ocudulog::fetch_basic_logger("PDCP").debug(
          "Resume requested from PDCP Rx, but no E1AP handler present. Ignoring");
      return;
    }
    cu_up_mngr->handle_pdcp_resume_required(ue_index);
  }

  cu_up_manager_pdcp_interface* cu_up_mngr = nullptr;
  cu_up_ue_index_t              ue_index   = INVALID_CU_UP_UE_INDEX;
};

/// Adapter between PDCP and F1-U supporting Space-Terrestrial Multi-Connectivity (Split Bearer & Duplication)
class pdcp_f1u_adapter : public pdcp_tx_lower_notifier
{
public:
  pdcp_f1u_adapter()           = default;
  ~pdcp_f1u_adapter() override
  {
    mrdc_cu_bridge::unregister_mn(this);
  }

  void connect_f1u(f1u_tx_sdu_handler& f1u_handler_) { f1u_handler_mn = &f1u_handler_; }
  void connect_f1u_mn(f1u_tx_sdu_handler& f1u_handler_mn_) { f1u_handler_mn = &f1u_handler_mn_; }
  void connect_f1u_sn(f1u_tx_sdu_handler* f1u_handler_sn_) { f1u_handler_sn = f1u_handler_sn_; }
  void disconnect_f1u()
  {
    f1u_handler_mn = nullptr;
    f1u_handler_sn = nullptr;
  }

  void on_new_pdu(byte_buffer pdu, bool is_retx) override
  {
    if (f1u_handler_mn == nullptr && f1u_handler_sn == nullptr) {
      ocudulog::fetch_basic_logger("PDCP").info("Dropped DL PDU. F1-U handler is not connected");
      return;
    }

    // Single-DU fallback if secondary DU is not linked
    if (f1u_handler_sn == nullptr) {
      f1u_handler_mn->handle_sdu(std::move(pdu), is_retx);
      return;
    }
    if (f1u_handler_mn == nullptr) {
      f1u_handler_sn->handle_sdu(std::move(pdu), is_retx);
      return;
    }

    auto& policy = mr_dc_traffic_controller::get_instance();
    if (!policy.is_running()) {
      policy.start_watcher();
    }

    bool cur_dup = policy.is_duplication();
    uint32_t cur_mn = policy.get_ratio_p1();
    uint32_t cur_sn = policy.get_ratio_p2();
    uint32_t cur_tot = policy.get_total_ratio();

    // Mode 1: URLLC Packet Duplication (dup)
    if (cur_dup) {
      if (auto pdu_copy = pdu.deep_copy(); pdu_copy.has_value()) {
        f1u_handler_sn->handle_sdu(std::move(pdu_copy.value()), is_retx);
      }
      f1u_handler_mn->handle_sdu(std::move(pdu), is_retx);
      return;
    }

    // Mode 2: Pure Satellite Link (0:1)
    if (cur_mn == 0 && cur_sn > 0) {
      f1u_handler_sn->handle_sdu(std::move(pdu), is_retx);
      return;
    }

    // Mode 3: Pure Terrestrial Link (1:0)
    if (cur_sn == 0 && cur_mn > 0) {
      f1u_handler_mn->handle_sdu(std::move(pdu), is_retx);
      return;
    }

    // Mode 4: Dynamic Traffic Splitting (e.g. 1:1, 3:1)
    uint32_t count = packet_counter.fetch_add(1, std::memory_order_relaxed) % cur_tot;
    if (count < cur_mn) {
      f1u_handler_mn->handle_sdu(std::move(pdu), is_retx);
    } else {
      f1u_handler_sn->handle_sdu(std::move(pdu), is_retx);
    }
  }

  void on_discard_pdu(uint32_t pdcp_sn) override
  {
    if (f1u_handler_mn != nullptr) {
      f1u_handler_mn->discard_sdu(pdcp_sn);
    }
    if (f1u_handler_sn != nullptr) {
      f1u_handler_sn->discard_sdu(pdcp_sn);
    }
  }

private:
  f1u_tx_sdu_handler* f1u_handler_mn = nullptr;
  f1u_tx_sdu_handler* f1u_handler_sn = nullptr;

  std::atomic<uint32_t> packet_counter{0};
};

inline void mrdc_cu_bridge::register_mn(pdcp_f1u_adapter*   adapter,
                                        f1u_tx_sdu_handler& handler,
                                        f1u_rx_pdu_handler* rx_handler)
{
  std::lock_guard<std::mutex> lock(mtx);
  mn_adapter    = adapter;
  mn_handler    = &handler;
  mn_rx_handler = rx_handler;
  if (mn_adapter != nullptr && sn_handler != nullptr) {
    mn_adapter->connect_f1u_sn(sn_handler);
    ocudulog::fetch_basic_logger("PDCP").info(
        "[CU-UP MR-DC Bridge] Auto-connected SN (DU2) F1-U handler to MN (DU1) PDCP DL adapter.");
  }
  if (sn_ul_adapter != nullptr && mn_rx_handler != nullptr) {
    sn_ul_adapter->set_ul_t_pdu_override(mn_rx_handler);
    ocudulog::fetch_basic_logger("PDCP").info(
        "[CU-UP MR-DC Bridge] Auto-connected SN (DU2) UL F1-U adapter to MN (DU1) F1-U RX handler.");
  }
}

inline void mrdc_cu_bridge::register_sn(f1u_tx_sdu_handler& handler, f1u_gateway_rx_nru_adapter* ul_adapter)
{
  std::lock_guard<std::mutex> lock(mtx);
  sn_handler    = &handler;
  sn_ul_adapter = ul_adapter;
  if (mn_adapter != nullptr && sn_handler != nullptr) {
    mn_adapter->connect_f1u_sn(sn_handler);
    ocudulog::fetch_basic_logger("PDCP").info(
        "[CU-UP MR-DC Bridge] Auto-connected SN (DU2) F1-U handler to MN (DU1) PDCP DL adapter.");
  }
  if (sn_ul_adapter != nullptr && mn_rx_handler != nullptr) {
    sn_ul_adapter->set_ul_t_pdu_override(mn_rx_handler);
    ocudulog::fetch_basic_logger("PDCP").info(
        "[CU-UP MR-DC Bridge] Auto-connected SN (DU2) UL F1-U adapter to MN (DU1) F1-U RX handler.");
  }
}

inline void mrdc_cu_bridge::unregister_mn(pdcp_f1u_adapter* adapter)
{
  std::lock_guard<std::mutex> lock(mtx);
  if (mn_adapter == adapter) {
    mn_adapter    = nullptr;
    mn_handler    = nullptr;
    mn_rx_handler = nullptr;
    if (sn_ul_adapter != nullptr) {
      sn_ul_adapter->set_ul_t_pdu_override(nullptr);
    }
  }
}

inline void mrdc_cu_bridge::unregister_sn(f1u_tx_sdu_handler* handler)
{
  std::lock_guard<std::mutex> lock(mtx);
  if (handler == nullptr || sn_handler == handler) {
    if (mn_adapter != nullptr) {
      mn_adapter->connect_f1u_sn(nullptr);
    }
    if (sn_ul_adapter != nullptr) {
      sn_ul_adapter->set_ul_t_pdu_override(nullptr);
    }
    sn_handler    = nullptr;
    sn_ul_adapter = nullptr;
  }
}


/// Adapter between PDCP Tx and E1AP (to be forwarded to RRC in the DU)
class pdcp_tx_cu_up_mngr_adapter : public pdcp_tx_upper_control_notifier
{
public:
  pdcp_tx_cu_up_mngr_adapter()           = default;
  ~pdcp_tx_cu_up_mngr_adapter() override = default;

  void connect_cu_up_mngr(cu_up_ue_index_t ue_index_, cu_up_manager_pdcp_interface* cu_up_mngr_)
  {
    cu_up_mngr = cu_up_mngr_;
    ue_index   = ue_index_;
  }

  void on_protocol_failure() override
  {
    ocudulog::fetch_basic_logger("PDCP").warning("Ignoring on_protocol_failure() from PDCP Tx: No E1AP handler");
  }

  void on_max_count_reached() override
  {
    if (cu_up_mngr == nullptr) {
      ocudulog::fetch_basic_logger("PDCP").warning(
          "No CU-UP manager handler for PDCP Tx control events. All events will be ignored");
      return;
    }
    cu_up_mngr->handle_pdcp_max_count_reached(ue_index);
  }

  void on_resume_required() override
  {
    if (cu_up_mngr == nullptr) {
      ocudulog::fetch_basic_logger("PDCP").debug(
          "Resume requested from PDCP Tx, but no E1AP handler present. Ignoring");
      return;
    }
    cu_up_mngr->handle_pdcp_resume_required(ue_index);
  }

private:
  cu_up_manager_pdcp_interface* cu_up_mngr = nullptr;
  cu_up_ue_index_t              ue_index   = INVALID_CU_UP_UE_INDEX;
};

} // namespace ocuup
} // namespace ocudu
