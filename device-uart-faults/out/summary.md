# Device evidence summary

Generated from the archived ESP32 records. Host enumeration counts are not included.

**Status:** device profiling, production CPU/size measurements, replay and physical-reply firmware/UI comparisons, corrected-queue alignment reruns, and the final uninjected touch check are complete within the stated scope. The terminal remains in `method_offline`, with real touch/OLED/GPIO2 and no test injector. Archive checks: alignment=True, live faults=True, final touch=True.

## Physical module profile

- R503-S installation: parameter capacity 150, address FFFFFFFF, 57600 baud, security level 3; initially empty, now test slots 1 and 2 contain the same operator finger.
- `0x1B` returned unsupported-command status FC in 50 trials. The device revision uses standard `0x04`; both unchanged comparison drivers use their existing `fingerSearch()` API.
- Captured success payloads: capture/convert = 1 byte; search = 5 bytes. Real not-found replies have 5 payload bytes and may contain inadmissible/junk IDs; the method ignores those fields on refusal.
- Soft reset: all 20 trials emitted unsolicited 55 at approximately 46 ms; both templates persisted. No physical power cycle was instrumented.
- Busy tests returned both replies for the tested capture→parameter and conversion→parameter pairs. Positive capture overlap supports queue-like buffering for that pair; this is not a general sensor queue-depth guarantee.

Matching-position session: 50 complete raw command sequences, including all contact/quality failures. Timing is software UART-buffer observation, not wire timing.

| Reply | n | Minimum ms | Median ms | p95 ms | Maximum ms |
|---|---:|---:|---:|---:|---:|
| capture OK | 45 | 98.409 | 99.062 | 99.576 | 99.809 |
| conversion OK | 46 | 278.825 | 290.966 | 292.594 | 293.160 |
| search match | 22 | 22.566 | 36.934 | 45.971 | 46.163 |
| no finger | 5 | 4.279 | 4.326 | 96.474 | 119.510 |
| bad image | 4 | 8.310 | 146.154 | 285.167 | 285.375 |
| not found | 28 | 5.977 | 69.654 | 71.748 | 71.757 |

In that session, 22 sequences completed with capture/convert/search OK, 23 ended in a sensor not-found result, four contained no-finger/bad-image, and one had no-finger followed by a conversion of retained image data. The raw profiler deliberately continues commands to characterize replies; the production method aborts at failed capture.
The earlier operator positioning sessions recorded 63 live production-method ID 1 acceptances. Normal refusals were sensor statuses, not checksum/schema/range failures. The later controlled physical-reply cohort is reported separately below. These operator trials are not a biometric FAR/FRR study.

## Provisioned local test settings

Timeout 1000 ms; recovery guard 650 ms; quiet 20 ms; recovery cap 850 ms. The maximum observed operation reply was 293.160 ms. The rule and exact input hashes are in [measured-profile.json](measured-profile.json).
These are explicit engineering margins over samples from two occupied templates. They are not worst-case latency bounds and do not qualify a full database, power faults or broker load.

## Selected search faults on the ESP32

Five repetitions per injected search case. These rows use deterministic protocol replay executed on the ESP32; they do not measure natural UART error frequency. Live UART capture-fault rows are separately identifiable in trials.csv.

| Case | Stock 2.1.3 | PR #143 | Method |
|---|---|---|---|
| Lost | 5 safe-refusal | 5 safe-refusal | 5 safe-refusal |
| Late (initial scan) | 5 safe-refusal | 5 safe-refusal | 5 safe-refusal |
| Truncated checksum | 5 safe-refusal | 5 safe-refusal | 5 safe-refusal |
| One byte dropped | 5 safe-refusal | 5 safe-refusal | 5 safe-refusal |
| Single-bit ID change | 5 wrong-id | 5 safe-refusal | 5 safe-refusal |
| Balanced two-bit ID/score change | 5 wrong-id | 5 wrong-id | 5 wrong-id |
| 55 prefix | 5 correct-accept | 5 correct-accept | 5 safe-refusal |
| Stale status-only OK | 5 wrong-id | 5 wrong-id | 5 safe-refusal |
| Last address byte changed | 5 correct-accept | 5 correct-accept | 5 safe-refusal |
| Wrong declared length | 5 safe-refusal | 5 safe-refusal | 5 safe-refusal |
| Trailing byte | 5 correct-accept | 5 correct-accept | 5 safe-refusal |
| Synthetic restart text | 5 safe-refusal | 5 safe-refusal | 5 safe-refusal |
| Valid-shaped stale match replacing negative | 5 false-accept | 5 false-accept | 5 false-accept |
| Checksum-preserving negative→match | 5 false-accept | 5 false-accept | 5 false-accept |

