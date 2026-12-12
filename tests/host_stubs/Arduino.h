#pragma once
#include <stdint.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using std::min; using std::max;
inline uint32_t millis(){ static uint32_t t=0; return t+=16; }
inline uint32_t micros(){ static uint32_t t=0; return t+=16000; }
inline uint32_t esp_random(){ return 123456u; }
#define constrain(v,a,b) ((v)<(a)?(a):((v)>(b)?(b):(v)))
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define HIGH 1
#define LOW 0
inline void pinMode(int,int){}
inline void digitalWrite(int,int){}
inline int digitalRead(int){return 0;}
inline void analogReadResolution(int){}
inline uint32_t analogReadMilliVolts(int){return 3700;}
inline void randomSeed(uint32_t){}
inline long random(long a,long){return a;}
inline void delay(uint32_t){}
struct SerialStubType { void begin(int){} template<class... T> void printf(const char*,T...){} void println(const char*){} };
inline SerialStubType Serial;
