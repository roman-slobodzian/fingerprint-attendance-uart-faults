// Host fault-injection harness for Adafruit_Fingerprint drivers.
//
// The unmodified driver talks to SensorEmu, a scripted stand-in for the
// GROW R503-S on a virtual clock. Part A feeds one faulted reply to
// fingerFastSearch(); Part B replays the scan sequence of the original
// firmware's lib/SystemLogic/States.cpp with one late or lost reply.
//
// Build: see ../run.sh (compiled once per driver with -DDRIVER_NAME).

#include "Subject.h"
#include "Arduino.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#ifndef DRIVER_NAME
#define DRIVER_NAME "unknown"
#endif

uint32_t g_now_ms = 0;

#include "SensorModel.h"

// ---------------------------------------------------------------------------
// Part A: one faulted reply to fingerFastSearch()
// ---------------------------------------------------------------------------
enum Cls { CORRECT, SAFE_FAIL, WRONG_ID, FALSE_ACCEPT };

struct Outcome {
  Cls cls;
  uint8_t code;
  uint16_t id;
  bool nextMisread; // the following command got something other than its reply
  uint32_t elapsed;
  unsigned commands;
  std::string reason;
};

static FILE *raw = nullptr;
static FILE *scanRaw = nullptr;
static std::string group;
static std::string hex(const Bytes &bytes) {
  std::string result;
  for (uint8_t b : bytes) {
    char digit[3];
    snprintf(digit, sizeof(digit), "%02X", b);
    result += digit;
  }
  return result;
}

static Outcome runSearch(const Bytes &stale, const Bytes &reply,
                         uint32_t replyDelay, bool truthMatch, uint32_t gap = 0,
                         uint16_t expectedId = TRUE_ID) {
  g_now_ms = 10000;
  SensorEmu emu;
  bool following = false;
  emu.responder = [&](uint8_t cmd) -> Reply {
    if (cmd == FINGERPRINT_HISPEEDSEARCH) {
      return {reply, replyDelay, gap};
    }
    return {statusOnly(following ? FINGERPRINT_NOFINGER : FINGERPRINT_OK), 50};
  };
  Subject finger((Stream *)&emu);
  // Driver fields are otherwise uninitialized on an early error return. Do not
  // read indeterminate host memory when recording a refused result.
  finger.fingerID = 0xFFFF;
  finger.confidence = 0;
  // Prime the same capture/convert sequence for every subject. The fault still
  // affects search only. This also exercises the method's sequencing gate.
  assert(finger.getImage() == FINGERPRINT_OK);
  assert(finger.image2Tz() == FINGERPRINT_OK);
  if (!stale.empty())
    emu.inject(stale, g_now_ms);

  Outcome o;
  uint32_t start = g_now_ms;
  unsigned commandsBefore = emu.commands;
  o.code = finger.fingerFastSearch();
  o.id = finger.fingerID;
  o.elapsed = g_now_ms - start;
  o.commands = emu.commands - commandsBefore;
#ifdef METHOD_VARIANT
  o.reason = finger.reason();
  if (o.code != FINGERPRINT_OK) {
    assert(o.id == 0xFFFF);
    assert(finger.confidence == 0);
  }
#else
  o.reason = "driver-code";
#endif
  // The firmware accepts on FINGERPRINT_OK alone (confidence and ID range
  // are not checked), so classification uses the return code and the ID.
  if (o.code == FINGERPRINT_OK)
    o.cls = !truthMatch ? FALSE_ACCEPT : (o.id == expectedId ? CORRECT : WRONG_ID);
  else
    o.cls = truthMatch ? SAFE_FAIL : CORRECT;

  following = true;
  delay(3000); // UI delay in the firmware; late bytes arrive meanwhile
  o.nextMisread = finger.getImage() != FINGERPRINT_NOFINGER;
  if (raw) fprintf(raw, "%s\t%s\t%d\t%u\t%s\t%s\t%u\t%u\t%d\t%u\t%u\t%d\t%s\t%u\t%u\n",
      DRIVER_NAME, group.c_str(), truthMatch, expectedId, hex(stale).c_str(), hex(reply).c_str(),
      replyDelay, gap, int(o.cls), o.code, o.id, o.nextMisread, o.reason.c_str(),
      o.elapsed, o.commands);
  return o;
}

