#pragma once
#include <Arduino.h>
class TwoWire { public: uint8_t a,n,buf[32],rn,ri,rb[32];
  void begin(){} void setClock(long){} void setWireTimeout(long,bool){} bool getWireTimeoutFlag(){return false;} void clearWireTimeoutFlag(){}
  void beginTransmission(uint8_t x){a=x;n=0;} size_t write(uint8_t b){buf[n++]=b;return 1;}
  size_t write(const uint8_t*p,uint8_t l){for(int i=0;i<l;i++)write(p[i]);return l;}
  uint8_t endTransmission(bool stop=true); uint8_t requestFrom(uint8_t a,uint8_t len); int read(){return rb[ri++];} };
extern TwoWire Wire;
