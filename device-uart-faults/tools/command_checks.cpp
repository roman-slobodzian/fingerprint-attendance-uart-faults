// Additional host regression for the measured device's standard search opcode.
#include "FailSafeFingerprint.h"
#include "SensorModel.h"
#include <cassert>
#include <cstdio>
uint32_t g_now_ms=0;
int main() {
  for(uint16_t id: {uint16_t(0),uint16_t(5),uint16_t(149),uint16_t(150)}) {
    SensorEmu emu; unsigned searches=0;
    emu.responder=[&](uint8_t cmd)->Reply {
      if(cmd==4) { ++searches; return {ackFrame({0,uint8_t(id>>8),uint8_t(id),0,120}),5}; }
      assert(cmd==1 || cmd==2); return {statusOnly(0),5};
    };
    failsafe::Config c; c.capacity=150; c.searchCommand=4;
    failsafe::Fingerprint subject(emu,c); auto d=subject.scan();
    assert(searches==1 && emu.txBytes==42);
    assert(d.accepted()==(id<150));
    if(id<150) assert(d.id==id);
    else assert(d.id==0xFFFF && d.status.error==failsafe::Error::Range);
  }
  for(uint8_t status: {uint8_t(7),uint8_t(9),uint8_t(0x24),uint8_t(0xFC)}) {
    SensorEmu emu;
    emu.responder=[&](uint8_t cmd)->Reply { return {statusOnly(cmd==4?status:0),5}; };
    failsafe::Config c; c.capacity=150; c.searchCommand=4;
    failsafe::Fingerprint subject(emu,c); auto d=subject.scan();
    assert(!d.accepted() && d.id==0xFFFF && d.status.error==failsafe::Error::Sensor && d.status.sensorStatus==status);
  }
  SensorEmu emu; failsafe::Config c; c.capacity=150; c.searchCommand=0x0D;
  failsafe::Fingerprint subject(emu,c); auto d=subject.scan();
  assert(d.status.error==failsafe::Error::Configuration && emu.commands==0);
  for(bool padded: {false,true}) {
    SensorEmu sensor;
    sensor.responder=[&](uint8_t cmd)->Reply {
      return {cmd==4 ? (padded?ackFrame({9,1,28,0,8}):statusOnly(9)) : statusOnly(0),5};
    };
    failsafe::Config measured; measured.capacity=150; measured.searchCommand=4;
    measured.notFoundPayloadBytes=5;
    failsafe::Fingerprint f(sensor,measured); auto refusal=f.scan();
    assert(!refusal.accepted() && refusal.id==0xFFFF);
    assert(refusal.status.error==(padded?failsafe::Error::Sensor:failsafe::Error::Schema));
  }
  std::puts("PASS standard 0x04 search, capacity boundaries, compact refusals, invalid opcode/no TX");
}
