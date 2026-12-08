// Host-only costs. Real CPU time includes the emulator and polling and is not
// an ESP32 validation-time measurement. Compile without sanitizers, at -Os.
#include "Arduino.h"
#include "SensorModel.h"
#ifdef COST_METHOD
#include "FailSafeFingerprint.h"
#else
#include "Adafruit_Fingerprint.h"
#endif
#include <cassert>
#include <chrono>
#include <cstdio>

uint32_t g_now_ms = 0;

int main() {
  SensorEmu emu;
  emu.responder = [](uint8_t cmd) -> Reply {
    return {cmd == 0x1B ? searchMatch() : statusOnly(0), 50};
  };
#ifdef COST_METHOD
  failsafe::Config config;
  config.capacity = 163;
  failsafe::Fingerprint finger(emu, config);
  auto scan = [&]() { auto d = finger.scan(); assert(d.accepted() && d.id == 5); };
#else
  Adafruit_Fingerprint finger(static_cast<Stream *>(&emu));
  auto scan = [&]() {
    assert(finger.getImage() == 0);
    assert(finger.image2Tz() == 0);
    assert(finger.fingerFastSearch() == 0 && finger.fingerID == 5);
  };
#endif
  printf("object_bytes\t%zu\n", sizeof(finger));
#ifdef COST_METHOD
  printf("config_bytes\t%zu\ndecision_bytes\t%zu\n", sizeof(config), sizeof(failsafe::Decision));
#endif
  scan();
  printf("startup_scan_virtual_ms\t%u\n", g_now_ms);
  uint32_t start = g_now_ms;
  unsigned tx = emu.txBytes, rx = emu.rxBytes;
  scan();
  printf("steady_scan_virtual_ms\t%u\n", g_now_ms - start);
  printf("steady_scan_tx_bytes\t%u\nsteady_scan_rx_bytes\t%u\n", emu.txBytes - tx, emu.rxBytes - rx);
  // Raw repetitions, no probabilistic fault interpretation. Wall-clock noise
  // is summarized from these samples by summarize.py.
  constexpr unsigned batch = 1000;
  for (unsigned sample = 0; sample < 21; ++sample) {
    auto before = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < batch; ++i) scan();
    auto after = std::chrono::steady_clock::now();
    double perScan = std::chrono::duration<double, std::micro>(after - before).count() / batch;
    printf("host_us_per_scan_%02u\t%.6f\n", sample, perScan);
  }
}
