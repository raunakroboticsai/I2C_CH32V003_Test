/*
 * Runs the REAL DaisyChainMaster sketch against several copies of the REAL
 * slave firmware on a simulated open-drain bus: ACK = any board pulls low,
 * simultaneous reads = bitwise AND of all boards.
 */
#include <stdio.h>
#include <dlfcn.h>
#include <vector>
#include <map>
#include <random>
#include <sys/stat.h>
#include "ino.cpp"
MockSerial Serial; TwoWire Wire; uint8_t ee[1024];
void MockSerial::sprintf_(char*t,int v,int b){ sprintf(t,b==16?"%X":"%d",v); }
struct Board { void*h; uint32_t uid; bool plugged; int glitch;
  void(*boot)(uint32_t); int(*match)(uint8_t); void(*addr)(int); void(*rx)(uint8_t); uint8_t(*tx)(); void(*endread)(); void(*stop)(); void(*loop)(uint32_t); int(*pin)(); uint8_t(*address)(); };
static std::vector<Board> B; static double us_; static std::map<uint8_t,int> foreign; static std::vector<int> open_; static int collisions, noise; static std::mt19937 rng(7);
static const char*so; static int copies;
static void load(Board&b){ char p[256]; sprintf(p,"%s.%d",so,copies++); std::string c=std::string("cp ")+so+" "+p; if(system(c.c_str()))exit(9);
  b.h=dlopen(p,RTLD_NOW|RTLD_LOCAL); if(!b.h){puts(dlerror());exit(9);}
#define S(f) *(void**)&b.f=dlsym(b.h,"s_" #f)
  S(boot);S(match);S(addr);S(rx);S(tx);S(endread);S(stop);S(loop);S(pin);S(address); }
static int add(uint32_t uid){ Board b{}; b.uid=uid; load(b); b.boot(uid); b.plugged=true; B.push_back(b); return B.size()-1; }
static void power(int i){ dlclose(B[i].h); load(B[i]); B[i].boot(B[i].uid); B[i].plugged=true; }
unsigned long millis(){return (unsigned long)(us_/1000);}
static void loops(){ for(auto&b:B) if(b.plugged) b.loop(millis()); }
void delay(unsigned long m){ while(m--){us_+=1000; loops();} }
void delayMicroseconds(unsigned u){ us_+=u; }           /* main loops do NOT run here: enumeration must not need them */
static bool lost(){ return noise && (int)(rng()%1000)<noise; }
static std::vector<int> sel(uint8_t a){ std::vector<int> r; for(size_t i=0;i<B.size();i++) if(B[i].plugged&&!B[i].glitch&&B[i].match(a)) r.push_back(i); return r; }
uint8_t TwoWire::endTransmission(bool stop){ us_+=90*(n+1);
  auto s=sel(a); if(lost()) s.clear();
  if(foreign.count(a)&&!s.empty()) collisions++;
  if(s.empty()&&!foreign.count(a)) return 2;
  if(a>=0x30&&s.size()>1) collisions++;
  for(int i:s){ B[i].addr(0); for(int k=0;k<n;k++) B[i].rx(buf[k]); if(stop) B[i].stop(); }
  return 0; }
uint8_t TwoWire::requestFrom(uint8_t a,uint8_t len){ us_+=90*(len+1); auto s=sel(a); ri=0; if(s.empty()) return 0; if(s.size()>1) collisions++;
  for(int i:s) B[i].addr(1); for(int k=0;k<len;k++){ rb[k]=0xFF; for(int i:s) rb[k]&=B[i].tx(); } for(int i:s) B[i].endread(); return len; }
