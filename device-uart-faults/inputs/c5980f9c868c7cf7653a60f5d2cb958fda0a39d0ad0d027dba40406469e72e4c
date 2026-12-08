#include <Arduino.h>
#include "Experiments.h"
#include "MeasuredProfile.h"

// Read-only profiling commands; no enrollment, deletion, parameter writes, or
// image/template upload. All output is delayed until after the capture window.
HardwareSerial sensor(2);
static String line;
static bool enrollmentEnabled=false;
static const unsigned MAX_RX = 512;
struct RxByte { uint32_t us; uint8_t value; };
static RxByte received[MAX_RX];
struct Tx { uint32_t offset; uint8_t bytes[32]; unsigned count; };
static Tx txs[4];

static int nibble(char c) {
  if (c >= '0' && c <= '9') return c-'0';
  if (c >= 'a' && c <= 'f') return c-'a'+10;
  if (c >= 'A' && c <= 'F') return c-'A'+10;
  return -1;
}
static bool decode(const String &hex, Tx &tx) {
  if (hex.length()%2 || hex.length()>64) return false;
  tx.count=hex.length()/2;
  for (unsigned i=0;i<tx.count;++i) {
    int a=nibble(hex[2*i]), b=nibble(hex[2*i+1]);
    if (a<0 || b<0) return false;
    tx.bytes[i]=uint8_t(a*16+b);
  }
  if (tx.count<12 || tx.bytes[0]!=0xEF || tx.bytes[1]!=1) return false;
  const uint8_t c=tx.bytes[9];
  return c==0x01 || c==0x02 || c==0x04 || c==0x1B || c==0x13 || c==0x0F || c==0x1D ||
         c==0x36 || c==0x39 || c==0x3A || c==0x3C || c==0x3D ||
         (c==0x1F && tx.count==13 && tx.bytes[10]==0) ||
         (enrollmentEnabled && c==0x05 && tx.count==12) ||
         (enrollmentEnabled && c==0x06 && tx.count==15 && tx.bytes[10]==1 && tx.bytes[11]==0 && tx.bytes[12]>=1 && tx.bytes[12]<=3);
}
static void raw(const String &request) {
  // X window_ms offset_us:hex [offset_us:hex ...]; zero commands = idle.
  int space=request.indexOf(' ',2);
  unsigned window=request.substring(2,space<0?request.length():space).toInt();
  if (window<1 || window>10000) { Serial.println("{\"error\":\"window\"}"); return; }
  unsigned n=0;
  while (space>=0 && unsigned(space+1)<request.length() && n<4) {
    int end=request.indexOf(' ',space+1);
    String token=request.substring(space+1,end<0?request.length():end);
    int colon=token.indexOf(':');
    txs[n].offset=token.substring(0,colon).toInt();
    if (colon<0 || !decode(token.substring(colon+1),txs[n]) ||
        txs[n].offset>=window*1000 || (n && txs[n].offset<txs[n-1].offset)) {
      Serial.println("{\"error\":\"command\"}"); return;
    }
    ++n; space=end;
  }
  unsigned used=0, sent=0, overflow=0;
  uint32_t actual[4]={};
  uint32_t start=micros();
  while (uint32_t(micros()-start)<window*1000) {
    uint32_t t=micros()-start;
    if (sent<n && t>=txs[sent].offset) {
      actual[sent]=t;
      sensor.write(txs[sent].bytes,txs[sent].count);
      ++sent;
    }
    while (sensor.available()>0) {
      int b=sensor.read();
      if (used<MAX_RX) received[used++]={uint32_t(micros()-start),uint8_t(b)};
      else ++overflow;
    }
    if(request[0]=='Y' && sent==n && n && used) {
      unsigned offset=0, frames=0;
      while(offset+9<=used && received[offset].value==0xEF && received[offset+1].value==1) {
        unsigned size=9+(unsigned(received[offset+7].value)<<8)+received[offset+8].value;
        if(size<12 || offset+size>used) break;
        offset+=size; ++frames;
      }
      if(frames==n && offset==used && uint32_t(micros()-start-received[used-1].us)>=2000) break;
    }
    delayMicroseconds(50);
    // Let the idle task run, without millisecond polling quantization.
    if ((t%10000)<100) delay(1);
  }
  Serial.printf("{\"kind\":\"raw\",\"window_ms\":%u,\"capture_us\":%u,\"overflow\":%u,\"tx_us\":[",window,uint32_t(micros()-start),overflow);
  for(unsigned i=0;i<sent;++i) { if(i) Serial.print(','); Serial.print(actual[i]); }
  Serial.print("],\"rx\":[");
  for(unsigned i=0;i<used;++i) {
    if(i) Serial.print(',');
    Serial.printf("[%u,%u]",received[i].us,received[i].value);
  }
  Serial.println("]}");
}
void setup() {
  Serial.begin(115200);
  pinMode(2,OUTPUT); digitalWrite(2,LOW);
  sensor.setRxBufferSize(2048);
  sensor.begin(57600,SERIAL_8N1,16,17);
  Serial.printf("{\"kind\":\"ready\",\"subject\":%d,\"cpu_mhz\":%u,\"heap\":%u,\"capacity\":%u,\"timeout_ms\":%u,\"guard_ms\":%u,\"quiet_ms\":%u,\"recovery_limit_ms\":%u}\n",FP_SUBJECT,getCpuFrequencyMhz(),ESP.getFreeHeap(),SENSOR_CAPACITY,SENSOR_TIMEOUT_MS,SENSOR_RECOVERY_GUARD_MS,SENSOR_QUIET_MS,SENSOR_RECOVERY_LIMIT_MS);
}
void loop() {
  while(Serial.available()) {
    char c=Serial.read();
    if(c=='\n') {
      line.trim();
      if(line=="E 1" || line=="E 0") {
        enrollmentEnabled=line=="E 1";
        Serial.printf("{\"kind\":\"enrollment-mode\",\"enabled\":%s}\n",enrollmentEnabled?"true":"false");
      } else if(experiment(line)) {}
      else if(line.startsWith("X ") || line.startsWith("Y ")) raw(line);
      else Serial.println("{\"error\":\"unknown\"}");
      line="";
    } else if(line.length()<512) line+=c;
  }
  delay(1);
}
