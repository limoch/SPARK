#pragma once
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

// Geometry-only scene morphing. Every pose is a set of filled polygon layers.
// The renderer snapshots the *visible* geometry before every new transition,
// so a new request can safely interrupt an unfinished morph.
namespace StarboyMorph {
static const uint8_t MAX_LAYERS = 16;
static const uint8_t POINTS = 48;
struct Vec2 { float x, y; };
struct Layer { uint16_t color; uint8_t count; Vec2 p[POINTS]; };
struct Pose { const char* name; uint8_t count; Layer layers[MAX_LAYERS]; };

static inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
static inline float easeInOutCubic(float t) {
  t = clamp01(t);
  return t < 0.5f ? 4.f*t*t*t : 1.f - powf(-2.f*t+2.f, 3.f)*0.5f;
}

class Renderer {
public:
  void begin(Arduino_GFX* gfx) { display = gfx; }
  bool ready() const { return display != nullptr; }
  bool isActive() const { return active; }
  const char* currentName() const { return poseName; }

  void setImmediate(const Pose* pose) {
    if (!pose || pose->count > MAX_LAYERS) return;
    copyPose(current, *pose); copyPose(target, *pose);
    hasPose = true; active = false; poseName = pose->name; dirty = true;
  }

  void morphTo(const Pose* pose, uint32_t now, uint16_t durationMs = 650) {
    if (!pose || pose->count > MAX_LAYERS) return;
    if (!hasPose) { setImmediate(pose); return; }
    // Snapshot what is on screen at this exact timestamp, not the old source pose.
    evaluate(now, current);
    copyPose(target, *pose);
    normalizeTopology(current, target);
    startedAt = now; duration = durationMs ? durationMs : 1;
    active = true; poseName = pose->name; dirty = true;
  }

  void update(uint32_t now) {
    if (!display || !hasPose) return;
    evaluate(now, framePose);
    if (!dirty && !active) return;
    const uint32_t started=micros();
    int x0=239,y0=239,x1=0,y1=0;
    bounds(framePose,x0,y0,x1,y1);
    if (havePreviousBounds) {
      x0=min(x0,prevX0); y0=min(y0,prevY0);
      x1=max(x1,prevX1); y1=max(y1,prevY1);
    }
    x0=max(0,x0-2); y0=max(0,y0-2);
    x1=min(240,x1+3); y1=min(240,y1+3);
    if (forceFullClear || !havePreviousBounds) display->fillScreen(0x0000);
    else if (x1>x0 && y1>y0) display->fillRect(x0,y0,x1-x0,y1-y0,0x0000);
    for (uint8_t l=0; l<framePose.count; ++l) fillPolygon(framePose.layers[l]);
    prevX0=x0; prevY0=y0; prevX1=x1; prevY1=y1;
    havePreviousBounds=true; forceFullClear=false;
    dirty = active;
    if (!active) copyPose(current, framePose);
    morphFrames++; morphRenderUs += micros()-started;
    if (millis()-statsAt>=5000) {
      Serial.printf("[MORPH] fps=%.1f avg_draw=%luus\n",
        (float)morphFrames*1000.0f/(float)(millis()-statsAt),
        (unsigned long)(morphFrames?morphRenderUs/morphFrames:0));
      morphFrames=0; morphRenderUs=0; statsAt=millis();
    }
  }

  void markDirty() { dirty = true; havePreviousBounds = false; forceFullClear = true; }

private:
  Arduino_GFX* display = nullptr;
  Pose current{}, target{}, framePose{}, matchScratch{};
  uint32_t startedAt = 0;
  uint16_t duration = 650;
  bool active = false, dirty = false, hasPose = false;
  const char* poseName = "none";
  int prevX0=0,prevY0=0,prevX1=0,prevY1=0;
  bool havePreviousBounds=false, forceFullClear=true;
  uint32_t statsAt=0,morphFrames=0,morphRenderUs=0;

