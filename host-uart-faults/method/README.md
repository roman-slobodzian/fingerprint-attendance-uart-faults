# Fail-safe fingerprint adapter

Implementation/design record, not manuscript text. The production implementation is
`FailSafeFingerprint.h` + `FailSafeFingerprint.cpp`. It uses Arduino `Stream`,
`millis()`, and `delay(1)` only, compiles as C++11, and does not call or modify an
Adafruit driver. The host harness links these exact files.

## Contract and scope

This is a small replacement for the terminal's capture, conversion, and high-speed
search path (`0x01`, `0x02`, `0x1B`, character buffer 1). It does not implement
enrollment, password verification, LED control, or the rest of the Adafruit API.

Only the ordered sequence `capture()` → `convert()` → `search()` can return an
accepted decision; `scan()` performs that sequence synchronously. A failure aborts
the sequence. A search consumes the converted stage once. The result starts with
ID `0xFFFF`, score 0, and unverified sensor status `0xFF`; no previous match is
stored in the object. A caller must act only on the current returned decision.

This is conditional fail-safe processing, not a guarantee that every possible
fault is detected. The guarantee applies to deviations detected by the checks
below, with stream recovery conditional on bounded late traffic. A syntactically
valid reply with the expected shape and an admissible ID can still be false.

## Processing and state transitions

1. Invalidate the partial scan at a new capture, an error, explicit recovery, or a
   completed search. Configuration must specify a nonzero trusted capacity.
2. On startup or after a transport/parser/gate fault, send no commands while
   recovering. Discard RX for at least `recoveryGuardMs` and until RX has been
   quiet for `quietMs`. Stop after `recoveryLimitMs`; if quiet was not reached,
   scanning remains inhibited. A later call retries recovery without transmitting.
3. Before each command, check RX. Unexpected buffered bytes refuse the scan and
   trigger recovery **without sending that command**. Silently flushing them and
   granting access on the same scan would hide evidence of a failed exchange.
4. Send the command and read one reply under a single absolute deadline, including
   bytes separated by pauses. Time checks use unsigned elapsed time and tolerate
   the 32-bit clock rollover for configured intervals under half the clock range.
5. Require `EF 01`, all four configured address bytes, ACK type `07`, and a declared
   body length between 3 and 7 (status through checksum). Reject at the first
   deviation; do not scan ahead for another header. Buffer at most 16 bytes.
6. Verify the additive 16-bit checksum over type, the two length bytes, and payload.
   The protocol does **not** checksum the start code or address; compare them
   explicitly. No payload value is used for a decision before this check.
7. Apply the reply profile below. Reject success replies whose shape does not fit
   the command. An extra byte already available after the frame also refuses the
   scan. Extra bytes arriving later are subject to the next pre-command check;
   this is not a transaction binding mechanism.
8. Treat every nonzero sensor status as a refusal. A complete, well-framed negative
   ACK is a completed exchange, so it does not require quarantine. Unknown
   nonzero statuses also refuse and never supply an ID.
9. For search success, require `0 <= id < capacity` and, if supplied, a trusted
   local `isOccupied(id)` predicate. Publish ID/score only after these checks.
   Do not add a confidence threshold: the sensor makes the biometric decision.

| Command | Status | Payload bytes, excluding checksum | Action |
|---|---|---|---|
| Capture / convert | Any | Exactly 1 | Zero continues; nonzero refuses |
| Search | Zero | Exactly 5: status, ID high/low, score high/low | Apply ID gate |
| Search | Nonzero | 1 or 5 | Refuse; do not read ID/score |

The compact and padded search-error forms are an explicit conservative host
profile: the original harness used five bytes for not-found, and a one-byte
negative ACK is also safe to refuse. No success shape is relaxed. These are
synthetic frames, **not captured R503-S behavior**. Captures must validate the
success profiles, capacity, and timing before device use.

## Configuration and recovery assumptions

