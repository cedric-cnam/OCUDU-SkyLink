#!/usr/bin/env python3
"""
Scenario Configuration Generator for Ground & LEO 5G NR Multi-Connectivity Architectures.

Generates self-contained, reproducible YAML configuration files and mr-dc.yml policies for:
  Scenario 0: CU_g D1_g D2_g (Ground CU, Ground DU1, Ground DU2) - Loopback
  Scenario 1: CU_g D1_g D2_L (Ground CU, Ground DU1, LEO Satellite DU2) - Loopback
  Scenario 2: CU_g D1_L D2_L (Ground CU, LEO Satellite DU1, LEO Satellite DU2) - Loopback
  Scenario 3: CU_L D1_g D2_g (LEO Onboard CU, Ground DU1, Ground DU2) - Loopback
  Scenario 4: CU_L D1_L D2_L (LEO Onboard CU, LEO Satellite DU1, LEO Satellite DU2) - Loopback
  Scenario 5: CU_L D1_g D2_L (LEO Onboard CU, Ground DU1, LEO Satellite DU2) - IP Namespaces + ISL
"""

import os
import yaml

BASE_DIR = "/root/internship-repo/project"
SCENARIOS_DIR = os.path.join(BASE_DIR, "scenarios")

# LEO Orbital & Channel Constants (600-800 km altitude, 750 km slant range)
LEO_ALTITUDE_KM = 600.0
LEO_ONE_WAY_DELAY_MS = 7.0  # 7 ms one-way slant delay (14 ms RTT)
BASE_SRATE_HZ = 23.04e6
LEO_RX_OFFSET_SAMPLES = int((LEO_ONE_WAY_DELAY_MS / 1000.0) * BASE_SRATE_HZ)  # 161,280 samples
LEO_K_OFFSET = 14  # 14 slots for RTT scheduling offset (7ms slant delay = 14ms RTT at 15kHz SCS)

DEFAULT_EPHEMERIS_ECEF = {
    "pos_x": -28105880,
    "pos_y": 31509747,
    "pos_z": -1691895,
    "vel_x": 34,
    "vel_y": 9,
    "vel_z": -385,
}

DEFAULT_MR_DC_POLICY = """# MR-DC Real-time Multi-Connectivity Policy Configuration
#
# Configures downlink (DL) routing at CU-UP and uplink (UL) routing at srsRAN_UE.
# Supported ratios:
#   "dup" - Duplication mode (URLLC packet duplication over both paths)
#   "1:0" - Primary path only (Terrestrial / MN / DU1)
#   "0:1" - Secondary path only (Satellite / SN / DU2)
#   "3:1", "1:1", "N:M" - Weighted round-robin split between Path 1 and Path 2

ue-imei:
  "356938035643809":
    DL:
      traffic_ratio: "3:1"
    UL:
      traffic_ratio: "0:1"
  "353490069873319":
    DL:
      traffic_ratio: "3:1"
    UL:
      traffic_ratio: "0:1"
"""


def empty_isls() -> dict:
    return {
        "N": "",
        "N-Delay": 0,
        "E": "",
        "E-Delay": 0,
        "S": "",
        "S-Delay": 0,
        "W": "",
        "W-Delay": 0,
    }


