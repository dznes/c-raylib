#include "skill_fx.h"

#include <math.h>

#include "raymath.h"
#include "rlgl.h"

//------------------------------------------------------------------------------
// Settings
//------------------------------------------------------------------------------
// Effects at the height of a chest are this far above the feet, in pixels
#define CHEST_HEIGHT 56.0f
// The ground is seen from above at a slant: a circle on it is this flat
#define GROUND_FLATNESS 0.45f
#define ARC_SEGMENTS 40
// A shape has an edge, as if inked, smoothed over this many pixels
#define EDGE 2.4f
// The shapes are see-through, and their glow a little: what is behind an
// effect shows through it
#define SHAPE_OPACITY 0.32f
#define GLOW_OPACITY 0.22f
// Where a skill has a picture, that is what is seen of it: its shapes are
// only this much of what they would be
#define SHAPES_WITH_PICTURE 0.5f
// The marks of a blow are kept small and faint: its star this much of its
// size, the lines of force and the stars that twinkle this solid
#define STAR_SIZE 0.7f
#define ACCENT_OPACITY 0.45f
// And the scene takes little notice of it: this much of the light, the
// shaking and the flash each style would give
#define LIGHT_SHARE 0.6f
#define SHAKE_SHARE 0.35f
#define FLASH_SHARE 0.25f
// An effect leaves itself behind as it moves: it is drawn again as it was
// this much of its time ago, and twice that, each fainter. That smears
// whatever moves fast along its way.
#define SMEAR_STEP 0.035f
static const float SMEAR_OPACITY[] = {0.22f, 0.85f}; // oldest first
#define SMEAR_COUNT 2
// The white core of a shape is this much of its width
#define CORE 0.45f

// An icon shows its effect this far through, and this much smaller
#define ICON_MOMENT 0.5f
#define ICON_SIZE 0.42f

// The light an effect gives off reaches this far over the ground, in pixels
#define LIGHT_REACH 190.0f
// A blow shakes the scene for this long, and flashes over it for this long
#define SHAKE_SECONDS 0.28f
#define FLASH_SECONDS 0.09f

// For each style: how long it is shown, in seconds; what each of its count
// adds; how bright the light it gives off is; how far through its time its
// blow lands; how hard that shakes the scene, in pixels; and how bright the
// flash of it is, 0 .. 1
static const float STYLES[SKILL_FX_STYLE_COUNT][6] = {
    [SKILL_FX_SLASH] = {0.47f, 0.07f, 0.55f, 0.15f, 3.0f, 0.0f},
    [SKILL_FX_STAB] = {0.42f, 0.08f, 0.50f, 0.25f, 2.5f, 0.0f},
    [SKILL_FX_BURST] = {0.65f, 0.0f, 0.90f, 0.0f, 5.0f, 0.12f},
    [SKILL_FX_BOLTS] = {0.59f, 0.14f, 0.90f, 0.25f, 3.0f, 0.0f},
    [SKILL_FX_PILLAR] = {1.06f, 0.0f, 1.00f, 0.0f, 3.0f, 0.0f},
    [SKILL_FX_NOVA] = {1.00f, 0.08f, 0.90f, 0.0f, 5.0f, 0.15f},
    [SKILL_FX_STORM] = {1.53f, 0.0f, 0.80f, 0.1f, 1.5f, 0.0f},
    [SKILL_FX_METEOR] = {1.00f, 0.22f, 1.30f, 0.4f, 9.0f, 0.30f},
    [SKILL_FX_SHOTS] = {0.42f, 0.08f, 0.50f, 0.5f, 1.5f, 0.0f},
    [SKILL_FX_BEAM] = {0.71f, 0.0f, 1.00f, 0.1f, 4.0f, 0.10f},
    [SKILL_FX_AURA] = {1.42f, 0.0f, 0.70f, 0.0f, 0.0f, 0.0f},
    [SKILL_FX_HEAL] = {1.42f, 0.0f, 0.80f, 0.0f, 0.0f, 0.0f},
    [SKILL_FX_SHOCKWAVE] = {0.83f, 0.08f, 0.80f, 0.0f, 6.0f, 0.12f},
    [SKILL_FX_CROSS] = {0.94f, 0.0f, 1.10f, 0.03f, 4.0f, 0.25f},
    [SKILL_FX_SPIN] = {0.83f, 0.05f, 0.60f, 0.1f, 2.5f, 0.0f},
    [SKILL_FX_RAIN] = {0.89f, 0.02f, 0.60f, 0.3f, 1.5f, 0.0f},
};

//------------------------------------------------------------------------------
// The pictures
//------------------------------------------------------------------------------
// From the directory of the program, which is next to this one
#define SPRITES_PATH "../character/resources/effects.png"
// A picture is a little see-through, and glows a little
#define SPRITE_OPACITY 0.62f
#define SPRITE_GLOW 0.1f
// What flies from the user to the target takes at least this much of the
// effect's time to get there
#define FLIGHT_SHARE 0.35f

// Where the frames of a picture are in the sheet
typedef struct {
  int x, y;          // of its first cell
  int width, height; // of a cell
  int frames, perLine;
  bool standsOnEdge; // a frame stands on the lower edge of its cell
} SpriteArea;

#include "skill_sprites.h" // SPRITE_AREAS, written by tools/make_effect_sheets.py

// Where a picture goes
typedef enum {
  PLACE_BY_STYLE = 0,   // the style of the effect draws it: see DrawEffect
  PLACE_TARGET_GROUND,  // on the ground where the target stands
  PLACE_TARGET_CHEST,   // on the target
  PLACE_TARGET_ABOVE,   // over the target's head
  PLACE_TARGET_FLIPPED, // on the target, mirrored to come from the user
  PLACE_TARGET_TURNED,  // on the target, turned to point away from the user
  PLACE_PATH,           // between the user and the target, turned their way
  PLACE_FLY,            // it flies from the user to the target
  PLACE_SELF_GROUND,    // on the ground where the user stands
  PLACE_SELF_CHEST,     // on the user
  PLACE_SELF_ABOVE,     // over the user's head
} SpritePlace;

// How a picture is shown
typedef struct {
  SpritePlace place;
  float scale;           // 1 = as big as it is in the sheet
  float framesPerSecond; // 0 = its frames once, over the time it is shown
  float haste;           // played once: this many times as fast, then held
  bool takesColor;       // it is gray, and shown in the skill's color
  float shiftX, shiftY;  // moved by this much of its cell; x away from the user
  SkillSprite then;      // by style: the picture of what follows
} SpriteLook;

