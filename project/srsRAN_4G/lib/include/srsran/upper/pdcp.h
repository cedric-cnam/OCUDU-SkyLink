/**
 * Copyright 2013-2023 Software Radio Systems Limited
 *
 * This file is part of srsRAN.
 *
 * srsRAN is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as
 * published by the Free Software Foundation, either version 3 of
 * the License, or (at your option) any later version.
 *
 * srsRAN is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Affero General Public License for more details.
 *
 * A copy of the GNU Affero General Public License can be found in
 * the LICENSE file in the top-level directory of this distribution
 * and at http://www.gnu.org/licenses/.
 *
 */

#ifndef SRSRAN_PDCP_H
#define SRSRAN_PDCP_H

#include "srsran/common/common.h"
#include "srsran/common/task_scheduler.h"
#include "srsran/interfaces/ue_pdcp_interfaces.h"
#include "srsran/upper/pdcp_entity_lte.h"
#include "srsran/interfaces/ue_rlc_interfaces.h"
#include <set>
#include <thread>
#include <atomic>
#include <ctime>
#include <cstdio>
#include <array>
#include <mutex>
#include "srsran/upper/mr_dc_policy.h"

namespace srsran {

class rlc_split_bridge : public srsue::rlc_interface_pdcp
{
  mr_dc_traffic_controller policy_controller{mr_dc_direction_t::UPLINK};
  std::array<std::atomic<uint32_t>, 32> drb_packet_counters{};

public:
  srsue::rlc_interface_pdcp* mn_rlc = nullptr;
  srsue::rlc_interface_pdcp* sn_rlc = nullptr;

  void start_mr_dc_policy(const std::string& imei, const std::string& path = "")
  {
    policy_controller.start_watcher(imei, path);
  }

  void stop_mr_dc_policy()
  {
    policy_controller.stop_watcher();
  }

  void log_uplink_event(const char* event_msg, bool force = false)
  {
    static std::atomic<uint32_t> log_counter{0};
    uint32_t cnt = log_counter.fetch_add(1, std::memory_order_relaxed);
    // Throttle disk I/O: log the first 10 packets, and then 1 out of every 50 packets unless force is true
    if (!force && cnt >= 10 && (cnt % 50 != 0)) {
      return;
    }

    FILE* ul_fp = fopen("/tmp/ue_uplink_pdcp.log", "a");
    if (ul_fp) {
      char ts[32];
      time_t now = time(nullptr);
      struct tm* tm_info = localtime(&now);
      if (tm_info) {
        strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", tm_info);
      } else {
        snprintf(ts, sizeof(ts), "2026-11-09 00:00:00");
      }
      fprintf(ul_fp, "%s [UE-UL-PDCP] %s\n", ts, event_msg);
      fclose(ul_fp);
    }
    printf("[UE-UL-PDCP] %s\n", event_msg);
    fflush(stdout);
  }

