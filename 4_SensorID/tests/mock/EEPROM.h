#pragma once
#include <string.h>
#include <stdint.h>
extern uint8_t ee[1024];
struct MockEE { template<class T> void get(int a,T&v){memcpy(&v,ee+a,sizeof v);} template<class T> void put(int a,const T&v){memcpy(ee+a,&v,sizeof v);} };
static MockEE EEPROM;
