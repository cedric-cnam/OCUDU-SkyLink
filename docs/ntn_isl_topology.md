# NTN & ISL Configuration (`du2.yml`, `cu_cp.yml`, `cu_up.yml`)

Satellite topology, orbital coordinates, Inter-Satellite Link (ISL) neighbors, ISL delays, and Rel-17 NTN timing are configured directly in the scenario YAML files (`du2.yml`, `cu_cp.yml`, `cu_up.yml`). No code changes are required.

## Secondary DU Configuration (`du2.yml`)

In `du2.yml`, add satellite identity, ISL neighbors with delays in microseconds, and Rel-17 NTN assistance parameters under `cell_cfg.ntn` (and `cell_cfg.sib` for SIB19):

```yaml
cell_cfg:
  ntn:
    sat_id: SAT-DU-01
    ISLs:
      N: SAT-CU-01
      N-Delay: 2000        # One-way ISL delay toward N neighbor in microseconds
      E: ''
      E-Delay: 0
      S: ''
      S-Delay: 0
      W: ''
      W-Delay: 0
    cell_specific_koffset: 14
    epoch_timestamp: '2026-01-01T00:00:00'
    ta_info:
      ta_common: 0
    ephemeris_info_ecef:
      pos_x: -28105880
      pos_y: 31509747
      pos_z: -1691895
      vel_x: 34
      vel_y: 9
      vel_z: -385
  sib:
    si_window_length: 5
    si_sched_info:
    - si_period: 16
      sib_mapping:
      - 2
    - si_period: 16
      sib_mapping:
      - 19
      si_window_position: 2
```

Configuration notes for DUs:
- `cell_cfg.ntn` on `du2.yml` requires `cell_specific_koffset >= 1` (`14` slots matches a 7 ms one-way LEO slant link at 15 kHz SCS).
- Keep `max_msg3_harq_retx: 0`, `pdsch.max_nof_harq_retxs: 0`, `pusch.max_nof_harq_retxs: 0`, and `prach.ra_resp_window: 40` in `du2.yml` for LEO links.
- Leave `cell_cfg.ntn` omitted on the primary anchor `du1.yml` so Rel-15 UE initial attach completes cleanly.

## Onboard Satellite CU Configuration (`cu_cp.yml`, `cu_up.yml`)

When the CU is hosted onboard a satellite (`SAT-CU-01`), add the top-level `ntn:` block to both `cu_cp.yml` and `cu_up.yml`:

```yaml
ntn:
  sat_id: SAT-CU-01
  ephemeris_info_ecef:
    pos_x: -28105880
    pos_y: 31509747
    pos_z: -1691895
    vel_x: 34
    vel_y: 9
    vel_z: -385
  ISLs:
    N: ''
    N-Delay: 0
    E: ''
    E-Delay: 0
    S: SAT-DU-01
    S-Delay: 2000        # Microseconds (matches DU2 N-Delay)
    W: ''
    W-Delay: 0
```

At startup, `ocucp`, `ocuup`, and `odu` print `SATELLITE TOPOLOGY INITIALIZED` with the active `sat_id`, ECEF coordinates, and ISL neighbors in their `/tmp/scenario*_{cu_cp,cu_up,du2}.log` files.