  void write_sdu(uint32_t lcid, srsran::unique_byte_buffer_t sdu) override
  {
    if (lcid < 3) {
      if (mn_rlc) {
        mn_rlc->write_sdu(lcid, std::move(sdu));
      }
      return;
    }

    if (!policy_controller.is_running()) {
      policy_controller.start_watcher("");
    }

    uint32_t sdu_len = sdu ? sdu->N_bytes : 0;
    uint32_t drb_idx = (lcid < 32) ? lcid : 3;
    uint32_t p = drb_packet_counters[drb_idx].fetch_add(1, std::memory_order_relaxed);

    bool cur_dup = policy_controller.is_duplication();
    uint32_t cur_mn = policy_controller.get_ratio_p1();
    uint32_t cur_sn = policy_controller.get_ratio_p2();
    uint32_t cur_tot = policy_controller.get_total_ratio();

    bool mn_full = mn_rlc ? mn_rlc->sdu_queue_is_full(lcid) : true;
    bool sn_full = sn_rlc ? sn_rlc->sdu_queue_is_full(lcid) : true;

    // Policy / Hot-Switch Case 1: Secondary DU Mode (0:1 Secondary SN)
    if (!cur_dup && cur_mn == 0 && cur_sn > 0) {
      char msg[128];
      snprintf(msg, sizeof(msg), "TX SDU #%u (%u B) -> DU2 (Secondary SN) [0:1] (LCID %u)", p, sdu_len, lcid);
      log_uplink_event(msg);
      if (sn_rlc && !sn_full) {
        sn_rlc->write_sdu(lcid, std::move(sdu));
      } else if (mn_rlc && !mn_full) {
        mn_rlc->write_sdu(lcid, std::move(sdu));
      }
      return;
    }

    // Policy / Hot-Switch Case 2: Primary DU Mode (1:0 Primary MN)
    if (!cur_dup && cur_sn == 0 && cur_mn > 0) {
      char msg[128];
      snprintf(msg, sizeof(msg), "TX SDU #%u (%u B) -> DU1 (Primary MN) [1:0] (LCID %u)", p, sdu_len, lcid);
      log_uplink_event(msg);
      if (mn_rlc && !mn_full) {
        mn_rlc->write_sdu(lcid, std::move(sdu));
      } else if (sn_rlc && !sn_full) {
        sn_rlc->write_sdu(lcid, std::move(sdu));
      }
      return;
    }

    // Case 3A: Packet Duplication Mode (3GPP Rel-15/16 URLLC)
    // Send identical copy of SDU to both MN and SN simultaneously
    if (cur_dup) {
      char msg[128];
      snprintf(msg, sizeof(msg), "TX SDU #%u (%u B) -> DUPLICATED to DU1 (MN) + DU2 (SN) [URLLC dual leg]", p, sdu_len);
      log_uplink_event(msg);
      if (sn_rlc && !sn_full) {
        srsran::unique_byte_buffer_t sdu_copy = srsran::make_byte_buffer();
        if (sdu_copy && sdu) {
          *sdu_copy = *sdu;
          sn_rlc->write_sdu(lcid, std::move(sdu_copy));
        }
      }
      if (mn_rlc && !mn_full) {
        mn_rlc->write_sdu(lcid, std::move(sdu));
      } else if (sn_rlc && !sn_full) {
        sn_rlc->write_sdu(lcid, std::move(sdu));
      }
      return;
    }

    // Case 3B: Traffic Splitting Mode (Split Bearer, e.g. 1:1 alternating)
    // Alternate packets according to configured ratio
    uint32_t count = p % cur_tot;
    bool route_to_mn = (count < cur_mn);
    char msg[128];
    if (route_to_mn) {
      snprintf(msg, sizeof(msg), "TX SDU #%u (%u B) -> SPLIT leg DU1 (Primary MN) (LCID %u, leg index %u/%u)", p, sdu_len, lcid, count + 1, cur_tot);
      log_uplink_event(msg);
      if (mn_rlc && !mn_full) {
        mn_rlc->write_sdu(lcid, std::move(sdu));
      } else if (sn_rlc && !sn_full) {
        sn_rlc->write_sdu(lcid, std::move(sdu));
      }
    } else {
      snprintf(msg, sizeof(msg), "TX SDU #%u (%u B) -> SPLIT leg DU2 (Secondary SN) (LCID %u, leg index %u/%u)", p, sdu_len, lcid, count + 1, cur_tot);
      log_uplink_event(msg);
      if (sn_rlc && !sn_full) {
        sn_rlc->write_sdu(lcid, std::move(sdu));
      } else if (mn_rlc && !mn_full) {
        mn_rlc->write_sdu(lcid, std::move(sdu));
      }
    }
  }

  void discard_sdu(uint32_t lcid, uint32_t discard_sn) override
  {
    if (sn_rlc) sn_rlc->discard_sdu(lcid, discard_sn);
    if (mn_rlc) mn_rlc->discard_sdu(lcid, discard_sn);
  }

  bool rb_is_um(uint32_t lcid) override
  {
    return mn_rlc ? mn_rlc->rb_is_um(lcid) : false;
  }

  bool sdu_queue_is_full(uint32_t lcid) override
  {
    return mn_rlc ? mn_rlc->sdu_queue_is_full(lcid) : false;
  }

