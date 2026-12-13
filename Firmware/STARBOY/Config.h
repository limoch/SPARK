#pragma once
#include <Arduino.h>

// Waveshare ESP32-S3-LCD-1.28, GC9A01 240x240
#define TFT_SCK 10
#define TFT_MOSI 11
#define TFT_CS 9
#define TFT_DC 8
#define TFT_RST 12
#define DISPLAY_POWER 2
#define DISPLAY_BACKLIGHT 40

#define SCREEN_W 240
#define SCREEN_H 240
#define SERIAL_BAUD 115200

// Optional hardware inputs. -1 means disabled.
// Only configure after verifying the exact board wiring.
#define XIAOZHI_BUTTON_PIN (-1)
#define BUTTON_HOLD_MS 650

#define BATTERY_ADC_PIN (1)
// Подберите под делитель напряжения на плате:
//  - 100k/100k (1:2) → 2.0f
//  - 200k/100k (1:3) → 3.0f
#define BATTERY_ADC_MULTIPLIER 3.0f
#define BATTERY_EMPTY_VOLTS 2.80f   // ниже, чтобы не было ложного 0% при неточном ADC
#define BATTERY_FULL_VOLTS 4.20f
#define LOW_BATTERY_PERCENT 20

#define CHARGING_STATUS_PIN (-1)
#define CHARGING_ACTIVE_LEVEL HIGH

// QMI8658
#define IMU_SDA 6
#define IMU_SCL 7
#define QMI8658_ADDRESS 0x6B

// Intentionally insensitive shake detector (raw +/-8g LSB).
#define SHAKE_THRESHOLD 7500
#define SHAKE_CONFIRM_SAMPLES 3
#define SHAKE_COOLDOWN_MS 1800
#define IMU_DEBUG_INTERVAL_MS 1000
#define SHAKE_BASELINE_ALPHA 0.02f

// Parallax uses the normalized gravity vector, not Euler roll/pitch.
// This avoids atan2 angle wrap/singularity when the board is vertical.
// Sensor X/Y sign can be tuned here after observing serial diagnostics.
#define PARALLAX_ENABLED 0
#define PARALLAX_MAX_PIXELS 9
#define PARALLAX_VECTOR_GAIN 15.0f
#define PARALLAX_VECTOR_FILTER_ALPHA 0.24f
#define PARALLAX_SPRING_STIFFNESS 34.0f
#define PARALLAX_SPRING_DAMPING 9.0f
#define PARALLAX_X_SIGN (-1.0f)
#define PARALLAX_Y_SIGN (-1.0f)
#define PARALLAX_FLOAT_X_PIXELS 0.45f
#define PARALLAX_FLOAT_Y_PIXELS 0.55f
#define PARALLAX_FLOAT_PERIOD_MS 7200UL

// Power management
#define SLEEP_AFTER_MS (300UL * 1000UL)  // 5 минут бездействия перед сном
#define SLEEP_SCREEN_OFF_DELAY_MS 0UL
#define SBA_BLINK_US 65000UL
#define MOTION_ACTIVITY_THRESHOLD 1150.0f
#define MOTION_ACTIVITY_HOLD_MS 450UL
#define SLEEP_LIGHT_WAKE_INTERVAL_US 50000ULL // timer wake to sample IMU/charger
#define CHARGER_POLL_MS 250UL

// Boot animation: play quickly so the device is responsive right after power-on.
#define BOOT_ACTION_MS 250UL

// All animation assets are compiled geometry poses in Generated/; no frame player.
