/*
 * Runs the REAL SensorChainMaster sketch against several copies of the REAL
 * v3 slave firmware on a simulated open-drain bus, with a model of each
 * board's sensor port (ID resistor level, touch output, DHT11 waveform).
 */
#include <stdio.h>
#include <dlfcn.h>
#include <vector>
#include <map>
#include <random>
#include "ino.cpp"
MockSerial Serial; TwoWire Wire; uint8_t ee[1024];
void MockSerial::sprintf_(char*t,int v,int b){ sprintf(t,b==16?"%X":"%d",v); }
struct Board { void*h; uint32_t uid; bool plugged;
  void(*boot)(uint32_t); int(*match)(uint8_t); void(*addr)(int); void(*rx)(uint8_t); uint8_t(*tx)(); void(*endread)(); void(*stop)();
  void(*loop)(uint32_t); int(*pin)(); uint8_t(*address)(); void(*sensor)(int,int); void(*touch)(int); void(*dht)(int,int,int,int);
  int(*conflicts)(); uint8_t(*type)(); };
static std::vector<Board> B; static double us_; static const char*so; static int copies;
static void load(Board&b){ char p[256]; sprintf(p,"%s.%d",so,copies++); std::string c=std::string("cp ")+so+" "+p; if(system(c.c_str()))exit(9);
  b.h=dlopen(p,RTLD_NOW|RTLD_LOCAL); if(!b.h){puts(dlerror());exit(9);}
#define S(f) *(void**)&b.f=dlsym(b.h,"s_" #f)
  S(boot);S(match);S(addr);S(rx);S(tx);S(endread);S(stop);S(loop);S(pin);S(address);S(sensor);S(touch);S(dht);S(conflicts);S(type); }
/* ADC levels with the internal pull-up: none, buzzer 1k, touch 4.7k, DHT11 100k, a wrong resistor */
enum { ADC_NONE = 1023, ADC_BUZZER = 30, ADC_TOUCH = 120, ADC_DHT = 700, ADC_WRONG = 400 };
static int add(uint32_t uid, int type, int adc){ Board b{}; b.uid=uid; load(b); b.sensor(type,adc); b.boot(uid); b.plugged=true; B.push_back(b); return B.size()-1; }
unsigned long millis(){return (unsigned long)(us_/1000);}
static void loops(){ for(auto&b:B) if(b.plugged) b.loop(millis()); }
void delay(unsigned long m){ while(m--){us_+=1000; loops();} }
void delayMicroseconds(unsigned u){ us_+=u; }
static std::vector<int> sel(uint8_t a){ std::vector<int> r; for(size_t i=0;i<B.size();i++) if(B[i].plugged&&B[i].match(a)) r.push_back(i); return r; }
uint8_t TwoWire::endTransmission(bool stop){ us_+=90*(n+1); auto s=sel(a); if(s.empty()) return 2;
  for(int i:s){ B[i].addr(0); for(int k=0;k<n;k++) B[i].rx(buf[k]); if(stop) B[i].stop(); } return 0; }
uint8_t TwoWire::requestFrom(uint8_t a,uint8_t len){ us_+=90*(len+1); auto s=sel(a); ri=0; if(s.empty()) return 0;
  for(int i:s) B[i].addr(1); for(int k=0;k<len;k++){ rb[k]=0xFF; for(int i:s) rb[k]&=B[i].tx(); } for(int i:s) B[i].endread(); return len; }
static int fails;
#define CHECK(c) do{ if(!(c)){ fails++; printf("  FAILED line %d: %s\n",__LINE__,#c);} }while(0)
static bool show;
static std::string run(const char*cmd,int ms=0){ Serial.out.clear(); Serial.in=cmd; if(*cmd) Serial.in+="\r\n";
  do{ loop(); delay(1);}while(ms-->0); if(show) fputs(Serial.out.c_str(),stdout); return Serial.out; }
