#!/usr/bin/env python3
"""Exercise the real App/States with the test-only UART shim, network offline."""
import argparse
import json
import time
from collect import Connection

ap=argparse.ArgumentParser()
ap.add_argument('--port',default='/dev/cu.usbserial-110')
ap.add_argument('--out',required=True)
ap.add_argument('--subject',required=True)
ap.add_argument('--repeats',type=int,default=3)
ap.add_argument('--replay',type=int,choices=[0,1],default=1)
ap.add_argument('--truth',type=int,choices=[0,1])
ap.add_argument('--faults',type=int,nargs='+')
ap.add_argument('--warmup',type=int,default=0)
args=ap.parse_args()
c=Connection(args.port,args.out)


def until(kind,timeout,label):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        raw=c.serial.readline()
        if not raw:
            continue
        try:
            value=json.loads(raw)
        except ValueError:
            value={'kind':'console','text':raw.decode(errors='replace')}
        c.save({'subject':args.subject,'label':label,'device':value})
        if value.get('kind')==kind or (kind=='idle' and value.get('state')=='idle'):
            return value
    raise TimeoutError(f'{label}: {kind}')


def run_case(fault,target,truth,i,prefix=''):
        if args.truth is not None: truth=args.truth
        label=prefix+f'fault{fault}-cmd{target}-truth{truth}-repeat{i}'
        request=f'F {fault} {target} {args.replay} {truth}'
        c.serial.write((request+'\n').encode())
        until('fault-armed',10,label)
        c.save({'subject':args.subject,'label':label,'request':request,'kind':'begin'})
        c.serial.write(b'S\n')
        until('idle',15,label)
        c.serial.write(b'D\n')
        until('uart-trace',5,label)
        if fault==2 and target==4:
            # Retain the same stream/UART and fault's pending late bytes. Only
            # this late case adds actual UI follow-ups; no F/reset in between.
            for next_scan in (1,2):
                following=label+f'-next{next_scan}'
                c.save({'subject':args.subject,'label':following,'request':'S','kind':'begin'})
                c.serial.write(b'S\n')
                until('idle',15,following)
                c.serial.write(b'D\n')
                until('uart-trace',5,following)


for i in range(args.warmup): run_case(0,4,1,i,'warmup-')
cases=[(f,4,0 if f in (13,14) else 1) for f in range(15)]
cases += [(1,1,1),(1,2,1)]
if args.faults is not None: cases=[x for x in cases if x[0] in args.faults]
for fault,target,truth in cases:
    for i in range(args.repeats): run_case(fault,target,truth,i)
    print(f'{args.subject} fault {fault} target {target}: {args.repeats} scans',flush=True)
print('Terminal App suite complete',flush=True)
