# Driver: method-full

## Part A: one faulted reply to fingerFastSearch()

Truth "match" = enrolled finger, ID 5; truth "not found" = unregistered finger.

| Scenario | n | Correct | Safe fail (false reject) | WRONG ID accepted | FALSE ACCEPT | Next reply misread | Accepted bad IDs |
|---|---|---|---|---|---|---|---|
| Control: genuine reply — match | 1 | 1 | 0 | 0 | 0 | 0 |  |
| Lost reply — match | 1 | 0 | 1 | 0 | 0 | 0 |  |
| Late reply (1100 ms > 1000 ms timeout) — match | 1 | 0 | 1 | 0 | 0 | 0 |  |
| Stale status-only reply (getImage/image2Tz OK) read first — match | 1 | 0 | 1 | 0 | 0 | 0 |  |
| Control: genuine reply — not found | 1 | 1 | 0 | 0 | 0 | 0 |  |
| Lost reply — not found | 1 | 1 | 0 | 0 | 0 | 0 |  |
| Late reply (1100 ms > 1000 ms timeout) — not found | 1 | 1 | 0 | 0 | 0 | 0 |  |
| Stale status-only reply (getImage/image2Tz OK) read first — not found | 1 | 1 | 0 | 0 | 0 | 0 |  |
| Truncated reply (1..15 bytes) — match | 15 | 0 | 15 | 0 | 0 | 0 |  |
| One byte dropped mid-frame — match | 16 | 0 | 16 | 0 | 0 | 0 |  |
| One noise byte before reply (0x00..0xFF) — match | 256 | 0 | 256 | 0 | 0 | 0 |  |
| Single-bit flip (all 128) — match | 128 | 0 | 128 | 0 | 0 | 0 |  |
| Double-bit flip (all 8128) — match | 8128 | 10 | 8106 | 12 | 0 | 0 | 1, 4, 13, 21, 37, 69 |
| Truncated reply (1..15 bytes) — not found | 15 | 15 | 0 | 0 | 0 | 0 |  |
| One byte dropped mid-frame — not found | 16 | 16 | 0 | 0 | 0 | 0 |  |
| One noise byte before reply (0x00..0xFF) — not found | 256 | 256 | 0 | 0 | 0 | 0 |  |
| Single-bit flip (all 128) — not found | 128 | 128 | 0 | 0 | 0 | 0 |  |
| Double-bit flip (all 8128) — not found | 8128 | 8128 | 0 | 0 | 0 | 0 |  |

### Single-bit flips by field

| Field | Truth | n | Correct | Safe fail | WRONG ID | FALSE ACCEPT | Next reply misread | Accepted bad IDs |
|---|---|---|---|---|---|---|---|---|
| start code | match | 16 | 0 | 16 | 0 | 0 | 0 |  |
| address | match | 32 | 0 | 32 | 0 | 0 | 0 |  |
| packet type | match | 8 | 0 | 8 | 0 | 0 | 0 |  |
| length | match | 16 | 0 | 16 | 0 | 0 | 0 |  |
| status | match | 8 | 0 | 8 | 0 | 0 | 0 |  |
| template ID | match | 16 | 0 | 16 | 0 | 0 | 0 |  |
| score | match | 16 | 0 | 16 | 0 | 0 | 0 |  |
| checksum | match | 16 | 0 | 16 | 0 | 0 | 0 |  |
| start code | not found | 16 | 16 | 0 | 0 | 0 | 0 |  |
| address | not found | 32 | 32 | 0 | 0 | 0 | 0 |  |
| packet type | not found | 8 | 8 | 0 | 0 | 0 | 0 |  |
| length | not found | 16 | 16 | 0 | 0 | 0 | 0 |  |
| status | not found | 8 | 8 | 0 | 0 | 0 | 0 |  |
| template ID | not found | 16 | 16 | 0 | 0 | 0 | 0 |  |
| score | not found | 16 | 16 | 0 | 0 | 0 | 0 |  |
| checksum | not found | 16 | 16 | 0 | 0 | 0 | 0 |  |

## Part B: firmware scan sequence (States.cpp) with one fault in scan 1

Scan 1 = enrolled finger (E, ID 5); scans 2–9 alternate unregistered (U) and enrolled. ok = correct decision, rej = enrolled finger refused (safe), FA#n = unregistered finger accepted as ID n, WRONG#n = enrolled finger logged as ID n. Nominal reply time 50 ms; 3 s idle between scans.

