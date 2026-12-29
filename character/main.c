#include "player.h"
#include "raylib.h"

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 450
#define TARGET_FPS 60

int main(void) {
  // Initialization
  //----------------------------------------------------------------------------
  SetConfigFlags(FLAG_WINDOW_RESIZABLE); // must come BEFORE InitWindow
  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "raylib - assassin");
  SetTargetFPS(TARGET_FPS);

  // The player bounces off the edges of this area
  const Rectangle playArea = {0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT};

  Player player =
      PlayerCreate((Vector2){SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f});

  // Main game loop
  while (!WindowShouldClose()) {
    // Update
    //--------------------------------------------------------------------------

    const Rectangle playArea = {0.0f, 0.0f, (float)GetScreenWidth(),
                                (float)GetScreenHeight()};

    PlayerUpdate(&player, playArea);

    // Draw
    //--------------------------------------------------------------------------
    BeginDrawing();

    ClearBackground(RAYWHITE);

    DrawText("arrow keys to move, space to attack", 10, 10, 20, DARKGRAY);
    PlayerDraw(&player);

    EndDrawing();
  }

  // De-Initialization
  //----------------------------------------------------------------------------
  PlayerUnload(&player);
  CloseWindow();

  return 0;
}
