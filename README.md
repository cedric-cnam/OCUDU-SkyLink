# 5G-NTN-MRDC

![3GPP Rel-17 NTN](https://img.shields.io/badge/3GPP-Rel--17%20NTN-blue)
![RAN Stack](https://img.shields.io/badge/RAN-OCUDU%20%2B%20srsRAN-green)
![Core](https://img.shields.io/badge/Core-Open5GS%205G%20SA-orange)

**Space-Terrestrial 5G NR Multi-Connectivity Emulation Testbed** - A 5G Standalone (SA) Non-Terrestrial Network (NTN) Multi-Radio Dual Connectivity (MR-DC) testbed built on OCUDU and srsRAN with Open5GS.

5G-NTN-MRDC runs a split CU-CP / CU-UP connected to two Distributed Units (`DU1` on Band n3 and `DU2` on Band n2) and a dual-path `srsue`. All topology, satellite ISL neighbors, ISL delays, Rel-17 NTN parameters, and PDCP traffic steering rules are controlled directly from YAML configuration files (`cu_cp.yml`, `cu_up.yml`, `du1.yml`, `du2.yml`, and `mr-dc.yml`) without editing source code.

## Documentation

**Getting started**

- [`docs/scenarios.md`](docs/scenarios.md) — Included space-terrestrial scenarios (`scenario0`–`scenario7`)
- [`docs/custom_scenario.md`](docs/custom_scenario.md) — Manual execution using IP network namespaces or loopback

**Configuration**

- [`docs/ntn_isl_topology.md`](docs/ntn_isl_topology.md) — Configuring satellite IDs, ISLs, and ISL delays on any spaceborne DU (`du1.yml` / `du2.yml`) and CU (`cu_cp.yml` / `cu_up.yml`)
- [`docs/mrdc_policy.md`](docs/mrdc_policy.md) — Configuring DL/UL traffic split and duplication policies in `mr-dc.yml`
- [`docs/addressing.md`](docs/addressing.md) — IPv4 addressing plan for namespaces, loopback aliases, and ZMQ ports
- [`docs/orbital_delays.md`](docs/orbital_delays.md) — ISL/orbital delay configuration and optional low-level emulation utilities

## Features

- Disaggregated 5G SA Multi-Connectivity across Master Node `DU1` (Band n3) and Secondary Node `DU2` (Band n2)
- Eight ready-to-run scenarios covering all-ground, hybrid TN+LEO, and all-LEO deployments
- Configuration-driven satellite topology (`ntn.sat_id`, `ntn.ephemeris_info_ecef`, `ntn.ISLs` with N/E/S/W neighbor links and microsecond delays) on any spaceborne DU (`du1.yml`, `du2.yml`) as well as `cu_cp.yml` and `cu_up.yml`
- Runtime PDCP traffic steering (`mr-dc.yml`) polled every 500 ms for duplication (`-1`), primary-only (`1:0`), secondary-only (`0:1`), and weighted splits (`N:M`)
- Two network backends: Linux IP Network Namespaces + ISLs (`scenario5`) and host Loopback (`scenario0`–`4`, `6`–`7`)
- Automatic primary/secondary link failover via `auto_switch_controller.py` updating `mr-dc.yml`

# OCUDU-SkyLink

OCUDU-SkyLink is a dual-connectivity / dual-path 5G testbed combining an OCUDU implementation with srsRAN 4G and Open5GS.

This guide explains how to clone, build, configure, and run the testbed either directly on a Linux host or inside a Docker container.

## Installation option 1: Native Linux host

Use this option when running directly on a Linux machine with root access.

### Install build dependencies

```bash
sudo apt update
sudo apt install -y \
  ca-certificates \
  curl \
  gnupg \
  software-properties-common \
  build-essential \
  cmake \
  ninja-build \
  make \
  gcc \
  g++ \
  pkg-config \
  git \
  libzmq3-dev \
  libyaml-cpp-dev \
  libsctp-dev \
  libgtest-dev \
  libfftw3-dev \
  libmbedtls-dev \
  libboost-program-options-dev \
  libconfig++-dev \
  iproute2 \
  psmisc \
  iputils-ping \
  iperf3 \
  python3 \
  python3-pip \
  python3-yaml \
  python3-zmq \
  python3-numpy
```

### Install Open5GS

```bash
sudo add-apt-repository -y ppa:open5gs/latest
sudo apt update
sudo apt install -y open5gs
```

### Install MongoDB

```bash
sudo install -d -m 0755 /etc/apt/keyrings

curl -fsSL https://www.mongodb.org/static/pgp/server-8.0.asc | \
  sudo gpg -o /etc/apt/keyrings/mongodb-server-8.0.gpg --dearmor

echo "deb [ arch=amd64,arm64 signed-by=/etc/apt/keyrings/mongodb-server-8.0.gpg ] https://repo.mongodb.org/apt/ubuntu noble/mongodb-org/8.0 multiverse" | \
  sudo tee /etc/apt/sources.list.d/mongodb-org-8.0.list > /dev/null

sudo apt update
sudo apt install -y mongodb-org
```

### Build OCUDU

Compile `ocucp`, `ocuup`, and `odu` from the repository root:

```bash
mkdir -p project/ocudu/build

cmake -S project/ocudu -B project/ocudu/build
cmake --build project/ocudu/build --target ocucp ocuup odu -j"$(nproc)"
```

### Build srsUE

Compile the dual-path `srsue` target from the repository root:

```bash
mkdir -p project/srsRAN_4G/build

cmake -S project/srsRAN_4G -B project/srsRAN_4G/build
cmake --build project/srsRAN_4G/build --target srsue -j"$(nproc)"
```

### Start MongoDB

Create persistent MongoDB directories inside the repository:

```bash
mkdir -p mongodb/data mongodb/logs
```

Start MongoDB:

```bash
mongod \
  --bind_ip_all \
  --dbpath "$(pwd)/mongodb/data" \
  --logpath "$(pwd)/mongodb/logs/mongod.log" \
  --fork
```

MongoDB data and logs are stored inside the cloned repository:

```text
OCUDU-SkyLink/mongodb/data
OCUDU-SkyLink/mongodb/logs
```

This preserves subscriber and simulation data between runs.

### Register Open5GS subscribers

Make the database helper executable:

```bash
chmod +x project/scripts/open5gs-dbctl
```

Register the default MN and SN USIM entries:

```bash
./project/scripts/open5gs-dbctl add \
  999700123456780 \
  00112233445566778899aabbccddeeff \
  63BFA50EE6523365FF14C1F45F88737D

./project/scripts/open5gs-dbctl add \
  999700123456781 \
  00112233445566778899aabbccddeeff \
  63BFA50EE6523365FF14C1F45F88737D
```

### Start Open5GS core

On a native Linux host with systemd, start the Open5GS services:

```bash
sudo systemctl start mongod
sudo systemctl start open5gs-amfd
sudo systemctl start open5gs-smfd
sudo systemctl start open5gs-upfd
```

Check that all services are active:

```bash
sudo systemctl status open5gs-amfd open5gs-smfd open5gs-upfd mongod
```

### Network configuration

Bind Open5GS AMF/UPF to:

- `127.0.0.5` / `127.0.0.1` for Loopback scenarios
- `10.53.0.10` / `10.53.0.11` for IP Network Namespace + ISL scenarios

## Installation option 2: Docker

Use this option to run the complete MongoDB and Open5GS environment inside a container.

### Build the Docker image

From the repository root:

```bash
docker build -f docker/Dockerfile -t ocudu .
```

The `-f docker/Dockerfile` option is required because the Dockerfile and startup script are located in the `docker/` directory, while the build context is the repository root.

### Start the full stack

```bash
docker run -d \
  --name ocudu \
  --privileged \
  --network host \
  --mount type=bind,src="$(pwd)",dst=/workspace \
  -w /workspace \
  ocudu \
  /usr/local/bin/start-services.sh
```

This automatically initializes loopback/UPF (`ogstun`) networking, seeds the two default test USIMs (`999700123456780` and `999700123456781`), and starts:

- MongoDB (`mongod`)
- Open5GS 5G SA Control Plane (`nrfd`, `scpd`, `ausfd`, `udmd`, `udrd`, `pcfd`, `bsfd`, `nssfd`)
- Open5GS Core Data/Session nodes (`amfd` on `127.0.0.5` + `10.53.0.10`, `smfd`, `upfd` on `10.53.0.11`)

MongoDB data is stored in:

```text
OCUDU-SkyLink/mongodb/data
```

MongoDB logs are stored in:

```text
OCUDU-SkyLink/mongodb/logs
```

### Open a shell in the container

```bash
docker exec -it -w /workspace ocudu bash
```

### Build OCUDU inside Docker

From `/workspace`, run:

```bash
mkdir -p project/ocudu/build

cmake -S project/ocudu -B project/ocudu/build
cmake --build project/ocudu/build --target ocucp ocuup odu -j"$(nproc)"
```

### Build srsUE inside Docker

From `/workspace`, run:

```bash
mkdir -p project/srsRAN_4G/build

cmake -S project/srsRAN_4G -B project/srsRAN_4G/build
cmake --build project/srsRAN_4G/build --target srsue -j"$(nproc)"
```

### Register subscribers inside Docker

`start-services.sh` automatically registers the two default test USIMs (`999700123456780` and `999700123456781`) at startup. To add extra or custom IMSIs from `/workspace`, run:

```bash
chmod +x project/scripts/open5gs-dbctl

./project/scripts/open5gs-dbctl add \
  999700123456780 \
  00112233445566778899aabbccddeeff \
  63BFA50EE6523365FF14C1F45F88737D

./project/scripts/open5gs-dbctl add \
  999700123456781 \
  00112233445566778899aabbccddeeff \
  63BFA50EE6523365FF14C1F45F88737D
```

### Check running services in Docker

```bash
ps aux | grep -E '[m]ongod|open5gs-(nrf|scp|ausf|udm|udr|pcf|bsf|nssf|amf|smf|upf)d'
```

Verify that MongoDB is listening:

```bash
ss -ltnp | grep 27017
```

### Docker networking note

Use `--privileged` and `--network host` because the scenarios require:

- Creating Linux network namespaces with `ip netns`
- Creating and configuring virtual interfaces
- Modifying routing tables
- Applying `tc netem` delay, loss, jitter, and bandwidth constraints

*(If MongoDB/Open5GS are already running natively on the host, either stop those host services before using `--network host`, or omit `--network host` while keeping `--privileged` to run inside an isolated container network stack.)*


## Quick Start

All scenario commands below work identically with or without Docker:

- **Without Docker (Native Linux host)**: Run commands directly from the repository root (with host `mongod` and `open5gs-{amf,smf,upf}d` running).
- **With Docker**: Open a shell inside the running container (`docker exec -it -w /workspace ocudu bash`) and run the exact same commands from `/workspace` (`sudo` is optional inside the container).

### Using a pre-configured scenario

A pre-configured scenario is a ready-to-run folder under `project/scenarios/` (`scenario0`–`scenario7`) containing matching configs for the CU-CP, CU-UP, DU1, DU2, dual-path UE, and `mr-dc.yml` policy (see [Pre-configured Scenarios](#pre-configured-scenarios)).

Running `run_scenario.py` automates the full lifecycle in one command: it cleans up old processes, seeds the test subscribers, starts `ocucp`, `ocuup`, `odu` (DU1 & DU2), and `srsue`, waits for the UE to obtain a `10.45.0.x` IP, runs an ICMP ping test to the UPF gateway (`10.45.0.1`), prints a summary table (`CONNECTED` / avg RTT / `PASS` or `FAIL`), and tears everything down automatically (unless `--keep-alive` is passed).

```bash
# Baseline all-ground scenario (Loopback)
python3 project/scripts/run_scenario.py --scenario 0 --timeout 35 --ping-count 5

# All-LEO constellation (Loopback)
python3 project/scripts/run_scenario.py --scenario 4 --timeout 35 --ping-count 5

# Hybrid space-ground with IP network namespaces (du2.yml N-Delay is enforced natively in C++)
python3 project/scripts/run_scenario.py --scenario 5 --feeder-delay 5ms --ratio 3:1
```

Keep a scenario running in the background and start the automatic failover controller:

```bash
python3 project/scripts/run_scenario.py --scenario 5 --keep-alive
python3 project/scripts/auto_switch_controller.py --policy-file project/scenarios/scenario5_cul_d1g_d2l/mr-dc.yml
```

### Setting up with IP network namespaces (automatic from YAML)

Use this manual launch mode when you want to run the binaries directly (instead of `run_scenario.py`) with **isolated per-node network stacks**—for example, `scenario5_cul_d1g_d2l` or any custom scenario using non-loopback `bind_addrs` (such as `10.20.0.x` / `10.53.0.x`).

**Why use IP namespaces:** Each node (`ns_sat_cu`, `ns_sat_du`, `ns_ground`) gets its own virtual interfaces and routing table, which lets you apply per-link `tc netem` feeder-link delay, jitter, packet loss, or bandwidth caps and capture traffic per hop without affecting the host stack. `ocucp`, `ocuup`, and `odu` read the YAML IPs (`auto_netns.h`), create the namespaces and `veth` routes automatically, and enter their own namespace via `setns()`.

```bash
# Ensure Open5GS subscriber DB is seeded once, then launch binaries directly (no setup script or ip netns exec needed)
SCEN=project/scenarios/scenario5_cul_d1g_d2l
sudo ./project/ocudu/build/apps/cu_cp/ocucp -c $SCEN/cu_cp.yml &
sudo ./project/ocudu/build/apps/cu_up/ocuup -c $SCEN/cu_up.yml &
sudo ./project/ocudu/build/apps/du/odu -c $SCEN/du1.yml --gnb_du_id 1 &
sudo ./project/ocudu/build/apps/du/odu -c $SCEN/du2.yml --gnb_du_id 2 &

# Wait ~5s for DU setup, then launch srsUE
sudo SRSUE_SN_CONFIG=$SCEN/ue_sn.conf ./project/srsRAN_4G/build/srsue/src/srsue $SCEN/ue_mn.conf
```

*(Optionally prefix the launch with `OCUDU_FEEDER_DELAY=5ms` to add `tc netem` feeder delay on `ns_sat_cu <-> Host`.)*

### Setting up with loopback

Use this manual launch mode when all RAN nodes communicate over host loopback aliases (`127.0.x.x`), as in `scenario0`–`4`, `6`, and `7`.

**Why use loopback:** It is the simplest, lowest-overhead way to run or debug scenarios manually when you only need native C++ ISL delays (`ISLs.*-Delay`) and MR-DC traffic steering without separate virtual routers or `tc netem` feeder-link emulation. OCUDU automatically adds the needed `lo` aliases and `ue_mn` namespace on startup.

```bash
SCEN=project/scenarios/scenario4_cul_d1l_d2l
sudo ./project/ocudu/build/apps/cu_cp/ocucp -c $SCEN/cu_cp.yml &
sudo ./project/ocudu/build/apps/cu_up/ocuup -c $SCEN/cu_up.yml &
sudo ./project/ocudu/build/apps/du/odu -c $SCEN/du1.yml --gnb_du_id 1 &
sudo ./project/ocudu/build/apps/du/odu -c $SCEN/du2.yml --gnb_du_id 2 &
sudo SRSUE_SN_CONFIG=$SCEN/ue_sn.conf ./project/srsRAN_4G/build/srsue/src/srsue $SCEN/ue_mn.conf
```

### Configuring ISLs, NTN parameters, and `mr-dc.yml`

All scenario behavior is controlled through YAML config files without touching source code:

1. **ISL neighbors and delays on any spaceborne DU (`du1.yml` / `du2.yml`) and CU (`cu_cp.yml` / `cu_up.yml`)**:

   Add `cell_cfg.ntn` to whichever DU(s) are hosted on a satellite (`du1.yml`, `du2.yml`, or both — ground DUs omit `cell_cfg.ntn`). Each node's `sat_id` identifies its own satellite, and any ISL neighbor entry (`N`, `E`, `S`, `W`) must point to a **different** satellite (`peer != sat_id`). If a DU and CU are on the same satellite (or on the ground), leave the ISL peer empty with `0` delay (self-referencing ISLs are invalid and ignored by `odu`):

   ```yaml
   cell_cfg:
     ntn:
       sat_id: SAT-DU-01
       ISLs:
         N: SAT-CU-01
         N-Delay: 2000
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
   ```

   On spaceborne `cu_cp.yml` and `cu_up.yml`, add the matching top-level `ntn:` section (for example `sat_id: SAT-CU-01`, `S: SAT-DU-01`, `S-Delay: 2000`). In `odu`, active `ISLs.*-Delay` values configured on a DU are enforced natively in C++ across both F1-C and F1-U in **both Loopback and IP Namespace modes** without any `tc netem` script, and `auto_netns` wires direct ISL links only between nodes that define `ntn:`. *(Note: the pre-configured hybrid scenarios place NTN on `du2.yml` and keep `du1.yml` terrestrial so the Rel-15 UE initial attach completes on `DU1`.)*

2. **Traffic splitting and duplication in `mr-dc.yml`**:

   Each scenario directory has its own `mr-dc.yml` controlling both Downlink (CU-UP) and Uplink (UE) PDCP routing per IMEI. Edit `mr-dc.yml` directly (reloaded every 500 ms at runtime):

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

   Supported `traffic_ratio` values:

   | Mode | `traffic_ratio` | Behavior |
   |---|---|---|
   | Duplication | `"dup"` (or `"-1"`) | Duplicates every PDCP PDU across both `DU1` and `DU2` |
   | Primary only | `"1:0"` | Routes all traffic over `DU1` |
   | Secondary only | `"0:1"` | Routes all traffic over `DU2` |
   | Weighted split | `"N:M"` | Routes `N` packets via `DU1` and `M` packets via `DU2` |

   `auto_switch_controller.py` can also update `mr-dc.yml` automatically to fail over between `"1:0"` and `"0:1"` based on UPF gateway (`10.45.0.1`) reachability.

   See [`docs/ntn_isl_topology.md`](docs/ntn_isl_topology.md) and [`docs/mrdc_policy.md`](docs/mrdc_policy.md) for full details.

### Running traffic measurements

```bash
# Check UE TUN interface address (10.45.0.x)
sudo ip netns exec ue_mn ip addr show dev tun_srsue

# Ping UPF gateway
sudo ip netns exec ue_mn ping 10.45.0.1 -c 5

# Throughput test with iperf3 (add -R for downlink)
iperf3 -s -B 10.45.0.1 -i 1 &
sudo ip netns exec ue_mn iperf3 -c 10.45.0.1 -u -b 10M -t 20 -R

# Check ISL initialization and MR-DC policy logs
grep -E "SATELLITE TOPOLOGY|ISLs|MR-DC" /tmp/scenario5_cul_d1g_d2l_*.log /tmp/run_ue.log
```

### Teardown

```bash
sudo bash project/scripts/cleanup.sh
```

## Architecture

```
project/
  ocudu/           OCUDU 5G SA gNB stack (cu_cp, cu_up, du) with NTN/ISL YAML parsing,
                   native C++ ISL F1-C/F1-U delay (apps/helpers/isl_delay_gateway.h),
                   automatic YAML-driven network namespacing (apps/helpers/auto_netns.h),
                   and mr-dc.yml PDCP policy watcher (lib/cu_up/adapters/mr_dc_policy.h)
  srsRAN_4G/       Dual-path srsUE with unified PDCP and Rel-17 SIB19 decoder
  scenarios/       Pre-configured scenarios (scenario0..7), each containing:
                   cu_cp.yml, cu_up.yml, du1.yml, du2.yml, ue_mn.conf, ue_sn.conf, mr-dc.yml
  scripts/         Runtime helpers (run_scenario.py, auto_switch_controller.py,
                   cleanup.sh, open5gs-dbctl, etc.)
docs/              Documentation guides
docker/            Dockerfile and container startup script (start-services.sh)
```

## IPv4 Addressing

| Mode | Node / Link | Bind IPv4 | Peer IPv4 | Role |
|---|---|---|---|---|
| **Netns + ISL** | Open5GS Core (`default`) | `10.53.0.10` / `10.53.0.11` | `10.53.0.30` (`ns_sat_cu`) | AMF NG-C / UPF NG-U |
| **Netns + ISL** | `SAT-CU-01` (`ns_sat_cu`) | `10.53.0.30` / `10.20.0.10` | `10.53.0.20`, `10.20.0.20` | Feeder / ISL Hub (E1, F1) |
| **Netns + ISL** | Ground DU1 (`ns_ground`) | `10.53.0.20` | `10.20.0.10` / `10.53.0.1:2001` | MN F1 & ZMQ RF |
| **Netns + ISL** | `SAT-DU-01` (`ns_sat_du`) | `10.20.0.20` | `10.20.0.10` / `10.20.0.1:3001` | SN F1 (ISL) & ZMQ RF |
| **Loopback** | Open5GS Core (`lo`) | `127.0.0.5` / `127.0.0.1` | `127.0.0.1` (`CU`) | AMF / UPF NGAP & GTP-U |
| **Loopback** | `CU-CP` / `CU-UP` (`lo`) | `127.0.20.1` / `127.0.20.2` | Each other | E1AP |
| **Loopback** | `CU` <-> `DU1` / `DU2` (`lo`) | `127.0.10.1` | `127.0.10.2` / `127.0.10.3` | F1-C / F1-U |

See [`docs/addressing.md`](docs/addressing.md) for all interface and ZMQ port mappings.

## Pre-configured Scenarios

- **scenario0_cug_d1g_d2g** - Ground CU, Ground DU1, Ground DU2 (Loopback)
- **scenario1_cug_d1g_d2l** - Ground CU, Ground DU1, LEO DU2 (`SAT-DU-01`, Loopback)
- **scenario2_cug_d1l_d2l** - Ground CU, LEO DU1, LEO DU2 (`SAT-DU-01`, Loopback)
- **scenario3_cul_d1g_d2g** - LEO CU (`SAT-CU-01`), Ground DU1, Ground DU2 (Loopback)
- **scenario4_cul_d1l_d2l** - LEO CU (`SAT-CU-01`), LEO DU1, LEO DU2 (`SAT-DU-01`, Loopback)
- **scenario5_cul_d1g_d2l** - LEO CU (`SAT-CU-01`), Ground DU1, LEO DU2 (`SAT-DU-01`, IP Namespaces + ISL)
- **scenario6_cug_dug_duleo_all_params** - Ground CU, Ground DU1, LEO DU2 full-parameter reference (Loopback)
- **scenario7_cul_dug_duleo_all_params** - LEO CU (`SAT-CU-01`), Ground DU1, LEO DU2 full-parameter reference (Loopback)

## Configuration Reference

| Parameter | File | Description |
|---|---|---|
| `ue-imei.<imei>.{DL,UL}.traffic_ratio` | `mr-dc.yml` | Hot-reloaded PDCP split/duplication policy (`-1`, `1:0`, `0:1`, `N:M`) |
| `cell_cfg.ntn.sat_id` / `ntn.sat_id` | `du1.yml`, `du2.yml`, `cu_cp.yml`, `cu_up.yml` | Satellite identifier logged at startup |
| `cell_cfg.ntn.ISLs` / `ntn.ISLs` | `du1.yml`, `du2.yml`, `cu_cp.yml`, `cu_up.yml` | Peer satellite IDs (`N`, `E`, `S`, `W`, `peer != sat_id`) and delays (`*-Delay` in us) |
| `cell_cfg.ntn.cell_specific_koffset` | `du1.yml`, `du2.yml` | Rel-17 NTN UL scheduling offset in slots (`14` default for LEO) |
| `cell_cfg.ntn.ephemeris_info_ecef` | `du1.yml`, `du2.yml`, `cu_cp.yml`, `cu_up.yml` | Satellite ECEF position and velocity vector |
| `ru_sdr.device_args` (`rx_offset`) | `du1.yml`, `du2.yml` | ZMQ baseband propagation delay in samples (`161280` = 7 ms at 23.04 Msps) |

## Verification

```bash
# Dry-run config validation
./project/ocudu/build/apps/cu_cp/ocucp -c project/scenarios/scenario5_cul_d1g_d2l/cu_cp.yml --dryrun
./project/ocudu/build/apps/du/odu -c project/scenarios/scenario5_cul_d1g_d2l/du2.yml --dryrun

# End-to-end scenario verification
python3 project/scripts/run_scenario.py --scenario all --timeout 35 --ping-count 3
```

## Lower-Level Emulation Helpers (Optional)

In case manual transport-level or dynamic time-varying RF delay injection is needed outside the static scenario YAML files:

- **Live `tc netem` delay updates** on Scenario 5 veth links (`ns_sat_cu` / `ns_sat_du`):
  ```bash
  sudo ip netns exec ns_sat_cu tc qdisc change dev veth_isl_cu root netem delay 5ms
  sudo ip netns exec ns_sat_du tc qdisc change dev veth_isl_du root netem delay 5ms
  ```
- **Time-varying ZMQ delay and Doppler relay** (`project/scripts/ntn_delay.py`, `project/scripts/zmq_delay_relay.py`, and `project/scripts/update_delay.sh`) reads `/tmp/ntn_delay_ms` and `/tmp/ntn_doppler_hz` when routing DU2 over relay ports `3100`/`3101`.

See [`docs/orbital_delays.md`](docs/orbital_delays.md) for usage details.

## License

GPLv3 - see [`LICENSE`](LICENSE), `project/ocudu/`, and `project/srsRAN_4G/` for component license information.
