#include "player.h"

#include "raymath.h"

//------------------------------------------------------------------------------
// Sprite sheet: one row per direction, one column per animation frame
//------------------------------------------------------------------------------
#define SPRITE_SHEET_PATH "resources/assassin-walk.png"
#define SPRITE_SCALE 0.5f // 1.0 = original size

#define IDLE_FRAME_COUNT 1
#define WALK_FRAME_COUNT 8
#define HURT_FRAME_COUNT 3
#define ATTACK_FRAME_COUNT 8

// Animations sit side by side in the sheet, in this order
#define IDLE_FIRST_COLUMN 0
#define WALK_FIRST_COLUMN (IDLE_FIRST_COLUMN + IDLE_FRAME_COUNT)
#define HURT_FIRST_COLUMN (WALK_FIRST_COLUMN + WALK_FRAME_COUNT)
#define ATTACK_FIRST_COLUMN (HURT_FIRST_COLUMN + HURT_FRAME_COUNT)
#define SHEET_COLUMN_COUNT (ATTACK_FIRST_COLUMN + ATTACK_FRAME_COUNT)

// Left-facing directions reuse these rows, mirrored
typedef enum {
  ROW_DOWN = 0,
  ROW_DOWN_SIDE,
  ROW_SIDE,
  ROW_UP_SIDE,
  ROW_UP,
  SHEET_ROW_COUNT
} SheetRow;

//------------------------------------------------------------------------------
// Animation clips, one per player state
//------------------------------------------------------------------------------
#define WALK_FRAME_SECONDS (5.0f / 60.0f)
#define HURT_FRAME_SECONDS (8.0f / 60.0f)
#define ATTACK_FRAME_SECONDS (4.0f / 60.0f)

// {first column, frame count, seconds per frame, loops}
static const AnimationClip STATE_CLIPS[PLAYER_STATE_COUNT] = {
    [PLAYER_IDLE] = {IDLE_FIRST_COLUMN, IDLE_FRAME_COUNT, 0.0f, true},
    [PLAYER_WALK] = {WALK_FIRST_COLUMN, WALK_FRAME_COUNT, WALK_FRAME_SECONDS,
                     true},
    [PLAYER_ATTACK] = {ATTACK_FIRST_COLUMN, ATTACK_FRAME_COUNT,
                       ATTACK_FRAME_SECONDS, false},
    [PLAYER_HURT] = {HURT_FIRST_COLUMN, HURT_FRAME_COUNT, HURT_FRAME_SECONDS,
                     false},
};

//------------------------------------------------------------------------------
// Movement
//------------------------------------------------------------------------------
#define PLAYER_ACCELERATION 0.5f
#define PLAYER_MAX_SPEED 6.0f
#define PLAYER_FRICTION 0.95f // velocity kept each frame
#define PLAYER_BOUNCE 0.8f    // velocity kept after hitting a border
#define MOVING_MIN_SPEED 0.3f // below this the player stands idle
#define HURT_MIN_IMPACT 2.0f  // slower border hits don't hurt

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------

// Row of the sheet that matches the pressed direction keys
static SheetRow DirectionRow(int inputX, int inputY) {
  bool isDiagonal = (inputX != 0);

  if (inputY > 0)
    return isDiagonal ? ROW_DOWN_SIDE : ROW_DOWN;
  if (inputY < 0)
    return isDiagonal ? ROW_UP_SIDE : ROW_UP;
  return ROW_SIDE;
}

// Switches state and plays its animation from the first frame
static void EnterState(Player *player, PlayerState state) {
  player->state = state;
  Animation_Start(&player->animation, &STATE_CLIPS[state]);
}

// Keeps the player inside bounds, bouncing off its borders.
// Returns the speed of the hit, or 0 if no border was touched.
static float BounceOffBorders(Player *player, Rectangle bounds) {
  const float left = bounds.x + player->radius;
  const float right = bounds.x + bounds.width - player->radius;
  const float top = bounds.y + player->radius;
  const float bottom = bounds.y + bounds.height - player->radius;

  float impact = 0.0f;

  if (player->position.x < left) {
    player->position.x = left;
    impact = fabsf(player->velocity.x);
    player->velocity.x *= -PLAYER_BOUNCE;
  }
  if (player->position.x > right) {
    player->position.x = right;
    impact = fabsf(player->velocity.x);
    player->velocity.x *= -PLAYER_BOUNCE;
  }
  if (player->position.y < top) {
    player->position.y = top;
    impact = fabsf(player->velocity.y);
    player->velocity.y *= -PLAYER_BOUNCE;
  }
  if (player->position.y > bottom) {
    player->position.y = bottom;
    impact = fabsf(player->velocity.y);
    player->velocity.y *= -PLAYER_BOUNCE;
  }

  return impact;
}

