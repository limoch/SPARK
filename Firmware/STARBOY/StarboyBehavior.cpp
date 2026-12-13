#include "StarboyBehavior.h"
#include <math.h>
#include <string.h>

void StarboyBehavior::begin(FaceEngine* faceEngine) {
    face = faceEngine;
    lastActivityAt = millis();
    lastShakeAt = 0;
    randomSeed((uint32_t)micros());

#if BATTERY_ADC_PIN >= 0
    pinMode(BATTERY_ADC_PIN, INPUT);
    analogReadResolution(12);
    batteryAvailableFlag = true;
#else
    batteryAvailableFlag = false;
    Serial.println("[POWER] Battery ADC disabled in Config.h");
#endif

#if CHARGING_STATUS_PIN >= 0
    pinMode(CHARGING_STATUS_PIN, INPUT_PULLUP);
    chargingAvailableFlag = true;
#else
    chargingAvailableFlag = false;
    Serial.println("[POWER] Charger status input disabled in Config.h");
#endif

    imuReady = initIMU();

    if (face) {
        currentState = StarboyState::BOOT;
        face->playActionName("boot", BOOT_ACTION_MS);
        booting = true;
    }

    scheduleNextIdleAction();
    scheduleNextMoodChange();

    Serial.printf("[BEHAVIOR] Started. IMU=%s battery=%s charger=%s sleep_after=%lu ms\n",
        imuReady ? "OK" : "NOT FOUND",
        batteryAvailableFlag ? "CONFIGURED" : "DISABLED",
        chargingAvailableFlag ? "CONFIGURED" : "DISABLED",
        (unsigned long)SLEEP_AFTER_MS);
}

bool StarboyBehavior::writeRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(QMI8658_ADDRESS);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool StarboyBehavior::readRegister(uint8_t reg, uint8_t& value) {
    Wire.beginTransmission(QMI8658_ADDRESS);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)QMI8658_ADDRESS, (uint8_t)1) != 1) return false;
    value = Wire.read();
    return true;
}

bool StarboyBehavior::initIMU() {
    Wire.begin(IMU_SDA, IMU_SCL);
    Wire.setClock(400000);
    delay(10);

    uint8_t id = 0;
    if (!readRegister(0x00, id) || id != 0x05) {
        Serial.printf("[IMU] QMI8658 not detected (WHO_AM_I=0x%02X)\n", id);
        return false;
    }

    // Preserve the previously working QMI8658 accelerometer configuration.
    // Do not guess gyro register values without the exact sensor datasheet/revision.
    Wire.beginTransmission(QMI8658_ADDRESS);
    Wire.write((uint8_t)0x60);
    Wire.write((uint8_t)0xB0);
    if (Wire.endTransmission() != 0) {
        Serial.println("[IMU] Soft reset command failed");
        return false;
    }
    delay(20);

    if (!writeRegister(0x02, 0x40) ||
        !writeRegister(0x03, 0x26) ||
        !writeRegister(0x08, 0x01)) {
        Serial.println("[IMU] Accelerometer configuration failed");
        return false;
    }

    delay(50);
    uint8_t ctrl1 = 0, ctrl2 = 0, ctrl7 = 0;
    readRegister(0x02, ctrl1);
    readRegister(0x03, ctrl2);
    readRegister(0x08, ctrl7);
    Serial.printf("[IMU] CTRL1=0x%02X CTRL2=0x%02X CTRL7=0x%02X\n", ctrl1, ctrl2, ctrl7);

    int16_t ax = 0, ay = 0, az = 0;
    if (!readAccel(ax, ay, az)) {
        Serial.println("[IMU] Accelerometer data unavailable after init");
        return false;
    }

    shakeBaseX = (float)ax;
    shakeBaseY = (float)ay;
    shakeBaseZ = (float)az;

    float mag = sqrtf((float)ax * ax + (float)ay * ay + (float)az * az);
    if (mag < 1000.0f) mag = 1.0f;
    gravityX = gravityBaseX = (float)ax / mag;
    gravityY = gravityBaseY = (float)ay / mag;
    gravityZ = gravityBaseZ = (float)az / mag;
    orientationCalibrated = true;
    lastParallaxUpdateUs = micros();
    lastImuDebugAt = millis();

    Serial.printf("[IMU] Accelerometer ready: X=%d Y=%d Z=%d\n", ax, ay, az);
    Serial.println("[PARALLAX] Normalized gravity-vector mode; no Euler roll/pitch angles.");
    return true;
}

