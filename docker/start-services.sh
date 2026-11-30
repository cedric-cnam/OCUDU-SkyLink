#!/bin/bash
set -e

mkdir -p /workspace/mongodb/data /workspace/mongodb/logs

mongod \
  --bind_ip_all \
  --dbpath /workspace/mongodb/data \
  --logpath /workspace/mongodb/logs/mongod.log &

until mongosh --quiet --eval 'db.adminCommand({ ping: 1 })' >/dev/null 2>&1; do
  sleep 1
done

open5gs-amfd -c /etc/open5gs/amf.yaml &
open5gs-smfd -c /etc/open5gs/smf.yaml &
open5gs-upfd -c /etc/open5gs/upf.yaml &

wait -n