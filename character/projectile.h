#ifndef PROJECTILE_H
#define PROJECTILE_H

#include "raylib.h"

// What a ranged weapon sends at its target: the arrow of a bow, the magic
// sphere of a staff. A projectile is a picture that flies, on screen, from
// where it leaves the weapon (WeaponMuzzle, weapon.h) to a point: it knows
// nothing of who shot it or what it does on arrival. Whoever launched it
// asks Projectiles_Update for the ones that arrived, and deals the damage.

typedef enum {
  PROJECTILE_ARROW = 0,
  PROJECTILE_SPHERE,
  PROJECTILE_KIND_COUNT
} ProjectileKind;

// One in flight
typedef struct {
  bool isActive;
  ProjectileKind kind;
  Vector2 position; // on screen
  Vector2 target;   // where it flies to
  bool hitsTarget;  // false = a shot at nothing: it vanishes at its target
  float age;        // seconds in flight
} Projectile;

#define PROJECTILE_CAPACITY 16

// All projectiles in flight. Treat the fields as read-only outside
// projectile.c.
typedef struct {
  Texture2D sprites; // the weapon pictures: borrowed, not unloaded here
  Projectile items[PROJECTILE_CAPACITY];
} Projectiles;

// sprites: the pictures of a Weapon (weapon.sprites), which have the arrow
// and the sphere too. They stay the weapon's.
Projectiles Projectiles_Create(Texture2D sprites);

// Sends one off from a point to another, both on screen. hitsTarget says
// whether something stands at the target: Projectiles_Update reports the
// arrival only then. With all PROJECTILE_CAPACITY in flight, the oldest
// makes room.
void Projectiles_Launch(Projectiles *projectiles, ProjectileKind kind,
                        Vector2 from, Vector2 target, bool hitsTarget);

// Lets deltaTime seconds pass. Projectiles that reached their target are
// gone; the kinds of those that had something to hit are put in arrived,
// which has room for PROJECTILE_CAPACITY. Returns how many.
int Projectiles_Update(Projectiles *projectiles, float deltaTime,
                       ProjectileKind *arrived);

// Draws every projectile in flight. scale: the size on screen of one pixel
// of the pictures, e.g. twice the spriteScale of the player.
void Projectiles_Draw(const Projectiles *projectiles, float scale,
                      Color light);

#endif // PROJECTILE_H