bool StarboyBehavior::readAccel(int16_t& ax, int16_t& ay, int16_t& az) {
    Wire.beginTransmission(QMI8658_ADDRESS);
    Wire.write(0x35);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)QMI8658_ADDRESS, (uint8_t)6) != 6) return false;

    uint8_t b[6];
    for (int i = 0; i < 6; ++i) b[i] = Wire.read();
    ax = (int16_t)((uint16_t)b[1] << 8 | b[0]);
    ay = (int16_t)((uint16_t)b[3] << 8 | b[2]);
    az = (int16_t)((uint16_t)b[5] << 8 | b[4]);
    return true;
}

void StarboyBehavior::updateBattery() {
    const uint32_t now = millis();

#if CHARGING_STATUS_PIN >= 0
    if (now - lastChargerReadAt >= CHARGER_POLL_MS) {
        lastChargerReadAt = now;
        chargingNow = (digitalRead(CHARGING_STATUS_PIN) == CHARGING_ACTIVE_LEVEL);
        if (chargingNow && currentState == StarboyState::SLEEP) {
            Serial.println("[POWER] Charger detected while sleeping; waking");
            wake();
        }
    }
#endif

    if (now - lastBatteryReadAt < 5000UL) return;
    lastBatteryReadAt = now;

#if BATTERY_ADC_PIN >= 0
    uint32_t mv = analogReadMilliVolts(BATTERY_ADC_PIN);
    // Защита от неисправного/неподключённого ADC-пина: если чтение = 0 мВ,
    // это не означает 0% заряда — значит пин неверный или не подключён.
    // В таком случае не обновляем batteryPercentValue, оставив прежнее значение.
    if (mv > 100) {
        float volts = ((float)mv / 1000.0f) * BATTERY_ADC_MULTIPLIER;
        float pct = (volts - BATTERY_EMPTY_VOLTS) * 100.0f /
                    (BATTERY_FULL_VOLTS - BATTERY_EMPTY_VOLTS);
        batteryPercentValue = (int)constrain((int)(pct + 0.5f), 0, 100);
    }
#endif
}

void StarboyBehavior::updateParallax(int16_t ax, int16_t ay, int16_t az, uint32_t nowUs) {
#if PARALLAX_ENABLED
    const float fx = (float)ax, fy = (float)ay, fz = (float)az;
    const float mag = sqrtf(fx * fx + fy * fy + fz * fz);
    // Reject samples dominated by linear acceleration/shake; they are not gravity.
    if (mag < 2500.0f || mag > 8000.0f) return;

    const float nx = fx / mag;
    const float ny = fy / mag;
    const float nz = fz / mag;

    gravityX += (nx - gravityX) * PARALLAX_VECTOR_FILTER_ALPHA;
    gravityY += (ny - gravityY) * PARALLAX_VECTOR_FILTER_ALPHA;
    gravityZ += (nz - gravityZ) * PARALLAX_VECTOR_FILTER_ALPHA;

    if (!orientationCalibrated) {
        gravityBaseX = gravityX;
        gravityBaseY = gravityY;
        gravityBaseZ = gravityZ;
        orientationCalibrated = true;
    }

    // Use the in-plane gravity vector relative to the startup pose.
    // This stays continuous through vertical orientations; no atan2/angle wrap.
    float targetX = PARALLAX_X_SIGN *
        (gravityX - gravityBaseX) * PARALLAX_VECTOR_GAIN;
    float targetY = PARALLAX_Y_SIGN *
        (gravityY - gravityBaseY) * PARALLAX_VECTOR_GAIN;

    const float phase = (float)(millis() % PARALLAX_FLOAT_PERIOD_MS) *
        (6.28318530718f / (float)PARALLAX_FLOAT_PERIOD_MS);
    targetX += sinf(phase) * PARALLAX_FLOAT_X_PIXELS;
    targetY += sinf(phase * 0.79f + 0.8f) * PARALLAX_FLOAT_Y_PIXELS;

    targetX = constrain(targetX, -(float)PARALLAX_MAX_PIXELS, (float)PARALLAX_MAX_PIXELS);
    targetY = constrain(targetY, -(float)PARALLAX_MAX_PIXELS, (float)PARALLAX_MAX_PIXELS);

    float dt = (float)(nowUs - lastParallaxUpdateUs) * 0.000001f;
    lastParallaxUpdateUs = nowUs;
    dt = constrain(dt, 0.004f, 0.040f);

    // Spring-damper motion: soft acceleration, natural overshoot, controlled settling.
    const float errX = targetX - parallaxXf;
    const float errY = targetY - parallaxYf;
    parallaxVx += errX * PARALLAX_SPRING_STIFFNESS * dt;
    parallaxVy += errY * PARALLAX_SPRING_STIFFNESS * dt;
    const float damping = expf(-PARALLAX_SPRING_DAMPING * dt);
    parallaxVx *= damping;
    parallaxVy *= damping;
    parallaxXf += parallaxVx * dt;
    parallaxYf += parallaxVy * dt;

    parallaxXf = constrain(parallaxXf, -(float)PARALLAX_MAX_PIXELS, (float)PARALLAX_MAX_PIXELS);
    parallaxYf = constrain(parallaxYf, -(float)PARALLAX_MAX_PIXELS, (float)PARALLAX_MAX_PIXELS);

    const int16_t px = (int16_t)lroundf(parallaxXf);
    const int16_t py = (int16_t)lroundf(parallaxYf);
    if (face && (px != lastParallaxX || py != lastParallaxY)) {
        face->setParallaxOffset(px, py);
        lastParallaxX = px;
        lastParallaxY = py;
    }
#else
    (void)ax; (void)ay; (void)az; (void)nowUs;
#endif
}