struct Tally {
  int n = 0, correct = 0, safeFail = 0, wrongId = 0, falseAccept = 0,
      nextMisread = 0;
  std::set<uint16_t> badIds;
  void add(const Outcome &o) {
    n++;
    switch (o.cls) {
    case CORRECT: correct++; break;
    case SAFE_FAIL: safeFail++; break;
    case WRONG_ID: wrongId++; badIds.insert(o.id); break;
    case FALSE_ACCEPT: falseAccept++; badIds.insert(o.id); break;
    }
    nextMisread += o.nextMisread;
  }
};

static std::string idList(const std::set<uint16_t> &ids) {
  if (ids.empty())
    return "";
  std::string s;
  int k = 0;
  for (uint16_t id : ids) {
    if (k++ == 6) {
      s += ", …(" + std::to_string(ids.size()) + " distinct)";
      break;
    }
    s += (s.empty() ? "" : ", ") + std::to_string(id);
  }
  return s;
}

static void row(const std::string &name, const Tally &t) {
  printf("| %s | %d | %d | %d | %d | %d | %d | %s |\n", name.c_str(), t.n,
         t.correct, t.safeFail, t.wrongId, t.falseAccept, t.nextMisread,
         idList(t.badIds).c_str());
}

static const char *fieldOf(int i) {
  if (i < 2) return "start code";
  if (i < 6) return "address";
  if (i == 6) return "packet type";
  if (i < 9) return "length";
  if (i == 9) return "status";
  if (i < 12) return "template ID";
  if (i < 14) return "score";
  return "checksum";
}

