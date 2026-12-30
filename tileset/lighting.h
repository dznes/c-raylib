#ifndef LIGHTING_H
#define LIGHTING_H

#include <stdbool.h>

#include "raylib.h"

// The light of the scene: a sun by day, a moon by night, and a torch.
// Knows nothing about tiles or players: it turns facts about a surface into
// the color to draw that surface with.
//
// Directions use the axes of the ground: x along the grid's columns, y along
// its rows, z up. Light colors are red, green and blue, each 0 .. 1.
// Treat the fields as read-only outside lighting.c.
typedef struct {
  bool enabled;    // false = everything is drawn at full brightness
  bool torchLit;
  float timeOfDay; // 0 = sunrise, 0.25 = noon, 0.5 = sunset, 0.75 = midnight

  // Worked out from the fields above by LightingUpdate
  Vector3 lightDirection; // unit vector pointing at the sun or the moon
  Vector3 lightColor;     // their light, already dimmed near the horizon
  float lightStrength;    // 0 (below the horizon) .. 1
  Vector3 ambientColor;   // light that reaches everything, even in shadow
  float torchReach;       // in tiles; flickers
} Lighting;

// Starts in the morning, with the torch lit.
Lighting LightingCreate(void);

// Reads the keyboard (T: lighting on/off, N: hold to advance the time of day,
// F: torch on/off) and works out the light. Call once per game frame.
void LightingUpdate(Lighting *lighting);

// Color to draw a surface with (multiply its picture by it).
//   surfaceNormal: unit vector sticking straight out of the surface
//   directLight:   how much of the sun or moon reaches it, 0 (in shadow) .. 1
//   torchDistance: distance from the torch, in tiles
Color LightingShade(const Lighting *lighting, Vector3 surfaceNormal,
                    float directLight, float torchDistance);

// Shadow, on the ground, of something one tile tall: points away from the
// light, and its length is in tiles (long when the light is low).
Vector2 LightingShadowDirection(const Lighting *lighting);

// How dark shadows are right now, 0 (none) .. 1.
float LightingShadowStrength(const Lighting *lighting);

// One line of text with the keys and the current state. Valid until the next
// call to TextFormat.
const char *LightingDescribe(const Lighting *lighting);

#endif // LIGHTING_H
