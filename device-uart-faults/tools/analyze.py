#!/usr/bin/env python3
"""Derive tables from archived physical captures and ESP32 trial JSONL."""
import csv
import json
import math
import re
import statistics as st
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'out'


def records(pattern):
    for path in sorted(OUT.glob(pattern)):
        for line in path.read_text().splitlines():
            if line.strip():
                yield path.name, json.loads(line)


def frames(rx):
    values = bytes(b for _, b in rx)
    result, stray = [], []
    i = 0
    while i < len(values):
        if values[i:i+2] != b'\xef\x01' or i+9 > len(values):
            stray.append([rx[i][0], values[i]])
            i += 1
            continue
        n = 9 + int.from_bytes(values[i+7:i+9], 'big')
        if n < 12 or i+n > len(values):
            stray.extend(rx[i:])
            break
        f = values[i:i+n]
        result.append(dict(hex=f.hex(), payload=f[9:-2].hex(),
            first_us=rx[i][0], last_us=rx[i+n-1][0],
            checksum_ok=sum(f[6:-2]) & 65535 == int.from_bytes(f[-2:], 'big'),
            address=f[2:6].hex(), packet_type=f[6], status=f[9]))
        i += n
    return result, stray


def percentile(values, q):
    a = sorted(values)
    x = (len(a)-1)*q
    lo, hi = math.floor(x), math.ceil(x)
    return a[lo]+(a[hi]-a[lo])*(x-lo)


def stats(values):
    return dict(n=len(values), minimum=min(values), median=st.median(values),
        p95=percentile(values,.95), maximum=max(values),
        mean=st.mean(values), sample_sd=st.stdev(values) if len(values)>1 else 0)


def write_csv(name, rows):
    if not rows:
        return
    keys = list(dict.fromkeys(k for r in rows for k in r))
    with (OUT/name).open('w',newline='') as f:
        w = csv.DictWriter(f,fieldnames=keys)
        w.writeheader()
        w.writerows(rows)


