# Host fault injection: stock 2.1.3, PR #143, and the fail-safe method

Host-only evaluation: no ESP32 or sensor. Initial driver experiment: 2026-11-19. Method implementation, component ablation, and extended evaluation: 2026-11-22. This is a research implementation/evaluation record, not the article manuscript.

**Main result:** strict framing, checksum, command-specific reply shapes, an ID gate, and bounded stream recovery refuse the tested malformed/stale-status replies and stop the tested late-reply cascades. They do **not** detect every corruption: 12 of 8,128 double-bit match-reply patterns still yield an in-range wrong ID. Valid-looking stale replies and checksum-preserving false matches remain possible. See the [generated comparison and costs](out/summary.md) and [method contract/integration](method/README.md).

## Question

When a sensor reply is lost, late, truncated, or corrupted, does the driver lead to refusal (fail-safe), or to acceptance with a wrong or fake ID (fail-open)?

## Contents

| Path | What it is |
|---|---|
| `drivers/stock-2.1.3/` | Adafruit Fingerprint Sensor Library 2.1.3, unmodified (the terminal firmware's library copy; the same files are in `../device-uart-faults/dependencies/libraries.tar.gz`) |
| `drivers/pr143-c4e2795/` | [adafruit/Adafruit-Fingerprint-Sensor-Library#143](https://github.com/adafruit/Adafruit-Fingerprint-Sensor-Library/pull/143), head `c4e2795` (Thialf fork; opened 2025-12-30, still open on 2026-11-19), unmodified |
| `harness/Arduino.h` | Minimal Arduino stand-in; `delay()` advances a virtual clock |
| `harness/harness.cpp` | Shared packet scenarios and firmware scan-sequence experiments |
| `harness/SensorModel.h` | Shared scripted sensor and synthetic frame builders |
| `harness/Subject.h` | Common interface and test-only cumulative method ablations |
| `harness/method_checks.cpp` | Production API properties, including all three stages, rollover, bounded flood recovery, and immediate retries |
| `method/` | Actual C++11 Arduino `Stream` adapter, with design and firmware integration instructions |
| `harness/cost_probe.cpp` | Separate production host footprint/CPU/virtual-latency probe |
| `run.sh`, `summarize.py` | Build, execute, verify known outcomes, and generate comparison/cost tables |
| `out/<subject>.md`, `out/<subject>.tsv` | Full tables and per-execution raw outcomes, input frames, return codes, refusal reason, elapsed virtual ms, and command counts |
| `out/<subject>-scans.tsv` | Each of the 126 Part B scan outcomes per subject, with busy behavior, truth, elapsed time, and commands |
| `out/method-checks.txt`, `out/cost-*` | Production properties and raw host cost samples/object sections/symbols |
| `out/INPUT_SHA256SUMS`, `out/OUTPUT_SHA256SUMS` | Exact experiment input and archived output identities |

SHA-256 checksums of the driver copies are in `SHA256SUMS`; the runner verifies them before building. Both drivers remain unmodified and are BSD-licensed (`license.txt` in each folder). Run from the repository root:

```sh
./host-uart-faults/run.sh
```

Requires Bash, a C++ compiler with ASan/UBSan, Python 3 (standard library only), `shasum`, `size`, and `nm`. `CXX` may override the compiler. Builds go to ignored `build/`; evidence goes to `out/`. Compiler warnings are saved in `out/*-build.log` and recreated by the runner. Raw deterministic outcomes should reproduce; host CPU samples and platform-dependent footprints may differ. The runner fails if known driver counts, complete-method properties, or explicit residual counterexamples change.

## Setup and assumptions

- **Reply frames** retain the original harness's R503-format model: search success carries status, template ID, and score; `getImage` and `image2Tz` reply with status only. The two status-only OK replies are byte-identical (`EF 01 FF FF FF FF 07 00 03 00 00 0A`). Search refusal is tested in both padded (five payload bytes, original harness) and compact (one status byte) forms. No frame has yet been checked against real R503-S captures. The method's accepted success profiles remain provisional until that check.
- **Test fingers:** the enrolled finger is ID 5 with score 120. A not-found reply has status `0x09` and a zero ID and score.
- **Timing:** nominal reply time is 50 ms; a "late" reply arrives at 1100 ms, just over the driver's 1000 ms `DEFAULTTIMEOUT`. Real R503-S response times are not measured yet, so it is unknown whether any reply ever exceeds 1000 ms.
- **Busy sensor:** what the R503-S does with a command that arrives while it is still busy is unknown. Both behaviours are run: it either queues the command or drops it.
- **Decision rule:** driver controls retain the firmware rule: accept on `FINGERPRINT_OK` alone. The method additionally requires the ordered capture/convert/search stages, validated replies, and an ID in the configured zero-based range 0–162. Its optional occupied-slot predicate is disabled in the common comparison and exercised separately in production properties. Capacity 163 matches the original driver's search extent; it is not a measured R503-S capacity. No confidence threshold is imposed.
- **Part A** primes capture/convert for every subject, sends one faulted search reply, then sends `getImage` after the same 3 s UI wait to check the next reply ("Next reply misread"). The original driver outcome counts reproduce exactly. Driver output fields are explicitly seeded to invalid sentinels to avoid recording indeterminate host memory after early errors; the original driver source is untouched. The next-reply metric compares a distinct `NOFINGER` status; it does not prove reply provenance.
- **Part B** reproduces `ScanningState`/`ProcessingState` from the original firmware's `lib/SystemLogic/States.cpp` (archived in [`../device-uart-faults/baseline/`](../device-uart-faults/baseline/)) in the harness, including UI delays. Method integration aborts a scan on capture faults rather than polling transport errors; only a verified `NOFINGER` response may be polled. Thus the driver controls retain original firmware behavior while the method implements its stated fault-abort policy. The real firmware is not compiled or changed here.
- **Part C** adds address/length/schema boundaries, compact errors, restart text, trailing bytes, split/trickling replies, and explicit undetectable cases. Boundary controls use the stated ID as truth where appropriate; corrupted-match sweeps use ID 5.
- **Production properties** compile the method with C++11 and without ablation switches. They verify that faults at each stage abort before later commands, results reset after a successful scan, recovery sends no commands, continuous RX inhibits scanning after a bounded wait, and all eight scans immediately following a late fault are correct under queue/drop behavior (no UI/idle gap). All 652 synthetic clean ID/score combinations (163 permitted slots × four scores) pass; these are not genuine hardware captures.
- **Classification:** correct acceptance or correct refusal; safe refusal of an enrolled finger; wrong-ID acceptance; false acceptance of an unregistered finger. Class numbers in TSV are 0/1/2/3 respectively. A correct refusal can still be caused by a parser fault: the raw return code/reason distinguishes it from a genuine sensor negative response. Counts are not probabilities.

## Results

| Fault | Stock 2.1.3 | PR #143 | Complete method |
|---|---|---|---|
| Lost reply (`getImage`, `image2Tz` or search) | Safe: timeout, then retry or refusal | Same | Faulted scan refused; following scans aligned |
| Truncated reply or one byte dropped (31 search cases per truth) | All refused | Same | All refused; no following-reply misreads |
| One noise byte before match reply (256 values) | 255 correct, 1 refused (`0xEF`) | Same | All 256 refused by strict framing; availability trade-off |
| Single-bit flip in a match reply (128) | **16 wrong-ID accepts**, 67 correct, 45 refused | 0 wrong-ID accepts; 24 correct, 104 refused | All 128 refused |
| Double-bit flip in a match reply (8,128) | **1,194 wrong-ID accepts** | **22 wrong-ID accepts** | **12 wrong-ID accepts**; 10 correct accepts, 8,106 refusals |
| Double-bit flip in a not-found reply (8,128) | **1 false accept** (status `09`→`00`, ID 0) | 0 | 0 in this two-bit set; higher-order checksum collision counterexample still accepts |
| Stale status-only OK reply at search | **Accepted as ID 10** (checksum bytes) | **Accepted as ID 256** (leftover command bytes) | Buffered: dirty-input refusal before TX; in-flight: schema refusal |
| One late reply (1100 ms), sensor queues commands | **All 8 later scans unsafe**, IDs 10 | Same, IDs 256 | Faulted scan refused; 8/8 later scans correct |
| One late reply (1100 ms), sensor drops commands while busy | At most one false reject, then aligned | Same | Faulted scan refused; 8/8 later scans correct |

Single-bit flips in a not-found reply caused no unsafe outcome in either driver, because turning `0x09` into `0x00` takes two flipped bits.

Clang's `-Wparentheses` warns on PR #143 line 581, `theAddress & 0xFF != packet->address[0]`: as written, with the default address it compares only byte 0.

## Interpretation

- **Fail-safe in both drivers:** lost, truncated, and shortened replies, and stray bytes before a reply.
- **Fail-open in stock only:** a corrupted template ID. The library does not verify the checksum, and the link runs 8N1 with no parity bit. PR #143's checksum blocks every single-bit case but not all double-bit cases.
- **Fail-open in both drivers:** a stale status-only reply read by search. The checksum fix changes the fake ID from 10 to 256 but does not stop the accept, because neither driver checks that the reply length matches the command. If the sensor queues commands, one late reply keeps the stream shifted, and every later scan is accepted under the fake ID until a reply is lost or the device restarts.

## Which component blocks which failure

The five cumulative method builds are `framing`, `checksum`, `schema`, `gate`, and `full`. These are deliberately unsafe ablations until the full build. They share initialized outputs, ordered stages, bounded framing, and a whole-exchange deadline; each subsequent build adds one check. The production API has all checks enabled and contains no runtime disable switches.

| Part of the method | Evidence and effect |
|---|---|
| Output invalidation and ordered stages | Production checks: a failure after success returns invalid ID/score; search before conversion and repeated search send no search command; faults at every stage prevent later stages |
| Full framing/address/bounds/deadline | Part C: every wrong address byte and invalid length is refused; restart text refuses; split reply ending at 950 ms passes, trickle extending beyond 1000 ms refuses |
| Checksum | Cumulative comparison: 16 single-bit wrong IDs without checksum become 0; 22 double-bit wrong IDs remain before the range gate |
| Command-specific schema | Buffered and in-flight status-only OK replies become search refusals even with a correct checksum; checksum alone still accepts ID 10 in the method ablation |
| ID range / optional occupied-slot map | Range 0–162 reduces the 22 checksum-passing double-bit wrong IDs to 12; property check rejects ID 4 using a trusted map admitting only ID 5, but a false match carrying ID 5 still passes |
| Pre-command hygiene and fault recovery | Refuse pre-buffered stale input without TX; schema alone prevents false accepts but leaves repeated later refusals in the queued model; full recovery restores alignment, including zero-idle follow-up tests |

## Costs observed on the host

The [generated cost table](out/summary.md#host-costs) includes 21 × 1000-scan CPU samples per implementation and raw object-file sections. Do not interpret small/noisy host timing differences as ESP32 overhead.

- **Normal path:** all subjects exchange the same 42 command bytes and 40 ACK bytes per successful scan. Steady synthetic latency remains 150 virtual ms (3 × 50 ms). The method adds no waiting window after an otherwise valid reply.
- **Startup:** one 1200 virtual ms quarantine; first scan is 1350 virtual ms versus 150 for either driver.
- **Fault path:** a timeout costs 1000 ms plus 1200 ms recovery in the illustrated cases. A malformed response at 50 ms costs 1250 ms including recovery. Continuous RX can consume the 2000 ms recovery limit; no new command is sent and the next scan remains gated until recovery succeeds.
- **Memory:** the production method object is 48 host bytes versus 72 for either driver; configuration is 32 and a decision is 6 host bytes. The parser has one bounded 16-byte frame array and no heap allocation (also inspect `out/cost-method-undefined.txt`). These are host ABI/static observations, not ESP32 RAM/stack measurements. The method implements only three commands, so smaller host object/section sizes are not an equal-feature library comparison.
- **Availability:** a detected fault loses the active scan and consumes a recovery interval. All injected noise prefixes now refuse rather than 255 being tolerated. No extra scan attempt is consumed by recovery in the queue/drop experiments; eight subsequent scans, even with no idle gap, complete correctly. User arrivals during the blocking quarantine are not modeled.

## Limits

- **Frequency:** this shows what happens when a fault occurs, not how often faults occur on the real link.
- **Undetectable corruption:** the complete method still accepts 12 in-range wrong-ID double-bit cases; the generated table lists every frame. An explicit checksum-preserving change `09 00 00 00 00` → `00 00 05 00 04` turns not-found into a match at occupied ID 5 and passes every check. Zero false accepts in the two-bit not-found sweep is not a general guarantee.
- **Correct acceptance is not fault detection:** the ten correct-ID accepts in the complete method's double-bit match sweep also contain corrupted frames (score/checksum changes that preserve the ID). The outcome labels describe decisions, not a proof that every altered byte was detected.
- **Freshness:** a stale, checksummed search match replacing a lost current reply is accepted when it arrives in flight with the expected shape. Capture/convert OK replies are also indistinguishable. No range, occupancy, or additive-checksum check supplies a transaction ID or authenticates the sensor. An active UART writer can likewise forge an admissible match.
- **Recovery timing:** 1000/1200/20/2000 ms are host experiment settings, not measured deployment recommendations. Recovery suppresses commands and drains tested replies; a finite quiet interval does not prove that an arbitrarily late reply will not arrive after it. See the [recovery assumptions](method/README.md#configuration-and-recovery-assumptions).
- **Bit-flip sweeps** enumerate every pattern; they are not probabilities. Real UART errors tend to be framing errors and bursts.
- **Late replies:** whether the persistent case happens on the device depends on two things not yet measured: R503-S response times close to 1000 ms, and how the sensor handles a command while busy. A third behaviour is also possible: the sensor replies to a garbled command with an error packet. It is not modelled here.
- **Firmware:** this is a host re-implementation of the firmware sequence, not the ESP32 build. A restart, which clears RX, is not modelled.
- **Restart coverage:** Part C models unexpected restart text, and lost replies cover silence. It does not model sensor initialization, power sequencing, template persistence, reset pin behavior, UART overruns, or a complete sensor state machine. Malformed host TX/partial write recovery needs sensor-side profiling; a failed write is refused, not proven recoverable.
- **Measurements pending:** actual reply shapes/capacity, R503-S latency/busy behavior, genuine capture replay, ESP32 flash/RAM/stack/validation time, and firmware scheduling/UI integration. Matcher FAR/FRR and biometric spoofing remain outside this method.
