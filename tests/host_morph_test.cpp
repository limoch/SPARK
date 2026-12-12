#include <assert.h>
#include "../Firmware/STARBOY/MorphRenderer.h"
static void makeLayer(StarboyMorph::Layer& layer,float x,float y,uint16_t color){
  layer.count=48; layer.color=color;
  for(int i=0;i<48;i++) layer.p[i]={x+(float)(i%4),y+(float)(i/4)};
}
int main() {
  Arduino_GFX display;
  StarboyMorph::Pose a{}, b{}, c{};
  a.name="a"; b.name="b"; c.name="c";
  a.count=2; b.count=1; c.count=3;
  makeLayer(a.layers[0],40,40,0xFFFF); makeLayer(a.layers[1],160,40,0x07E0);
  makeLayer(b.layers[0],100,100,0x07FF);
  makeLayer(c.layers[0],150,140,0xF800); makeLayer(c.layers[1],30,150,0xFFFF); makeLayer(c.layers[2],80,60,0x07E0);
  StarboyMorph::Renderer renderer; renderer.begin(&display);
  renderer.setImmediate(&a);
  renderer.morphTo(&b,100,1000); renderer.update(450);
  assert(renderer.isActive());
  renderer.morphTo(&c,450,500); // interrupt at the visible in-between geometry
  assert(renderer.isActive());
  renderer.update(700); assert(renderer.isActive());
  renderer.update(1000); assert(!renderer.isActive());
  assert(renderer.currentName() && renderer.currentName()[0]=='c');
  return 0;
}
