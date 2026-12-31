#include "player.h"

#include "raymath.h"

//------------------------------------------------------------------------------
// Sprite sheet: one row per direction, one column per animation frame
//------------------------------------------------------------------------------
// From the directory of the program that uses the player, which is next to
// this one
#define SPRITE_SHEET_PATH "../character/resources/assassin-walk.png"
// Used until a footprint is set; 1.0 = original size.
// The movement values below are tuned for this scale.
#define DEFAULT_SPRITE_SCALE 0.5f

// With a footprint set, a frame is drawn this many times as wide as it
#define SPRITE_FOOTPRINT_WIDTHS 1.5f

// Where the feet are in a frame, from its top (0) to its bottom (1)
#define SPRITE_FEET_HEIGHT 0.93f

// The shadow is this many times as wide as the sprite
#define SHADOW_WIDTH 0.7f

#define FOOTPRINT_COLOR MAROON
#define FOOTPRINT_OPACITY 0.35f // 0 = invisible, 1 = solid

#define IDLE_FRAME_COUNT 1
#define WALK_FRAME_COUNT 8
#define HURT_FRAME_COUNT 3
#define ATTACK_FRAME_COUNT 8
#define ROLL_FRAME_COUNT 8

// Animations sit side by side in the sheet, in this order
#define IDLE_FIRST_COLUMN 0
#define WALK_FIRST_COLUMN (IDLE_FIRST_COLUMN + IDLE_FRAME_COUNT)
#define HURT_FIRST_COLUMN (WALK_FIRST_COLUMN + WALK_FRAME_COUNT)
#define ATTACK_FIRST_COLUMN (HURT_FIRST_COLUMN + HURT_FRAME_COUNT)
#define ROLL_FIRST_COLUMN (ATTACK_FIRST_COLUMN + ATTACK_FRAME_COUNT)
#define SHEET_COLUMN_COUNT (ROLL_FIRST_COLUMN + ROLL_FRAME_COUNT)

// A sheet can have a second band of rows under those of the directions,
// the same directions again, with the other attacks side by side: each as
// many frames as the swing, which is the attack in the columns above
#define THRUST_FIRST_COLUMN 0
#define SHOOT_FIRST_COLUMN (THRUST_FIRST_COLUMN + ATTACK_FRAME_COUNT)
#define CAST_FIRST_COLUMN (SHOOT_FIRST_COLUMN + ATTACK_FRAME_COUNT)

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
#define ROLL_FRAME_SECONDS (4.0f / 60.0f)

// The blow lands when the attack reaches this frame (0 = its first), of
// either blow
#define ATTACK_STRIKE_FRAME 4

// {first column, frame count, seconds per frame, loops}
static const AnimationClip STATE_CLIPS[PLAYER_STATE_COUNT] = {
    [PLAYER_IDLE] = {IDLE_FIRST_COLUMN, IDLE_FRAME_COUNT, 0.0f, true},
    [PLAYER_WALK] = {WALK_FIRST_COLUMN, WALK_FRAME_COUNT, WALK_FRAME_SECONDS,
                     true},
    [PLAYER_ATTACK] = {ATTACK_FIRST_COLUMN, ATTACK_FRAME_COUNT,
                       ATTACK_FRAME_SECONDS, false},
    [PLAYER_HURT] = {HURT_FIRST_COLUMN, HURT_FRAME_COUNT, HURT_FRAME_SECONDS,
                     false},
    [PLAYER_ROLL] = {ROLL_FIRST_COLUMN, ROLL_FRAME_COUNT, ROLL_FRAME_SECONDS,
                     false},
};

// The attack again, one clip per kind: they differ in their columns, and
// all but the swing are in the second band of the sheet
static const AnimationClip ATTACK_CLIPS[PLAYER_ATTACK_KIND_COUNT] = {
    [PLAYER_ATTACK_SWING] = {ATTACK_FIRST_COLUMN, ATTACK_FRAME_COUNT,
                             ATTACK_FRAME_SECONDS, false},
    [PLAYER_ATTACK_THRUST] = {THRUST_FIRST_COLUMN, ATTACK_FRAME_COUNT,
                              ATTACK_FRAME_SECONDS, false},
    [PLAYER_ATTACK_SHOOT] = {SHOOT_FIRST_COLUMN, ATTACK_FRAME_COUNT,
                             ATTACK_FRAME_SECONDS, false},
    [PLAYER_ATTACK_CAST] = {CAST_FIRST_COLUMN, ATTACK_FRAME_COUNT,
                            ATTACK_FRAME_SECONDS, false},
};