static const SpriteLook SPRITE_LOOKS[SKILL_SPRITE_COUNT] = {
    [SKILL_SPRITE_FIRE_RING] = {PLACE_SELF_GROUND, 1.6f, 0, 1, false, 0, 0, 0},
    [SKILL_SPRITE_EXPLOSION] = {PLACE_TARGET_GROUND, 1.3f, 0, 1, false, 0, 0, 0},
    [SKILL_SPRITE_LAVA_BLAST] = {PLACE_TARGET_GROUND, 1.8f, 0, 1, false, 0, 0, 0},
    [SKILL_SPRITE_DUST_RING] = {PLACE_TARGET_GROUND, 1.5f, 0, 1, false, 0, 0, 0},
    [SKILL_SPRITE_HIT] = {PLACE_TARGET_CHEST, 1.5f, 0, 1, false, 0, 0, 0},
    [SKILL_SPRITE_STRIKE] = {PLACE_BY_STYLE, 1.0f, 0, 1, true, 0, 0, 0},
    // The ball ends in the lower corner of its cell: that is on the target
    [SKILL_SPRITE_LIGHT_BALL] = {PLACE_TARGET_FLIPPED, 1.0f, 0, 1, false,
                                 0.25f, -0.25f, 0},
    [SKILL_SPRITE_BLUE_FIRE] = {PLACE_TARGET_GROUND, 0.9f, 0, 1, false, 0, 0, 0},
    [SKILL_SPRITE_FLAME] = {PLACE_TARGET_GROUND, 0.8f, 0, 1, true, 0, 0, 0},
    [SKILL_SPRITE_CLAW] = {PLACE_TARGET_GROUND, 1.2f, 0, 1, false, 0, 0, 0},
    [SKILL_SPRITE_FLASH_SIGN] = {PLACE_TARGET_ABOVE, 1.0f, 0, 1.6f, false, 0, 0,
                                 0},
    [SKILL_SPRITE_IMPACT_DUST] = {PLACE_TARGET_FLIPPED, 1.0f, 0, 1, false, 0, 0,
                                  0},
    [SKILL_SPRITE_POISON] = {PLACE_TARGET_GROUND, 1.0f, 0, 1, true, 0, 0, 0},
    [SKILL_SPRITE_CRACKS] = {PLACE_TARGET_GROUND, 1.3f, 0, 2.0f, false, 0, 0, 0},
    [SKILL_SPRITE_RINGS] = {PLACE_PATH, 1.4f, 0, 1, true, 0, 0, 0},
    [SKILL_SPRITE_SPIKE] = {PLACE_TARGET_TURNED, 0.55f, 0, 1, true, 0.2f, 0, 0},
    [SKILL_SPRITE_FIREBALL] = {PLACE_BY_STYLE, 1.1f, 12, 1, false, 0, 0, 0},
    [SKILL_SPRITE_ROCK] = {PLACE_BY_STYLE, 0.55f, 12, 1, false, 0, 0,
                           SKILL_SPRITE_EXPLOSION},
    [SKILL_SPRITE_THUNDER_BALL] = {PLACE_FLY, 0.9f, 14, 1, false, 0, 0, 0},
    [SKILL_SPRITE_LIGHTNING] = {PLACE_BY_STYLE, 0.6f, 0, 1, false, 0, 0, 0},
    [SKILL_SPRITE_ICE_SHARD] = {PLACE_BY_STYLE, 0.9f, 10, 1, false, 0, 0, 0},
    [SKILL_SPRITE_RAINBOW] = {PLACE_SELF_CHEST, 1.3f, 14, 1, false, 0, 0, 0},
    [SKILL_SPRITE_WOLF] = {PLACE_SELF_ABOVE, 1.0f, 0, 1.6f, false, 0, 0, 0},
    [SKILL_SPRITE_WINGS] = {PLACE_SELF_CHEST, 1.1f, 0, 2.5f, false, 0, -0.15f,
                            0},
    [SKILL_SPRITE_ANGEL] = {PLACE_SELF_ABOVE, 0.8f, 6, 1, false, 0, 0, 0},
    [SKILL_SPRITE_FEATHER] = {PLACE_BY_STYLE, 1.6f, 14, 1, false, 0, 0, 0},
    [SKILL_SPRITE_CHERUB] = {PLACE_SELF_ABOVE, 1.1f, 10, 1, false, 0, 0, 0},
    [SKILL_SPRITE_FIST] = {PLACE_FLY, 1.3f, 8, 1, false, 0, 0, 0},
};

// The sheet of all the pictures: loaded by the first SkillFx_Create and
// freed by the last SkillFx_Unload
static Texture2D spriteSheet = {0};
static int sheetUsers = 0;

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------
// A number from 0 to 1 that is always the same for the same seed and index
static float Random(unsigned int seed, int index) {
  unsigned int value = seed * 2654435761u + (unsigned int)index * 40503u + 977u;

  value ^= value >> 15;
  value *= 2246822519u;
  value ^= value >> 13;
  return (float)(value & 0xffffu) / 65535.0f;
}

// How far through its own time the index-th of count things is, 0 .. 1,
// when they start one after the other and each takes span of the whole
static float Turn(float moment, int index, int count, float span) {
  float start = (count > 1) ? (1.0f - span) * (float)index / (float)(count - 1)
                            : 0.0f;

  return Clamp((moment - start) / span, 0.0f, 1.0f);
}

// Movement that starts fast and comes to rest, or starts slowly and speeds
// up, or does both: what makes a thing fly rather than slide
static float EaseOut(float amount) {
  float left = 1.0f - Clamp(amount, 0.0f, 1.0f);
  return 1.0f - left * left * left;
}

// The same, but sooner and with a longer settling: a blast
static float Snap(float amount) {
  float left = 1.0f - Clamp(amount, 0.0f, 1.0f);
  return 1.0f - left * left * left * left;
}

static float EaseIn(float amount) {
  amount = Clamp(amount, 0.0f, 1.0f);
  return amount * amount;
}

static float Smooth(float amount) {
  amount = Clamp(amount, 0.0f, 1.0f);
  return amount * amount * (3.0f - 2.0f * amount);
}

// Opacity that comes up over the first rise of a thing's time and goes
// away over its last fall: nothing pops in or out
static float Envelope(float moment, float rise, float fall) {
  return Smooth(moment / rise) * Smooth((1.0f - moment) / fall);
}

// How see-through everything drawn is at the moment: DrawBoth sets it
static float veil = 1.0f;

static Color Faded(Color color, float opacity) {
  return Fade(color, Clamp(opacity * veil, 0.0f, 1.0f));
}

static Color Lighter(Color color, float share) {
  return (Color){(unsigned char)Lerp((float)color.r, 255.0f, share),
                 (unsigned char)Lerp((float)color.g, 255.0f, share),
                 (unsigned char)Lerp((float)color.b, 255.0f, share), 255};
}

//------------------------------------------------------------------------------
// What the effects are drawn with
//------------------------------------------------------------------------------
// The effects are drawn the way they are in animation: a shape is flat,
// see-through and in two tones, its color outside and near white inside,
// with pointed ends; a blow is marked by a star of light and a burst with
// spikes. Around the shapes there is a glow.
//
// Every effect is drawn twice: first its shapes, then its glow, which is
// added to what is under it as light is. This says which is being drawn.
static bool isGlowPass = false;
// Whether the effect is being drawn as it is now, not as it was a moment
// ago: the pictures are not smeared, and are drawn only then
static bool isLatest = true;
// How long the effect being drawn is shown, in seconds
static float effectSeconds = 1.0f;

static void Corner(Vector2 point, Color color) {
  rlColor4ub(color.r, color.g, color.b, color.a);
  rlVertex2f(point.x, point.y);
}

// A triangle with a color at each corner, whichever way round it is given
static void Triangle(Vector2 a, Color colorA, Vector2 b, Color colorB,
                     Vector2 c, Color colorC) {
  rlBegin(RL_TRIANGLES);
  Corner(a, colorA);
  Corner(b, colorB);
  Corner(c, colorC);
  Corner(a, colorA);
  Corner(c, colorC);
  Corner(b, colorB);
  rlEnd();
}

// A piece of a band: from a point of its middle line to the next, each with
// how far the band reaches to the side there (along side, a unit vector)
// and how solid it is. A soft band fades from its middle to its edges; a
// hard one is solid right across, up to an edge EDGE pixels wide.
static void Band(Vector2 a, Vector2 sideA, float halfA, float opacityA,
                 Vector2 b, Vector2 sideB, float halfB, float opacityB,
                 Color color, bool isSoft) {
  Color solidA = Faded(color, opacityA), solidB = Faded(color, opacityB);
  Color clear = Faded(color, 0.0f);
  float flatA = isSoft ? 0.0f : fmaxf(halfA - EDGE, 0.0f);
  float flatB = isSoft ? 0.0f : fmaxf(halfB - EDGE, 0.0f);

  for (int sign = -1; sign <= 1; sign += 2) {
    Vector2 innerA = Vector2Add(a, Vector2Scale(sideA, flatA * (float)sign));
    Vector2 innerB = Vector2Add(b, Vector2Scale(sideB, flatB * (float)sign));
    Vector2 outerA = Vector2Add(a, Vector2Scale(sideA, halfA * (float)sign));
    Vector2 outerB = Vector2Add(b, Vector2Scale(sideB, halfB * (float)sign));
    if (!isSoft) {
      Triangle(a, solidA, b, solidB, innerB, solidB);
      Triangle(a, solidA, innerB, solidB, innerA, solidA);
    }
    Triangle(innerA, solidA, innerB, solidB, outerB, clear);
    Triangle(innerA, solidA, outerB, clear, outerA, clear);
  }
}

// A soft light around a point
static void Glow(Vector2 center, float radius, Color color, float opacity) {
  if (radius <= 0.0f || opacity <= 0.0f)
    return;
  // Added as light it shows on a dark ground; a little of it is laid over
  // as well, to show on a light one
  DrawCircleGradient(center, radius,
                     Faded(color, opacity * (isGlowPass ? 0.45f : 0.3f)),
                     Faded(color, 0.0f));
}

