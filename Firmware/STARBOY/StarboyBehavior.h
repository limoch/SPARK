#pragma once

#include <Arduino.h>
#include <Wire.h>
#include "Config.h"
#include "FaceEngine/FaceEngine.h"

enum class StarboyState : uint8_t {
    BOOT,
    IDLE,
    SLEEP,
    WAKEUP,
    SHAKE,
    LOW_BATTERY,
    CHARGING,
    HAPPY,
    SAD,
    ANGRY,
    CURIOUS,
    LOVE,
    ERROR_STATE
};

enum class StarboyMood : uint8_t {
    CALM,
    HAPPY,
    CURIOUS,
    SLEEPY,
    GRUMPY,
    AFFECTIONATE,
    EXCITED,
    SHY,
    BORED,
    CONFUSED,
    PROUD,
    PLAYFUL,
    WORRIED,
    DREAMY,
    SAD,
    LOVE,
    AGGRESSIVE,
    KIND
};

class StarboyBehavior {
public:
    void begin(FaceEngine* faceEngine);
    void update();

    void trigger(StarboyState state);
    void wake();

    StarboyState state() const { return currentState; }
    StarboyMood mood() const { return currentMood; }
    int16_t gazeX() const { return lastParallaxX; }
    int16_t gazeY() const { return lastParallaxY; }
    int batteryPercent() const { return batteryPercentValue; }
    bool imuAvailable() const { return imuReady; }
    bool batteryAvailable() const { return batteryAvailableFlag; }
    bool chargingAvailable() const { return chargingAvailableFlag; }
    bool isCharging() const { return chargingNow; }
    bool displayPowerSaveRequested() const { return displaySleepRequested; }
    bool inLowPowerSleep() const { return displaySleepRequested; }

private:
    bool lowBatterySadActive = false;  // критически низкий заряд: грустное настроение уже активировано
    FaceEngine* face = nullptr;

    StarboyState currentState = StarboyState::BOOT;
    StarboyMood currentMood = StarboyMood::CALM;

    bool imuReady = false;
    bool booting = false;
    bool reactionActive = false;
    bool idleActionActive = false;
    bool sleepTransitionActive = false;
    bool displaySleepRequested = false;

    bool batteryAvailableFlag = false;
    bool chargingAvailableFlag = false;
    bool chargingNow = false;

    int batteryPercentValue = -1;

    // Shake high-pass baseline
    float shakeBaseX = 0.0f, shakeBaseY = 0.0f, shakeBaseZ = 0.0f;

    // Normalized gravity-vector parallax filter and spring state
    float gravityX = 0.0f, gravityY = 0.0f, gravityZ = 1.0f;
    float gravityBaseX = 0.0f, gravityBaseY = 0.0f, gravityBaseZ = 1.0f;
    float parallaxXf = 0.0f, parallaxYf = 0.0f;
    float parallaxVx = 0.0f, parallaxVy = 0.0f;
    bool orientationCalibrated = false;
    int16_t lastParallaxX = 0, lastParallaxY = 0;

    uint32_t lastActivityAt = 0;
    uint32_t lastShakeAt = 0;
    uint8_t shakeConfirmCount = 0;
    uint32_t lastBatteryReadAt = 0;
    uint32_t lastChargerReadAt = 0;
    uint32_t nextIdleActionAt = 0;
    uint32_t nextMoodChangeAt = 0;
    uint32_t sleepAnimationEndedAt = 0;
    uint32_t motionSince = 0;
    uint32_t lastParallaxUpdateUs = 0;
    uint32_t lastImuDebugAt = 0;
    uint32_t imuReadErrors = 0;

    bool initIMU();
    bool readAccel(int16_t& ax, int16_t& ay, int16_t& az);
    bool readRegister(uint8_t reg, uint8_t& value);
    bool writeRegister(uint8_t reg, uint8_t value);
    void updateSensors();
    void updateParallax(int16_t ax, int16_t ay, int16_t az, uint32_t nowUs);
    void updateBattery();
    void updateStateMachine();
    void setState(StarboyState next, bool oneShot = false);
    void playProceduralState(StarboyState state, bool oneShot);
    void returnToBaseState();
    void requestSleep(const char* reason);
    StarboyState baseState() const;
    void scheduleNextIdleAction();
    void scheduleNextMoodChange();
    void updateIdlePersonality();
    void playIdleRandomAction();
    void changeMood(StarboyMood mood);
};