// The row of the sheet the player is drawn from now
static int SheetRowNow(const Player *player) {
  bool isInSecondBand = player->state == PLAYER_ATTACK &&
                        PlayerShownAttack(player) != PLAYER_ATTACK_SWING;
  return player->facingRow + (isInSecondBand ? SHEET_ROW_COUNT : 0);
}

//------------------------------------------------------------------------------
// Roll
//------------------------------------------------------------------------------
#define ROLL_TILES 2.0f // how far a roll goes, in tiles (footprints)

// Blows pass the player by until this much of the roll is done (0 .. 1)
#define ROLL_UNHITTABLE_PART 0.5f

//------------------------------------------------------------------------------
// Movement, in pixels per game frame for a sprite at DEFAULT_SPRITE_SCALE.
// A smaller or larger sprite moves proportionally slower or faster.
//------------------------------------------------------------------------------
#define PLAYER_ACCELERATION 0.7f // speed gained per frame while steering
#define PLAYER_DECELERATION 0.9f // speed lost per frame when not steering
#define PLAYER_MAX_SPEED 6.0f
#define HURT_FRICTION 0.95f // velocity kept each frame while hurt
#define MOVING_MIN_SPEED 0.3f // below this the player stands idle
#define HIT_BOUNCE_SPEED 5.0f // speed of the bounce away from a blow

// In a corner, moving back inside one border can cross the other: the
// borders are gone through this many times to settle on the corner
#define BORDER_PASSES 3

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

// The clip of a state: for an attack, that of the blow the player shows
static const AnimationClip *StateClip(const Player *player,
                                      PlayerState state) {
  if (state == PLAYER_ATTACK)
    return &ATTACK_CLIPS[PlayerShownAttack(player)];
  return &STATE_CLIPS[state];
}

// Switches state and plays its animation from the first frame
static void EnterState(Player *player, PlayerState state) {
  player->state = state;
  Animation_Start(&player->animation, StateClip(player, state));
}

// After the blow the player shows may have changed: an attack under way
// goes on with the frames of the new one. The blows are as long as each
// other, so the frame it is on and the time spent on it stay.
static void KeepAttackClip(Player *player) {
  if (player->state == PLAYER_ATTACK)
    player->animation.clip = StateClip(player, PLAYER_ATTACK);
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

// Keeps the footprint inside the play area: it stops at the borders.
static void StayInsideBorders(Player *player, const Vector2 *areaCorners,
                              int cornerCount) {
  if (cornerCount < 3)
    return;

  Vector2 areaMiddle = {0};
  for (int i = 0; i < cornerCount; i++)
    areaMiddle = Vector2Add(areaMiddle, areaCorners[i]);
  areaMiddle = Vector2Scale(areaMiddle, 1.0f / (float)cornerCount);

  for (int pass = 0; pass < BORDER_PASSES; pass++) {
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

      // The part of the velocity going into the border is lost; the part
      // along it is kept, so the player slides along the border
      float approachSpeed = -Vector2DotProduct(player->velocity, normal);
      if (approachSpeed > 0.0f)
        player->velocity =
            Vector2Add(player->velocity, Vector2Scale(normal, approachSpeed));
    }
  }
}

// The keyboard as input: arrow keys, A and space
static PlayerInput KeyboardInput(void) {
  return (PlayerInput){
      .directionX = IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT),
      .directionY = IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP),
      .walk = true,
      .attack = IsKeyPressed(KEY_A),
      .roll = IsKeyPressed(KEY_SPACE),
  };
}

// The way a whole roll covers on screen: ROLL_TILES tiles the way the player
// faces. Tiles are the size of the footprint. Straight left, right, up or
// down leads to the tile touching by a corner, a whole footprint away; a
// diagonal leads to the tile touching by a side, half a footprint each way.
static Vector2 RollTravel(const Player *player) {
  Vector2 facing = PlayerFacing(player);
  bool isDiagonal = (facing.x != 0.0f && facing.y != 0.0f);
  float tileStep = isDiagonal ? 0.5f : 1.0f;

  return (Vector2){
      facing.x * player->footprintSize.x * tileStep * ROLL_TILES,
      facing.y * player->footprintSize.y * tileStep * ROLL_TILES,
  };
}