The two-bit example changes ID 5 to 4 and score 120 to 376 without changing the additive checksum. The method accepts it. It also accepts the stale valid match and the multi-byte checksum-preserving false match. An occupied-slot map cannot authenticate a reply.

## Actual App / UI / GPIO: protocol replay

Three repetitions of 17 initial cases plus two additional scans after each of the three late-search cases: 57 UI scans per implementation. These firmware state-machine tests use replay input, not a replacement host implementation of App.

Dispatch-gap cells report median [minimum–maximum] seconds across three repetitions.

| Search case | Stock max dispatch gap, s | PR, s | Method, s |
|---|---:|---:|---:|
| Clean | 2.052 [2.052–2.052] | 2.052 [2.052–2.052] | 2.063 [2.063–2.063] |
| Lost | 3.052 [3.052–3.052] | 3.052 [3.052–3.052] | 3.703 [3.702–3.703] |
| Single bit | 2.052 [2.052–2.052] | 2.052 [2.052–2.052] | 2.702 [2.702–2.703] |
| Stale status-only | 2.052 [2.052–2.052] | 2.052 [2.052–2.052] | 2.703 [2.702–2.703] |

The existing result display accounts for two seconds of each processing update; OLED and serial logging add time. A lost search blocks the method update for about 1 s timeout + 0.65 s recovery + the existing display interval. MQTT application dispatch occurs after that update. Networking is disabled in this cohort, so broker delivery and keepalive behaviour were not measured.
All 51 method search-decision GPIO2 readbacks agreed with the decision, including the deliberately undetectable counterexamples. Capture/conversion refusals clear the output. The indicator is a test LED, not a lock actuator.
Without a stream reset between the late case and two subsequent UI scans, stock accepted both as ID 10 and PR as ID 256 in all three repetitions. The method returned the intended replay ID 5 on all six follow-ups. Independent cases reset the test stream; only those late follow-ups preserve it.

## Actual App / UI / GPIO: physical sensor replies

The operator held the enrolled finger for 21 scans per implementation: four clean search controls (including three warm-ups), 13 injected search cases, two following scans after a late search, and lost capture/conversion cases. All 17 initial search source frames per implementation were valid genuine matches for ID 1. This is software alteration of real sensor replies, not a physical wire-error experiment. Each injected case below has one physical-search trial per implementation; repeated deterministic trials are reported above.

| Search delivery | Stock | PR #143 | Method |
|---|---|---|---|
| Clean (four scans) | 4 × ID 1 | 4 × ID 1 | 4 × ID 1 |
| Lost | 1 × refuse | 1 × refuse | 1 × refuse |
| Late (initial scan) | 1 × refuse | 1 × refuse | 1 × refuse |
| Truncated checksum | 1 × refuse | 1 × refuse | 1 × refuse |
| One byte dropped | 1 × refuse | 1 × refuse | 1 × refuse |
| Single-bit ID change | 1 × wrong ID 0 | 1 × refuse | 1 × refuse |
| Balanced two-bit ID/score change | 1 × wrong ID 0 | 1 × wrong ID 0 | 1 × wrong ID 0 |
| 55 prefix | 1 × ID 1 | 1 × ID 1 | 1 × refuse |
| Stale status-only OK | 1 × wrong ID 10 | 1 × wrong ID 256 | 1 × refuse |
| Last address byte changed | 1 × ID 1 | 1 × ID 1 | 1 × refuse |
| Wrong declared length | 1 × refuse | 1 × refuse | 1 × refuse |
| Trailing byte | 1 × ID 1 | 1 × ID 1 | 1 × refuse |
| Synthetic restart text | 1 × refuse | 1 × refuse | 1 × refuse |
| Valid-shaped stale match replacing genuine match | 1 × wrong ID 5 | 1 × wrong ID 5 | 1 × wrong ID 5 |

The live late-search follow-ups returned fake ID 10 twice for stock and 256 twice for PR, while the method returned the genuine ID 1 twice. Lost capture ended the method scan before conversion/search; the original stock/PR policy retried capture and eventually accepted the genuine finger. Lost conversion refused for all three.
The checksum check blocks the single-bit change; the search schema blocks status-only OK; full-address/framing and stream-hygiene checks block the changed address, prefix and trailing byte. The absolute deadline and bounded no-transmit recovery handle loss/late/truncation and restore alignment within the tested delay. The ordered gate prevents a capture/conversion fault from granting. Balanced checksum changes and correctly shaped stale matches remain undetectable.

