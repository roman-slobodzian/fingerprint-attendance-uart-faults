#!/usr/bin/env python3
"""Operator-authorized enrollment of test ID 1 into a verified empty module.

No image/template upload or database clearing. Two physical presentations.
"""
import argparse
import time
from collect import Connection
from analyze import frames

ap=argparse.ArgumentParser()
ap.add_argument('--port',default='/dev/cu.usbserial-110')
ap.add_argument('--out',required=True)
ap.add_argument('--slot',type=int,choices=[1,2,3],default=1)
args=ap.parse_args()
c=Connection(args.port,args.out)


def exchange(label,payload):
    d=c.raw(label,1000,(0,payload),early=True)
    fs,stray=frames(d['rx'])
    if len(fs)!=1 or stray or not fs[0]['checksum_ok'] or fs[0]['address']!='ffffffff' or fs[0]['packet_type']!=7:
        raise RuntimeError(f'{label}: invalid reply {fs}, stray {stray}')
    return bytes.fromhex(fs[0]['payload'])


def ok(label,payload):
    reply=exchange(label,payload)
    if not reply or reply[0]!=0:
        raise RuntimeError(f'{label}: refused {reply.hex()}')
    return reply


def finger(wanted,label):
    end=time.monotonic()+120
    i=0
    stable_since=None
    while time.monotonic()<end:
        reply=exchange(f'{label}-{i}',[1])
        if reply==bytes([0 if wanted else 2]):
            if wanted: return
            if stable_since is None: stable_since=time.monotonic()
            if time.monotonic()-stable_since>=.5: return
        else:
            stable_since=None
        if reply[0] not in (0,2,3,7):
            raise RuntimeError(f'{label}: unexpected capture status {reply.hex()}')
        i+=1
        time.sleep(.1)
    raise TimeoutError(label)


def feature(buffer,label):
    end=time.monotonic()+120
    i=0
    while time.monotonic()<end:
        image=exchange(f'{label}-capture-{i}',[1])
        if image==b'\x00':
            converted=exchange(f'{label}-convert-{i}',[2,buffer])
            if converted==b'\x00':
                return
            if converted[0] not in (6,7,0x15):
                raise RuntimeError(f'{label}: conversion refused {converted.hex()}')
            print(f'Poor image ({converted.hex()}), recapturing.',flush=True)
        elif image[0] not in (2,3,7):
            raise RuntimeError(f'{label}: capture refused {image.hex()}')
        i+=1
        time.sleep(.1)
    raise TimeoutError(label)


ok('enroll-verify-password',[0x13,0,0,0,0])
count=ok('enroll-before-count',[0x1D])
before_count=int.from_bytes(count[1:],'big')
index=ok('enroll-before-index',[0x1F,0])
if len(index)!=33 or index[1+args.slot//8] & (1<<(args.slot%8)):
    raise SystemExit('Chosen test slot is not verified free; stopped without writes.')
print('WAIT_FIRST_PRESS: present one test finger and hold still.',flush=True)
feature(1,'enroll-first')
print('FIRST_CAPTURE_OK: lift the finger completely.',flush=True)
finger(False,'enroll-wait-removal')
print('FINGER_REMOVED: present the SAME finger again and hold still.',flush=True)
feature(2,'enroll-second')
c.request('E 1','authorize-test-id1')
try:
    ok('enroll-create-model',[5])
    ok(f'enroll-store-id{args.slot}',[6,1,0,args.slot])
finally:
    c.request('E 0','disable-enrollment')
after=ok('enroll-after-count',[0x1D])
if int.from_bytes(after[1:],'big')!=before_count+1:
    raise RuntimeError(f'Unexpected final template count: {after.hex()}')
print(f'ENROLLED_ID{args.slot}: one template stored; leave the finger in place for verification.',flush=True)
ok('enroll-verify-capture',[1])
ok('enroll-verify-convert',[2,1])
match=ok('enroll-verify-standard-search',[4,1,0,0,0,150])
if len(match)!=5 or int.from_bytes(match[1:3],'big') not in range(1,args.slot+1):
    raise RuntimeError(f'Unexpected match: {match.hex()}')
print(f'VERIFIED_TEST_FINGER: genuine search reply {match.hex()}',flush=True)
