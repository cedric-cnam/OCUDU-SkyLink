// MR-DC Traffic Policy Controller for oCUDU CU-UP
// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI

#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <sys/stat.h>
#include <yaml-cpp/yaml.h>
#include "ocudu/ocudulog/ocudulog.h"

namespace ocudu {
namespace ocuup {

enum class mr_dc_direction_t {
  UPLINK,
  DOWNLINK
};

class mr_dc_traffic_controller {
public:
  mr_dc_traffic_controller(mr_dc_direction_t dir = mr_dc_direction_t::DOWNLINK) : direction(dir) {}
  
  ~mr_dc_traffic_controller() {
    stop_watcher();
  }

  static mr_dc_traffic_controller& get_instance() {
    static mr_dc_traffic_controller instance(mr_dc_direction_t::DOWNLINK);
    return instance;
  }

  void start_watcher(const std::string& imei = "", const std::string& explicit_path = "") {
    if (running.load(std::memory_order_relaxed)) {
      if (!imei.empty() && imei != target_imei) {
        set_target_imei(imei);
      }
      return;
    }
    target_imei = imei;
    configured_path = explicit_path;

    // Default to duplication mode
    duplication_mode.store(true, std::memory_order_release);
    ratio_p1.store(1, std::memory_order_release);
    ratio_p2.store(1, std::memory_order_release);
    total_ratio.store(2, std::memory_order_release);

    // Initial load
    reload_once(true);

    // Start background watcher thread (polls every 500ms)
    running.store(true, std::memory_order_release);
    watcher_thread = std::thread(&mr_dc_traffic_controller::watcher_loop, this);
  }

  void stop_watcher() {
    if (!running.load(std::memory_order_relaxed)) return;
    running.store(false, std::memory_order_release);
    if (watcher_thread.joinable()) {
      watcher_thread.join();
    }
  }

  inline bool is_running() const {
    return running.load(std::memory_order_relaxed);
  }

  // Real-time lock-free getters (Zero file I/O, zero allocation)
  inline bool is_duplication() const {
    return duplication_mode.load(std::memory_order_relaxed);
  }

  inline uint32_t get_ratio_p1() const {
    return ratio_p1.load(std::memory_order_relaxed);
  }

  inline uint32_t get_ratio_p2() const {
    return ratio_p2.load(std::memory_order_relaxed);
  }

  inline uint32_t get_total_ratio() const {
    uint32_t tot = total_ratio.load(std::memory_order_relaxed);
    return (tot > 0) ? tot : 1;
  }

  const std::string& get_target_imei() const {
    return target_imei;
  }

  void set_target_imei(const std::string& imei) {
    target_imei = imei;
    reload_once(true);
  }

private:
  mr_dc_direction_t direction;
  std::string target_imei;
  std::string configured_path;
  std::string active_filepath;
  time_t last_mtime = 0;
  bool file_previously_found = false;

  std::atomic<bool> duplication_mode{true};
  std::atomic<uint32_t> ratio_p1{1};
  std::atomic<uint32_t> ratio_p2{1};
  std::atomic<uint32_t> total_ratio{2};
  std::atomic<bool> running{false};
  std::thread watcher_thread;
  std::mutex log_mutex;
  std::string last_logged_policy;

  static std::string detect_config_dir_from_cmdline() {
    FILE* fp = fopen("/proc/self/cmdline", "rb");
    if (!fp) return "";
    char buf[4096];
    size_t n = fread(buf, 1, sizeof(buf) - 1, fp);
    fclose(fp);
    if (n == 0) return "";
    buf[n] = '\0';

    std::vector<std::string> args;
    size_t i = 0;
    while (i < n) {
      if (buf[i] != '\0') {
        std::string arg(&buf[i]);
        args.push_back(arg);
        i += arg.size() + 1;
      } else {
        i++;
      }
    }

    for (const auto& arg : args) {
      if (arg.find(".conf") != std::string::npos || arg.find(".yml") != std::string::npos || arg.find(".yaml") != std::string::npos) {
        if (arg.find("mr-dc.yml") != std::string::npos) continue;
        size_t last_slash = arg.find_last_of("/\\");
        if (last_slash != std::string::npos) {
          return arg.substr(0, last_slash);
        }
      }
    }
    return "";
  }

