#!/usr/bin/env python3
"""Record identities, excluding builds/private flash and checksum manifests."""
import hashlib
from pathlib import Path
from analyze import ROOT
outputs=[];inputs=[]
for p in sorted(ROOT.rglob('*')):
    if not p.is_file():continue
    rel=p.relative_to(ROOT)
    if rel.parts[0]=='build' or '.pio' in rel.parts or p.name=='secrets.ini' or '__pycache__' in rel.parts or p.suffix in ('.pyc','.pyo'):continue
    if p.name in ('INPUT_SHA256SUMS','OUTPUT_SHA256SUMS'):continue
    line=f'{hashlib.sha256(p.read_bytes()).hexdigest()}  {rel.as_posix()}'
    (outputs if rel.parts[0]=='out' else inputs).append(line)
(ROOT/'out/INPUT_SHA256SUMS').write_text('\n'.join(inputs)+'\n')
(ROOT/'out/OUTPUT_SHA256SUMS').write_text('\n'.join(outputs)+'\n')
print(f'Hashed {len(inputs)} inputs and {len(outputs)} output files; private/build files excluded.')