The host comparison uses address `FFFFFFFF`, capacity 163 (zero-based slots
0–162, matching the stock search command's `00 A3` extent), timeout 1000 ms,
recovery guard 1200 ms, quiet period 20 ms, and recovery limit 2000 ms. The default
capacity is zero, so a default/unprovisioned object refuses without transmitting.
163 is a test extent, not a claimed R503-S capacity.

The guard starts at recovery entry, **not** at command transmission. Thus a search
that times out at 1000 ms is quarantined until at least 2200 ms after sending;
a late reply at 1100 or 2100 ms is discarded in the host tests. A byte near the
end of the guard extends recovery until the quiet condition holds, subject to the
2000 ms recovery limit. A single scan does not retry after a fault. Repeated
no-finger ACKs may be polled as separate captures.

A finite guard works only if all replies left over from earlier commands finish
within the guard/quiet assumptions, or continued traffic keeps recovery inhibited.
Quiet RX alone does not prove that the sensor has no pending work. A reply may
arrive after recovery and after the next pre-command check. If its shape matches
the new command, it cannot be distinguished from that command's reply. For
unbounded late replies, a trusted sensor reset/reinitialization or protocol-side
transaction binding is needed for a stronger freshness claim. A reset mechanism
is not implemented or tested in this host step.

The adapter requires one owner of the UART. Do not interleave Adafruit calls,
other tasks, or an ISR that reads the same `Stream` during a scan or recovery.
Do not make claims about a physical UART overrun, partial TX parser recovery, or
sensor restart initialization from these tests.

## Using it from the existing firmware

Copy the two source files to the firmware's `lib/FailSafeFingerprint/` and
include `<FailSafeFingerprint.h>`. The current firmware has **not** been
switched to the method in this host step; the later device integration is in
[`../../device-uart-faults/integration/`](../../device-uart-faults/integration/).

Construct it on the existing `HardwareSerial serial(2)` object, after constructing
the serial object. Provision the capacity and timing from a trusted installation
profile; the numbers below reproduce the host experiment only:

```cpp
failsafe::Config sensorProfile() {
    failsafe::Config c;
    c.capacity = 163; // HOST PROFILE ONLY; verify installed sensor/slot range
    c.timeoutMs = 1000;
    c.recoveryGuardMs = 1200;
    c.quietMs = 20;
    c.recoveryLimitMs = 2000;
    return c;
}
failsafe::Fingerprint safeFinger(serial, sensorProfile());
```

Keep the existing `serial.begin(57600, SERIAL_8N1, RX, TX)`. Startup password
verification may finish before the adapter first uses the port; the adapter's
startup quarantine discards any residual input. Startup verification itself is
outside the three-command method and cannot grant access.

For the existing two-stage UI, add `failsafe::Fingerprint* safeFinger` to `App`
and set `app.safeFinger = &safeFinger` in `setup()`. In
`ScanningState::enter()`, set `app->scannedFingerID = -1`. Replace the capture
call in `ScanningState::update()` with:

```cpp
auto s = app->safeFinger->capture();
if (s.ok()) {
    app->changeState(&app->processingState);
} else if (s.error != failsafe::Error::Sensor || s.sensorStatus != 0x02) {
    // A transport fault ends this scan; only a verified no-finger ACK is polled.
    app->screen->showMessage("Denied", "Sensor Error");
    app->changeState(&app->idleState);
}
```

In `ProcessingState::update()`, call `convert()` and refuse/return to idle if
`!s.ok()`. Then replace the old `fingerFastSearch()`/public `fingerID` read with:

```cpp
const auto decision = app->safeFinger->search();
app->scannedFingerID = -1;
if (decision.accepted()) {
    app->scannedFingerID = decision.id;
    // Existing Success display; any future grant/event must use this branch.
} else {
    // Existing Denied display; no grant/event.
}
```

Alternatively, call `scan()` once after a touch and use its returned decision.
Both interfaces are exercised on the host; actual ESP32 build, scheduling, UI,
and hardware integration remain pending. The adapter is synchronous: nominal
waiting and fault recovery block this state update, while `delay(1)` yields to
the Arduino runtime. Background MQTT work in `App::update()` waits for the call
to return. A nonblocking state machine would be a later scheduling change.

Never define `FAILSAFE_TEST_ABLATION` in firmware. It exposes intentionally unsafe
checks solely for the host component experiment.

## What this cannot verify

- **Checksum collisions:** the protocol's additive checksum misses balanced bit
  changes; an in-range changed ID can pass. The host sweep retains 12 wrong-ID
  accepts. The optional occupied-slot map narrows admissible IDs, not provenance.
- **A false match with the correct occupied ID:** `09 00 00 00 00` (not-found)
  and `00 00 05 00 04` (match ID 5, score 4) have the same sum. The complete method
  accepts the latter, including with a map that admits only ID 5.
- **Stale replies with the expected shape:** a stale valid match can replace a
  lost current search reply. Capture and conversion OK ACKs are byte-identical.
  Neither a checksum nor a range/occupancy check binds them to a new capture.
- **Sensor behavior:** a complete valid but incorrect reply, sensor-internal
  state corruption, matcher FAR/FRR, spoofed fingers, and active UART forgery.

Host evidence and costs: [comparison](../out/summary.md),
[complete-method traces](../out/method-full.md),
[production properties](../out/method-checks.txt).
