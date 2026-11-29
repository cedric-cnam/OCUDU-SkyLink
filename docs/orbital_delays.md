# ISL and Orbital Delays

In standard operation, ISL delays and NTN timing offsets are configured directly inside the scenario YAML files (`du2.yml`, `cu_cp.yml`, `cu_up.yml`) and applied automatically when launching scenarios.

## Primary Configuration in `du2.yml`, `cu_cp.yml`, `cu_up.yml`

1. **ISL Neighbor Delays (`ISLs.*-Delay`)**:
   Configure per-link latency in microseconds inside `cell_cfg.ntn.ISLs` (`du2.yml`) and `ntn.ISLs` (`cu_cp.yml`, `cu_up.yml`). For example, `S-Delay: 2000` / `N-Delay: 2000` represents a 2 ms inter-satellite link between `SAT-CU-01` and `SAT-DU-01`.

2. **3GPP Rel-17 Scheduling Offset (`cell_specific_koffset`)**:
   Configure `cell_cfg.ntn.cell_specific_koffset` in `du2.yml` (e.g. `14` slots for a 7 ms LEO one-way delay) along with `prach.ra_resp_window: 40`.

3. **ZMQ Baseband Slant Delay (`rx_offset`)**:
   Configured directly in `du2.yml` under `ru_sdr.device_args`:
   ```yaml
   ru_sdr:
     device_driver: zmq
     device_args: tx_port=tcp://127.0.0.1:3000,rx_port=tcp://127.0.0.1:3001,base_srate=23.04e6,rx_offset=161280
   ```
   where `rx_offset = round(one_way_delay_sec * 23.04e6)` (`161280` samples = 7 ms at 23.04 Msps).

4. **Namespace ISL & Feeder Latency (`setup_isl_network.sh`)**:
   When running Scenario 5 (`IP Namespaces + ISL`), pass transport delays on startup or via `run_scenario.py`:
   ```bash
   sudo bash project/scripts/setup_isl_network.sh 2000us 5ms
   # or
   python3 project/scripts/run_scenario.py --scenario 5 --isl-delay 2000us --feeder-delay 5ms
   ```

## Lower-Level Emulation Helpers (Optional)

If you need to adjust link or RF delays dynamically outside the static YAML files:

- **Live `tc netem` update** on active Scenario 5 interfaces:
  ```bash
  sudo ip netns exec ns_sat_cu tc qdisc change dev veth_isl_cu root netem delay 5ms
  sudo ip netns exec ns_sat_du tc qdisc change dev veth_isl_du root netem delay 5ms
  ```
- **Time-varying ZMQ delay and Doppler relay** (ports `3100`/`3101` <-> `3000`/`3001` via `/tmp/ntn_delay_ms` and `/tmp/ntn_doppler_hz`):
  ```bash
  python3 project/scripts/ntn_delay.py &
  python3 project/scripts/zmq_delay_relay.py &
  bash project/scripts/update_delay.sh 12.5 4500.0
  ```
