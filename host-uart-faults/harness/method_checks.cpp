// Safety/liveness properties of the production build, without ablation switches.
#include "FailSafeFingerprint.h"
#include "SensorModel.h"
#include <cassert>
#include <cstdio>
#include <limits>

uint32_t g_now_ms = 0;
using failsafe::Error;

static failsafe::Config config() {
  failsafe::Config c;
  c.capacity = 163;
  return c;
}
static void nominal(SensorEmu &emu) {
  emu.responder = [](uint8_t cmd) -> Reply {
    return {cmd == 0x1B ? searchMatch() : statusOnly(0), 50};
  };
}
static void denied(const failsafe::Decision &d, Error expected) {
  assert(!d.accepted() && d.id == 0xFFFF && d.score == 0);
  assert(d.status.error == expected);
}

class Flood : public Stream {
public:
  bool flooding = true;
  unsigned writes = 0;
  int available() override { return flooding ? 1 : 0; }
  int read() override { return flooding ? 0xEF : -1; }
  size_t write(uint8_t) override { ++writes; return 1; }
};
class BrokenWrite : public Stream {
public:
  int available() override { return 0; }
  int read() override { return -1; }
  size_t write(uint8_t) override { return 0; }
};
class DelayedLastRead : public SensorEmu {
public:
  int read() override {
    int b = SensorEmu::read();
    if (rxBytes == 40) delay(1000); // 12 + 12 + 16 bytes, final search byte
    return b;
  }
};