SCENARIO_SPECS = {
    "scenario0_cug_d1g_d2g": {
        "title": "Scenario 0: CU_g D1_g D2_g",
        "desc": "Baseline Terrestrial: Ground CU managing two Terrestrial DUs (Pure TN-TN Dual Connectivity)",
        "cu": "g",
        "d1": "g",
        "d2": "g",
        "netns": False,
        "cu_isls": None,
        "d1_sat_id": None,
        "d1_isls": None,
        "d2_sat_id": None,
        "d2_isls": None,
    },
    "scenario1_cug_d1g_d2l": {
        "title": "Scenario 1: CU_g D1_g D2_L",
        "desc": "Ground CU managing Ground DU1 (TN) and LEO Satellite DU2 (NTN)",
        "cu": "g",
        "d1": "g",
        "d2": "L",
        "netns": False,
        "cu_isls": None,
        "d1_sat_id": None,
        "d1_isls": None,
        "d2_sat_id": "SAT-DU-01",
        "d2_isls": empty_isls(),
    },
    "scenario2_cug_d1l_d2l": {
        "title": "Scenario 2: CU_g D1_L D2_L",
        "desc": "Ground CU managing two orbiting LEO Satellite DUs (Dual-Satellite Diversity)",
        "cu": "g",
        "d1": "L",
        "d2": "L",
        "netns": False,
        "cu_isls": None,
        "d1_sat_id": None,
        "d1_isls": None,
        "d2_sat_id": "SAT-DU-01",
        "d2_isls": empty_isls(),
    },
    "scenario3_cul_d1g_d2g": {
        "title": "Scenario 3: CU_L D1_g D2_g",
        "desc": "LEO Onboard CU managing two Terrestrial DUs on Ground (Feeder link backhaul)",
        "cu": "L",
        "d1": "g",
        "d2": "g",
        "netns": False,
        "cu_sat_id": "SAT-CU-01",
        "cu_isls": empty_isls(),
        "d1_sat_id": None,
        "d1_isls": None,
        "d2_sat_id": None,
        "d2_isls": None,
    },
    "scenario4_cul_d1l_d2l": {
        "title": "Scenario 4: CU_L D1_L D2_L",
        "desc": "Fully Spaceborne Constellation: LEO CU managing two LEO Satellite DUs (Autonomous Space RAN)",
        "cu": "L",
        "d1": "L",
        "d2": "L",
        "netns": False,
        "cu_sat_id": "SAT-CU-01",
        "cu_isls": {**empty_isls(), "S": "SAT-DU-01", "S-Delay": 2000},
        "d1_sat_id": None,
        "d1_isls": None,
        "d2_sat_id": "SAT-DU-01",
        "d2_isls": {**empty_isls(), "N": "SAT-CU-01", "N-Delay": 2000},
    },
    "scenario5_cul_d1g_d2l": {
        "title": "Scenario 5: CU_L D1_g D2_L",
        "desc": "Hybrid Space-Ground with IP Namespaces & ISL: LEO CU (SAT-CU-01), Ground DU1, LEO DU2 (SAT-DU-01)",
        "cu": "L",
        "d1": "g",
        "d2": "L",
        "netns": True,
        "cu_sat_id": "SAT-CU-01",
        "cu_isls": {**empty_isls(), "S": "SAT-DU-01", "S-Delay": 2000},
        "d1_sat_id": None,
        "d1_isls": None,
        "d2_sat_id": "SAT-DU-01",
        "d2_isls": {**empty_isls(), "N": "SAT-CU-01", "N-Delay": 2000},
    },
}


