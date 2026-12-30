#include "lighting.h"

#include <math.h>

#include "raymath.h"

//------------------------------------------------------------------------------
// Time of day
//------------------------------------------------------------------------------
#define START_TIME_OF_DAY 0.08f      // mid-morning: long shadows
#define TIME_OF_DAY_PER_SECOND 0.08f // while N is held
#define SUNRISE_HOUR 6.0f            // the clock shown at time of day 0

//------------------------------------------------------------------------------
// Path of the sun, seen from above the grid. On screen, columns run to the
// lower right and rows to the lower left.
//------------------------------------------------------------------------------
// The sun rises on the right of the screen and sets on the left
static const Vector2 SUNRISE_SIDE = {0.7071f, -0.7071f};
// It leans towards the back of the scene all day, so shadows fall towards
// the viewer and are never hidden behind what casts them
static const Vector2 BACK_SIDE = {-0.7071f, -0.7071f};
#define SUN_LEAN 0.5f

// Light fades in over this much height above the horizon (1 = straight up)
#define HORIZON_FADE 0.25f

//------------------------------------------------------------------------------
// Colors: red, green, blue, each 0 .. 1
//------------------------------------------------------------------------------
static const Vector3 SUN_LOW_COLOR = {1.00f, 0.55f, 0.25f}; // sunrise, sunset
static const Vector3 SUN_HIGH_COLOR = {1.00f, 0.97f, 0.90f};
#define SUN_BRIGHTNESS 0.85f
#define SUN_HIGH_HEIGHT 0.6f // from this height up the sun is fully white

static const Vector3 MOON_COLOR = {0.45f, 0.55f, 0.90f};
#define MOON_BRIGHTNESS 0.35f

static const Vector3 DAY_AMBIENT_COLOR = {0.42f, 0.45f, 0.52f};
static const Vector3 NIGHT_AMBIENT_COLOR = {0.10f, 0.13f, 0.26f};

static const Vector3 TORCH_COLOR = {1.00f, 0.72f, 0.40f};
#define TORCH_REACH 4.5f // tiles

//------------------------------------------------------------------------------
// Shadows
//------------------------------------------------------------------------------
#define MAX_SHADOW_LENGTH 1.5f // tiles, for something one tile tall
#define SHADOW_DARKNESS 0.25f  // opacity of a shadow in full light

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------

