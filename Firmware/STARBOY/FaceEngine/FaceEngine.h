#pragma once
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include "face_core.h"
#include "../MorphRenderer.h"
#include "../Generated/AssetRegistry.h"
#include "../Config.h"
#include <esp_heap_caps.h>
#include <stdio.h>

// Geometry-based face renderer adapted from Deskbot's polygon/morph engine.
// Base eye poses and imported user poses are all rendered as geometry.
class FaceEngine {
public:
  bool begin(Arduino_GFX* target) {
    display = target;
    sceneRenderer.begin(target);
    if (!display) return false;
    pixels = (uint16_t*)heap_caps_malloc(240UL*240UL*2UL, MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (!pixels) pixels = (uint16_t*)malloc(240UL*240UL*2UL);
    if (!pixels) return false;
    face::rng = esp_random();
    anim.autoPoseCycle = false; // mood changes are explicit; never rotate moods on a timer
    anim.holdMs = 0x7fffffffUL;
    anim.segStart = millis();
    anim.nextBlink = millis() + 1800 + (esp_random() % 3200);
    return true;
  }
  void setMood(uint8_t mood) {
    static const char* moodNames[] = {
      "mood_calm", "mood_happy", "mood_curious", "mood_sleepy", "mood_grumpy",
      "mood_affectionate", "mood_excited", "mood_shy", "mood_bored", "mood_confused",
      "mood_proud", "mood_playful", "mood_worried", "mood_dreamy", "mood_sad",
      "mood_love", "mood_aggressive", "mood_kind"
    };
    const char* moodName = mood < (sizeof(moodNames)/sizeof(moodNames[0])) ? moodNames[mood] : "mood_calm";
    const StarboyMorph::Pose* customMood = starboy_assets::find(moodName);
    if (customMood) {
      if (!sceneMode) { buildEyePose(); sceneRenderer.setImmediate(&eyePoseScratch); }
      sceneRenderer.morphTo(customMood, millis(), 850);
      sceneMode = true; sceneReturningToEyes = false; actionRunning = false;
      return;
    }
    static const uint8_t map[] = {0,1,8,5,3,11,9,5,4,8,1,1,5,8,5,11,3,1};
    const uint8_t idx = map[mood < sizeof(map) ? mood : 0];
    if (idx != lastPose) { anim.forcePose = idx; lastPose = idx; }
   
    if (sceneMode) beginReturnToEyes(millis(), 850);
  }
  void setGaze(float x, float y) {
    x = constrain(x, -1.0f, 1.0f); y = constrain(y, -1.0f, 1.0f);
    if (fabsf(x-lastGazeX)<0.01f && fabsf(y-lastGazeY)<0.01f) return;
    lastGazeX=x; lastGazeY=y;
    anim.g0x = anim.gx; anim.g0y = anim.gy;
    anim.g1x = x * 45.0f; anim.g1y = y * 28.0f;
    anim.gStart = millis(); anim.gDur = 300; anim.gHold = 0;
  }
  void blinkNow() { anim.blinking = true; anim.blinkStart = millis(); }
  // Named one-shot actions are procedural: they morph the current eye geometry,
  // alter gaze/blink parameters, then return to the persistent mood.
  void playActionName(const char* name, uint32_t durationMs = 1400) {
    if (!name) return;
    const StarboyMorph::Pose* customPose = starboy_assets::find(name);
    if (!customPose) {
      char assetName[40];
      snprintf(assetName, sizeof(assetName), "action_%s", name);
      customPose = starboy_assets::find(assetName);
    }
    if (customPose) {
      if (!sceneMode) { buildEyePose(); sceneRenderer.setImmediate(&eyePoseScratch); }
      sceneRenderer.morphTo(customPose, millis(), 700);
      sceneMode = true; sceneReturningToEyes = false;
      actionUntil = millis() + durationMs; actionRunning = true;
      return;
    }

    uint8_t pose = lastPose == 255 ? 0 : lastPose;
    if (!strcmp(name, "look_left")) { setGaze(-1.0f, 0.0f); durationMs=1100; }
    else if (!strcmp(name, "look_right")) { setGaze(1.0f, 0.0f); durationMs=1100; }
    else if (!strcmp(name, "look_up")) { setGaze(0.0f, -1.0f); durationMs=1000; }
    else if (!strcmp(name, "look_down")) { setGaze(0.0f, 1.0f); durationMs=1000; }
    else if (!strcmp(name, "curious")) { pose=8; setGaze(0.35f,-0.25f); }
    else if (!strcmp(name, "play")) { pose=9; setGaze(-0.25f,0.15f); }
    else if (!strcmp(name, "wink")) { blinkNow(); durationMs=700; }
    else if (!strcmp(name, "shake")) { pose=10; blinkNow(); }
    else if (!strcmp(name, "sleep")) { pose=5; setGaze(0.0f,0.25f); }
    else if (!strcmp(name, "wakeup")) { pose=6; blinkNow(); }
    else if (!strcmp(name, "boot")) { pose=0; durationMs=BOOT_ACTION_MS; }
    else if (!strcmp(name, "love")) { pose=11; }
    else if (!strcmp(name, "happy")) { pose=1; }
    else if (!strcmp(name, "sad")) { pose=5; }
    else if (!strcmp(name, "angry") || !strcmp(name, "aggressive")) { pose=3; }
    else if (!strcmp(name, "kind")) { pose=1; }
    else if (!strcmp(name, "idle")) { setGaze(0,0); durationMs=1; }

    if (sceneMode) {
      // Morph from the custom scene into the exact eye pose used by this action.
      anim.cur=pose; anim.nxt=pose; anim.morphing=false; anim.forcePose=-1; lastPose=pose;
      beginReturnToEyes(millis(), 700);
    } else if (pose != lastPose) { anim.forcePose=pose; lastPose=pose; }
    actionUntil = millis() + durationMs; actionRunning = durationMs > 1;
  }
  bool actionActive() const { return actionRunning && (int32_t)(millis()-actionUntil)<0; }
  void cancelAction() { actionRunning=false; setGaze(0,0); }
  void setParallaxOffset(int16_t x, int16_t y) { setGaze((float)x/9.0f,(float)y/9.0f); }
  // Call after a full-screen geometry scene or LCD power cycle.
  // The next face frame clears the canvas before drawing the eyes again.
  void invalidate() { firstFrame = false; havePrevious = false; lastFrameAt = 0; sceneRenderer.markDirty(); }
  void update() {
    if (!display) return;
    if (actionRunning && !actionActive()) actionRunning = false;
    if (sceneMode) {
      sceneRenderer.update(millis());
      if (sceneReturningToEyes && !sceneRenderer.isActive()) {
        sceneMode=false; sceneReturningToEyes=false; firstFrame=false; havePrevious=false;
      } else return;
    }
    const uint32_t nowMs = millis();
    if (lastFrameAt && nowMs - lastFrameAt < 16) return;
    lastFrameAt = nowMs;
    const uint32_t started = micros();
    if (!firstFrame) { display->fillScreen(0x0000); firstFrame = true; }
    face::Eye left, right;
    const uint32_t geometryStart = micros();
    face::frame(anim, millis(), left, right);
    int x0=239,y0=239,x1=0,y1=0;
    face::bbox(left,x0,y0,x1,y1); face::bbox(right,x0,y0,x1,y1);
    const uint32_t geometryUs = micros() - geometryStart;
    if (havePrevious) {
      x0=min(x0,prevX0); y0=min(y0,prevY0);
      x1=max(x1,prevX1); y1=max(y1,prevY1);
    }
    x0=max(0,(x0-2)&~1); y0=max(0,(y0-2)&~1);
    x1=min(240,(x1+3)&~1); y1=min(240,(y1+3)&~1);
    const int w=x1-x0,h=y1-y0;
    prevX0=x0; prevY0=y0; prevX1=x1; prevY1=y1; havePrevious=true;
    if (w<=0 || h<=0) return;
    // Fixed-size workspace: no heap allocation in the frame loop.
    if ((size_t)w*h > 240UL*240UL) {
      display->fillScreen(0x0000);
      return;
    }
    const uint32_t rasterStart = micros();
    memset(pixels,0,(size_t)w*h*2);
    face::fill(left,pixels,w,h,x0,y0,face::WHITE85);
    face::fill(right,pixels,w,h,x0,y0,face::WHITE85);
    const uint32_t rasterUs = micros() - rasterStart;
    const uint32_t transferStart = micros();
    display->draw16bitRGBBitmap(x0,y0,pixels,w,h);
    const uint32_t transferUs = micros() - transferStart;
    const uint32_t elapsed=micros()-started;
    frames++; renderUs+=elapsed; geometryTotalUs+=geometryUs;
    rasterTotalUs+=rasterUs; transferTotalUs+=transferUs;
    if (millis()-windowAt>=5000) {
      Serial.printf("[FACE] fps=%.1f geometry=%luus raster=%luus spi=%luus total=%luus\n",
        (float)frames*1000.0f/(float)(millis()-windowAt),
        (unsigned long)(frames?geometryTotalUs/frames:0),
        (unsigned long)(frames?rasterTotalUs/frames:0),
        (unsigned long)(frames?transferTotalUs/frames:0),
        (unsigned long)(frames?renderUs/frames:0));
      frames=0; renderUs=0; geometryTotalUs=0; rasterTotalUs=0; transferTotalUs=0; windowAt=millis();
    }
  }
private:
  void buildEyePose() {
    face::Eye left, right;
    face::frame(anim, millis(), left, right);
    eyePoseScratch.name="__face_eyes"; eyePoseScratch.count=2;
    for(uint8_t e=0;e<2;e++) {
      StarboyMorph::Layer& layer=eyePoseScratch.layers[e];
      layer.color=face::WHITE85; layer.count=NPTS;
      const face::Eye& eye=e?right:left;
      for(uint8_t i=0;i<NPTS;i++) layer.p[i]={eye.p[i][0],eye.p[i][1]};
    }
  }
  void beginReturnToEyes(uint32_t now, uint16_t durationMs) {
    buildEyePose();
    sceneRenderer.morphTo(&eyePoseScratch, now, durationMs);
    sceneMode=true; sceneReturningToEyes=true;
  }

  Arduino_GFX* display=nullptr;
  StarboyMorph::Renderer sceneRenderer;
  StarboyMorph::Pose eyePoseScratch; // static object storage; keep large pose off the loop stack
  bool sceneMode=false;
  bool sceneReturningToEyes=false;
  uint16_t* pixels=nullptr;
  face::Anim anim;
  uint8_t lastPose=255;
  float lastGazeX=99.0f,lastGazeY=99.0f;
  int prevX0=0,prevY0=0,prevX1=0,prevY1=0;
  bool havePrevious=false;
  bool firstFrame=false;
  uint32_t lastFrameAt=0;
  uint32_t windowAt=0,frames=0,renderUs=0,geometryTotalUs=0,rasterTotalUs=0,transferTotalUs=0;
  uint32_t actionUntil=0;
  bool actionRunning=false;
};