def main():
    timing = defaultdict(list)
    frame_rows, profile_rows, busy = [], [], defaultdict(Counter)
    for filename,r in records('*profile*.jsonl'):
        d = r.get('device',{})
        if d.get('kind') != 'raw':
            continue
        fs,stray = frames(d['rx'])
        label=r['label']
        profile_rows.append(dict(file=filename,label=label,frames=len(fs),
            stray_bytes=len(stray),overflow=d['overflow'],
            valid_checksums=sum(f['checksum_ok'] for f in fs)))
        for i,f in enumerate(fs):
            frame_rows.append(dict(file=filename,label=label,index=i,**f))
            if len(d['tx_us'])==1:
                group=label.rsplit('-',1)[0]
                timing[f'{filename}:{group}/status-{f["status"]:02x}'].append((f['last_us']-d['tx_us'][0])/1000)
        if label.startswith('busy-'):
            offset=label.split('-')[-2]
            shapes=tuple(len(bytes.fromhex(f['payload'])) for f in fs)
            capture_status=tuple(f['status'] for f in fs if len(bytes.fromhex(f['payload']))==1)
            busy[(filename,offset)][str((shapes,capture_status))] += 1
    write_csv('profile-exchanges.csv',profile_rows)
    write_csv('profile-frames.csv',frame_rows)
    write_csv('profile-timing-ms.csv',[dict(group=k,**stats(v)) for k,v in sorted(timing.items())])
    write_csv('profile-busy.csv',[dict(file=k[0],offset_us=k[1],payload_sizes_and_capture_status=shape,count=n)
        for k,c in sorted(busy.items(),key=lambda x:(x[0][0],int(x[0][1]))) for shape,n in sorted(c.items())])
    trial_rows, follow_rows, cost_rows, live_rows = [], [], [], []
    for filename,r in records('*.jsonl'):
        d=r.get('device',{})
        if d.get('kind')=='trial':
            if d['replay']:
                d['classification']=('wrong-id' if d['accepted'] and d['truth_match'] and d['id']!=5 else
                    'false-accept' if d['accepted'] and not d['truth_match'] else
                    'correct-accept' if d['accepted'] else
                    'safe-refusal' if d['truth_match'] else 'correct-refusal')
            else:
                d['classification']='physical-condition-uncontrolled'
            trial_rows.append(dict(file=filename,**d))
        elif d.get('kind')=='followup':
            target=int(r['request'].split()[3])
            invalid_tail=(filename in ('suite-stock.jsonl','suite-pr143.jsonl') and
                d['replay']==1 and d['fault']==2 and d['next']>=7)
            follow_rows.append(dict(file=filename,label=r['label'],target=target,
                usable_for_alignment=not invalid_tail,
                exclusion='initial-shim-consumed-prefix-overflow' if invalid_tail else '',**d))
        elif d.get('kind')=='cost':
            bench='production' if d.get('production_only') else 'fault-harness'
            cost_rows.append(dict(file=filename,benchmark=bench,us_per_scan=d['elapsed_us']/d['count'],**d))
        elif d.get('kind')=='live-decision':
            live_rows.append(dict(file=filename,**d))
    write_csv('trials.csv',trial_rows)
    write_csv('followups.csv',follow_rows)
    write_csv('cost.csv',cost_rows)
    write_csv('live-decisions.csv',live_rows)
    terminal={}
    for filename,r in records('terminal-*.jsonl'):
        label=r.get('label','')
        key=(filename,label)
        if r.get('kind')=='begin':
            m=re.fullmatch(r'(?:warmup-)?fault(\d+)-cmd(\d+)-truth(\d+)-repeat(\d+)(?:-next(\d+))?',label)
            if m:
                fault,target,truth,repeat,next_scan=(int(x or 0) for x in m.groups())
                parent=terminal.get((filename,label.rsplit('-next',1)[0]),{}) if next_scan else {}
                replay=int(r['request'].split()[3]) if r['request'].startswith('F ') else parent.get('replay',1)
                terminal[key]=dict(file=filename,label=label,subject=r['subject'],fault=fault,
                    target=target,truth_match=truth,repeat=repeat,next_scan=next_scan,accepted=False,
                    warmup=label.startswith('warmup-'),
                    replay=replay,
                    id=65535,reason='refusal',code=-1,gpio_readback=-1,max_background_gap_us=0)
        elif key in terminal:
            row=terminal[key]; d=r.get('device',{})
            if d.get('kind')=='state':
                if d['state']=='scanning': row['start_us']=d['us']
                elif d['state']=='idle' and 'start_us' in row:
                    row['elapsed_us']=(d['us']-row['start_us']) & 0xFFFFFFFF
            elif d.get('kind') in ('decision','comparison-accept','capture-denied','conversion-denied','comparison-refusal'):
                row['accepted']=bool(d.get('access_granted',d['kind']=='comparison-accept'))
                row['id']=d.get('id',65535);row['reason']=d.get('reason',d['kind'])
                row['code']=d.get('code',-1);row['gpio_readback']=d.get('gpio_readback',-1)
            elif d.get('kind')=='background-gap':
                row['max_background_gap_us']=max(row['max_background_gap_us'],d['us'])
            elif d.get('kind')=='uart-trace':
                row.update({k:v for k,v in d.items() if k!='kind'})
    for row in terminal.values():
        if row['replay']!=0:continue
        def inspect(value):
            try:b=bytes.fromhex(value)
            except ValueError:return None
            if len(b)<12 or b[:2]!=b'\xef\x01' or b[6]!=7 or len(b)!=9+int.from_bytes(b[7:9],'big'):return None
            if sum(b[6:-2]) & 65535 != int.from_bytes(b[-2:],'big'):return None
            return b[9:-2]
        original=inspect(row.get('original_hex',''))
        delivered=inspect(row.get('delivered_hex',''))
        row['original_frame_valid']=original is not None
        row['delivered_frame_valid']=delivered is not None
        row['sensor_status']=original[0] if original else -1
        row['sensor_id']=int.from_bytes(original[1:3],'big') if original and len(original)==5 and original[0]==0 else 65535
        row['decision_relation']='refused'
        if row['accepted']:
            if row['target']!=4:row['decision_relation']='accepted-after-earlier-stage-fault'
            elif original and len(original)==5 and original[0]==0:
                row['decision_relation']='same-id-as-sensor' if row['id']==row['sensor_id'] else 'wrong-id-vs-sensor'
            elif original and original[0]!=0:
                row['decision_relation']='accepted-despite-sensor-refusal'
            else:row['decision_relation']='accepted-without-search-shaped-source'
    write_csv('terminal-scans.csv',list(terminal.values()))
    groups=defaultdict(Counter)
    for r in trial_rows:
        groups[(r['subject'],r['replay'],r['fault'],r['target'])][r['classification']]+=1
    write_csv('outcomes.csv',[dict(subject=k[0],replay=k[1],fault=k[2],target=k[3],**c)
        for k,c in sorted(groups.items())])
    report=dict(physical_exchanges=len(profile_rows),physical_frames=len(frame_rows),
        stray_bytes=sum(r['stray_bytes'] for r in profile_rows),
        overflow=sum(r['overflow'] for r in profile_rows),
        trials=len(trial_rows),followups=len(follow_rows),cost_samples=len(cost_rows),
        timing_ms={k:stats(v) for k,v in timing.items()},
        cost_us_per_scan={f'{bench}/{s}':stats([r['us_per_scan'] for r in cost_rows if r['subject']==s and r['benchmark']==bench])
            for bench,s in sorted({(r['benchmark'],r['subject']) for r in cost_rows})})
    (OUT/'analysis.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    main()