// 0 below edge0, 1 above edge1, and a smooth S-shaped rise in between
static float SmoothStep(float edge0, float edge1, float x) {
  float t = Clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

// Works out the light from the time of day
static void WorkOutLight(Lighting *lighting) {
  // The sun goes once around a circle per day: up for the first half
  float angle = lighting->timeOfDay * 2.0f * PI;
  float sunHeight = sinf(angle); // -1 (midnight) .. 1 (noon)
  float sunSide = cosf(angle);   // 1 at sunrise, -1 at sunset

  // By night the moon lights the scene, from where the sun would be if the
  // night were a day
  bool isDay = (sunHeight >= 0.0f);
  float height = fabsf(sunHeight);
  float side = isDay ? sunSide : -sunSide;

  lighting->lightDirection = Vector3Normalize((Vector3){
      side * SUNRISE_SIDE.x + SUN_LEAN * BACK_SIDE.x,
      side * SUNRISE_SIDE.y + SUN_LEAN * BACK_SIDE.y,
      height,
  });

  // Both fade out at the horizon, which leaves a dim twilight in between
  lighting->lightStrength = SmoothStep(0.0f, HORIZON_FADE, height);

  if (isDay) {
    Vector3 sunColor = Vector3Lerp(SUN_LOW_COLOR, SUN_HIGH_COLOR,
                                   SmoothStep(0.0f, SUN_HIGH_HEIGHT, height));
    lighting->lightColor =
        Vector3Scale(sunColor, SUN_BRIGHTNESS * lighting->lightStrength);
  } else {
    lighting->lightColor =
        Vector3Scale(MOON_COLOR, MOON_BRIGHTNESS * lighting->lightStrength);
  }

  // The sky stays bright a little after sunset and before sunrise
  float skyBrightness = SmoothStep(-0.15f, HORIZON_FADE, sunHeight);
  lighting->ambientColor =
      Vector3Lerp(NIGHT_AMBIENT_COLOR, DAY_AMBIENT_COLOR, skyBrightness);

  // Two waves of different speeds make an irregular flicker
  float time = (float)GetTime();
  float flicker = 0.05f * sinf(time * 13.0f) + 0.03f * sinf(time * 7.3f + 1.0f);
  lighting->torchReach = TORCH_REACH * (1.0f + flicker);
}

static unsigned char ToColorChannel(float light) {
  return (unsigned char)(Clamp(light, 0.0f, 1.0f) * 255.0f);
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------

Lighting LightingCreate(void) {
  Lighting lighting = {0};

  lighting.enabled = true;
  lighting.torchLit = true;
  lighting.timeOfDay = START_TIME_OF_DAY;
  WorkOutLight(&lighting);

  return lighting;
}

void LightingUpdate(Lighting *lighting) {
  if (IsKeyPressed(KEY_T))
    lighting->enabled = !lighting->enabled;
  if (IsKeyPressed(KEY_F))
    lighting->torchLit = !lighting->torchLit;

  if (IsKeyDown(KEY_N)) {
    lighting->timeOfDay += TIME_OF_DAY_PER_SECOND * GetFrameTime();
    lighting->timeOfDay -= floorf(lighting->timeOfDay); // wraps at midnight
  }

  WorkOutLight(lighting);
}

Color LightingShade(const Lighting *lighting, Vector3 surfaceNormal,
                    float directLight, float torchDistance) {
  if (!lighting->enabled)
    return WHITE;

  // A surface facing the light gets all of it, one turned away gets none
  float facing = Vector3DotProduct(surfaceNormal, lighting->lightDirection);
  float direct = fmaxf(facing, 0.0f) * Clamp(directLight, 0.0f, 1.0f);

  Vector3 light = Vector3Add(lighting->ambientColor,
                             Vector3Scale(lighting->lightColor, direct));

  if (lighting->torchLit && torchDistance < lighting->torchReach) {
    // Squared, so the light is strong near the torch and fades out gently
    float closeness = 1.0f - torchDistance / lighting->torchReach;
    light = Vector3Add(light, Vector3Scale(TORCH_COLOR, closeness * closeness));
  }

  // A picture can only be darkened by its color, so the light stops at 1
  return (Color){ToColorChannel(light.x), ToColorChannel(light.y),
                 ToColorChannel(light.z), 255};
}

Vector2 LightingShadowDirection(const Lighting *lighting) {
  Vector3 direction = lighting->lightDirection;
  Vector2 towardsLight = {direction.x, direction.y};
  float flatLength = Vector2Length(towardsLight);

  if (flatLength < 0.001f) // light straight above: no shadow to the side
    return (Vector2){0};

  // The lower the light, the longer the shadow
  float shadowLength =
      fminf(flatLength / fmaxf(direction.z, 0.05f), MAX_SHADOW_LENGTH);

  return Vector2Scale(towardsLight, -shadowLength / flatLength);
}

float LightingShadowStrength(const Lighting *lighting) {
  if (!lighting->enabled)
    return 0.0f;

  return SHADOW_DARKNESS * lighting->lightStrength;
}

const char *LightingDescribe(const Lighting *lighting) {
  float hours = fmodf(SUNRISE_HOUR + lighting->timeOfDay * 24.0f, 24.0f);
  int hour = (int)hours;
  int minute = (int)((hours - (float)hour) * 60.0f);

  return TextFormat("( T ) lighting %s   ( N ) time %02d:%02d   ( F ) torch %s",
                    lighting->enabled ? "on" : "off", hour, minute,
                    lighting->torchLit ? "on" : "off");
}
