#include "raylib.h"
#include "raymath.h"

//------------------------------------------------------------------------------
// Window
//------------------------------------------------------------------------------
#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 450
#define TARGET_FPS 60

//------------------------------------------------------------------------------
// Sprite sheet: one row per direction, one column per animation frame
//------------------------------------------------------------------------------
#define SPRITE_SHEET_PATH "resources/assassin-walk.png"
#define SPRITE_SCALE 0.5f // 1.0 = original size

#define IDLE_FRAME_COUNT 1
#define WALK_FRAME_COUNT 8
#define HURT_FRAME_COUNT 3
#define ATTACK_FRAME_COUNT 8

// Animations sit side by side in the sheet, in this order
#define IDLE_FIRST_COLUMN 0
#define WALK_FIRST_COLUMN (IDLE_FIRST_COLUMN + IDLE_FRAME_COUNT)
#define HURT_FIRST_COLUMN (WALK_FIRST_COLUMN + WALK_FRAME_COUNT)
#define ATTACK_FIRST_COLUMN (HURT_FIRST_COLUMN + HURT_FRAME_COUNT)
#define SHEET_COLUMN_COUNT (ATTACK_FIRST_COLUMN + ATTACK_FRAME_COUNT)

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
// Animation timing, in game frames (60 per second)
//------------------------------------------------------------------------------
#define WALK_TICKS_PER_FRAME 5
#define HURT_DURATION 24
#define ATTACK_DURATION 32

//------------------------------------------------------------------------------
// Movement
//------------------------------------------------------------------------------
#define PLAYER_ACCELERATION 0.5f
#define PLAYER_MAX_SPEED 6.0f
#define PLAYER_FRICTION 0.95f // velocity kept each frame
#define PLAYER_BOUNCE 0.8f    // velocity kept after hitting a border
#define MOVING_MIN_SPEED 0.3f // below this the player stands idle
#define HURT_MIN_IMPACT 2.0f  // slower border hits don't hurt

// Row of the sheet that matches the pressed direction keys
static SheetRow DirectionRow(int inputX, int inputY) {
  bool isDiagonal = (inputX != 0);

  if (inputY > 0)
    return isDiagonal ? ROW_DOWN_SIDE : ROW_DOWN;
  if (inputY < 0)
    return isDiagonal ? ROW_UP_SIDE : ROW_UP;
  return ROW_SIDE;
}

// Frame to show for an animation that counts down from duration to 0
static int CountdownFrame(int ticksLeft, int duration, int frameCount) {
  int ticksElapsed = duration - ticksLeft;
  return ticksElapsed * frameCount / duration;
}

// Keeps the player inside the screen, bouncing off the borders.
// Returns the speed of the hit, or 0 if no border was touched.
static float BounceOffBorders(Vector2 *position, Vector2 *velocity,
                              float radius) {
  float impact = 0.0f;

  if (position->x < radius) {
    position->x = radius;
    impact = fabsf(velocity->x);
    velocity->x *= -PLAYER_BOUNCE;
  }
  if (position->x > SCREEN_WIDTH - radius) {
    position->x = SCREEN_WIDTH - radius;
    impact = fabsf(velocity->x);
    velocity->x *= -PLAYER_BOUNCE;
  }
  if (position->y < radius) {
    position->y = radius;
    impact = fabsf(velocity->y);
    velocity->y *= -PLAYER_BOUNCE;
  }
  if (position->y > SCREEN_HEIGHT - radius) {
    position->y = SCREEN_HEIGHT - radius;
    impact = fabsf(velocity->y);
    velocity->y *= -PLAYER_BOUNCE;
  }

  return impact;
}

