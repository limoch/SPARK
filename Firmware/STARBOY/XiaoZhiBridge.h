#pragma once
#include <Arduino.h>

// Hardware-independent placeholder for XiaoZhi integration.
// The actual XiaoZhi firmware/network/audio stack is not included here.
class XiaoZhiBridge {
public:
  void begin();
  void update();
  bool isActive() const { return active; }
private:
  bool active = false;
  bool buttonAvailable = false;
  bool lastButton = false;
  uint32_t pressedAt = 0;
};
