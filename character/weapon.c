#include "weapon.h"

#include <math.h>

#include "raymath.h"

//------------------------------------------------------------------------------
// The pictures: every weapon and sweep in one image, at half the scale of the
// player's sprite sheet
//------------------------------------------------------------------------------
// (from the directory of the program that uses it, next to this one)
#define SPRITES_PATH "../character/resources/weapons.png"

// A weapon picture is drawn this many times as big as the player's frames
#define SHEET_SCALE 2.0f

// One weapon's picture
typedef struct {
  Rectangle source; // where it is in the image
  Vector2 grip;     // where the hand holds it, from the picture's corner
  float angle;      // which way it points in the picture, from the grip:
                    // degrees clockwise from "to the right"
  Rectangle sweep;  // the picture of the sweep of its blow; no width = none
  // Standing and walking, the hand positions are those of a weapon carried
  // point down. A weapon that isn't carried so has its own angle then, for
  // a holder seen from the front and turned to the right:
  bool hasCarryAngle;
  float carryAngle;
  float muzzle; // for a ranged weapon: how far along it, from the grip,
                // what it sends off leaves it
} WeaponPicture;

#define SWORD_SWEEP {120, 2, 90, 49}
#define KATAR_SWEEP {212, 2, 90, 54}

static const WeaponPicture PICTURES[WEAPON_KIND_COUNT] = {
    [WEAPON_SWORD] = {{2, 2, 39, 17}, {3, 8}, 0.0f, SWORD_SWEEP},
    [WEAPON_DAGGER] = {{43, 2, 20, 12}, {2, 6}, 0.0f, SWORD_SWEEP},
    [WEAPON_AXE] = {{65, 2, 24, 34}, {19, 4}, 118.0f, SWORD_SWEEP},
    [WEAPON_KATAR] = {{91, 2, 27, 26}, {21, 6}, 136.0f, KATAR_SWEEP},
    // The second row, drawn by tools/make_ranged_weapons.py. The bow is
    // held upright and aims ahead; the staff is carried upright
    [WEAPON_BOW] = {{2, 60, 13, 45}, {10, 22}, 0.0f, {0}, true, 15.0f, 4.0f},
    [WEAPON_STAFF] = {{17, 60, 56, 13}, {16, 6}, 0.0f, {0}, true, -78.0f,
                      33.0f},
};

// The arrow on the string of a bow about to be shot, and the light around
// the stone of a staff about to be cast with: the pictures projectile.c
// sends flying
#define ARROW_SOURCE ((Rectangle){75, 60, 28, 7})
#define ARROW_NOCK ((Vector2){2, 3}) // its end on the string
#define SPHERE_SOURCE ((Rectangle){105, 60, 19, 19})
// Shown from the first frame of the attack until the one the shot leaves on
#define SHOT_LEAVES_FRAME 4

// In both sweep pictures the curve bulges this way: down and to the left
#define SWEEP_PICTURE_ANGLE 135.0f

//------------------------------------------------------------------------------
// Where the hand is in the player's frames, and which way the weapon points
// there. Read off the player's own sprite sheet by eye: positions are in
// pixels of a frame as it is in the sheet, facing right; angles are degrees
// clockwise from "to the right". Another sheet brings the holds of its hurt
// and attacking frames with it (WeaponSetHolds).
//------------------------------------------------------------------------------
typedef WeaponHold Hold;

// The player's sheet has five rows, one per direction
#define DIRECTION_ROW_COUNT 5
// Rows from this one on show the player from behind
#define FIRST_BACK_ROW 3

#define WALK_FRAME_COUNT 8
#define HURT_FRAME_COUNT 3
#define ATTACK_FRAME_COUNT 8

// Standing and walking, the weapon is carried low in the hand that hangs at
// the player's side while it walks, its point forward and down. That is the
// hand on the right of the picture seen straight from the front, and the one
// on the left seen straight from behind: the other one is up at the chest.

