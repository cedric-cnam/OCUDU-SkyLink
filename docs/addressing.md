# IPv4 Addressing Plan

The testbed uses two fixed IPv4 plans: Linux network namespaces (`scenario5_cul_d1g_d2l`) and host loopback (`scenario0`–`4`, `6`–`7`).

## 1. IP Network Namespace + ISL Plan (`scenario5_cul_d1g_d2l`)

Automatically provisioned by OCUDU (`apps/helpers/auto_netns.h`) from the scenario YAML IPs when non-loopback `bind_addrs` are configured:

| Node / Entity | Namespace | Interface | Default IPv4 Address | Protocol Role |
| :--- | :--- | :--- | :--- | :--- |
| Open5GS AMF | Host (`default`) | `lo` / `veth_fdr_host` | `10.53.0.10` | NG-C (SCTP :38412) |
| Open5GS UPF | Host (`default`) | `lo` / `veth_fdr_host` | `10.53.0.11` | NG-U (GTP-U :2152) |
| Open5GS `ogstun` | Host (`default`) | `ogstun` | `10.45.0.1` | UE UPF Gateway |
| Host ZMQ Bridge | Host (`default`) | `veth_g_host` | `10.53.0.1` | UE <-> DU1 ZMQ RF |
| Host ZMQ Bridge | Host (`default`) | `veth_svc_host` | `10.20.0.1` | UE <-> DU2 ZMQ RF |
| `CU-CP` & `CU-UP` | `ns_sat_cu` | `veth_fdr_cu` | `10.53.0.30` | NG-C / NG-U (Feeder link) |
| `CU-CP` & `CU-UP` | `ns_sat_cu` | `veth_isl_cu` | `10.20.0.10` | E1, F1-C, F1-U (`SAT-CU-01`) |
| `DU1` (Ground) | `ns_ground` | `veth_g` | `10.53.0.20` | F1-C/U & ZMQ (`:2000/:2001`) |
| `DU2` (`SAT-DU-01`) | `ns_sat_du` | `veth_isl_du` | `10.20.0.20` | F1-C/U over ISL |
| `DU2` (`SAT-DU-01`) | `ns_sat_du` | `veth_svc_du` | `10.20.0.20` | ZMQ RF link (`:3000/:3001`) |
| `srsUE` TUN | `ue_mn` | `tun_srsue` | `10.45.0.x/24` | UE 5G data plane |

## 2. Loopback Plan (`scenario0`–`4`, `6`–`7`)

| Interface / Link | Local Bind IPv4 | Peer IPv4 | Protocol / Ports |
| :--- | :--- | :--- | :--- |
| NG-C (`ocucp` <-> AMF) | `127.0.0.1` | `127.0.0.5` | NGAP / SCTP `:38412` |
| NG-U (`ocuup` <-> UPF) | `127.0.0.1` | `127.0.0.1` | GTP-U `:2152` |
| E1AP (`ocucp` <-> `ocuup`) | `127.0.20.1` / `127.0.20.2` | `127.0.20.2` / `127.0.20.1` | E1AP |
| F1-C / F1-U (`CU` <-> `DU1`) | `127.0.10.1` | `127.0.10.2` | F1AP / F1-U |
| F1-C / F1-U (`CU` <-> `DU2`) | `127.0.10.1` | `127.0.10.3` | F1AP / F1-U |
| ZMQ Cell 1 (`DU1` <-> UE MN) | `127.0.0.1` | `127.0.0.1` | DU1 `:2000/:2001`, UE `:2001/:2000` |
| ZMQ Cell 2 (`DU2` <-> UE SN) | `127.0.0.1` | `127.0.0.1` | DU2 `:3000/:3001`, UE `:3001/:3000` |
