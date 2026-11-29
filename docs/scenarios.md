# Scenarios

Eight pre-configured scenarios are included under `project/scenarios/`. Each scenario places `CU-CP`/`CU-UP`, `DU1` (Master Cell, Band n3), and `DU2` (Secondary Cell, Band n2) across Ground (`g`) and LEO Satellite (`L`) nodes.

## Scenario List

| ID | Directory | CU | DU1 (n3) | DU2 (n2) | Transport Mode |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `0` | `project/scenarios/scenario0_cug_d1g_d2g` | Ground | Ground | Ground | Loopback |
| `1` | `project/scenarios/scenario1_cug_d1g_d2l` | Ground | Ground | LEO (`SAT-DU-01`) | Loopback |
| `2` | `project/scenarios/scenario2_cug_d1l_d2l` | Ground | LEO | LEO (`SAT-DU-01`) | Loopback |
| `3` | `project/scenarios/scenario3_cul_d1g_d2g` | LEO (`SAT-CU-01`) | Ground | Ground | Loopback |
| `4` | `project/scenarios/scenario4_cul_d1l_d2l` | LEO (`SAT-CU-01`) | LEO | LEO (`SAT-DU-01`) | Loopback |
| `5` | `project/scenarios/scenario5_cul_d1g_d2l` | LEO (`SAT-CU-01`) | Ground | LEO (`SAT-DU-01`) | IP Namespaces + ISL |
| `6` | `project/scenarios/scenario6_cug_dug_duleo_all_params` | Ground | Ground | LEO (`SAT-DU-01`) | Loopback (full parameters) |
| `7` | `project/scenarios/scenario7_cul_dug_duleo_all_params` | LEO (`SAT-CU-01`) | Ground | LEO (`SAT-DU-01`) | Loopback (full parameters) |

## Files Inside Each Scenario

Every scenario directory is controlled purely through its YAML and `.conf` files:

- `cu_cp.yml` — CU-CP configuration (NGAP, E1AP, F1AP, QoS bearers, and optional `ntn:` topology/ISLs)
- `cu_up.yml` — CU-UP configuration (E1AP, NG-U, F1-U, and optional `ntn:` topology/ISLs)
- `du1.yml` — Primary DU1 configuration (`gnb_du_id: 1`, Band n3, ARFCN `368500`, PCI `1`)
- `du2.yml` — Secondary DU2 configuration (`gnb_du_id: 2`, Band n2, ARFCN `386000`, PCI `2`, `cell_cfg.ntn:` ISL delays, `cell_specific_koffset`, SIB19)
- `ue_mn.conf` — Master UE settings (`IMSI 999700123456780`, `IMEI 353490069873319`, `tun_srsue` in `ue_mn`)
- `ue_sn.conf` — Secondary UE settings loaded via `SRSUE_SN_CONFIG` (`IMSI 999700123456781`, `IMEI 353490069873320`)
- `mr-dc.yml` — Per-IMEI downlink and uplink PDCP split/duplication policy

## Running a Scenario

```bash
# Single scenario
python3 project/scripts/run_scenario.py --scenario 0 --timeout 35 --ping-count 5
python3 project/scripts/run_scenario.py --scenario 5 --isl-delay 2000us --feeder-delay 5ms --ratio 3:1

# All scenarios (0 to 7)
python3 project/scripts/run_scenario.py --scenario all --timeout 35 --ping-count 3

# Keep nodes running for interactive testing or live mr-dc.yml edits
python3 project/scripts/run_scenario.py --scenario 5 --keep-alive
```

To reset all `scenario0`–`scenario5` YAML files back to defaults:

```bash
python3 project/scripts/generate_scenarios.py
```
