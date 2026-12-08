#!/usr/bin/env python3
"""Read the final uninjected touch-mode firmware while the operator checks it."""
import argparse
import json
import time
from collect import Connection

ap=argparse.ArgumentParser()
ap.add_argument('--port',default='/dev/cu.usbserial-110')
ap.add_argument('--out',required=True)
ap.add_argument('--seconds',type=int,default=90)
args=ap.parse_args()
c=Connection(args.port,args.out)
accepted=refused=0
end=time.monotonic()+args.seconds
while time.monotonic()<end:
    raw=c.serial.readline()
    if not raw:continue
    try:value=json.loads(raw)
    except (ValueError,UnicodeDecodeError):value={'kind':'console','text':raw.decode(errors='replace')}
    c.save({'device':value,'label':'final-uninjected-touch-check'})
    if value.get('kind')=='decision':
        assert value['gpio_readback']==int(value['access_granted'])
        if value['access_granted']:
            assert value['id'] in (1,2)
            accepted+=1
        else:refused+=1
        print('Normal touch decision:',value,flush=True)
    if accepted and refused:
        c.save({'kind':'interactive-check-complete','accepted':accepted,'refused':refused})
        print('PASS normal touch acceptance/refusal and GPIO2 agreement',flush=True)
        break
else:
    raise SystemExit(f'Incomplete operator check: accepted={accepted}, refused={refused}')
