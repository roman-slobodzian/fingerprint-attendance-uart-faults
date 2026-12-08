#pragma once

#include <Arduino.h>

// Small, synchronous adapter for the three commands used by the terminal.
// Own this Stream exclusively while scanning/recovering. No Adafruit dependency.
namespace failsafe {

enum class Error : uint8_t {
  None, Sensor, Timeout, Framing, Checksum, Schema, Range, DirtyInput,
  Trailing, Sequence, Configuration, Recovery, Write
};
const char *errorName(Error error);

struct Status {
  Error error = Error::None;
  uint8_t sensorStatus = 0xFF; // invalid until a complete checked reply exists
  Status(Error error = Error::None, uint8_t sensorStatus = 0xFF)
      : error(error), sensorStatus(sensorStatus) {}
  bool ok() const { return error == Error::None && sensorStatus == 0; }
};

struct Decision {
  Status status;
  uint16_t id = 0xFFFF;
  uint16_t score = 0;
  Decision(Status status = {}, uint16_t id = 0xFFFF, uint16_t score = 0)
      : status(status), id(id), score(score) {}
  bool accepted() const { return status.ok() && id != 0xFFFF; }
};

struct Config {
  uint32_t address = 0xFFFFFFFF;
  uint8_t searchCommand = 0x1B; // also 0x04; provision from module profile
  uint8_t notFoundPayloadBytes = 0; // 0: compact/padded; 5: measured R503-S
  // Provision from a trusted installation profile, not an unchecked UART reply.
  // Slots are zero based: [0, capacity). Zero disables scanning safely.
  uint16_t capacity = 0;
  uint32_t timeoutMs = 1000;
  // HOST EXPERIMENT VALUES ONLY. Profile the R503-S before device deployment.
  uint32_t recoveryGuardMs = 1200;
  uint32_t quietMs = 20;
  uint32_t recoveryLimitMs = 2000;
  bool (*isOccupied)(uint16_t id) = nullptr; // optional trusted local slot map
};

#ifdef FAILSAFE_TEST_ABLATION
// Deliberately unsafe test builds only; not present in the firmware API.
struct Checks {
  bool checksum = true;
  bool schema = true;
  bool gate = true;
  bool hygiene = true;
};
#endif

class Fingerprint {
public:
  Fingerprint(Stream &stream, const Config &config);
#ifdef FAILSAFE_TEST_ABLATION
  Fingerprint(Stream &stream, const Config &config, Checks checks);
#endif
  // A refusal/fault invalidates the sequence. Only capture -> convert -> search
  // can produce a Decision. No match ID is retained across calls.
  Status capture();
  Status convert();
  Decision search();
  Decision scan();

  // Discards bytes without sending commands. Bounded even under continuous
  // traffic. Failure leaves scanning inhibited; a later call can retry recovery.
  // Starting recovery also invalidates any partial scan.
  bool recover();

private:
  enum class Stage : uint8_t { Idle, Captured, Converted };
  Stream &stream_;
  Config config_;
  Stage stage_ = Stage::Idle;
  bool ready_ = false; // startup quarantine, too
#ifdef FAILSAFE_TEST_ABLATION
  Checks checks_;
#endif
  bool checkChecksum() const;
  bool checkSchema() const;
  bool checkGate() const;
  bool checkHygiene() const;
  bool validConfig() const;
  Status fail(Error error);
  Status exchange(const uint8_t *command, uint8_t size, uint8_t (&frame)[16]);
};
} // namespace failsafe
