# Manual Setup: IP Network Namespaces and Loopback

All scenarios can be launched directly from their YAML and `.conf` files without modifying source code. Choose either **IP Network Namespaces + ISL** (`scenario5_cul_d1g_d2l`) or **Loopback** (`scenario0`–`4`, `6`–`7`).

## 1. Setup with IP Network Namespaces (`scenario5_cul_d1g_d2l`)

In this mode, CU-CP and CU-UP run in `ns_sat_cu`, DU1 runs in `ns_ground`, and DU2 runs in `ns_sat_du`.

### Create namespaces and virtual links

```bash
# Arguments: [ISL_DELAY] [FEEDER_DELAY] (defaults: 2000us and 0ms)
sudo bash project/scripts/setup_isl_network.sh 2000us 5ms

# Check reachability across all namespace interfaces
sudo bash project/scripts/verify_isl_network.sh
```

### Start RAN nodes in their namespaces

```bash
SCEN=/root/internship-repo/project/scenarios/scenario5_cul_d1g_d2l

sudo ip netns exec ns_sat_cu ./project/ocudu/build/apps/cu_cp/ocucp -c $SCEN/cu_cp.yml &
sudo ip netns exec ns_sat_cu ./project/ocudu/build/apps/cu_up/ocuup -c $SCEN/cu_up.yml &
sudo ip netns exec ns_ground ./project/ocudu/build/apps/du/odu -c $SCEN/du1.yml --gnb_du_id 1 &
sudo ip netns exec ns_sat_du ./project/ocudu/build/apps/du/odu -c $SCEN/du2.yml --gnb_du_id 2 &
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

### Clean up namespaces

```bash
sudo bash project/scripts/cleanup.sh
sudo bash project/scripts/cleanup_isl_network.sh
```

## 2. Setup with Loopback (`scenario0`–`4`, `6`–`7`)

In Loopback mode, every node binds to its `127.0.x.x` address on `lo` and the UE places its TUN interface inside `ue_mn`.

### Add loopback addresses and UE namespace

```bash
for addr in 127.0.0.5/8 127.0.10.1/8 127.0.10.2/8 127.0.10.3/8 127.0.20.1/8 127.0.20.2/8; do
  sudo ip addr add $addr dev lo 2>/dev/null || true
done

sudo ip netns add ue_mn 2>/dev/null || true
sudo ip netns exec ue_mn ip link set lo up
```

### Start nodes and UE

```bash
SCEN=/root/internship-repo/project/scenarios/scenario4_cul_d1l_d2l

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
