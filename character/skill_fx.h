#ifndef SKILL_FX_H
#define SKILL_FX_H

#include "raylib.h"

#include "skill.h"

// What a skill looks like when it goes off: every skill has a SkillFx of its
// own (skill.h), a shape in a color, and most a picture besides: an
// animation out of resources/effects.png, a fire, a bolt of lightning, a
// cloud of dust. The shapes are drawn here with no pictures, the way
// effects are in animation: flat see-through shapes in two tones,
// their color with a white core, pointed streaks and cuts, stars of light
// where a blow lands, bursts with spikes and lines of force around them,
// and a glow over it all, added to what is under it as light is. An effect
// is only a picture: it knows nothing of who used the skill or what the
// skill does. It also gives off light, shakes the scene and flashes over
// it when its blow lands, for whoever draws the scene to make use of.

#define SKILL_FX_CAPACITY 16

// One effect being shown
typedef struct {
  bool isActive;
  SkillFx fx;
  Vector2 from, at; // the feet of the user and of the target, on screen
  float age;        // seconds it has been shown
  float seconds;    // how long it is shown
  unsigned int seed; // what is random about it, so it stays the same
} SkillFxItem;

// All effects being shown. Treat the fields as read-only outside skill_fx.c.
typedef struct {
  SkillFxItem items[SKILL_FX_CAPACITY];
  unsigned int spawned; // how many there have been
} SkillEffects;

// Loads the pictures the skills are shown with (resources/effects.png),
// if they aren't loaded yet. Call after InitWindow. Without the file the
// effects are drawn without their pictures.
SkillEffects SkillFx_Create(void);

// Frees the pictures, once the last SkillEffects is unloaded. Call before
// CloseWindow.
void SkillFx_Unload(SkillEffects *effects);

// Shows the effect of a skill. from and at are where the user and the
// target stand, on screen: their feet. An effect around the user (an aura,
// a heal, a shockwave) only uses from. With all SKILL_FX_CAPACITY showing,
// the oldest makes room.
void SkillFx_Spawn(SkillEffects *effects, SkillFx fx, Vector2 from, Vector2 at);

// Lets deltaTime seconds pass.
void SkillFx_Update(SkillEffects *effects, float deltaTime);

// Draws every effect. Call between BeginDrawing and EndDrawing, after
// whoever the effects are on.
void SkillFx_Draw(const SkillEffects *effects);

// A small still picture of an effect inside box: the icon of its skill.
void SkillFx_DrawIcon(SkillFx fx, Rectangle box);

// The light the effects showing give off at a point of the ground, on
// screen: red, green and blue, each 0 or more, to add to the light of the
// scene there (LightingShade, ../tileset/lighting.h). An effect lights what
// is around it in its own color, more the nearer it is.
Vector3 SkillFx_LightAt(const SkillEffects *effects, Vector2 point);

// How far to draw the scene from where it is, in pixels: the blows of the
// effects showing shake it, the heavier the more, for a moment.
Vector2 SkillFx_Shake(const SkillEffects *effects);

// How strong a flash of white to draw over the scene, 0 (none) .. 1: the
// heaviest blows light everything up for an instant as they land.
float SkillFx_Flash(const SkillEffects *effects);

#endif // SKILL_FX_H
