// The player character on its own: walk, attack, roll and switch weapon on
// an empty floor, with its stats (stats.h): a window to spend stat points
// in, HP and SP bars, the skills of its job in a bar (skill.h), and a
// training dummy to hit. The floor and whoever stands on it are lit by the
// light of ../tileset/lighting.h, a sun or a moon, and by what the skills
// give off: the player carries no light of its own.
//
// Compile and run (see README.md):
//   cc main.c player.c weapon.c projectile.c job.c stats.c stats_ui.c skill.c skill_fx.c skill_ui.c ../animation/animation.c ../tileset/lighting.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main
#include "raylib.h"
#include "raymath.h"

#include <stddef.h>

#include "job.h"
#include "player.h"
#include "projectile.h"
#include "skill.h"
#include "skill_fx.h"
#include "skill_ui.h"
#include "stats.h"
#include "stats_ui.h"
#include "weapon.h"

#include "../tileset/lighting.h"

#define SCREEN_WIDTH 1000
#define SCREEN_HEIGHT 600
#define TARGET_FPS 60

// The ground the player takes up: as wide and half as high, like one tile
#define FOOTPRINT_WIDTH 64.0f
#define FOOTPRINT_HEIGHT 32.0f

// Room between the window and the floor the player stays on
#define FLOOR_MARGIN 40.0f

#define ATTACK_KEY KEY_A // held down: attacks come as fast as ASPD allows
#define ROLL_KEY KEY_SPACE
#define SWITCH_WEAPON_KEY KEY_S
#define LEVEL_UP_KEY KEY_L
#define NEXT_JOB_KEY KEY_J
#define LOSE_HP_KEY KEY_H // a quarter of the HP is gone: something to heal
#define HELP_TEXT                                                            \
  "arrows: move   hold A: attack   1-4: skills   S: weapon   space: roll\n" \
  "C: stats   L: level up   J: next job   H: lose HP"
#define TEXT_COLOR ((Color){235, 237, 233, 255})

// Here, where the skills are tried out, the player never runs out of SP: it
// is filled up again every frame. The skills still cost what they cost
// (skill.c), and whoever else uses them pays it.
#define HAS_INFINITE_SP true
// And it has this base SP whatever its job and level, where a job gives a
// novice of level 1 only 11: INT adds to it as to any base SP
#define TEST_BASE_SP 500

// The floor, in full light. It is drawn in squares this big, lit at their
// corners, so the light changes smoothly across it
#define FLOOR_COLOR ((Color){184, 176, 160, 255})
#define FLOOR_LINE_COLOR ((Color){255, 255, 255, 60})
#define FLOOR_SQUARE 20
#define FLOOR_MAX_COLUMNS 128
#define FLOOR_MAX_ROWS 72

// A skill is shown by one attack of the weapon in hand, this long, after
// the time it takes to cast; the blows of a skill with more than one land
// this far apart
#define SKILL_MOTION_SECONDS 0.5f
#define SKILL_HIT_GAP 0.11f
#define PENDING_HIT_CAPACITY 32
// Where a skill that reaches nothing goes off: this much of its reach ahead
#define SKILL_MISS_REACH 0.6f
#define CAST_BAR_WIDTH 60.0f
#define CAST_BAR_HEIGHT 120.0f // above the feet of the player
#define CAST_BAR_COLOR ((Color){232, 193, 112, 255})

// A blow reaches this far from the player, in pixels, in the half of the
// floor it faces; an arrow or a magic sphere this far
#define ATTACK_REACH 110.0f
#define RANGED_REACH 520.0f
// Arrows and spheres fly at this height of the dummy, above its feet
#define DUMMY_CHEST_HEIGHT 56.0f

// What each of the weapon pictures (weapon.h) is worth in a fight
static const StatsWeapon WEAPON_STATS[WEAPON_KIND_COUNT] = {
    [WEAPON_SWORD] = {.type = STATS_WEAPON_SWORD, .atk = 60, .level = 2},
    [WEAPON_DAGGER] = {.type = STATS_WEAPON_DAGGER, .atk = 35, .level = 1},
    [WEAPON_AXE] = {.type = STATS_WEAPON_AXE, .atk = 90, .level = 3},
    [WEAPON_KATAR] = {.type = STATS_WEAPON_KATAR, .atk = 50, .level = 3},
    [WEAPON_BOW] = {.type = STATS_WEAPON_BOW, .atk = 45, .level = 2},
    [WEAPON_STAFF] = {.type = STATS_WEAPON_STAFF, .atk = 25, .level = 2},
};