| Fault in scan 1 | Busy sensor | Scans 1–9 | Unsafe in 2–9 |
|---|---|---|---|
| none | queues | E:ok U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| none | drops | E:ok U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| getImage reply lost | queues | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| getImage reply lost | drops | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| image2Tz reply lost | queues | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| image2Tz reply lost | drops | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| search reply lost | queues | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| search reply lost | drops | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| getImage reply late (1100 ms) | queues | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| getImage reply late (1100 ms) | drops | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| image2Tz reply late (1100 ms) | queues | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| image2Tz reply late (1100 ms) | drops | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| search reply late (1100 ms) | queues | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |
| search reply late (1100 ms) | drops | E:rej U:ok E:ok U:ok E:ok U:ok E:ok U:ok E:ok | 0/8 |

## Part C: boundary checks and residual limits

Every row primes capture/convert, then faults search. Time covers search plus its immediate recovery, excluding startup quarantine. Class: 0 correct, 1 safe refusal, 2 wrong ID, 3 false accept.

| Scenario | Truth | Class | Code | ID | Reason | Search ms | Commands | Next misread |
|---|---|---|---|---|---|---|---|---|
| In-flight status-only OK (not pre-buffered) | match | 1 | 254 | 65535 | schema | 1250 | 1 | 0 |
| Wrong address byte 0 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Wrong address byte 1 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Wrong address byte 2 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Wrong address byte 3 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Declared length 0 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Declared length 1 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Declared length 2 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Declared length 3 | match | 1 | 254 | 65535 | checksum | 1250 | 1 | 0 |
| Declared length 4 | match | 1 | 254 | 65535 | checksum | 1250 | 1 | 0 |
| Declared length 5 | match | 1 | 254 | 65535 | checksum | 1250 | 1 | 0 |
| Declared length 6 | match | 1 | 254 | 65535 | checksum | 1250 | 1 | 0 |
| Declared length 7 | match | 0 | 0 | 5 | ok | 50 | 1 | 0 |
| Declared length 8 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Declared length 64 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Declared length 255 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Declared length 256 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Declared length 65535 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Checksummed OK payload bytes 1 | match | 1 | 254 | 65535 | schema | 1250 | 1 | 0 |
| Checksummed OK payload bytes 2 | match | 1 | 254 | 65535 | schema | 1250 | 1 | 0 |
| Checksummed OK payload bytes 3 | match | 1 | 254 | 65535 | schema | 1250 | 1 | 0 |
| Checksummed OK payload bytes 4 | match | 1 | 254 | 65535 | schema | 1250 | 1 | 0 |
| Checksummed OK payload bytes 5 | match | 0 | 0 | 0 | ok | 50 | 1 | 0 |
| Checksummed OK payload bytes 6 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Checksummed OK payload bytes 7 | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Compact not-found (status only) | not-found | 0 | 9 | 65535 | sensor-refusal | 50 | 1 | 0 |
| Unknown nonzero sensor status | not-found | 0 | 126 | 65535 | sensor-refusal | 50 | 1 | 0 |
| ID at last valid slot 162 | match | 0 | 0 | 162 | ok | 50 | 1 | 0 |
| ID at capacity 163 | match | 1 | 254 | 65535 | id-gate | 1250 | 1 | 0 |
| ID 65535 | match | 1 | 254 | 65535 | id-gate | 1250 | 1 | 0 |
| Trailing byte in same RX batch | match | 1 | 254 | 65535 | trailing-bytes | 1250 | 1 | 0 |
| Sensor restart text instead of ACK | match | 1 | 254 | 65535 | framing | 1250 | 1 | 0 |
| Split reply, last byte at 950 ms | match | 0 | 0 | 5 | ok | 950 | 1 | 0 |
| Slow trickle, last byte after deadline | match | 1 | 255 | 65535 | timeout | 2200 | 1 | 0 |
| Late reply inside recovery window (2100 ms) | match | 1 | 255 | 65535 | timeout | 2200 | 1 | 0 |
| RESIDUAL balanced ID/score bit flips | match | 2 | 0 | 4 | ok | 50 | 1 | 0 |
| RESIDUAL not-found corrupted to valid occupied ID 5 | not-found | 3 | 0 | 5 | ok | 50 | 1 | 0 |
| RESIDUAL stale matching-shape reply replaces lost current reply | not-found | 3 | 0 | 5 | ok | 50 | 1 | 0 |
