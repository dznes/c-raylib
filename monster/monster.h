#ifndef MONSTER_H
#define MONSTER_H

#include "raylib.h"

#include "../animation/animation.h"
#include "../character/player.h"
#include "../tileset/tileset.h"

// What the monster is doing. Each state plays its own animation.
typedef enum {
  MONSTER_IDLE = 0,
  MONSTER_WALK,
  MONSTER_ATTACK, // ends when its animation does, then the monster is idle
  MONSTER_HURT,   // staggering from a blow; ends by itself, then it is idle
  MONSTER_DEAD,   // lying on the ground; stays that way
  MONSTER_STATE_COUNT
} MonsterState;

// A monster, the undead knight, standing on the tile grid. It turns to face
// the player and swings its sword when the player steps into its hit box.
//
// Its hit box is a funnel two rows deep: the tile it stands on, the three
// tiles in front of it, and the five tiles behind those.
//
// A blow of the player that reaches it makes it stagger: it plays its hurt
// animation and can neither attack nor walk until it is over. It is not
// pushed back. How long that takes is set for this monster in monster.c.
// Treat the fields as read-only outside monster.c, except position.
typedef struct {
  Vector2 position; // where the monster stands on screen: its feet

  Texture2D spriteSheet;
  float frameWidth;  // size of one frame in the sheet
  float frameHeight;
  float spriteScale; // size on screen / size in the sheet

  int facingRow;  // sheet row of the direction the monster faces
  int facingSide; // 1 = as drawn in the sheet (left), -1 = mirrored (right)

  MonsterState state;
  Animation animation; // playback of the current state's clip

  // True only on the one frame in which an attack lands its blow
  bool isStriking;

  float restSeconds; // time left before it may start another attack
} Monster;

// Loads the sprite sheet. Call after InitWindow.
// Check spriteSheet.id of the result: 0 means the picture failed to load.
Monster MonsterCreate(Vector2 startPosition);

// Sizes the monster for tiles whose top face is this big on screen, so it
// grows and shrinks with the tiles.
void MonsterSetTileSize(Monster *monster, Vector2 tileSize);

// Makes the monster do something else, from the first frame of that
// animation. Asking for what it is already doing changes nothing, and so
// does asking a staggering monster to walk or attack, or a dead one for
// anything.
void MonsterSetState(Monster *monster, MonsterState state);

// The monster takes a blow: it staggers, which also cuts short an attack.
// It stays where it is. Does nothing to a dead monster.
void MonsterHit(Monster *monster);

// The direction the monster faces, on screen: x is -1 (left) or 1 (right),
// y is -1 (up) or 1 (down).
Vector2 MonsterFacing(const Monster *monster);

// Turns the monster towards a direction on screen: x is negative for left
// and positive for right, y is negative for up and positive for down. The
// monster has four facings, the diagonals: straight up or down keeps the
// side it had, straight left or right keeps whether it shows its front or
// its back. (0, 0) changes nothing.
void MonsterFace(Monster *monster, Vector2 direction);

// Makes the monster act for one game frame on a grid centered on center, and
// settles the blows between it and target: target's blow makes the monster
// stagger if it is in target's hit box, and the monster's blow hurts target
// if it is in the monster's.
// Call once per game frame, after the target's PlayerUpdate.
void MonsterUpdate(Monster *monster, Player *target, const Tileset *tileset,
                   Vector2 center);

// While the monster attacks, marks the tiles of its hit box on the tileset,
// to be drawn with color laid over them (see TilesetMarkFunnel). Otherwise
// does nothing. Call once per game frame, after TilesetClearMarks.
void MonsterMarkHitBox(const Monster *monster, Tileset *tileset,
                       Vector2 center, Color color);

// Draws the monster's shadow lying on the ground: its outline, dark and
// see-through. shadow goes from the feet to the tip of the shadow, on screen;
// opacity is 0 (invisible) .. 1 (solid). Takes the same elevation as
// MonsterDraw. Call between BeginDrawing and EndDrawing.
void MonsterDrawShadow(const Monster *monster, float elevation, Vector2 shadow,
                       float opacity);

// Draws the monster elevation pixels above its position (0 = on flat
// ground), with its picture multiplied by light (WHITE = as it is).
// Call between BeginDrawing and EndDrawing.
void MonsterDraw(const Monster *monster, float elevation, Color light);

// Frees the sprite sheet. Call before CloseWindow.
void MonsterUnload(Monster *monster);

#endif // MONSTER_H