// The same lying on the ground
static void GroundGlow(Vector2 center, float radius, Color color,
                       float opacity) {
  if (radius <= 0.0f || opacity <= 0.0f)
    return;

  Color middle = Faded(color, opacity * (isGlowPass ? 0.45f : 0.3f));
  Color edge = Faded(color, 0.0f);
  Vector2 before = {center.x + radius, center.y};
  for (int i = 1; i <= ARC_SEGMENTS; i++) {
    float angle = 2.0f * PI * (float)i / ARC_SEGMENTS;
    Vector2 point = {center.x + cosf(angle) * radius,
                     center.y + sinf(angle) * radius * GROUND_FLATNESS};
    Triangle(center, middle, before, edge, point, edge);
    before = point;
  }
}

// A streak from start to end, as wide and as solid at each end as said: in
// its color, with a white core, and a glow around it
static void Streak(Vector2 start, float widthStart, float opacityStart,
                   Vector2 end, float widthEnd, float opacityEnd,
                   Color color) {
  Vector2 along = Vector2Subtract(end, start);
  if (Vector2Length(along) < 0.5f)
    return;
  along = Vector2Normalize(along);
  Vector2 side = {-along.y, along.x};

  if (isGlowPass) {
    Band(start, side, widthStart * 1.7f, opacityStart * 0.4f, end, side,
         widthEnd * 1.7f, opacityEnd * 0.4f, color, true);
    return;
  }
  Band(start, side, widthStart * 0.5f, opacityStart, end, side,
       widthEnd * 0.5f, opacityEnd, color, false);
  Band(start, side, widthStart * 0.5f * CORE, opacityStart, end, side,
       widthEnd * 0.5f * CORE, opacityEnd, Lighter(color, 0.92f), false);
}

// A streak that is the same all along
static void Line(Vector2 start, Vector2 end, float width, Color color,
                 float opacity) {
  Streak(start, width, opacity, end, width, opacity, color);
}

// One that runs out to a point behind it, and to a shorter point ahead:
// what something fast looks like
static void Trail(Vector2 tail, Vector2 head, float width, Color color,
                  float opacity) {
  Vector2 shoulder = Vector2Lerp(tail, head, 0.8f);

  Streak(tail, 0.0f, 0.0f, shoulder, width, opacity, color);
  Streak(shoulder, width, opacity, head, 0.0f, opacity, color);
}

// A bright point
static void Dot(Vector2 center, float radius, Color color, float opacity) {
  if (!isGlowPass) {
    DrawCircleV(center, radius, Faded(color, opacity));
    DrawCircleV(center, radius * 0.6f, Faded(Lighter(color, 0.92f), opacity));
  }
  Glow(center, radius * 2.8f, color, opacity);
}

// A star of light with four long points and four short ones between them:
// the glint of a blow landing, or of something shining. turn is in radians.
static void Star(Vector2 center, float size, float turn, Color color,
                 float opacity) {
  size *= STAR_SIZE;
  if (size <= 0.5f || opacity <= 0.0f)
    return;
  if (isGlowPass) {
    Glow(center, size * 0.9f, color, opacity);
    return;
  }

  for (int layer = 0; layer < 2; layer++) {
    // Its color, and inside that a smaller white one
    float reach = size * (layer ? 0.72f : 1.0f);
    Color shade = layer ? Lighter(color, 0.95f) : color;
    for (int point = 0; point < 8; point++) {
      float angle = turn + (float)point * PI / 4.0f;
      float length = reach * ((point % 2) ? 0.42f : 1.0f);
      Vector2 out = {cosf(angle), sinf(angle)};
      Vector2 side = {-out.y, out.x};
      Band(center, side, reach * 0.16f, opacity,
           Vector2Add(center, Vector2Scale(out, length)), side, 0.0f, opacity,
           shade, false);
    }
  }
}

// A burst with spikes all round, between two distances from its middle
static void Spikes(Vector2 center, float inner, float outer, int points,
                   float turn, Color color, float opacity) {
  if (outer <= 0.5f || opacity <= 0.0f)
    return;
  if (isGlowPass) {
    Glow(center, outer * 1.3f, color, opacity);
    return;
  }

  for (int layer = 0; layer < 2; layer++) {
    float scale = layer ? 0.62f : 1.0f;
    Color shade = Faded(layer ? Lighter(color, 0.95f) : color, opacity);
    Vector2 before = {center.x + cosf(turn) * outer * scale,
                      center.y + sinf(turn) * outer * scale};
    for (int i = 1; i <= points * 2; i++) {
      float angle = turn + PI * (float)i / (float)points;
      float radius = ((i % 2) ? inner : outer) * scale;
      Vector2 point = {center.x + cosf(angle) * radius,
                       center.y + sinf(angle) * radius};
      Triangle(center, shade, before, shade, point, shade);
      before = point;
    }
  }
}

// Thin lines all pointing at a middle, between two distances from it: the
// lines drawn around a blow to show its force
static void SpeedLines(Vector2 center, float inner, float outer, int lines,
                       unsigned int seed, Color color, float opacity) {
  opacity *= ACCENT_OPACITY;
  if (isGlowPass || opacity <= 0.0f)
    return;
  for (int i = 0; i < lines; i++) {
    float angle = 2.0f * PI * ((float)i + Random(seed, i + 300) * 0.8f) /
                  (float)lines;
    float near = inner + (outer - inner) * 0.5f * Random(seed, i + 320);
    Vector2 out = {cosf(angle), sinf(angle)};
    Vector2 side = {-out.y, out.x};
    Band(Vector2Add(center, Vector2Scale(out, outer)), side,
         1.2f + 1.6f * Random(seed, i + 340), opacity,
         Vector2Add(center, Vector2Scale(out, near)), side, 0.0f, opacity,
         color, false);
  }
}

static bool HasSprite(SkillSprite sprite) {
  return sprite > SKILL_SPRITE_NONE && sprite < SKILL_SPRITE_COUNT &&
         SPRITE_AREAS[sprite].frames > 0;
}

// The frame of a picture that is played once, progress (0 .. 1) through
static int FrameOnce(SkillSprite sprite, float progress) {
  int frames = SPRITE_AREAS[sprite].frames;
  int frame = (int)(progress * SPRITE_LOOKS[sprite].haste * (float)frames);

  return (frame < frames) ? frame : frames - 1;
}

// The frame of a picture that goes round and round, moment through the
// effect; ahead lets several of them be out of step
static int FrameLooping(SkillSprite sprite, float moment, int ahead) {
  float rate = SPRITE_LOOKS[sprite].framesPerSecond;

  return ((int)(moment * effectSeconds * (rate > 0.0f ? rate : 12.0f)) + ahead) %
         SPRITE_AREAS[sprite].frames;
}

// A frame of a picture: its middle at position, or for one that stands on
// the ground the middle of its lower edge. turn is in degrees.
static void Sprite(SkillSprite sprite, int frame, Vector2 position, float scale,
                   float turn, bool isFlipped, Color color, float opacity) {
  if (!isLatest || !HasSprite(sprite) || spriteSheet.id == 0 || opacity <= 0.0f)
    return;

  const SpriteArea *area = &SPRITE_AREAS[sprite];
  frame = (frame < 0) ? 0 : (frame >= area->frames ? area->frames - 1 : frame);
  Rectangle source = {(float)(area->x + (frame % area->perLine) * area->width),
                      (float)(area->y + (frame / area->perLine) * area->height),
                      (float)area->width, (float)area->height};
  if (isFlipped)
    source.width = -source.width;
  Rectangle destination = {position.x, position.y, (float)area->width * scale,
                           (float)area->height * scale};
  Vector2 origin = {destination.width / 2.0f,
                    area->standsOnEdge ? destination.height
                                       : destination.height / 2.0f};
  Color tint = SPRITE_LOOKS[sprite].takesColor ? Lighter(color, 0.15f) : WHITE;

  DrawTexturePro(spriteSheet, source, destination, origin, turn,
                 Fade(tint, Clamp(opacity * (isGlowPass ? SPRITE_GLOW
                                                        : SPRITE_OPACITY),
                                  0.0f, 1.0f)));
}

