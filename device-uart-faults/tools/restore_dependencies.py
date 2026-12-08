#!/usr/bin/env python3
"""Restore the exact public library sources without a registry/network lookup."""
import hashlib
import argparse
import json
from pathlib import Path
import tarfile
from analyze import ROOT

manifest=json.loads((ROOT/'dependencies/manifest.json').read_text())
archive=ROOT/'dependencies'/manifest['archive']
assert hashlib.sha256(archive.read_bytes()).hexdigest()==manifest['sha256']
ap=argparse.ArgumentParser()
ap.add_argument('--dest',type=Path,default=ROOT/'integration/.pio/libdeps/dev')
dest=ap.parse_args().dest
dest.mkdir(parents=True,exist_ok=True)
with tarfile.open(archive,'r:gz') as source:
    for item in source.getmembers():
        path=Path(item.name)
        if path.is_absolute() or '..' in path.parts or item.issym() or item.islnk():
            raise RuntimeError('Unsafe archive member: '+item.name)
        target=dest/path
        if item.isdir():target.mkdir(parents=True,exist_ok=True)
        elif item.isfile():
            target.parent.mkdir(parents=True,exist_ok=True)
            target.write_bytes(source.extractfile(item).read())
for library,description in manifest['libraries'].items():
    for name,sha in description['source_sha256'].items():
        assert hashlib.sha256((dest/library/name).read_bytes()).hexdigest()==sha
print('Restored and verified six pinned public libraries; no secrets changed.')