  std::string resolve_config_path() {
    if (!configured_path.empty()) {
      struct stat st;
      if (stat(configured_path.c_str(), &st) == 0) {
        return configured_path;
      }
      return "";
    }

    const char* env_path = std::getenv("MRDC_CONFIG_FILE");
    if (env_path != nullptr && env_path[0] != '\0') {
      struct stat st;
      if (stat(env_path, &st) == 0) {
        return std::string(env_path);
      }
    }

    // Co-located in the same directory as the scenario config file (.yml or .conf)
    std::string cmdline_dir = detect_config_dir_from_cmdline();
    if (!cmdline_dir.empty()) {
      std::string colocated_path = cmdline_dir + "/mr-dc.yml";
      struct stat st;
      if (stat(colocated_path.c_str(), &st) == 0) {
        return colocated_path;
      }
    }

    const std::vector<std::string> search_paths = {
      "mr-dc.yml",
      "./mr-dc.yml",
      "project/scenarios/scenario5_cul_d1g_d2l/mr-dc.yml",
      "/root/internship-repo/project/scenarios/scenario5_cul_d1g_d2l/mr-dc.yml",
      "/root/internship-repo/project/mr-dc.yml",
      "/tmp/mr-dc.yml"
    };

    for (const auto& path : search_paths) {
      struct stat st;
      if (stat(path.c_str(), &st) == 0) {
        return path;
      }
    }
    return "";
  }

  bool parse_ratio_string(const std::string& raw_s, uint32_t& p1, uint32_t& p2, bool& is_dup, std::string& err_msg) {
    std::string s = raw_s;
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) {
      s.pop_back();
    }
    size_t start = s.find_first_not_of(" \t");
    if (start != std::string::npos) {
      s = s.substr(start);
    }

    if (s == "dup" || s == "duplicate" || s == "duplication" || s.find("dup") != std::string::npos) {
      is_dup = true;
      p1 = 1;
      p2 = 1;
      return true;
    }

    size_t colon_pos = s.find(':');
    if (colon_pos == std::string::npos) {
      err_msg = "Invalid ratio format (expected 'N:M' or 'dup'): '" + s + "'";
      return false;
    }

    std::string s1 = s.substr(0, colon_pos);
    std::string s2 = s.substr(colon_pos + 1);
    if (s1.empty() || s2.empty()) {
      err_msg = "Invalid ratio format: empty side in '" + s + "'";
      return false;
    }

    for (char c : s1) {
      if (!isdigit(c)) {
        err_msg = "Invalid ratio format: non-digit characters in path1 '" + s1 + "'";
        return false;
      }
    }
    for (char c : s2) {
      if (!isdigit(c)) {
        err_msg = "Invalid ratio format: non-digit characters in path2 '" + s2 + "'";
        return false;
      }
    }

    int n1 = 0, n2 = 0;
    try {
      n1 = std::stoi(s1);
      n2 = std::stoi(s2);
    } catch (...) {
      err_msg = "Failed to convert ratio numbers in '" + s + "'";
      return false;
    }

    if (n1 < 0 || n2 < 0 || (n1 + n2) == 0) {
      err_msg = "Invalid ratio: numbers must be >= 0 and sum > 0 in '" + s + "'";
      return false;
    }

    is_dup = false;
    p1 = static_cast<uint32_t>(n1);
    p2 = static_cast<uint32_t>(n2);
    return true;
  }

  void log_event(const std::string& msg) {
    std::lock_guard<std::mutex> lock(log_mutex);
    const char* tag = (direction == mr_dc_direction_t::UPLINK) ? "[MR-DC UL]" : "[MR-DC DL]";
    ocudulog::fetch_basic_logger("PDCP").info("{}: {}", tag, msg);
    std::cout << tag << " " << msg << std::endl;
  }

  void watcher_loop() {
    while (running.load(std::memory_order_relaxed)) {
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
      if (!running.load(std::memory_order_relaxed)) break;
      reload_once(false);
    }
  }

  void reload_once(bool is_initial) {
    std::string path = resolve_config_path();

    if (path.empty()) {
      if (file_previously_found || is_initial) {
        log_event("Configuration file 'mr-dc.yml' not found. Defaulting to Duplication mode.");
      }
      file_previously_found = false;
      last_mtime = 0;
      apply_policy(true, 1, 1, "Duplication mode (default)");
      return;
    }

    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
      if (file_previously_found || is_initial) {
        log_event("Could not stat config file '" + path + "'. Defaulting to Duplication mode.");
      }
      file_previously_found = false;
      apply_policy(true, 1, 1, "Duplication mode (stat failed)");
      return;
    }

    if (!is_initial && file_previously_found && st.st_mtime == last_mtime) {
      // Unchanged
      return;
    }

    last_mtime = st.st_mtime;
    active_filepath = path;

    if (!file_previously_found) {
      log_event("Found configuration file '" + path + "'. Loading...");
      file_previously_found = true;
    } else {
      log_event("Configuration file '" + path + "' modified. Reloading...");
    }

    // Parse YAML safely
    YAML::Node root;
    try {
      root = YAML::LoadFile(path);
    } catch (const std::exception& e) {
      log_event("Validation error: YAML parsing failed: " + std::string(e.what()) + ". Falling back to Duplication mode.");
      apply_policy(true, 1, 1, "Duplication mode (syntax error)");
      return;
    }

