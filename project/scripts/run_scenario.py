#!/usr/bin/env python3
"""
Automated Multi-Scenario Simulation Runner & Diagnostic Engine
for 5G NR Space-Terrestrial Multi-Connectivity Architectures.

Supports both Loopback (Scenarios 0-4, 6-7) and IP Network Namespace + ISL
constellation deployments (Scenario 5), automatically provisioning the required
network topology, applying mr-dc.yml policies, and running ICMP verification.
"""

import argparse
import os
import re
import subprocess
import time
import yaml

BASE_DIR = "/root/internship-repo/project"
SCENARIOS_DIR = os.path.join(BASE_DIR, "scenarios")
OCUDU_BIN = os.path.join(BASE_DIR, "ocudu/build/apps")
SRSRAN_BIN = os.path.join(BASE_DIR, "srsRAN_4G/build/srsue/src/srsue")
DBCTL_BIN = os.path.join(BASE_DIR, "scripts/open5gs-dbctl")
SETUP_ISL_SCRIPT = os.path.join(BASE_DIR, "scripts/setup_isl_network.sh")
CLEANUP_ISL_SCRIPT = os.path.join(BASE_DIR, "scripts/cleanup_isl_network.sh")

SCENARIO_MAP = {
    "0": "scenario0_cug_d1g_d2g",
    "scenario0": "scenario0_cug_d1g_d2g",
    "cug_d1g_d2g": "scenario0_cug_d1g_d2g",
    "scenario0_cug_d1g_d2g": "scenario0_cug_d1g_d2g",
    "baseline": "scenario0_cug_d1g_d2g",
    "1": "scenario1_cug_d1g_d2l",
    "scenario1": "scenario1_cug_d1g_d2l",
    "scenario1_cug_d1g_d2l": "scenario1_cug_d1g_d2l",
    "2": "scenario2_cug_d1l_d2l",
    "scenario2": "scenario2_cug_d1l_d2l",
    "scenario2_cug_d1l_d2l": "scenario2_cug_d1l_d2l",
    "3": "scenario3_cul_d1g_d2g",
    "scenario3": "scenario3_cul_d1g_d2g",
    "scenario3_cul_d1g_d2g": "scenario3_cul_d1g_d2g",
    "4": "scenario4_cul_d1l_d2l",
    "scenario4": "scenario4_cul_d1l_d2l",
    "scenario4_cul_d1l_d2l": "scenario4_cul_d1l_d2l",
    "5": "scenario5_cul_d1g_d2l",
    "scenario5": "scenario5_cul_d1g_d2l",
    "scenario5_cul_d1g_d2l": "scenario5_cul_d1g_d2l",
    "6": "scenario6_cug_dug_duleo_all_params",
    "scenario6": "scenario6_cug_dug_duleo_all_params",
    "scenario6_cug_dug_duleo_all_params": "scenario6_cug_dug_duleo_all_params",
    "7": "scenario7_cul_dug_duleo_all_params",
    "scenario7": "scenario7_cul_dug_duleo_all_params",
    "scenario7_cul_dug_duleo_all_params": "scenario7_cul_dug_duleo_all_params",
}


def parse_args():
    parser = argparse.ArgumentParser(description="5G NR Ground/LEO Multi-Scenario Runner")
    parser.add_argument(
        "--scenario",
        type=str,
        default="0",
        help="Scenario identifier: 0..7, scenario name, or 'all'",
    )
    parser.add_argument(
        "--timeout",
        type=int,
        default=35,
        help="Max seconds to wait for PDU session establishment (default: 35s)",
    )
    parser.add_argument(
        "--ping-count",
        type=int,
        default=5,
        help="Number of ping ICMP packets to send (default: 5)",
    )
    parser.add_argument(
        "--ratio",
        type=str,
        default=None,
        help="Override mr-dc.yml DL/UL traffic_ratio (e.g. 1:1, 3:1, dup, 1:0, 0:1)",
    )
    parser.add_argument(
        "--isl-delay",
        type=str,
        default="2000us",
        help="ISL propagation delay for namespace topologies (default: 2000us)",
    )
    parser.add_argument(
        "--feeder-delay",
        type=str,
        default="0ms",
        help="Feeder link propagation delay for namespace topologies (default: 0ms)",
    )
    parser.add_argument(
        "--keep-alive",
        action="store_true",
        help="Keep processes running after test instead of cleaning up",
    )
    return parser.parse_args()


def is_netns_scenario(cu_cp_cfg_path: str) -> bool:
    """Detect whether a scenario uses IP Network Namespaces (10.20.0.10) vs Loopback (127.0.x.x)."""
    try:
        with open(cu_cp_cfg_path, "r") as f:
            cfg = yaml.safe_load(f) or {}
        f1_bind = str(cfg.get("cu_cp", {}).get("f1ap", {}).get("bind_addrs", ""))
        return f1_bind.startswith("10.20.")
    except Exception:
        return False