  static void copyPose(Pose& dst, const Pose& src) {
    dst.count = src.count; dst.name = src.name;
    memcpy(dst.layers, src.layers, sizeof(Layer) * src.count);
  }
  static Vec2 centroid(const Layer& l) {
    Vec2 c{0,0}; if (!l.count) return c;
    for (uint8_t i=0;i<l.count;i++){c.x+=l.p[i].x;c.y+=l.p[i].y;}
    c.x/=l.count; c.y/=l.count; return c;
  }
  static Layer collapsed(const Layer& reference, uint16_t color) {
    Layer out{}; out.color=color; out.count=POINTS; Vec2 c=centroid(reference);
    for(uint8_t i=0;i<POINTS;i++) out.p[i]=c;
    return out;
  }
  static float layerArea(const Layer& l) {
    if(l.count<3) return 0.f;
    float area=0.f;
    for(uint8_t i=0;i<l.count;i++) {
      const Vec2& a=l.p[i]; const Vec2& b=l.p[(i+1)%l.count];
      area += a.x*b.y-b.x*a.y;
    }
    return fabsf(area)*0.5f;
  }
  static float matchCost(const Layer& a,const Layer& b) {
    const Vec2 ca=centroid(a), cb=centroid(b);
    const float dx=ca.x-cb.x, dy=ca.y-cb.y;
    const float distance=(dx*dx+dy*dy)/(240.f*240.f);
    const float aa=layerArea(a)+1.f, ab=layerArea(b)+1.f;
    const float area=fabsf(logf(aa/ab))*0.35f;
    const uint16_t ac=a.color,bc=b.color;
    const float dr=(float)((ac>>11)&31)-(float)((bc>>11)&31);
    const float dg=(float)((ac>>5)&63)-(float)((bc>>5)&63);
    const float db=(float)(ac&31)-(float)(bc&31);
    const float color=(dr*dr+dg*dg+db*db)/(31.f*31.f+63.f*63.f+31.f*31.f)*0.20f;
    return distance+area+color;
  }
  void normalizeTopology(Pose& a, Pose& b) {
    // Match target layers to the current visible layers by center, area and color.
    // This is more robust than trusting independently generated palette order.
    copyPose(matchScratch,b);
    bool used[MAX_LAYERS]={false};
    const uint8_t sourceCount=a.count, targetCount=matchScratch.count;
    uint8_t outCount=0;
    for(uint8_t i=0;i<sourceCount;i++) {
      int best=-1; float bestCost=1.0e9f;
      for(uint8_t j=0;j<targetCount;j++) if(!used[j]) {
        const float cost=matchCost(a.layers[i],matchScratch.layers[j]);
        if(cost<bestCost){bestCost=cost;best=j;}
      }
      if(best>=0) {
        b.layers[outCount++]=matchScratch.layers[best]; used[best]=true;
      } else {
        b.layers[outCount++]=collapsed(a.layers[i],a.layers[i].color);
      }
    }
    for(uint8_t j=0;j<targetCount && outCount<MAX_LAYERS;j++) if(!used[j]) {
      a.layers[outCount]=collapsed(matchScratch.layers[j],matchScratch.layers[j].color);
      b.layers[outCount]=matchScratch.layers[j];
      ++outCount;
    }
    a.count=b.count=outCount;
    for(uint8_t i=0;i<outCount;i++) {
      Layer& x=a.layers[i]; Layer& y=b.layers[i];
      if(x.count<3) x=collapsed(y,y.color);
      if(y.count<3) y=collapsed(x,x.color);
      resampleFixed(x); resampleFixed(y);
    }
  }
  static void resampleFixed(Layer& l) {
    if(l.count==POINTS) return;
    if(l.count<3) { l.count=POINTS; return; }
    Vec2 src[POINTS]; const uint8_t n=l.count;
    for(uint8_t i=0;i<POINTS;i++) {
      float q=(float)i*n/POINTS; uint8_t k=(uint8_t)q; float f=q-k;
      const Vec2& p0=l.p[k%n]; const Vec2& p1=l.p[(k+1)%n];
      src[i]={p0.x+(p1.x-p0.x)*f,p0.y+(p1.y-p0.y)*f};
    }
    memcpy(l.p,src,sizeof(src)); l.count=POINTS;
  }
  void evaluate(uint32_t now, Pose& out) {
    if(!hasPose && current.count==0 && target.count==0) return;
    if(!active) { copyPose(out,current); hasPose=true; return; }
    float t=clamp01((float)(uint32_t)(now-startedAt)/(float)duration);
    float u=easeInOutCubic(t); out.count=target.count; out.name=target.name;
    for(uint8_t l=0;l<out.count;l++) {
      out.layers[l].count=POINTS;
      const uint16_t ca=current.layers[l].color, cb=target.layers[l].color;
      const uint8_t ar=(ca>>11)&31, ag=(ca>>5)&63, ab=ca&31;
      const uint8_t br=(cb>>11)&31, bg=(cb>>5)&63, bb=cb&31;
      const uint8_t rr=(uint8_t)(ar+(br-ar)*u), rg=(uint8_t)(ag+(bg-ag)*u), rb=(uint8_t)(ab+(bb-ab)*u);
      out.layers[l].color=(uint16_t)((rr<<11)|(rg<<5)|rb);
      for(uint8_t i=0;i<POINTS;i++) {
        const Vec2& a=current.layers[l].p[i]; const Vec2& b=target.layers[l].p[i];
        out.layers[l].p[i]={a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u};
      }
    }
    hasPose=true;
    if(t>=1.f){copyPose(current,target);copyPose(out,current);active=false;poseName=target.name;}
  }
  static void bounds(const Pose& pose,int& x0,int& y0,int& x1,int& y1) {
    for(uint8_t l=0;l<pose.count;l++) for(uint8_t i=0;i<pose.layers[l].count;i++) {
      const Vec2& p=pose.layers[l].p[i];
      x0=min(x0,(int)floorf(p.x)); y0=min(y0,(int)floorf(p.y));
      x1=max(x1,(int)ceilf(p.x)+1); y1=max(y1,(int)ceilf(p.y)+1);
    }
  }
  void fillPolygon(const Layer& layer) {
    const uint8_t n=layer.count; if(n<3) return;
    float minY=239.f,maxY=0.f;
    for(uint8_t i=0;i<n;i++){minY=fminf(minY,layer.p[i].y);maxY=fmaxf(maxY,layer.p[i].y);}
    int y0=max(0,(int)floorf(minY)), y1=min(239,(int)ceilf(maxY));
    float xs[POINTS];
    for(int y=y0;y<=y1;y++) {
      uint8_t hits=0; const float scan=y+0.5f;
      for(uint8_t i=0;i<n;i++) {
        const Vec2& a=layer.p[i]; const Vec2& b=layer.p[(i+1)%n];
        if((a.y<=scan&&b.y>scan)||(b.y<=scan&&a.y>scan))
          xs[hits++]=a.x+(scan-a.y)*(b.x-a.x)/(b.y-a.y);
      }
      for(uint8_t i=1;i<hits;i++){float v=xs[i];int j=i-1;while(j>=0&&xs[j]>v){xs[j+1]=xs[j];--j;}xs[j+1]=v;}
      for(uint8_t i=0;i+1<hits;i+=2){int x0=max(0,(int)ceilf(xs[i]));int x1=min(239,(int)floorf(xs[i+1]));if(x1>=x0)display->drawFastHLine(x0,y,x1-x0+1,layer.color);}
    }
  }
};
} // namespace StarboyMorph
