// Host regression of the TEST LAYER, not new R503/ESP32 evidence.
#include "../firmware/src/FaultStream.h"
#include "../firmware/src/Subject.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
uint32_t g_now_ms=0;
class EmptyUart:public Stream {
public:
  int available()override{return 0;}
  int read()override{return -1;}
  size_t write(uint8_t)override{return 1;}
};
int main(){
  for(uint8_t target:{uint8_t(1),uint8_t(2),uint8_t(4)}) {
    EmptyUart uart; FaultStream stream(uart);stream.replay=true;
    stream.fault=FaultStream::Late;stream.target=target;
    Subject subject(&stream);subject.prepare();
    auto initial=subject.scan();assert(!initial.accepted);
    for(unsigned i=0;i<80;++i){
      auto following=subject.scan();
      unsigned expected=FP_SUBJECT==0?10:FP_SUBJECT==1?256:5;
      assert(following.accepted && following.id==expected);
      assert(stream.queueOverflowBytes==0);
    }
  }
  std::printf("PASS %s: late faults at all 3 stages, 80 next scans each, zero test-queue overflow\n",SUBJECT);
}
