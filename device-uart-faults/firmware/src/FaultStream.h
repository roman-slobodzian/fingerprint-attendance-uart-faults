#pragma once
#include <Arduino.h>

// TEST ONLY. A complete reply is intercepted before the subject reads it.
// This changes byte delivery and can hide actual UART overrun/framing effects.
// Live mode transmits to/reads the sensor; replay mode transmits nowhere.
class FaultStream : public Stream {
public:
  enum Fault { Clean, Lost, Late, Truncated, DroppedByte, BitFlip, DoubleFlip,
    Noise, StaleStatus, WrongAddress, WrongLength, Trailing, RestartText,
    StaleMatch, ChecksumCollision };
  explicit FaultStream(Stream &uart) : uart_(uart) {}
  bool replay = false;
  Fault fault = Clean;
  uint8_t target = 0x1B;
  uint32_t extraDelayMs = 1100;
  uint16_t replayId = 5;
  bool replayMatch = true;
  unsigned commands=0, rxBytes=0, injected=0, queueOverflowBytes=0;
  uint32_t frameReadyUs=0, lastReadUs=0;
  uint8_t original[128]={}, delivered[128]={};
  unsigned originalSize=0, deliveredSize=0;
  void reset() {
    txUsed_=rxUsed_=rxExpected_=outUsed_=outRead_=0;
    commands=rxBytes=injected=queueOverflowBytes=0;
    originalSize=deliveredSize=0;
    due_=0; waiting_=false;
    while(uart_.available()>0) uart_.read();
  }
  size_t write(uint8_t b) override {
    if(txUsed_<sizeof(tx_)) tx_[txUsed_++]=b;
    if(!replay && uart_.write(b)!=1) return 0;
    if(txUsed_>=9 && txUsed_==9+((unsigned(tx_[7])<<8)|tx_[8])) {
      command_=tx_[9]; ++commands; txUsed_=0;
      if(replay) {
        uint8_t payload[5]={0}; unsigned n=1;
        if((command_==0x1B || command_==0x04)) {
          n=5; payload[0]=replayMatch?0:9;
          payload[1]=replayId>>8; payload[2]=replayId;
          payload[3]=0; payload[4]=120;
          if(!replayMatch) for(unsigned i=1;i<5;++i) payload[i]=0;
        }
        makeAck(payload,n); complete();
      }
    }
    return 1;
  }
  using Print::write;
  int available() override { pump(); return waiting_ && int32_t(millis()-due_)>=0 ? int(outUsed_-outRead_) : 0; }
  int read() override {
    if(available()<=0) return -1;
    lastReadUs=micros();
    int b=out_[outRead_++];
    if(outRead_==outUsed_) { waiting_=false; outRead_=outUsed_=0; }
    return b;
  }
  int peek() override { return available()>0?out_[outRead_]:-1; }
  void flush() override { if(!replay) uart_.flush(); }
private:
  Stream &uart_;
  uint8_t tx_[64]={}, rx_[128]={}, out_[256]={};
  unsigned txUsed_=0, rxUsed_=0, rxExpected_=0, outUsed_=0, outRead_=0;
  uint8_t command_=0;
  uint32_t due_=0;
  bool waiting_=false;
  void makeAck(const uint8_t *payload,unsigned n) {
    const uint8_t head[]={0xEF,1,255,255,255,255,7,0,uint8_t(n+2)};
    memcpy(rx_,head,9); memcpy(rx_+9,payload,n);
    uint16_t sum=0; for(unsigned i=6;i<9+n;++i) sum+=rx_[i];
    rx_[9+n]=sum>>8; rx_[10+n]=sum; rxUsed_=11+n;
  }
  void pump() {
    if(replay) return;
    // Buffer exactly one declared reply, capped at 128. Unframed bytes are
    // delivered as a prefix, so the subject still has to reject/resynchronize.
    while(uart_.available()>0 && rxUsed_<sizeof(rx_)) {
      rx_[rxUsed_++]=uart_.read(); ++rxBytes;
      if(rxUsed_==1 && rx_[0]!=0xEF) { complete(); continue; }
      if(rxUsed_==9) {
        rxExpected_=9+((unsigned(rx_[7])<<8)|rx_[8]);
        if(rxExpected_>sizeof(rx_) || rxExpected_<12) { complete(); continue; }
      }
      if(rxExpected_ && rxUsed_==rxExpected_) complete();
    }
  }
  void complete() {
    // Preserve pending late bytes across later TX. Append rather than silently
    // dropping them; this shim does not model sensor command queue/drop policy.
    frameReadyUs=micros();
    originalSize=rxUsed_; memcpy(original,rx_,rxUsed_);
    bool apply=command_==target && fault!=Clean && injected==0;
    if(apply) ++injected;
    unsigned n=rxUsed_;
    if(apply) {
      switch(fault) {
      case Lost: n=0; break;
      case Truncated: if(n) --n; break;
      case DroppedByte: if(n>11) { memmove(rx_+10,rx_+11,n-11); --n; } break;
      case BitFlip: if(n>11) rx_[11]^=1; break;
      case DoubleFlip:
        if(n==16) {
          bool changed=false;
          // Select a balanced two-bit ID/score change; never call a changed
          // checksum a detected error or assume a random two-bit flip collides.
          for(unsigned bit=0;bit<8 && !changed;++bit) {
            uint8_t mask=uint8_t(1u<<bit);
            unsigned id=(unsigned(rx_[10])<<8)|(rx_[11]^mask);
            if(id>=150) continue;
            for(unsigned scoreByte=12;scoreByte<=13;++scoreByte) {
              if(bool(rx_[11]&mask)!=bool(rx_[scoreByte]&mask)) {
                rx_[11]^=mask; rx_[scoreByte]^=mask; changed=true; break;
              }
            }
          }
        }
        break;
      case WrongAddress: rx_[5]^=1; break;
      case WrongLength: rx_[8]=0xFF; break;
      case StaleStatus: { const uint8_t p[]={0}; makeAck(p,1); n=rxUsed_; break; }
      case StaleMatch: { const uint8_t p[]={0,0,5,0,120}; makeAck(p,5); n=rxUsed_; break; }
      case ChecksumCollision:
        if(n==16) {
          unsigned sum=0; for(unsigned j=9;j<=13;++j) sum+=rx_[j];
          unsigned id=replay?5:1;
          if(sum>=id && sum-id<=510) {
            unsigned scoreSum=sum-id;
            rx_[9]=rx_[10]=0; rx_[11]=id;
            rx_[13]=scoreSum>255?255:scoreSum; rx_[12]=scoreSum-rx_[13];
            // Original checksum bytes deliberately remain unchanged.
          }
        }
        break;
      case RestartText: { const char text[]="sensor restart\r\n"; n=sizeof(text)-1; memcpy(rx_,text,n); break; }
      default: break;
      }
    }
    deliveredSize=n; memcpy(delivered,rx_,n);
    // Reclaim consumed bytes even while a stale frame remains queued. Keeping
    // old consumed prefixes made a long misaligned sequence fill this buffer
    // and silently manufacture alignment by dropping a later response.
    if(outRead_>0) {
      memmove(out_,out_+outRead_,outUsed_-outRead_);
      outUsed_-=outRead_; outRead_=0;
    }
    if(!waiting_) { due_=millis()+(replay?0:0); outUsed_=outRead_=0; }
    if(apply && fault==Late) due_=millis()+extraDelayMs;
    auto append=[&](uint8_t b) {
      if(outUsed_<sizeof(out_)) out_[outUsed_++]=b;
      else ++queueOverflowBytes;
    };
    if(apply && fault==Noise) append(0x55);
    for(unsigned i=0;i<n;++i) append(rx_[i]);
    if(apply && fault==Trailing) append(0x55);
    waiting_=outUsed_>outRead_;
    rxUsed_=rxExpected_=0;
  }
};
