#!/usr/bin/env python3
"""Archive linked-image and ELF DRAM sizes; no secrets or binary contents."""
import csv
import hashlib
import json
from pathlib import Path
import subprocess
from analyze import ROOT

tool=Path.home()/'.platformio/packages/toolchain-xtensa-esp32/bin/xtensa-esp32-elf-size'
repo=ROOT.parent
executed={r['firmware_sha256'] for r in map(json.loads,(ROOT/'out/run-manifest.jsonl').read_text().splitlines())}
targets=[]
for kind,base,names in [
    ('production-cost',ROOT/'build/cost-pio',['stock','pr143','method']),
    ('fault-probe',ROOT/'build/pio',['stock','pr143','method']),
    ('terminal',ROOT/'integration/.pio/build',['dev','method','lab_stock','lab_pr143','lab_method','method_offline'])]:
    for name in names:
        folder=base/name
        if not (folder/'firmware.elf').exists():continue
        sections=subprocess.check_output([str(tool),'-A',str((folder/'firmware.elf').relative_to(repo))],text=True,cwd=repo)
        (ROOT/'out'/f'sections-{kind}-{name}.txt').write_text(sections)
        sizes={}
        for line in sections.splitlines():
            parts=line.split()
            if len(parts)>=3 and parts[0].startswith('.') and parts[1].isdigit():sizes[parts[0]]=int(parts[1])
        image=(folder/'firmware.bin').read_bytes()
        sha=hashlib.sha256(image).hexdigest()
        targets.append(dict(kind=kind,subject=name,firmware_bytes=len(image),
            dram_data_bytes=sizes.get('.dram0.data',0),dram_bss_bytes=sizes.get('.dram0.bss',0),
            dram_data_bss_bytes=sizes.get('.dram0.data',0)+sizes.get('.dram0.bss',0),
            executed_in_recorded_run=sha in executed,firmware_sha256=sha))
with (ROOT/'out/footprints.csv').open('w',newline='') as f:
    w=csv.DictWriter(f,fieldnames=list(targets[0]));w.writeheader();w.writerows(targets)
print(*targets,sep='\n')
