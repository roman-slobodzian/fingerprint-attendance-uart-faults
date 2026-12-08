#!/usr/bin/env python3
"""Generate the device evidence overview; never merge it with host counts."""
import csv
import json
import statistics as st
from collections import Counter
from analyze import ROOT, stats

out=ROOT/'out'
rows=lambda name:list(csv.DictReader((out/name).open()))
t=rows('trials.csv');f=rows('followups.csv');ui=rows('terminal-scans.csv');c=rows('cost.csv')
profile=json.loads((out/'measured-profile.json').read_text())
analysis=json.loads((out/'analysis.json').read_text())
verified=json.loads((out/'verification.json').read_text())
foot=rows('footprints.csv')
lines=['# Device evidence summary','',
    'Generated from the archived ESP32 records. Host enumeration counts are not included.','',
    '**Status:** device profiling, production CPU/size measurements, replay and physical-reply firmware/UI comparisons, corrected-queue alignment reruns, and the final uninjected touch check are complete within the stated scope. '
    'The terminal remains in `method_offline`, with real touch/OLED/GPIO2 and no test injector. '
    f'Archive checks: alignment={verified["fixed_shim_device_rerun_complete"]}, live faults={verified["live_search_ui_complete"]}, final touch={verified["final_uninjected_touch_check"]}.','',
    '## Physical module profile','',
    '- R503-S installation: parameter capacity 150, address FFFFFFFF, 57600 baud, security level 3; initially empty, now test slots 1 and 2 contain the same operator finger.',
    '- `0x1B` returned unsupported-command status FC in 50 trials. The device revision uses standard `0x04`; both unchanged comparison drivers use their existing `fingerSearch()` API.',
    '- Captured success payloads: capture/convert = 1 byte; search = 5 bytes. Real not-found replies have 5 payload bytes and may contain inadmissible/junk IDs; the method ignores those fields on refusal.',
    '- Soft reset: all 20 trials emitted unsolicited 55 at approximately 46 ms; both templates persisted. No physical power cycle was instrumented.',
    '- Busy tests returned both replies for the tested capture→parameter and conversion→parameter pairs. Positive capture overlap supports queue-like buffering for that pair; this is not a general sensor queue-depth guarantee.','',
    'Matching-position session: 50 complete raw command sequences, including all contact/quality failures. Timing is software UART-buffer observation, not wire timing.','',
    '| Reply | n | Minimum ms | Median ms | p95 ms | Maximum ms |','|---|---:|---:|---:|---:|---:|']
for suffix,label in [('capture/status-00','capture OK'),('convert/status-00','conversion OK'),('search/status-00','search match'),('capture/status-02','no finger'),('convert/status-07','bad image'),('search/status-09','not found')]:
    key='profile-matching-position.jsonl:enrolled-id1-'+suffix
    s=analysis['timing_ms'][key]
    lines.append(f'| {label} | {s["n"]} | {s["minimum"]:.3f} | {s["median"]:.3f} | {s["p95"]:.3f} | {s["maximum"]:.3f} |')
lines += ['',
    'In that session, 22 sequences completed with capture/convert/search OK, 23 ended in a sensor not-found result, four contained no-finger/bad-image, and one had no-finger followed by a conversion of retained image data. The raw profiler deliberately continues commands to characterize replies; the production method aborts at failed capture.',
    'The earlier operator positioning sessions recorded 63 live production-method ID 1 acceptances. Normal refusals were sensor statuses, not checksum/schema/range failures. The later controlled physical-reply cohort is reported separately below. These operator trials are not a biometric FAR/FRR study.','',
    '## Provisioned local test settings','',
    f'Timeout {profile["timeout_ms"]} ms; recovery guard {profile["recovery_guard_ms"]} ms; quiet {profile["quiet_ms"]} ms; recovery cap {profile["recovery_limit_ms"]} ms. '
    f'The maximum observed operation reply was {profile["max_observed_reply_ms"]:.3f} ms. The rule and exact input hashes are in [measured-profile.json](measured-profile.json).',
    'These are explicit engineering margins over samples from two occupied templates. They are not worst-case latency bounds and do not qualify a full database, power faults or broker load.','',
    '## Selected search faults on the ESP32','',
    'Five repetitions per injected search case. These rows use deterministic protocol replay executed on the ESP32; they do not measure natural UART error frequency. Live UART capture-fault rows are separately identifiable in trials.csv.','',
    '| Case | Stock 2.1.3 | PR #143 | Method |','|---|---|---|---|']
