#include "enemy.h"

#include <math.h>

// Pause between the start of one attack and the start of the next
#define ATTACK_REST_SECONDS 1.2f

Enemy EnemyCreate(Vector2 startPosition) {
  Enemy enemy = {0};

  enemy.body = PlayerCreate(startPosition);

  return enemy;
}

void EnemyUpdate(Enemy *enemy, Player *target, const Tileset *tileset,
                 Vector2 center) {
  Player *body = &enemy->body;

  // Like the player, it takes up one tile and stays on the grid
  PlayerSetFootprint(body, TilesetTileSize(tileset));
  Vector2 gridCorners[TILESET_CORNER_COUNT];
  TilesetGetCorners(tileset, center, gridCorners);

  // The target's blow lands on the enemy
  if (target->isStriking &&
      TilesetInHitBox(tileset, center, target->position, PlayerFacing(target),
                      PLAYER_HIT_BOX_IS_WIDE, body->position))
    PlayerHit(body, target->position);

  // It stands its ground and turns to face the target
  Vector2 towardsTarget =
      TilesetFacing(tileset, center, body->position, target->position);
  PlayerInput input = {
      .directionX = (int)towardsTarget.x,
      .directionY = (int)towardsTarget.y,
      .walk = false,
  };

  // It attacks when the target is in the hit box it has once turned, unless
  // it is still resting from its last attack
  enemy->restSeconds = fmaxf(enemy->restSeconds - GetFrameTime(), 0.0f);

  bool isBusy =
      (body->state == PLAYER_ATTACK || body->state == PLAYER_HURT);
  bool targetInHitBox =
      TilesetInHitBox(tileset, center, body->position, towardsTarget,
                      ENEMY_HIT_BOX_IS_WIDE, target->position);

  if (targetInHitBox && !isBusy && enemy->restSeconds <= 0.0f) {
    input.attack = true;
    enemy->restSeconds = ATTACK_REST_SECONDS;
  }

  PlayerControl(body, input, gridCorners, TILESET_CORNER_COUNT);

  // The enemy's blow lands on the target, if it hasn't stepped away since
  // the attack started
  if (body->isStriking &&
      TilesetInHitBox(tileset, center, body->position, PlayerFacing(body),
                      ENEMY_HIT_BOX_IS_WIDE, target->position))
    PlayerHit(target, body->position);
}

void EnemyUnload(Enemy *enemy) { PlayerUnload(&enemy->body); }
