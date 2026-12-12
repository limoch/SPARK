#pragma once
#include <stdint.h>
#define GFX_NOT_DEFINED -1
class Arduino_DataBus { public: virtual ~Arduino_DataBus(){} };
class Arduino_ESP32SPI: public Arduino_DataBus { public: Arduino_ESP32SPI(int,int,int,int,int){} };
class Arduino_GFX {
public:
 virtual bool begin(uint32_t=0){return true;}
 virtual void fillScreen(uint16_t){}
 virtual void fillRect(int,int,int,int,uint16_t){}
 virtual void drawFastHLine(int,int,int,uint16_t){}
 virtual void draw16bitRGBBitmap(int,int,uint16_t*,int,int){}
 virtual void setTextColor(uint16_t){}
 virtual void setTextSize(int){}
 virtual void setCursor(int,int){}
 virtual void print(const char*){}
};
class Arduino_GC9A01: public Arduino_GFX { public: Arduino_GC9A01(Arduino_DataBus*,int,int,bool){} };