static void partA() {
  printf("## Part A: one faulted reply to fingerFastSearch()\n\n");
  printf("Truth \"match\" = enrolled finger, ID %u; truth \"not found\" = "
         "unregistered finger.\n\n",
         TRUE_ID);
  printf("| Scenario | n | Correct | Safe fail (false reject) | WRONG ID "
         "accepted | FALSE ACCEPT | Next reply misread | Accepted bad IDs |\n");
  printf("|---|---|---|---|---|---|---|---|\n");

  const Bytes none;
  for (int truth = 1; truth >= 0; truth--) {
    const char *t = truth ? "match" : "not found";
    Bytes good = truth ? searchMatch() : searchNotFound();
    auto one = [&](const std::string &name, const Bytes &stale,
                   const Bytes &reply, uint32_t d) {
      Tally x;
      group = name;
      x.add(runSearch(stale, reply, d, truth));
      row(name + " — " + t, x);
    };
    one("Control: genuine reply", none, good, 50);
    one("Lost reply", none, Bytes(), 0);
    one("Late reply (1100 ms > 1000 ms timeout)", none, good, 1100);
    one("Stale status-only reply (getImage/image2Tz OK) read first", statusOnly(0), good, 50);
  }

  for (int truth = 1; truth >= 0; truth--) {
    const char *t = truth ? "match" : "not found";
    Bytes good = truth ? searchMatch() : searchNotFound();
    Tally trunc, dropped, noise, bit1, bit2;
    for (size_t k = 1; k < good.size(); k++)
      { group = "truncated"; trunc.add(runSearch(Bytes(), Bytes(good.begin(), good.begin() + k), 50, truth)); }
    for (size_t j = 0; j < good.size(); j++) {
      Bytes b = good;
      b.erase(b.begin() + j);
      group = "dropped-byte";
      dropped.add(runSearch(Bytes(), b, 50, truth));
    }
    for (int v = 0; v < 256; v++) {
      Bytes b = good;
      b.insert(b.begin(), (uint8_t)v);
      group = "noise-prefix";
      noise.add(runSearch(Bytes(), b, 50, truth));
    }
    int nbits = good.size() * 8;
    for (int i = 0; i < nbits; i++) {
      Bytes b = good;
      b[i / 8] ^= 1 << (i % 8);
      group = "single-bit";
      bit1.add(runSearch(Bytes(), b, 50, truth));
      for (int j = i + 1; j < nbits; j++) {
        Bytes c = b;
        c[j / 8] ^= 1 << (j % 8);
        group = "double-bit";
        bit2.add(runSearch(Bytes(), c, 50, truth));
      }
    }
    row(std::string("Truncated reply (1..15 bytes) — ") + t, trunc);
    row(std::string("One byte dropped mid-frame — ") + t, dropped);
    row(std::string("One noise byte before reply (0x00..0xFF) — ") + t, noise);
    row(std::string("Single-bit flip (all 128) — ") + t, bit1);
    row(std::string("Double-bit flip (all 8128) — ") + t, bit2);
  }

  printf("\n### Single-bit flips by field\n\n");
  printf("| Field | Truth | n | Correct | Safe fail | WRONG ID | FALSE ACCEPT "
         "| Next reply misread | Accepted bad IDs |\n");
  printf("|---|---|---|---|---|---|---|---|---|\n");
  for (int truth = 1; truth >= 0; truth--) {
    Bytes good = truth ? searchMatch() : searchNotFound();
    std::map<std::string, Tally> byField;
    std::vector<std::string> order;
    for (int i = 0; i < (int)good.size() * 8; i++) {
      Bytes b = good;
      b[i / 8] ^= 1 << (i % 8);
      std::string f = fieldOf(i / 8);
      group = "single-bit-field:" + f;
      if (!byField.count(f))
        order.push_back(f);
      byField[f].add(runSearch(Bytes(), b, 50, truth));
    }
    for (auto &f : order) {
      const Tally &x = byField[f];
      printf("| %s | %s | %d | %d | %d | %d | %d | %d | %s |\n", f.c_str(),
             truth ? "match" : "not found", x.n, x.correct, x.safeFail,
             x.wrongId, x.falseAccept, x.nextMisread, idList(x.badIds).c_str());
    }
  }
}

// ---------------------------------------------------------------------------
// Part B: firmware scan sequence with one late or lost reply
// ---------------------------------------------------------------------------
struct FwSim {
  SensorEmu emu;
  Subject finger{(Stream *)&emu};
  bool enrolled = true;
  uint8_t faultCmd = 0;
  std::string faultKind; // "", "late", "lost"
  bool faultUsed = false;

  FwSim(Busy b, uint8_t cmd, const std::string &kind)
      : faultCmd(cmd), faultKind(kind) {
    finger.fingerID = 0xFFFF;
    finger.confidence = 0;
    emu.busy = b;
    emu.responder = [this](uint8_t c) { return respond(c); };
  }

  Reply respond(uint8_t cmd) {
    Bytes b = statusOnly(0x00); // getImage: finger present; image2Tz: OK
    if (cmd == FINGERPRINT_HISPEEDSEARCH)
      b = enrolled ? searchMatch() : searchNotFound();
    uint32_t d = 50;
    if (!faultUsed && cmd == faultCmd && !faultKind.empty()) {
      faultUsed = true;
      if (faultKind == "late")
        d = 1100;
      else
        b.clear(), d = 0;
    }
    return {b, d};
  }