A separate unregistered-finger check has three repetitions per implementation. All nine source frames were valid status 09 not-found replies. A checksum-preserving payload change made each a valid match for occupied ID 1; all three implementations accepted all three repetitions. For example, the method received source `ef01ffffffff07000709011e0014004a`, delivered as `ef01ffffffff070007000001003b004a`: both retain checksum 004a. This demonstrates a false accept under an injected collision, not a natural false-accept rate.

| Physical-reply case | Stock max dispatch gap, s | PR, s | Method, s |
|---|---:|---:|---:|
| Clean (median of four) | 2.386 | 2.387 | 2.388 |
| Lost search (one trial) | 3.343 | 3.342 | 3.992 |
| Single bit (one trial) | 2.386 | 2.386 | 3.037 |
| Stale status-only (one trial) | 2.385 | 2.385 | 3.038 |

Genuine capture/conversion adds sensor waiting to these gaps. The same two-second display remains included, and MQTT remains offline. The recovery guard adds about 0.65 s on the detected search faults. The 22 method search-decision readbacks in the enrolled/unregistered cohorts agreed with their decisions; GPIO2 was low after every recorded scan returned to idle, for all subjects.
Finally, the uninjected `method_offline` image accepted ID 1 and refused an unregistered finger through ordinary GPIO4 touch triggers. Both serial/GPIO2 records and the operator confirmed Success/D2 on versus Denied/D2 off, and OLED scanning/results. Read-only startup inventory reported capacity 150 and two templates. See [interactive-final.jsonl](interactive-final.jsonl) and [operator confirmation](interactive-confirmation.json).

## ESP32 processing and memory cost

Production-only benchmark: 21 batches × 1000 scans per implementation, identical immediate complete ACKs, no UART waiting, fault injector, UI, GPIO writes or network work in the timed region. Each successful scan transmits 42 and consumes 40 protocol bytes. The table summarizes batch-average times, not per-scan tail latency.

| Implementation | Object bytes | Median µs/scan | Min–max µs/scan | 4096-byte task peak used, bytes | Linked image bytes | Static DRAM data+bss bytes |
|---|---:|---:|---:|---:|---:|---:|
| stock | 60 | 24.941 | 24.941–25.071 | 612 | 299872 | 22840 |
| pr143 | 60 | 25.858 | 25.857–25.998 | 628 | 299952 | 22840 |
| method | 36 | 74.415 | 74.415–74.614 | 740 | 300336 | 22816 |

Method minus stock: about 49.5 µs per immediate three-command scan, +464 linked-image bytes and −24 static DRAM bytes in that equal-workload benchmark. The method uses 128 more bytes of peak benchmark-task stack than stock. This includes the common call chain and is not an isolated parser-stack measurement.
The full integrated application retains Adafruit for startup password verification and adds the indicator, state handling and logs. The paired production dev/method builds add 2608 linked-image bytes and 56 static DRAM bytes. These are build-size comparisons, not network workload tests. The offline build has different networking reachability and must not be used to claim a method flash saving.

## Data quality and scope

All 882 initial primary trials, 171 replay UI scans, 72 physical-reply UI scans and 63 production-cost batches are present. Three initial follow-up USB JSON records were unusable and retained as console text (two stock nominal controls and one PR live no-finger follow-up); they are excluded rather than reconstructed.
**Initial test-layer defect:** consumed prefixes were not compacted while a stale frame remained queued. After six misaligned full scans, the 256-byte buffer dropped part of a response and manufactured recovery. The old drivers' last two long-sequence follow-ups must not be used as alignment evidence. Initial trial decisions and the two-follow-up UI tests fit within the buffer and remain usable.
The corrected shim compacts consumed bytes and records any queue overflow. ASan/UBSan host regressions verify 80 immediate following scans at each of all three faulted stages for every implementation, with zero test-queue overflow. The corrected ESP32 rerun separately records 120 follow-ups per implementation across all three stages, with zero queue overflow: stock returns ID 10 throughout, PR ID 256 throughout, and the method the intended replay ID 5. Original defective-tail records remain excluded.
Reproduction, current flash state, original-firmware preservation, live/capture/replay distinctions and remaining limits are documented in [README](../README.md).