void StarboyBehavior::requestSleep(const char* reason) {
    if (currentState == StarboyState::SLEEP || currentState == StarboyState::CHARGING) return;
    sleepAnimationEndedAt = 0;
    const StarboyState previous = currentState;
    currentState = StarboyState::SLEEP;
    booting = false;
    reactionActive = false;
    idleActionActive = false;
    displaySleepRequested = false;
    sleepTransitionActive = true;
    Serial.printf("[POWER] Entering SLEEP (%s)\n", reason ? reason : "unknown");

    if (face) face->playActionName("sleep", 1500);
    else {
        sleepTransitionActive = false;
        sleepAnimationEndedAt = millis();
        displaySleepRequested = true;
    }
    static const char* names[] = {
        "BOOT","IDLE","SLEEP","WAKEUP","SHAKE","LOW_BATTERY",
        "CHARGING","HAPPY","SAD","ANGRY","CURIOUS","LOVE","ERROR"
    };
    Serial.printf("[STATE] %s -> SLEEP\n", names[(uint8_t)previous]);
}

void StarboyBehavior::updateSensors() {
    if (!imuReady) return;

    static uint32_t lastPollUs = 0;
    const uint32_t nowUs = micros();
    const uint32_t pollInterval = displaySleepRequested ? 18000UL : 12000UL;
    if ((uint32_t)(nowUs - lastPollUs) < pollInterval) return;
    lastPollUs = nowUs;
    const uint32_t now = millis();

    int16_t ax = 0, ay = 0, az = 0;
    if (!readAccel(ax, ay, az)) {
        ++imuReadErrors;
        if (now - lastImuDebugAt >= IMU_DEBUG_INTERVAL_MS) {
            lastImuDebugAt = now;
            Serial.printf("[IMU] Read errors=%lu\n", (unsigned long)imuReadErrors);
        }
        return;
    }

    const float dynX = (float)ax - shakeBaseX;
    const float dynY = (float)ay - shakeBaseY;
    const float dynZ = (float)az - shakeBaseZ;
    const float shakeMagnitudeSq = dynX * dynX + dynY * dynY + dynZ * dynZ;
    const float thresholdSq = (float)SHAKE_THRESHOLD * (float)SHAKE_THRESHOLD;

    shakeBaseX += ((float)ax - shakeBaseX) * SHAKE_BASELINE_ALPHA;
    shakeBaseY += ((float)ay - shakeBaseY) * SHAKE_BASELINE_ALPHA;
    shakeBaseZ += ((float)az - shakeBaseZ) * SHAKE_BASELINE_ALPHA;

    updateParallax(ax, ay, az, nowUs);

    // Real movement, not screen orientation, refreshes the inactivity timer.
    // Require sustained movement to avoid waking on sensor noise.
    const float motionSq = MOTION_ACTIVITY_THRESHOLD * MOTION_ACTIVITY_THRESHOLD;
    if (shakeMagnitudeSq > motionSq && currentState != StarboyState::SLEEP) {
        if (!motionSince) motionSince = now;
        if (now - motionSince >= MOTION_ACTIVITY_HOLD_MS) lastActivityAt = now;
    } else {
        motionSince = 0;
    }
    if (now - lastImuDebugAt >= IMU_DEBUG_INTERVAL_MS) {
        lastImuDebugAt = now;
        Serial.printf("[IMU] dyn=%.0f parallax=%d,%d\n",
            sqrtf(shakeMagnitudeSq), (int)lastParallaxX, (int)lastParallaxY);
    }

    if (shakeMagnitudeSq >= thresholdSq) {
        if (shakeConfirmCount < SHAKE_CONFIRM_SAMPLES) ++shakeConfirmCount;
    } else {
        shakeConfirmCount = 0;
    }

    if (shakeConfirmCount >= SHAKE_CONFIRM_SAMPLES &&
        now - lastShakeAt >= SHAKE_COOLDOWN_MS) {
        lastShakeAt = now;
        lastActivityAt = now;
        shakeConfirmCount = 0;
        Serial.printf("[SHAKE] STRONG SHAKE dyn=%.0f\n", sqrtf(shakeMagnitudeSq));
        if (currentState == StarboyState::SLEEP) wake();
        else trigger(StarboyState::SHAKE);
    }
}