// The picture of an effect, where the picture itself says it goes. Those
// the style of the effect places are drawn in DrawEffect.
static void PlaceSprite(SkillFx fx, Vector2 from, Vector2 at, float moment,
                        float size) {
  if (!HasSprite(fx.sprite))
    return;
  const SpriteLook *look = &SPRITE_LOOKS[fx.sprite];
  const SpriteArea *area = &SPRITE_AREAS[fx.sprite];
  if (look->place == PLACE_BY_STYLE)
    return;

  // What is around the user has no target: its pictures are on the user
  bool isAroundUser = fx.style == SKILL_FX_AURA || fx.style == SKILL_FX_HEAL ||
                      fx.style == SKILL_FX_SHOCKWAVE;
  Vector2 feet = isAroundUser ? from : at;
  Vector2 chest = {feet.x, feet.y - CHEST_HEIGHT * size};
  Vector2 hand = {from.x, from.y - CHEST_HEIGHT * size};
  Vector2 way = Vector2Subtract((Vector2){at.x, at.y - CHEST_HEIGHT * size},
                                hand);
  bool goesRight = way.x > 0.0f;
  float aim = atan2f(way.y, way.x) * RAD2DEG;
  Color color = {fx.red, fx.green, fx.blue, 255};
  float scale = look->scale * size;

  // On the target it starts when the blow lands; on the user at once
  float blow = STYLES[fx.style][3];
  float start = 0.0f, end = 1.0f;
  Vector2 position = feet;
  float turn = 0.0f;
  bool isFlipped = false;

  switch (look->place) {
  case PLACE_TARGET_GROUND:
    start = blow;
    break;
  case PLACE_TARGET_CHEST:
    start = blow;
    position = chest;
    break;
  case PLACE_TARGET_ABOVE:
    start = blow;
    position = (Vector2){feet.x, feet.y - 128.0f * size};
    break;
  case PLACE_TARGET_FLIPPED:
    // In the sheet it comes from the right
    start = blow;
    position = chest;
    isFlipped = goesRight;
    break;
  case PLACE_TARGET_TURNED:
    // In the sheet it points to the right
    start = blow;
    position = chest;
    turn = aim;
    break;
  case PLACE_PATH:
    start = blow;
    position = Vector2Lerp(hand, chest, 0.55f);
    turn = aim;
    break;
  case PLACE_FLY:
    end = fmaxf(blow, FLIGHT_SHARE);
    isFlipped = goesRight;
    break;
  case PLACE_SELF_GROUND:
    position = from;
    break;
  case PLACE_SELF_CHEST:
    position = hand;
    break;
  case PLACE_SELF_ABOVE:
    // Hovering there
    position = (Vector2){from.x, from.y - ((area->standsOnEdge ? 100.0f
                                                                : 132.0f) +
                                           4.0f * sinf(moment * 9.0f)) * size};
    break;
  default:
    break;
  }

  float progress = (moment - start) / (end - start);
  if (progress < 0.0f || progress >= 1.0f)
    return;
  if (look->place == PLACE_FLY)
    position = Vector2Lerp(hand, chest, progress);
  if (look->place == PLACE_TARGET_TURNED)
    scale *= 0.6f + 0.4f * Snap(progress);

  // Moved within its own cell: x away from the user
  Vector2 shift = {look->shiftX * (float)area->width * scale,
                   look->shiftY * (float)area->height * scale};
  if (look->place == PLACE_TARGET_TURNED || look->place == PLACE_PATH)
    shift = Vector2Rotate(shift, aim * DEG2RAD);
  else if (isFlipped)
    shift.x = -shift.x;
  position = Vector2Add(position, shift);

  // What lies on the ground around the user would hide the user: fainter
  bool hidesUser = isAroundUser && look->place == PLACE_TARGET_GROUND;
  Sprite(fx.sprite,
         look->framesPerSecond > 0.0f ? FrameLooping(fx.sprite, moment, 0)
                                      : FrameOnce(fx.sprite, progress),
         position, scale, turn, isFlipped, color,
         (hidesUser ? 0.55f : 1.0f) *
             Envelope(progress, 0.06f,
                      look->place == PLACE_FLY ? 0.1f : 0.3f));
}

typedef enum {
  ARC_EVEN = 0, // the same all along
  ARC_BLADE,    // pointed at both ends: a cut
  ARC_COMET,    // pointed at its start, full at its end: something circling
} ArcShape;

// A part of a circle, from one angle to another in radians, clockwise from
// "to the right". flatness 1 = facing the screen; GROUND_FLATNESS = lying
// on the ground.
static void Arc(Vector2 center, float radius, float flatness, float from,
                float to, float thickness, ArcShape shape, Color color,
                float opacity) {
  if (radius <= 0.0f || opacity <= 0.0f || fabsf(to - from) < 0.01f)
    return;

  int layers = isGlowPass ? 1 : 2;
  for (int layer = 0; layer < layers; layer++) {
    // The glow is wide and faint; the shape has a white core
    float half = thickness * (isGlowPass ? 1.5f : (layer == 0 ? 0.5f : 0.5f * CORE));
    float solid = opacity * (isGlowPass ? 0.4f : 1.0f);
    Color shade = (layer == 1) ? Lighter(color, 0.92f) : color;

    Vector2 before = {0}, beforeSide = {0};
    float beforeFull = 0.0f;
    for (int i = 0; i <= ARC_SEGMENTS; i++) {
      float share = (float)i / ARC_SEGMENTS;
      float angle = Lerp(from, to, share);
      Vector2 out = {cosf(angle), sinf(angle)};
      Vector2 point = {center.x + out.x * radius,
                       center.y + out.y * radius * flatness};
      float full = 1.0f;
      if (shape == ARC_BLADE)
        full = sinf(PI * share);
      else if (shape == ARC_COMET)
        full = powf(share, 0.7f) * Smooth((1.0f - share) / 0.08f);

      if (i > 0)
        Band(before, beforeSide, half * beforeFull,
             isGlowPass ? solid * beforeFull : solid, point, out, half * full,
             isGlowPass ? solid * full : solid, shade, isGlowPass);
      before = point;
      beforeSide = out;
      beforeFull = full;
    }
  }
}

static void GroundRing(Vector2 center, float radius, float thickness,
                       Color color, float opacity) {
  Arc(center, radius, GROUND_FLATNESS, 0.0f, 2.0f * PI, thickness, ARC_EVEN,
      color, opacity);
}

static void Plus(Vector2 center, float size, Color color, float opacity) {
  Line((Vector2){center.x, center.y - size}, (Vector2){center.x, center.y + size},
       size * 0.8f, color, opacity);
  Line((Vector2){center.x - size, center.y}, (Vector2){center.x + size, center.y},
       size * 0.8f, color, opacity);
}

// Stars that come and go at places around a point: something shining
static void Twinkles(Vector2 center, float spread, int stars, float moment,
                     float size, unsigned int seed, Color color,
                     float opacity) {
  for (int i = 0; i < stars; i++) {
    float beat = moment * 2.2f + Random(seed, i + 400);
    beat -= floorf(beat);
    Vector2 point = {center.x + (Random(seed, i + 420) - 0.5f) * 2.0f * spread,
                     center.y + (Random(seed, i + 440) - 0.5f) * 2.4f * spread};
    Star(point, (6.0f + 9.0f * Random(seed, i + 460)) * size * sinf(PI * beat),
         PI / 4.0f * beat, color, opacity * ACCENT_OPACITY);
  }
}

