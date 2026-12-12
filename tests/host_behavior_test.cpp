#include <assert.h>
#include "../Firmware/STARBOY/StarboyBehavior.h"
int main(){ Arduino_GFX gfx; FaceEngine face; assert(face.begin(&gfx)); StarboyBehavior behavior; behavior.begin(&face); for(int i=0;i<10;i++){behavior.update();face.update();} assert(behavior.state()==StarboyState::BOOT || behavior.state()==StarboyState::IDLE); return 0; }
