#include "monster.h"

#include <math.h>

#include "raymath.h"

//------------------------------------------------------------------------------
// Sprite sheet: one row per facing, one column per animation frame
//------------------------------------------------------------------------------
#define SPRITE_SHEET_PATH "resources/undead-knight.png"

// A frame is drawn this many tiles wide. The frames are wide to leave room
// for the sweep of the sword: the monster itself is under a tile wide.
#define SPRITE_TILE_WIDTHS 2.0f
// Used until a tile size is set; 1.0 = original size
#define DEFAULT_SPRITE_SCALE 1.0f

// Where the feet are in a frame, from its top (0) to its bottom (1)
#define SPRITE_FEET_HEIGHT (102.0f / 104.0f)

// The shadow is this many times as wide as the sprite
#define SHADOW_WIDTH 0.7f

#define IDLE_FRAME_COUNT 6
#define WALK_FRAME_COUNT 8
#define ATTACK_FRAME_COUNT 8
#define HURT_FRAME_COUNT 2
#define DEAD_FRAME_COUNT 1

// Animations sit side by side in the sheet, in this order
#define IDLE_FIRST_COLUMN 0
#define WALK_FIRST_COLUMN (IDLE_FIRST_COLUMN + IDLE_FRAME_COUNT)
#define ATTACK_FIRST_COLUMN (WALK_FIRST_COLUMN + WALK_FRAME_COUNT)
#define HURT_FIRST_COLUMN (ATTACK_FIRST_COLUMN + ATTACK_FRAME_COUNT)
#define DEAD_FIRST_COLUMN (HURT_FIRST_COLUMN + HURT_FRAME_COUNT)
#define SHEET_COLUMN_COUNT (DEAD_FIRST_COLUMN + DEAD_FRAME_COUNT)

// The sheet shows the monster turned to the left, from the front and from
// the back. Facing right reuses these rows, mirrored.
typedef enum {
  ROW_FRONT = 0, // facing down and to the side
  ROW_BACK,      // facing up and to the side
  SHEET_ROW_COUNT
} SheetRow;

//------------------------------------------------------------------------------
// Animation clips, one per monster state
//------------------------------------------------------------------------------
//------------------------------------------------------------------------------
// This monster's own values: another monster would have others
//------------------------------------------------------------------------------

// Rows of tiles its attack reaches in front of it, each wider than the last
#define HIT_BOX_REACH 2

// How long a blow makes it stagger, unable to attack or walk. Half of the
// 0.4 seconds a blow takes the player's steering away.
#define STAGGER_SECONDS 0.2f

// Pause between the start of one attack and the start of the next
#define ATTACK_REST_SECONDS 1.6f

// The blow lands when the attack reaches this frame (0 = its first): the
// first one with the sweep of the sword
#define ATTACK_STRIKE_FRAME 5

#define IDLE_FRAME_SECONDS (9.0f / 60.0f)
#define WALK_FRAME_SECONDS (6.0f / 60.0f)
#define ATTACK_FRAME_SECONDS (5.0f / 60.0f)
// The hurt animation lasts exactly as long as the stagger
#define HURT_FRAME_SECONDS (STAGGER_SECONDS / HURT_FRAME_COUNT)

// {first column, frame count, seconds per frame, loops}
static const AnimationClip STATE_CLIPS[MONSTER_STATE_COUNT] = {
    [MONSTER_IDLE] = {IDLE_FIRST_COLUMN, IDLE_FRAME_COUNT, IDLE_FRAME_SECONDS,
                      true},
    [MONSTER_WALK] = {WALK_FIRST_COLUMN, WALK_FRAME_COUNT, WALK_FRAME_SECONDS,
                      true},
    [MONSTER_ATTACK] = {ATTACK_FIRST_COLUMN, ATTACK_FRAME_COUNT,
                        ATTACK_FRAME_SECONDS, false},
    [MONSTER_HURT] = {HURT_FIRST_COLUMN, HURT_FRAME_COUNT, HURT_FRAME_SECONDS,
                      false},
    // A still picture: no time per frame, so it never ends
    [MONSTER_DEAD] = {DEAD_FIRST_COLUMN, DEAD_FRAME_COUNT, 0.0f, true},
};

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------