//------------------------------------------------------------------------------
// The styles
//------------------------------------------------------------------------------
// One effect, moment (0 .. 1) through its time. from and at are feet; size
// is 1 as it is on the floor, less for an icon.
static void DrawEffect(SkillFx fx, Vector2 from, Vector2 at, float moment,
                       float size, unsigned int seed) {
  Color color = {fx.red, fx.green, fx.blue, 255};
  Color light = Lighter(color, 0.6f);
  int count = (fx.count > 0) ? fx.count : 1;
  Vector2 chest = {at.x, at.y - CHEST_HEIGHT * size};
  Vector2 hand = {from.x, from.y - CHEST_HEIGHT * size};
  Vector2 way = Vector2Subtract(chest, hand);
  way = (Vector2Length(way) > 1.0f) ? Vector2Normalize(way) : (Vector2){1, 0};
  Vector2 across = {-way.y, way.x};
  float aim = atan2f(way.y, way.x);

  switch (fx.style) {
  case SKILL_FX_SLASH:
    for (int i = 0; i < count; i++) {
      float turn = Turn(moment, i, count, (count > 1) ? 0.55f : 1.0f);
      if (turn <= 0.0f || turn >= 1.0f)
        continue;
      // Each cut comes from another side, and runs out along itself
      float first = ((float)(i * 67) + ((i % 2) ? 200.0f : 20.0f) +
                     Random(seed, i) * 30.0f) * DEG2RAD;
      float sweep = (i % 2) ? -2.9f : 2.9f;
      float radius = (30.0f + 5.0f * (float)(i % 3) + 10.0f * Snap(turn)) * size;
      Arc(chest, radius, 1.0f,
          first + sweep * EaseOut(Clamp(turn * 1.5f - 0.5f, 0.0f, 1.0f)),
          first + sweep * Snap(turn), 20.0f * size * (1.0f - 0.4f * turn),
          ARC_BLADE, color, Envelope(turn, 0.06f, 0.35f));
      // The cut as it is drawn by hand: another one for every blow
      if (fx.sprite == SKILL_SPRITE_STRIKE)
        Sprite(fx.sprite, i % 4, chest,
               1.5f * size * (0.8f + 0.4f * Snap(turn)),
               (first + sweep * 0.5f) * RAD2DEG + ((i % 2) ? 180.0f : 0.0f),
               (i % 2) != 0, color, Envelope(turn, 0.05f, 0.5f));
      if (turn > 0.12f) {
        // The line of the cut itself, straight through the target, and
        // the glint of the blade on it
        float after = (turn - 0.12f) / 0.88f;
        float middle = first + sweep * 0.5f;
        Vector2 along = {-sinf(middle), cosf(middle)};
        float reach = 72.0f * size * Snap(after * 3.0f);
        Line(Vector2Subtract(chest, Vector2Scale(along, reach)),
             Vector2Add(chest, Vector2Scale(along, reach)),
             4.0f * size * (1.0f - after), light, 1.0f - after);
        Star(chest, 26.0f * size * (1.0f - after), middle, light,
             1.0f - after);
      }
    }
    break;

  case SKILL_FX_STAB:
    for (int i = 0; i < count; i++) {
      float turn = Turn(moment, i, count, (count > 1) ? 0.55f : 1.0f);
      if (turn <= 0.0f || turn >= 1.0f)
        continue;
      float side = ((float)i - (float)(count - 1) / 2.0f) * 10.0f * size;
      Vector2 middle = Vector2Add(chest, Vector2Scale(across, side));
      Vector2 head = Vector2Add(
          middle, Vector2Scale(way, (-55.0f + 110.0f * Snap(turn)) * size));
      Vector2 tail = Vector2Subtract(
          head, Vector2Scale(way, 90.0f * size * (1.0f - 0.6f * turn)));
      Trail(tail, head, 9.0f * size, color, Envelope(turn, 0.05f, 0.45f));
      if (turn > 0.25f) {
        float flash = (turn - 0.25f) / 0.75f;
        Star(middle, 30.0f * size * (1.0f - flash), aim, light, 1.0f - flash);
        Arc(middle, (5.0f + 22.0f * Snap(flash)) * size, 1.0f, 0.0f, 2.0f * PI,
            3.5f * size * (1.0f - flash), ARC_EVEN, color, 1.0f - flash);
      }
    }
    break;

  case SKILL_FX_BURST: {
    float spread = Snap(moment);
    float radius = (10.0f + 40.0f * spread) * size;
    float fade = 1.0f - Smooth(moment);
    SpeedLines(chest, radius * 1.3f, radius * 2.3f, 12, seed, light,
               1.0f - Smooth(moment * 2.0f));
    Spikes(chest, radius * 0.5f, radius * 1.1f, count + 3,
           Random(seed, 0) * PI + moment * 0.6f, color, fade);
    Arc(chest, radius * 1.3f, 1.0f, 0.0f, 2.0f * PI,
        (7.0f * (1.0f - moment) + 1.0f) * size, ARC_EVEN, color, fade);
    // Bits thrown out, falling
    for (int i = 0; i < count; i++) {
      float angle = 2.0f * PI * ((float)i + Random(seed, i) * 0.6f) /
                    (float)count;
      Dot((Vector2){chest.x + cosf(angle) * radius * 1.5f,
                    chest.y + sinf(angle) * radius * 1.5f +
                        30.0f * moment * moment * size},
          3.0f * size * (1.0f - moment), light, fade);
    }
    break;
  }

  case SKILL_FX_BOLTS:
    for (int i = 0; i < count; i++) {
      float turn = Turn(moment, i, count, (count > 1) ? 0.5f : 1.0f);
      if (turn <= 0.0f || turn >= 1.0f)
        continue;
      float side = (Random(seed, i) - 0.5f) * 44.0f * size;
      Vector2 top = {chest.x + side + 30.0f * size, chest.y - 190.0f * size};
      Vector2 ground = {chest.x + side, chest.y + 10.0f * size};
      if (turn < 0.5f) {
        float fall = EaseIn(turn / 0.5f);
        Vector2 head = Vector2Lerp(top, ground, fall);
        Trail(Vector2Lerp(top, ground, Clamp(fall - 0.45f, 0.0f, 1.0f)), head,
              11.0f * size, color, 1.0f);
        Dot(head, 5.0f * size, light, 1.0f);
        // What falls, its bright end, which is up in the sheet, leading
        if (HasSprite(fx.sprite) &&
            SPRITE_LOOKS[fx.sprite].place == PLACE_BY_STYLE)
          Sprite(fx.sprite, FrameLooping(fx.sprite, moment, i), head,
                 SPRITE_LOOKS[fx.sprite].scale * size,
                 atan2f(ground.y - top.y, ground.x - top.x) * RAD2DEG + 90.0f,
                 false, color, 1.0f);
      } else {
        float blast = (turn - 0.5f) / 0.5f;
        float spread = Snap(blast);
        Spikes(ground, (6.0f + 8.0f * spread) * size,
               (12.0f + 20.0f * spread) * size, 6, Random(seed, i + 7) * PI,
               color, 1.0f - Smooth(blast));
        Star(ground, 30.0f * size * (1.0f - blast), PI / 4.0f, light,
             1.0f - blast);
        Arc(ground, (8.0f + 30.0f * spread) * size, 1.0f, 0.0f, 2.0f * PI,
            3.0f * size * (1.0f - blast), ARC_EVEN, color, 1.0f - blast);
      }
    }
    break;

  case SKILL_FX_PILLAR: {
    float shown = Envelope(moment, 0.05f, 0.5f);
    for (int i = 0; i < count; i++) {
      float side = ((float)i - (float)(count - 1) / 2.0f) * 22.0f * size;
      float rise = Snap(Clamp(moment * 2.5f - (float)i * 0.2f, 0.0f, 1.0f));
      float height = 130.0f * size * rise;
      float width = (22.0f - 8.0f * moment) * size *
                    (0.9f + 0.1f * sinf(moment * 22.0f + (float)i));
      Vector2 foot = {at.x + side, at.y};
      Vector2 top = {foot.x, foot.y - height};
      if (rise <= 0.0f)
        continue;
      GroundGlow(foot, width * 1.8f, color, shown);
      GroundRing(foot, width * 0.8f, 5.0f * size, color, shown);
      GroundRing(foot, width * (0.8f + 2.2f * Snap(moment)),
                 3.0f * size * (1.0f - moment), light, shown);
      Streak(foot, width, shown, top, width * 0.35f, shown * 0.2f, color);
      Star(foot, 34.0f * size * (1.0f - Smooth(moment * 3.0f)), 0.0f, light,
           1.0f);
      // Motes carried up in it
      for (int mote = 0; mote < 4; mote++) {
        float up = moment * 1.6f + Random(seed, i * 8 + mote);
        up -= floorf(up);
        Dot((Vector2){foot.x + (Random(seed, i * 8 + mote + 4) - 0.5f) * width *
                                   1.6f,
                      foot.y - height * up},
            2.2f * size, light, shown * (1.0f - up));
      }
    }
    break;
  }

  case SKILL_FX_NOVA:
    GroundGlow(at, 80.0f * size * Snap(moment), light,
               0.5f * (1.0f - Smooth(moment)));
    Streak(at, 18.0f * size * (1.0f - moment), 1.0f - Smooth(moment),
           (Vector2){at.x, at.y - 90.0f * size * Snap(moment)}, 0.0f,
           1.0f - Smooth(moment), light);
    for (int i = 0; i < count; i++) {
      float turn = Turn(moment, i, count, (count > 1) ? 0.6f : 1.0f);
      if (turn > 0.0f && turn < 1.0f)
        GroundRing(at, 78.0f * size * Snap(turn),
                   (12.0f * (1.0f - turn) + 1.5f) * size, color,
                   1.0f - turn * turn);
    }
    Star((Vector2){at.x, at.y - 6.0f * size},
         44.0f * size * (1.0f - Smooth(moment * 1.6f)), 0.0f, light, 1.0f);
    break;

  case SKILL_FX_STORM: {
    float shown = Envelope(moment, 0.15f, 0.3f);
    GroundGlow(at, 58.0f * size, color, 0.6f * shown);
    // Two arms of wind going round on the ground
    for (int arm = 0; arm < 2; arm++) {
      float angle = moment * 9.0f + (float)arm * PI;
      Arc(at, 50.0f * size, GROUND_FLATNESS, angle - 2.4f, angle, 6.0f * size,
          ARC_COMET, color, shown);
    }
    for (int i = 0; i < count; i++) {
      float speed = 7.0f + 4.0f * Random(seed, i + 50);
      float around = 2.0f * PI * Random(seed, i) + moment * speed;
      float radius = (20.0f + 36.0f * Random(seed, i + 100)) * size *
                     (0.6f + 0.4f * EaseOut(moment));
      float height = (Random(seed, i + 150) * 95.0f - 45.0f) * size;
      Vector2 point = {chest.x + cosf(around) * radius,
                       chest.y - height + sinf(around) * radius * GROUND_FLATNESS};
      Vector2 behind = {chest.x + cosf(around - 0.8f) * radius,
                        chest.y - height +
                            sinf(around - 0.8f) * radius * GROUND_FLATNESS};
      // Those going round the back are dimmer
      float near = (sinf(around) > 0.0f) ? 1.0f : 0.45f;
      Trail(behind, point, (4.0f + 3.0f * Random(seed, i + 200)) * size,
            (i % 3) ? color : light, shown * near);
      // What the wind carries round
      if (HasSprite(fx.sprite) &&
          SPRITE_LOOKS[fx.sprite].place == PLACE_BY_STYLE)
        Sprite(fx.sprite, FrameLooping(fx.sprite, moment, i * 3), point,
               SPRITE_LOOKS[fx.sprite].scale * size,
               (fx.sprite == SKILL_SPRITE_FEATHER)
                   ? moment * 500.0f + (float)i * 47.0f
                   : sinf(around) * 14.0f,
               cosf(around) < 0.0f, color, shown * near);
    }
    Twinkles(chest, 40.0f * size, 3, moment, size, seed, light, shown);
    break;
  }

  case SKILL_FX_METEOR:
    for (int i = 0; i < count; i++) {
      float turn = Turn(moment, i, count, (count > 1) ? 0.55f : 1.0f);
      if (turn <= 0.0f || turn >= 1.0f)
        continue;
      Vector2 ground = {at.x + (Random(seed, i) - 0.5f) * 56.0f * size,
                        at.y - Random(seed, i + 9) * 16.0f * size};
      Vector2 sky = {ground.x + 110.0f * size, ground.y - 230.0f * size};
      if (turn < 0.4f) {
        float fall = EaseIn(turn / 0.4f);
        Vector2 ball = Vector2Lerp(sky, ground, fall);
        Vector2 tail = Vector2Lerp(sky, ground, Clamp(fall - 0.55f, 0.0f, 1.0f));
        Trail(tail, Vector2Lerp(tail, ball, 1.12f), 26.0f * size, color, 1.0f);
        Glow(ball, 26.0f * size, color, 1.0f);
        Dot(ball, 9.0f * size, light, 1.0f);
        if (HasSprite(fx.sprite) &&
            SPRITE_LOOKS[fx.sprite].place == PLACE_BY_STYLE)
          Sprite(fx.sprite, FrameLooping(fx.sprite, moment, i), ball,
                 SPRITE_LOOKS[fx.sprite].scale * size, moment * 300.0f, false,
                 color, 1.0f);
      } else {
        float blast = (turn - 0.4f) / 0.6f;
        float spread = Snap(blast);
        float fade = 1.0f - Smooth(blast);
        Vector2 middle = {ground.x, ground.y - 12.0f * size};
        GroundGlow(ground, (24.0f + 60.0f * spread) * size, color, fade);
        GroundRing(ground, (14.0f + 62.0f * spread) * size,
                   (10.0f * (1.0f - blast) + 1.0f) * size, color, fade);
        SpeedLines(middle, (34.0f + 30.0f * spread) * size,
                   (70.0f + 50.0f * spread) * size, 14, seed + (unsigned int)i,
                   light, 1.0f - Smooth(blast * 2.0f));
        Spikes(middle, (12.0f + 22.0f * spread) * size,
               (22.0f + 44.0f * spread) * size, 9, Random(seed, i + 5) * PI,
               color, fade);
        Star(middle, 60.0f * size * (1.0f - blast), PI / 4.0f, light,
             1.0f - blast);
        // What it leaves where it lands
        if (HasSprite(fx.sprite) && HasSprite(SPRITE_LOOKS[fx.sprite].then)) {
          SkillSprite then = SPRITE_LOOKS[fx.sprite].then;
          Sprite(then, FrameOnce(then, blast),
                 (Vector2){ground.x, ground.y + 8.0f * size},
                 SPRITE_LOOKS[then].scale * size, 0.0f, (i % 2) != 0, color,
                 Envelope(blast, 0.04f, 0.25f));
        }
        // Embers thrown up, falling back
        for (int ember = 0; ember < 6; ember++) {
          float angle = PI * (0.15f + 0.7f * Random(seed, i * 8 + ember));
          Vector2 point = {middle.x + cosf(angle) * 56.0f * spread * size,
                           middle.y - sinf(angle) * 70.0f * spread * size +
                               50.0f * blast * blast * size};
          Dot(point, 3.0f * size * (1.0f - blast), light, fade);
        }
      }
    }
    break;

  case SKILL_FX_SHOTS:
    for (int i = 0; i < count; i++) {
      float turn = Turn(moment, i, count, (count > 1) ? 0.55f : 1.0f);
      if (turn <= 0.0f || turn >= 1.0f)
        continue;
      float side = ((float)i - (float)(count - 1) / 2.0f) * 7.0f * size;
      Vector2 start = Vector2Add(hand, Vector2Scale(across, side));
      Vector2 end = Vector2Add(chest, Vector2Scale(across, side));
      if (turn < 0.6f) {
        float flight = turn / 0.6f;
        Trail(Vector2Lerp(start, end, Clamp(flight - 0.4f, 0.0f, 1.0f)),
              Vector2Lerp(start, end, flight), 6.0f * size, color, 1.0f);
      } else {
        float hit = (turn - 0.6f) / 0.4f;
        Star(end, 24.0f * size * (1.0f - hit), aim, light, 1.0f - hit);
        Arc(end, (4.0f + 18.0f * Snap(hit)) * size, 1.0f, 0.0f, 2.0f * PI,
            3.0f * size * (1.0f - hit), ARC_EVEN, color, 1.0f - hit);
      }
    }
    break;

  case SKILL_FX_BEAM: {
    float swell = Envelope(moment, 0.1f, 0.5f);
    if (count <= 1) {
      // One straight ray, with light running along it
      Line(hand, chest, 18.0f * size * swell, color, 1.0f);
      for (int pulse = 0; pulse < 3; pulse++) {
        float along = moment * 2.5f + (float)pulse / 3.0f;
        along -= floorf(along);
        Arc(Vector2Lerp(hand, chest, along), 13.0f * size * swell, 1.0f, 0.0f,
            2.0f * PI, 2.5f * size, ARC_EVEN, light, swell);
      }
    } else {
      // Strands that writhe from the hand to the target
      for (int i = 0; i < count; i++) {
        float phase = Random(seed, i) * 2.0f * PI;
        Vector2 before = hand;
        for (int part = 1; part <= 14; part++) {
          float along = (float)part / 14.0f;
          float wild = sinf(PI * along) *
                       (sinf(along * 9.0f + phase + moment * 18.0f) * 9.0f +
                        sinf(along * 17.0f - moment * 31.0f + phase * 2.0f) *
                            5.0f) * size;
          Vector2 point = Vector2Add(Vector2Lerp(hand, chest, along),
                                     Vector2Scale(across, wild));
          Line(before, point, 5.0f * size * swell, (i % 2) ? color : light,
               1.0f);
          before = point;
        }
      }
    }
    Star(hand, 22.0f * size * swell, moment * 5.0f, light, 1.0f);
    Spikes(chest, 9.0f * size * swell, 24.0f * size * swell, 8,
           -moment * 7.0f, color, 1.0f);
    Arc(chest, (10.0f + 34.0f * Snap(moment)) * size, 1.0f, 0.0f, 2.0f * PI,
        3.0f * size * (1.0f - moment), ARC_EVEN, color, swell);
    break;
  }

  case SKILL_FX_AURA: {
    float shown = Envelope(moment, 0.12f, 0.35f);
    GroundGlow(from, 44.0f * size, color, 0.8f * shown);
    Glow(hand, 36.0f * size, color, 0.5f * shown);
    GroundRing(from, 26.0f * size, 5.0f * size, color, shown);
    GroundRing(from, (26.0f + 46.0f * Snap(moment)) * size,
               4.0f * size * (1.0f - moment), light, 1.0f - Smooth(moment));
    Arc(from, 36.0f * size, GROUND_FLATNESS, moment * 7.0f - 2.4f,
        moment * 7.0f, 4.0f * size, ARC_COMET, light, shown);
    // Lines of force going up, as around someone gathering strength
    for (int i = 0; i < count; i++) {
      float turn = Clamp((moment - Random(seed, i) * 0.6f) / 0.4f, 0.0f, 1.0f);
      if (turn <= 0.0f || turn >= 1.0f)
        continue;
      Vector2 point = {from.x + (Random(seed, i + 40) - 0.5f) * 62.0f * size,
                       from.y - (10.0f + 120.0f * EaseOut(turn)) * size};
      Trail((Vector2){point.x, point.y + 34.0f * size * (1.0f - 0.5f * turn)},
            point, 4.5f * size, (i % 2) ? color : light,
            Envelope(turn, 0.1f, 0.5f));
    }
    Twinkles(hand, 30.0f * size, 3, moment, size, seed, light, shown);
    break;
  }

  case SKILL_FX_HEAL: {
    float shown = Envelope(moment, 0.12f, 0.35f);
    GroundGlow(from, 42.0f * size, color, 0.7f * shown);
    Glow(hand, (28.0f + 14.0f * moment) * size, light, 0.8f * shown);
    GroundRing(from, 24.0f * size, 4.5f * size, color, shown);
    GroundRing(from, (24.0f + 40.0f * Snap(moment)) * size,
               3.5f * size * (1.0f - moment), light, 1.0f - Smooth(moment));
    for (int i = 0; i < count; i++) {
      float turn = Clamp((moment - Random(seed, i) * 0.5f) / 0.5f, 0.0f, 1.0f);
      if (turn <= 0.0f || turn >= 1.0f)
        continue;
      float sway = sinf(turn * 5.0f + Random(seed, i + 20) * 6.0f) * 4.0f;
      Vector2 point = {from.x + ((Random(seed, i + 40) - 0.5f) * 64.0f + sway) *
                                    size,
                       from.y - (14.0f + 95.0f * EaseOut(turn)) * size};
      Plus(point,
           (5.0f + 3.0f * Random(seed, i + 80)) * size * Snap(turn * 3.0f),
           color, Envelope(turn, 0.1f, 0.5f));
    }
    Twinkles(hand, 34.0f * size, 4, moment, size, seed, light, shown);
    break;
  }

  case SKILL_FX_SHOCKWAVE: {
    float fade = 1.0f - Smooth(moment);
    GroundGlow(from, 130.0f * size * Snap(moment), color, 0.4f * fade);
    for (int i = 0; i < count; i++) {
      float turn = Turn(moment, i, count, (count > 1) ? 0.6f : 1.0f);
      if (turn > 0.0f && turn < 1.0f)
        GroundRing(from, (16.0f + 118.0f * Snap(turn)) * size,
                   (16.0f * (1.0f - turn) + 2.0f) * size,
                   (i % 2) ? light : color, 1.0f - turn * turn);
    }
    // Dust driven out along the ground ahead of the ring
    for (int i = 0; i < 12; i++) {
      float angle = 2.0f * PI * ((float)i + Random(seed, i)) / 12.0f;
      float near = (30.0f + 100.0f * Snap(moment)) * size;
      float far = near + (14.0f + 22.0f * Random(seed, i + 30)) * size;
      Trail((Vector2){from.x + cosf(angle) * near,
                      from.y + sinf(angle) * near * GROUND_FLATNESS},
            (Vector2){from.x + cosf(angle) * far,
                      from.y + sinf(angle) * far * GROUND_FLATNESS},
            4.0f * size, light, fade);
    }
    Star((Vector2){from.x, from.y - 4.0f * size},
         50.0f * size * (1.0f - Smooth(moment * 2.0f)), 0.0f, light, 1.0f);
    break;
  }

  case SKILL_FX_CROSS: {
    float grow = Snap(moment * 2.5f);
    float shown = Envelope(moment, 0.04f, 0.55f);
    Vector2 middle = {chest.x, chest.y - 28.0f * size};
    SpeedLines(middle, 50.0f * size, (80.0f + 30.0f * grow) * size, 12, seed,
               light, 1.0f - Smooth(moment * 2.5f));
    Line((Vector2){middle.x, middle.y - 60.0f * size * grow},
         (Vector2){middle.x, middle.y + 80.0f * size * grow},
         13.0f * size * shown, color, 1.0f);
    Line((Vector2){middle.x - 40.0f * size * grow, middle.y},
         (Vector2){middle.x + 40.0f * size * grow, middle.y},
         13.0f * size * shown, color, 1.0f);
    Star(middle, 50.0f * size * shown, PI / 4.0f + moment * 1.2f, light, 1.0f);
    // A halo for each count
    for (int i = 0; i < count; i++)
      Arc(middle, (18.0f + 14.0f * (float)i + 24.0f * Snap(moment)) * size,
          1.0f, 0.0f, 2.0f * PI, 3.0f * size * shown, ARC_EVEN, light, 1.0f);
    break;
  }

  case SKILL_FX_SPIN: {
    float shown = Envelope(moment, 0.08f, 0.4f);
    for (int i = 0; i < count; i++) {
      float angle = 2.0f * PI * (float)i / (float)count + Snap(moment) * 10.0f;
      Arc(chest, (28.0f + 16.0f * sinf(PI * moment)) * size, 0.6f, angle - 1.7f,
          angle, 15.0f * size, ARC_COMET, color, shown);
    }
    Star(chest, 26.0f * size * shown, -moment * 6.0f, light, 1.0f);
    break;
  }

  case SKILL_FX_RAIN:
    for (int i = 0; i < count; i++) {
      float turn = Turn(moment, i, count, 0.38f);
      if (turn <= 0.0f || turn >= 1.0f)
        continue;
      Vector2 ground = {at.x + (Random(seed, i) - 0.5f) * 90.0f * size,
                        at.y - Random(seed, i + 30) * 50.0f * size};
      Vector2 sky = {ground.x + 36.0f * size, ground.y - 170.0f * size};
      if (turn < 0.6f) {
        float fall = EaseIn(turn / 0.6f);
        Trail(Vector2Lerp(sky, ground, Clamp(fall - 0.35f, 0.0f, 1.0f)),
              Vector2Lerp(sky, ground, fall), 5.0f * size, color, 1.0f);
      } else {
        float splash = (turn - 0.6f) / 0.4f;
        GroundRing(ground, (3.0f + 20.0f * Snap(splash)) * size,
                   2.5f * size * (1.0f - splash), light, 1.0f - splash);
        Star(ground, 14.0f * size * (1.0f - splash), 0.0f, light,
             1.0f - splash);
      }
      // What strikes where it lands, from just before it does
      if (turn > 0.45f && HasSprite(fx.sprite) &&
          SPRITE_LOOKS[fx.sprite].place == PLACE_BY_STYLE) {
        float struck = (turn - 0.45f) / 0.55f;
        Sprite(fx.sprite, FrameOnce(fx.sprite, struck), ground,
               SPRITE_LOOKS[fx.sprite].scale * size, 0.0f, (i % 2) != 0, color,
               Envelope(struck, 0.04f, 0.3f));
      }
    }
    break;

  default:
    break;
  }

  PlaceSprite(fx, from, at, moment, size);
}

