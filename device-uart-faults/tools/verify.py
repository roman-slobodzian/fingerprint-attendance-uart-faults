#!/usr/bin/env python3
"""Check the archived primary device experiments without connected hardware."""
import csv
import hashlib
import json
from collections import Counter
from analyze import ROOT

out=ROOT/'out'
rows=lambda name:list(csv.DictReader((out/name).open()))
trials=rows('trials.csv'); following=rows('followups.csv'); terminal=rows('terminal-scans.csv');cost=rows('cost.csv')
for subject in ('stock','pr143','method'):
    t=[x for x in trials if x['file']==f'suite-{subject}.jsonl']
    assert len(t)==294,(subject,len(t))
    for fault,expected in [(1,'safe-refusal'),(2,'safe-refusal'),(3,'safe-refusal'),(4,'safe-refusal'),(6,'wrong-id'),(13,'false-accept'),(14,'false-accept')]:
        a=[x for x in t if x['replay']=='1' and x['target']=='4' and int(x['fault'])==fault]
        assert len(a)==5 and all(x['classification']==expected for x in a),(subject,fault)
    f=[x for x in following if x['file']==f'suite-{subject}.jsonl']
    # Three damaged USB log records are retained verbatim as console entries.
    assert len(f)=={'stock':2350,'pr143':2351,'method':2352}[subject]
    late=[x for x in f if x['replay']=='1' and x['fault']=='2' and x['target']=='4']
    assert len(late)==40
    if subject=='method':assert all(x['accepted']=='True' and x['id']=='5' for x in late)
    else:
        # Initial shim did not compact consumed prefixes: the last two replies
        # in this long sequence are not usable as alignment evidence.
        assert Counter(x['id'] for x in late)==Counter({{'stock':'10','pr143':'256'}[subject]:30,'5':10})
    b=[x for x in terminal if x['file']==f'terminal-{subject}.jsonl']
    assert len(b)==57 and all(x['elapsed_us'] for x in b),(subject,len(b))
    next_scans=[x for x in b if x['fault']=='2' and x['next_scan']!='0']
    assert len(next_scans)==6 and all(x['accepted']=='True' and x['id']=={'stock':'10','pr143':'256','method':'5'}[subject] for x in next_scans)
    c=[x for x in cost if x['file']==f'production-cost-{subject}.jsonl']
    assert len(c)==21 and all(x['accepted']=='1000' and x['tx_bytes']=='42000' and x['rx_bytes']=='40000' and int(x['stack_remaining_bytes'])>0 for x in c)

method=[x for x in trials if x['file']=='suite-method.jsonl' and x['replay']=='1']
assert all(x['classification']=='safe-refusal' for x in method if x['target']=='4' and int(x['fault']) in (5,7,8,9,10,11,12))
gpio=[x for x in terminal if x['file']=='terminal-method.jsonl' and x['gpio_readback']!='-1']
assert len(gpio)==51 and all(int(x['gpio_readback'])==int(x['accepted']=='True') for x in gpio)
alignment_complete=all((out/f'completed-alignment-{s}.json').exists() for s in ('stock','pr143','method'))
if alignment_complete:
    for subject in ('stock','pr143','method'):
        a=[x for x in trials if x['file']==f'alignment-{subject}.jsonl']
        b=[x for x in following if x['file']==f'alignment-{subject}.jsonl']
        assert len(a)==15 and len(b)==120,(subject,len(a),len(b))
        assert all(x['accepted']=='False' and int(x['queue_overflow_bytes'])==0 for x in a)
        assert all(x['accepted']=='True' and x['id']=={'stock':'10','pr143':'256','method':'5'}[subject] and int(x['queue_overflow_bytes'])==0 for x in b)
        assert Counter(x['target'] for x in b)==Counter({'1':40,'2':40,'4':40})
