#include "raylib.h"
#include <math.h>
#include <stdlib.h>

int main(void) {
  const int SCREEN_WIDTH = 640;
  const int SCREEN_HEIGHT = 480;
  const int FONT_SIZE = 20;
  const int FONT_SPACING = 1;

  const char *message = "Dzns drew text!";

  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Raylib - test window");
  SetTargetFPS(60);

  const Vector2 message_size =
      MeasureTextEx(GetFontDefault(), message, FONT_SIZE, FONT_SPACING);

  float message_speed = 2.0;
  float message_dir = (float)GetRandomValue(0, 2 * PI * 10000) / 10000;

  Vector2 message_pos = {(float)SCREEN_WIDTH / 2 - message_size.x / 2,
                         (float)SCREEN_HEIGHT / 2 - message_size.y / 2};
  Vector2 message_vel = {cos(message_dir) * message_speed,
                         -sin(message_dir) * message_speed};

  Rectangle message_rect =
      (Rectangle){message_pos.x, message_pos.y, message_size.x, message_size.y};

  Rectangle collision_rect;

  while (!WindowShouldClose()) {
    BeginDrawing();
    ClearBackground(SKYBLUE);

    message_rect = (Rectangle){message_pos.x, message_pos.y, message_size.x,
                               message_size.y};

    collision_rect = GetCollisionRec(
        (Rectangle){0, 0, SCREEN_WIDTH, SCREEN_HEIGHT}, message_rect);

    if (message_pos.x < 0 || message_pos.x + message_size.x > SCREEN_WIDTH) {
      message_vel.x /= -1;
    };

    if (message_pos.y < 0 || message_pos.y + message_size.y > SCREEN_HEIGHT) {
      message_vel.y /= -1;
    };

    message_pos.x += message_vel.x;
    message_pos.y += message_vel.y;

    DrawTextEx(GetFontDefault(), message, message_pos, FONT_SIZE, FONT_SPACING,
               BLACK);
    EndDrawing();
  }
  CloseWindow();
  return EXIT_SUCCESS;
}