// An effect: its shapes and then its glow, as it is now and, fainter, as
// it was a moment ago
static void DrawBoth(SkillFx fx, Vector2 from, Vector2 at, float moment,
                     float size, unsigned int seed) {
  for (int pass = 0; pass < 2; pass++) {
    isGlowPass = (pass == 1);
    if (isGlowPass)
      BeginBlendMode(BLEND_ADDITIVE);

    for (int i = 0; i < SMEAR_COUNT; i++) {
      float then = moment - SMEAR_STEP * (float)(SMEAR_COUNT - 1 - i);
      if (then < 0.0f)
        continue;
      veil = SMEAR_OPACITY[i] * (isGlowPass ? GLOW_OPACITY : SHAPE_OPACITY) *
             (HasSprite(fx.sprite) ? SHAPES_WITH_PICTURE : 1.0f);
      isLatest = (i == SMEAR_COUNT - 1);
      DrawEffect(fx, from, at, then, size, seed);
    }

    if (isGlowPass)
      EndBlendMode();
  }
  isGlowPass = false;
  isLatest = true;
  veil = 1.0f;
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------
SkillEffects SkillFx_Create(void) {
  if (sheetUsers++ == 0) {
    spriteSheet = LoadTexture(SPRITES_PATH);
    // The pictures are shown bigger and turned: smoothed, not in blocks
    if (spriteSheet.id != 0)
      SetTextureFilter(spriteSheet, TEXTURE_FILTER_BILINEAR);
  }
  return (SkillEffects){0};
}

void SkillFx_Unload(SkillEffects *effects) {
  *effects = (SkillEffects){0};
  if (sheetUsers > 0 && --sheetUsers == 0 && spriteSheet.id != 0) {
    UnloadTexture(spriteSheet);
    spriteSheet = (Texture2D){0};
  }
}

void SkillFx_Spawn(SkillEffects *effects, SkillFx fx, Vector2 from,
                   Vector2 at) {
  if (fx.style < 0 || fx.style >= SKILL_FX_STYLE_COUNT)
    return;

  // A free place, or that of the one nearest its end
  SkillFxItem *chosen = &effects->items[0];
  for (int i = 0; i < SKILL_FX_CAPACITY; i++) {
    SkillFxItem *item = &effects->items[i];
    if (!item->isActive) {
      chosen = item;
      break;
    }
    if (item->seconds - item->age < chosen->seconds - chosen->age)
      chosen = item;
  }

  *chosen = (SkillFxItem){
      .isActive = true,
      .fx = fx,
      .from = from,
      .at = at,
      .seconds = STYLES[fx.style][0] + STYLES[fx.style][1] * (float)fx.count,
      .seed = ++effects->spawned,
  };
}

void SkillFx_Update(SkillEffects *effects, float deltaTime) {
  for (int i = 0; i < SKILL_FX_CAPACITY; i++) {
    SkillFxItem *item = &effects->items[i];
    if (!item->isActive)
      continue;
    item->age += deltaTime;
    if (item->age >= item->seconds)
      item->isActive = false;
  }
}

void SkillFx_Draw(const SkillEffects *effects) {
  for (int i = 0; i < SKILL_FX_CAPACITY; i++) {
    const SkillFxItem *item = &effects->items[i];
    if (item->isActive) {
      effectSeconds = item->seconds;
      DrawBoth(item->fx, item->from, item->at, item->age / item->seconds, 1.0f,
               item->seed);
    }
  }
}

void SkillFx_DrawIcon(SkillFx fx, Rectangle box) {
  // The target a little right of the middle, the user in the left corner;
  // what is around the user is in the middle
  float feet = box.y + box.height / 2.0f + CHEST_HEIGHT * ICON_SIZE / 2.0f;
  Vector2 at = {box.x + box.width * 0.56f, feet};
  Vector2 from = {box.x - 4.0f, box.y + box.height + 14.0f};
  float moment = ICON_MOMENT;

  switch (fx.style) {
  case SKILL_FX_AURA:
  case SKILL_FX_HEAL:
    from = (Vector2){box.x + box.width / 2.0f, box.y + box.height - 8.0f};
    break;
  case SKILL_FX_SHOCKWAVE:
    from = (Vector2){box.x + box.width / 2.0f, box.y + box.height / 2.0f};
    moment = 0.3f;
    break;
  case SKILL_FX_PILLAR:
  case SKILL_FX_NOVA:
  case SKILL_FX_METEOR:
  case SKILL_FX_RAIN:
  case SKILL_FX_BOLTS:
    at.y = box.y + box.height - 10.0f;
    at.x = box.x + box.width / 2.0f;
    break;
  case SKILL_FX_SLASH:
  case SKILL_FX_STAB:
  case SKILL_FX_SPIN:
    moment = 0.32f; // a cut is at its fullest early
    break;
  default:
    break;
  }

  effectSeconds = STYLES[fx.style][0] + STYLES[fx.style][1] * (float)fx.count;
  BeginScissorMode((int)box.x, (int)box.y, (int)box.width, (int)box.height);
  DrawBoth(fx, from, at, moment, ICON_SIZE, 7u + (unsigned int)fx.count);
  EndScissorMode();
}

Vector3 SkillFx_LightAt(const SkillEffects *effects, Vector2 point) {
  Vector3 light = {0};

  for (int i = 0; i < SKILL_FX_CAPACITY; i++) {
    const SkillFxItem *item = &effects->items[i];
    if (!item->isActive)
      continue;

    // Where its light comes from: the user for what is around the user,
    // the nearest of the way for what crosses from one to the other, and
    // else the target
    Vector2 source = item->at;
    switch (item->fx.style) {
    case SKILL_FX_AURA:
    case SKILL_FX_HEAL:
    case SKILL_FX_SHOCKWAVE:
      source = item->from;
      break;
    case SKILL_FX_BEAM:
    case SKILL_FX_SHOTS: {
      Vector2 way = Vector2Subtract(item->at, item->from);
      float length = Vector2LengthSqr(way);
      float along = (length > 0.0f)
                        ? Clamp(Vector2DotProduct(
                                    Vector2Subtract(point, item->from), way) /
                                    length,
                                0.0f, 1.0f)
                        : 0.0f;
      source = Vector2Add(item->from, Vector2Scale(way, along));
      break;
    }
    default:
      break;
    }

    // The ground is seen at a slant: a step up the screen is further
    Vector2 away = Vector2Subtract(point, source);
    away.y /= GROUND_FLATNESS;
    float near = 1.0f - Vector2Length(away) / LIGHT_REACH;
    if (near <= 0.0f)
      continue;

    float bright = LIGHT_SHARE * STYLES[item->fx.style][2] * near * near *
                   Envelope(item->age / item->seconds, 0.12f, 0.6f);
    light.x += bright * (float)item->fx.red / 255.0f;
    light.y += bright * (float)item->fx.green / 255.0f;
    light.z += bright * (float)item->fx.blue / 255.0f;
  }
  return light;
}

// How long ago the blow of an effect landed, in seconds; negative before it
static float SinceBlow(const SkillFxItem *item) {
  return item->age - STYLES[item->fx.style][3] * item->seconds;
}

Vector2 SkillFx_Shake(const SkillEffects *effects) {
  Vector2 shake = {0};

  for (int i = 0; i < SKILL_FX_CAPACITY; i++) {
    const SkillFxItem *item = &effects->items[i];
    float since = SinceBlow(item);
    if (!item->isActive || since < 0.0f || since >= SHAKE_SECONDS)
      continue;

    // Hard at first, quickly dying away
    float left = 1.0f - since / SHAKE_SECONDS;
    float reach = SHAKE_SHARE * STYLES[item->fx.style][4] * left * left;
    shake.x += reach * sinf(since * 95.0f + (float)item->seed);
    shake.y += reach * 0.6f * cosf(since * 71.0f + (float)item->seed * 1.7f);
  }
  return shake;
}

float SkillFx_Flash(const SkillEffects *effects) {
  float flash = 0.0f;

  for (int i = 0; i < SKILL_FX_CAPACITY; i++) {
    const SkillFxItem *item = &effects->items[i];
    float since = SinceBlow(item);
    if (!item->isActive || since < 0.0f || since >= FLASH_SECONDS)
      continue;
    flash = fmaxf(flash, FLASH_SHARE * STYLES[item->fx.style][5] *
                             (1.0f - since / FLASH_SECONDS));
  }
  return flash;
}
