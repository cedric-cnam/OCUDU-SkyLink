#!/usr/bin/env python3
"""
Autonomous Multi-Connectivity Switching Controller for 5G TN-NTN.

Monitors primary (Terrestrial DU1) link health and automatically controls
traffic redirection by updating the scenario's mr-dc.yml policy file:
  - When Terrestrial path is healthy: sets DL/UL traffic_ratio to 1:0 (Terrestrial, low latency).
  - When Terrestrial path fails/degrades: automatically switches to 0:1 (Satellite failover).
  - When Terrestrial path recovers: automatically restores 1:0 (Terrestrial failback).
"""

import argparse
import os
import subprocess
import time
import yaml

BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_POLICY_FILE = os.path.join(BASE_DIR, "scenarios/scenario5_cul_d1g_d2l/mr-dc.yml")
GATEWAY_IP = "10.45.0.1"
CHECK_INTERVAL_SEC = 2
FAIL_THRESHOLD = 2     # Consecutive failures to trigger switch to satellite
RECOVER_THRESHOLD = 2  # Consecutive successes to trigger restore to terrestrial


def parse_args():
    parser = argparse.ArgumentParser(description="Autonomous TN-NTN Multi-Connectivity Controller")
    parser.add_argument(
        "--policy-file",
        type=str,
        default=DEFAULT_POLICY_FILE,
        help="Path to the mr-dc.yml policy file watched by CU-UP and srsUE",
    )
    parser.add_argument(
        "--gateway",
        type=str,
        default=GATEWAY_IP,
        help="UPF gateway IP reachable from UE namespace ue_mn (default: 10.45.0.1)",
    )
    parser.add_argument(
        "--interval",
        type=float,
        default=CHECK_INTERVAL_SEC,
        help="Health check probe interval in seconds (default: 2)",
    )
    return parser.parse_args()


def set_ratio(policy_file: str, ratio_str: str):
    if os.path.exists(policy_file):
        with open(policy_file, "r") as f:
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

    with open(policy_file, "w") as f:
        yaml.dump(data, f, default_flow_style=False, sort_keys=False)


def check_terrestrial_health(gateway_ip: str) -> bool:
    cmd = f"sudo ip netns exec ue_mn ping -c 1 -W 1 {gateway_ip}"
    res = subprocess.run(cmd, shell=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    return res.returncode == 0


def run_controller():
    args = parse_args()

    print("\n" + "=" * 70)
    print("       5G TN-NTN AUTONOMOUS DYNAMIC SWITCHING CONTROLLER")
    print("=" * 70)
    print(f"  Target UPF Gateway: {args.gateway}")
    print(f"  Active Policy File: {args.policy_file}")
    print("  Redirection Policy: Terrestrial Priority with Auto-Satellite Failover")
    print("=" * 70 + "\n")

    current_mode = "1:0"
    set_ratio(args.policy_file, current_mode)
    print(f"[*] Initial Active Path: Terrestrial DU1 ({current_mode})\n")

    consecutive_fails = 0
    consecutive_success = 0

    try:
        while True:
            healthy = check_terrestrial_health(args.gateway)
            timestamp = time.strftime("%H:%M:%S")

            if healthy:
                consecutive_fails = 0
                consecutive_success += 1
                if current_mode != "1:0" and consecutive_success >= RECOVER_THRESHOLD:
                    print(f"\n[{timestamp}] >>> [AUTO-RESTORE] Terrestrial link recovered! Switching to DU1 (1:0)... <<<\n")
                    current_mode = "1:0"
                    set_ratio(args.policy_file, current_mode)
                else:
                    print(f"[{timestamp}] [HEALTHY] Terrestrial link active & responsive (Mode: {current_mode})")
            else:
                consecutive_success = 0
                consecutive_fails += 1
                if current_mode != "0:1" and consecutive_fails >= FAIL_THRESHOLD:
                    print(f"\n[{timestamp}] >>> [AUTO-FAILOVER] Terrestrial link lost/degraded! Switching to Satellite DU2 (0:1)... <<<\n")
                    current_mode = "0:1"
                    set_ratio(args.policy_file, current_mode)
                else:
                    print(f"[{timestamp}] [ALERT] Probe failed ({consecutive_fails}/{FAIL_THRESHOLD})")

            time.sleep(args.interval)

    except KeyboardInterrupt:
        subprocess.run("stty sane 2>/dev/null || true", shell=True)
        print("\n\n[+] Stopping autonomous controller. Exiting cleanly.\n")


if __name__ == "__main__":
    subprocess.run("stty sane 2>/dev/null || true", shell=True)
    run_controller()
