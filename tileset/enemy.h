#ifndef ENEMY_H
#define ENEMY_H

#include "raylib.h"

#include "../character/player.h"
#include "tileset.h"

// Multiply the enemy's light by this when drawing it, to tell it from the
// player: both use the same pictures.
#define ENEMY_TINT ((Color){255, 140, 140, 255})

// Whether an attack of the enemy also reaches the two tiles diagonally in
// front (the player's own is PLAYER_HIT_BOX_IS_WIDE, in player.h)
#define ENEMY_HIT_BOX_IS_WIDE false

// An enemy standing guard on the tile grid. It has the same body as the
// player (movement, states, pictures) but follows its own rules instead of
// the keyboard: it turns to face the player and attacks when the player
// steps into its hit box.
//
// The hit box of an attack is the tile the attacker stands on and the next
// tile in the direction it faces. The player's is wider: it also has the two
// tiles diagonally in front, on either side of that one.
// Treat the fields as read-only outside enemy.c.
typedef struct {
  Player body;       // draw it with PlayerDraw and PlayerDrawShadow
  float restSeconds; // time left before it may start another attack
} Enemy;

// Loads the sprite sheet. Call after InitWindow.
Enemy EnemyCreate(Vector2 startPosition);

// Makes the enemy act for one game frame on a grid centered on center, and
// settles the blows between it and target: a blow that lands hurts whoever
// is in the attacker's hit box and bounces them away.
// Call once per game frame, after the target's PlayerUpdate.
void EnemyUpdate(Enemy *enemy, Player *target, const Tileset *tileset,
                 Vector2 center);

// Frees the sprite sheet. Call before CloseWindow.
void EnemyUnload(Enemy *enemy);

#endif // ENEMY_H
