# Traffic Steering Policy (`mr-dc.yml`)

Downlink (CU-UP PDCP) and Uplink (UE PDCP) traffic splitting and duplication across `DU1` and `DU2` are controlled via `mr-dc.yml` inside each scenario directory.

## File Format

Edit `mr-dc.yml` directly for each target UE IMEI:

```yaml
ue-imei:
  '356938035643809':
    DL:
      traffic_ratio: '3:1'
    UL:
      traffic_ratio: '3:1'
  '353490069873319':
    DL:
      traffic_ratio: '3:1'
    UL:
      traffic_ratio: '3:1'
```

## Supported `traffic_ratio` Values

| `traffic_ratio` | Mode | Behavior |
| :--- | :--- | :--- |
| `'-1'` (or `dup`) | PDCP Packet Duplication | Duplicates every PDCP PDU across both `DU1` (MN) and `DU2` (SN). |
| `'1:0'` | Primary Only (MN) | Sends 100% of traffic through `DU1`. |
| `'0:1'` | Secondary Only (SN) | Sends 100% of traffic through `DU2`. |
| `'N:M'` (e.g. `'3:1'`, `'1:1'`) | Weighted Split | Routes `N` packets via `DU1` and `M` packets via `DU2`. |

## Runtime Reload Behavior

Both CU-UP and `srsue` check the modification timestamp (`mtime`) of `mr-dc.yml` every **500 ms**. Updating `traffic_ratio` while a scenario is running applies the new policy immediately without restarting any process.

Search order used by nodes on startup:
1. `<scenario_dir>/mr-dc.yml` (same directory as the `-c` config file)
2. `./mr-dc.yml`
3. `project/scenarios/scenario5_cul_d1g_d2l/mr-dc.yml`, `project/mr-dc.yml`, `/tmp/mr-dc.yml`

If no entry matches the active IMEI, PDCP defaults to duplication (`-1`).

## Autonomous Failover Controller

`auto_switch_controller.py` monitors UPF gateway (`10.45.0.1`) reachability from `ue_mn` and rewrites `mr-dc.yml` automatically between `1:0` (healthy primary path) and `0:1` (failover to secondary satellite path):

```bash
python3 project/scripts/auto_switch_controller.py \
  --policy-file project/scenarios/scenario5_cul_d1g_d2l/mr-dc.yml \
  --gateway 10.45.0.1 \
  --interval 2
```

You can also override `mr-dc.yml` at launch time through `run_scenario.py`:

```bash
python3 project/scripts/run_scenario.py --scenario 5 --ratio 1:1
```
