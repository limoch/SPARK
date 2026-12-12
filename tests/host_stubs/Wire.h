#pragma once
#include <stdint.h>
struct WireStubType {
 void begin(int,int){} void setClock(int){} void beginTransmission(uint8_t){} void write(uint8_t){}
 int endTransmission(bool=true){return 0;} int requestFrom(uint8_t,uint8_t){return 1;} int available(){return 1;} int read(){return 5;}
};
inline WireStubType Wire;
