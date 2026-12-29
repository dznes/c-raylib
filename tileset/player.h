#ifndef PLAYER_H
#define PLAYER_H

#include "animation.h"
#include "raylib.h"

// What the player is doing. Each state plays its own animation.
typedef enum {
  PLAYER_IDLE = 0,
  PLAYER_WALK,
  PLAYER_ATTACK, // ends when its animation does
  PLAYER_HURT,   // ends when its animation does
  PLAYER_STATE_COUNT
} PlayerState;

// The player character: movement, state and sprite animation.
// Treat the fields as read-only outside player.c.
typedef struct {
  Vector2 position; // where the player stands: the middle of its footprint
  Vector2 velocity; // pixels per game frame

  // Width and height of the ground the player takes up, a diamond.
  // Set with PlayerSetFootprint.
  Vector2 footprintSize;

  Texture2D spriteSheet;
  float frameWidth;  // size of one frame in the sheet
  float frameHeight;
  float spriteScale; // size on screen / size in the sheet

  int facingRow;  // sheet row of the direction the player faces
  int facingSide; // 1 = as drawn in the sheet, -1 = mirrored (left)

  PlayerState state;
  Animation animation; // playback of the current state's clip
} Player;

// Loads the sprite sheet. Call after InitWindow.
Player PlayerCreate(Vector2 startPosition);

// Sets the size of the player's footprint, e.g. the top face of one tile.
// The sprite is resized with it: a frame gets as wide as the footprint.
void PlayerSetFootprint(Player *player, Vector2 size);

// Reads the keyboard, moves the player and picks its frame.
// The footprint bounces off the edges of the play area: a convex polygon given
// by its corners, in order around it. Call once per game frame.
void PlayerUpdate(Player *player, const Vector2 *areaCorners, int cornerCount);

// Draws the player elevation pixels above its position (0 = on flat ground).
// Call between BeginDrawing and EndDrawing.
void PlayerDraw(const Player *player, float elevation);

// Frees the sprite sheet. Call before CloseWindow.
void PlayerUnload(Player *player);

#endif // PLAYER_H