void StarboyBehavior::trigger(StarboyState s) {
    if (!face) return;
    if (booting) return;
    if (s == StarboyState::IDLE || s == StarboyState::SLEEP ||
        s == StarboyState::LOW_BATTERY || s == StarboyState::CHARGING ||
        s == StarboyState::BOOT) return;

    if (currentState == StarboyState::SLEEP) wake();
        reactionActive = true;
    idleActionActive = false;
    lastActivityAt = millis();
    setState(s, true);
}

void StarboyBehavior::wake() {
    lastActivityAt = millis();
    if (currentState == StarboyState::SLEEP) {
        displaySleepRequested = false;
        sleepTransitionActive = false;
        sleepAnimationEndedAt = 0;
        reactionActive = true;
                setState(StarboyState::WAKEUP, true);
        Serial.println("[POWER] Wake requested");
    }
}

StarboyState StarboyBehavior::baseState() const {
    if (chargingNow) return StarboyState::CHARGING;
    if (batteryAvailableFlag && batteryPercentValue >= 0 &&
        batteryPercentValue <= LOW_BATTERY_PERCENT) return StarboyState::LOW_BATTERY;
    return StarboyState::IDLE;
}

void StarboyBehavior::playProceduralState(StarboyState s, bool oneShot) {
    if (!face) return;
    const char* action = "idle";
    switch (s) {
      case StarboyState::BOOT: action="boot"; break;
      case StarboyState::SLEEP: action="sleep"; break;
      case StarboyState::WAKEUP: action="wakeup"; break;
      case StarboyState::SHAKE: action="shake"; break;
      case StarboyState::HAPPY: action="happy"; break;
      case StarboyState::SAD: action="sad"; break;
      case StarboyState::ANGRY: action="angry"; break;
      case StarboyState::CURIOUS: action="curious"; break;
      case StarboyState::LOVE: action="love"; break;
      default: action="idle"; break;
    }
    face->playActionName(action, oneShot ? 1500 : 1);
}

void StarboyBehavior::setState(StarboyState next, bool oneShot) {
    if (currentState == next && face && face->actionActive()) return;
    const StarboyState previous = currentState;
    currentState = next;
    playProceduralState(next, oneShot);
    static const char* names[] = {
        "BOOT","IDLE","SLEEP","WAKEUP","SHAKE","LOW_BATTERY",
        "CHARGING","HAPPY","SAD","ANGRY","CURIOUS","LOVE","ERROR"
    };
    Serial.printf("[STATE] %s -> %s\n", names[(uint8_t)previous], names[(uint8_t)currentState]);
}

void StarboyBehavior::returnToBaseState() {
    reactionActive = false;
    idleActionActive = false;
    StarboyState target = baseState();
    if (target != currentState) setState(target, false);
    if (face) face->setMood((uint8_t)currentMood);
    scheduleNextIdleAction();
}

void StarboyBehavior::scheduleNextIdleAction() {
    // Random idle actions 2-3 times per minute (every 20-30 seconds).
    nextIdleActionAt = millis() + (uint32_t)random(20000, 30000);
}

void StarboyBehavior::scheduleNextMoodChange() {
    // A mood is a longer-lived personality state (roughly 10 minutes).
    nextMoodChangeAt = millis() + (uint32_t)random(540000, 660000);
}

void StarboyBehavior::changeMood(StarboyMood mood) {
    currentMood = mood;
    if (face) face->setMood((uint8_t)mood);
    Serial.printf("[MOOD] Mood changed to %u\n", (unsigned)mood);
    scheduleNextMoodChange();
}