def build_cu_cp_config(spec: dict, scenario_name: str) -> dict:
    cu_mode = spec["cu"]
    is_leo = cu_mode == "L"
    use_netns = spec["netns"]
    rrc_guard = 12800 if is_leo else 5000
    pdu_timeout = 30 if is_leo else 10
    node_name = "ocucp_leo01" if is_leo else "ocucp01"

    amf_addr = "10.53.0.10" if use_netns else "127.0.0.5"
    amf_bind = "10.53.0.30" if use_netns else "127.0.0.1"
    e1_bind = "10.20.0.10" if use_netns else "127.0.20.1"
    f1_bind = "10.20.0.10" if use_netns else "127.0.10.1"

    cfg = {}
    if is_leo:
        cfg["ntn"] = {
            "sat_id": spec.get("cu_sat_id", "SAT-CU-01"),
            "ephemeris_info_ecef": dict(DEFAULT_EPHEMERIS_ECEF),
            "ISLs": dict(spec["cu_isls"] or empty_isls()),
        }

    cfg["ran_node_name"] = node_name
    cfg["cu_cp"] = {
        "request_pdu_session_timeout": pdu_timeout,
        "inactivity_timer": 7200,
        "amf": {
            "addrs": amf_addr,
            "bind_addrs": amf_bind,
            "supported_tracking_areas": [
                {
                    "tac": 1,
                    "plmn_list": [
                        {"plmn": "99970", "tai_slice_support_list": [{"sst": 1}]}
                    ],
                }
            ],
        },
        "e1ap": {"bind_addrs": e1_bind},
        "f1ap": {"bind_addrs": f1_bind},
        "rrc": {"rrc_procedure_guard_time_ms": rrc_guard},
    }
    cfg["log"] = {
        "filename": f"/tmp/{scenario_name}_cu_cp.log",
        "all_level": "debug",
    }
    cfg["qos"] = [
        {
            "five_qi": 9,
            "pdcp": {
                "tx": {
                    "sn": 18,
                    "discard_timer": -1,
                    "status_report_required": False,
                },
                "rx": {
                    "sn": 18,
                    "t_reordering": 100,
                    "out_of_order_delivery": False,
                },
            },
            "f1u_cu_up": {"backoff_timer": 5},
            "f1u_du": {"backoff_timer": 5},
            "rlc": {
                "mode": "am",
                "am": {
                    "tx": {
                        "sn": 18,
                        "t-poll-retransmit": 100,
                        "max-retx-threshold": 32,
                        "poll-pdu": -1,
                        "poll-byte": -1,
                        "queue-size": 16384,
                        "queue-bytes": 6172672,
                    },
                    "rx": {
                        "sn": 18,
                        "t-reassembly": 15,
                        "t-status-prohibit": 10,
                    },
                },
            },
        }
    ]
    return cfg


def build_cu_up_config(spec: dict, scenario_name: str) -> dict:
    is_leo = spec["cu"] == "L"
    use_netns = spec["netns"]

    e1_bind = "10.20.0.10" if use_netns else "127.0.20.2"
    e1_peer = "10.20.0.10" if use_netns else "127.0.20.1"
    ngu_bind = "10.53.0.30" if use_netns else "127.0.0.1"
    f1u_bind = "10.20.0.10" if use_netns else "127.0.10.1"

    cfg = {}
    if is_leo:
        cfg["ntn"] = {
            "sat_id": spec.get("cu_sat_id", "SAT-CU-01"),
            "ephemeris_info_ecef": dict(DEFAULT_EPHEMERIS_ECEF),
            "ISLs": dict(spec["cu_isls"] or empty_isls()),
        }

    cfg["cu_up"] = {
        "plmn_list": ["99970"],
        "e1ap": {
            "gateways": [{"bind_addrs": e1_bind, "addrs": e1_peer}]
        },
        "ngu": {"socket": [{"bind_addr": ngu_bind}]},
        "f1u": {"socket": [{"bind_addr": f1u_bind}]},
    }
    cfg["log"] = {
        "filename": f"/tmp/{scenario_name}_cu_up.log",
        "all_level": "debug",
    }
    return cfg


