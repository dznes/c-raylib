#include "raylib.h"
#include "raymath.h"

#define MAX_FRAME_SPEED 15
#define MIN_FRAME_SPEED 1

//------------------------------------------------------------------------------------
// Program main entry point
//------------------------------------------------------------------------------------
int main(void) {
  // Initialization
  //--------------------------------------------------------------------------------------
  const int screenWidth = 800;
  const int screenHeight = 450;

  const int FRAME_COUNT = 8;
  const int FRAME_DIRECTION_COUNT = 5;
  const int FRAME_COLUMN_COUNT = 9;
  int frameRow = 0; // 0 = down, 1 = down-right, 2 = right, 3 = up-right, 4 = up
  const float frameScale = 0.5f; // 1.0 original size, 0.5 half, 2.0 double

  InitWindow(screenWidth, screenHeight, "raylib [core] example - input keys");
  SetTargetFPS(60); // Set our game to run at 60 frames-per-second

  Texture2D frameTexture = LoadTexture("resources/assassin-walk.png");

  Vector2 ballPosition = {(float)screenWidth / 2, (float)screenHeight / 2};

  Vector2 ballVelocity = {0.0f, 0.0f};
  const float ballMaxSpeed = 6.0f;
  const float ballAcceleration = 0.5f;
  const float ballFriction = 0.95f;
  const float ballBounce = 0.8f;

  Rectangle frameRec = {0.0f, 0.0f,
                        (float)frameTexture.width / FRAME_COLUMN_COUNT,
                        (float)frameTexture.height / FRAME_DIRECTION_COUNT};

  const float ballRadius = ((float)frameRec.height / 2) * frameScale;

  int currentFrame = 0;
  int framesCounter = 0;
  int framesSpeed = 11;
  int frameFacing = 1;

  //----------------------------------------------------------------------------------

  // Main game loop
  while (!WindowShouldClose()) // Detect window close button or ESC key
  {
    // Update
    //----------------------------------------------------------------------------------

    framesCounter++;

    if (framesCounter >= (60 / framesSpeed)) {
      framesCounter = 0;
      currentFrame++;

      if (currentFrame >= FRAME_COUNT)
        currentFrame = 0;
    };

    if (IsKeyDown(KEY_RIGHT))
      ballVelocity.x += ballAcceleration;
    if (IsKeyDown(KEY_LEFT))
      ballVelocity.x -= ballAcceleration;
    if (IsKeyDown(KEY_UP))
      ballVelocity.y -= ballAcceleration;
    if (IsKeyDown(KEY_DOWN))
      ballVelocity.y += ballAcceleration;

    //----------------------------------------------------------------------------------

    ballVelocity.x *= ballFriction;
    ballVelocity.y *= ballFriction;

    int inputX = IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT);
    int inputY = IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP);

    if (inputX != 0 || inputY != 0) {
      if (inputY > 0)
        frameRow = (inputX == 0) ? 0 : 1; // down, or down-diagonal
      else if (inputY == 0)
        frameRow = 2; // sideways
      else
        frameRow = (inputX == 0) ? 4 : 3; // up, or up-diagonal

      frameFacing = (inputX < 0) ? -1 : 1; // mirror only when heading left
    }
    frameRec.y = frameRow * frameRec.height;

    // Limit the speed
    float speed = Vector2Length(ballVelocity);
    if (speed > ballMaxSpeed) {
      ballVelocity.x = ballVelocity.x / speed * ballMaxSpeed;
      ballVelocity.y = ballVelocity.y / speed * ballMaxSpeed;
    }

    bool isMoving = speed > 0.3f;

    if (!isMoving)
      currentFrame = 0; // next walk starts from its first frame

    frameRec.x = isMoving ? (1 + currentFrame) * frameRec.width : 0.0f;

    ballPosition.x += ballVelocity.x;
    ballPosition.y += ballVelocity.y;

    // 2. Clamp
    if (ballPosition.x < ballRadius) {
      ballPosition.x = ballRadius;
      ballVelocity.x *= -ballBounce;
    };
    if (ballPosition.x > screenWidth - ballRadius) {
      ballPosition.x = screenWidth - ballRadius;
      ballVelocity.x *= -ballBounce;
    };
    if (ballPosition.y < ballRadius) {
      ballPosition.y = ballRadius;
      ballVelocity.y *= -ballBounce;
    };
    if (ballPosition.y > screenHeight - ballRadius) {
      ballPosition.y = screenHeight - ballRadius;
      ballVelocity.y *= -ballBounce;
    };

    Rectangle destinationFrame = {ballPosition.x, ballPosition.y,
                                  frameRec.width * frameScale,
                                  frameRec.height * frameScale};
    Vector2 frameOrigin = {destinationFrame.width / 2,
                           destinationFrame.height / 2};

    // Draw
    //----------------------------------------------------------------------------------
    BeginDrawing();

    ClearBackground(RAYWHITE);

    DrawText("move the ball with arrow keys", 10, 10, 20, DARKGRAY);

    DrawCircleV(ballPosition, ballRadius, MAROON);

    Rectangle frameSource = frameRec;
    frameSource.width *= frameFacing;
    DrawTexturePro(frameTexture, frameSource, destinationFrame, frameOrigin,
                   0.0f, WHITE);

    EndDrawing();
    //------------------------------------------------------------------------------
  }

  // De-Initialization
  //------------------------------------------------------------------------------------
  UnloadTexture(frameTexture); // Free loaded images
  CloseWindow();               // Close window and OpenGL context
  //-----------------------------------------------------------------------------------

  return 0;
}