static int fails;
#define CHECK(c) do{ if(!(c)){ fails++; printf("  FAILED line %d: %s\n",__LINE__,#c);} }while(0)
static std::string run(const char*cmd,int ms=0){ Serial.out.clear(); Serial.in=cmd; if(*cmd) Serial.in+="\r\n"; do{ loop(); delay(1);}while(ms-->0); return Serial.out; }
static bool has(const std::string&s,const char*x){return s.find(x)!=std::string::npos;}
static void unique(){ std::map<int,int> m; for(auto&b:B) if(b.plugged){ int a=b.address(); CHECK(a>=0x30&&a<=0x3F); CHECK(!m[a]++); } }
int main(int c,char**v){ so=v[1]; bool show=c>2; memset(ee,0xFF,1024);
  puts("1. two boards, first start"); add(0x1234ABCD); add(0x1234ABCC); setup(); if(show) fputs(Serial.out.c_str(),stdout); unique(); CHECK(bus.count()==2);
  int n1=B[0].address()-0x2F, n2=B[1].address()-0x2F;
  puts("2. independent / simultaneous control"); char t[32];
  sprintf(t,"%d on",n1); auto o=run(t); if(show)fputs(o.c_str(),stdout); CHECK(B[0].pin()==1&&B[1].pin()==0);
  sprintf(t,"%d on",n2); run(t); CHECK(B[1].pin()==1); sprintf(t,"%d off",n1); run(t); CHECK(B[0].pin()==0&&B[1].pin()==1);
  o=run("all on"); if(show)fputs(o.c_str(),stdout); CHECK(B[0].pin()&&B[1].pin()); run("all off"); CHECK(!B[0].pin()&&!B[1].pin());
  run("all beep"); CHECK(B[0].pin()&&B[1].pin()); run("",600); CHECK(!B[0].pin()&&!B[1].pin());
  puts("3. built-in 'test' command"); o=run("test"); if(show)fputs(o.c_str(),stdout); CHECK(has(o,"ALL PASSED"));
  o=run("1 status"); if(show)fputs(o.c_str(),stdout); o=run("scan"); if(show)fputs(o.c_str(),stdout); run("9 on"); run("foo"); run("");
  puts("4. hot-plug: third board, unplug, plug back"); add(0xF0000001); o=run("",700); if(show)fputs(o.c_str(),stdout); CHECK(has(o,"NEW")&&bus.count()==3); unique();
  int a1=B[1].address(); B[1].plugged=false; o=run("",2500); if(show)fputs(o.c_str(),stdout); CHECK(has(o,"REMOVED")&&bus.count()==2);
  power(1); o=run("",700); if(show)fputs(o.c_str(),stdout); CHECK(has(o,"CONNECTED")&&B[1].address()==a1);
  puts("5. board resets by itself"); power(0); o=run("",700); CHECK(has(o,"RESTARTED")); unique();
  puts("6. loose cable: board unreachable, keeps its address"); B[2].glitch=1; o=run("",2500); CHECK(has(o,"REMOVED")); B[2].glitch=0; o=run("",9000); CHECK(has(o,"CONNECTED")&&bus.count()==3);
  puts("7. UNO reset keeps numbers"); int k0=B[0].address(),k2=B[2].address(); setup(); CHECK(B[0].address()==k0&&B[1].address()==a1&&B[2].address()==k2);
  puts("8. other I2C chips at 0x33 and 0x3C are avoided"); foreign[0x33]=foreign[0x3C]=1; for(int i=0;i<11;i++) add(rng()); run("",3000); unique(); CHECK(bus.count()==14); CHECK(collisions==0);
  puts("9. chain full: 15th board waits, freed when one leaves"); add(rng()); o=run("",1500); CHECK(has(o,"no address is free")); B[5].plugged=false; o=run("",3500); CHECK(bus.count()==14); unique();
  o=run("test"); CHECK(has(o,"ALL PASSED"));
  puts("10. 300 random plug/unplug rounds with 1% lost transfers"); noise=10;
  for(int r=0;r<300;r++){ int i=rng()%B.size(); if(B[i].plugged) B[i].plugged=false; else { int p=0; for(auto&b:B)p+=b.plugged; if(p<14) power(i);} run("",rng()%900); }
  noise=0; run("",12000); int p=0; for(auto&b:B)p+=b.plugged; printf("   %d plugged, %d online\n",p,bus.count()); CHECK(bus.count()==p); unique(); CHECK(collisions==0);
  puts("11. nearly identical UIDs, 500 random pairs"); for(auto&b:B)b.plugged=false; foreign.clear(); run("",2500);
  for(int r=0;r<500;r++){ B[0].uid=rng(); B[1].uid=B[0].uid^(1u<<(rng()%32)); power(0);power(1); bus.forgetAll(); CHECK(bus.count()==2); unique(); }
  double t0=us_; bus.restart(); printf("   finding 2 boards takes %.0f ms of bus time\n",(us_-t0)/1000);
  puts(fails?"FAILED":"ALL BUS TESTS PASSED"); return fails!=0; }
