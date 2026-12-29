#include "player.h"

#include "raymath.h"

//------------------------------------------------------------------------------
// Sprite sheet: one row per direction, one column per animation frame
//------------------------------------------------------------------------------
#define SPRITE_SHEET_PATH "resources/assassin-walk.png"
// Used until a footprint is set; 1.0 = original size.
// The movement values below are tuned for this scale.
#define DEFAULT_SPRITE_SCALE 0.5f

// Where the feet are in a frame, from its top (0) to its bottom (1)
#define SPRITE_FEET_HEIGHT 0.93f

#define FOOTPRINT_COLOR MAROON
#define FOOTPRINT_OPACITY 0.35f // 0 = invisible, 1 = solid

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
// Movement, in pixels per game frame for a sprite at DEFAULT_SPRITE_SCALE.
// A smaller or larger sprite moves proportionally slower or faster.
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

// What the movement values are multiplied by for the sprite's current size
static float SpeedFactor(const Player *player) {
  return player->spriteScale / DEFAULT_SPRITE_SCALE;
}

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

// Unit vector pointing from the border between two corners into the play area
static Vector2 InwardNormal(Vector2 corner, Vector2 nextCorner,
                            Vector2 areaMiddle) {
  Vector2 border = Vector2Subtract(nextCorner, corner);
  Vector2 normal = Vector2Normalize((Vector2){-border.y, border.x});

  if (Vector2DotProduct(Vector2Subtract(areaMiddle, corner), normal) < 0.0f)
    normal = Vector2Negate(normal);
  return normal;
}

// How far the footprint reaches from its middle towards a border, given the
// border's inward normal
static float FootprintReach(const Player *player, Vector2 normal) {
  float sideReach = fabsf(normal.x) * player->footprintSize.x / 2.0f;
  float tipReach = fabsf(normal.y) * player->footprintSize.y / 2.0f;

  return fmaxf(sideReach, tipReach);
}

// Keeps the footprint inside the play area, bouncing off its borders.
// Returns the speed of the hit, or 0 if no border was touched.
static float BounceOffBorders(Player *player, const Vector2 *areaCorners,
                              int cornerCount) {
  if (cornerCount < 3)
    return 0.0f;

  Vector2 areaMiddle = {0};
  for (int i = 0; i < cornerCount; i++)
    areaMiddle = Vector2Add(areaMiddle, areaCorners[i]);
  areaMiddle = Vector2Scale(areaMiddle, 1.0f / (float)cornerCount);

  float impact = 0.0f;

  for (int i = 0; i < cornerCount; i++) {
    Vector2 corner = areaCorners[i];
    Vector2 normal =
        InwardNormal(corner, areaCorners[(i + 1) % cornerCount], areaMiddle);

    // In an area too small for the footprint, the reach stops at the middle,
    // so the borders don't push the player back and forth
    float middleDistance =
        Vector2DotProduct(Vector2Subtract(areaMiddle, corner), normal);
    float reach = fminf(FootprintReach(player, normal), middleDistance);

    float borderDistance =
        Vector2DotProduct(Vector2Subtract(player->position, corner), normal);
    if (borderDistance >= reach)
      continue;

    // Back inside
    player->position = Vector2Add(
        player->position, Vector2Scale(normal, reach - borderDistance));

    // Only the part of the velocity going into the border bounces
    float approachSpeed = -Vector2DotProduct(player->velocity, normal);
    if (approachSpeed > 0.0f) {
      impact = fmaxf(impact, approachSpeed);
      player->velocity = Vector2Add(
          player->velocity,
          Vector2Scale(normal, approachSpeed * (1.0f + PLAYER_BOUNCE)));
    }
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
    float acceleration = PLAYER_ACCELERATION * SpeedFactor(player);
    player->velocity.x += inputX * acceleration;
    player->velocity.y += inputY * acceleration;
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
static bool Move(Player *player, const Vector2 *areaCorners,
                 int cornerCount) {
  player->velocity = Vector2Scale(player->velocity, PLAYER_FRICTION);

  float speedFactor = SpeedFactor(player);
  float maxSpeed = PLAYER_MAX_SPEED * speedFactor;

  float speed = Vector2Length(player->velocity);
  if (speed > maxSpeed)
    player->velocity = Vector2Scale(player->velocity, maxSpeed / speed);

  player->position = Vector2Add(player->position, player->velocity);

  float borderImpact = BounceOffBorders(player, areaCorners, cornerCount);

  // A hard border hit hurts and cancels the attack
  if (borderImpact > HURT_MIN_IMPACT * speedFactor &&
      player->state != PLAYER_HURT)
    EnterState(player, PLAYER_HURT);

  return speed > MOVING_MIN_SPEED * speedFactor;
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

  player.spriteScale = DEFAULT_SPRITE_SCALE;

  player.position = startPosition;

  player.facingRow = ROW_DOWN;
  player.facingSide = 1;
  EnterState(&player, PLAYER_IDLE);

  return player;
}

void PlayerUpdate(Player *player, const Vector2 *areaCorners,
                  int cornerCount) {
  // Advancing first lets a state entered this frame show its first frame
  AdvanceAnimation(player);
  HandleInput(player);
  bool isMoving = Move(player, areaCorners, cornerCount);
  ChooseIdleOrWalk(player, isMoving);
}

void PlayerSetFootprint(Player *player, Vector2 size) {
  player->footprintSize = size;

  if (size.x > 0.0f && player->frameWidth > 0.0f)
    player->spriteScale = size.x / player->frameWidth;
}

void PlayerDraw(const Player *player, float elevation) {
  Vector2 feet = {player->position.x, player->position.y - elevation};

  // Footprint: a diamond around the feet, as two triangles
  float halfWidth = player->footprintSize.x / 2.0f;
  float halfHeight = player->footprintSize.y / 2.0f;
  Vector2 top = {feet.x, feet.y - halfHeight};
  Vector2 right = {feet.x + halfWidth, feet.y};
  Vector2 bottom = {feet.x, feet.y + halfHeight};
  Vector2 left = {feet.x - halfWidth, feet.y};
  Color footprintColor = Fade(FOOTPRINT_COLOR, FOOTPRINT_OPACITY);

  DrawTriangle(top, left, bottom, footprintColor);
  DrawTriangle(top, bottom, right, footprintColor);

  // A negative source width mirrors the frame
  int sheetColumn = Animation_Column(&player->animation);
  Rectangle sourceFrame = {sheetColumn * player->frameWidth,
                           player->facingRow * player->frameHeight,
                           player->frameWidth * player->facingSide,
                           player->frameHeight};

  // The origin at the frame's feet stands the sprite on the position
  Rectangle destinationFrame = {feet.x, feet.y,
                                player->frameWidth * player->spriteScale,
                                player->frameHeight * player->spriteScale};
  Vector2 frameOrigin = {destinationFrame.width / 2,
                         destinationFrame.height * SPRITE_FEET_HEIGHT};

  DrawTexturePro(player->spriteSheet, sourceFrame, destinationFrame,
                 frameOrigin, 0.0f, WHITE);
}

void PlayerUnload(Player *player) {
  UnloadTexture(player->spriteSheet);
  player->spriteSheet = (Texture2D){0};
}
