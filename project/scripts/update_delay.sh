#!/bin/bash
# update_delay.sh - Set or update the simulated NTN propagation delay in milliseconds

DELAY_MS="${1:-7.0}"
DOPPLER_HZ="${2:-0.0}"

echo "$DELAY_MS" > /tmp/ntn_delay_ms
echo "$DOPPLER_HZ" > /tmp/ntn_doppler_hz

echo "[NTN Delay] Updated target delay to ${DELAY_MS} ms, Doppler shift to ${DOPPLER_HZ} Hz."