// Brings the velocity closer to the one the input asks for: full speed the
// way the keys say, the same on a diagonal as straight, or a stop when
// isSteering is false. The speed changes by a fixed amount each frame, so
// the player picks up speed, turns around and stops in a few frames each,
// without sliding.
static void Steer(Player *player, PlayerInput input, bool isSteering) {
  // A blow sends the player sliding: it slows down by itself
  if (player->state == PLAYER_HURT) {
    player->velocity = Vector2Scale(player->velocity, HURT_FRICTION);
    return;
  }

  float speedFactor = SpeedFactor(player);
  Vector2 wantedVelocity = {0};
  float speedChange = PLAYER_DECELERATION * speedFactor;

  if (isSteering) {
    Vector2 direction = Vector2Normalize(
        (Vector2){(float)input.directionX, (float)input.directionY});
    wantedVelocity = Vector2Scale(direction, PLAYER_MAX_SPEED * speedFactor);
    speedChange = PLAYER_ACCELERATION * speedFactor;
  }

  player->velocity =
      Vector2MoveTowards(player->velocity, wantedVelocity, speedChange);
}

// Does what the input says: steering, facing, attack and roll
static void HandleInput(Player *player, PlayerInput input) {
  bool hasDirectionInput = (input.directionX != 0 || input.directionY != 0);

  // No steering, turning or new action while hurt, attacking or rolling
  bool isBusy = (player->state == PLAYER_HURT ||
                 player->state == PLAYER_ATTACK ||
                 player->state == PLAYER_ROLL);

  Steer(player, input, input.walk && hasDirectionInput && !isBusy);

  if (isBusy)
    return;

  // Turning comes first, so an attack or a roll goes the way the keys say
  if (hasDirectionInput) {
    player->facingRow = DirectionRow(input.directionX, input.directionY);
    player->facingSide = (input.directionX < 0) ? -1 : 1;
  }

  if (input.roll) {
    EnterState(player, PLAYER_ROLL);
    player->rollTravel = RollTravel(player);
    player->rollProgress = 0.0f;
    player->velocity = (Vector2){0}; // the roll alone moves the player
  } else if (input.attack) {
    EnterState(player, PLAYER_ATTACK);
  }
}

// Applies the speed limit, moves, and stops at the borders.
// Returns true while the player is fast enough to show the walk animation.
static bool Move(Player *player, const Vector2 *areaCorners,
                 int cornerCount) {
  float speedFactor = SpeedFactor(player);
  float maxSpeed = PLAYER_MAX_SPEED * speedFactor;

  float speed = Vector2Length(player->velocity);
  if (speed > maxSpeed)
    player->velocity = Vector2Scale(player->velocity, maxSpeed / speed);

  // A roll moves the player by itself, as its animation advances
  if (player->state == PLAYER_ROLL)
    player->velocity = (Vector2){0};

  player->position = Vector2Add(player->position, player->velocity);

  StayInsideBorders(player, areaCorners, cornerCount);

  return speed > MOVING_MIN_SPEED * speedFactor;
}

// Moves a rolling player as far as its animation got since the last frame,
// so the roll covers its whole way exactly when the animation ends
static void AdvanceRoll(Player *player) {
  float progress = Animation_Progress(&player->animation);

  player->position = Vector2Add(
      player->position,
      Vector2Scale(player->rollTravel, progress - player->rollProgress));
  player->rollProgress = progress;
}

// Advances the current animation. A finished attack, hurt or roll hands
// control back to the player (idle and walk loop, so they never finish).
static void AdvanceAnimation(Player *player) {
  int frameBefore = player->animation.frame;
  float deltaTime = GetFrameTime();

  // An attack that is to take more or less time than its animation plays
  // it that much slower or faster
  if (player->state == PLAYER_ATTACK && player->attackSeconds > 0.0f)
    deltaTime *= ATTACK_FRAME_COUNT * ATTACK_FRAME_SECONDS /
                 player->attackSeconds;

  Animation_Update(&player->animation, deltaTime);

  if (player->state == PLAYER_ROLL)
    AdvanceRoll(player);

  // The blow lands on the frame in which the attack reaches its strike
  // frame, even if a long game frame skips past it
  player->isStriking =
      (player->state == PLAYER_ATTACK &&
       Animation_ReachedFrame(&player->animation, frameBefore,
                              ATTACK_STRIKE_FRAME));

  if (player->animation.finished)
    EnterState(player, PLAYER_IDLE);
}