names={1:'Lost',2:'Late (initial scan)',3:'Truncated checksum',4:'One byte dropped',5:'Single-bit ID change',6:'Balanced two-bit ID/score change',7:'55 prefix',8:'Stale status-only OK',9:'Last address byte changed',10:'Wrong declared length',11:'Trailing byte',12:'Synthetic restart text',13:'Valid-shaped stale match replacing negative',14:'Checksum-preserving negative→match'}
for fault,label in names.items():
    cells=[]
    for subject in ('stock','pr143','method'):
        a=[x for x in t if x['file']==f'suite-{subject}.jsonl' and x['replay']=='1' and x['target']=='4' and int(x['fault'])==fault]
        count=Counter(x['classification'] for x in a)
        cells.append(', '.join(f'{n} {k}' for k,n in count.items()))
    lines.append('| '+label+' | '+' | '.join(cells)+' |')
lines += ['',
    'The two-bit example changes ID 5 to 4 and score 120 to 376 without changing the additive checksum. The method accepts it. It also accepts the stale valid match and the multi-byte checksum-preserving false match. An occupied-slot map cannot authenticate a reply.','',
    '## Actual App / UI / GPIO: protocol replay','',
    'Three repetitions of 17 initial cases plus two additional scans after each of the three late-search cases: 57 UI scans per implementation. These firmware state-machine tests use replay input, not a replacement host implementation of App.','',
    'Dispatch-gap cells report median [minimum–maximum] seconds across three repetitions.','',
    '| Search case | Stock max dispatch gap, s | PR, s | Method, s |','|---|---:|---:|---:|']
for fault,label in [(0,'Clean'),(1,'Lost'),(5,'Single bit'),(8,'Stale status-only')]:
    cells=[]
    for subject in ('stock','pr143','method'):
        a=[int(x['max_background_gap_us'])/1e6 for x in ui if x['file']==f'terminal-{subject}.jsonl' and x['target']=='4' and x['next_scan']=='0' and int(x['fault'])==fault]
        cells.append(f'{st.median(a):.3f} [{min(a):.3f}–{max(a):.3f}]')
    lines.append('| '+label+' | '+' | '.join(cells)+' |')
lines += ['',
    'The existing result display accounts for two seconds of each processing update; OLED and serial logging add time. A lost search blocks the method update for about 1 s timeout + 0.65 s recovery + the existing display interval. MQTT application dispatch occurs after that update. Networking is disabled in this cohort, so broker delivery and keepalive behaviour were not measured.',
    'All 51 method search-decision GPIO2 readbacks agreed with the decision, including the deliberately undetectable counterexamples. Capture/conversion refusals clear the output. The indicator is a test LED, not a lock actuator.',
    'Without a stream reset between the late case and two subsequent UI scans, stock accepted both as ID 10 and PR as ID 256 in all three repetitions. The method returned the intended replay ID 5 on all six follow-ups. Independent cases reset the test stream; only those late follow-ups preserve it.','',
    '## Actual App / UI / GPIO: physical sensor replies','',
    'The operator held the enrolled finger for 21 scans per implementation: four clean search controls (including three warm-ups), 13 injected search cases, two following scans after a late search, and lost capture/conversion cases. All 17 initial search source frames per implementation were valid genuine matches for ID 1. This is software alteration of real sensor replies, not a physical wire-error experiment. Each injected case below has one physical-search trial per implementation; repeated deterministic trials are reported above.','',
    '| Search delivery | Stock | PR #143 | Method |','|---|---|---|---|']
for fault,label in [(0,'Clean (four scans)'), *[(n,names[n] if n!=13 else 'Valid-shaped stale match replacing genuine match') for n in range(1,14)]]:
    cells=[]
    for subject in ('stock','pr143','method'):
        a=[x for x in ui if x['file']==f'terminal-live-{subject}.jsonl' and x['target']=='4' and x['next_scan']=='0' and int(x['fault'])==fault]
        count=Counter(('refuse' if x['accepted']!='True' else
            ('ID '+x['id'] if x['id']==x['sensor_id'] else 'wrong ID '+x['id'])) for x in a)
        cells.append(', '.join(f'{n} × {k}' for k,n in count.items()))
    lines.append('| '+label+' | '+' | '.join(cells)+' |')
lines += ['',
    'The live late-search follow-ups returned fake ID 10 twice for stock and 256 twice for PR, while the method returned the genuine ID 1 twice. Lost capture ended the method scan before conversion/search; the original stock/PR policy retried capture and eventually accepted the genuine finger. Lost conversion refused for all three.',
    'The checksum check blocks the single-bit change; the search schema blocks status-only OK; full-address/framing and stream-hygiene checks block the changed address, prefix and trailing byte. The absolute deadline and bounded no-transmit recovery handle loss/late/truncation and restore alignment within the tested delay. The ordered gate prevents a capture/conversion fault from granting. Balanced checksum changes and correctly shaped stale matches remain undetectable.','',
    'A separate unregistered-finger check has three repetitions per implementation. All nine source frames were valid status 09 not-found replies. A checksum-preserving payload change made each a valid match for occupied ID 1; all three implementations accepted all three repetitions. For example, the method received source `ef01ffffffff07000709011e0014004a`, delivered as `ef01ffffffff070007000001003b004a`: both retain checksum 004a. This demonstrates a false accept under an injected collision, not a natural false-accept rate.','',
    '| Physical-reply case | Stock max dispatch gap, s | PR, s | Method, s |','|---|---:|---:|---:|']