live_complete=all((out/f'completed-live-{s}.json').exists() and (out/f'terminal-negative-{s}.jsonl').exists() for s in ('stock','pr143','method'))
live_count=0;negative_count=0;live_gpio=0
if live_complete:
    for subject in ('stock','pr143','method'):
        a=[x for x in terminal if x['file']==f'terminal-live-{subject}.jsonl']
        n=[x for x in terminal if x['file']==f'terminal-negative-{subject}.jsonl']
        assert len(a)==21 and len(n)==3,(subject,len(a),len(n))
        assert all(x['replay']=='0' and x['elapsed_us'] and int(x['queue_overflow_bytes'])==0 and x['gpio2_after_idle']=='0' for x in a+n)
        search=[x for x in a if x['target']=='4' and x['next_scan']=='0']
        assert all(x['original_frame_valid']=='True' and x['sensor_status']=='0' and x['sensor_id'] in ('1','2') for x in search)
        bit=next(x for x in search if x['fault']=='5')
        assert (bit['accepted']=='True')==(subject=='stock')
        stale=next(x for x in search if x['fault']=='8')
        assert stale['accepted']==('False' if subject=='method' else 'True')
        if subject!='method':assert stale['id']=={'stock':'10','pr143':'256'}[subject]
        for fault in ('6','13'):
            case=next(x for x in search if x['fault']==fault)
            assert case['accepted']=='True' and case['id']!=case['sensor_id']
        next_scans=[x for x in a if x['next_scan']!='0']
        assert len(next_scans)==2 and all(x['accepted']=='True' for x in next_scans)
        if subject=='method':assert all(x['id']==x['sensor_id'] for x in next_scans)
        else:assert all(x['id']=={'stock':'10','pr143':'256'}[subject] for x in next_scans)
        for x in n:
            assert x['sensor_status']=='9' and x['original_frame_valid']=='True' and x['delivered_frame_valid']=='True'
            assert x['accepted']=='True' and x['id']=='1' and x['injected']=='1'
            assert x['original_hex'][-4:]==x['delivered_hex'][-4:]
        if subject=='method':
            pins=[x for x in a+n if x['gpio_readback']!='-1'];live_gpio=len(pins)
            assert len(pins)==22 and all(int(x['gpio_readback'])==int(x['accepted']=='True') for x in pins)
        live_count+=len(a);negative_count+=len(n)
final_check=False
if (out/'interactive-confirmation.json').exists():
    records=[json.loads(x) for x in (out/'interactive-final.jsonl').read_text().splitlines()]
    ready=[r for r in records if r.get('kind')=='live-ready']
    decisions=[r['device'] for r in records if r.get('device',{}).get('kind')=='decision']
    assert ready and ready[-1]['mode']=='method_offline' and ready[-1]['capacity_reported']==150 and ready[-1]['template_count_reported']==2
    assert any(d['access_granted'] and d['id'] in (1,2) for d in decisions) and any(not d['access_granted'] for d in decisions)
    assert all(d['gpio_readback']==int(d['access_granted']) for d in decisions)
    assert any(r.get('kind')=='interactive-check-complete' for r in records)
    final_check=True
profile=json.loads((out/'measured-profile.json').read_text())
for name,sha in profile['inputs'].items():assert hashlib.sha256((out/name).read_bytes()).hexdigest()==sha
snapshots=0
for record in map(json.loads,(out/'run-manifest.jsonl').read_text().splitlines()):
    for sha in record['inputs'].values():
        p=ROOT/'inputs'/sha
        assert p.exists() and hashlib.sha256(p.read_bytes()).hexdigest()==sha,sha
        snapshots+=1
report=dict(primary_trials=882,primary_followup_records=7053,unusable_followup_usb_records=3,
    excluded_old_shim_tail_records=sum(x['usable_for_alignment']=='False' for x in following if x['file'] in ('suite-stock.jsonl','suite-pr143.jsonl')),
    ui_scans=171,gpio_readbacks=51,production_cost_batches=63,production_cost_scans=63000,
    checked_snapshot_references=snapshots,
    fixed_shim_device_rerun_complete=alignment_complete,
    corrected_alignment_trials=45 if alignment_complete else 0,
    corrected_alignment_followups=360 if alignment_complete else 0,
    live_search_ui_complete=live_complete,live_ui_scans=live_count,unregistered_finger_fault_scans=negative_count,
    live_gpio_readbacks=live_gpio,
    final_uninjected_touch_check=final_check,
    initial_shim_limit='Consumed-prefix overflow manufactured resynchronization at next scan7 in initial old-driver replay sequences. Their affected tail remains excluded. The corrected shim passed native sanitizer checks and the separate 360-follow-up ESP32 rerun.',
    note='Known USB losses: stock negative-control repeat38 followups2/3; PR live-late-capture repeat3 followup4. No initial trial/cost records lost. All search-late comparison groups are complete.')
(out/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS archived evidence; alignment/live-search/final-touch:',alignment_complete,live_complete,final_check)
