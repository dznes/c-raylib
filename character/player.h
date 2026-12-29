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
  Vector2 position; // center of the player
  Vector2 velocity; // pixels per game frame
  float radius;     // collision circle

  Texture2D spriteSheet;
  float frameWidth;  // size of one frame in the sheet
  float frameHeight;

  int facingRow;  // sheet row of the direction the player faces
  int facingSide; // 1 = as drawn in the sheet, -1 = mirrored (left)

  PlayerState state;
  Animation animation; // playback of the current state's clip
} Player;

// Loads the sprite sheet. Call after InitWindow.
Player PlayerCreate(Vector2 startPosition);

// Reads the keyboard, moves the player inside bounds and picks its frame.
// Call once per game frame.
void PlayerUpdate(Player *player, Rectangle bounds);

// Call between BeginDrawing and EndDrawing.
void PlayerDraw(const Player *player);

// Frees the sprite sheet. Call before CloseWindow.
void PlayerUnload(Player *player);

#endif // PLAYER_H
