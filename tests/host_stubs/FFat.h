#pragma once
#include <stdint.h>
struct FFatStub { bool begin(bool,const char*,uint8_t,const char*){return true;} uint32_t totalBytes(){return 0;} uint32_t usedBytes(){return 0;} };
inline FFatStub FFat;