def build_du_config(
    du_id: int,
    mode: str,
    scenario_name: str,
    tx_port: int,
    rx_port: int,
    bind_ip: str,
    f1ap_peer_ip: str,
    zmq_tx_ip: str,
    zmq_rx_ip: str,
    sat_id: str | None = None,
    isls: dict | None = None,
) -> dict:
    band = 3 if du_id == 1 else 2
    dl_arfcn = 368500 if du_id == 1 else 386000
    device_args = f"tx_port=tcp://{zmq_tx_ip}:{tx_port},rx_port=tcp://{zmq_rx_ip}:{rx_port},base_srate=23.04e6"
    if mode == "L" and du_id == 2:
        device_args += f",rx_offset={LEO_RX_OFFSET_SAMPLES}"

    cfg = {
        "gnb_du_id": du_id,
        "f1ap": {"addrs": f1ap_peer_ip, "bind_addrs": bind_ip},
        "f1u": {"socket": [{"bind_addr": bind_ip}]},
        "ru_sdr": {
            "device_driver": "zmq",
            "device_args": device_args,
            "srate": 23.04,
            "tx_gain": 0,
            "rx_gain": 0,
        },
        "cell_cfg": {
            "sector_id": du_id,
            "dl_arfcn": dl_arfcn,
            "band": band,
            "channel_bandwidth_MHz": 20,
            "common_scs": 15,
            "plmn": "99970",
            "tac": 1,
            "pci": du_id,
            "pdcch": {
                "common": {"ss0_index": 0, "coreset0_index": 12},
                "dedicated": {
                    "ss2_type": "ue_dedicated",
                    "dci_format_0_1_and_1_1": True,
                },
            },
            "prach": {
                "prach_config_index": 1,
                "total_nof_ra_preambles": 64,
                "nof_ssb_per_ro": 1,
                "nof_cb_preambles_per_ssb": 64,
                "preamble_trans_max": 20,
            },
            "pdsch": {
                "mcs_table": "qam256",
                "min_ue_mcs": 25,
                "max_ue_mcs": 26,
                "nof_harqs": 16,
            },
            "pusch": {
                "mcs_table": "qam256",
                "max_ue_mcs": 28,
                "nof_harqs": 16,
            },
        },
        "log": {
            "filename": f"/tmp/{scenario_name}_du{du_id}.log",
            "all_level": "debug",
        },
    }

    if mode == "L" and du_id == 2:
        cfg["cell_cfg"]["pdsch"]["max_nof_harq_retxs"] = 0
        cfg["cell_cfg"]["pusch"]["max_nof_harq_retxs"] = 0
        cfg["cell_cfg"]["prach"]["ra_resp_window"] = 40
        cfg["cell_cfg"]["prach"]["max_msg3_harq_retx"] = 0
        ntn_block = {}
        if sat_id:
            ntn_block["sat_id"] = sat_id
        if isls is not None:
            ntn_block["ISLs"] = dict(isls)
        ntn_block["cell_specific_koffset"] = LEO_K_OFFSET
        ntn_block["epoch_timestamp"] = "2026-01-01T00:00:00"
        ntn_block["ta_info"] = {"ta_common": 0}
        ntn_block["ephemeris_info_ecef"] = dict(DEFAULT_EPHEMERIS_ECEF)
        cfg["cell_cfg"]["ntn"] = ntn_block
        cfg["cell_cfg"]["sib"] = {
            "si_window_length": 5,
            "si_sched_info": [
                {"si_period": 16, "sib_mapping": [2]},
                {"si_period": 16, "sib_mapping": [19], "si_window_position": 2},
            ],
            "sib2": {
                "q_hyst": 3,
                "thresh_serving_low_p": 0,
                "cell_reselection_priority": 6,
                "q_rx_lev_min": -70,
                "s_intra_search_p": 62,
                "t_reselection_nr": 1,
            },
        }
        cfg["cell_cfg"]["pucch"] = {"sr_period_ms": 320}
        cfg["cell_cfg"]["csi"] = {"csi_rs_period": 80}

    return cfg


