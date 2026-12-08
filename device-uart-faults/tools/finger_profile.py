#!/usr/bin/env python3
"""Operator holds enrolled test finger; physical latency/busy + method check."""
import argparse
from collect import Connection
from analyze import frames

ap=argparse.ArgumentParser()
ap.add_argument('--port',default='/dev/cu.usbserial-110')
ap.add_argument('--out',required=True)
ap.add_argument('--samples',type=int,default=50)
ap.add_argument('--skip-busy',action='store_true')
args=ap.parse_args()
c=Connection(args.port,args.out)
c.raw('finger-verify-password',1000,(0,[0x13,0,0,0,0]),early=True)
for i in range(args.samples):
    for label,payload in [('capture',[1]),('convert',[2,1]),('search',[4,1,0,0,0,150])]:
        c.raw(f'enrolled-id1-{label}-{i}',1000,(0,payload),early=True)
    if i%10==9:
        print(f'Physical enrolled-finger sequences: {i+1}/{args.samples}',flush=True)
print('NOMINAL_COMPLETE: keep the same finger in place for busy-command profiling.',flush=True)
for offset in ([] if args.skip_busy else [0,1000,5000,10000,25000,50000,100000]):
    for i in range(10):
        c.raw(f'busy-enrolled-capture-parameters-{offset}-{i}',1000,
              (0,[1]),(offset,[0x0F]),early=True)
    print(f'Busy offset {offset} us complete',flush=True)
c.request('T 0 0 4 4 1','live-enrolled-id1',120)
print('FINGER_PROFILE_COMPLETE: remove the finger. Method live compatibility recorded.',flush=True)