int main() {
  unsigned groups = 0;
  auto pass = [&](const char *name) { ++groups; printf("PASS %s\n", name); };
  {
    // Sequence violations cannot produce an accept or even issue a command.
    SensorEmu emu;
    nominal(emu);
    failsafe::Fingerprint method(emu, config());
    denied(method.search(), Error::Sequence);
    assert(emu.commands == 0);
    assert(method.capture().ok());
    denied(method.search(), Error::Sequence);
    assert(emu.commands == 1);
    auto success = method.scan();
    assert(success.accepted() && success.id == 5 && success.score == 120);
    denied(method.search(), Error::Sequence); // same match cannot be consumed twice
    pass("sequence gate and single use of converted image");
  }
  {
    SensorEmu emu;
    nominal(emu);
    failsafe::Fingerprint method(emu, config());
    assert(method.scan().accepted());
    emu.responder = [](uint8_t) -> Reply { return {{}, 0}; };
    denied(method.scan(), Error::Timeout);
    // Only capture was sent; conversion/search must not run after a fault.
    assert(emu.commands == 4);
    nominal(emu);
    assert(method.scan().accepted());
    pass("success then failure clears decision; next scan recovers");
  }
  {
    for (uint8_t stage : {0x01, 0x02, 0x1B}) {
      for (const char *kind : {"lost", "short", "checksum", "wrong-shape"}) {
        SensorEmu emu;
        emu.responder = [=](uint8_t cmd) -> Reply {
          Bytes b = cmd == 0x1B ? searchMatch() : statusOnly(0);
          if (cmd == stage) {
            if (kind[0] == 'l') b.clear();
            if (kind[0] == 's') b.pop_back();
            if (kind[0] == 'c') b.back() ^= 1;
            if (kind[0] == 'w') b = cmd == 0x1B ? statusOnly(0) : searchMatch();
          }
          return {b, 50};
        };
        failsafe::Fingerprint method(emu, config());
        auto d = method.scan();
        assert(!d.accepted() && d.id == 0xFFFF && d.score == 0);
        assert(emu.commands == (stage == 1 ? 1u : stage == 2 ? 2u : 3u));
      }
    }
    pass("lost/truncated/corrupt/wrong-shape responses abort at each stage (12 cases)");
  }
  {
    // Recovery must be bounded under continuous input and inhibit TX until quiet.
    Flood stream;
    failsafe::Fingerprint method(stream, config());
    uint32_t start = g_now_ms;
    denied(method.scan(), Error::Recovery);
    assert(g_now_ms - start == 2000 && stream.writes == 0);
    stream.flooding = false;
    start = g_now_ms;
    assert(method.recover());
    assert(g_now_ms - start == 1200 && stream.writes == 0);
    pass("continuous RX bounded at 2000 ms; no commands until recovery succeeds");
  }
  {
    SensorEmu emu;
    nominal(emu);
    failsafe::Fingerprint method(emu, config());
    assert(method.recover());
    emu.inject(statusOnly(0), g_now_ms);
    denied(method.scan(), Error::DirtyInput);
    assert(emu.commands == 0);
    assert(method.scan().accepted());
    pass("pre-command stale bytes refuse without TX, then clean scan succeeds");
  }
  {
    SensorEmu emu;
    nominal(emu);
    failsafe::Fingerprint method(emu, config());
    assert(method.capture().ok());
    assert(method.recover());
    assert(method.convert().error == Error::Sequence);
    pass("explicit recovery invalidates a partial scan");
  }
  {
    for (unsigned invalid : {0u, 1u, 2u, 3u}) {
      SensorEmu emu;
      nominal(emu);
      auto c = config();
      if (invalid == 0) c.capacity = 0;
      if (invalid == 1) c.timeoutMs = 0;
      if (invalid == 2) c.recoveryLimitMs = c.recoveryGuardMs;
      if (invalid == 3) c.timeoutMs = 0x80000000;
      failsafe::Fingerprint method(emu, c);
      denied(method.scan(), Error::Configuration);
      assert(emu.commands == 0);
    }
    pass("invalid profiles inhibit all commands (4 cases)");
  }
  {
    SensorEmu emu;
    auto c = config();
    c.address = 0x12345678;
    emu.responder = [=](uint8_t cmd) -> Reply {
      Bytes b = cmd == 0x1B ? searchMatch() : statusOnly(0);
      b[2] = 0x12; b[3] = 0x34; b[4] = 0x56; b[5] = 0x78;
      return {b, 50};
    };
    failsafe::Fingerprint method(emu, c);
    assert(method.scan().accepted());
    pass("non-default full address");
  }
  {
    for (uint16_t id : {0, 5, 162, 163, 65535}) {
      SensorEmu emu;
      emu.responder = [=](uint8_t cmd) -> Reply {
        return {cmd == 0x1B ? ackFrame({0, uint8_t(id >> 8), uint8_t(id), 0, 120})
                           : statusOnly(0), 50};
      };
      failsafe::Fingerprint method(emu, config());
      auto d = method.scan();
      if (id < 163) assert(d.accepted() && d.id == id);
      else denied(d, Error::Range);
    }
    pass("zero-based capacity boundaries (5 cases)");
  }
  {
    auto c = config();
    c.isOccupied = [](uint16_t id) { return id == 5; };
    SensorEmu emu;
    nominal(emu);
    failsafe::Fingerprint method(emu, c);
    assert(method.scan().accepted());
    emu.responder = [](uint8_t cmd) -> Reply {
      return {cmd == 0x1B ? ackFrame({0, 0, 4, 0, 121}) : statusOnly(0), 50};
    };
    denied(method.scan(), Error::Range);
    emu.responder = [](uint8_t cmd) -> Reply {
      return {cmd == 0x1B ? ackFrame({0, 0, 5, 0, 4}) : statusOnly(0), 50};
    };
    assert(method.scan().accepted()); // same occupied ID collision is undetectable
    pass("optional occupied-slot map narrows faults but cannot authenticate a match");
  }
  {
    // Recovery and a reply timeout must both work across uint32 millis rollover.
    g_now_ms = std::numeric_limits<uint32_t>::max() - 500;
    SensorEmu emu;
    nominal(emu);
    failsafe::Fingerprint method(emu, config());
    uint32_t start = g_now_ms;
    assert(method.recover() && g_now_ms - start == 1200);
    assert(method.scan().accepted());
    g_now_ms = std::numeric_limits<uint32_t>::max() - 500;
    emu.responder = [](uint8_t) -> Reply { return {{}, 0}; };
    start = g_now_ms;
    denied(method.scan(), Error::Timeout);
    assert(g_now_ms - start == 2200);
    pass("recovery and absolute timeout across clock rollover");
  }
  {
    for (Busy busy : {Busy::Queue, Busy::Drop}) {
      for (uint8_t stage : {0x01, 0x02, 0x1B}) {
        SensorEmu emu;
        emu.busy = busy;
        bool used = false, enrolled = true;
        emu.responder = [&](uint8_t cmd) -> Reply {
          uint32_t wait = 50;
          if (!used && cmd == stage) { used = true; wait = 1100; }
          return {cmd == 0x1B ? (enrolled ? searchMatch() : searchNotFound())
                             : statusOnly(0), wait};
        };
        failsafe::Fingerprint method(emu, config());
        denied(method.scan(), Error::Timeout);
        for (unsigned i = 0; i < 8; ++i) {
          enrolled = i % 2 != 0;
          auto d = method.scan();
          if (enrolled) assert(d.accepted() && d.id == 5);
          else denied(d, Error::Sensor);
        }
      }
    }
    pass("late reply at all stages, queue/drop: 8 correct following scans with zero idle (6 cases)");
  }
  {
    for (uint32_t arrival : {999u, 1000u}) {
      SensorEmu emu;
      emu.responder = [=](uint8_t cmd) -> Reply {
        return {cmd == 0x1B ? searchMatch() : statusOnly(0), arrival};
      };
      failsafe::Fingerprint method(emu, config());
      auto d = method.scan();
      if (arrival == 999) assert(d.accepted());
      else denied(d, Error::Timeout);
    }
    pass("absolute deadline: 999 ms accepted, 1000 ms refused");
  }
  {
    // Admitted synthetic success corpus; not a replacement for hardware replay.
    for (uint16_t id = 0; id < 163; ++id) {
      for (uint16_t score : {0, 1, 120, 65535}) {
        SensorEmu emu;
        emu.responder = [=](uint8_t cmd) -> Reply {
          return {cmd == 0x1B ? ackFrame({0, uint8_t(id >> 8), uint8_t(id),
                                        uint8_t(score >> 8), uint8_t(score)})
                             : statusOnly(0), 50};
        };
        failsafe::Fingerprint method(emu, config());
        auto d = method.scan();
        assert(d.accepted() && d.id == id && d.score == score);
      }
    }
    pass("652 synthetic clean replies: every admitted ID at four score boundaries");
  }
  {
    DelayedLastRead emu;
    nominal(emu);
    failsafe::Fingerprint method(emu, config());
    denied(method.scan(), Error::Timeout);
    pass("last-byte read cannot bypass the absolute deadline");
  }
  {
    BrokenWrite stream;
    failsafe::Fingerprint method(stream, config());
    denied(method.scan(), Error::Write);
    pass("failed write cannot produce a decision");
  }
  printf("%u production property groups passed (ASan/UBSan).\n", groups);
}
