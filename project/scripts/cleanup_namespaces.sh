#!/bin/bash
# cleanup_namespaces.sh - Clean up network namespaces and virtual interfaces for Scenario 5

echo "[CLEANUP] Removing network namespaces and veth pairs..."

# Remove namespaces if they exist
ip netns del ns_ground 2>/dev/null || true
ip netns del ns_space 2>/dev/null || true

# Remove veth devices if they still exist on host
ip link del veth_g_host 2>/dev/null || true
ip link del veth_s_host 2>/dev/null || true

# Remove route if it exists
ip route del 10.53.0.30/32 2>/dev/null || true

# Note: keep 10.53.0.10/32 and 10.53.0.11/32 on lo if Open5GS is running, or clean if explicitly requested:
if [ "$1" == "--all" ]; then
    ip addr del 10.53.0.10/32 dev lo 2>/dev/null || true
    ip addr del 10.53.0.11/32 dev lo 2>/dev/null || true
fi

echo "[CLEANUP] Done."