// Switches state and plays its animation from the first frame
static void EnterState(Monster *monster, MonsterState state) {
  monster->state = state;
  Animation_Start(&monster->animation, &STATE_CLIPS[state]);
}

// The part of the sprite sheet to draw now.
// A negative width mirrors the frame.
static Rectangle SourceFrame(const Monster *monster) {
  int sheetColumn = Animation_Column(&monster->animation);

  return (Rectangle){sheetColumn * monster->frameWidth,
                     monster->facingRow * monster->frameHeight,
                     monster->frameWidth * monster->facingSide,
                     monster->frameHeight};
}

// Where the feet are in a frame drawn this wide, from its left edge.
// The pictures are centered on the feet; mirroring keeps them there.
static Vector2 FrameOrigin(Rectangle destinationFrame) {
  return (Vector2){destinationFrame.width / 2,
                   destinationFrame.height * SPRITE_FEET_HEIGHT};
}

// Advances the current animation. A finished attack or stagger leaves the
// monster idle (idle and walk loop and the dead picture is still, so they
// never finish).
static void AdvanceAnimation(Monster *monster) {
  int frameBefore = monster->animation.frame;
  Animation_Update(&monster->animation, GetFrameTime());

  // The blow lands on the frame in which the attack reaches its strike
  // frame, even if a long game frame skips past it
  monster->isStriking = (monster->state == MONSTER_ATTACK &&
                         frameBefore < ATTACK_STRIKE_FRAME &&
                         monster->animation.frame >= ATTACK_STRIKE_FRAME);

  if (monster->animation.finished)
    EnterState(monster, MONSTER_IDLE);
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------

Monster MonsterCreate(Vector2 startPosition) {
  Monster monster = {0};

  monster.spriteSheet = LoadTexture(SPRITE_SHEET_PATH);
  monster.frameWidth = (float)monster.spriteSheet.width / SHEET_COLUMN_COUNT;
  monster.frameHeight = (float)monster.spriteSheet.height / SHEET_ROW_COUNT;

  monster.spriteScale = DEFAULT_SPRITE_SCALE;

  monster.position = startPosition;

  monster.facingRow = ROW_FRONT;
  monster.facingSide = 1;
  EnterState(&monster, MONSTER_IDLE);

  return monster;
}

void MonsterSetTileSize(Monster *monster, Vector2 tileSize) {
  if (tileSize.x > 0.0f && monster->frameWidth > 0.0f)
    monster->spriteScale =
        tileSize.x * SPRITE_TILE_WIDTHS / monster->frameWidth;
}

void MonsterSetState(Monster *monster, MonsterState state) {
  if (state < 0 || state >= MONSTER_STATE_COUNT || state == monster->state)
    return;

  if (monster->state == MONSTER_DEAD)
    return;

  // Staggering, it can neither walk nor attack
  bool isStaggering = (monster->state == MONSTER_HURT);
  if (isStaggering && (state == MONSTER_WALK || state == MONSTER_ATTACK))
    return;

  EnterState(monster, state);
}

void MonsterHit(Monster *monster) {
  if (monster->state == MONSTER_DEAD)
    return;

  // From the first frame again, even if it was staggering already
  EnterState(monster, MONSTER_HURT);
}

Vector2 MonsterFacing(const Monster *monster) {
  // The sheet is drawn facing left
  return (Vector2){(monster->facingSide == 1) ? -1.0f : 1.0f,
                   (monster->facingRow == ROW_FRONT) ? 1.0f : -1.0f};
}

void MonsterFace(Monster *monster, Vector2 direction) {
  if (direction.y > 0.0f)
    monster->facingRow = ROW_FRONT;
  else if (direction.y < 0.0f)
    monster->facingRow = ROW_BACK;

  // The sheet is drawn facing left
  if (direction.x < 0.0f)
    monster->facingSide = 1;
  else if (direction.x > 0.0f)
    monster->facingSide = -1;
}

void MonsterUpdate(Monster *monster, Player *target, const Tileset *tileset,
                   Vector2 center) {
  MonsterSetTileSize(monster, TilesetTileSize(tileset));

  // Advancing first lets a state entered this frame show its first frame
  AdvanceAnimation(monster);

  // The target's blow lands on the monster
  if (target->isStriking &&
      TilesetInHitBox(tileset, center, target->position, PlayerFacing(target),
                      PLAYER_HIT_BOX_IS_WIDE, monster->position))
    MonsterHit(monster);

  monster->restSeconds = fmaxf(monster->restSeconds - GetFrameTime(), 0.0f);

  // Free to act, it turns to face the target, and attacks if that puts the
  // target in its hit box and it has rested from its last attack. A
  // staggering monster is not free: MonsterSetState would refuse the attack.
  if (monster->state == MONSTER_IDLE || monster->state == MONSTER_WALK) {
    MonsterFace(monster, TilesetFacing(tileset, center, monster->position,
                                       target->position));

    bool targetInHitBox =
        TilesetInFunnel(tileset, center, monster->position,
                        MonsterFacing(monster), HIT_BOX_REACH,
                        target->position);

    if (targetInHitBox && monster->restSeconds <= 0.0f) {
      MonsterSetState(monster, MONSTER_ATTACK);
      monster->restSeconds = ATTACK_REST_SECONDS;
    }
  }

  // The monster's blow lands on the target, if it hasn't left the hit box
  // since the attack started
  if (monster->isStriking &&
      TilesetInFunnel(tileset, center, monster->position,
                      MonsterFacing(monster), HIT_BOX_REACH, target->position))
    PlayerHit(target, monster->position);
}

void MonsterMarkHitBox(const Monster *monster, Tileset *tileset,
                       Vector2 center, Color color) {
  if (monster->state != MONSTER_ATTACK)
    return;

  TilesetMarkFunnel(tileset, center, monster->position,
                    MonsterFacing(monster), HIT_BOX_REACH, color);
}

void MonsterDrawShadow(const Monster *monster, float elevation, Vector2 shadow,
                       float opacity) {
  float shadowLength = Vector2Length(shadow);
  if (shadowLength < 1.0f || opacity <= 0.0f)
    return;

  Vector2 feet = {monster->position.x, monster->position.y - elevation};

  // The current frame, a little narrower than the monster and as tall as the
  // shadow is long, turned around the feet until its head points along the
  // shadow. Drawn in black, only the outline of the picture is left.
  Rectangle destinationFrame = {
      feet.x, feet.y,
      monster->frameWidth * monster->spriteScale * SHADOW_WIDTH, shadowLength};

  // Unturned, the head points up the screen: (0, -1)
  float rotation = atan2f(shadow.x, -shadow.y) * RAD2DEG;

  DrawTexturePro(monster->spriteSheet, SourceFrame(monster), destinationFrame,
                 FrameOrigin(destinationFrame), rotation,
                 Fade(BLACK, opacity));
}

void MonsterDraw(const Monster *monster, float elevation, Color light) {
  // The origin at the frame's feet stands the sprite on the position
  Rectangle destinationFrame = {monster->position.x,
                                monster->position.y - elevation,
                                monster->frameWidth * monster->spriteScale,
                                monster->frameHeight * monster->spriteScale};

  DrawTexturePro(monster->spriteSheet, SourceFrame(monster), destinationFrame,
                 FrameOrigin(destinationFrame), 0.0f, light);
}

void MonsterUnload(Monster *monster) {
  UnloadTexture(monster->spriteSheet);
  monster->spriteSheet = (Texture2D){0};
}
