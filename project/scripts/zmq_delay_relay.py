#!/usr/bin/env python3
"""
ZMQ Sample Delay & Doppler Relay for 5G NTN RF Emulation.

Bridges the ZeroMQ RF sample stream between DU2 (Satellite) and UE:
  - Downlink (DL): DU2 TX (tcp://127.0.0.1:3100) -> [Delay/Doppler] -> UE RX (tcp://127.0.0.1:3000)
  - Uplink   (UL): UE TX (tcp://127.0.0.1:3001)  -> [Delay/Doppler] -> DU2 RX (tcp://127.0.0.1:3101)

Supports:
  - Dynamic delay updates via /tmp/ntn_delay_ms
  - Dynamic Doppler shift via /tmp/ntn_doppler_hz
  - Thread-safe time-based sample queuing
"""

import os
import sys
import time
import zmq
import threading
import numpy as np

DEFAULT_DELAY_MS = 7.0
DELAY_FILE = "/tmp/ntn_delay_ms"
DOPPLER_FILE = "/tmp/ntn_doppler_hz"
SAMPLE_RATE = 23.04e6

class ZmqDelayRelay:
    def __init__(self, du_tx_port=3100, du_rx_port=3101, ue_rx_port=3000, ue_tx_port=3001):
        self.du_tx_port = du_tx_port
        self.du_rx_port = du_rx_port
        self.ue_rx_port = ue_rx_port
        self.ue_tx_port = ue_tx_port
        
        self.delay_sec = DEFAULT_DELAY_MS / 1000.0
        self.doppler_hz = 0.0
        self.running = True
        
        self.context = zmq.Context(io_threads=4)

    def update_params_worker(self):
        last_delay = self.delay_sec
        last_doppler = self.doppler_hz
        while self.running:
            try:
                if os.path.exists(DELAY_FILE):
                    with open(DELAY_FILE, "r") as f:
                        val = float(f.read().strip())
                        self.delay_sec = max(0.0, val / 1000.0)
                        if abs(self.delay_sec - last_delay) > 1e-5:
                            print(f"[ZMQ Relay] Dynamic delay updated: {self.delay_sec * 1000.0:.2f} ms")
                            last_delay = self.delay_sec
            except Exception:
                pass

            try:
                if os.path.exists(DOPPLER_FILE):
                    with open(DOPPLER_FILE, "r") as f:
                        val = float(f.read().strip())
                        self.doppler_hz = val
                        if abs(self.doppler_hz - last_doppler) > 1.0:
                            print(f"[ZMQ Relay] Dynamic Doppler shift updated: {self.doppler_hz:.1f} Hz")
                            last_doppler = self.doppler_hz
            except Exception:
                pass

            time.sleep(0.05)

    def relay_direction(self, in_endpoint, out_endpoint, is_dl=True):
        """Relays sample packets with target time delay."""
        in_sock = self.context.socket(zmq.PULL if is_dl else zmq.SUB)
        if not is_dl:
            in_sock.setsockopt(zmq.SUBSCRIBE, b"")
        in_sock.bind(in_endpoint)

        out_sock = self.context.socket(zmq.PUB if is_dl else zmq.PUSH)
        out_sock.bind(out_endpoint)

        print(f"[ZMQ Relay] Channel {'DL' if is_dl else 'UL'} listening on {in_endpoint} -> forwarding to {out_endpoint}")

        queue = []
        phase = 0.0
        two_pi = 2.0 * np.pi

        while self.running:
            try:
                # Non-blocking poll for incoming sample burst
                if in_sock.poll(timeout=1):
                    msg = in_sock.recv(flags=zmq.NOBLOCK)
                    recv_time = time.time()
                    queue.append((recv_time, msg))

                # Flush packets that have satisfied the delay requirement
                now = time.time()
                while queue and (now - queue[0][0]) >= self.delay_sec:
                    _, packet = queue.pop(0)

                    # Apply Doppler frequency shift if requested
                    if self.doppler_hz != 0.0 and len(packet) > 0:
                        try:
                            samples = np.frombuffer(packet, dtype=np.complex64)
                            n = len(samples)
                            dt = 1.0 / SAMPLE_RATE
                            t = np.arange(n) * dt
                            rotator = np.exp(1j * (phase + 2.0 * np.pi * self.doppler_hz * t)).astype(np.complex64)
                            phase = (phase + 2.0 * np.pi * self.doppler_hz * n * dt) % two_pi
                            shifted_samples = samples * rotator
                            packet = shifted_samples.tobytes()
                        except Exception:
                            pass

                    out_sock.send(packet, flags=zmq.NOBLOCK)
            except zmq.ZMQError:
                time.sleep(0.0001)
            except Exception as e:
                time.sleep(0.001)

    def start(self):
        # Write default delay file if not present
        if not os.path.exists(DELAY_FILE):
            with open(DELAY_FILE, "w") as f:
                f.write(f"{DEFAULT_DELAY_MS}\n")

        t_param = threading.Thread(target=self.update_params_worker, daemon=True)
        t_param.start()

        # DL: DU2 TX (tcp://127.0.0.1:3100) -> UE RX (tcp://127.0.0.1:3000)
        t_dl = threading.Thread(
            target=self.relay_direction,
            args=(f"tcp://127.0.0.1:{self.du_tx_port}", f"tcp://127.0.0.1:{self.ue_rx_port}", True),
            daemon=True
        )
        # UL: UE TX (tcp://127.0.0.1:3001) -> DU2 RX (tcp://127.0.0.1:{self.du_rx_port})
        t_ul = threading.Thread(
            target=self.relay_direction,
            args=(f"tcp://127.0.0.1:{self.ue_tx_port}", f"tcp://127.0.0.1:{self.du_rx_port}", False),
            daemon=True
        )

        t_dl.start()
        t_ul.start()
        print(f"[*] ZMQ Dynamic Delay Relay running (Delay: {self.delay_sec * 1000:.1f}ms). Press Ctrl+C to stop.")

        try:
            while self.running:
                time.sleep(1)
        except KeyboardInterrupt:
            print("[*] Stopping ZMQ Relay...")
            self.running = False


if __name__ == "__main__":
    relay = ZmqDelayRelay()
    relay.start()

