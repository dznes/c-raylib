#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "raylib.h"

#include "definitions.h" // window constants
#include "player.h"
#include "tileset.h"

#define PLAYER_HELP_TEXT "arrow keys to move, space to attack"
#define PLAYER_HELP_FONT_SIZE 20

int main(void) {
  // Initialization
  //----------------------------------------------------------------------------
  srand((unsigned int)time(NULL)); // the tileset picks its tiles with rand()

  const Color backgroundColor = BG_COLOR;
  // Opposite of the background color
  const Color foregroundColor = {(unsigned char)(255 - backgroundColor.r),
                                 (unsigned char)(255 - backgroundColor.g),
                                 (unsigned char)(255 - backgroundColor.b), 255};

  SetTargetFPS(FPS);
  SetTraceLogLevel(LOG_ERROR);
  SetConfigFlags(FLAG_WINDOW_RESIZABLE); // must come BEFORE InitWindow

  if (FULLSCREEN) {
    // The monitor size can't be queried before InitWindow;
    // 0x0 means "use the monitor size"
    InitWindow(0, 0, SCREEN_TITLE);
    ToggleFullscreen();
  } else {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_TITLE);
  }

  Tileset tileset = TilesetCreate();
  if (!tileset.loaded) {
    printf("Texture loading failed\n");
    TilesetUnload(&tileset);
    CloseWindow();
    return EXIT_FAILURE;
  }
  printf("Loaded texture successfully\n");

  Player player = PlayerCreate(
      (Vector2){(float)GetScreenWidth() / 2.0f, (float)GetScreenHeight() / 2.0f});

  // Main game loop
  while (!WindowShouldClose()) {
    // Update
    //--------------------------------------------------------------------------
    TilesetUpdate(&tileset);

    const Vector2 screenCenter = {(float)GetScreenWidth() / 2.0f,
                                  (float)GetScreenHeight() / 2.0f};

    // The player takes up one tile and bounces off the edges of the tile grid
    PlayerSetFootprint(&player, TilesetTileSize(&tileset));
    Vector2 gridCorners[TILESET_CORNER_COUNT];
    TilesetGetCorners(&tileset, screenCenter, gridCorners);
    PlayerUpdate(&player, gridCorners, TILESET_CORNER_COUNT);

    // Draw
    //--------------------------------------------------------------------------
    BeginDrawing();

    ClearBackground(backgroundColor);

    // The player is drawn between the tiles behind it and the ones in front,
    // as high as the tile it stands on
    float playerElevation =
        TilesetAltitudeAt(&tileset, screenCenter, player.position);

    TilesetDrawBehind(&tileset, screenCenter, foregroundColor,
                      player.position);
    PlayerDraw(&player, playerElevation);
    TilesetDrawInFront(&tileset, screenCenter, foregroundColor,
                       player.position);

    if (SHOW_TEXT) {
      TilesetDrawInfo(&tileset, foregroundColor);

      // Top right: the tileset's own text fills the left side
      int helpWidth = MeasureText(PLAYER_HELP_TEXT, PLAYER_HELP_FONT_SIZE);
      DrawText(PLAYER_HELP_TEXT, GetScreenWidth() - helpWidth - 5, 5,
               PLAYER_HELP_FONT_SIZE, foregroundColor);
    }

    EndDrawing();
  }

  // De-Initialization
  //----------------------------------------------------------------------------
  PlayerUnload(&player);
  TilesetUnload(&tileset);
  CloseWindow();

  return EXIT_SUCCESS;
}