def generate_all():
    os.makedirs(SCENARIOS_DIR, exist_ok=True)
    print(f"[*] Generating configuration files in: {SCENARIOS_DIR}\n")

    for scen_key, spec in SCENARIO_SPECS.items():
        scen_path = os.path.join(SCENARIOS_DIR, scen_key)
        os.makedirs(scen_path, exist_ok=True)

        print(f"=== Generating {spec['title']} ({scen_key}) ===")
        print(f"    Description: {spec['desc']}")

        use_netns = spec["netns"]
        f1_peer = "10.20.0.10" if use_netns else "127.0.10.1"
        du1_bind = "10.53.0.20" if use_netns else "127.0.10.2"
        du2_bind = "10.20.0.20" if use_netns else "127.0.10.3"
        du1_zmq_tx = "10.53.0.20" if use_netns else "127.0.0.1"
        du1_zmq_rx = "10.53.0.1" if use_netns else "127.0.0.1"
        du2_zmq_tx = "10.20.0.20" if use_netns else "127.0.0.1"
        du2_zmq_rx = "10.20.0.1" if use_netns else "127.0.0.1"

        # 1. CU-CP
        cu_cp_cfg = build_cu_cp_config(spec, scen_key)
        cu_cp_file = os.path.join(scen_path, "cu_cp.yml")
        with open(cu_cp_file, "w") as f:
            f.write(f"# {spec['title']} - CU-CP Configuration\n")
            f.write(f"# CU Location: {'LEO Satellite' if spec['cu'] == 'L' else 'Ground'}\n\n")
            yaml.dump(cu_cp_cfg, f, default_flow_style=False, sort_keys=False)

        # 2. CU-UP
        cu_up_cfg = build_cu_up_config(spec, scen_key)
        cu_up_file = os.path.join(scen_path, "cu_up.yml")
        with open(cu_up_file, "w") as f:
            f.write(f"# {spec['title']} - CU-UP Configuration\n\n")
            yaml.dump(cu_up_cfg, f, default_flow_style=False, sort_keys=False)

        # 3. DU1
        du1_cfg = build_du_config(
            du_id=1,
            mode=spec["d1"],
            scenario_name=scen_key,
            tx_port=2000,
            rx_port=2001,
            bind_ip=du1_bind,
            f1ap_peer_ip=f1_peer,
            zmq_tx_ip=du1_zmq_tx,
            zmq_rx_ip=du1_zmq_rx,
            sat_id=spec["d1_sat_id"],
            isls=spec["d1_isls"],
        )
        du1_file = os.path.join(scen_path, "du1.yml")
        with open(du1_file, "w") as f:
            f.write(f"# {spec['title']} - DU1 Configuration\n")
            f.write(f"# DU1 Location: {'LEO Satellite Anchor Beam' if spec['d1'] == 'L' else 'Ground (Terrestrial, 0 ms delay)'}\n\n")
            yaml.dump(du1_cfg, f, default_flow_style=False, sort_keys=False)

        # 4. DU2
        du2_cfg = build_du_config(
            du_id=2,
            mode=spec["d2"],
            scenario_name=scen_key,
            tx_port=3000,
            rx_port=3001,
            bind_ip=du2_bind,
            f1ap_peer_ip=f1_peer,
            zmq_tx_ip=du2_zmq_tx,
            zmq_rx_ip=du2_zmq_rx,
            sat_id=spec["d2_sat_id"],
            isls=spec["d2_isls"],
        )
        du2_file = os.path.join(scen_path, "du2.yml")
        with open(du2_file, "w") as f:
            f.write(f"# {spec['title']} - DU2 Configuration\n")
            f.write(f"# DU2 Location: {'LEO Satellite Secondary Payload (7 ms slant delay, SIB19)' if spec['d2'] == 'L' else 'Ground (Terrestrial, 0 ms delay)'}\n\n")
            yaml.dump(du2_cfg, f, default_flow_style=False, sort_keys=False)

        # 5. Co-located mr-dc.yml policy
        mrdc_file = os.path.join(scen_path, "mr-dc.yml")
        if not os.path.exists(mrdc_file):
            with open(mrdc_file, "w") as f:
                f.write(DEFAULT_MR_DC_POLICY)

        print(f"    [+] Updated: {scen_path}")

    # Also ensure scenario6 & scenario7 have mr-dc.yml
    for ref_scen in ["scenario6_cug_dug_duleo_all_params", "scenario7_cul_dug_duleo_all_params"]:
        ref_dir = os.path.join(SCENARIOS_DIR, ref_scen)
        if os.path.isdir(ref_dir):
            mrdc_file = os.path.join(ref_dir, "mr-dc.yml")
            if not os.path.exists(mrdc_file):
                with open(mrdc_file, "w") as f:
                    f.write(DEFAULT_MR_DC_POLICY)
                print(f"    [+] Created: {mrdc_file}")

    print("\n[SUCCESS] All scenario configurations updated successfully!")


if __name__ == "__main__":
    generate_all()
