#pragma once
#include "Arduino.h"
#include <algorithm>
#include <deque>
#include <functional>
#include <vector>

using Bytes = std::vector<uint8_t>;

// ---------------------------------------------------------------------------
// Reply frames (format from the R503 datasheet; to be checked against
// captured frames in the hardware profiling step)
// ---------------------------------------------------------------------------
static inline Bytes ackFrame(const Bytes &payload) {
  Bytes f = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x07};
  uint16_t len = payload.size() + 2; // payload + 2 checksum bytes
  f.push_back(len >> 8);
  f.push_back(len & 0xFF);
  uint16_t sum = 0x07 + (len >> 8) + (len & 0xFF);
  for (uint8_t b : payload) {
    f.push_back(b);
    sum += b;
  }
  f.push_back(sum >> 8);
  f.push_back(sum & 0xFF);
  return f;
}

static const uint16_t TRUE_ID = 5;
static const uint16_t TRUE_SCORE = 120;

// getImage OK and image2Tz OK replies are byte-identical:
// EF 01 FF FF FF FF 07 00 03 00 00 0A
static inline Bytes statusOnly(uint8_t st) { return ackFrame({st}); }
static inline Bytes searchMatch() {
  return ackFrame({0x00, TRUE_ID >> 8, TRUE_ID & 0xFF, TRUE_SCORE >> 8,
                   TRUE_SCORE & 0xFF});
}
static inline Bytes searchNotFound() { return ackFrame({0x09, 0, 0, 0, 0}); }

// ---------------------------------------------------------------------------
// Sensor emulator
// ---------------------------------------------------------------------------
struct Reply {
  Bytes bytes;       // empty = reply lost
  uint32_t delay_ms; // processing time before the reply is sent
  uint32_t gap_ms = 0; // optional per-byte spacing; default preserves old model
  Reply(Bytes bytes, uint32_t delay_ms, uint32_t gap_ms = 0)
      : bytes(bytes), delay_ms(delay_ms), gap_ms(gap_ms) {}
};

// What the sensor does with a command that arrives while it is still busy.
// Not known for the R503-S; both are run.
enum class Busy { Queue, Drop };

class SensorEmu : public HardwareSerial {
public:
  std::function<Reply(uint8_t cmd)> responder;
  Busy busy = Busy::Queue;
  unsigned commands = 0, txBytes = 0, rxBytes = 0;

  size_t write(uint8_t b) override {
    txBytes++;
    tx.push_back(b);
    if (tx.size() >= 9 && tx.size() == 9u + ((tx[7] << 8) | tx[8])) {
      onCommand(tx[9]);
      tx.clear();
    }
    return 1;
  }
  int available() override {
    int n = 0;
    for (auto &p : rx) {
      if (p.first > g_now_ms)
        break;
      n++;
    }
    return n;
  }
  int read() override {
    if (rx.empty() || rx.front().first > g_now_ms)
      return -1;
    int b = rx.front().second;
    rx.pop_front();
    rxBytes++;
    return b;
  }
  // Bytes already waiting in the host's RX buffer (e.g. a stale reply).
  void inject(const Bytes &b, uint32_t at, uint32_t gap = 0) {
    for (uint8_t x : b) {
      rx.push_back({at, x});
      at += gap;
    }
  }

private:
  std::deque<std::pair<uint32_t, uint8_t>> rx; // (arrival time, byte)
  Bytes tx;
  uint32_t busyUntil = 0;

  void onCommand(uint8_t cmd) {
    commands++;
    if (busy == Busy::Drop && g_now_ms < busyUntil)
      return; // ignored while busy: no reply
    Reply r = responder(cmd);
    uint32_t ready = std::max(g_now_ms, busyUntil) + r.delay_ms;
    busyUntil = ready + (r.bytes.empty() ? 0 : (r.bytes.size() - 1) * r.gap_ms);
    if (!rx.empty())
      ready = std::max(ready, rx.back().first); // UART is FIFO
    inject(r.bytes, ready, r.gap_ms);
  }
};

