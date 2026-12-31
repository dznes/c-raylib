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
  WEAPON_BOW,
  WEAPON_STAFF,
  WEAPON_KIND_COUNT
} WeaponKind;

// Where the hand that holds the weapon is in one frame of a sprite sheet,
// and which way the weapon points there. x and y are in pixels of the frame
// as it is in the sheet, facing right; angle is in degrees clockwise from
// "to the right".
typedef struct {
  float x, y;
  float angle;
} WeaponHold;

// The holds of the hurt and the attacking frames of one sprite sheet. Those
// frames are drawn twice, seen from the front and from behind: first index
// 0 is the front. The standing and walking frames need none: every sheet
// has the body where the player's own has it there.
typedef struct {
  WeaponHold hurt[2][3];
  WeaponHold attack[PLAYER_ATTACK_KIND_COUNT][2][8];
} WeaponHolds;

// A weapon held by a player. It is only a picture: it follows the hand of
// whoever holds it through its animations, and during an attack it also
// shows the sweep of the blow, or the string of the bow drawn and the stone
// of the staff lit. It changes nothing about the attack itself.
// Treat the fields as read-only outside weapon.c, except kind.
typedef struct {
  Texture2D sprites; // every weapon and sweep, side by side
  WeaponKind kind;
  const WeaponHolds *holds; // of the sheet the holder is drawn from;
                            // NULL = the player's own sheet
} Weapon;

// Loads the pictures. Call after InitWindow.
// Check sprites.id of the result: 0 means the pictures failed to load.
Weapon WeaponCreate(WeaponKind kind);

// Changes the weapon to the next kind, and after the last one back to the
// first.
void WeaponSwitch(Weapon *weapon);

// The attack a weapon is used with: a sword or an axe is swung, a dagger or
// a katar thrust, a bow shot and a staff cast with. For PlayerSetAttackKind.
PlayerAttackKind WeaponAttackKind(WeaponKind kind);

// Whether a weapon strikes from afar: the bow and the staff. Their attack
// lands nothing itself; it sends something off (projectile.h) from
// WeaponMuzzle.
bool WeaponIsRanged(WeaponKind kind);

// Where on screen what a ranged weapon sends off leaves it, in the hand of
// holder as it is drawn now: the middle of the bow, the stone of the staff.
// Takes the same elevation as WeaponDraw.
Vector2 WeaponMuzzle(const Weapon *weapon, const Player *holder,
                     float elevation);

// Tells the weapon where the hand is in the hurt and the attacking frames
// of the sheet its holder is drawn from, e.g. Job_WeaponHolds (job.h) for
// the sheet of a job. The holds stay the caller's. NULL = the holder is
// drawn from the player's own sheet.
void WeaponSetHolds(Weapon *weapon, const WeaponHolds *holds);

// Draws the weapon in holder's hand, and the sweep of the blow while holder
// attacks. Nothing is drawn while holder rolls. Takes the same elevation and
// light as the PlayerDraw of holder, and is to be called right after it.
void WeaponDraw(const Weapon *weapon, const Player *holder, float elevation,
                Color light);

// Frees the pictures. Call before CloseWindow.
void WeaponUnload(Weapon *weapon);

#endif // WEAPON_H
