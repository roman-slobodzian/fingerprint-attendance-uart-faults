#!/usr/bin/env python3
"""Private local backup; never archive its bytes in research results.

Bounded chunks let esptool retry CH340 serial transfers without restarting 4MB.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ap = argparse.ArgumentParser()
ap.add_argument('--esptool', required=True)
ap.add_argument('--port', required=True)
ap.add_argument('--directory', required=True)
args = ap.parse_args()
dest = Path(args.directory)
dest.mkdir(parents=True, exist_ok=True)
os.chmod(dest, 0o700)
chunk = 0x10000
for offset in range(0, 0x400000, chunk):
    target = dest / f'{offset:06x}.bin'
    if target.exists() and target.stat().st_size == chunk:
        continue
    for attempt in range(5):
        result = subprocess.run([sys.executable, args.esptool, '--chip', 'esp32',
            '--port', args.port, '--baud', '115200', 'read_flash', hex(offset),
            hex(chunk), str(target)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        (dest / 'transfer.txt').write_bytes(result.stdout)
        if result.returncode == 0 and target.stat().st_size == chunk:
            os.chmod(target, 0o600)
            print(f'Backed up {offset+chunk}/{0x400000} bytes', flush=True)
            break
    else:
        raise SystemExit(f'Backup failed at {offset:#x}; inspect private transfer.txt')
with (dest/'original-flash.bin').open('wb') as out:
    for offset in range(0,0x400000,chunk):
        out.write((dest/f'{offset:06x}.bin').read_bytes())
os.chmod(dest/'original-flash.bin',0o600)
print('Private original flash backup complete',flush=True)
