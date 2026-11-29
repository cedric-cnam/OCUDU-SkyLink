#!/bin/bash
# setup_namespaces.sh - Configure network namespaces and routing for Scenario 5 (CU_L, D1_g, D2_L)
set -e

FEEDER_DELAY="${1:-7ms}"

echo "[SETUP] Cleaning up old interfaces and namespaces..."
ip netns del ns_ground 2>/dev/null || true
ip netns del ns_space 2>/dev/null || true
ip link del veth_g_host 2>/dev/null || true
ip link del veth_s_host 2>/dev/null || true
ip route del 10.53.0.30/32 2>/dev/null || true

echo "[SETUP] Enabling IPv4 forwarding and disabling rp_filter..."
sysctl -w net.ipv4.ip_forward=1 >/dev/null
sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null
sysctl -w net.ipv4.conf.default.rp_filter=0 >/dev/null
sysctl -w net.ipv4.conf.ogstun.rp_filter=0 2>/dev/null || true

echo "[SETUP] Ensuring Open5GS IPs are present on host loopback..."
ip addr add 10.53.0.10/32 dev lo 2>/dev/null || true
ip addr add 10.53.0.11/32 dev lo 2>/dev/null || true

echo "[SETUP] Creating namespaces ns_ground and ns_space..."
ip netns add ns_ground
ip netns add ns_space

echo "[SETUP] Creating veth pairs..."
ip link add veth_g type veth peer name veth_g_host
ip link add veth_s type veth peer name veth_s_host

echo "[SETUP] Assigning veth endpoints to namespaces..."
ip link set veth_g netns ns_ground
ip link set veth_s netns ns_space

echo "[SETUP] Configuring host gateway endpoints..."
ip link set veth_g_host up
ip addr add 10.53.0.1/24 dev veth_g_host
sysctl -w net.ipv4.conf.veth_g_host.rp_filter=0 >/dev/null

ip link set veth_s_host up
ip addr add 10.20.0.1/24 dev veth_s_host
sysctl -w net.ipv4.conf.veth_s_host.rp_filter=0 >/dev/null

echo "[SETUP] Configuring ns_ground (DU1)..."
ip netns exec ns_ground ip link set lo up
ip netns exec ns_ground ip link set veth_g up
ip netns exec ns_ground ip addr add 10.53.0.20/24 dev veth_g
ip netns exec ns_ground ip route add default via 10.53.0.1
ip netns exec ns_ground sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null
ip netns exec ns_ground sysctl -w net.ipv4.conf.veth_g.rp_filter=0 >/dev/null

echo "[SETUP] Configuring ns_space (CU & DU2)..."
ip netns exec ns_space ip link set lo up
ip netns exec ns_space ip link set veth_s up
ip netns exec ns_space ip addr add 10.20.0.10/24 dev veth_s
ip netns exec ns_space ip addr add 10.20.0.20/24 dev veth_s
ip netns exec ns_space ip addr add 10.53.0.30/32 dev veth_s
ip netns exec ns_space ip route add default via 10.20.0.1
ip netns exec ns_space sysctl -w net.ipv4.conf.all.rp_filter=0 >/dev/null
ip netns exec ns_space sysctl -w net.ipv4.conf.veth_s.rp_filter=0 >/dev/null
ip netns exec ns_space sysctl -w net.ipv4.conf.all.route_localnet=1 >/dev/null
ip netns exec ns_space iptables -t nat -F 2>/dev/null || true
ip netns exec ns_space iptables -t nat -A OUTPUT -d 127.0.0.7 -p udp --dport 2152 -j DNAT --to-destination 10.53.0.11 2>/dev/null || true
ip netns exec ns_space iptables -t nat -A OUTPUT -d 127.0.0.5 -p sctp --dport 38412 -j DNAT --to-destination 10.53.0.10 2>/dev/null || true

echo "[SETUP] Configuring host routing to Space CU feeder IP (10.53.0.30)..."
ip route add 10.53.0.30/32 via 10.20.0.10 dev veth_s_host

if [ "$FEEDER_DELAY" != "0ms" ] && [ "$FEEDER_DELAY" != "0" ]; then
    echo "[SETUP] Applying feeder link propagation delay ($FEEDER_DELAY) on veth_s_host..."
    tc qdisc add dev veth_s_host root netem delay "$FEEDER_DELAY"
    ip netns exec ns_space tc qdisc add dev veth_s root netem delay "$FEEDER_DELAY" 2>/dev/null || true
fi

echo "[SETUP] Network topology successfully established:"
echo "  - Open5GS Ground:  10.53.0.10 (AMF), 10.53.0.11 (UPF)"
echo "  - Ground DU1:      10.53.0.20 (ns_ground)"
echo "  - Space CU:        10.20.0.10 (ISL), 10.53.0.30 (Feeder NG/N3) (ns_space)"
echo "  - Space DU2:       10.20.0.20 (ISL) (ns_space)"
echo "  - Feeder Delay:    $FEEDER_DELAY"

