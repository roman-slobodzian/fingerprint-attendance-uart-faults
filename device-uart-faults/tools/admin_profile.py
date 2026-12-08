#!/usr/bin/env python3
"""Read module versions and profile documented volatile soft reset.

No database/parameter write or physical power cycle; inventory checked afterward.
"""
import argparse
from collect import Connection
from analyze import frames

ap=argparse.ArgumentParser()
ap.add_argument('--port',default='/dev/cu.usbserial-110')
ap.add_argument('--out',required=True)
ap.add_argument('--samples',type=int,default=20)
args=ap.parse_args()
c=Connection(args.port,args.out)
c.raw('admin-password',1000,(0,[0x13,0,0,0,0]),early=True)
c.raw('admin-before-count',1000,(0,[0x1D]),early=True)
for code in (0x36,0x39,0x3A,0x3C):
    d=c.raw(f'admin-read-{code:02x}',1000,(0,[code]),early=True)
    print(f'{code:02x}',frames(d['rx']),flush=True)
for i in range(args.samples):
    d=c.raw(f'soft-reset-{i}',300,(0,[0x3D]))
    fs,stray=frames(d['rx'])
    print('reset',i,'frames',len(fs),'extra',stray,flush=True)
    c.raw(f'after-reset-before-password-capture-{i}',1000,(0,[1]),early=True)
    c.raw(f'after-reset-password-{i}',1000,(0,[0x13,0,0,0,0]),early=True)
c.raw('admin-after-count',1000,(0,[0x1D]),early=True)
c.raw('admin-after-index',1000,(0,[0x1F,0]),early=True)
c.raw('admin-end-idle',5000)
