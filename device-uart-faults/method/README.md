# Device revision of the fail-safe adapter

This is the production C++11 adapter used by the ESP32 study. The archived
[host implementation](../../host-uart-faults/method/README.md) and its evaluated
inputs remain unchanged.

The device revision adds a trusted configuration byte, `searchCommand`:
`0x1B` (the compatible default for the host model) or `0x04` (this R503-S).
Configuration refuses every other value before transmission. Search serialization
and the command-specific search schema use this value. A second byte,
`notFoundPayloadBytes`, defaults to zero (the legacy safe refusal forms, one or
five bytes); the installed profile sets it to five for measured status 09 replies.
Other unknown nonzero statuses can only refuse. Invalid profile values stop
before transmission. Framing, checksum, range, sequence, output invalidation and
recovery checks retain the host design.

This change is necessary because the physical sensor returns a valid compact
`0xFC` refusal to `0x1B`, while standard `0x04` produces a padded not-found reply
and, after enrollment, a genuine match. GROW's R503 manual identifies `0xFC` as
unsupported command and specifies `0x04` search. The manual is a primary GROW
document hosted by a third party; it is for R503 generally, so installed-module
behaviour is established by the captured frames rather than assuming all R503
variants are identical. [GROW R503 manual, 2022.10 v1.2.2](https://manuals.plus/m/f5418943c1a79c348b4792f839cf3d910133130aee60c203771c054e62a89f27).

The original Adafruit and PR sources are untouched. Device comparison calls their
existing `fingerSearch()` with the same configured search extent as the method.
Original `fingerFastSearch()` firmware behaviour remains available as `env:dev`;
its observed unsupported-command refusal is an installation compatibility finding,
not evidence that the old terminal was granting access on genuine sensor scans.

The device revision passes all 16 production property groups from the host suite
with its backward-compatible default, plus standard-command/boundary/compact-error
checks in `tools/command_checks.cpp`. These are host regressions for this revision,
distinct from physical device evidence. Reproduce from the repository root:

```sh
c++ -std=c++11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
  -Ihost-uart-faults/harness -Idevice-uart-faults/method \
  device-uart-faults/method/FailSafeFingerprint.cpp \
  host-uart-faults/harness/method_checks.cpp \
  -o device-uart-faults/build/device-method-checks
device-uart-faults/build/device-method-checks
```

Use the same compile command with `tools/command_checks.cpp` instead of
`method_checks.cpp` for the additional checks. Create the ignored `build/`
directory first on a new checkout.

An optional occupancy map narrows admissible IDs but cannot authenticate a
reply. It is not automatically populated from untrusted runtime traffic. This
study leaves that optional gate disabled to compare the same response checks.

Capacity is provisioned as 150 from consistent physical system-parameter replies,
not the host's synthetic 163-slot extent. The numerical end-slot boundary is a
conservative zero-based interpretation; no experiment fills all slots or writes
the last slot. The manufacturer independently lists capacity 150 for R503S.
[GROW R503S product specification](https://en.hzgrow.com/product/195.html).

GPIO2 is an onboard LED / D2 test point, confirmed by the operator. The integrated
`AccessOutput` can assert it only from the current accepted method `Decision`.
The comparison drivers report separate acceptance observations and never control
this output. The indicator is not an operational lock actuator.

The additive-checksum and freshness limits remain exactly as in the host method.
Changing the supported search opcode does not authenticate replies or introduce
transaction binding. Timing choices and observed bounds belong to the device
measurement record and do not establish an absolute maximum response delay.