// Switches between idle and walk.
// Attack, hurt and roll are left alone: they play until they finish.
static void ChooseIdleOrWalk(Player *player, bool isMoving) {
  if (player->state == PLAYER_ATTACK || player->state == PLAYER_HURT ||
      player->state == PLAYER_ROLL)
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

  player.ownSheet = LoadTexture(SPRITE_SHEET_PATH);
  player.spriteScale = DEFAULT_SPRITE_SCALE;
  PlayerSetSpriteSheet(&player, player.ownSheet);

  player.position = startPosition;

  player.facingRow = ROW_DOWN;
  player.facingSide = 1;
  EnterState(&player, PLAYER_IDLE);

  return player;
}

void PlayerControl(Player *player, PlayerInput input,
                   const Vector2 *areaCorners, int cornerCount) {
  // Advancing first lets a state entered this frame show its first frame
  AdvanceAnimation(player);
  HandleInput(player, input);
  bool isMoving = Move(player, areaCorners, cornerCount);
  ChooseIdleOrWalk(player, isMoving);
}

void PlayerUpdate(Player *player, const Vector2 *areaCorners,
                  int cornerCount) {
  PlayerControl(player, KeyboardInput(), areaCorners, cornerCount);
}

Vector2 PlayerFacing(const Player *player) {
  float side = (float)player->facingSide;

  switch (player->facingRow) {
  case ROW_DOWN:
    return (Vector2){0.0f, 1.0f};
  case ROW_DOWN_SIDE:
    return (Vector2){side, 1.0f};
  case ROW_SIDE:
    return (Vector2){side, 0.0f};
  case ROW_UP_SIDE:
    return (Vector2){side, -1.0f};
  default: // ROW_UP
    return (Vector2){0.0f, -1.0f};
  }
}

void PlayerHit(Player *player, Vector2 from) {
  if (player->state == PLAYER_HURT)
    return;

  // Blows pass a rolling player by until it is far enough into its roll
  if (player->state == PLAYER_ROLL &&
      player->rollProgress < ROLL_UNHITTABLE_PART)
    return;

  // Away from the blow; struck from its own spot, the way it isn't facing
  Vector2 away = Vector2Subtract(player->position, from);
  if (Vector2Length(away) < 0.001f)
    away = Vector2Negate(PlayerFacing(player));

  player->velocity = Vector2Scale(Vector2Normalize(away),
                                  HIT_BOUNCE_SPEED * SpeedFactor(player));

  // Being hurt cancels an attack or the rest of a roll, and takes the
  // steering away until it ends
  EnterState(player, PLAYER_HURT);
}

void PlayerSetSpriteSheet(Player *player, Texture2D sheet) {
  player->spriteSheet = (sheet.id != 0) ? sheet : player->ownSheet;

  // Frames are as wide as they are high: a sheet that is so with twice the
  // rows has the second band, of the other attacks
  player->sheetHasMoreAttacks =
      (player->spriteSheet.width * SHEET_ROW_COUNT * 2 ==
       player->spriteSheet.height * SHEET_COLUMN_COUNT);
  int rowCount = SHEET_ROW_COUNT * (player->sheetHasMoreAttacks ? 2 : 1);

  player->frameWidth = (float)player->spriteSheet.width / SHEET_COLUMN_COUNT;
  player->frameHeight = (float)player->spriteSheet.height / rowCount;
  KeepAttackClip(player);

  // A sheet with frames of another size is drawn as big as the last one
  PlayerSetFootprint(player, player->footprintSize);
}

void PlayerSetAttackKind(Player *player, PlayerAttackKind kind) {
  if (kind < 0 || kind >= PLAYER_ATTACK_KIND_COUNT)
    kind = PLAYER_ATTACK_SWING;
  player->attackKind = kind;
  KeepAttackClip(player);
}

