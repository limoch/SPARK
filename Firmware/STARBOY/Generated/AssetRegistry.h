#pragma once
#include <string.h>
#include "../MorphRenderer.h"
// The Pixel-to-Geometry Studio adds generated pose includes and lookup entries here.
#include "boot.pose.h"
#include "mood_sad.pose.h"
namespace starboy_assets {
inline const StarboyMorph::Pose* find(const char* name) {
  if (!strcmp(name, "boot")) return &BOOT;
  if (!strcmp(name, "mood_sad")) return &MOOD_SAD;
  return nullptr;
}
} // namespace starboy_assets
