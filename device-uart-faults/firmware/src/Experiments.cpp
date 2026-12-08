#include "Experiments.h"
#include "FaultStream.h"
#include "Subject.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
extern HardwareSerial sensor;
static void hex(const uint8_t *p,unsigned n) { for(unsigned i=0;i<n;++i) Serial.printf("%02x",p[i]); }
bool experiment(const String &s) {
  if(s.startsWith("W ")) {
    unsigned repeat=s.substring(2).toInt();
    if(FP_SUBJECT!=2 || repeat<1 || repeat>500) { Serial.println("{\"error\":\"live-args\"}"); return true; }
    FaultStream stream(sensor); Subject subject(&stream); subject.prepare();
    for(unsigned i=0;i<repeat;++i) {
      digitalWrite(2,LOW); uint32_t start=micros(); auto o=subject.scan();
      if(o.accepted) digitalWrite(2,HIGH);
      Serial.printf("{\"kind\":\"live-decision\",\"i\":%u,\"access_granted\":%s,\"id\":%u,\"score\":%u,\"reason\":\"%s\",\"code\":%u,\"elapsed_us\":%u,\"physical_rx_bytes\":%u,\"reply_hex\":\"",i,o.accepted?"true":"false",o.id,o.score,o.reason,o.code,micros()-start,stream.rxBytes);
      hex(stream.original,stream.originalSize); Serial.println("\"}");
      delay(o.accepted?500:50);
    }
    digitalWrite(2,LOW); Serial.println("{\"kind\":\"done\"}"); return true;
  }
  if(s.startsWith("T ")) {
    // T replay fault target repeat truth_match; target is command decimal.
    int replay,fault,target,repeat,match;
    if(sscanf(s.c_str(),"T %d %d %d %d %d",&replay,&fault,&target,&repeat,&match)!=5 ||
        repeat<1 || repeat>100 || fault<0 || fault>14) { Serial.println("{\"error\":\"test-args\"}"); return true; }
    FaultStream stream(sensor); stream.replay=replay; stream.replayMatch=match;
    stream.fault=FaultStream::Fault(fault); stream.target=target;
    Subject subject(&stream); subject.prepare();
    // The subject's synchronous call occupies exactly the same position as a
    // terminal state update before background work; this is a scheduling probe,
    // not a broker/UI measurement. The actual App integration is separate.
    uint32_t previous=micros();
    for(int i=0;i<repeat;++i) {
      stream.reset(); stream.replayMatch=match; uint32_t heap=ESP.getFreeHeap();
      digitalWrite(2,LOW);
      uint32_t start=micros(); auto o=subject.scan(); uint32_t elapsed=micros()-start;
      if(FP_SUBJECT==2 && o.accepted) digitalWrite(2,HIGH);
      uint32_t gap=micros()-previous;
      Serial.printf("{\"kind\":\"trial\",\"subject\":\"%s\",\"i\":%d,\"replay\":%d,\"fault\":%d,\"target\":%d,\"truth_match\":%d,\"accepted\":%s,\"id\":%u,\"score\":%u,\"code\":%u,\"reason\":\"%s\",\"access_granted\":%s,\"elapsed_us\":%u,\"background_gap_us\":%u,\"heap_before\":%u,\"heap_after\":%u,\"stack_remaining_bytes\":%u,\"commands\":%u,\"injected\":%u,\"physical_rx_bytes\":%u,\"queue_overflow_bytes\":%u,\"original_hex\":\"",
        SUBJECT,i,replay,fault,target,match,o.accepted?"true":"false",o.id,o.score,o.code,o.reason,
        FP_SUBJECT==2 && o.accepted?"true":"false",elapsed,gap,heap,ESP.getFreeHeap(),unsigned(uxTaskGetStackHighWaterMark(nullptr)),stream.commands,stream.injected,stream.rxBytes,stream.queueOverflowBytes);
      hex(stream.original,stream.originalSize); Serial.print("\",\"delivered_hex\":\""); hex(stream.delivered,stream.deliveredSize); Serial.println("\"}");
      // No reset/flush between a fault and these eight immediate next scans.
      // In replay mode they are clean matches at ID 5. Late bytes remain pending.
      stream.replayMatch=true;
      for(unsigned next=1;next<=8;++next) {
        digitalWrite(2,LOW);
        uint32_t followStart=micros(); auto follow=subject.scan();
        if(FP_SUBJECT==2 && follow.accepted) digitalWrite(2,HIGH);
        Serial.printf("{\"kind\":\"followup\",\"subject\":\"%s\",\"i\":%d,\"next\":%u,\"replay\":%d,\"fault\":%d,\"accepted\":%s,\"id\":%u,\"code\":%u,\"reason\":\"%s\",\"elapsed_us\":%u,\"queue_overflow_bytes\":%u}\n",SUBJECT,i,next,replay,fault,follow.accepted?"true":"false",follow.id,follow.code,follow.reason,micros()-followStart,stream.queueOverflowBytes);
      }
      previous=micros(); delay(10);
    }
    Serial.println("{\"kind\":\"done\"}"); return true;
  }
  if(s.startsWith("M ")) {
    int batches,count;
    if(sscanf(s.c_str(),"M %d %d",&batches,&count)!=2 || batches<1 || batches>50 || count<1 || count>10000) {
      Serial.println("{\"error\":\"cost-args\"}"); return true;
    }
    FaultStream stream(sensor); stream.replay=true;
    Subject subject(&stream); uint32_t startup=micros(); subject.prepare(); startup=micros()-startup;
    for(int b=0;b<batches;++b) {
      uint32_t start=micros(); unsigned accepts=0;
      for(int i=0;i<count;++i) { stream.reset(); if(subject.scan().accepted) ++accepts; }
      uint32_t us=micros()-start;
      Serial.printf("{\"kind\":\"cost\",\"subject\":\"%s\",\"batch\":%d,\"count\":%d,\"accepted\":%u,\"elapsed_us\":%u,\"object_bytes\":%u,\"stream_bytes\":%u,\"startup_us\":%u,\"heap\":%u,\"stack_remaining_bytes\":%u}\n",SUBJECT,b,count,accepts,us,unsigned(sizeof(subject.implementation)),unsigned(sizeof(stream)),startup,ESP.getFreeHeap(),unsigned(uxTaskGetStackHighWaterMark(nullptr)));
      delay(1);
    }
    Serial.println("{\"kind\":\"done\"}"); return true;
  }
  return false;
}
