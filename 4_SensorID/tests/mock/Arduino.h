#pragma once
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <string>
#define HEX 16
class __FlashStringHelper;
#define F(s) (reinterpret_cast<const __FlashStringHelper*>(s))
unsigned long millis(); void delay(unsigned long); void delayMicroseconds(unsigned int);
struct MockSerial { std::string out, in;
  void begin(long){} int available(){return (int)in.size();}
  int read(){char c=in[0]; in.erase(0,1); return c;}
  void print(const char*s){out+=s;} void print(char c){out+=c;}
  void print(const __FlashStringHelper*s){out+=reinterpret_cast<const char*>(s);}
  void print(int v,int b=10){char t[16]; sprintf_(t,v,b); out+=t;}
  void print(uint8_t v,int b=10){print((int)v,b);}
  template<class T> void println(T v){print(v);out+="\n";} template<class T> void println(T v,int b){print(v,b);out+="\n";}
  void println(){out+="\n";}
  static void sprintf_(char*t,int v,int b);
}; extern MockSerial Serial;