// Reads the keyboard: steering, attack and facing
static void HandleInput(Player *player) {
  int inputX = IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT);
  int inputY = IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP);
  bool hasDirectionInput = (inputX != 0 || inputY != 0);

  bool isHurt = (player->state == PLAYER_HURT);
  bool isAttacking = (player->state == PLAYER_ATTACK);

  // No steering while hurt or attacking
  if (!isHurt && !isAttacking) {
    player->velocity.x += inputX * PLAYER_ACCELERATION;
    player->velocity.y += inputY * PLAYER_ACCELERATION;
  }

  if (IsKeyPressed(KEY_SPACE) && !isHurt && !isAttacking) {
    EnterState(player, PLAYER_ATTACK);
    isAttacking = true;
  }

  // Facing is locked during an attack
  if (hasDirectionInput && !isAttacking) {
    player->facingRow = DirectionRow(inputX, inputY);
    player->facingSide = (inputX < 0) ? -1 : 1;
  }
}

// Applies friction and the speed limit, moves, and bounces off the borders.
// Returns true while the player is fast enough to show the walk animation.
static bool Move(Player *player, Rectangle bounds) {
  player->velocity = Vector2Scale(player->velocity, PLAYER_FRICTION);

  float speed = Vector2Length(player->velocity);
  if (speed > PLAYER_MAX_SPEED)
    player->velocity =
        Vector2Scale(player->velocity, PLAYER_MAX_SPEED / speed);

  player->position = Vector2Add(player->position, player->velocity);

  float borderImpact = BounceOffBorders(player, bounds);

  // A hard border hit hurts and cancels the attack
  if (borderImpact > HURT_MIN_IMPACT && player->state != PLAYER_HURT)
    EnterState(player, PLAYER_HURT);

  return speed > MOVING_MIN_SPEED;
}

// Advances the current animation. A finished attack or hurt hands control
// back to the player (idle and walk loop, so they never finish).
static void AdvanceAnimation(Player *player) {
  Animation_Update(&player->animation, GetFrameTime());

  if (player->animation.finished)
    EnterState(player, PLAYER_IDLE);
}

// Switches between idle and walk.
// Attack and hurt are left alone: they play until they finish.
static void ChooseIdleOrWalk(Player *player, bool isMoving) {
  if (player->state == PLAYER_ATTACK || player->state == PLAYER_HURT)
    return;

  PlayerState wantedState = isMoving ? PLAYER_WALK : PLAYER_IDLE;
  if (player->state != wantedState)
    EnterState(player, wantedState);
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------

Player PlayerCreate(Vector2 startPosition) {
  Player player = {0};

  player.spriteSheet = LoadTexture(SPRITE_SHEET_PATH);
  player.frameWidth = (float)player.spriteSheet.width / SHEET_COLUMN_COUNT;
  player.frameHeight = (float)player.spriteSheet.height / SHEET_ROW_COUNT;

  player.position = startPosition;
  player.radius = player.frameHeight / 2 * SPRITE_SCALE;

  player.facingRow = ROW_DOWN;
  player.facingSide = 1;
  EnterState(&player, PLAYER_IDLE);

  return player;
}

void PlayerUpdate(Player *player, Rectangle bounds) {
  // Advancing first lets a state entered this frame show its first frame
  AdvanceAnimation(player);
  HandleInput(player);
  bool isMoving = Move(player, bounds);
  ChooseIdleOrWalk(player, isMoving);
}

void PlayerDraw(const Player *player) {
  // A negative source width mirrors the frame
  int sheetColumn = Animation_Column(&player->animation);
  Rectangle sourceFrame = {sheetColumn * player->frameWidth,
                           player->facingRow * player->frameHeight,
                           player->frameWidth * player->facingSide,
                           player->frameHeight};

  // The origin at the frame's middle centers the sprite on the position
  Rectangle destinationFrame = {player->position.x, player->position.y,
                                player->frameWidth * SPRITE_SCALE,
                                player->frameHeight * SPRITE_SCALE};
  Vector2 frameOrigin = {destinationFrame.width / 2,
                         destinationFrame.height / 2};

  DrawCircleV(player->position, player->radius, MAROON);
  DrawTexturePro(player->spriteSheet, sourceFrame, destinationFrame,
                 frameOrigin, 0.0f, WHITE);
}

void PlayerUnload(Player *player) {
  UnloadTexture(player->spriteSheet);
  player->spriteSheet = (Texture2D){0};
}