// The player as its job looks, striking the blow that goes with its weapon,
// and the weapon in the hand of that job
static void WearJob(Player *player, Weapon *weapon, const JobSheets *jobSheets,
                    JobId job) {
  PlayerSetSpriteSheet(player, Job_Sheet(jobSheets, job));
  PlayerSetAttackKind(player, WeaponAttackKind(weapon->kind));
  WeaponSetHolds(weapon, Job_WeaponHolds(jobSheets, job));
}

// The random numbers of the fight: stats.c takes them from whoever calls
// it, so that the tests can pass rolls that aren't random
static int Roll(int min, int max) { return GetRandomValue(min, max); }

// The training dummy: a post that is hit, never hits back, and stands up
// again when its HP is gone
#define DUMMY_LEVEL 12
#define DUMMY_HARD_DEF 10
#define DUMMY_COLOR ((Color){136, 75, 43, 255})
#define DUMMY_DARK_COLOR ((Color){96, 44, 44, 255})

static Stats DummyCreate(void) {
  Stats dummy = Stats_Create(JOB_NOVICE);

  while (dummy.level < DUMMY_LEVEL)
    Stats_LevelUp(&dummy);
  dummy.vit.base = 20;
  dummy.agi.base = 15;
  dummy.luk.base = 10;
  dummy.hardDef = DUMMY_HARD_DEF;
  Stats_Recalculate(&dummy);
  dummy.hp = dummy.derived.maxHp;
  return dummy;
}

// Text that shows on a floor light or dark
static void DrawLabel(const char *text, int x, int y) {
  DrawText(text, x + 1, y + 1, 10, Fade(BLACK, 0.7f));
  DrawText(text, x, y, 10, TEXT_COLOR);
}

// The light at a point of the floor, as the color to draw what is there
// with: that of the sun or the moon, and on top what the skills going off
// give out in their own colors. Nobody carries a torch here: the player
// gives off no light but that of its skills.
static Color LightAt(const Lighting *lighting, const SkillEffects *effects,
                     Vector2 point) {
  // Further from the torch than it reaches: there is none
  Color light = LightingShade(lighting, (Vector3){0.0f, 0.0f, 1.0f}, 1.0f,
                              lighting->torchReach + 1.0f);
  if (!lighting->enabled)
    return light;

  Vector3 glow = SkillFx_LightAt(effects, point);
  return (Color){(unsigned char)Clamp((float)light.r + glow.x * 255.0f, 0, 255),
                 (unsigned char)Clamp((float)light.g + glow.y * 255.0f, 0, 255),
                 (unsigned char)Clamp((float)light.b + glow.z * 255.0f, 0, 255),
                 255};
}

// The whole window as floor, lit, and a square more all around it: a blow
// that shakes the scene shows no edge
static void DrawFloor(const Lighting *lighting, const SkillEffects *effects) {
  static Color corners[FLOOR_MAX_ROWS + 1][FLOOR_MAX_COLUMNS + 1];
  int columns = GetScreenWidth() / FLOOR_SQUARE + 3;
  int rows = GetScreenHeight() / FLOOR_SQUARE + 3;
  if (columns > FLOOR_MAX_COLUMNS)
    columns = FLOOR_MAX_COLUMNS;
  if (rows > FLOOR_MAX_ROWS)
    rows = FLOOR_MAX_ROWS;

  for (int row = 0; row <= rows; row++)
    for (int column = 0; column <= columns; column++)
      corners[row][column] = ColorTint(
          FLOOR_COLOR,
          LightAt(lighting, effects,
                  (Vector2){(float)((column - 1) * FLOOR_SQUARE),
                            (float)((row - 1) * FLOOR_SQUARE)}));

  for (int row = 0; row < rows; row++)
    for (int column = 0; column < columns; column++)
      // The colors go counterclockwise from the top left
      DrawRectangleGradientEx(
          (Rectangle){(float)((column - 1) * FLOOR_SQUARE),
                      (float)((row - 1) * FLOOR_SQUARE), FLOOR_SQUARE,
                      FLOOR_SQUARE},
          corners[row][column], corners[row + 1][column],
          corners[row + 1][column + 1], corners[row][column + 1]);
}

