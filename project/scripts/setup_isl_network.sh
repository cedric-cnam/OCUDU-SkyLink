#!/bin/bash
# setup_isl_network.sh - Configure true Multi-Satellite ISL topology network
# Satellite Topology:
#   - SAT-CU-01 (ns_sat_cu): LEO Sat 1 with CU-CP / CU-UP (10.20.0.10)
#   - SAT-DU-01 (ns_sat_du): LEO Sat 2 with DU2 (10.20.0.20)
#   - Ground DU (ns_ground): DU1 (10.53.0.20)
#   - Ground Core (Host): Open5GS AMF (10.53.0.10), UPF (10.53.0.11)
# Links:
#   - ISL: ns_sat_cu <---> ns_sat_du (veth_isl_cu <-> veth_isl_du) with emulated ISL delay
#   - Feeder: ns_sat_cu <---> Host (veth_fdr_cu <-> veth_fdr_host) with emulated Feeder delay
#   - Terrestrial: ns_ground <---> Host (veth_g <-> veth_g_host)

set -e

ISL_DELAY="${1:-2000us}"
FEEDER_DELAY="${2:-0ms}"

echo "[SETUP] Cleaning up old interfaces and namespaces..."
"$(dirname "$0")/cleanup_isl_network.sh"

echo "[SETUP] Enabling IPv4 forwarding..."
sysctl -w net.ipv4.ip_forward=1 >/dev/null
sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null
sysctl -w net.ipv4.conf.default.rp_filter=0 >/dev/null

echo "[SETUP] Ensuring Open5GS IPs are present on host loopback..."
ip addr add 10.53.0.10/32 dev lo 2>/dev/null || true
ip addr add 10.53.0.11/32 dev lo 2>/dev/null || true

echo "[SETUP] Creating network namespaces..."
ip netns add ns_sat_cu
ip netns add ns_sat_du
ip netns add ns_ground

echo "[SETUP] Creating veth pairs..."
# 1. Direct Inter-Satellite Link (ISL) between Sat CU and Sat DU
ip link add veth_isl_cu type veth peer name veth_isl_du
ip link set veth_isl_cu netns ns_sat_cu
ip link set veth_isl_du netns ns_sat_du

# 2. Service Link between Sat DU (DU2) and Ground UE (Host)
ip link add veth_svc_du type veth peer name veth_svc_host
ip link set veth_svc_du netns ns_sat_du

# 3. Feeder Link between Sat CU and Ground Host Core
ip link add veth_fdr_cu type veth peer name veth_fdr_host
ip link set veth_fdr_cu netns ns_sat_cu

# 4. Ground link between DU1 and Ground Host Core
ip link add veth_g type veth peer name veth_g_host
ip link set veth_g netns ns_ground

echo "[SETUP] Configuring Host interfaces..."
ip link set veth_fdr_host up
ip addr add 10.53.0.1/32 dev veth_fdr_host
ip route add 10.53.0.30/32 dev veth_fdr_host
ip route add 10.20.0.10/32 via 10.53.0.30 dev veth_fdr_host
sysctl -w net.ipv4.conf.veth_fdr_host.rp_filter=0 >/dev/null
sysctl -w net.ipv4.conf.veth_fdr_host.forwarding=1 >/dev/null

ip link set veth_svc_host up
ip addr add 10.20.0.1/32 dev veth_svc_host
ip route add 10.20.0.20/32 dev veth_svc_host
sysctl -w net.ipv4.conf.veth_svc_host.rp_filter=0 >/dev/null
sysctl -w net.ipv4.conf.veth_svc_host.forwarding=1 >/dev/null

ip link set veth_g_host up
ip addr add 10.53.0.1/32 dev veth_g_host
ip route add 10.53.0.20/32 dev veth_g_host
sysctl -w net.ipv4.conf.veth_g_host.rp_filter=0 >/dev/null
sysctl -w net.ipv4.conf.veth_g_host.forwarding=1 >/dev/null

echo "[SETUP] Configuring SAT-CU-01 (ns_sat_cu)..."
ip netns exec ns_sat_cu ip link set lo up
ip netns exec ns_sat_cu sysctl -w net.ipv4.ip_forward=1 >/dev/null
ip netns exec ns_sat_cu sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null
ip netns exec ns_sat_cu sysctl -w net.ipv4.conf.default.rp_filter=0 >/dev/null

