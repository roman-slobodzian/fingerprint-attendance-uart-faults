#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
typedef bool boolean;
extern uint32_t g_now_ms;
inline uint32_t millis(){return g_now_ms;}
inline uint32_t micros(){return g_now_ms*1000;}
inline void delay(uint32_t ms){g_now_ms+=ms;}
class Print {
public:
  virtual ~Print(){}
  virtual size_t write(uint8_t)=0;
};
class Stream:public Print {
public:
  virtual int available()=0;
  virtual int read()=0;
  virtual int peek(){return -1;}
  virtual void flush(){}
};
class HardwareSerial:public Stream {
public:
  virtual void begin(unsigned long){}
};
