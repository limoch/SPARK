#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <FFat.h>
#include <esp_sleep.h>
#include "Config.h"
#include "FaceEngine/FaceEngine.h"
#include "StarboyBehavior.h"
#include "XiaoZhiBridge.h"

// Waveshare ESP32-S3-LCD-1.28 / GC9A01 wiring is unchanged.
Arduino_DataBus *bus = new Arduino_ESP32SPI(
  TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, GFX_NOT_DEFINED
);
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 0, true);

FaceEngine faceEngine;
StarboyBehavior behavior;
XiaoZhiBridge xiaozhi;
bool previousXiaozhiActive = false;
bool displayPowered = true;

static void showBoot(const char *line1, const char *line2 = "") {
  gfx->fillScreen(0x0000);
  gfx->setTextColor(0xFFFF);
  gfx->setTextSize(2);
  gfx->setCursor(35, 100);
  gfx->print(line1);
  gfx->setTextSize(1);
  gfx->setCursor(35, 130);
  gfx->print(line2);
}

static void powerDisplayOff() {
  if (!displayPowered) return;
  digitalWrite(DISPLAY_BACKLIGHT, LOW);
  delay(5);
  digitalWrite(DISPLAY_POWER, LOW);
  displayPowered = false;
  Serial.println("[POWER] Display/backlight power disabled");
}

static bool powerDisplayOn() {
  if (displayPowered) return true;
  digitalWrite(DISPLAY_POWER, HIGH);
  delay(30);
  if (!gfx->begin(80000000)) {
    Serial.println("[POWER] Display reinitialization failed");
    return false;
  }
  digitalWrite(DISPLAY_BACKLIGHT, HIGH);
  faceEngine.invalidate();
  displayPowered = true;
  Serial.println("[POWER] Display restored");
  return true;
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(700);
  Serial.println("\nSTARBOY geometry firmware boot");

  pinMode(DISPLAY_POWER, OUTPUT);
  digitalWrite(DISPLAY_POWER, HIGH);
  pinMode(DISPLAY_BACKLIGHT, OUTPUT);
  digitalWrite(DISPLAY_BACKLIGHT, HIGH);

  if (!gfx->begin(80000000)) {
    Serial.println("[FATAL] Display init failed");
    while (true) delay(1000);
  }
  showBoot("STARBOY", "Geometry engine...");
  if (!faceEngine.begin(gfx)) {
    Serial.println("[FATAL] FaceEngine workspace allocation failed");
    while (true) delay(1000);
  }

  // Keep the existing FFat partition and data. Never format on boot.
  if (!FFat.begin(false, "/ffat", 10, "ffat")) {
    Serial.println("[WARN] FFat mount failed; no formatting was attempted");
  } else {
    Serial.printf("[FFAT] mounted, total=%lu used=%lu (read/write data preserved)\n",
      (unsigned long)FFat.totalBytes(), (unsigned long)FFat.usedBytes());
  }

  xiaozhi.begin();
  behavior.begin(&faceEngine);
  Serial.println("[READY] STARBOY geometry-only runtime ready");
  Serial.println("[INFO] Geometry-only animation runtime; no frame playback protocol");
}

void loop() {
  xiaozhi.update();
  const bool xiaozhiActive = xiaozhi.isActive();
  if (xiaozhiActive && !previousXiaozhiActive) behavior.wake();
  previousXiaozhiActive = xiaozhiActive;
  behavior.update();
  const bool sleepRequested = behavior.displayPowerSaveRequested();
  if (sleepRequested && displayPowered) powerDisplayOff();
  else if (!sleepRequested && !displayPowered) powerDisplayOn();

  if (!displayPowered) {
    esp_sleep_enable_timer_wakeup(SLEEP_LIGHT_WAKE_INTERVAL_US);
    esp_light_sleep_start();
    return;
  }

  // The display has one owner: FaceEngine. Mood/action requests only alter
  // geometry targets; there is no second player drawing over the same LCD.
  faceEngine.setGaze((float)behavior.gazeX()/PARALLAX_MAX_PIXELS,
                     (float)behavior.gazeY()/PARALLAX_MAX_PIXELS);
  faceEngine.update();

  static uint32_t lastYield = 0;
  if (millis() - lastYield >= 10) { lastYield = millis(); delay(1); }
}