# Feeder link interface (to Ground Host Core & DU1)
ip netns exec ns_sat_cu ip link set veth_fdr_cu up
ip netns exec ns_sat_cu ip addr add 10.53.0.30/32 dev veth_fdr_cu
ip netns exec ns_sat_cu ip route add 10.53.0.1 dev veth_fdr_cu
ip netns exec ns_sat_cu ip route add default via 10.53.0.1 dev veth_fdr_cu
ip netns exec ns_sat_cu sysctl -w net.ipv4.conf.veth_fdr_cu.rp_filter=0 >/dev/null

# ISL link interface (to SAT-DU-01)
ip netns exec ns_sat_cu ip link set veth_isl_cu up
ip netns exec ns_sat_cu ip addr add 10.20.0.10/32 dev veth_isl_cu
ip netns exec ns_sat_cu ip route add 10.20.0.20/32 dev veth_isl_cu
ip netns exec ns_sat_cu sysctl -w net.ipv4.conf.veth_isl_cu.rp_filter=0 >/dev/null

echo "[SETUP] Configuring SAT-DU-01 (ns_sat_du)..."
ip netns exec ns_sat_du ip link set lo up
ip netns exec ns_sat_du sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null
ip netns exec ns_sat_du sysctl -w net.ipv4.conf.default.rp_filter=0 >/dev/null

# ISL link interface (to SAT-CU-01)
ip netns exec ns_sat_du ip link set veth_isl_du up
ip netns exec ns_sat_du ip addr add 10.20.0.20/32 dev veth_isl_du
ip netns exec ns_sat_du ip route add 10.20.0.10/32 dev veth_isl_du
ip netns exec ns_sat_du sysctl -w net.ipv4.conf.veth_isl_du.rp_filter=0 >/dev/null

# Service link interface (to Ground UE via RF ZMQ)
ip netns exec ns_sat_du ip link set veth_svc_du up
ip netns exec ns_sat_du ip addr add 10.20.0.20/32 dev veth_svc_du 2>/dev/null || true
ip netns exec ns_sat_du ip route add 10.20.0.1/32 dev veth_svc_du
ip netns exec ns_sat_du sysctl -w net.ipv4.conf.veth_svc_du.rp_filter=0 >/dev/null

echo "[SETUP] Configuring Ground Station DU1 (ns_ground)..."
ip netns exec ns_ground ip link set lo up
ip netns exec ns_ground sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null
ip netns exec ns_ground sysctl -w net.ipv4.conf.default.rp_filter=0 >/dev/null
ip netns exec ns_ground ip link set veth_g up
ip netns exec ns_ground ip addr add 10.53.0.20/32 dev veth_g
ip netns exec ns_ground ip route add 10.53.0.1 dev veth_g
ip netns exec ns_ground ip route add default via 10.53.0.1 dev veth_g
ip netns exec ns_ground sysctl -w net.ipv4.conf.veth_g.rp_filter=0 >/dev/null

# Apply emulation delay on ISL
if [ "$ISL_DELAY" != "0ms" ] && [ "$ISL_DELAY" != "0us" ] && [ "$ISL_DELAY" != "0" ]; then
    echo "[SETUP] Applying ISL delay ($ISL_DELAY) on SAT-CU <-> SAT-DU link..."
    ip netns exec ns_sat_cu tc qdisc add dev veth_isl_cu root netem delay "$ISL_DELAY"
    ip netns exec ns_sat_du tc qdisc add dev veth_isl_du root netem delay "$ISL_DELAY"
fi

# Apply emulation delay on Feeder Link if requested
if [ "$FEEDER_DELAY" != "0ms" ] && [ "$FEEDER_DELAY" != "0us" ] && [ "$FEEDER_DELAY" != "0" ]; then
    echo "[SETUP] Applying Feeder link delay ($FEEDER_DELAY) on SAT-CU <-> Host link..."
    tc qdisc add dev veth_fdr_host root netem delay "$FEEDER_DELAY"
    ip netns exec ns_sat_cu tc qdisc add dev veth_fdr_cu root netem delay "$FEEDER_DELAY"
fi

echo "[SETUP] ISL Satellite Network successfully established:"
echo "  - Satellite 1 (CU):   SAT-CU-01 in ns_sat_cu (ISL: 10.20.0.10, Feeder: 10.53.0.30)"
echo "  - Satellite 2 (DU2):  SAT-DU-01 in ns_sat_du (ISL: 10.20.0.20)"
echo "  - Ground DU1:         DU1 in ns_ground (10.53.0.20)"
echo "  - Ground Core:        Open5GS AMF 10.53.0.10, UPF 10.53.0.11"
echo "  - ISL Delay:          $ISL_DELAY"
echo "  - Feeder Delay:       $FEEDER_DELAY"
