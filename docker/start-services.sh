#!/bin/bash
set -euo pipefail

PIDS=()

cleanup() {
    echo "[DOCKER] Shutting down Open5GS and MongoDB..."
    for pid in "${PIDS[@]}"; do
        kill "$pid" 2>/dev/null || true
    done
    wait 2>/dev/null || true
}
trap cleanup SIGINT SIGTERM

mkdir -p /workspace/mongodb/data /workspace/mongodb/logs /var/log/open5gs

# Ensure Open5GS AMF/UPF and RAN loopback aliases exist on lo.
for addr in \
    10.53.0.10/32 \
    10.53.0.11/32 \
    127.0.0.5/8 \
    127.0.10.1/8 \
    127.0.10.2/8 \
    127.0.10.3/8 \
    127.0.20.1/8 \
    127.0.20.2/8
do
    ip addr add "$addr" dev lo 2>/dev/null || true
done

# Enable IPv4 forwarding and provision UPF ogstun interface (since systemd is absent in Docker).
sysctl -w net.ipv4.ip_forward=1 >/dev/null 2>&1 || true

if ! ip link show ogstun >/dev/null 2>&1; then
    ip tuntap add name ogstun mode tun
fi
ip addr add 10.45.0.1/16 dev ogstun 2>/dev/null || true
ip addr add 2001:db8:cafe::1/48 dev ogstun 2>/dev/null || true
ip link set ogstun up

iptables -t nat -C POSTROUTING -s 10.45.0.0/16 ! -o ogstun -j MASQUERADE 2>/dev/null || \
    iptables -t nat -A POSTROUTING -s 10.45.0.0/16 ! -o ogstun -j MASQUERADE 2>/dev/null || true

# Start MongoDB and wait until ready.
mongod \
    --bind_ip_all \
    --dbpath /workspace/mongodb/data \
    --logpath /workspace/mongodb/logs/mongod.log &
PIDS+=($!)

for _ in $(seq 1 30); do
    if mongosh --quiet --eval 'db.adminCommand({ ping: 1 })' >/dev/null 2>&1; then
        break
    fi
    sleep 1
done

if ! mongosh --quiet --eval 'db.adminCommand({ ping: 1 })' >/dev/null 2>&1; then
    echo "[DOCKER] ERROR: MongoDB failed to become ready within 30s" >&2
    exit 1
fi

# Idempotently seed the two default test USIMs if open5gs-dbctl is mounted in /workspace.
DBCTL="/workspace/project/scripts/open5gs-dbctl"
if [ -x "$DBCTL" ] || [ -f "$DBCTL" ]; then
    chmod +x "$DBCTL" 2>/dev/null || true
    "$DBCTL" add 999700123456780 00112233445566778899aabbccddeeff 63BFA50EE6523365FF14C1F45F88737D >/dev/null 2>&1 || true
    "$DBCTL" add 999700123456781 00112233445566778899aabbccddeeff 63BFA50EE6523365FF14C1F45F88737D >/dev/null 2>&1 || true
fi

# Start the Open5GS 5G SA core daemons in dependency order.
open5gs-nrfd -c /etc/open5gs/nrf.yaml &
PIDS+=($!)
sleep 1

open5gs-scpd -c /etc/open5gs/scp.yaml &
PIDS+=($!)
sleep 1

for svc_cfg in \
    "open5gs-ausfd /etc/open5gs/ausf.yaml" \
    "open5gs-udmd /etc/open5gs/udm.yaml" \
    "open5gs-udrd /etc/open5gs/udr.yaml" \
    "open5gs-pcfd /etc/open5gs/pcf.yaml" \
    "open5gs-bsfd /etc/open5gs/bsf.yaml" \
    "open5gs-nssfd /etc/open5gs/nssf.yaml"
do
    read -r bin cfg <<< "$svc_cfg"
    "$bin" -c "$cfg" &
    PIDS+=($!)
done
sleep 2

open5gs-amfd -c /etc/open5gs/amf.yaml &
PIDS+=($!)
open5gs-smfd -c /etc/open5gs/smf.yaml &
PIDS+=($!)
open5gs-upfd -c /etc/open5gs/upf.yaml &
PIDS+=($!)

echo "[DOCKER] MongoDB and Open5GS 5G SA core started (ogstun=10.45.0.1/16, AMF=127.0.0.5+10.53.0.10, UPF=10.53.0.11)."
wait -n
