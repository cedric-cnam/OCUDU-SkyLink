# Manual Setup: IP Network Namespaces and Loopback

All scenarios can be launched directly from their YAML and `.conf` files without modifying source code. Choose either **IP Network Namespaces + ISL** (`scenario5_cul_d1g_d2l`) or **Loopback** (`scenario0`–`4`, `6`–`7`).

## 1. Setup with IP Network Namespaces (`scenario5_cul_d1g_d2l`)

In this mode, `ocucp`, `ocuup`, and `odu` automatically parse the scenario YAML IP addresses (`apps/helpers/auto_netns.h`), create `ns_sat_cu`, `ns_sat_du`, and `ns_ground` with their virtual interfaces and `/32` routes, and enter their respective namespace via `setns()`. No manual namespace script or `ip netns exec` wrapper is needed.

### Start RAN nodes directly (root required for `setns` / `ip netns`)

```bash
SCEN=project/scenarios/scenario5_cul_d1g_d2l

# Optionally set OCUDU_FEEDER_DELAY=5ms on ocucp to add tc netem feeder delay
sudo ./project/ocudu/build/apps/cu_cp/ocucp -c $SCEN/cu_cp.yml &
sudo ./project/ocudu/build/apps/cu_up/ocuup -c $SCEN/cu_up.yml &
sudo ./project/ocudu/build/apps/du/odu -c $SCEN/du1.yml --gnb_du_id 1 &
sudo ./project/ocudu/build/apps/du/odu -c $SCEN/du2.yml --gnb_du_id 2 &
```

### Start UE and run traffic

Wait ~5 seconds after DU2 starts, then start `srsue` with both UE configs:

```bash
sudo SRSUE_SN_CONFIG=$SCEN/ue_sn.conf ./project/srsRAN_4G/build/srsue/src/srsue $SCEN/ue_mn.conf
```

Verify the PDU session and run ping / iperf3:

```bash
sudo ip netns exec ue_mn ip addr show dev tun_srsue
sudo ip netns exec ue_mn ping 10.45.0.1 -c 5
```

### Clean up processes and namespaces

```bash
sudo bash project/scripts/cleanup.sh
```

## 2. Setup with Loopback (`scenario0`–`4`, `6`–`7`)

In Loopback mode, every node binds to its `127.0.x.x` address on `lo`, and OCUDU automatically ensures required `lo` aliases and `ue_mn` exist on startup:

```bash
SCEN=project/scenarios/scenario4_cul_d1l_d2l

sudo ./project/ocudu/build/apps/cu_cp/ocucp -c $SCEN/cu_cp.yml &
sleep 2
sudo ./project/ocudu/build/apps/cu_up/ocuup -c $SCEN/cu_up.yml &
sleep 1
sudo ./project/ocudu/build/apps/du/odu -c $SCEN/du1.yml --gnb_du_id 1 &
sleep 3
sudo ./project/ocudu/build/apps/du/odu -c $SCEN/du2.yml --gnb_du_id 2 &
sleep 6

sudo SRSUE_SN_CONFIG=$SCEN/ue_sn.conf ./project/srsRAN_4G/build/srsue/src/srsue $SCEN/ue_mn.conf
```

## 3. Customizing a Scenario via Config Files

To build a custom setup, copy any scenario directory (for example `project/scenarios/scenario5_cul_d1g_d2l/`) and edit only its YAML files:

- Set ISL neighbors and microsecond delays in `du2.yml` (`cell_cfg.ntn.ISLs`), `cu_cp.yml` (`ntn.ISLs`), and `cu_up.yml` (`ntn.ISLs`).
- Set Rel-17 NTN timing (`cell_specific_koffset`, `ta_info`, `ephemeris_info_ecef`, `sib`) in `du2.yml`.
- Set DL and UL traffic split/duplication ratios per IMEI in `mr-dc.yml`.

Validate modified configs before launching:

```bash
./project/ocudu/build/apps/cu_cp/ocucp -c <custom_dir>/cu_cp.yml --dryrun
./project/ocudu/build/apps/cu_up/ocuup -c <custom_dir>/cu_up.yml --dryrun
./project/ocudu/build/apps/du/odu -c <custom_dir>/du1.yml --dryrun
./project/ocudu/build/apps/du/odu -c <custom_dir>/du2.yml --dryrun
```
