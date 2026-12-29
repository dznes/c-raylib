#include <raylib.h>
#include <stdbool.h>
#include "animation.h"

#define SCREEN_WIDTH 750
#define SCREEN_HEIGHT 750

#define FRAME_SIZE 16 // both sheets are one row of 16x16 frames

static const AnimationClip playerIdleClip = {0, 4, 0.15f, true};
static const AnimationClip enemyRunClip = {0, 8, 0.075f, true};

Texture2D playerIdleTexture;
Texture2D enemyTexture;

Animation playerAnim;
Animation enemyAnim;

// Draws the current frame of animation, taken from row 0 of texture
static void DrawAnimation(const Animation *animation, Texture2D texture, Rectangle destination, bool facingRight){
  int direction = 1;
  if(!facingRight){
    direction = -1;
  }

  // A negative source width mirrors the frame
  Rectangle frameRec = {Animation_Column(animation) * FRAME_SIZE, 0, FRAME_SIZE * direction, FRAME_SIZE};

  DrawTexturePro(texture, frameRec, destination, (Vector2){0,0}, 0.0f, WHITE);
}

int main() {
  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Animation System");
  SetTargetFPS(60);

  playerIdleTexture = LoadTexture("../playerIdle.png");
  enemyTexture = LoadTexture("../enemy2Run.png");

  Animation_Start(&playerAnim, &playerIdleClip);
  Animation_Start(&enemyAnim, &enemyRunClip);

  while (!WindowShouldClose()) {
    Animation_Update(&playerAnim, GetFrameTime());
    Animation_Update(&enemyAnim, GetFrameTime());

    BeginDrawing();

    ClearBackground(RAYWHITE);

    DrawAnimation(&playerAnim, playerIdleTexture, (Rectangle){300, 300, 150, 150}, true);

    DrawAnimation(&enemyAnim, enemyTexture, (Rectangle){300, 500, 100, 100}, false);

    EndDrawing();
  }

  UnloadTexture(playerIdleTexture);
  UnloadTexture(enemyTexture);
  CloseWindow();
}
