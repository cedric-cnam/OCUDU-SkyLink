#!/usr/bin/env python3
"""
Dynamic LEO Orbit Propagation Delay & Doppler Calculator for 5G NTN.

Simulates a circular LEO satellite orbit at 600 km altitude over a ground station:
  - Updates slant range propagation delay (ms) -> /tmp/ntn_delay_ms
  - Updates Doppler frequency shift (Hz) -> /tmp/ntn_doppler_hz
  - Carrier frequency: 1.93 GHz (3GPP Band n2)
"""

import math
import time
import sys
import os

R_EARTH = 6371.0e3       # Earth radius in meters
H_ORBIT = 600.0e3        # LEO altitude in meters
R_ORBIT = R_EARTH + H_ORBIT
MU = 3.986004418e14      # Standard gravitational parameter (m^3/s^2)
C = 299792458.0          # Speed of light (m/s)
FC = 1.93e9              # Carrier frequency (1.93 GHz, Band n2)

DELAY_FILE = "/tmp/ntn_delay_ms"
DOPPLER_FILE = "/tmp/ntn_doppler_hz"


def calculate_pass(t_sec, pass_duration=600.0):
    """
    Computes slant range and Doppler shift as the satellite passes overhead.
    t_sec: relative time from zenith pass (-pass_duration/2 to +pass_duration/2)
    """
    v_orbit = math.sqrt(MU / R_ORBIT) # ~7562 m/s
    omega = v_orbit / R_ORBIT

    theta = omega * t_sec
    x_sat = R_ORBIT * math.sin(theta)
    y_sat = 0.0
    z_sat = R_ORBIT * math.cos(theta)

    # Ground station at zenith position on surface (0, 0, R_EARTH)
    x_gs, y_gs, z_gs = 0.0, 0.0, R_EARTH

    dx = x_sat - x_gs
    dy = y_sat - y_gs
    dz = z_sat - z_gs
    slant_range = math.sqrt(dx*dx + dy*dy + dz*dz)

    # Delay: one-way propagation time in milliseconds
    delay_ms = (slant_range / C) * 1000.0

    # Satellite velocity vector
    vx = v_orbit * math.cos(theta)
    vy = 0.0
    vz = -v_orbit * math.sin(theta)

    # Radial velocity (rate of change of slant range)
    # dR/dt = (dx*vx + dy*vy + dz*vz) / slant_range
    vr = (dx*vx + dy*vy + dz*vz) / slant_range

    # Doppler shift: f_D = - (f_c / c) * v_r
    doppler_hz = - (FC / C) * vr

    return delay_ms, doppler_hz


def main():
    print("[*] Starting Dynamic LEO Orbit Delay & Doppler Generator...")
    print(f"  -> Orbit Altitude: {H_ORBIT/1e3:.1f} km | Carrier: {FC/1e9:.2f} GHz")
    print(f"  -> Outputs: {DELAY_FILE}, {DOPPLER_FILE}")

    pass_duration = 300.0 # 5 minutes pass simulation
    start_time = time.time()

    try:
        while True:
            elapsed = (time.time() - start_time) % pass_duration
            t_rel = elapsed - (pass_duration / 2.0)
            delay_ms, doppler_hz = calculate_pass(t_rel, pass_duration)

            with open(DELAY_FILE + ".tmp", "w") as f:
                f.write(f"{delay_ms:.4f}\n")
            os.replace(DELAY_FILE + ".tmp", DELAY_FILE)

            with open(DOPPLER_FILE + ".tmp", "w") as f:
                f.write(f"{doppler_hz:.2f}\n")
            os.replace(DOPPLER_FILE + ".tmp", DOPPLER_FILE)

            time.sleep(0.1)
    except KeyboardInterrupt:
        print("[*] Stopped dynamic orbit calculator.")


if __name__ == "__main__":
    main()