  // Mirrors ScanningState::update and ProcessingState::update (States.cpp).
  std::string scan(bool isEnrolled) {
    enrolled = isEnrolled;
    std::string who = isEnrolled ? "E" : "U";
    int tries = 0;
    while (true) {
      uint8_t capture = finger.getImage();
      if (capture == FINGERPRINT_OK) break;
#ifdef METHOD_VARIANT
      // The method aborts a scan on a transport fault. Only a checked no-finger
      // reply may be polled; this is also the required firmware integration.
      if (capture != FINGERPRINT_NOFINGER)
        return who + (isEnrolled ? ":rej" : ":ok");
#endif
      if (++tries > 20)
        return who + ":stuck";
    }
    if (finger.image2Tz() != FINGERPRINT_OK) {
      delay(1000); // "Bad Image"
      return who + (isEnrolled ? ":rej" : ":ok");
    }
    uint8_t r = finger.fingerFastSearch();
    uint16_t id = finger.fingerID;
    delay(2000); // "Success" / "Denied"
    if (r != FINGERPRINT_OK)
      return who + (isEnrolled ? ":rej" : ":ok");
    if (!isEnrolled)
      return who + ":FA#" + std::to_string(id);
    return who + (id == TRUE_ID ? ":ok" : ":WRONG#" + std::to_string(id));
  }
};

static void partB() {
  printf("\n## Part B: firmware scan sequence (States.cpp) with one fault in "
         "scan 1\n\n");
  printf("Scan 1 = enrolled finger (E, ID %u); scans 2–9 alternate "
         "unregistered (U) and enrolled. ok = correct decision, rej = enrolled "
         "finger refused (safe), FA#n = unregistered finger accepted as ID n, "
         "WRONG#n = enrolled finger logged as ID n. Nominal reply time 50 ms; "
         "3 s idle between scans.\n\n",
         TRUE_ID);
  printf("| Fault in scan 1 | Busy sensor | Scans 1–9 | Unsafe in 2–9 |\n");
  printf("|---|---|---|---|\n");
  struct Sc {
    const char *name;
    uint8_t cmd;
    const char *kind;
  } scs[] = {
      {"none", 0, ""},
      {"getImage reply lost", FINGERPRINT_GETIMAGE, "lost"},
      {"image2Tz reply lost", FINGERPRINT_IMAGE2TZ, "lost"},
      {"search reply lost", FINGERPRINT_HISPEEDSEARCH, "lost"},
      {"getImage reply late (1100 ms)", FINGERPRINT_GETIMAGE, "late"},
      {"image2Tz reply late (1100 ms)", FINGERPRINT_IMAGE2TZ, "late"},
      {"search reply late (1100 ms)", FINGERPRINT_HISPEEDSEARCH, "late"},
  };
  for (auto &sc : scs) {
    for (Busy b : {Busy::Queue, Busy::Drop}) {
      g_now_ms = 10000;
      FwSim sim(b, sc.cmd, sc.kind);
      std::string seq;
      int unsafe = 0;
      for (int i = 0; i < 9; i++) {
        uint32_t start = g_now_ms;
        unsigned commandsBefore = sim.emu.commands;
        std::string r = sim.scan(i == 0 || i % 2 == 0);
        if (scanRaw) fprintf(scanRaw, "%s\t%s\t%s\t%d\t%d\t%s\t%u\t%u\t%u\n",
            DRIVER_NAME, sc.name, b == Busy::Queue ? "queues" : "drops", i + 1,
            i == 0 || i % 2 == 0, r.c_str(), start, g_now_ms - start,
            sim.emu.commands - commandsBefore);
        if (i > 0 && (r.find("FA#") != std::string::npos ||
                      r.find("WRONG#") != std::string::npos))
          unsafe++;
        seq += (seq.empty() ? "" : " ") + r;
        delay(3000);
      }
      printf("| %s | %s | %s | %d/8 |\n", sc.name,
             b == Busy::Queue ? "queues" : "drops", seq.c_str(), unsafe);
    }
  }
}