for fault,label in [(0,'Clean (median of four)'),(1,'Lost search (one trial)'),(5,'Single bit (one trial)'),(8,'Stale status-only (one trial)')]:
    cells=[]
    for subject in ('stock','pr143','method'):
        a=[int(x['max_background_gap_us'])/1e6 for x in ui if x['file']==f'terminal-live-{subject}.jsonl' and x['target']=='4' and x['next_scan']=='0' and int(x['fault'])==fault]
        cells.append(f'{st.median(a):.3f}')
    lines.append('| '+label+' | '+' | '.join(cells)+' |')
lines += ['',
    'Genuine capture/conversion adds sensor waiting to these gaps. The same two-second display remains included, and MQTT remains offline. The recovery guard adds about 0.65 s on the detected search faults. The 22 method search-decision readbacks in the enrolled/unregistered cohorts agreed with their decisions; GPIO2 was low after every recorded scan returned to idle, for all subjects.',
    'Finally, the uninjected `method_offline` image accepted ID 1 and refused an unregistered finger through ordinary GPIO4 touch triggers. Both serial/GPIO2 records and the operator confirmed Success/D2 on versus Denied/D2 off, and OLED scanning/results. Read-only startup inventory reported capacity 150 and two templates. See [interactive-final.jsonl](interactive-final.jsonl) and [operator confirmation](interactive-confirmation.json).','',
    '## ESP32 processing and memory cost','',
    'Production-only benchmark: 21 batches × 1000 scans per implementation, identical immediate complete ACKs, no UART waiting, fault injector, UI, GPIO writes or network work in the timed region. Each successful scan transmits 42 and consumes 40 protocol bytes. The table summarizes batch-average times, not per-scan tail latency.','',
    '| Implementation | Object bytes | Median µs/scan | Min–max µs/scan | 4096-byte task peak used, bytes | Linked image bytes | Static DRAM data+bss bytes |','|---|---:|---:|---:|---:|---:|---:|']
for subject in ('stock','pr143','method'):
    a=[x for x in c if x['file']==f'production-cost-{subject}.jsonl'];v=[float(x['us_per_scan']) for x in a]
    size=next(x for x in foot if x['kind']=='production-cost' and x['subject']==subject)
    peak=4096-min(int(x['stack_remaining_bytes']) for x in a)
    lines.append(f'| {subject} | {a[0]["object_bytes"]} | {st.median(v):.3f} | {min(v):.3f}–{max(v):.3f} | {peak} | {size["firmware_bytes"]} | {size["dram_data_bss_bytes"]} |')
lines += ['',
    'Method minus stock: about 49.5 µs per immediate three-command scan, +464 linked-image bytes and −24 static DRAM bytes in that equal-workload benchmark. The method uses 128 more bytes of peak benchmark-task stack than stock. This includes the common call chain and is not an isolated parser-stack measurement.',
    'The full integrated application retains Adafruit for startup password verification and adds the indicator, state handling and logs. The paired production dev/method builds add 2608 linked-image bytes and 56 static DRAM bytes. These are build-size comparisons, not network workload tests. The offline build has different networking reachability and must not be used to claim a method flash saving.','',
    '## Data quality and scope','',
    'All 882 initial primary trials, 171 replay UI scans, 72 physical-reply UI scans and 63 production-cost batches are present. Three initial follow-up USB JSON records were unusable and retained as console text (two stock nominal controls and one PR live no-finger follow-up); they are excluded rather than reconstructed.',
    '**Initial test-layer defect:** consumed prefixes were not compacted while a stale frame remained queued. After six misaligned full scans, the 256-byte buffer dropped part of a response and manufactured recovery. The old drivers\' last two long-sequence follow-ups must not be used as alignment evidence. Initial trial decisions and the two-follow-up UI tests fit within the buffer and remain usable.',
    'The corrected shim compacts consumed bytes and records any queue overflow. ASan/UBSan host regressions verify 80 immediate following scans at each of all three faulted stages for every implementation, with zero test-queue overflow. The corrected ESP32 rerun separately records 120 follow-ups per implementation across all three stages, with zero queue overflow: stock returns ID 10 throughout, PR ID 256 throughout, and the method the intended replay ID 5. Original defective-tail records remain excluded.',
    'Reproduction, current flash state, original-firmware preservation, live/capture/replay distinctions and remaining limits are documented in [README](../README.md).','']
(out/'summary.md').write_text('\n'.join(lines))
print('Generated',out/'summary.md')
