#include <assert.h>
#include "../Firmware/STARBOY/FaceEngine/FaceEngine.h"
int main(){ Arduino_GFX gfx; FaceEngine face; assert(face.begin(&gfx)); face.setMood(14); face.playActionName("look_left"); for(int i=0;i<80;i++) face.update(); return 0; }
