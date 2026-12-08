#!/usr/bin/env python3
"""Build/upload/record the three subjects sequentially on one ESP32.

Requires the connected board, PlatformIO toolchain and pyserial Python. Explicitly
flashes firmware; original flash must have been privately backed up beforehand.
"""
import argparse
import datetime as dt
import hashlib
import json
import os
import re
from pathlib import Path
import subprocess
import sys
from analyze import ROOT

ap=argparse.ArgumentParser()
ap.add_argument('phase',choices=['probe','terminal','cost','live','alignment'])
ap.add_argument('--subjects',nargs='+',choices=['stock','pr143','method'],default=['stock','pr143','method'])
ap.add_argument('--port',default='/dev/cu.usbserial-110')
ap.add_argument('--core',default=str(ROOT/'build/pio-core'))
ap.add_argument('--prompt',action='store_true')
ap.add_argument('--tag',default='')
args=ap.parse_args()
if args.tag and not re.fullmatch(r'[A-Za-z0-9_-]+',args.tag): raise SystemExit('Use letters/digits/_/- for the run tag.')
repo=ROOT.parent
subprocess.run(['shasum','-c','SHA256SUMS'],cwd=ROOT.parent/'host-uart-faults',check=True)
env=os.environ.copy()
env['PLATFORMIO_CORE_DIR']=args.core
env['PLATFORMIO_SETTING_ENABLE_TELEMETRY']='no'
for subject in args.subjects:
    suffix='-'+args.tag if args.tag else ''
    name=f'{args.phase}-{subject}{suffix}'
    complete=ROOT/'out'/f'completed-{name}.json'
    if complete.exists():
        print('Already completed:',name,flush=True);continue
    prefix={'probe':'suite','terminal':'terminal','cost':'production-cost','live':'terminal-live','alignment':'alignment'}[args.phase]
    output=ROOT/'out'/f'{prefix}-{subject}{suffix}.jsonl'
    if output.exists(): raise SystemExit(f'{output} exists without completion marker; preserve/rename failed attempt before rerunning.')
    project={'probe':ROOT/'firmware','terminal':ROOT/'integration','cost':ROOT/'cost-firmware','live':ROOT/'integration','alignment':ROOT/'firmware'}[args.phase]
    target='lab_'+subject if args.phase in ('terminal','live') else subject
    print('Flashing',name,flush=True)
    with (ROOT/'build'/f'{name}-upload.txt').open('w') as log:
        subprocess.run(['pio','run','-d',str(project),'-e',target,'-t','upload',
            '--upload-port',args.port],env=env,stdout=log,stderr=subprocess.STDOUT,check=True)
    build=(ROOT/'build/pio'/subject if args.phase in ('probe','alignment') else
           ROOT/'build/cost-pio'/subject if args.phase=='cost' else project/'.pio/build'/target)
    image=build/'firmware.bin'
    metadata=dict(phase=args.phase,subject=subject,utc=dt.datetime.now(dt.timezone.utc).isoformat(),
        run_tag=args.tag,
        firmware_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),firmware_bytes=image.stat().st_size,
        profile=json.loads((ROOT/'out/measured-profile.json').read_text()),output=output.name)
    paths=[*sorted((ROOT/'firmware/src').glob('*.*')),*sorted((ROOT/'method').glob('*.h')),*sorted((ROOT/'method').glob('*.cpp'))]
    paths += [project/'platformio.ini']
    if args.phase=='cost': paths += sorted((ROOT/'cost-firmware/src').glob('*.cpp'))
    paths += sorted((ROOT.parent/'host-uart-faults/drivers').glob('*/*.cpp'))
    paths += sorted((ROOT.parent/'host-uart-faults/drivers').glob('*/*.h'))
    if args.phase in ('terminal','live'):
        paths += [project/'platformio.ini',*sorted((project/'src').glob('*.cpp')),*sorted((project/'lib').glob('*/*.h')),*sorted((project/'lib').glob('*/*.cpp'))]
    metadata['inputs']={str(p.relative_to(repo)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
    snapshots=ROOT/'inputs'; snapshots.mkdir(exist_ok=True)
    for p in paths:
        content=p.read_bytes(); sha=hashlib.sha256(content).hexdigest()
        destination=snapshots/sha
        if not destination.exists(): destination.write_bytes(content)
    with (ROOT/'out/run-manifest.jsonl').open('a') as f: f.write(json.dumps(metadata)+'\n')
    if args.phase=='probe':
        command=[sys.executable,str(ROOT/'tools/collect.py'),'--port',args.port,'--out',str(output),'suite']
    elif args.phase=='alignment':
        command=[sys.executable,str(ROOT/'tools/collect.py'),'--port',args.port,'--out',str(output),'alignment']
    elif args.phase=='terminal':
        command=[sys.executable,str(ROOT/'tools/terminal.py'),'--port',args.port,'--out',str(output),'--subject',subject,'--repeats','3']
    elif args.phase=='cost':
        command=[sys.executable,str(ROOT/'tools/collect.py'),'--port',args.port,'--out',str(output),'request','M 21 1000']
    else:
        command=[sys.executable,str(ROOT/'tools/terminal.py'),'--port',args.port,'--out',str(output),'--subject',subject,'--repeats','1','--replay','0','--truth','1','--warmup','3','--faults',*[str(n) for n in range(14)]]
    print('Collecting',name,flush=True)
    if args.prompt: input('WAITING_OPERATOR: press Enter when the requested finger is in place.\n')
    subprocess.run(command,env=env,check=True)
    complete.write_text(json.dumps(metadata,indent=2)+'\n')
    print('Completed',name,flush=True)
