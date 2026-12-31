#include "projectile.h"

#include <math.h>

#include "raymath.h"

// Where the pictures are in the weapon pictures (resources/weapons.png,
// second row: tools/make_ranged_weapons.py draws them and prints these)
static const Rectangle SOURCES[PROJECTILE_KIND_COUNT] = {
    [PROJECTILE_ARROW] = {75, 60, 28, 7},
    [PROJECTILE_SPHERE] = {105, 60, 19, 19},
};

// Pixels on screen per second
static const float SPEEDS[PROJECTILE_KIND_COUNT] = {
    [PROJECTILE_ARROW] = 900.0f,
    [PROJECTILE_SPHERE] = 520.0f,
};

// The sphere swells and shrinks as it flies, and leaves a fading trail of
// smaller ones behind it
#define SPHERE_PULSES_PER_SECOND 6.0f
#define SPHERE_PULSE 0.15f
#define SPHERE_TRAIL_COUNT 4
#define SPHERE_TRAIL_SPACING 12.0f // pixels on screen between two of them

Projectiles Projectiles_Create(Texture2D sprites) {
  Projectiles projectiles = {0};

  projectiles.sprites = sprites;
  return projectiles;
}

void Projectiles_Launch(Projectiles *projectiles, ProjectileKind kind,
                        Vector2 from, Vector2 target, bool hitsTarget) {
  if (kind < 0 || kind >= PROJECTILE_KIND_COUNT)
    return;

  // A free place, or else that of the one longest in flight
  Projectile *place = &projectiles->items[0];
  for (int i = 0; i < PROJECTILE_CAPACITY; i++) {
    Projectile *item = &projectiles->items[i];
    if (!item->isActive) {
      place = item;
      break;
    }
    if (item->age > place->age)
      place = item;
  }

  *place = (Projectile){.isActive = true,
                        .kind = kind,
                        .position = from,
                        .target = target,
                        .hitsTarget = hitsTarget};
}

int Projectiles_Update(Projectiles *projectiles, float deltaTime,
                       ProjectileKind *arrived) {
  int arrivedCount = 0;

  for (int i = 0; i < PROJECTILE_CAPACITY; i++) {
    Projectile *item = &projectiles->items[i];
    if (!item->isActive)
      continue;

    item->age += deltaTime;
    float step = SPEEDS[item->kind] * deltaTime;
    Vector2 toTarget = Vector2Subtract(item->target, item->position);

    if (Vector2Length(toTarget) <= step) {
      item->isActive = false;
      if (item->hitsTarget)
        arrived[arrivedCount++] = item->kind;
      continue;
    }
    item->position = Vector2Add(
        item->position, Vector2Scale(Vector2Normalize(toTarget), step));
  }
  return arrivedCount;
}

static void DrawOne(const Projectiles *projectiles, const Projectile *item,
                    float scale, Color light) {
  Rectangle source = SOURCES[item->kind];
  Vector2 toTarget = Vector2Subtract(item->target, item->position);
  Vector2 direction = Vector2Normalize(toTarget);

  if (item->kind == PROJECTILE_ARROW) {
    // Its picture flies to the right: turned to where it flies, around its
    // head
    Rectangle destination = {item->position.x, item->position.y,
                             source.width * scale, source.height * scale};
    Vector2 head = {(source.width - 2) * scale, source.height * scale / 2};
    DrawTexturePro(projectiles->sprites, source, destination, head,
                   atan2f(direction.y, direction.x) * RAD2DEG, light);
    return;
  }

  // The sphere: the trail first, the furthest and faintest first
  float pulse =
      1.0f + SPHERE_PULSE * sinf(item->age * SPHERE_PULSES_PER_SECOND * 2 * PI);
  for (int i = SPHERE_TRAIL_COUNT; i >= 0; i--) {
    // No trail behind where it started
    float behind = fminf(i * SPHERE_TRAIL_SPACING,
                         item->age * SPEEDS[item->kind]);
    float size = source.width * scale * pulse * (1.0f - 0.16f * i);
    Vector2 middle =
        Vector2Subtract(item->position, Vector2Scale(direction, behind));
    Rectangle destination = {middle.x, middle.y, size, size};
    DrawTexturePro(projectiles->sprites, source, destination,
                   (Vector2){size / 2, size / 2}, 0.0f,
                   Fade(light, 1.0f - 0.2f * i));
  }
}

void Projectiles_Draw(const Projectiles *projectiles, float scale,
                      Color light) {
  for (int i = 0; i < PROJECTILE_CAPACITY; i++)
    if (projectiles->items[i].isActive)
      DrawOne(projectiles, &projectiles->items[i], scale, light);
}
