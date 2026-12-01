#!/bin/bash
# Complete clean-up script for 5G SA Multi-Connectivity simulation

# Disable bash job monitoring to prevent "Killed" subshell messages
set +m

# Ensure terminal is sane, cursor visible, and carriage-return on newline is restored
stty sane 2>/dev/null || true
stty onlcr opost 2>/dev/null || true
printf "\r\033[0m\033[?25h"

echo ""
echo "======================================================================"
echo "                  5G SIMULATION CLEANUP UTILITY"
echo "======================================================================"
echo ""
echo "[*] Terminating running 5G processes (CU-CP, CU-UP, DU1, DU2, srsUE)..."

# 1. Kill binary processes by exact executable name (prevents self-match)
sudo killall -q -9 ocucp ocuup odu srsue iperf3 ping tail 2>/dev/null || true
sudo pkill -9 -x ocucp 2>/dev/null || true
sudo pkill -9 -x ocuup 2>/dev/null || true
sudo pkill -9 -x odu 2>/dev/null || true
sudo pkill -9 -x srsue 2>/dev/null || true
sudo pkill -9 -x iperf3 2>/dev/null || true
sudo pkill -9 -x ping 2>/dev/null || true
sudo pkill -9 -x tail 2>/dev/null || true

# 2. Kill Python scripts using character brackets to avoid self-match in pkill -f
sudo pkill -9 -f "[a]uto_switch" 2>/dev/null || true
sudo pkill -9 -f "[z]mq_delay_relay" 2>/dev/null || true

# 3. Kill any remaining processes holding virtual radio / test ports
sudo fuser -k -9 2000/tcp 2001/tcp 3000/tcp 3001/tcp 5201/tcp 2>/dev/null || true
sleep 1

echo "[*] Removing temporary scenario logs (/tmp)..."
rm -f /tmp/ue_uplink_pdcp.log /tmp/ue_downlink_pdcp.log
rm -f /tmp/switch_*.log /tmp/run_ue.log /tmp/scenario*.log /tmp/isl_*.log

echo "[*] Resetting UE network namespaces (ue_mn, ue_sn)..."
sudo ip netns del ue_mn 2>/dev/null || true
sudo ip netns del ue_sn 2>/dev/null || true
sudo ip netns add ue_mn 2>/dev/null || true
sudo ip netns exec ue_mn ip link set lo up 2>/dev/null || true
sudo ip netns add ue_sn 2>/dev/null || true
sudo ip netns exec ue_sn ip link set lo up 2>/dev/null || true

# Cleanup scenario namespaces and veth pairs if present
echo "[*] Removing satellite network namespaces and virtual interfaces..."
for ns in ns_sat_cu ns_sat_du ns_ground; do
    sudo ip netns del "$ns" 2>/dev/null || true
done
for iface in veth_fdr_host veth_svc_host veth_g_host veth_isl_cu veth_isl_du veth_isl1_cu veth_isl1_du; do
    sudo ip link del "$iface" 2>/dev/null || true
done
rm -f /tmp/ocudu_auto_netns.lock

# Restore terminal tty flags cleanly
stty sane 2>/dev/null || true
stty onlcr opost 2>/dev/null || true
printf "\r\033[0m\033[?25h"

echo ""
echo "[+] Cleanup complete! Ready to start a new scenario."
echo "======================================================================"
echo ""
