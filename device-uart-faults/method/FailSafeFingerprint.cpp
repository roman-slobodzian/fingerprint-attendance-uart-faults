#include "FailSafeFingerprint.h"

namespace failsafe {
namespace {
uint32_t now() { return static_cast<uint32_t>(millis()); }
uint32_t age(uint32_t since) { return now() - since; }
uint16_t word(uint8_t hi, uint8_t lo) {
  return static_cast<uint16_t>((static_cast<uint16_t>(hi) << 8) | lo);
}
} // namespace

const char *errorName(Error e) {
  switch (e) {
  case Error::None: return "ok";
  case Error::Sensor: return "sensor-refusal";
  case Error::Timeout: return "timeout";
  case Error::Framing: return "framing";
  case Error::Checksum: return "checksum";
  case Error::Schema: return "schema";
  case Error::Range: return "id-gate";
  case Error::DirtyInput: return "dirty-input";
  case Error::Trailing: return "trailing-bytes";
  case Error::Sequence: return "sequence";
  case Error::Configuration: return "configuration";
  case Error::Recovery: return "recovery-incomplete";
  case Error::Write: return "write";
  }
  return "unknown";
}

Fingerprint::Fingerprint(Stream &stream, const Config &config)
    : stream_(stream), config_(config) {}
#ifdef FAILSAFE_TEST_ABLATION
Fingerprint::Fingerprint(Stream &stream, const Config &config, Checks checks)
    : stream_(stream), config_(config), checks_(checks) {}
#endif

bool Fingerprint::checkChecksum() const {
#ifdef FAILSAFE_TEST_ABLATION
  return checks_.checksum;
#else
  return true;
#endif
}
bool Fingerprint::checkSchema() const {
#ifdef FAILSAFE_TEST_ABLATION
  return checks_.schema;
#else
  return true;
#endif
}
bool Fingerprint::checkGate() const {
#ifdef FAILSAFE_TEST_ABLATION
  return checks_.gate;
#else
  return true;
#endif
}
bool Fingerprint::checkHygiene() const {
#ifdef FAILSAFE_TEST_ABLATION
  return checks_.hygiene;
#else
  return true;
#endif
}

bool Fingerprint::validConfig() const {
  // Unsigned elapsed-time comparisons support millis() rollover; keep each
  // configured interval within half the clock range.
  return (config_.searchCommand == 0x04 || config_.searchCommand == 0x1B) &&
         (config_.notFoundPayloadBytes == 0 || config_.notFoundPayloadBytes == 5) &&
         config_.capacity != 0 && config_.timeoutMs != 0 &&
         config_.timeoutMs <= 0x7FFFFFFF && config_.quietMs != 0 &&
         config_.recoveryGuardMs <= 0x7FFFFFFF &&
         config_.recoveryLimitMs <= 0x7FFFFFFF &&
         config_.recoveryLimitMs > config_.recoveryGuardMs &&
         config_.recoveryLimitMs > config_.quietMs;
}

bool Fingerprint::recover() {
  stage_ = Stage::Idle;
  ready_ = false;
  if (!validConfig()) return false;
  const uint32_t start = now();
  uint32_t lastByte = start;
  while (age(start) < config_.recoveryLimitMs) {
    // Bound each batch so a continuously readable stream cannot prevent the
    // deadline/quiet checks (or the Arduino scheduler's delay()).
    for (uint8_t n = 0; n < 64 && stream_.available() > 0; ++n) {
      if (stream_.read() >= 0) lastByte = now();
      if (age(start) >= config_.recoveryLimitMs) return false;
    }
    if (age(start) >= config_.recoveryGuardMs &&
        age(lastByte) >= config_.quietMs) {
      ready_ = true;
      return true;
    }
    delay(1);
  }
  return false;
}

Status Fingerprint::fail(Error error) {
  stage_ = Stage::Idle;
  ready_ = false;
  if (checkHygiene()) recover();
  return {error, 0xFF};
}

Status Fingerprint::exchange(const uint8_t *command, uint8_t size,
                             uint8_t (&frame)[16]) {
  if (!validConfig()) return fail(Error::Configuration);
  if (checkHygiene()) {
    if (!ready_ && !recover()) return {Error::Recovery, 0xFF};
    // Unexpected pre-command bytes are evidence of a dirty stream. Refuse this
    // scan and recover, instead of silently assigning them to the next command.
    if (stream_.available() > 0) return fail(Error::DirtyInput);
  }

  const uint32_t start = now(); // one absolute deadline for the whole exchange
  uint8_t header[9] = {0xEF, 0x01,
    static_cast<uint8_t>(config_.address >> 24),
    static_cast<uint8_t>(config_.address >> 16),
    static_cast<uint8_t>(config_.address >> 8),
    static_cast<uint8_t>(config_.address), 0x01, 0, uint8_t(size + 2)};
  uint16_t sum = 1 + size + 2;
  for (uint8_t b : header)
    if (stream_.write(b) != 1) return fail(Error::Write);
  for (uint8_t i = 0; i < size; ++i) {
    sum += command[i];
    if (stream_.write(command[i]) != 1) return fail(Error::Write);
  }
  if (stream_.write(uint8_t(sum >> 8)) != 1 ||
      stream_.write(uint8_t(sum)) != 1) return fail(Error::Write);

  uint8_t used = 0;
  uint8_t total = 9;
  while (used < total) {
    if (age(start) >= config_.timeoutMs) return fail(Error::Timeout);
    if (stream_.available() <= 0) { delay(1); continue; }
    int b = stream_.read();
    if (b < 0) { delay(1); continue; }
    frame[used++] = static_cast<uint8_t>(b);
    // Refuse at the first framing deviation; do not scan forward for a header.
    if (used <= 6 && frame[used - 1] != header[used - 1])
      return fail(Error::Framing);
    if (used == 7 && frame[6] != 0x07) return fail(Error::Framing);
    if (used == 9) {
      const uint16_t length = word(frame[7], frame[8]);
      if (length < 3 || length > 7) return fail(Error::Framing);
      total = static_cast<uint8_t>(9 + length);
    }
  }
  // A Stream implementation (or task scheduling) may advance the clock while
  // reading the last byte. Finishing the buffer must not bypass the deadline.
  if (age(start) >= config_.timeoutMs) return fail(Error::Timeout);
  sum = 0;
  for (uint8_t i = 6; i < total - 2; ++i) sum += frame[i];
  if (checkChecksum() && sum != word(frame[total - 2], frame[total - 1]))
    return fail(Error::Checksum);

  const uint8_t payloadSize = total - 11;
  const uint8_t status = frame[9];
  if (checkSchema()) {
    // Search OK: status + ID + score. Search errors: compact status or the
    // padded error shape used in the original harness. Both only refuse.
    // Capture/convert: exactly one status byte, for success and failure.
    const bool shape = command[0] == config_.searchCommand
        ? (status == 0 ? payloadSize == 5 :
           (status == 0x09 && config_.notFoundPayloadBytes != 0
             ? payloadSize == config_.notFoundPayloadBytes
             : (payloadSize == 1 || payloadSize == 5)))
        : payloadSize == 1;
    if (!shape) return fail(Error::Schema);
  }
  if (checkHygiene() && stream_.available() > 0) return fail(Error::Trailing);
  // Unknown nonzero statuses also refuse; none can open the decision gate.
  return {status == 0 ? Error::None : Error::Sensor, status};
}

Status Fingerprint::capture() {
  stage_ = Stage::Idle;
  const uint8_t command[] = {0x01};
  uint8_t frame[16] = {};
  Status status = exchange(command, sizeof(command), frame);
  if (status.ok()) stage_ = Stage::Captured;
  return status;
}

Status Fingerprint::convert() {
  if (stage_ != Stage::Captured) return fail(Error::Sequence);
  stage_ = Stage::Idle;
  const uint8_t command[] = {0x02, 0x01};
  uint8_t frame[16] = {};
  Status status = exchange(command, sizeof(command), frame);
  if (status.ok()) stage_ = Stage::Converted;
  return status;
}

Decision Fingerprint::search() {
  if (stage_ != Stage::Converted) return {fail(Error::Sequence)};
  stage_ = Stage::Idle;
  const uint8_t command[] = {config_.searchCommand, 0x01, 0, 0,
    static_cast<uint8_t>(config_.capacity >> 8),
    static_cast<uint8_t>(config_.capacity)};
  uint8_t frame[16] = {};
  Decision result;
  result.status = exchange(command, sizeof(command), frame);
  if (!result.status.ok()) return result;
  const uint16_t id = word(frame[10], frame[11]);
  if (checkGate() && (id >= config_.capacity ||
      (config_.isOccupied && !config_.isOccupied(id))))
    return {fail(Error::Range)};
  result.id = id;
  result.score = word(frame[12], frame[13]);
  return result;
}

Decision Fingerprint::scan() {
  Status status = capture();
  if (!status.ok()) return {status};
  status = convert();
  if (!status.ok()) return {status};
  return search();
}
} // namespace failsafe
