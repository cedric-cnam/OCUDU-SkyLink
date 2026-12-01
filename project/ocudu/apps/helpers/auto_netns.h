// SPDX-FileCopyrightText: Copyright (C) 2021-2026 Software Radio Systems Limited
// SPDX-License-Identifier: BSD-3-Clause-Open-MPI

#pragma once

#include <arpa/inet.h>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <filesystem>
#include <fmt/format.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <regex>
#include <sched.h>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <sys/socket.h>
#include <unistd.h>
#include <yaml-cpp/yaml.h>

namespace ocudu::auto_netns {

namespace detail {

inline bool is_valid_ipv4(const std::string& ip)
{
  if (ip.empty()) {
    return false;
  }
  struct in_addr addr {};
  return inet_pton(AF_INET, ip.c_str(), &addr) == 1;
}

inline bool is_loopback_ipv4(const std::string& ip)
{
  return ip.rfind("127.", 0) == 0;
}

inline bool is_valid_delay(const std::string& d)
{
  static const std::regex re(R"(^[0-9]+(\.[0-9]+)?(us|ms|s)?$)");
  return !d.empty() && std::regex_match(d, re);
}

inline bool is_nonzero_delay(const std::string& d)
{
  return is_valid_delay(d) && d != "0" && d != "0ms" && d != "0us" && d != "0s";
}

inline std::string first_3_octets(const std::string& ip)
{
  const auto last_dot = ip.rfind('.');
  if (last_dot == std::string::npos) {
    return "10.0.0";
  }
  return ip.substr(0, last_dot);
}

inline std::string yaml_first_str(const YAML::Node& n)
{
  if (!n || n.IsNull()) {
    return {};
  }
  if (n.IsScalar()) {
    return n.as<std::string>();
  }
  if (n.IsSequence() && n.size() > 0 && n[0].IsScalar()) {
    return n[0].as<std::string>();
  }
  return {};
}

inline std::string extract_rx_host_ip(const YAML::Node& du_root, const std::string& du_ip)
{
  if (du_root["ru_sdr"] && du_root["ru_sdr"]["device_args"] && du_root["ru_sdr"]["device_args"].IsScalar()) {
    const std::string      args = du_root["ru_sdr"]["device_args"].as<std::string>();
    static const std::regex re(R"(rx_port=tcp://([0-9]+\.[0-9]+\.[0-9]+\.[0-9]+):)");
    std::smatch             m;
    if (std::regex_search(args, m, re) && m.size() > 1 && is_valid_ipv4(m[1].str())) {
      return m[1].str();
    }
  }
  return first_3_octets(du_ip) + ".1";
}

inline int run_cmd(const std::string& cmd)
{
  return std::system(cmd.c_str());
}

inline bool has_ip_in_current_netns(const std::string& target_ip)
{
  if (!is_valid_ipv4(target_ip)) {
    return false;
  }
  struct ifaddrs* ifaddr = nullptr;
  if (getifaddrs(&ifaddr) != 0) {
    return false;
  }
  bool found = false;
  for (struct ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
    if (ifa->ifa_addr == nullptr || ifa->ifa_addr->sa_family != AF_INET) {
      continue;
    }
    char buf[INET_ADDRSTRLEN] = {};
    const auto* sa            = reinterpret_cast<const struct sockaddr_in*>(ifa->ifa_addr);
    if (inet_ntop(AF_INET, &sa->sin_addr, buf, sizeof(buf)) != nullptr) {
      if (target_ip == buf) {
        found = true;
        break;
      }
    }
  }
  freeifaddrs(ifaddr);
  return found;
}

inline bool enter_netns(const std::string& ns_name)
{
  const std::string path = "/var/run/netns/" + ns_name;
  int               fd   = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
  if (fd < 0) {
    return false;
  }
  const bool ok = (::setns(fd, CLONE_NEWNET) == 0);
  ::close(fd);
  return ok;
}

inline bool has_ip_in_netns(const std::string& ns_name, const std::string& target_ip)
{
  if (!is_valid_ipv4(target_ip)) {
    return false;
  }
  const std::string path    = "/var/run/netns/" + ns_name;
  int               ns_fd   = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
  if (ns_fd < 0) {
    return false;
  }
  int orig_fd = ::open("/proc/self/ns/net", O_RDONLY | O_CLOEXEC);
  if (orig_fd < 0) {
    ::close(ns_fd);
    return false;
  }

  bool found = false;
  if (::setns(ns_fd, CLONE_NEWNET) == 0) {
    found = has_ip_in_current_netns(target_ip);
    ::setns(orig_fd, CLONE_NEWNET);
  }
  ::close(ns_fd);
  ::close(orig_fd);
  return found;
}

inline std::string find_netns_with_ip(const std::string& target_ip)
{
  DIR* dir = ::opendir("/var/run/netns");
  if (dir == nullptr) {
    return {};
  }
  std::string matched;
  struct dirent* ent = nullptr;
  while ((ent = ::readdir(dir)) != nullptr) {
    const std::string name = ent->d_name;
    if (name == "." || name == "..") {
      continue;
    }
    if (has_ip_in_netns(name, target_ip)) {
      matched = name;
      break;
    }
  }
  ::closedir(dir);
  return matched;
}

inline std::filesystem::path find_config_path(int argc, char** argv)
{
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if ((arg == "-c" || arg == "--config") && i + 1 < argc) {
      return std::filesystem::path(argv[i + 1]);
    }
    if (arg.rfind("-c=", 0) == 0) {
      return std::filesystem::path(arg.substr(3));
    }
    if (arg.rfind("--config=", 0) == 0) {
      return std::filesystem::path(arg.substr(9));
    }
  }
  return {};
}

struct FlockGuard {
  int fd = -1;
  explicit FlockGuard(const char* path)
  {
    fd = ::open(path, O_CREAT | O_RDWR | O_CLOEXEC, 0666);
    if (fd >= 0) {
      ::flock(fd, LOCK_EX);
    }
  }
  ~FlockGuard()
  {
    if (fd >= 0) {
      ::flock(fd, LOCK_UN);
      ::close(fd);
    }
  }
  FlockGuard(const FlockGuard&)            = delete;
  FlockGuard& operator=(const FlockGuard&) = delete;
};

struct ScenarioTopology {
  bool        valid      = false;
  bool        cu_is_ntn  = false;
  bool        du1_is_ntn = false;
  bool        du2_is_ntn = false;
  std::string amf_ip;
  std::string upf_ip;
  std::string cu_feeder_ip;
  std::string cu_f1_ip;
  std::string du1_ip;
  std::string du1_host_ip;
  std::string du2_ip;
  std::string du2_host_ip;
  std::string cu_host_gw;
  std::string feeder_delay = "0ms";
  std::string isl_tc_delay = "0ms";
};

inline ScenarioTopology parse_scenario_topology(const std::filesystem::path& scen_dir)
{
  ScenarioTopology topo;
  const auto cu_cp_path = scen_dir / "cu_cp.yml";
  const auto du1_path   = scen_dir / "du1.yml";
  const auto du2_path   = scen_dir / "du2.yml";

  if (!std::filesystem::exists(cu_cp_path) || !std::filesystem::exists(du1_path) ||
      !std::filesystem::exists(du2_path)) {
    return topo;
  }

  try {
    YAML::Node cu_cp = YAML::LoadFile(cu_cp_path.string());
    YAML::Node du1   = YAML::LoadFile(du1_path.string());
    YAML::Node du2   = YAML::LoadFile(du2_path.string());

    const YAML::Node amf_node = cu_cp["cu_cp"] ? cu_cp["cu_cp"]["amf"] : YAML::Node();
    const YAML::Node f1_node  = cu_cp["cu_cp"] ? cu_cp["cu_cp"]["f1ap"] : YAML::Node();

    topo.amf_ip       = yaml_first_str(amf_node["addrs"]);
    topo.cu_feeder_ip = yaml_first_str(amf_node["bind_addrs"]);
    topo.cu_f1_ip     = yaml_first_str(f1_node["bind_addrs"]);
    topo.du1_ip       = yaml_first_str(du1["f1ap"] ? du1["f1ap"]["bind_addrs"] : YAML::Node());
    topo.du2_ip       = yaml_first_str(du2["f1ap"] ? du2["f1ap"]["bind_addrs"] : YAML::Node());

    if (topo.amf_ip.empty()) {
      topo.amf_ip = "10.53.0.10";
    }
    if (topo.cu_feeder_ip.empty()) {
      topo.cu_feeder_ip = topo.cu_f1_ip;
    }

    topo.upf_ip = "10.53.0.11";
    if (std::filesystem::exists("/etc/open5gs/upf.yaml")) {
      try {
        YAML::Node upf = YAML::LoadFile("/etc/open5gs/upf.yaml");
        if (upf["upf"] && upf["upf"]["gtpu"] && upf["upf"]["gtpu"]["server"] &&
            upf["upf"]["gtpu"]["server"].IsSequence() && upf["upf"]["gtpu"]["server"].size() > 0) {
          const std::string parsed_upf = yaml_first_str(upf["upf"]["gtpu"]["server"][0]["address"]);
          if (is_valid_ipv4(parsed_upf)) {
            topo.upf_ip = parsed_upf;
          }
        }
      } catch (...) {
      }
    }

    if (!is_valid_ipv4(topo.amf_ip) || !is_valid_ipv4(topo.upf_ip) || !is_valid_ipv4(topo.cu_feeder_ip) ||
        !is_valid_ipv4(topo.cu_f1_ip) || !is_valid_ipv4(topo.du1_ip) || !is_valid_ipv4(topo.du2_ip)) {
      return topo;
    }

    topo.du1_host_ip = extract_rx_host_ip(du1, topo.du1_ip);
    topo.du2_host_ip = extract_rx_host_ip(du2, topo.du2_ip);
    topo.cu_host_gw  = (first_3_octets(topo.cu_feeder_ip) == first_3_octets(topo.du1_host_ip))
                          ? topo.du1_host_ip
                          : (first_3_octets(topo.cu_feeder_ip) + ".1");

    topo.cu_is_ntn  = cu_cp["ntn"] && !cu_cp["ntn"].IsNull();
    topo.du1_is_ntn = du1["cell_cfg"] && du1["cell_cfg"]["ntn"] && !du1["cell_cfg"]["ntn"].IsNull();
    topo.du2_is_ntn = du2["cell_cfg"] && du2["cell_cfg"]["ntn"] && !du2["cell_cfg"]["ntn"].IsNull();

    if (const char* env_fdr = std::getenv("OCUDU_FEEDER_DELAY")) {
      if (is_valid_delay(env_fdr)) {
        topo.feeder_delay = env_fdr;
      }
    }
    if (const char* env_isl = std::getenv("OCUDU_ISL_TC_DELAY")) {
      if (is_valid_delay(env_isl)) {
        topo.isl_tc_delay = env_isl;
      }
    }

    topo.valid = true;
  } catch (...) {
    topo.valid = false;
  }

  return topo;
}

inline void ensure_ue_mn_and_lo(const std::string& bind_ip)
{
  run_cmd("ip netns add ue_mn 2>/dev/null || true");
  run_cmd("ip netns exec ue_mn ip link set lo up 2>/dev/null || true");
  for (const char* addr :
       {"10.53.0.10/32", "10.53.0.11/32", "127.0.0.5/8", "127.0.10.1/8", "127.0.10.2/8", "127.0.10.3/8", "127.0.20.1/8", "127.0.20.2/8"}) {
    run_cmd(fmt::format("ip addr add {} dev lo 2>/dev/null || true", addr));
  }
  if (is_valid_ipv4(bind_ip) && is_loopback_ipv4(bind_ip)) {
    run_cmd(fmt::format("ip addr add {}/8 dev lo 2>/dev/null || true", bind_ip));
  }
}

inline void provision_topology(const ScenarioTopology& topo)
{
  const bool du1_cu_isl = topo.cu_is_ntn && topo.du1_is_ntn;
  const bool du2_cu_isl = topo.cu_is_ntn && topo.du2_is_ntn;

  // Tear down any previous satellite namespaces and veth endpoints cleanly.
  run_cmd("ip netns del ns_sat_cu 2>/dev/null || true");
  run_cmd("ip netns del ns_sat_du 2>/dev/null || true");
  run_cmd("ip netns del ns_ground 2>/dev/null || true");
  for (const char* link :
       {"veth_fdr_host", "veth_svc_host", "veth_g_host", "veth_isl_cu", "veth_isl_du", "veth_isl1_cu", "veth_isl1_du"}) {
    run_cmd(fmt::format("ip link del {} 2>/dev/null || true", link));
  }

  run_cmd("sysctl -w net.ipv4.ip_forward=1 >/dev/null 2>&1 || true");
  run_cmd("sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null 2>&1 || true");
  run_cmd("sysctl -w net.ipv4.conf.default.rp_filter=0 >/dev/null 2>&1 || true");

  run_cmd(fmt::format("ip addr add {}/32 dev lo 2>/dev/null || true", topo.amf_ip));
  run_cmd(fmt::format("ip addr add {}/32 dev lo 2>/dev/null || true", topo.upf_ip));

  run_cmd("ip netns add ue_mn 2>/dev/null || true");
  run_cmd("ip netns exec ue_mn ip link set lo up 2>/dev/null || true");

  run_cmd("ip netns add ns_sat_cu");
  run_cmd("ip netns add ns_sat_du");
  run_cmd("ip netns add ns_ground");

  // Always create host-facing links for CU, DU1, and DU2.
  run_cmd("ip link add veth_svc_du type veth peer name veth_svc_host && ip link set veth_svc_du netns ns_sat_du");
  run_cmd("ip link add veth_fdr_cu type veth peer name veth_fdr_host && ip link set veth_fdr_cu netns ns_sat_cu");
  run_cmd("ip link add veth_g type veth peer name veth_g_host && ip link set veth_g netns ns_ground");

  // Only create direct ISL veth links between CU and DU when both ends are NTN.
  if (du2_cu_isl) {
    run_cmd(
        "ip link add veth_isl_cu type veth peer name veth_isl_du && "
        "ip link set veth_isl_cu netns ns_sat_cu && ip link set veth_isl_du netns ns_sat_du");
  }
  if (du1_cu_isl) {
    run_cmd(
        "ip link add veth_isl1_cu type veth peer name veth_isl1_du && "
        "ip link set veth_isl1_cu netns ns_sat_cu && ip link set veth_isl1_du netns ns_ground");
  }

  // Host interfaces and routes.
  run_cmd(fmt::format(
      "ip link set veth_fdr_host up && ip addr add {0}/32 dev veth_fdr_host && ip route add {1}/32 dev veth_fdr_host && "
      "sysctl -w net.ipv4.conf.veth_fdr_host.rp_filter=0 >/dev/null && sysctl -w net.ipv4.conf.veth_fdr_host.forwarding=1 >/dev/null",
      topo.cu_host_gw,
      topo.cu_feeder_ip));
  if (topo.cu_f1_ip != topo.cu_feeder_ip) {
    run_cmd(fmt::format("ip route add {}/32 via {} dev veth_fdr_host", topo.cu_f1_ip, topo.cu_feeder_ip));
  }

  run_cmd(fmt::format(
      "ip link set veth_svc_host up && ip addr add {0}/32 dev veth_svc_host && ip route add {1}/32 dev veth_svc_host && "
      "sysctl -w net.ipv4.conf.veth_svc_host.rp_filter=0 >/dev/null && sysctl -w net.ipv4.conf.veth_svc_host.forwarding=1 >/dev/null",
      topo.du2_host_ip,
      topo.du2_ip));

  run_cmd(fmt::format(
      "ip link set veth_g_host up && ip addr add {0}/32 dev veth_g_host && ip route add {1}/32 dev veth_g_host && "
      "sysctl -w net.ipv4.conf.veth_g_host.rp_filter=0 >/dev/null && sysctl -w net.ipv4.conf.veth_g_host.forwarding=1 >/dev/null",
      topo.du1_host_ip,
      topo.du1_ip));

  // CU namespace (ns_sat_cu)
  run_cmd(
      "ip netns exec ns_sat_cu ip link set lo up && "
      "ip netns exec ns_sat_cu sysctl -w net.ipv4.ip_forward=1 >/dev/null && "
      "ip netns exec ns_sat_cu sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null && "
      "ip netns exec ns_sat_cu sysctl -w net.ipv4.conf.default.rp_filter=0 >/dev/null");
  run_cmd(fmt::format(
      "ip netns exec ns_sat_cu ip link set veth_fdr_cu up && "
      "ip netns exec ns_sat_cu ip addr add {0}/32 dev veth_fdr_cu && "
      "ip netns exec ns_sat_cu ip route add {1}/32 dev veth_fdr_cu && "
      "ip netns exec ns_sat_cu ip route add default via {1} dev veth_fdr_cu && "
      "ip netns exec ns_sat_cu sysctl -w net.ipv4.conf.veth_fdr_cu.rp_filter=0 >/dev/null",
      topo.cu_feeder_ip,
      topo.cu_host_gw));
  if (!du2_cu_isl && !du1_cu_isl && topo.cu_f1_ip != topo.cu_feeder_ip) {
    run_cmd(fmt::format("ip netns exec ns_sat_cu ip addr add {}/32 dev lo 2>/dev/null || true", topo.cu_f1_ip));
  }
  if (du2_cu_isl) {
    run_cmd(fmt::format(
        "ip netns exec ns_sat_cu ip link set veth_isl_cu up && "
        "ip netns exec ns_sat_cu ip addr add {0}/32 dev veth_isl_cu 2>/dev/null || true",
        topo.cu_f1_ip));
    run_cmd(fmt::format("ip netns exec ns_sat_cu ip route add {}/32 dev veth_isl_cu", topo.du2_ip));
    run_cmd("ip netns exec ns_sat_cu sysctl -w net.ipv4.conf.veth_isl_cu.rp_filter=0 >/dev/null");
  }
  if (du1_cu_isl) {
    run_cmd(fmt::format(
        "ip netns exec ns_sat_cu ip link set veth_isl1_cu up && "
        "ip netns exec ns_sat_cu ip addr add {0}/32 dev veth_isl1_cu 2>/dev/null || true",
        topo.cu_f1_ip));
    run_cmd(fmt::format("ip netns exec ns_sat_cu ip route add {}/32 dev veth_isl1_cu", topo.du1_ip));
    run_cmd("ip netns exec ns_sat_cu sysctl -w net.ipv4.conf.veth_isl1_cu.rp_filter=0 >/dev/null");
  }

  // DU2 namespace (ns_sat_du)
  run_cmd(
      "ip netns exec ns_sat_du ip link set lo up && "
      "ip netns exec ns_sat_du sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null && "
      "ip netns exec ns_sat_du sysctl -w net.ipv4.conf.default.rp_filter=0 >/dev/null");
  if (du2_cu_isl) {
    run_cmd(fmt::format(
        "ip netns exec ns_sat_du ip link set veth_isl_du up && "
        "ip netns exec ns_sat_du ip addr add {0}/32 dev veth_isl_du && "
        "ip netns exec ns_sat_du ip route add {1}/32 dev veth_isl_du && "
        "ip netns exec ns_sat_du sysctl -w net.ipv4.conf.veth_isl_du.rp_filter=0 >/dev/null",
        topo.du2_ip,
        topo.cu_f1_ip));
  }
  run_cmd(fmt::format(
      "ip netns exec ns_sat_du ip link set veth_svc_du up && "
      "ip netns exec ns_sat_du ip addr add {0}/32 dev veth_svc_du 2>/dev/null || true",
      topo.du2_ip));
  run_cmd(fmt::format(
      "ip netns exec ns_sat_du ip route add {0}/32 dev veth_svc_du && "
      "ip netns exec ns_sat_du sysctl -w net.ipv4.conf.veth_svc_du.rp_filter=0 >/dev/null",
      topo.du2_host_ip));
  if (!du2_cu_isl) {
    run_cmd(fmt::format("ip netns exec ns_sat_du ip route add default via {} dev veth_svc_du", topo.du2_host_ip));
  }

  // DU1 namespace (ns_ground)
  run_cmd(
      "ip netns exec ns_ground ip link set lo up && "
      "ip netns exec ns_ground sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null && "
      "ip netns exec ns_ground sysctl -w net.ipv4.conf.default.rp_filter=0 >/dev/null && "
      "ip netns exec ns_ground ip link set veth_g up");
  run_cmd(fmt::format(
      "ip netns exec ns_ground ip addr add {0}/32 dev veth_g && "
      "ip netns exec ns_ground ip route add {1}/32 dev veth_g && "
      "ip netns exec ns_ground ip route add default via {1} dev veth_g && "
      "ip netns exec ns_ground sysctl -w net.ipv4.conf.veth_g.rp_filter=0 >/dev/null",
      topo.du1_ip,
      topo.du1_host_ip));
  if (du1_cu_isl) {
    run_cmd(fmt::format(
        "ip netns exec ns_ground ip link set veth_isl1_du up && "
        "ip netns exec ns_ground ip addr add {0}/32 dev veth_isl1_du 2>/dev/null || true",
        topo.du1_ip));
    run_cmd(fmt::format(
        "ip netns exec ns_ground ip route add {0}/32 dev veth_isl1_du && "
        "ip netns exec ns_ground sysctl -w net.ipv4.conf.veth_isl1_du.rp_filter=0 >/dev/null",
        topo.cu_f1_ip));
  }

  if (is_nonzero_delay(topo.isl_tc_delay)) {
    if (du2_cu_isl) {
      run_cmd(fmt::format("ip netns exec ns_sat_cu tc qdisc add dev veth_isl_cu root netem delay {}", topo.isl_tc_delay));
      run_cmd(fmt::format("ip netns exec ns_sat_du tc qdisc add dev veth_isl_du root netem delay {}", topo.isl_tc_delay));
    }
    if (du1_cu_isl) {
      run_cmd(
          fmt::format("ip netns exec ns_sat_cu tc qdisc add dev veth_isl1_cu root netem delay {}", topo.isl_tc_delay));
      run_cmd(
          fmt::format("ip netns exec ns_ground tc qdisc add dev veth_isl1_du root netem delay {}", topo.isl_tc_delay));
    }
  }
  if (topo.cu_is_ntn && is_nonzero_delay(topo.feeder_delay)) {
    run_cmd(fmt::format("tc qdisc add dev veth_fdr_host root netem delay {}", topo.feeder_delay));
    run_cmd(fmt::format("ip netns exec ns_sat_cu tc qdisc add dev veth_fdr_cu root netem delay {}", topo.feeder_delay));
  }
}

} // namespace detail