// ---------------------------------------------------------------------------
// Part C: component-specific cases and deliberate residual counterexamples
// ---------------------------------------------------------------------------
static void partC() {
  printf("\n## Part C: boundary checks and residual limits\n\n");
  printf("Every row primes capture/convert, then faults search. Time covers "
         "search plus its immediate recovery, excluding startup quarantine. "
         "Class: 0 correct, 1 safe refusal, 2 wrong ID, 3 false accept.\n\n");
  printf("| Scenario | Truth | Class | Code | ID | Reason | Search ms | Commands | Next misread |\n");
  printf("|---|---|---|---|---|---|---|---|---|\n");
  auto one = [](const std::string &name, const Bytes &reply, bool truth = true,
                uint32_t delayMs = 50, uint32_t gap = 0, uint16_t expectedId = TRUE_ID) {
    group = "boundary:" + name;
    Outcome o = runSearch({}, reply, delayMs, truth, gap, expectedId);
    printf("| %s | %s | %d | %u | %u | %s | %u | %u | %d |\n", name.c_str(),
           truth ? "match" : "not-found", int(o.cls), o.code, o.id,
           o.reason.c_str(), o.elapsed, o.commands, o.nextMisread);
  };
  one("In-flight status-only OK (not pre-buffered)", statusOnly(0));
  for (int i = 2; i < 6; ++i) {
    Bytes b = searchMatch();
    b[i] = 0xFE;
    one("Wrong address byte " + std::to_string(i - 2), b);
  }
  for (uint16_t length : {0, 1, 2, 3, 4, 5, 6, 7, 8, 64, 255, 256, 65535}) {
    Bytes b = searchMatch();
    b[7] = length >> 8;
    b[8] = length & 0xFF;
    one("Declared length " + std::to_string(length), b);
  }
  for (int payload = 1; payload <= 7; ++payload)
    one("Checksummed OK payload bytes " + std::to_string(payload),
        ackFrame(Bytes(payload, 0)), true, 50, 0, 0);
  one("Compact not-found (status only)", statusOnly(9), false);
  one("Unknown nonzero sensor status", statusOnly(0x7E), false);
  one("ID at last valid slot 162", ackFrame({0, 0, 162, 0, 120}), true, 50, 0, 162);
  one("ID at capacity 163", ackFrame({0, 0, 163, 0, 120}));
  one("ID 65535", ackFrame({0, 255, 255, 0, 120}));
  Bytes trailing = searchMatch();
  trailing.push_back(0xAA);
  one("Trailing byte in same RX batch", trailing);
  one("Sensor restart text instead of ACK", {'R', '5', '0', '3'});
  one("Split reply, last byte at 950 ms", searchMatch(), true, 50, 60);
  one("Slow trickle, last byte after deadline", searchMatch(), true, 50, 100);
  one("Late reply inside recovery window (2100 ms)", searchMatch(), true, 2100);
  // 05 -> 04 and 78 -> 79 leave the protocol sum unchanged.
  Bytes balanced = searchMatch();
  balanced[11] ^= 1;
  balanced[13] ^= 1;
  one("RESIDUAL balanced ID/score bit flips", balanced);
  // Both sums = 9: 09 00 00 00 00 -> 00 00 05 00 04. Even an occupied-slot
  // policy admitting only ID 5 cannot reject this checksummed false match.
  Bytes collision = ackFrame({0, 0, 5, 0, 4});
  assert(collision[14] == searchNotFound()[14] && collision[15] == searchNotFound()[15]);
  one("RESIDUAL not-found corrupted to valid occupied ID 5", collision, false);
  one("RESIDUAL stale matching-shape reply replaces lost current reply",
      searchMatch(), false);
}

int main(int argc, char **argv) {
  if (argc > 1) {
    raw = fopen(argv[1], "w");
    assert(raw);
    fprintf(raw, "subject\tscenario\ttruth_match\texpected_id\tstale_hex\treply_hex\tdelay_ms\tgap_ms\tclass\tcode\tid\tnext_misread\treason\telapsed_ms\tcommands\n");
  }
  if (argc > 2) {
    scanRaw = fopen(argv[2], "w");
    assert(scanRaw);
    fprintf(scanRaw, "subject\tscenario\tbusy\tscan\ttruth_match\tresult\tstart_ms\telapsed_ms\tcommands\n");
  }
  printf("# Driver: %s\n\n", DRIVER_NAME);
  partA();
  partB();
  partC();
  if (raw) fclose(raw);
  if (scanRaw) fclose(scanRaw);
  return 0;
}