// Standing: the arm hangs still
static const Hold IDLE_HOLDS[DIRECTION_ROW_COUNT] = {
    {127, 105, 57}, {73, 108, 50}, {94, 110, 45},
    {121, 107, 55}, {65, 106, 115},
};

// Walking: the hand swings with the arm, one hold per frame, and the weapon
// tips a little with it
static const Hold WALK_HOLDS[DIRECTION_ROW_COUNT][WALK_FRAME_COUNT] = {
    {{128, 113, 52}, {125, 112, 55}, {118, 104, 62}, {128, 101, 52},
     {127, 113, 53}, {121, 116, 59}, {114, 117, 66}, {122, 105, 58}},
    {{69, 117, 52}, {68, 116, 54}, {68, 117, 54}, {68, 109, 54},
     {70, 113, 51}, {74, 121, 46}, {82, 125, 37}, {72, 117, 49}},
    {{95, 118, 45}, {90, 119, 50}, {84, 124, 56}, {88, 120, 52},
     {95, 115, 45}, {99, 117, 41}, {107, 119, 33}, {100, 124, 40}},
    {{123, 115, 54}, {118, 113, 59}, {110, 125, 67}, {120, 126, 57},
     {123, 115, 54}, {129, 109, 48}, {124, 116, 53}, {128, 119, 49}},
    {{65, 109, 116}, {68, 108, 117}, {74, 114, 114}, {70, 126, 108},
     {64, 108, 117}, {65, 105, 118}, {67, 108, 117}, {68, 122, 110}},
};

// Hurt and attack have one set of pictures from the front and one from behind
static const Hold HURT_HOLDS[2][HURT_FRAME_COUNT] = {
    {{124, 138, 90}, {126, 160, 60}, {129, 92, -40}},
    {{140, 114, 90}, {61, 91, 180}, {131, 111, 90}},
};

// The attack: the weapon is drawn back, cuts down in front, and ends up
// raised
static const Hold ATTACK_HOLDS[2][ATTACK_FRAME_COUNT] = {
    {{106, 62, -120}, {122, 104, -60}, {122, 104, -60}, {124, 84, 15},
     {124, 84, 30}, {124, 84, 45}, {118, 36, -80}, {118, 36, -80}},
    {{104, 88, -60}, {118, 82, -30}, {118, 82, -30}, {148, 92, 25},
     {148, 92, 25}, {148, 92, 25}, {58, 58, -155}, {58, 58, -155}},
};

//------------------------------------------------------------------------------
// The sweep of the blow
//------------------------------------------------------------------------------
// Shown on these frames of the attack, around the one on which the blow
// lands, fading out
#define SWEEP_FIRST_FRAME 3
#define SWEEP_FRAME_COUNT 3
static const float SWEEP_OPACITIES[SWEEP_FRAME_COUNT] = {0.9f, 0.7f, 0.4f};

// Its middle is this far in front of the player, in tiles (footprints), and
// this high above the ground, in footprint heights
#define SWEEP_DISTANCE 0.75f
#define SWEEP_HEIGHT 1.1f

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------

// Where the hand is and which way the weapon points, for what holder is
// doing. False if no weapon is to be drawn.
static bool CurrentHold(const Weapon *weapon, const Player *holder,
                        Hold *hold) {
  int row = Clamp(holder->facingRow, 0, DIRECTION_ROW_COUNT - 1);
  int view = (row >= FIRST_BACK_ROW) ? 1 : 0;
  int frame = holder->animation.frame;
  const WeaponHolds *sheetHolds = weapon->holds;

  const WeaponPicture *picture = &PICTURES[weapon->kind];

  switch (holder->state) {
  case PLAYER_IDLE:
  case PLAYER_WALK:
    *hold = (holder->state == PLAYER_IDLE)
                ? IDLE_HOLDS[row]
                : WALK_HOLDS[row][(int)Clamp(frame, 0, WALK_FRAME_COUNT - 1)];
    // Seen straight from behind, the hand is on the other side
    if (picture->hasCarryAngle)
      hold->angle = (row == DIRECTION_ROW_COUNT - 1)
                        ? 180.0f - picture->carryAngle
                        : picture->carryAngle;
    return true;
  case PLAYER_HURT:
    frame = (int)Clamp(frame, 0, HURT_FRAME_COUNT - 1);
    *hold = sheetHolds ? sheetHolds->hurt[view][frame]
                       : HURT_HOLDS[view][frame];
    return true;
  case PLAYER_ATTACK:
    frame = (int)Clamp(frame, 0, ATTACK_FRAME_COUNT - 1);
    *hold = sheetHolds
                ? sheetHolds->attack[PlayerShownAttack(holder)][view][frame]
                : ATTACK_HOLDS[view][frame];
    return true;
  default: // rolling: tucked away
    return false;
  }
}