/// Automatically configures host loopback or YAML-derived IP network namespaces and
/// moves the calling thread/process into the namespace owning `bind_ip` via setns().
/// Must be called before background worker/logger threads are spawned.
inline std::string configure_and_enter(int argc, char** argv, const std::string& bind_ip, std::string_view app_name)
{
  if (bind_ip.empty() || detail::is_loopback_ipv4(bind_ip)) {
    if (::geteuid() == 0) {
      detail::ensure_ue_mn_and_lo(bind_ip);
    }
    return "loopback";
  }

  if (detail::has_ip_in_current_netns(bind_ip)) {
    return "already-bound";
  }

  if (::geteuid() != 0) {
    fmt::println("[AUTO-NETNS] {} bind IP {} is not on current host stack and requires root to configure/enter namespace.",
                 app_name,
                 bind_ip);
    return {};
  }

  detail::FlockGuard lock("/tmp/ocudu_auto_netns.lock");

  // Re-check after acquiring lock in case another process already configured the namespace.
  const auto cfg_path = detail::find_config_path(argc, argv);
  const auto scen_dir = cfg_path.has_parent_path() ? cfg_path.parent_path() : std::filesystem::current_path();
  const auto topo     = detail::parse_scenario_topology(scen_dir);

  if (topo.valid) {
    const bool topo_ready = detail::has_ip_in_netns("ns_sat_cu", topo.cu_f1_ip) &&
                            detail::has_ip_in_netns("ns_sat_cu", topo.cu_feeder_ip) &&
                            detail::has_ip_in_netns("ns_sat_du", topo.du2_ip) &&
                            detail::has_ip_in_netns("ns_ground", topo.du1_ip);
    if (!topo_ready) {
      fmt::println(
          "[AUTO-NETNS] Provisioning YAML-derived IP namespaces from {} (CU={}/{}, DU1={}, DU2={}, AMF={}, UPF={}, ntn=[cu={},du1={},du2={}])",
          scen_dir.string(),
          topo.cu_f1_ip,
          topo.cu_feeder_ip,
          topo.du1_ip,
          topo.du2_ip,
          topo.amf_ip,
          topo.upf_ip,
          topo.cu_is_ntn,
          topo.du1_is_ntn,
          topo.du2_is_ntn);
      std::fflush(stdout);
      detail::provision_topology(topo);
    }
  }

  std::string target_ns;
  if (topo.valid) {
    if (bind_ip == topo.cu_f1_ip || bind_ip == topo.cu_feeder_ip) {
      target_ns = "ns_sat_cu";
    } else if (bind_ip == topo.du1_ip) {
      target_ns = "ns_ground";
    } else if (bind_ip == topo.du2_ip) {
      target_ns = "ns_sat_du";
    }
  }
  if (target_ns.empty()) {
    target_ns = detail::find_netns_with_ip(bind_ip);
  }

  if (target_ns.empty()) {
    fmt::println("[AUTO-NETNS] WARNING: No namespace found owning bind IP {} for {}.", bind_ip, app_name);
    return {};
  }

  if (!detail::enter_netns(target_ns)) {
    fmt::println("[AUTO-NETNS] WARNING: Failed to enter namespace '{}' for {} (bind IP {}).",
                 target_ns,
                 app_name,
                 bind_ip);
    return {};
  }

  fmt::println("[AUTO-NETNS] {} entered namespace '{}' for bind IP {}", app_name, target_ns, bind_ip);
  std::fflush(stdout);
  return target_ns;
}

} // namespace ocudu::auto_netns