PlayerAttackKind PlayerShownAttack(const Player *player) {
  return player->sheetHasMoreAttacks ? player->attackKind
                                     : PLAYER_ATTACK_SWING;
}

void PlayerSetAttackSeconds(Player *player, float seconds) {
  player->attackSeconds = (seconds > 0.0f) ? seconds : 0.0f;
}

void PlayerSetFootprint(Player *player, Vector2 size) {
  player->footprintSize = size;

  if (size.x > 0.0f && player->frameWidth > 0.0f)
    player->spriteScale =
        size.x * SPRITE_FOOTPRINT_WIDTHS / player->frameWidth;
}

// The part of the sprite sheet to draw now.
// A negative width mirrors the frame.
static Rectangle SourceFrame(const Player *player) {
  return Animation_SourceFrame(&player->animation, player->frameWidth,
                               player->frameHeight, SheetRowNow(player),
                               player->facingSide);
}

Vector2 PlayerFramePoint(const Player *player, float elevation,
                         Vector2 framePoint) {
  // The frame is drawn with its feet on the position: in the middle of its
  // width, SPRITE_FEET_HEIGHT down its height
  float fromFeetX = framePoint.x - player->frameWidth / 2;
  float fromFeetY = framePoint.y - player->frameHeight * SPRITE_FEET_HEIGHT;

  return (Vector2){
      player->position.x + fromFeetX * player->facingSide * player->spriteScale,
      player->position.y - elevation + fromFeetY * player->spriteScale,
  };
}

void PlayerDrawShadow(const Player *player, float elevation, Vector2 shadow,
                      float opacity) {
  float shadowLength = Vector2Length(shadow);
  if (shadowLength < 1.0f || opacity <= 0.0f)
    return;

  Vector2 feet = {player->position.x, player->position.y - elevation};

  // The current frame, a little narrower than the player and as tall as the
  // shadow is long, turned around the feet until its head points along the shadow.
  // Drawn in black, only the outline of the picture is left.
  Rectangle destinationFrame = {
      feet.x, feet.y, player->frameWidth * player->spriteScale * SHADOW_WIDTH,
      shadowLength};
  Vector2 frameOrigin = {destinationFrame.width / 2,
                         destinationFrame.height * SPRITE_FEET_HEIGHT};

  // Unturned, the head points up the screen: (0, -1)
  float rotation = atan2f(shadow.x, -shadow.y) * RAD2DEG;

  DrawTexturePro(player->spriteSheet, SourceFrame(player), destinationFrame,
                 frameOrigin, rotation, Fade(BLACK, opacity));
}

void PlayerDraw(const Player *player, float elevation, Color light) {
  Vector2 feet = {player->position.x, player->position.y - elevation};

  // Footprint: a diamond around the feet, as two triangles
  float halfWidth = player->footprintSize.x / 2.0f;
  float halfHeight = player->footprintSize.y / 2.0f;
  Vector2 top = {feet.x, feet.y - halfHeight};
  Vector2 right = {feet.x + halfWidth, feet.y};
  Vector2 bottom = {feet.x, feet.y + halfHeight};
  Vector2 left = {feet.x - halfWidth, feet.y};
  Color footprintColor =
      ColorTint(Fade(FOOTPRINT_COLOR, FOOTPRINT_OPACITY), light);

  DrawTriangle(top, left, bottom, footprintColor);
  DrawTriangle(top, bottom, right, footprintColor);

  // The origin at the frame's feet stands the sprite on the position
  Rectangle destinationFrame = {feet.x, feet.y,
                                player->frameWidth * player->spriteScale,
                                player->frameHeight * player->spriteScale};
  Vector2 frameOrigin = {destinationFrame.width / 2,
                         destinationFrame.height * SPRITE_FEET_HEIGHT};

  DrawTexturePro(player->spriteSheet, SourceFrame(player), destinationFrame,
                 frameOrigin, 0.0f, light);
}

void PlayerUnload(Player *player) {
  // Only its own: a sheet set with PlayerSetSpriteSheet is the caller's
  UnloadTexture(player->ownSheet);
  player->ownSheet = (Texture2D){0};
  player->spriteSheet = (Texture2D){0};
}
