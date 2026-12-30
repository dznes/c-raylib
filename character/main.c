// The player character on its own: walk, attack, roll and switch weapon on
// an empty floor.
//
// Compile and run (see README.md):
//   cc main.c player.c weapon.c ../animation/animation.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main
#include "raylib.h"

#include "player.h"
#include "weapon.h"

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 450
#define TARGET_FPS 60

// The ground the player takes up: as wide and half as high, like one tile
#define FOOTPRINT_WIDTH 64.0f
#define FOOTPRINT_HEIGHT 32.0f

// Room between the window and the floor the player stays on
#define FLOOR_MARGIN 40.0f

#define SWITCH_WEAPON_KEY KEY_S
#define HELP_TEXT \
  "arrow keys to move, A to attack, S to switch weapon, space to roll"

int main(void) {
  // Initialization
  //----------------------------------------------------------------------------
  SetConfigFlags(FLAG_WINDOW_RESIZABLE); // must come BEFORE InitWindow
  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "raylib - character");
  SetTargetFPS(TARGET_FPS);

  Player player =
      PlayerCreate((Vector2){SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f});
  PlayerSetFootprint(&player, (Vector2){FOOTPRINT_WIDTH, FOOTPRINT_HEIGHT});

  Weapon weapon = WeaponCreate(WEAPON_SWORD);

  // Main game loop
  while (!WindowShouldClose()) {
    // Update
    //--------------------------------------------------------------------------

    // The player stops at the edges of the floor: the window, less a margin.
    // Clockwise, starting at the top left.
    const float right = (float)GetScreenWidth() - FLOOR_MARGIN;
    const float bottom = (float)GetScreenHeight() - FLOOR_MARGIN;
    const Vector2 floorCorners[4] = {{FLOOR_MARGIN, FLOOR_MARGIN},
                                     {right, FLOOR_MARGIN},
                                     {right, bottom},
                                     {FLOOR_MARGIN, bottom}};

    PlayerUpdate(&player, floorCorners, 4);

    // Not in the middle of a blow, which would change its sweep
    if (IsKeyPressed(SWITCH_WEAPON_KEY) && player.state != PLAYER_ATTACK)
      WeaponSwitch(&weapon);

    // Draw
    //--------------------------------------------------------------------------
    BeginDrawing();

    ClearBackground(RAYWHITE);

    DrawRectangleLinesEx((Rectangle){FLOOR_MARGIN, FLOOR_MARGIN,
                                     right - FLOOR_MARGIN,
                                     bottom - FLOOR_MARGIN},
                         1.0f, LIGHTGRAY);
    DrawText(HELP_TEXT, 10, 10, 20, DARKGRAY);

    // On flat ground, in full light
    PlayerDraw(&player, 0.0f, WHITE);
    WeaponDraw(&weapon, &player, 0.0f, WHITE);

    EndDrawing();
  }

  // De-Initialization
  //----------------------------------------------------------------------------
  WeaponUnload(&weapon);
  PlayerUnload(&player);
  CloseWindow();

  return 0;
}