static bool has(const std::string&s,const char*x){return s.find(x)!=std::string::npos;}
static int num(int i){ return B[i].address()-0x2F; }
static std::string cmd(int i,const char*w,int ms=0){ char t[32]; sprintf(t,"%d %s",num(i),w); return run(t,ms); }
int main(int c,char**v){ so=v[1]; show=c>2; memset(ee,0xFF,1024);
  puts("1. touch board + DHT11 board are recognised");
  int T=add(0x1234ABCD, IMP_TYPE_DIGITAL_IN, ADC_TOUCH), D=add(0x1234ABCC, IMP_TYPE_DHT11, ADC_DHT);
  setup(); if(show) fputs(Serial.out.c_str(),stdout);
  CHECK(bus.count()==2); CHECK(B[T].type()==IMP_TYPE_DIGITAL_IN && B[D].type()==IMP_TYPE_DHT11);
  auto o=run("list"); CHECK(has(o,"TOUCH")&&has(o,"DHT11")&&has(o,"ID level"));

  puts("2. DHT11 reading (real driver bit-timing on a simulated waveform)");
  o=cmd(D,"read"); CHECK(has(o,"first reading"));
  run("",2500); o=cmd(D,"read"); CHECK(has(o,"temperature 27.3 C, humidity 58 %"));
  B[D].dht(1,40,-5,0); run("",2100); o=cmd(D,"read"); CHECK(has(o,"humidity 40 %"));
  B[D].dht(1,58,27,1); run("",2100); o=cmd(D,"read"); CHECK(has(o,"bad data"));
  B[D].dht(0,58,27,0); run("",2100); o=cmd(D,"read"); CHECK(has(o,"does not answer"));
  B[D].dht(1,58,27,0); run("",2100); o=cmd(D,"read"); CHECK(has(o,"temperature 27.3"));

  puts("3. touch events and touch count");
  o=cmd(T,"read"); CHECK(has(o,"not touched"));
  B[T].touch(1); o=run("",300); CHECK(has(o,"touched"));
  o=cmd(T,"read"); CHECK(has(o,"TOUCHED, 1 touches"));
  B[T].touch(0); o=run("",300); CHECK(has(o,"released"));
  for(int k=0;k<3;k++){ B[T].touch(1); run("",50); B[T].touch(0); run("",50); }
  o=cmd(T,"read"); CHECK(has(o,"4 touches"));
  o=cmd(T,"on"); CHECK(has(o,"no buzzer"));

  puts("4. swap the two sensors while running");
  B[T].sensor(IMP_TYPE_DHT11,ADC_DHT); B[D].sensor(IMP_TYPE_DIGITAL_IN,ADC_TOUCH);
  o=run("",1600); CHECK(has(o,"[~]")); CHECK(B[T].type()==IMP_TYPE_DHT11 && B[D].type()==IMP_TYPE_DIGITAL_IN);
  CHECK(bus.board(num(T)).type==IMP_TYPE_DHT11 && bus.board(num(D)).type==IMP_TYPE_DIGITAL_IN);
  run("",2500); o=cmd(T,"read"); CHECK(has(o,"temperature 27.3"));
  o=run("all read"); CHECK(has(o,"temperature")&&has(o,"not touched"));

  puts("5. sensor removed -> NONE, wrong resistor -> UNKNOWN_ID");
  B[D].sensor(0,ADC_NONE); o=run("",1300); CHECK(has(o,"now NONE")); o=cmd(D,"read"); CHECK(has(o,"no sensor"));
  B[D].sensor(0,ADC_WRONG); o=run("",1300); CHECK(has(o,"UNKNOWN_ID")); o=cmd(D,"read"); CHECK(has(o,"not in the table"));

  puts("6. buzzer on the port, then a touch sensor replaces it while the buzzer is ON");
  B[D].sensor(IMP_TYPE_DIGITAL_OUT,ADC_BUZZER); o=run("",1300); CHECK(has(o,"now BUZZER"));
  o=cmd(D,"on"); CHECK(has(o,"OK, output ON") && B[D].pin()==1);
  o=run("all on"); CHECK(B[D].pin()==1); run("all off"); CHECK(B[D].pin()==0);
  cmd(D,"on"); B[D].sensor(IMP_TYPE_DIGITAL_IN,ADC_TOUCH); run("",520);
  CHECK(B[D].pin()==-1);                       /* output released after the first different ID reading */
  run("",800); CHECK(B[D].type()==IMP_TYPE_DIGITAL_IN);

  puts("7. self test without a buzzer, hot-plug of a third board with a sensor");
  o=run("test"); CHECK(has(o,"SKIP")&&has(o,"ALL PASSED")&&has(o,"sensor types identified"));
  int N=add(0xF0000001, IMP_TYPE_DHT11, ADC_DHT); o=run("",800); CHECK(has(o,"NEW")&&has(o,"DHT11")&&bus.count()==3);
  B[N].plugged=false; o=run("",2500); CHECK(has(o,"REMOVED"));

  puts("8. board boots with a sensor already swapped (UNO reset keeps numbers, new types)");
  B[T].sensor(IMP_TYPE_DIGITAL_OUT,ADC_BUZZER); dlclose(B[T].h); load(B[T]); B[T].sensor(IMP_TYPE_DIGITAL_OUT,ADC_BUZZER); B[T].boot(B[T].uid);
  setup(); CHECK(bus.board(num(T)).type==IMP_TYPE_DIGITAL_OUT); o=run("test"); CHECK(has(o,"ALL PASSED"));

  puts(fails?"FAILED":"ALL SENSOR TESTS PASSED"); return fails!=0; }