    if (!root.IsDefined() || !root["ue-imei"] || !root["ue-imei"].IsMap()) {
      log_event("Validation error: Missing or invalid 'ue-imei' mapping in '" + path + "'. Falling back to Duplication mode.");
      apply_policy(true, 1, 1, "Duplication mode (missing ue-imei)");
      return;
    }

    YAML::Node ue_map = root["ue-imei"];
    YAML::Node target_node;
    std::string matched_imei;

    if (!target_imei.empty() && ue_map[target_imei]) {
      target_node = ue_map[target_imei];
      matched_imei = target_imei;
    } else {
      // Check all entries in ue-imei
      for (YAML::const_iterator it = ue_map.begin(); it != ue_map.end(); ++it) {
        std::string imei_key = it->first.as<std::string>();
        if (!target_imei.empty() && imei_key == target_imei) {
          target_node = it->second;
          matched_imei = imei_key;
          break;
        }
      }
      // If still not matched, check if there is an entry with default/any IMEI or first entry
      if ((!target_node || !target_node.IsMap()) && ue_map.size() > 0) {
        YAML::const_iterator first_it = ue_map.begin();
        std::string first_imei = first_it->first.as<std::string>();
        if (target_imei.empty() || target_imei == "unknown") {
          target_node = first_it->second;
          matched_imei = first_imei;
          log_event("No specific IMEI set; using first configured UE IMEI '" + first_imei + "'.");
        }
      }
    }

    if (!target_node || !target_node.IsMap()) {
      log_event("Target IMEI '" + target_imei + "' not found in 'mr-dc.yml'. Falling back to Duplication mode.");
      apply_policy(true, 1, 1, "Duplication mode (IMEI not found)");
      return;
    }

    // Validate IMEI format (numeric digits)
    bool imei_valid = !matched_imei.empty();
    for (char c : matched_imei) {
      if (!isdigit(c)) {
        imei_valid = false;
        break;
      }
    }
    if (!imei_valid) {
      log_event("Warning: IMEI '" + matched_imei + "' has non-standard format.");
    }

    // Read directional section (DL or UL)
    std::string dir_key = (direction == mr_dc_direction_t::UPLINK) ? "UL" : "DL";
    if (!target_node[dir_key] || !target_node[dir_key].IsMap()) {
      log_event("Missing section '" + dir_key + "' for IMEI '" + matched_imei + "'. Falling back to Duplication mode.");
      apply_policy(true, 1, 1, "Duplication mode (missing " + dir_key + ")");
      return;
    }

    YAML::Node dir_node = target_node[dir_key];
    if (!dir_node["traffic_ratio"]) {
      log_event("Missing 'traffic_ratio' in '" + dir_key + "' for IMEI '" + matched_imei + "'. Falling back to Duplication mode.");
      apply_policy(true, 1, 1, "Duplication mode (missing traffic_ratio)");
      return;
    }

    std::string ratio_str = dir_node["traffic_ratio"].as<std::string>();
    uint32_t p1 = 1, p2 = 1;
    bool is_dup = true;
    std::string err_msg;

    if (!parse_ratio_string(ratio_str, p1, p2, is_dup, err_msg)) {
      log_event("Validation error: " + err_msg + " for IMEI '" + matched_imei + "'. Falling back to Duplication mode.");
      apply_policy(true, 1, 1, "Duplication mode (invalid ratio)");
      return;
    }

    std::string desc;
    if (is_dup) {
      desc = "Duplication mode ('" + ratio_str + "')";
    } else if (p1 > 0 && p2 == 0) {
      desc = "Primary-only mode (1:0) -> 100% to Path 1 (MN/DU1)";
    } else if (p1 == 0 && p2 > 0) {
      desc = "Secondary-only mode (0:1) -> 100% to Path 2 (SN/DU2)";
    } else {
      desc = "Weighted Split mode (" + std::to_string(p1) + ":" + std::to_string(p2) + ")";
    }

    apply_policy(is_dup, p1, p2, desc + " for IMEI " + matched_imei);
  }

  void apply_policy(bool is_dup, uint32_t p1, uint32_t p2, const std::string& desc) {
    bool prev_dup = duplication_mode.load(std::memory_order_relaxed);
    uint32_t prev_p1 = ratio_p1.load(std::memory_order_relaxed);
    uint32_t prev_p2 = ratio_p2.load(std::memory_order_relaxed);

    if (prev_dup != is_dup || prev_p1 != p1 || prev_p2 != p2 || last_logged_policy.empty()) {
      duplication_mode.store(is_dup, std::memory_order_release);
      ratio_p1.store(p1, std::memory_order_release);
      ratio_p2.store(p2, std::memory_order_release);
      total_ratio.store(p1 + p2, std::memory_order_release);

      std::string log_msg = "Policy updated: " + desc;
      log_event(log_msg);
    }
  }
};

} // namespace ocuup
} // namespace ocudu
