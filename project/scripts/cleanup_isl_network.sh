#!/bin/bash
# cleanup_isl_network.sh - Clean up satellite ISL and feeder network namespaces & interfaces
set -e

echo "[CLEANUP] Tearing down satellite namespaces and interfaces..."

# Delete namespaces
ip netns del ns_sat_cu 2>/dev/null || true
ip netns del ns_sat_du 2>/dev/null || true
ip netns del ns_space 2>/dev/null || true
ip netns del ns_ground 2>/dev/null || true

# Delete remaining veth interfaces
ip link del veth_isl_cu 2>/dev/null || true
ip link del veth_isl_du 2>/dev/null || true
ip link del veth_svc_du 2>/dev/null || true
ip link del veth_svc_host 2>/dev/null || true
ip link del veth_fdr_cu 2>/dev/null || true
ip link del veth_fdr_host 2>/dev/null || true
ip link del veth_g 2>/dev/null || true
ip link del veth_g_host 2>/dev/null || true
ip link del veth_s 2>/dev/null || true
ip link del veth_s_host 2>/dev/null || true

# Remove routing rules
ip route del 10.20.0.0/24 2>/dev/null || true
ip route del 10.53.0.30/32 2>/dev/null || true

echo "[CLEANUP] Network namespaces and interfaces successfully cleaned up."