// The size on screen of one pixel of the weapon pictures
static float PictureScale(const Player *holder) {
  return holder->spriteScale * SHEET_SCALE;
}

static void DrawSweep(const Weapon *weapon, const Player *holder,
                      float elevation, Color light) {
  int sweepFrame = holder->animation.frame - SWEEP_FIRST_FRAME;
  if (PICTURES[weapon->kind].sweep.width <= 0.0f)
    return; // a bow or a staff: nothing is swept
  if (holder->state != PLAYER_ATTACK || sweepFrame < 0 ||
      sweepFrame >= SWEEP_FRAME_COUNT)
    return;

  // One tile the way the player faces, on screen: a whole footprint straight
  // left, right, up or down, half a footprint each way on a diagonal
  Vector2 facing = PlayerFacing(holder);
  bool isDiagonal = (facing.x != 0.0f && facing.y != 0.0f);
  float tileStep = isDiagonal ? 0.5f : 1.0f;
  Vector2 forward = {facing.x * holder->footprintSize.x * tileStep,
                     facing.y * holder->footprintSize.y * tileStep};

  Rectangle source = PICTURES[weapon->kind].sweep;
  float scale = PictureScale(holder);
  Rectangle destination = {
      holder->position.x + forward.x * SWEEP_DISTANCE,
      holder->position.y - elevation + forward.y * SWEEP_DISTANCE -
          holder->footprintSize.y * SWEEP_HEIGHT,
      source.width * scale, source.height * scale};
  Vector2 middle = {destination.width / 2, destination.height / 2};

  // Turned until its bulge points the way the player faces
  float rotation =
      atan2f(forward.y, forward.x) * RAD2DEG - SWEEP_PICTURE_ANGLE;

  DrawTexturePro(weapon->sprites, source, destination, middle, rotation,
                 Fade(light, SWEEP_OPACITIES[sweepFrame]));
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------

Weapon WeaponCreate(WeaponKind kind) {
  Weapon weapon = {0};

  weapon.sprites = LoadTexture(SPRITES_PATH);
  weapon.kind = (kind >= 0 && kind < WEAPON_KIND_COUNT) ? kind : WEAPON_SWORD;

  return weapon;
}

PlayerAttackKind WeaponAttackKind(WeaponKind kind) {
  switch (kind) {
  case WEAPON_DAGGER:
  case WEAPON_KATAR:
    return PLAYER_ATTACK_THRUST;
  case WEAPON_BOW:
    return PLAYER_ATTACK_SHOOT;
  case WEAPON_STAFF:
    return PLAYER_ATTACK_CAST;
  default:
    return PLAYER_ATTACK_SWING;
  }
}

bool WeaponIsRanged(WeaponKind kind) {
  return kind == WEAPON_BOW || kind == WEAPON_STAFF;
}

// The way the weapon points on screen for a hold, in degrees: the holder
// facing left is the sheet mirrored
static float ScreenAngle(const Player *holder, Hold hold) {
  return (holder->facingSide < 0) ? 180.0f - hold.angle : hold.angle;
}

Vector2 WeaponMuzzle(const Weapon *weapon, const Player *holder,
                     float elevation) {
  Hold hold;
  if (weapon->kind < 0 || weapon->kind >= WEAPON_KIND_COUNT ||
      !CurrentHold(weapon, holder, &hold))
    return PlayerFramePoint(holder, elevation,
                            (Vector2){holder->frameWidth / 2,
                                      holder->frameHeight / 2});

  Vector2 hand =
      PlayerFramePoint(holder, elevation, (Vector2){hold.x, hold.y});
  float angle = ScreenAngle(holder, hold) * DEG2RAD;
  float reach = PICTURES[weapon->kind].muzzle * PictureScale(holder);
  return (Vector2){hand.x + cosf(angle) * reach, hand.y + sinf(angle) * reach};
}

// A bow about to be shot has an arrow on its string; the stone of a staff
// about to be cast with is lit, more and more
static void DrawShotToCome(const Weapon *weapon, const Player *holder,
                           float elevation, Color light) {
  int frame = holder->animation.frame;
  Hold hold;
  if (!WeaponIsRanged(weapon->kind) || holder->state != PLAYER_ATTACK ||
      PlayerShownAttack(holder) != WeaponAttackKind(weapon->kind) ||
      frame >= SHOT_LEAVES_FRAME || !CurrentHold(weapon, holder, &hold))
    return;

  float scale = PictureScale(holder);
  Vector2 muzzle = WeaponMuzzle(weapon, holder, elevation);

  if (weapon->kind == WEAPON_BOW) {
    Rectangle destination = {muzzle.x, muzzle.y, ARROW_SOURCE.width * scale,
                             ARROW_SOURCE.height * scale};
    // The arrow lies across the grip, further back the further it is drawn
    Vector2 origin = {(ARROW_NOCK.x + 6.0f + 2.0f * frame) * scale,
                      ARROW_NOCK.y * scale};
    DrawTexturePro(weapon->sprites, ARROW_SOURCE, destination, origin,
                   ScreenAngle(holder, hold), light);
  } else {
    float size = SPHERE_SOURCE.width * scale * (0.5f + 0.15f * frame);
    Rectangle destination = {muzzle.x, muzzle.y, size, size};
    DrawTexturePro(weapon->sprites, SPHERE_SOURCE, destination,
                   (Vector2){size / 2, size / 2}, 0.0f,
                   Fade(light, 0.5f + 0.1f * frame));
  }
}

void WeaponSetHolds(Weapon *weapon, const WeaponHolds *holds) {
  weapon->holds = holds;
}

void WeaponSwitch(Weapon *weapon) {
  weapon->kind = (WeaponKind)((weapon->kind + 1) % WEAPON_KIND_COUNT);
}

void WeaponDraw(const Weapon *weapon, const Player *holder, float elevation,
                Color light) {
  if (weapon->kind < 0 || weapon->kind >= WEAPON_KIND_COUNT)
    return;

  Hold hold;
  if (!CurrentHold(weapon, holder, &hold))
    return;

  const WeaponPicture *picture = &PICTURES[weapon->kind];
  float scale = PictureScale(holder);

  // Turned around the grip, which sits on the hand, until it points the way
  // the hold says
  Rectangle source = picture->source;
  Vector2 grip = Vector2Scale(picture->grip, scale);
  float rotation = hold.angle - picture->angle;

  // A player facing left is the sheet mirrored: so is the weapon, which then
  // turns the other way around
  if (holder->facingSide < 0) {
    source.width = -source.width;
    grip.x = picture->source.width * scale - grip.x;
    rotation = -rotation;
  }

  Vector2 hand =
      PlayerFramePoint(holder, elevation, (Vector2){hold.x, hold.y});
  Rectangle destination = {hand.x, hand.y, picture->source.width * scale,
                           picture->source.height * scale};

  DrawTexturePro(weapon->sprites, source, destination, grip, rotation, light);

  DrawSweep(weapon, holder, elevation, light);
  DrawShotToCome(weapon, holder, elevation, light);
}

void WeaponUnload(Weapon *weapon) {
  UnloadTexture(weapon->sprites);
  weapon->sprites = (Texture2D){0};
}