  bool is_suspended(const uint32_t lcid) override
  {
    return mn_rlc ? mn_rlc->is_suspended(lcid) : false;
  }
};

class pdcp : public srsue::pdcp_interface_rlc, public srsue::pdcp_interface_rrc
{
public:
  pdcp(srsran::task_sched_handle task_sched_, const char* logname);
  virtual ~pdcp();
  void init(srsue::rlc_interface_pdcp* rlc_, srsue::rrc_interface_pdcp* rrc_, srsue::gw_interface_pdcp* gw_);
  void stop();
  void set_xn_role(const std::string& role);
  void set_rlc_sn(srsue::rlc_interface_pdcp* rlc_sn_) { rlc_sn = rlc_sn_; split_bridge.sn_rlc = rlc_sn_; }
  void start_mr_dc_policy(const std::string& imei, const std::string& path = "") { split_bridge.start_mr_dc_policy(imei, path); }
  void stop_mr_dc_policy() { split_bridge.stop_mr_dc_policy(); }

  // Stack interface
  bool is_lcid_enabled(uint32_t lcid);

  // RRC interface
  void reestablish() override;
  void reestablish(uint32_t lcid) override;
  void reset() override;
  void set_enabled(uint32_t lcid, bool enabled) override;
  void write_sdu(uint32_t lcid, unique_byte_buffer_t sdu, int sn = -1) override;
  void write_sdu_mch(uint32_t lcid, unique_byte_buffer_t sdu);
  int  add_bearer(uint32_t lcid, const pdcp_config_t& cnfg) override;
  void add_bearer_mrb(uint32_t lcid, const pdcp_config_t& cnfg);
  void del_bearer(uint32_t lcid) override;
  void change_lcid(uint32_t old_lcid, uint32_t new_lcid) override;
  void config_security(uint32_t lcid, const as_security_config_t& sec_cfg) override;
  void config_security_all(const as_security_config_t& sec_cfg) override;
  void enable_integrity(uint32_t lcid, srsran_direction_t direction) override;
  void enable_encryption(uint32_t lcid, srsran_direction_t direction) override;
  void enable_security_timed(uint32_t lcid, srsran_direction_t direction, uint32_t sn);
  bool get_bearer_state(uint32_t lcid, srsran::pdcp_lte_state_t* state);
  bool set_bearer_state(uint32_t lcid, const srsran::pdcp_lte_state_t& state);
  void send_status_report() override;
  void send_status_report(uint32_t lcid) override;

  // RLC interface
  void write_pdu(uint32_t lcid, unique_byte_buffer_t sdu) override;
  void write_pdu_mch(uint32_t lcid, unique_byte_buffer_t sdu) override;
  void write_pdu_bcch_bch(unique_byte_buffer_t sdu) override;
  void write_pdu_bcch_dlsch(unique_byte_buffer_t sdu) override;
  void write_pdu_pcch(unique_byte_buffer_t sdu) override;
  void notify_delivery(uint32_t lcid, const pdcp_sn_vector_t& pdcp_sns) override;
  void notify_failure(uint32_t lcid, const pdcp_sn_vector_t& pdcp_sns) override;

  // eNB-only methods
  std::map<uint32_t, srsran::unique_byte_buffer_t> get_buffered_pdus(uint32_t lcid);

  // Metrics
  void get_metrics(pdcp_metrics_t& m, const uint32_t nof_tti);
  void reset_metrics();

private:
  srsue::rlc_interface_pdcp* rlc    = nullptr;
  srsue::rlc_interface_pdcp* rlc_sn = nullptr;
  rlc_split_bridge           split_bridge;
  srsue::rrc_interface_pdcp* rrc    = nullptr;
  srsue::gw_interface_pdcp*  gw     = nullptr;
  srsran::task_sched_handle  task_sched;
  srslog::basic_logger&      logger;

  using pdcp_map_t = std::map<uint16_t, std::unique_ptr<pdcp_entity_base> >;
  pdcp_map_t pdcp_array, pdcp_array_mrb;

  // cache valid lcids to be checked from separate thread
  std::mutex         cache_mutex;
  std::mutex         rx_pdu_mutex;
  std::set<uint32_t> valid_lcids_cached;

  bool valid_lcid(uint32_t lcid);
  bool valid_mch_lcid(uint32_t lcid);

  // Timer needed for metrics calculation
  std::chrono::high_resolution_clock::time_point metrics_tp;
  std::string        xn_role = "";

  // Mock Xn-Bridge fields
  std::thread        xn_rx_thread;
  std::atomic<bool>  xn_rx_running{false};
  int                xn_rx_sock = -1;
};

} // namespace srsran

#endif // SRSRAN_PDCP_H
