#!/bin/bash
# verify_isl_network.sh - Verify reachability and latency across ISL, Feeder, and Service links
set -e

echo "============================================================"
echo "           SATELLITE ISL NETWORK VERIFICATION"
echo "============================================================"

echo ""
echo "[TEST 1] Testing ISL Link: SAT-CU-01 (ns_sat_cu) -> SAT-DU-01 (10.20.0.20)..."
ip netns exec ns_sat_cu ping -c 4 -i 0.2 10.20.0.20

echo ""
echo "[TEST 2] Testing ISL Link: SAT-DU-01 (ns_sat_du) -> SAT-CU-01 (10.20.0.10)..."
ip netns exec ns_sat_du ping -c 4 -i 0.2 10.20.0.10

echo ""
echo "[TEST 3] Testing Feeder Link: SAT-CU-01 (ns_sat_cu) -> Ground AMF (10.53.0.10)..."
ip netns exec ns_sat_cu ping -c 4 -i 0.2 10.53.0.10

echo ""
echo "[TEST 4] Testing Feeder Link: SAT-CU-01 (ns_sat_cu) -> Ground UPF (10.53.0.11)..."
ip netns exec ns_sat_cu ping -c 4 -i 0.2 10.53.0.11

echo ""
echo "[TEST 5] Testing Ground Backhaul: DU1 (ns_ground) -> SAT-CU-01 (10.53.0.30)..."
ip netns exec ns_ground ping -c 4 -i 0.2 10.53.0.30

echo ""
echo "[TEST 6] Testing Ground F1 Interface: DU1 (ns_ground) -> SAT-CU-01 F1 IP (10.20.0.10)..."
ip netns exec ns_ground ping -c 4 -i 0.2 10.20.0.10

echo ""
echo "[TEST 7] Testing Service Link RF ZMQ: SAT-DU-01 (ns_sat_du) -> Ground UE (10.20.0.1)..."
ip netns exec ns_sat_du ping -c 4 -i 0.2 10.20.0.1

echo ""
echo "============================================================"
echo "       ALL SATELLITE NETWORK PATHS VERIFIED SUCCESSFULLY"
echo "============================================================"
