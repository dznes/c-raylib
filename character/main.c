// The player character on its own: walk, attack, roll and switch weapon on
// an empty floor, with its stats (stats.h): a window to spend stat points
// in, HP and SP bars, and a training dummy to hit.
//
// Compile and run (see README.md):
//   cc main.c player.c weapon.c projectile.c job.c stats.c stats_ui.c ../animation/animation.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main
#include "raylib.h"
#include "raymath.h"

#include "job.h"
#include "player.h"
#include "projectile.h"
#include "stats.h"
#include "stats_ui.h"
#include "weapon.h"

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
#define HELP_TEXT                                                            \
  "arrows: move   hold A: attack   S: weapon   space: roll   C: stats   "   \
  "L: level up   J: next job"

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

static void DummyDraw(const Stats *dummy, Vector2 feet) {
  DrawEllipse((int)feet.x, (int)feet.y, 26, 10, Fade(BLACK, 0.25f));
  DrawRectangle((int)feet.x - 6, (int)feet.y - 70, 12, 70, DUMMY_DARK_COLOR);
  DrawRectangle((int)feet.x - 26, (int)feet.y - 58, 52, 10, DUMMY_COLOR);
  DrawCircle((int)feet.x, (int)feet.y - 82, 14, DUMMY_COLOR);
  StatsUi_DrawSmallHpBar(dummy, (Vector2){feet.x, feet.y - 110}, 60);
}

int main(void) {
  // Initialization
  //----------------------------------------------------------------------------
  SetConfigFlags(FLAG_WINDOW_RESIZABLE); // must come BEFORE InitWindow
  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "raylib - character");
  SetTargetFPS(TARGET_FPS);

  Player player =
      PlayerCreate((Vector2){SCREEN_WIDTH / 3.0f, SCREEN_HEIGHT / 2.0f});
  PlayerSetFootprint(&player, (Vector2){FOOTPRINT_WIDTH, FOOTPRINT_HEIGHT});

  Weapon weapon = WeaponCreate(WEAPON_SWORD);
  Projectiles projectiles = Projectiles_Create(weapon.sprites);

  Stats stats = Stats_Create(JOB_SWORDMAN);
  stats.weapon = WEAPON_STATS[weapon.kind];
  Stats_Recalculate(&stats);

  // The player wears the sheet of its job, if that job has one
  JobSheets jobSheets = Job_LoadSheets();
  WearJob(&player, &weapon, &jobSheets, stats.job);
  StatsUi statsUi = StatsUi_Create();

  Stats dummy = DummyCreate();
  const Vector2 dummyFeet = {SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f};

  // Main game loop
  while (!WindowShouldClose()) {
    // Update
    //--------------------------------------------------------------------------
    Stats_Update(&stats, GetFrameTime());
    Stats_Update(&dummy, GetFrameTime());
    StatsUi_Update(&statsUi, &stats);

    if (IsKeyPressed(LEVEL_UP_KEY))
      Stats_LevelUp(&stats);
    if (IsKeyPressed(NEXT_JOB_KEY)) {
      stats.job = (JobId)((stats.job + 1) % JOB_COUNT);
      Stats_Recalculate(&stats);
      WearJob(&player, &weapon, &jobSheets, stats.job);
    }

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
    PlayerSetAttackSeconds(&player, stats.derived.attackInterval);
    PlayerInput input = {
        .directionX = IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT),
        .directionY = IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP),
        .walk = true,
        .attack = IsKeyDown(ATTACK_KEY) && Stats_CanAttack(&stats),
        .roll = IsKeyPressed(ROLL_KEY),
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
    if (hasStartedAttack)
      Stats_StartAttack(&stats);

    // The blow lands on the dummy if it is near and in front of the player.
    // A bow or a staff lands nothing itself: its arrow or magic sphere
    // leaves for the dummy if that is in range and in front, and else flies
    // off the way the player faces, at nothing
    int hitCount = 0;
    StatsHit hits[PROJECTILE_CAPACITY + 1];
    const Vector2 dummyChest = {dummyFeet.x, dummyFeet.y - DUMMY_CHEST_HEIGHT};

    if (player.isStriking) {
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

    ClearBackground(RAYWHITE);

    DrawRectangleLinesEx((Rectangle){FLOOR_MARGIN, FLOOR_MARGIN,
                                     right - FLOOR_MARGIN,
                                     bottom - FLOOR_MARGIN},
                         1.0f, LIGHTGRAY);

    // Whoever stands further down the screen is in front
    if (player.position.y < dummyFeet.y) {
      PlayerDraw(&player, 0.0f, WHITE);
      WeaponDraw(&weapon, &player, 0.0f, WHITE);
      DummyDraw(&dummy, dummyFeet);
    } else {
      DummyDraw(&dummy, dummyFeet);
      PlayerDraw(&player, 0.0f, WHITE);
      WeaponDraw(&weapon, &player, 0.0f, WHITE);
    }

    Projectiles_Draw(&projectiles, player.spriteScale * 2.0f, WHITE);

    StatsUi_DrawNumbers(&statsUi);
    StatsUi_DrawBars(&stats, 10, 10);
    DrawText(HELP_TEXT, 10, GetScreenHeight() - 24, 10, DARKGRAY);
    DrawText(Job_HasSheet(&jobSheets, stats.job)
                 ? TextFormat("%s: drawn from %s", Stats_JobName(stats.job),
                              Job_SheetPath(stats.job))
                 : TextFormat("%s: no %s, drawn from the player's own sheet",
                              Stats_JobName(stats.job),
                              Job_SheetPath(stats.job)),
             10, 52, 10, DARKGRAY);
    StatsUi_DrawWindow(&statsUi, &stats);

    EndDrawing();
  }

  // De-Initialization
  //----------------------------------------------------------------------------
  WeaponUnload(&weapon);
  PlayerUnload(&player);
  Job_UnloadSheets(&jobSheets);
  CloseWindow();

  return 0;
}