// A blow of a skill that has yet to land
typedef struct {
  float delay; // seconds until it does
  StatsHit hit;
} PendingHit;

static void DummyDraw(const Stats *dummy, Vector2 feet, Color light) {
  DrawEllipse((int)feet.x, (int)feet.y, 26, 10, Fade(BLACK, 0.25f));
  DrawRectangle((int)feet.x - 6, (int)feet.y - 70, 12, 70,
                ColorTint(DUMMY_DARK_COLOR, light));
  DrawRectangle((int)feet.x - 26, (int)feet.y - 58, 52, 10,
                ColorTint(DUMMY_COLOR, light));
  DrawCircle((int)feet.x, (int)feet.y - 82, 14, ColorTint(DUMMY_COLOR, light));
  StatsUi_DrawSmallHpBar(dummy, (Vector2){feet.x, feet.y - 110}, 60);
}

int main(void) {
  // Initialization
  //----------------------------------------------------------------------------
  // Must come BEFORE InitWindow. The edges of the skills' shapes are
  // smoothed
  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "raylib - character");
  SetTargetFPS(TARGET_FPS);

  Player player =
      PlayerCreate((Vector2){SCREEN_WIDTH / 3.0f, SCREEN_HEIGHT / 2.0f});
  PlayerSetFootprint(&player, (Vector2){FOOTPRINT_WIDTH, FOOTPRINT_HEIGHT});

  Weapon weapon = WeaponCreate(WEAPON_SWORD);
  Projectiles projectiles = Projectiles_Create(weapon.sprites);

  Stats stats = Stats_Create(JOB_SWORDMAN);
  stats.weapon = WEAPON_STATS[weapon.kind];
  stats.fixedBaseSp = TEST_BASE_SP;
  Stats_Recalculate(&stats);
  stats.sp = stats.derived.maxSp;

  // The player wears the sheet of its job, if that job has one
  JobSheets jobSheets = Job_LoadSheets();
  WearJob(&player, &weapon, &jobSheets, stats.job);
  StatsUi statsUi = StatsUi_Create();

  Stats dummy = DummyCreate();
  const Vector2 dummyFeet = {SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f};

  // The skills of the job. One at a time: asked for (queued), then cast,
  // then struck with an attack of the weapon
  SkillBook skills = Skills_Create(stats.job);
  SkillEffects effects = SkillFx_Create();
  Lighting lighting = LightingCreate();
  int queuedSlot = -1, castingSlot = -1, strikingSlot = -1;
  float castLeft = 0.0f, castTotal = 0.0f;
  PendingHit pendingHits[PENDING_HIT_CAPACITY];
  int pendingCount = 0;

  // Main game loop
  while (!WindowShouldClose()) {
    // Update
    //--------------------------------------------------------------------------
    Stats_Update(&stats, GetFrameTime());
    Stats_Update(&dummy, GetFrameTime());
    Skills_Update(&skills, &stats, GetFrameTime());
    if (HAS_INFINITE_SP)
      stats.sp = stats.derived.maxSp;
    SkillFx_Update(&effects, GetFrameTime());
    LightingUpdate(&lighting); // T: lighting, N: time of day
    StatsUi_Update(&statsUi, &stats);

    if (IsKeyPressed(LEVEL_UP_KEY))
      Stats_LevelUp(&stats);
    if (IsKeyPressed(LOSE_HP_KEY) && stats.hp > 1)
      Stats_TakeDamage(&stats, (stats.hp - 1 < stats.derived.maxHp / 4)
                                   ? stats.hp - 1
                                   : stats.derived.maxHp / 4);
    if (IsKeyPressed(NEXT_JOB_KEY)) {
      // The skills and buffs of the old job go with it
      Skills_SetJob(&skills, &stats, (JobId)((stats.job + 1) % JOB_COUNT));
      queuedSlot = castingSlot = strikingSlot = -1;
      WearJob(&player, &weapon, &jobSheets, stats.job);
    }

    // A skill is asked for with its key or a click on its slot. It waits
    // for the player to be free, and starts if it is ready then: its SP is
    // taken and it is cast, the player standing still
    int wantedSlot = SkillUi_Wanted();
    if (wantedSlot >= 0)
      queuedSlot = wantedSlot;
    if (queuedSlot >= 0 &&
        Skills_State(&skills, &stats, queuedSlot) != SKILL_READY)
      queuedSlot = -1;
    if (queuedSlot >= 0 && castingSlot < 0 && strikingSlot < 0 &&
        (player.state == PLAYER_IDLE || player.state == PLAYER_WALK) &&
        Skills_Begin(&skills, &stats, queuedSlot)) {
      castingSlot = queuedSlot;
      queuedSlot = -1;
      castTotal = castLeft = Skills_CastSeconds(
          &stats, Skill_OfJob(stats.job, castingSlot));
    }
    bool isCast = false; // the casting is done: the skill is struck now
    if (castingSlot >= 0) {
      castLeft -= GetFrameTime();
      isCast = castLeft <= 0.0f;
    }
    bool isUsingSkill = castingSlot >= 0 || strikingSlot >= 0;

    // Not in the middle of a blow, which would change its sweep
    if (IsKeyPressed(SWITCH_WEAPON_KEY) && player.state != PLAYER_ATTACK) {
      WeaponSwitch(&weapon);
      PlayerSetAttackKind(&player, WeaponAttackKind(weapon.kind));
      stats.weapon = WEAPON_STATS[weapon.kind];
      Stats_Recalculate(&stats);
    }

    // The player stops at the edges of the floor: the window, less a margin.
    // Clockwise, starting at the top left.
    const float right = (float)GetScreenWidth() - FLOOR_MARGIN;
    const float bottom = (float)GetScreenHeight() - FLOOR_MARGIN;
    const Vector2 floorCorners[4] = {{FLOOR_MARGIN, FLOOR_MARGIN},
                                     {right, FLOOR_MARGIN},
                                     {right, bottom},
                                     {FLOOR_MARGIN, bottom}};

    // An attack starts when its key is down and the wait since the last one
    // is over: the attack speed sets the pace, and the attack animation is
    // made to last exactly as long
    // A skill is struck with the same attack of the weapon, at a pace of
    // its own. While it is cast the player only turns
    PlayerSetAttackSeconds(&player, isUsingSkill
                                        ? SKILL_MOTION_SECONDS
                                        : stats.derived.attackInterval);
    PlayerInput input = {
        .directionX = IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT),
        .directionY = IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP),
        .walk = castingSlot < 0,
        .attack = isUsingSkill
                      ? isCast
                      : IsKeyDown(ATTACK_KEY) && Stats_CanAttack(&stats),
        .roll = IsKeyPressed(ROLL_KEY) && !isUsingSkill,
    };
    PlayerState stateBefore = player.state;
    int frameBefore = player.animation.frame;
    PlayerControl(&player, input, floorCorners, 4);

    // An attack has just started if the player is attacking and wasn't, or
    // is back on an earlier frame: one attack ended and the next began
    // within the same game frame
    bool hasStartedAttack =
        player.state == PLAYER_ATTACK &&
        (stateBefore != PLAYER_ATTACK || player.animation.frame < frameBefore);
    if (hasStartedAttack && castingSlot >= 0) {
      strikingSlot = castingSlot;
      castingSlot = -1;
    } else if (hasStartedAttack) {
      Stats_StartAttack(&stats);
    }

    // The blow lands on the dummy if it is near and in front of the player.
    // A bow or a staff lands nothing itself: its arrow or magic sphere
    // leaves for the dummy if that is in range and in front, and else flies
    // off the way the player faces, at nothing
    int hitCount = 0;
    StatsHit hits[PROJECTILE_CAPACITY + 1 + PENDING_HIT_CAPACITY];
    const Vector2 dummyChest = {dummyFeet.x, dummyFeet.y - DUMMY_CHEST_HEIGHT};

    if (player.isStriking && strikingSlot >= 0) {
      // A skill goes off. A spell reaches as far as an arrow, a physical
      // skill as far as the weapon it is struck with
      const Skill *skill = Skill_OfJob(stats.job, strikingSlot);
      bool isAttack =
          skill->kind == SKILL_PHYSICAL || skill->kind == SKILL_MAGIC;
      float reach =
          (skill->kind == SKILL_MAGIC || WeaponIsRanged(weapon.kind))
              ? RANGED_REACH
              : ATTACK_REACH;
      Vector2 facing = Vector2Normalize(PlayerFacing(&player));
      Vector2 toDummy = Vector2Subtract(dummyFeet, player.position);
      bool isInReach = Vector2Length(toDummy) <= reach &&
                       Vector2DotProduct(toDummy, facing) > 0.0f;

      SkillResult result =
          Skills_Strike(&skills, &stats, (isAttack && isInReach) ? &dummy : NULL,
                        strikingSlot, Roll);
      // Its blows land one after the other
      for (int i = 0; i < result.hitCount; i++)
        if (pendingCount < PENDING_HIT_CAPACITY)
          pendingHits[pendingCount++] =
              (PendingHit){(float)i * SKILL_HIT_GAP, result.hits[i]};

      SkillFx_Spawn(&effects, skill->fx, player.position,
                    isInReach ? dummyFeet
                              : Vector2Add(player.position,
                                           Vector2Scale(facing,
                                                        reach *
                                                            SKILL_MISS_REACH)));
    } else if (player.isStriking) {
      bool isRanged = WeaponIsRanged(weapon.kind);
      Vector2 facing = Vector2Normalize(PlayerFacing(&player));
      Vector2 toDummy = Vector2Subtract(dummyFeet, player.position);
      bool isInReach =
          Vector2Length(toDummy) <= (isRanged ? RANGED_REACH : ATTACK_REACH) &&
          Vector2DotProduct(toDummy, facing) > 0.0f;

      if (isRanged) {
        Vector2 muzzle = WeaponMuzzle(&weapon, &player, 0.0f);
        Vector2 target = isInReach
                             ? dummyChest
                             : Vector2Add(muzzle,
                                          Vector2Scale(facing, RANGED_REACH));
        Projectiles_Launch(&projectiles,
                           weapon.kind == WEAPON_BOW ? PROJECTILE_ARROW
                                                     : PROJECTILE_SPHERE,
                           muzzle, target, isInReach);
      } else if (isInReach) {
        StatsAttack attack = Stats_BasicAttack();
        hits[hitCount++] = Stats_PhysicalAttack(&stats, &dummy, &attack, Roll);
      }
    }

    // An arrow that arrives is a physical attack like a blow; a sphere is
    // magic, which always lands
    ProjectileKind arrived[PROJECTILE_CAPACITY];
    int arrivedCount =
        Projectiles_Update(&projectiles, GetFrameTime(), arrived);
    for (int i = 0; i < arrivedCount; i++) {
      StatsAttack attack = Stats_BasicAttack();
      hits[hitCount++] =
          (arrived[i] == PROJECTILE_ARROW)
              ? Stats_PhysicalAttack(&stats, &dummy, &attack, Roll)
              : (StatsHit){STATS_HIT_NORMAL,
                           Stats_MagicDamage(&stats, &dummy, &attack, Roll)};
    }

    // The skill is over when its attack is
    if (strikingSlot >= 0 && player.state != PLAYER_ATTACK)
      strikingSlot = -1;

    // The blows of skills whose time has come
    int stillPending = 0;
    for (int i = 0; i < pendingCount; i++) {
      pendingHits[i].delay -= GetFrameTime();
      if (pendingHits[i].delay <= 0.0f)
        hits[hitCount++] = pendingHits[i].hit;
      else
        pendingHits[stillPending++] = pendingHits[i];
    }
    pendingCount = stillPending;

    for (int i = 0; i < hitCount; i++) {
      Stats_TakeDamage(&dummy, hits[i].damage);
      StatsUi_AddHit(&statsUi, (Vector2){dummyFeet.x, dummyFeet.y - 140},
                     hits[i]);
      if (Stats_IsDead(&dummy))
        dummy = DummyCreate(); // a new one stands in its place
    }

    // Draw
    //--------------------------------------------------------------------------
    BeginDrawing();

    ClearBackground(BLACK);

    // The floor, and whoever stands on it, in the light there is where
    // they are: the skills going off light them too
    // All of it shaken by the blows of the skills as they land
    BeginMode2D((Camera2D){.offset = SkillFx_Shake(&effects), .zoom = 1.0f});
    DrawFloor(&lighting, &effects);
    DrawRectangleLinesEx((Rectangle){FLOOR_MARGIN, FLOOR_MARGIN,
                                     right - FLOOR_MARGIN,
                                     bottom - FLOOR_MARGIN},
                         1.0f, FLOOR_LINE_COLOR);
    Color playerLight = LightAt(&lighting, &effects, player.position);
    Color dummyLight = LightAt(&lighting, &effects, dummyFeet);

    // The player's shadow falls away from the sun or the moon. Their
    // direction is along the floor's columns and rows, which on screen run
    // to the lower right and the lower left
    Vector2 shadowTiles = LightingShadowDirection(&lighting);
    PlayerDrawShadow(&player, 0.0f,
                     (Vector2){(shadowTiles.x - shadowTiles.y) *
                                   FOOTPRINT_WIDTH / 2.0f,
                               (shadowTiles.x + shadowTiles.y) *
                                   FOOTPRINT_HEIGHT / 2.0f},
                     LightingShadowStrength(&lighting));

    // Whoever stands further down the screen is in front
    if (player.position.y < dummyFeet.y) {
      PlayerDraw(&player, 0.0f, playerLight);
      WeaponDraw(&weapon, &player, 0.0f, playerLight);
      DummyDraw(&dummy, dummyFeet, dummyLight);
    } else {
      DummyDraw(&dummy, dummyFeet, dummyLight);
      PlayerDraw(&player, 0.0f, playerLight);
      WeaponDraw(&weapon, &player, 0.0f, playerLight);
    }

    Projectiles_Draw(&projectiles, player.spriteScale * 2.0f, WHITE);
    SkillFx_Draw(&effects);

    // A skill being cast: a bar over the player that fills
    float castShare =
        (castingSlot >= 0 && castTotal > 0.0f) ? 1.0f - castLeft / castTotal
                                               : 1.0f;
    if (castShare < 1.0f) {
      Rectangle castBar = {player.position.x - CAST_BAR_WIDTH / 2.0f,
                           player.position.y - CAST_BAR_HEIGHT, CAST_BAR_WIDTH,
                           6.0f};
      DrawRectangleRec(castBar, Fade(BLACK, 0.6f));
      DrawRectangleRec((Rectangle){castBar.x, castBar.y,
                                   castBar.width * castShare, castBar.height},
                       CAST_BAR_COLOR);
    }

    EndMode2D();

    // The heaviest blows light everything up for an instant
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                  Fade(WHITE, SkillFx_Flash(&effects)));

    StatsUi_DrawNumbers(&statsUi);
    StatsUi_DrawBars(&stats, 10, 10);
    DrawLabel(HELP_TEXT, 10, 68);
    DrawLabel(TextFormat("T: lighting %s   hold N: time of day",
                         lighting.enabled ? "on" : "off"),
              10, 98);
    SkillUi_Draw(&skills, &stats,
                 (castingSlot >= 0) ? castingSlot : strikingSlot, castShare);
    DrawLabel(Job_HasSheet(&jobSheets, stats.job)
                  ? TextFormat("%s: drawn from %s", Stats_JobName(stats.job),
                               Job_SheetPath(stats.job))
                  : TextFormat("%s: no %s, drawn from the player's own sheet",
                               Stats_JobName(stats.job),
                               Job_SheetPath(stats.job)),
              10, 52);
    StatsUi_DrawWindow(&statsUi, &stats);

    EndDrawing();
  }

  // De-Initialization
  //----------------------------------------------------------------------------
  SkillFx_Unload(&effects);
  WeaponUnload(&weapon);
  PlayerUnload(&player);
  Job_UnloadSheets(&jobSheets);
  CloseWindow();

  return 0;
}