def cleanup(use_netns: bool = False):
    """Kill all lingering simulation processes and restore network/terminal state."""
    cleanup_sh = os.path.join(BASE_DIR, "scripts/cleanup.sh")
    if os.path.exists(cleanup_sh):
        subprocess.run(f"sudo bash {cleanup_sh} >/dev/null 2>&1 || true", shell=True)
    else:
        subprocess.run("sudo pkill -9 -x ocucp ocuup odu srsue >/dev/null 2>&1 || true", shell=True)
    if use_netns and os.path.exists(CLEANUP_ISL_SCRIPT):
        subprocess.run(f"sudo bash {CLEANUP_ISL_SCRIPT} >/dev/null 2>&1 || true", shell=True)
    subprocess.run("stty sane 2>/dev/null || true", shell=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(1)


def setup_environment(use_netns: bool, isl_delay: str, feeder_delay: str):
    """Ensure Open5GS DB subscribers, loopback aliases, and network namespaces exist."""
    subprocess.run(
        f"sudo {DBCTL_BIN} add 999700123456780 00112233445566778899aabbccddeeff 63BFA50EE6523365FF14C1F45F88737D || true",
        shell=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    subprocess.run(
        f"sudo {DBCTL_BIN} add 999700123456781 00112233445566778899aabbccddeeff 63BFA50EE6523365FF14C1F45F88737D || true",
        shell=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )

    if use_netns:
        print(f"[*] Provisioning ISL IP Network Namespaces (ISL={isl_delay}, Feeder={feeder_delay})...")
        subprocess.run(f"sudo bash {SETUP_ISL_SCRIPT} {isl_delay} {feeder_delay}", shell=True, check=True)
    else:
        # Ensure Open5GS AMF & loopback aliases exist on lo
        for addr in ["127.0.0.5/8", "127.0.10.1/8", "127.0.10.2/8", "127.0.10.3/8", "127.0.20.1/8", "127.0.20.2/8"]:
            subprocess.run(f"sudo ip addr add {addr} dev lo 2>/dev/null || true", shell=True)

    # UE network namespace
    subprocess.run("sudo ip netns add ue_mn || true", shell=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run("sudo ip netns exec ue_mn ip link set lo up || true", shell=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def apply_mrdc_ratio(scen_dir: str, ratio_str: str):
    """Update traffic_ratio in the scenario's co-located mr-dc.yml."""
    policy_path = os.path.join(scen_dir, "mr-dc.yml")
    if os.path.exists(policy_path):
        with open(policy_path, "r") as f:
            data = yaml.safe_load(f) or {}
    else:
        data = {}

    if "ue-imei" not in data or not isinstance(data["ue-imei"], dict):
        data["ue-imei"] = {
            "356938035643809": {"DL": {"traffic_ratio": ratio_str}, "UL": {"traffic_ratio": ratio_str}},
            "353490069873319": {"DL": {"traffic_ratio": ratio_str}, "UL": {"traffic_ratio": ratio_str}},
        }
    else:
        for imei_cfg in data["ue-imei"].values():
            if isinstance(imei_cfg, dict):
                imei_cfg.setdefault("DL", {})["traffic_ratio"] = ratio_str
                imei_cfg.setdefault("UL", {})["traffic_ratio"] = ratio_str

    with open(policy_path, "w") as f:
        yaml.dump(data, f, default_flow_style=False, sort_keys=False)


def diagnose_failure(scenario_name: str) -> str:
    """Inspect node logs to identify root cause of failure."""
    reasons = []
    ue_log = "/tmp/run_ue.log"
    du1_log = f"/tmp/{scenario_name}_du1.log"
    du2_log = f"/tmp/{scenario_name}_du2.log"
    cucp_log = f"/tmp/{scenario_name}_cu_cp.log"

    if os.path.exists(ue_log):
        with open(ue_log, "r", errors="ignore") as f:
            u_lines = f.read()
            if "RA procedure failed" in u_lines or "Random Access Response (RAR) timeout" in u_lines:
                reasons.append("UE Random Access (PRACH) timed out")
            if "RRC Setup Request timed out" in u_lines:
                reasons.append("RRC Setup timed out on Master Cell")
            if "Failed to synchronize to cell" in u_lines:
                reasons.append("UE PHY failed to detect PSS/SSS")

    for du_name, du_file in [("DU1", du1_log), ("DU2", du2_log)]:
        if os.path.exists(du_file):
            with open(du_file, "r", errors="ignore") as f:
                d_lines = f.read()
                if "F1 Setup Request failed" in d_lines or "Connection refused" in d_lines:
                    reasons.append(f"{du_name} failed F1-C connection to CU-CP")

    if os.path.exists(cucp_log):
        with open(cucp_log, "r", errors="ignore") as f:
            c_lines = f.read()
            if "AMF connection failed" in c_lines or "SCTP connect error" in c_lines:
                reasons.append("CU-CP failed SCTP connection to Open5GS AMF")
            if "E1 Setup timeout" in c_lines:
                reasons.append("E1AP connection between CU-CP and CU-UP timed out")

    if not reasons:
        return "PDU Session establishment timed out (tun_srsue did not receive an IPv4 address within deadline)"
    return " | ".join(reasons)


def run_single_scenario(
    scenario_key: str,
    timeout: int,
    ping_count: int,
    keep_alive: bool,
    ratio: str | None = None,
    isl_delay: str = "2000us",
    feeder_delay: str = "0ms",
) -> dict:
    if scenario_key not in SCENARIO_MAP:
        raise ValueError(f"Unknown scenario: {scenario_key}")

    scenario_name = SCENARIO_MAP[scenario_key]
    scen_dir = os.path.join(SCENARIOS_DIR, scenario_name)

    cu_cp_cfg = os.path.join(scen_dir, "cu_cp.yml")
    cu_up_cfg = os.path.join(scen_dir, "cu_up.yml")
    du1_cfg = os.path.join(scen_dir, "du1.yml")
    du2_cfg = os.path.join(scen_dir, "du2.yml")

    use_netns = is_netns_scenario(cu_cp_cfg)
    mode_label = "IP Namespaces + ISL" if use_netns else "Loopback"

    print("\n" + "=" * 75)
    print(f"[*] RUNNING SCENARIO TEST: {scenario_name}")
    print(f"[*] Network Mode:          {mode_label}")
    print(f"[*] Configuration Path:    {scen_dir}")
    print("=" * 75 + "\n")

    cleanup(use_netns)
    setup_environment(use_netns, isl_delay, feeder_delay)

    if ratio:
        apply_mrdc_ratio(scen_dir, ratio.strip())
        print(f"[*] Applied mr-dc.yml override ratio: {ratio.strip()}")

    result = {
        "scenario": scenario_name,
        "mode": mode_label,
        "pdu_connected": False,
        "ip_address": None,
        "ping_success": False,
        "ping_stats": None,
        "duration_sec": 0,
        "diagnosis": "None",
    }

    start_time = time.time()

    try:
        ns_cucp = "sudo ip netns exec ns_sat_cu " if use_netns else "sudo "
        ns_du1 = "sudo ip netns exec ns_ground " if use_netns else "sudo "
        ns_du2 = "sudo ip netns exec ns_sat_du " if use_netns else "sudo "

        print("[Phase 1/4] Starting RAN Infrastructure Nodes...")
        print("  -> [1/4] Starting CU-CP...")
        subprocess.Popen(
            f"tail -f /dev/null | {ns_cucp}{OCUDU_BIN}/cu_cp/ocucp -c {cu_cp_cfg} > /tmp/{scenario_name}_cu_cp.log 2>&1",
            shell=True,
        )
        time.sleep(2)

        print("  -> [2/4] Starting CU-UP...")
        subprocess.Popen(
            f"tail -f /dev/null | {ns_cucp}{OCUDU_BIN}/cu_up/ocuup -c {cu_up_cfg} > /tmp/{scenario_name}_cu_up.log 2>&1",
            shell=True,
        )
        time.sleep(1)

        print("  -> [3/4] Starting DU1...")
        subprocess.Popen(
            f"tail -f /dev/null | {ns_du1}{OCUDU_BIN}/du/odu -c {du1_cfg} --gnb_du_id 1 > /tmp/{scenario_name}_du1.log 2>&1",
            shell=True,
        )
        time.sleep(3)

        print("  -> [4/4] Starting DU2...")
        subprocess.Popen(
            f"tail -f /dev/null | {ns_du2}{OCUDU_BIN}/du/odu -c {du2_cfg} --gnb_du_id 2 > /tmp/{scenario_name}_du2.log 2>&1",
            shell=True,
        )
        time.sleep(6)

        print("\n[Phase 2/4] Launching Monolithic Dual-Path srsUE...")
        ue_mn_cfg = os.path.join(scen_dir, "ue_mn.conf")
        ue_sn_cfg = os.path.join(scen_dir, "ue_sn.conf")
        sn_env = f"SRSUE_SN_CONFIG={ue_sn_cfg} " if os.path.exists(ue_sn_cfg) else ""
        ue_cmd = f"tail -f /dev/null | sudo {sn_env}{SRSRAN_BIN} {ue_mn_cfg} > /tmp/run_ue.log 2>&1"
        subprocess.Popen(ue_cmd, shell=True, stdin=subprocess.DEVNULL)

        print(f"[*] Waiting for PDU session establishment (timeout {timeout}s)...")
        connected = False
        assigned_ip = None

        for sec in range(1, timeout + 1):
            chk = subprocess.run(
                "sudo ip netns exec ue_mn ip addr show dev tun_srsue 2>/dev/null",
                shell=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                universal_newlines=True,
            )
            m = re.search(r"inet\s+([0-9.]+)", chk.stdout)
            if m:
                connected = True
                assigned_ip = m.group(1)
                print(f"  [+] SUCCESS: PDU Session established at {sec}s! IP: {assigned_ip}\n")
                break
            time.sleep(1)

        result["pdu_connected"] = connected
        result["ip_address"] = assigned_ip

        if connected:
            time.sleep(2)
            print("[Phase 3/4] Executing ICMP Ping Verification...")
            print(f"[*] Sending {ping_count} packets to UPF gateway (10.45.0.1)...\n")
            ping_res = subprocess.run(
                f"sudo ip netns exec ue_mn ping 10.45.0.1 -c {ping_count}",
                shell=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                universal_newlines=True,
            )
            ping_out = ping_res.stdout
            print(ping_out.strip() + "\n")

            loss_match = re.search(r"(\d+)% packet loss", ping_out)
            rtt_match = re.search(r"rtt min/avg/max/mdev = ([0-9.]+)/([0-9.]+)/([0-9.]+)/([0-9.]+)\s+ms", ping_out)

            loss_pct = int(loss_match.group(1)) if loss_match else 100
            if loss_pct < 100:
                result["ping_success"] = True
                if rtt_match:
                    result["ping_stats"] = {
                        "loss_pct": loss_pct,
                        "min_ms": float(rtt_match.group(1)),
                        "avg_ms": float(rtt_match.group(2)),
                        "max_ms": float(rtt_match.group(3)),
                        "mdev_ms": float(rtt_match.group(4)),
                    }
            else:
                result["diagnosis"] = "PDU Session established but ICMP ping experienced 100% packet loss to 10.45.0.1"
        else:
            result["diagnosis"] = diagnose_failure(scenario_name)
            print(f"  [-] FAILED: {result['diagnosis']}\n")

    finally:
        result["duration_sec"] = round(time.time() - start_time, 2)
        if not keep_alive:
            print("[Phase 4/4] Cleaning up scenario processes...")
            cleanup(use_netns)
            print("[+] Teardown completed successfully.\n")

    return result


def main():
    subprocess.run("stty sane 2>/dev/null || true", shell=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    args = parse_args()

    scenarios_to_run = ["0", "1", "2", "3", "4", "5", "6", "7"] if args.scenario.lower() == "all" else [args.scenario]

    results = []
    for sc in scenarios_to_run:
        res = run_single_scenario(
            scenario_key=sc,
            timeout=args.timeout,
            ping_count=args.ping_count,
            keep_alive=args.keep_alive,
            ratio=args.ratio,
            isl_delay=args.isl_delay,
            feeder_delay=args.feeder_delay,
        )
        if not res["pdu_connected"] and not args.keep_alive:
            print(f"[*] Retrying {res['scenario']} after transient startup timeout...")
            time.sleep(3)
            res = run_single_scenario(
                scenario_key=sc,
                timeout=args.timeout,
                ping_count=args.ping_count,
                keep_alive=args.keep_alive,
                ratio=args.ratio,
                isl_delay=args.isl_delay,
                feeder_delay=args.feeder_delay,
            )
        results.append(res)
        time.sleep(2)

    print("\n" + "=" * 92)
    print("                      SIMULATION TEST SUMMARY REPORT")
    print("=" * 92)
    fmt = "  {:<35} | {:<19} | {:<11} | {:<10} | {:<6}"
    print(fmt.format("Scenario", "Mode", "PDU Session", "Avg RTT", "Status"))
    print("  " + "-" * 88)

    for r in results:
        pdu_str = "CONNECTED" if r["pdu_connected"] else "FAILED"
        rtt_str = f"{r['ping_stats']['avg_ms']:.2f} ms" if r.get("ping_stats") else "N/A"
        status_str = "PASS" if r["ping_success"] else "FAIL"
        print(fmt.format(r["scenario"], r["mode"], pdu_str, rtt_str, status_str))
    print("=" * 92 + "\n")


if __name__ == "__main__":
    main()
