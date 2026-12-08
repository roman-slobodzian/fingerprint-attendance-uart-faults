#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include "../../firmware/src/MeasuredProfile.h"
#if FP_SUBJECT==0
#include "../../../host-uart-faults/drivers/stock-2.1.3/Adafruit_Fingerprint.h"
#elif FP_SUBJECT==1
#include "../../../host-uart-faults/drivers/pr143-c4e2795/Adafruit_Fingerprint.h"
#else
#include "../../method/FailSafeFingerprint.h"
#endif

// Immediate complete frames: measures production command serialization/parser/
// gate calls without UART waiting, fault injection, UI, networking, or GPIO cost.
class MemoryPort : public Stream {
public:
  uint32_t txBytes=0,rxBytes=0;
  int available() override { return size_-read_; }
  int read() override { if(read_==size_) return -1; ++rxBytes; return out_[read_++]; }
  int peek() override { return read_==size_?-1:out_[read_]; }
  void flush() override {}
  size_t write(uint8_t b) override {
    ++txBytes;
    if(used_<sizeof(tx_)) tx_[used_++]=b;
    if(used_>=9 && used_==9+((unsigned(tx_[7])<<8)|tx_[8])) {
      static const uint8_t status[]={0xEF,1,255,255,255,255,7,0,3,0,0,10};
      static const uint8_t match[]={0xEF,1,255,255,255,255,7,0,7,0,0,5,0,120,0,139};
      const bool search=tx_[9]==4; size_=search?16:12; read_=0;
      memcpy(out_,search?match:status,size_); used_=0;
    }
    return 1;
  }
  using Print::write;
private:
  uint8_t tx_[32]={},out_[16]={};
  unsigned used_=0,size_=0,read_=0;
};
static MemoryPort port;
static const char *SUBJECT=FP_SUBJECT==0?"stock":FP_SUBJECT==1?"pr143":"method";
#if FP_SUBJECT==2
static failsafe::Config profile() {
  failsafe::Config c; c.capacity=150; c.searchCommand=4; c.notFoundPayloadBytes=5;
  c.timeoutMs=SENSOR_TIMEOUT_MS; c.recoveryGuardMs=SENSOR_RECOVERY_GUARD_MS;
  c.quietMs=SENSOR_QUIET_MS; c.recoveryLimitMs=SENSOR_RECOVERY_LIMIT_MS; return c;
}
static failsafe::Fingerprint subject(port,profile());
static bool scan() { return subject.scan().accepted(); }
#else
static Adafruit_Fingerprint subject(static_cast<Stream*>(&port));
static bool scan() { return subject.getImage()==0 && subject.image2Tz()==0 && subject.fingerSearch()==0; }
#endif
struct Sample { uint32_t us,accepted,stackBefore,stackAfter,tx,rx; };
static Sample samples[50];
static unsigned batches=0,scans=0;
static std::atomic<bool> finished{false};
static bool running=false;
static uint32_t startupUs=0;
static String input;
static void benchmark(void*) {
  for(unsigned b=0;b<batches;++b) {
    auto &s=samples[b]; s.stackBefore=uxTaskGetStackHighWaterMark(nullptr);
    port.txBytes=port.rxBytes=0; s.accepted=0;
    uint32_t start=micros();
    for(unsigned i=0;i<scans;++i) if(scan()) ++s.accepted;
    s.us=micros()-start; s.stackAfter=uxTaskGetStackHighWaterMark(nullptr);
    s.tx=port.txBytes; s.rx=port.rxBytes;
    delay(1);
  }
  finished.store(true,std::memory_order_release); vTaskDelete(nullptr);
}
void setup() {
  Serial.begin(115200); pinMode(2,OUTPUT); digitalWrite(2,LOW);
#if FP_SUBJECT!=2
  subject.capacity=150;
#endif
  Serial.printf("{\"kind\":\"ready\",\"phase\":\"production-cost\",\"subject\":\"%s\",\"cpu_mhz\":%u}\n",SUBJECT,getCpuFrequencyMhz());
}
void loop() {
  if(finished.load(std::memory_order_acquire)) {
    for(unsigned b=0;b<batches;++b) {
      const auto &s=samples[b];
      Serial.printf("{\"kind\":\"cost\",\"production_only\":true,\"subject\":\"%s\",\"batch\":%u,\"count\":%u,\"accepted\":%u,\"elapsed_us\":%u,\"object_bytes\":%u,\"startup_us\":%u,\"task_stack_bytes\":4096,\"stack_before_bytes\":%u,\"stack_remaining_bytes\":%u,\"tx_bytes\":%u,\"rx_bytes\":%u}\n",SUBJECT,b,scans,s.accepted,s.us,unsigned(sizeof(subject)),startupUs,s.stackBefore,s.stackAfter,s.tx,s.rx);
    }
    Serial.println("{\"kind\":\"done\"}"); finished.store(false,std::memory_order_relaxed); running=false;
  }
  while(Serial.available()) {
    char c=Serial.read();
    if(c=='\n') {
      unsigned n,k;
      if(!running && sscanf(input.c_str(),"M %u %u",&n,&k)==2 && n>=1 && n<=50 && k>=1 && k<=10000) {
        batches=n; scans=k; startupUs=micros();
#if FP_SUBJECT==2
        bool ready=subject.recover();
        if(!ready) { Serial.println("{\"error\":\"recovery\"}"); input=""; continue; }
#endif
        startupUs=micros()-startupUs; running=true;
        if(xTaskCreatePinnedToCore(benchmark,"fp-cost",4096,nullptr,1,nullptr,1)!=pdPASS) {
          running=false; Serial.println("{\"error\":\"task\"}");
        }
      } else Serial.println("{\"error\":\"cost-args\"}");
      input="";
    } else if(input.length()<80 && c!='\r') input+=c;
  }
  delay(1);
}
