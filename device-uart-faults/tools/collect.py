#!/usr/bin/env python3
"""Capture ESP32 JSON lines unchanged, with host request/receipt metadata.

Use the PlatformIO Python (has pyserial). No fingerprint image/template data.
"""
import argparse
import datetime as dt
import json
import time
from pathlib import Path
import serial


def command(payload):
    payload = bytes(payload)
    body = bytes([1, 0, len(payload) + 2]) + payload
    return (bytes.fromhex('ef01ffffffff') + body + sum(body).to_bytes(2, 'big')).hex()


class Connection:
    def __init__(self, port, output):
        self.output = Path(output)
        self.output.parent.mkdir(parents=True, exist_ok=True)
        self.file = self.output.open('a', buffering=1)
        self.serial = serial.Serial(port=None, baudrate=115200, timeout=0.1)
        self.serial.dtr = False
        self.serial.rts = False
        self.serial.port = port
        self.serial.open()
        self.index = 0
        # CH340 interfaces may reset the ESP32 on open even with DTR/RTS low.
        # Preserve the startup log and never send a command into the ROM boot.
        end = time.monotonic() + 3
        while time.monotonic() < end:
            raw = self.serial.readline()
            if not raw:
                continue
            try:
                value = json.loads(raw)
            except (ValueError, UnicodeDecodeError):
                value = {'kind': 'console', 'text': raw.decode(errors='replace')}
            self.save(value)
            if value.get('kind') in ('ready', 'terminal-ready', 'live-ready'):
                break

    def request(self, text, label, timeout=15):
        self.index += 1
        self.serial.write((text + '\n').encode())
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            raw = self.serial.readline()
            if not raw:
                continue
            try:
                value = json.loads(raw)
            except (ValueError, UnicodeDecodeError):
                self.save({'kind': 'console', 'text': raw.decode(errors='replace')})
                continue
            if value.get('kind') == 'ready':
                self.save(value)
                continue
            self.save({'label': label, 'request': text, 'device': value})
            if 'error' in value:
                raise RuntimeError(value)
            if text.startswith(('T ', 'M ', 'W ')) and value.get('kind') != 'done':
                continue
            if self.index % 20 == 0:
                print(f'{self.index} requests captured: {label}', flush=True)
            return value
        raise TimeoutError(text)

    def save(self, record):
        record['host_utc'] = dt.datetime.now(dt.timezone.utc).isoformat()
        self.file.write(json.dumps(record, separators=(',', ':')) + '\n')

    def raw(self, label, window, *tx, early=False):
        return self.request(('Y ' if early else 'X ') + str(window) + ''.join(
            f' {offset}:{command(payload)}' for offset, payload in tx), label,
            window / 1000 + 10)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--port', default='/dev/cu.usbserial-110')
    ap.add_argument('--out', required=True)
    ap.add_argument('--samples', type=int, default=50)
    ap.add_argument('mode', choices=['profile', 'finger', 'sequence', 'suite', 'alignment', 'request'])
    ap.add_argument('request', nargs='?')
    args = ap.parse_args()
    c = Connection(args.port, args.out)
    if args.mode == 'request':
        print(json.dumps(c.request(args.request, 'manual', 60)))
        return
    if args.mode == 'alignment':
        for target in (1,2,4):
            c.request(f'T 1 2 {target} 5 1',f'fixed-queue-late-cmd{target}',180)
        print('Fixed-queue alignment rerun complete',flush=True)
        return
    if args.mode == 'suite':
        cases = [(1,0,4,50,1),(1,0,4,50,0)]
        cases += [(1,f,4,5,0 if f in (13,14) else 1) for f in range(1,15)]
        cases += [(1,f,target,3,1) for target in (1,2) for f in (1,2,3,5)]
        cases += [(0,0,1,50,0)]
        cases += [(0,f,1,5,0) for f in (1,2,3,4,5,7,9,10,11,12)]
        for replay,fault,target,repeat,truth in cases:
            label=f'{"replay" if replay else "live"}-fault{fault}-cmd{target}-truth{truth}'
            c.request(f'T {replay} {fault} {target} {repeat} {truth}',label,180)
            print(label,flush=True)
        c.request('M 21 1000','immediate-replay-cost',120)
        print(f'Captured suite in {args.out}',flush=True)
        return
    c.raw('startup-idle', 5000)
    c.raw('verify-password', 1000, (0, [0x13, 0, 0, 0, 0]))
    if args.mode == 'profile':
        for i in range(20):
            c.raw(f'parameters-{i}', 250, (0, [0x0F]))
            c.raw(f'count-{i}', 250, (0, [0x1D]))
        for i in range(args.samples):
            c.raw(f'capture-{i}', 500, (0, [1]))
        for offset in [0, 1000, 5000, 10000, 25000, 50000, 100000]:
            for i in range(10):
                c.raw(f'busy-capture-parameters-{offset}-{i}', 600,
                      (0, [1]), (offset, [0x0F]))
    else:
        # No automatic enrollment. The operator supplies the physical finger.
        for i in range(args.samples):
            prefix='finger' if args.mode=='finger' else 'unattended-sequence'
            c.raw(f'{prefix}-capture-{i}', 600, (0, [1]))
            c.raw(f'{prefix}-convert-{i}', 600, (0, [2, 1]))
            c.raw(f'{prefix}-search-{i}', 600, (0, [0x04, 1, 0, 0, 0, 0x96]))
    c.raw('end-idle', 5000)
    print(f'Captured {c.index} requests in {args.out}', flush=True)


if __name__ == '__main__':
    main()
