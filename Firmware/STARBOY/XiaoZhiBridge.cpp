#include "XiaoZhiBridge.h"
#include "Config.h"

void XiaoZhiBridge::begin() {
#if XIAOZHI_BUTTON_PIN >= 0
  pinMode(XIAOZHI_BUTTON_PIN, INPUT_PULLUP);
  buttonAvailable = true;
#else
  buttonAvailable = false;
  Serial.println("[XIAOZHI] Button disabled: no external button configured");
#endif
}

void XiaoZhiBridge::update() {
  if (!buttonAvailable) return;
  bool down = digitalRead(XIAOZHI_BUTTON_PIN) == LOW;
  if (down && !lastButton) pressedAt = millis();
  if (down && !active && millis() - pressedAt >= BUTTON_HOLD_MS) {
    active = true;
    Serial.println("[XIAOZHI] PTT requested; XiaoZhi transport is not integrated yet");
  }
  if (!down && lastButton && active) {
    active = false;
    Serial.println("[XIAOZHI] PTT released; returning to autonomous mode");
  }
  lastButton = down;
}
