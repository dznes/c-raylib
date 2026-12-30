#ifndef WEAPON_H
#define WEAPON_H

#include "player.h"
#include "raylib.h"

// The weapons there are pictures of
typedef enum {
  WEAPON_SWORD = 0,
  WEAPON_DAGGER,
  WEAPON_AXE,
  WEAPON_KATAR,
  WEAPON_KIND_COUNT
} WeaponKind;

// A weapon held by a player. It is only a picture: it follows the hand of
// whoever holds it through its animations, and during an attack it also
// shows the sweep of the blow. It changes nothing about the attack itself.
// Treat the fields as read-only outside weapon.c, except kind.
typedef struct {
  Texture2D sprites; // every weapon and sweep, side by side
  WeaponKind kind;
} Weapon;

// Loads the pictures. Call after InitWindow.
// Check sprites.id of the result: 0 means the pictures failed to load.
Weapon WeaponCreate(WeaponKind kind);

// Changes the weapon to the next kind, and after the last one back to the
// first.
void WeaponSwitch(Weapon *weapon);

// Draws the weapon in holder's hand, and the sweep of the blow while holder
// attacks. Nothing is drawn while holder rolls. Takes the same elevation and
// light as the PlayerDraw of holder, and is to be called right after it.
void WeaponDraw(const Weapon *weapon, const Player *holder, float elevation,
                Color light);

// Frees the pictures. Call before CloseWindow.
void WeaponUnload(Weapon *weapon);

#endif // WEAPON_H