void StarboyBehavior::playIdleRandomAction() {
    if (!face) return;
    const char* actions[] = {"play", "look_left", "look_right", "curious", "wink"};
    uint8_t choice = (uint8_t)random(0, 5);
    if (currentMood == StarboyMood::PLAYFUL && random(0,100)<70) choice=0;
    else if (currentMood == StarboyMood::SAD) choice=(uint8_t)random(1,3);
    else if (currentMood == StarboyMood::LOVE || currentMood == StarboyMood::KIND) choice=4;
    face->playActionName(actions[choice]);
    idleActionActive = true;
    Serial.printf("[PERSONALITY] Procedural action: %s\n", actions[choice]);
}

void StarboyBehavior::updateIdlePersonality() {
    const uint32_t now = millis();
    if ((int32_t)(now - nextMoodChangeAt) >= 0) {
        // The five personality moods requested for STARBOY.
        static const StarboyMood dailyMoods[] = {
            StarboyMood::SAD,
            StarboyMood::LOVE,
            StarboyMood::PLAYFUL,
            StarboyMood::AGGRESSIVE,
            StarboyMood::KIND
        };
        StarboyMood next = currentMood;
        while (next == currentMood) next = dailyMoods[random(0, 5)];
        changeMood(next);
    }

    if ((int32_t)(now - nextIdleActionAt) >= 0) {
        playIdleRandomAction();
        scheduleNextIdleAction();
    }
}

void StarboyBehavior::updateStateMachine() {
    if (!face) return;

    if (booting) {
        if (!face->actionActive()) {
            booting = false;
            setState(baseState(), false);
            if (face) face->setMood((uint8_t)currentMood);
            lastActivityAt = millis();
            scheduleNextIdleAction();
            scheduleNextMoodChange();
        }
        return;
    }

    if (sleepTransitionActive) {
        if (!face->actionActive()) {
            sleepTransitionActive = false;
            sleepAnimationEndedAt = millis();
            displaySleepRequested = true;
            Serial.println("[POWER] Sleep animation finished; screen off");
        }
        return;
    }

    if (currentState == StarboyState::SLEEP) {
        if (!displaySleepRequested && sleepAnimationEndedAt &&
            millis() - sleepAnimationEndedAt >= SLEEP_SCREEN_OFF_DELAY_MS) {
            displaySleepRequested = true;
            Serial.println("[POWER] Sleep timer elapsed; screen off");
        }
        return;
    }
    if (displaySleepRequested) return;
    if (reactionActive) {
        if (!face->actionActive()) returnToBaseState();
        return;
    }

    // Temporary procedural actions do not replace the persistent mood/state.
    if (idleActionActive) {
        if (!face->actionActive()) {
            idleActionActive = false;
            if (face) face->setMood((uint8_t)currentMood);
            scheduleNextIdleAction();
        }
        return;
    }

    const StarboyState target = baseState();
    if (target != currentState) {
        setState(target, false);
        if (target == StarboyState::IDLE) {
            scheduleNextIdleAction();
            scheduleNextMoodChange();
        }
        return;
    }

    if (currentState == StarboyState::IDLE) {
        if (target == StarboyState::IDLE && millis() - lastActivityAt >= SLEEP_AFTER_MS) {
            requestSleep("inactivity");
            return;
        }
        updateIdlePersonality();
    }

    // Критически низкий заряд (<= 10 %): грустное настроение + анимация love squish
    if (batteryAvailableFlag && batteryPercentValue >= 0 &&
        batteryPercentValue <= 10 && !chargingNow &&
        currentState != StarboyState::SLEEP) {
        if (!lowBatterySadActive) {
            lowBatterySadActive = true;
            currentMood = StarboyMood::SAD;
            if (face) {
                face->setMood((uint8_t)StarboyMood::SAD);
                face->playActionName("love", 1500);  // love squish анимация
            }
        }
    } else {
        lowBatterySadActive = false;
    }

    // Разряд батареи не должен мешать засыпанию: LOW_BATTERY тоже уходит во сне
    // по таймеру бездействия (если не идёт зарядка).
    if (currentState == StarboyState::LOW_BATTERY && !chargingNow &&
        millis() - lastActivityAt >= SLEEP_AFTER_MS) {
        requestSleep("inactivity (low battery)");
        return;
    }
}

void StarboyBehavior::update() {
    updateBattery();
    updateSensors();
    updateStateMachine();
}
