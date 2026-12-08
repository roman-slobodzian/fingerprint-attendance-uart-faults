# ESP32 / R503-S profiling and fail-safe firmware evaluation

Device evidence collected 2026-11-22. This is a research implementation and measurement record, not the manuscript. [Host evidence](../host-uart-faults/README.md) remains unchanged and separate.

**Status:** complete within the scope below: profiling, integrated firmware, ESP32 costs, 882 initial device trials, 171 replay App/UI scans, 72 physical-reply App/UI scans, and a corrected alignment rerun with 360 following scans. The terminal remains in **`method_offline`**, with working touch/OLED/GPIO2 and no test injector. The operator and serial record confirm ordinary acceptance and refusal. The original long-follow-up data contains a test-layer defect; affected rows remain excluded. See [generated results](out/summary.md), [verification](out/verification.json), and [current device state](out/device-state.json).

## Findings that changed the implementation

- The installed module reports **150 slots**, not the host test extent of 163; it initially contained zero templates. With operator authorization, the same test finger was enrolled in slots 1 and 2. They remain stored, as requested.
- `0x1B` high-speed search returns a compact `FC` reply (50 observations). Standard `0x04` returns genuine not-found and match packets. The device method therefore selects `0x04`; unchanged stock and PR drivers use their existing `fingerSearch()` API. GROW identifies `FC` as unsupported-command and documents standard search in its [R503 manual, 2022.10 v1.2.2](https://manuals.plus/m/f5418943c1a79c348b4792f839cf3d910133130aee60c203771c054e62a89f27). The manual is for the R503 family; the captures establish this installed module's behaviour.
- Successful capture/conversion replies contain one payload byte; successful search contains five. Actual not-found replies also contain five and can contain junk IDs outside capacity. Those fields are never used on refusal. The provisioned profile requires five bytes for status 09; unknown nonzero statuses still only refuse.
- During the earlier operator-positioning sessions, the live production method recorded **63 genuine accepted ID 1 decisions**, with no observed parser/checksum/schema/range rejection on the unfaulted operator flows. There were many ordinary sensor no-finger/not-found/quality refusals; these are retained. The later controlled physical-reply comparison is a separate cohort below. This was not a matcher FAR/FRR experiment.
- Twenty soft resets produced an unsolicited `55` at about 46 ms, and both templates persisted. No physical power-cycle waveform was captured. Idle observation windows contained no bytes.

GROW's [R503S specification](https://en.hzgrow.com/product/195.html) independently lists capacity 150. The sensor reports algorithm `GROW-160-RGB Ver:2.02`, firmware `GROW-160_RGB-20220920-162733`, and product family `R5xxS`; raw version and product replies are in [admin-profile-reset.jsonl](out/admin-profile-reset.jsonl).

## Hardware and timing profile

ESP32-D0WD-V3 revision 3.1, dual core at 240 MHz, 40 MHz crystal, 4 MB flash; CH340 USB VID:PID 1A86:7523. Installed wiring: UART2 RX16/TX17, 57600 8N1; touch GPIO4; OLED I2C GPIO21/22. The operator confirmed **GPIO2 / D2** as the onboard access-decision test LED. No lock is connected.

The matching-position session contains 50 raw three-command sequences: 22 all-success sequences, 23 sensor not-found sequences, four no-finger/bad-image sequences, and one no-finger reply followed by conversion of retained image data. The raw profiler continues after negative statuses to characterize the module; the production method aborts the scan there.

| Successful command reply | n | Min ms | Median ms | p95 ms | Max ms |
|---|---:|---:|---:|---:|---:|
| Capture | 45 | 98.409 | 99.062 | 99.576 | 99.809 |
| Conversion | 46 | 278.825 | 290.967 | 292.594 | 293.160 |
| Search match | 22 | 22.566 | 36.934 | 45.971 | 46.163 |

These are software timestamps at the Arduino UART buffer. The profiler polls with 50 µs pauses and scheduler yields; recorded microsecond digits do not establish sub-millisecond wire accuracy. No-finger replies were often about 4.3 ms, while contact transitions and quality failures could take much longer. Tuning solely from the idle fast path would be misleading.

Busy tests send capture or conversion followed by a distinguishable parameter-read command at recorded offsets, ten repeats per offset. Both replies were observed in every tested pair. Some capture pairs had a positive approximately 100 ms operation while the second command was enqueued at 0–50 ms, consistent with queue-like buffering for that pair. Other pairs occurred without a finger. They do not establish a universal queue/drop policy, queue depth, or an upper latency bound. All conditions are separated in [profile-busy.csv](out/profile-busy.csv).

The [provisioned profile](out/measured-profile.json) uses timeout **1000 ms**, guard **650 ms**, quiet **20 ms**, and recovery cap **850 ms**. `tools/provision_profile.py` derives explicit margins from the observed 293.160 ms maximum and 1.823 ms maximum observed within-frame gap. The deadline retains at least three times the observed maximum and the original 1000 ms floor; guard is twice the maximum plus quiet, rounded upward. These are **local test settings with two occupied templates**, not guaranteed bounds or full-database qualification. A finite guard cannot exclude an arbitrarily late valid reply.

## Firmware and driver comparison

The reusable [device method](method/README.md) adds trusted search-command and measured not-found-shape settings to the host implementation. Original driver files remain byte-identical to their archived SHA-256 identities. The complete method still cannot detect all additive-checksum collisions or valid-shaped stale replies.

[integration/](integration/) is the terminal firmware with the method integrated, as evaluated. Only the two include paths to the PR #143 driver copy (`platformio.ini`, `src/ResearchDriver.cpp`) were adapted to this repository layout; the evaluated versions of both files are preserved in `inputs/`. Configurations:

| Environment | Behaviour |
|---|---|
| `dev` | Original application behaviour and original fast-search call; retained as the source comparison path |
| `method` | Method, real touch/OLED/GPIO2, original networking setup |
| `method_offline` | Current live image: real touch/OLED/GPIO2 with the method; no test injector or network wait |
| `lab_stock`, `lab_pr143`, `lab_method` | Actual App/States, test-only UART layer and serial-triggered scans; networking and automatic touch triggers disabled for controlled tests |

Only the current returned method `Decision` can assert GPIO2. Scan entry and refusals invalidate the ID and clear the output; conversion/search cannot be used out of order. Capture faults end the method scan; only a verified no-finger reply is polled. The original control retains its original retry/display policy. The two-second result display is retained and measured separately from recovery.

The original pre-task **source** is in [baseline/](baseline/). A full original-flash backup was kept private under ignored `build/private/original-flash.bin` (4 MB; directory mode 700, image mode 600); its digest is recorded in [setup.json](out/setup.json). It may contain credentials and is not published. The source-to-original-flash correspondence was not established. No templates or fingerprint images were uploaded from the sensor.

## Evidence types and costs

The records distinguish physical module profiling, altered delivery of physical replies on the ESP32, and deterministic protocol replay on the ESP32. The fault injector buffers complete replies and changes software delivery, so it does not reproduce actual UART framing/parity/overrun physics.

- `out/suite-*.jsonl`: 294 initial cases per subject, plus immediate follow-ups and an injector-inclusive benchmark. Replay rows cover the selected search faults and faults at all three stages; live rows apply faults to actual UART capture replies without a finger.
- `out/terminal-stock.jsonl`, `terminal-pr143.jsonl`, `terminal-method.jsonl`: actual firmware App/UI state transitions, decisions, GPIO readbacks and background-dispatch gaps. There are 57 scans per implementation, including two follow-ups without a reset after each late-search trial. These cohorts use replay input.
- `out/alignment-*.jsonl`: corrected test queue on the ESP32, 15 late-fault trials and 120 following scans per implementation, covering capture, conversion and search, all with zero queue overflow.
- `out/terminal-live-*.jsonl`: actual App/UI with physical sensor replies, 21 scans per implementation. Four clean controls, 13 search faults, two late-search follow-ups, and lost capture/conversion checks; all initial search source frames were genuine ID 1 matches.
- `out/terminal-negative-*.jsonl`: three genuine unregistered-finger not-found replies per implementation, altered into checksum-preserving matches for occupied ID 1. All nine were accepted, demonstrating the residual limit.
- `out/interactive-final.jsonl`: ordinary, uninjected touch acceptance/refusal on the final image, with matching GPIO readbacks and [operator confirmation](out/interactive-confirmation.json). Read-only startup inventory reports capacity 150 and two templates. The first logging window missed the operator actions and is retained as `interactive-final-attempt1.jsonl`.
- `out/production-cost-*.jsonl`: the separate minimal production benchmark on the ESP32, without the test injector, UART wait, UI, GPIO writes, or network work inside the timed region. Twenty-one batches of 1000 successful scans per implementation.
- `out/profile-*.jsonl`, `out/admin-profile-reset.jsonl`, `out/enrollment-*.jsonl`: physical frames, timestamps, inventory, soft-reset traces and authorized enrollment. Failed attempts and positioning refusals are preserved.
- CSV files and [summary.md](out/summary.md) are generated by `tools/analyze.py` and `tools/summarize.py`; raw JSONL is authoritative.

Production immediate-frame processing medians are 24.941 µs stock, 25.858 µs PR and 74.415 µs method per three-command scan. The method adds about 49.5 µs in that workload. Each exchanges 42 TX and 40 RX protocol bytes. Method object size is 36 bytes versus 60 for either driver. In the equal-workload benchmark, method versus stock is +464 linked-image bytes, −24 static DRAM bytes, and +128 bytes of peak benchmark-task stack. Stack figures include the common task/call chain. Full-application paired builds add 2608 image bytes and 56 static DRAM bytes; see [footprints.csv](out/footprints.csv). Retaining Adafruit for startup makes deployment cost different from replacing a driver object.

The replay UI experiment measured a median background-dispatch gap of about 3.70 s for a lost method search: 1 s timeout, 0.65 s recovery, and the existing two-second display plus OLED/logging. The comparable control was about 3.05 s. The physical-reply lost-search trials measured 3.99 s method versus 3.34 s controls, including genuine capture/conversion waits (one trial per subject). All 73 controlled method search-decision GPIO readbacks and both final uninjected decisions agreed with their returned decisions, including the known undetectable cases. GPIO readback is not an oscilloscope measurement of boot or pulse timing. MQTT was offline: no broker delivery/keepalive result is claimed. Brief touches during a blocked update may be missed; no arrival-rate/lost-touch workload was measured.

## Physical-reply fault comparison

The same enrolled finger was held for each implementation. The method refused loss, late delivery, truncation, byte drop, single-bit ID corruption, an unsolicited-byte prefix, stale status-only OK, wrong address, wrong length, trailing byte and synthetic restart text. Its schema check blocks the status-only wrong-ID failure; checksum blocks the single-bit change; framing and stream checks block address/noise/trailing faults; the deadline, no-transmit recovery and ordered gate prevent continuing a faulted exchange. The [generated table](out/summary.md#actual-app--ui--gpio-physical-sensor-replies) shows all cases and the unchanged drivers' decisions.

Stock accepted a single-bit ID change from genuine ID 1 to wrong ID 0; PR and the method refused it. Stock/PR accepted stale status-only OK as IDs 10/256, while the method refused. After a late search, the two following live scans still returned fake IDs 10/256 for the controls; the method returned genuine ID 1. A balanced two-bit ID/score change and a valid-shaped stale match defeated all three. The separate unregistered-finger checksum-collision pass produced **three false accepts out of three injected cases for each implementation**, all for occupied ID 1. These are controlled delivery faults, not observed natural false-accept rates. There is one physical trial per selected fault, four clean controls per subject, and three per negative collision; repetition and timing spread are supplied separately by the replay, profile and CPU cohorts.

## Test-layer defect and data quality

Validation found that the initial 256-byte test queue retained consumed prefixes while a stale frame remained pending. In an old-driver long replay sequence it filled after six misaligned scans and dropped a later response, manufacturing recovery at scans 7–8. **Those last two long-sequence follow-ups are excluded from alignment claims.** Initial decisions fit within the buffer, and the actual UI experiment's two preserved follow-ups remain valid: stock gave ID 10, PR ID 256, and the method ID 5 in all three repetitions.

The corrected shim compacts consumed prefixes and records `queue_overflow_bytes`. Native ASan/UBSan regressions verify 80 following scans at each of all three faulted stages for stock, PR, and method, with zero test-queue overflow. The separate ESP32 rerun records 45 late-fault trials and **360 following scans**, also with zero queue overflow. All 120 stock follow-ups returned fake ID 10, all 120 PR follow-ups fake ID 256, and all 120 method follow-ups intended replay ID 5. The 44 affected original tail rows remain flagged `usable_for_alignment=False` in [followups.csv](out/followups.csv).

Three USB JSON follow-up records were unusable (two stock nominal controls and one PR live no-finger follow-up). Their original text is retained as console records. No initial trial, UI scan or production-cost record was lost. These are USB logging losses, not demonstrated R503 UART faults. No malformed natural R503 ACK or spontaneous >1000 ms reply was observed in the recorded profiling workload. Fault frequency is not estimated.

## Reproduction

Required: PlatformIO 6.1.18, ESP32 platform 6.10.0 / Arduino package 3.20017.241212+sha.dcc1105b, Xtensa GCC 8.4.0+2021r2-patch5, esptool 4.5.1, and a Python with pyserial 3.5 (for example, the Python bundled with PlatformIO). A fresh machine must install the pinned ESP32 platform/toolchain. Library source versions and licenses are frozen in `dependencies/libraries.tar.gz` and verified by `dependencies/manifest.json`; PubSubClient 2.8 was restored from its [official v2.8 tag](https://github.com/knolleary/pubsubclient/tree/v2.8) after a local cache reinstall failed.

From the repository root, restore the ignored library cache into `integration/.pio/libdeps/dev` and check it:

```sh
python3 device-uart-faults/tools/restore_dependencies.py
```

Create the ignored `integration/secrets.ini` from `integration/secrets.ini.example`; the offline lab/demo flags use empty network configuration and do not connect. Production `dev`/`method` need the installation's real network settings. Never copy those secrets into results.

To repeat complete cohorts without overwriting original evidence:

```sh
python device-uart-faults/tools/run_experiments.py probe --tag repeat1
python device-uart-faults/tools/run_experiments.py terminal --tag repeat1
python device-uart-faults/tools/run_experiments.py cost --tag repeat1
```

To repeat the corrected queue alignment cohort (no finger needed):

```sh
python device-uart-faults/tools/run_experiments.py alignment --tag repeat1
```

To repeat the physical-search/UI fault check, coordinate the enrolled finger with the operator before releasing the prompt:

```sh
python device-uart-faults/tools/run_experiments.py live --subjects method --prompt --tag repeat1
```

Repeat for stock/PR. While the corresponding lab image is still loaded, present a different unregistered finger for the separate negative-reply pass:

```sh
python device-uart-faults/tools/terminal.py --subject method --replay 0 --truth 0 --faults 14 --repeats 3 --out device-uart-faults/out/terminal-negative-method-repeat1.jsonl
```

Change the subject/output name for stock/PR. Keep the image/source identity from the immediately preceding live run. Physical-reply and replay cohorts remain separately labelled.

Final local live mode (touch/OLED/GPIO2, no test layer):

```sh
pio run -d device-uart-faults/integration -e method_offline -t upload --upload-port /dev/cu.usbserial-110
python device-uart-faults/tools/live_check.py --seconds 300 --out device-uart-faults/out/interactive-repeat1.jsonl
```

Use the actual enumerated CH340 port if it changes. Opening it may reset the ESP32; the collector waits for boot before sending commands. `tools/run_experiments.py` sets `PLATFORMIO_CORE_DIR` to the ignored `build/pio-core` (override with `--core`); in the recorded runs it shared the installed read-only packages/platform, which avoids writes to a restricted global PlatformIO cache.

Offline evidence regeneration:

```sh
python3 device-uart-faults/tools/analyze.py
python3 device-uart-faults/tools/verify.py
python3 device-uart-faults/tools/summarize.py
```

`run-manifest.jsonl` records image/source identities; `inputs/<SHA256>` preserves evaluated source contents even after test-tool fixes. Local absolute and workspace paths in recorded build metadata were rewritten to artifact-relative paths before publication; measured values are unchanged. Builds, upload logs, restored dependency caches and the original flash remain ignored. Repeated hardware timings and matcher outcomes may differ. `method/README.md` gives host-regression commands for the device revision; `tools/shim_checks.cpp` tests the corrected layer against 80 follow-ups per stage.

## Interpretation boundary

The observed module buffers the tested overlapping commands, but no naturally late reply beyond the deadline was captured. Accordingly, the current framing is fail-safe hardening under controlled faults, not a measured natural fail-open frequency. Checksum-preserving changes and valid-shaped stale replies still defeat the method. No transaction nonce or authentication is added.

The device cost/profile covers two occupied templates, the observed module/firmware, software-injected delivery faults, and offline background dispatch. It does not establish full-library latency, long-term fault rates, physical UART error recovery, power-loss behaviour, biometric accuracy, live MQTT behaviour, or an operational lock's electrical fail-safe state.