int main(void) {
  // Initialization
  //----------------------------------------------------------------------------
  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "raylib - assassin");
  SetTargetFPS(TARGET_FPS);

  Texture2D spriteSheet = LoadTexture(SPRITE_SHEET_PATH);

  const float frameWidth = (float)spriteSheet.width / SHEET_COLUMN_COUNT;
  const float frameHeight = (float)spriteSheet.height / SHEET_ROW_COUNT;
  const float playerRadius = frameHeight / 2 * SPRITE_SCALE;

  Vector2 playerPosition = {SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f};
  Vector2 playerVelocity = {0.0f, 0.0f};

  SheetRow facingRow = ROW_DOWN;
  int facingSide = 1; // 1 = as drawn in the sheet, -1 = mirrored (left)

  int walkFrame = 0;
  int walkTicks = 0;
  int hurtTicksLeft = 0;   // > 0 while the hurt animation plays
  int attackTicksLeft = 0; // > 0 while the attack animation plays

  // Main game loop
  while (!WindowShouldClose()) {
    // Input
    //--------------------------------------------------------------------------
    int inputX = IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT);
    int inputY = IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP);
    bool hasDirectionInput = (inputX != 0 || inputY != 0);

    bool isHurt = hurtTicksLeft > 0;
    bool isAttacking = attackTicksLeft > 0;

    // No steering while hurt or attacking
    if (!isHurt && !isAttacking) {
      playerVelocity.x += inputX * PLAYER_ACCELERATION;
      playerVelocity.y += inputY * PLAYER_ACCELERATION;
    }

    if (IsKeyPressed(KEY_SPACE) && !isHurt && !isAttacking) {
      attackTicksLeft = ATTACK_DURATION;
      isAttacking = true;
    }

    // Facing is locked during an attack
    if (hasDirectionInput && !isAttacking) {
      facingRow = DirectionRow(inputX, inputY);
      facingSide = (inputX < 0) ? -1 : 1;
    }

    // Movement
    //--------------------------------------------------------------------------
    playerVelocity = Vector2Scale(playerVelocity, PLAYER_FRICTION);

    float speed = Vector2Length(playerVelocity);
    if (speed > PLAYER_MAX_SPEED)
      playerVelocity = Vector2Scale(playerVelocity, PLAYER_MAX_SPEED / speed);

    bool isMoving = speed > MOVING_MIN_SPEED;

    playerPosition = Vector2Add(playerPosition, playerVelocity);

    float borderImpact =
        BounceOffBorders(&playerPosition, &playerVelocity, playerRadius);

    // A hard border hit hurts and cancels the attack
    if (borderImpact > HURT_MIN_IMPACT && hurtTicksLeft == 0) {
      hurtTicksLeft = HURT_DURATION;
      attackTicksLeft = 0;
    }

    // Animation: hurt overrides attack, attack overrides walk and idle
    //--------------------------------------------------------------------------
    walkTicks++;
    if (walkTicks >= WALK_TICKS_PER_FRAME) {
      walkTicks = 0;
      walkFrame = (walkFrame + 1) % WALK_FRAME_COUNT;
    }
    if (!isMoving)
      walkFrame = 0; // next walk starts from its first frame

    int sheetColumn;
    if (hurtTicksLeft > 0) {
      sheetColumn =
          HURT_FIRST_COLUMN +
          CountdownFrame(hurtTicksLeft, HURT_DURATION, HURT_FRAME_COUNT);
    } else if (attackTicksLeft > 0) {
      sheetColumn =
          ATTACK_FIRST_COLUMN +
          CountdownFrame(attackTicksLeft, ATTACK_DURATION, ATTACK_FRAME_COUNT);
    } else if (isMoving) {
      sheetColumn = WALK_FIRST_COLUMN + walkFrame;
    } else {
      sheetColumn = IDLE_FIRST_COLUMN;
    }

    if (hurtTicksLeft > 0)
      hurtTicksLeft--;
    if (attackTicksLeft > 0)
      attackTicksLeft--;

    // Draw
    //--------------------------------------------------------------------------
    // A negative source width mirrors the frame
    Rectangle sourceFrame = {sheetColumn * frameWidth, facingRow * frameHeight,
                             frameWidth * facingSide, frameHeight};

    // The origin at the frame's middle centers the sprite on the player
    Rectangle destinationFrame = {playerPosition.x, playerPosition.y,
                                  frameWidth * SPRITE_SCALE,
                                  frameHeight * SPRITE_SCALE};
    Vector2 frameOrigin = {destinationFrame.width / 2,
                           destinationFrame.height / 2};

    BeginDrawing();

    ClearBackground(RAYWHITE);

    DrawText("arrow keys to move, space to attack", 10, 10, 20, DARKGRAY);

    DrawCircleV(playerPosition, playerRadius, MAROON);
    DrawTexturePro(spriteSheet, sourceFrame, destinationFrame, frameOrigin,
                   0.0f, WHITE);

    EndDrawing();
  }

  // De-Initialization
  //----------------------------------------------------------------------------
  UnloadTexture(spriteSheet);
  CloseWindow();

  return 0;
}

