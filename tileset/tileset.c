#include "tileset.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "raymath.h"

//------------------------------------------------------------------------------
// Tile images
//------------------------------------------------------------------------------
static const char *const TILE_IMAGE_PATHS[TILESET_TEXTURE_COUNT] = {
    "resources/tile_1.png", "resources/tile_2.png", "resources/tile_3.png",
    "resources/tile_4.png", "resources/tile_5.png",
};

#define TILE_SCALE 2            // 32x32 images become 64x64 textures
#define SHOW_TILE_OUTLINE false // debug: outline each tile's texture

//------------------------------------------------------------------------------
// Starting values, restored by the R key
//------------------------------------------------------------------------------
#define GRID_SIZE 15
#define AMPLITUDE 32.0f
#define OSCILLATION_SPEED 2.0f
#define OSCILLATION_PATTERN 9
#define DEVIATION 2.0f

//------------------------------------------------------------------------------
// Limits and key steps
//------------------------------------------------------------------------------
#define MAX_AMPLITUDE (AMPLITUDE * 5)
#define MAX_OSCILLATION_SPEED (OSCILLATION_SPEED * 3)
#define MAX_DEVIATION 3.0f

#define AMPLITUDE_STEP 0.5f // per frame while the key is held
#define OSCILLATION_SPEED_STEP 0.5f
#define DEVIATION_STEP 0.4f

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------

// Tile scale that suits a window this wide, used when the window is created
static int InitialTileScale(int windowWidth) {
  return (windowWidth < 600) ? 1 : TILE_SCALE;
}

// Tile scale that suits a window this wide, used when the window is resized
static int ResizedTileScale(int windowWidth) {
  if (500 <= windowWidth && windowWidth < 900)
    return 2;
  if (0 < windowWidth && windowWidth < 500)
    return 1;
  return TILE_SCALE;
}

static void UnloadTextures(Tileset *tileset) {
  for (size_t i = 0; i < TILESET_TEXTURE_COUNT; i++) {
    if (tileset->textures[i].id)
      UnloadTexture(tileset->textures[i]);
    tileset->textures[i] = (Texture2D){0};
  }
}

// (Re)loads every tile texture, enlarged by scale. Stops at the first failure.
static bool LoadTextures(Tileset *tileset, int scale) {
  tileset->tileScale = scale;

  for (size_t i = 0; i < TILESET_TEXTURE_COUNT; i++) {
    if (tileset->textures[i].id)
      UnloadTexture(tileset->textures[i]);

    // Nearest neighbour keeps the pixel art sharp
    Image image = LoadImage(TILE_IMAGE_PATHS[i]);
    ImageResizeNN(&image, image.width * scale, image.height * scale);
    tileset->textures[i] = LoadTextureFromImage(image);
    UnloadImage(image);

    if (!tileset->textures[i].id)
      return false;
  }
  return true;
}

// Normally distributed random number (Box-Muller transform)
static float RandomNormal(float mean, float deviation) {
  // u1 is in (0, 1], which avoids log(0)
  float u1 = (float)(((double)rand() + 1.0) / ((double)RAND_MAX + 1.0));
  float u2 = (float)((double)rand() / ((double)RAND_MAX + 1.0));

  return mean + deviation * sqrtf(-2.0f * logf(u1)) * cosf(2.0f * PI * u2);
}

// Gives every tile of the grid a random texture, favoring the middle ones
static void ArrangeRandomTiles(Tileset *tileset) {
  size_t tileCount = (size_t)tileset->gridSize * (size_t)tileset->gridSize;
  float mean = floorf((float)TILESET_TEXTURE_COUNT / 2.0f);

  for (size_t i = 0; i < tileCount; i++) {
    float textureIndex;
    do {
      textureIndex = RandomNormal(mean, tileset->deviation);
    } while (textureIndex < 0.0f ||
             textureIndex > (float)(TILESET_TEXTURE_COUNT - 1));

    tileset->tileMap[i] = (int)roundf(textureIndex);
  }
}

static void ResetSettings(Tileset *tileset) {
  tileset->gridSize = GRID_SIZE;
  tileset->amplitude = AMPLITUDE;
  tileset->oscillationSpeed = OSCILLATION_SPEED;
  tileset->deviation = DEVIATION;
}

// How far above its resting place a tile is drawn right now
static float Altitude(const Tileset *tileset, int rowIndex, int colIndex,
                      Vector2 center) {
  float maxAltitude = tileset->amplitude;
  float t = (float)GetTime() * tileset->oscillationSpeed;
  float x = (float)rowIndex;
  float y = (float)colIndex;

  // Origin of the radial patterns
  float dx = x - center.x * 0.5f;
  float dy = y - center.y * 0.5f;
  float r = sqrtf(dx * dx + dy * dy);
  float theta = atan2f(dy, dx);

  switch (tileset->oscillationPattern) {
  case 1: // wave along rows
    return sinf(x + t) * maxAltitude;

  case 2: // wave along columns
    return sinf(y + t) * maxAltitude;

  case 3: // grid interference
    return sinf(x + t) * sinf(y + t) * maxAltitude;

  case 4: // standing radial wave
    return sinf(t) * cosf(r) * maxAltitude;

  case 5: // traveling radial ripple
    return sinf(t - r) * maxAltitude;

  case 6: // checkerboard pulse
    return (((rowIndex + colIndex) & 1) ? 1.0f : -1.0f) * sinf(t) *
           maxAltitude;

  case 7: // diagonal plane wave
    return sinf(x + y - t) * maxAltitude;

  case 8: // spiral wave
    return sinf(theta + t - r * 0.5f) * maxAltitude;

  case 9: // row/column phase offset
    return (sinf(t + x * 0.5f) + sinf(t + y * 0.5f)) * 0.5f * maxAltitude;

  default:
    return 0.0f;
  }
}

// Grid coordinates to isometric screen coordinates:
//   [x']   [1.0 -1.0] [x]
//   [y'] = [0.5  0.5] [y]
static Vector2 ToIsometric(Vector2 v) {
  return (Vector2){1.0f * v.x - 1.0f * v.y, 0.5f * v.x + 0.5f * v.y};
}

// Screen position of a point of the floor of a grid centered on center.
// Whole coordinates are tile corners: (col, row) is the top corner of that
// tile's top face.
static Vector2 GridToScreen(const Tileset *tileset, Vector2 center, float col,
                            float row) {
  const Texture2D *texture = &tileset->textures[0]; // all tiles share one size
  Vector2 position = ToIsometric(
      (Vector2){col * (float)texture->width, row * (float)texture->height});

  return (Vector2){
      center.x + position.x / 2.0f,
      center.y + position.y / 2.0f -
          (float)(texture->height * tileset->gridSize) / 4.0f,
  };
}

// GridToScreen, backwards. False if the textures give the tiles no size.
static bool ScreenToGrid(const Tileset *tileset, Vector2 center,
                         Vector2 position, float *col, float *row) {
  const Texture2D *texture = &tileset->textures[0]; // all tiles share one size
  if (texture->width <= 0 || texture->height <= 0)
    return false;

  float dx = position.x - center.x;
  float dy = position.y - center.y +
             (float)(texture->height * tileset->gridSize) / 4.0f;

  *col = (2.0f * dy + dx) / (float)texture->width;
  *row = (2.0f * dy - dx) / (float)texture->height;
  return true;
}

static void DrawTile(const Texture2D *texture, int colIndex, int rowIndex,
                     Vector2 center, int gridSize, float altitude,
                     Color tint) {
  Vector2 position = ToIsometric((Vector2){(float)(colIndex * texture->width),
                                           (float)(rowIndex * texture->height)});
  position.x = center.x + (position.x / 2.0f) - (float)(texture->width / 2);
  position.y =
      center.y + (position.y / 2.0f) - (float)(texture->height * gridSize / 4);

  position.y -= altitude; // makes the tile appear elevated

  if (SHOW_TILE_OUTLINE)
    DrawRectangleLines((int)position.x, (int)position.y, texture->width,
                       texture->height, RED);

  DrawTexture(*texture, (int)position.x, (int)position.y, tint);
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------

Tileset TilesetCreate(void) {
  Tileset tileset = {0};

  tileset.loaded =
      LoadTextures(&tileset, InitialTileScale(GetScreenWidth()));

  ResetSettings(&tileset);
  tileset.oscillationPattern = OSCILLATION_PATTERN;
  ArrangeRandomTiles(&tileset);

  return tileset;
}

void TilesetUpdate(Tileset *tileset) {
  // The tiles shrink with the window
  if (IsWindowResized()) {
    int windowWidth = GetScreenWidth();
    printf("%d\n", windowWidth);

    tileset->loaded = LoadTextures(tileset, ResizedTileScale(windowWidth));
    if (tileset->loaded)
      printf("Loaded texture successfully\n");
    else
      printf("Texture loading failed\n");
  }

  // Amplitude
  if (IsKeyDown(KEY_U))
    tileset->amplitude += AMPLITUDE_STEP;
  if (IsKeyDown(KEY_J))
    tileset->amplitude -= AMPLITUDE_STEP;

  // Oscillation speed
  if (IsKeyPressed(KEY_I))
    tileset->oscillationSpeed += OSCILLATION_SPEED_STEP;
  if (IsKeyPressed(KEY_K))
    tileset->oscillationSpeed -= OSCILLATION_SPEED_STEP;

  // Grid size (clamped before rearranging, so the map always matches the grid)
  if (IsKeyPressed(KEY_O)) {
    if (tileset->gridSize < TILESET_MAX_GRID_SIZE)
      tileset->gridSize += 1;
    ArrangeRandomTiles(tileset);
  }
  if (IsKeyPressed(KEY_L)) {
    if (tileset->gridSize > 1)
      tileset->gridSize -= 1;
    ArrangeRandomTiles(tileset);
  }

  // Standard deviation
  if (IsKeyPressed(KEY_Y)) {
    tileset->deviation =
        Clamp(tileset->deviation + DEVIATION_STEP, 0.0f, MAX_DEVIATION);
    ArrangeRandomTiles(tileset);
  }
  if (IsKeyPressed(KEY_H)) {
    tileset->deviation =
        Clamp(tileset->deviation - DEVIATION_STEP, 0.0f, MAX_DEVIATION);
    ArrangeRandomTiles(tileset);
  }

  // Oscillation pattern: keys 1 to 9 (raylib key codes are consecutive)
  for (int key = KEY_ONE; key <= KEY_NINE; key++) {
    if (IsKeyPressed(key))
      tileset->oscillationPattern = key - KEY_ONE + 1;
  }

  // Back to the starting values (the pattern is kept)
  if (IsKeyPressed(KEY_R)) {
    ResetSettings(tileset);
    ArrangeRandomTiles(tileset);
  }

  tileset->amplitude = Clamp(tileset->amplitude, 0.0f, MAX_AMPLITUDE);
  tileset->oscillationSpeed =
      Clamp(tileset->oscillationSpeed, 0.0f, MAX_OSCILLATION_SPEED);
}

typedef enum {
  LAYER_ALL = 0,
  LAYER_BEHIND,  // not nearer to the viewer than the thing standing on the grid
  LAYER_IN_FRONT // nearer to the viewer
} TileLayer;

// Draws the tiles of one layer. frontCol and frontRow are the front borders of
// the thing standing on the grid: tiles starting at or past either are nearer.
static void DrawTiles(const Tileset *tileset, Vector2 center, Color tint,
                      TileLayer layer, float frontCol, float frontRow) {
  int gridSize = tileset->gridSize;

  for (int rowIndex = 0; rowIndex < gridSize; rowIndex++) {
    for (int colIndex = 0; colIndex < gridSize; colIndex++) {
      bool isInFront =
          ((float)colIndex >= frontCol || (float)rowIndex >= frontRow);
      if ((layer == LAYER_BEHIND && isInFront) ||
          (layer == LAYER_IN_FRONT && !isInFront))
        continue;

      int textureIndex = tileset->tileMap[(rowIndex * gridSize) + colIndex];
      float altitude = Altitude(tileset, rowIndex, colIndex, center);

      DrawTile(&tileset->textures[textureIndex], colIndex, rowIndex, center,
               gridSize, altitude, tint);
    }
  }
}

// Draws one of the two layers around something one tile wide at position
static void DrawLayer(const Tileset *tileset, Vector2 center, Color tint,
                      TileLayer layer, Vector2 position) {
  float col, row;

  // Without a place on the grid nothing is in front: Behind draws every tile
  if (!ScreenToGrid(tileset, center, position, &col, &row)) {
    if (layer == LAYER_BEHIND)
      DrawTiles(tileset, center, tint, LAYER_ALL, 0.0f, 0.0f);
    return;
  }

  // Half a tile from its middle to its front borders
  DrawTiles(tileset, center, tint, layer, col + 0.5f, row + 0.5f);
}

void TilesetDraw(const Tileset *tileset, Vector2 center, Color tint) {
  DrawTiles(tileset, center, tint, LAYER_ALL, 0.0f, 0.0f);
}

void TilesetDrawBehind(const Tileset *tileset, Vector2 center, Color tint,
                       Vector2 position) {
  DrawLayer(tileset, center, tint, LAYER_BEHIND, position);
}

void TilesetDrawInFront(const Tileset *tileset, Vector2 center, Color tint,
                        Vector2 position) {
  DrawLayer(tileset, center, tint, LAYER_IN_FRONT, position);
}

Vector2 TilesetTileSize(const Tileset *tileset) {
  const Texture2D *texture = &tileset->textures[0]; // all tiles share one size

  // The top face is the upper half of the image, the sides hang below it
  return (Vector2){(float)texture->width, (float)texture->height / 2.0f};
}

void TilesetGetCorners(const Tileset *tileset, Vector2 center,
                       Vector2 corners[TILESET_CORNER_COUNT]) {
  float size = (float)tileset->gridSize;

  corners[0] = GridToScreen(tileset, center, 0.0f, 0.0f); // top
  corners[1] = GridToScreen(tileset, center, size, 0.0f); // right
  corners[2] = GridToScreen(tileset, center, size, size); // bottom
  corners[3] = GridToScreen(tileset, center, 0.0f, size); // left
}

float TilesetAltitudeAt(const Tileset *tileset, Vector2 center,
                        Vector2 position) {
  float col, row;
  if (!ScreenToGrid(tileset, center, position, &col, &row))
    return 0.0f;

  float lastIndex = (float)(tileset->gridSize - 1);
  int colIndex = (int)Clamp(floorf(col), 0.0f, lastIndex);
  int rowIndex = (int)Clamp(floorf(row), 0.0f, lastIndex);

  return Altitude(tileset, rowIndex, colIndex, center);
}

void TilesetDrawInfo(const Tileset *tileset, Color color) {
  // Top left: current settings
  int lineHeight = 20;
  int margin = 5;
  DrawText(TextFormat("Grid: %dx%d", tileset->gridSize, tileset->gridSize), 5,
           margin + (lineHeight * 0), 20, color);
  DrawText(TextFormat("Oscillation Speed: %.1f", tileset->oscillationSpeed), 5,
           margin + (lineHeight * 1), 20, color);
  DrawText(TextFormat("Amplitude: %.1f", tileset->amplitude), 5,
           margin + (lineHeight * 2), 20, color);
  DrawText(TextFormat("Standard Deviation: %.1f", tileset->deviation), 5,
           margin + (lineHeight * 3), 20, color);

  // Bottom left: key help
  int bottom = GetScreenHeight();
  lineHeight = 15;
  margin = 15;
  DrawText("( O/L ) for Grid Size", 5, bottom - (5 * lineHeight + margin), 10,
           color);
  DrawText("( I/K ) for Oscillation speed", 5,
           bottom - (4 * lineHeight + margin), 10, color);
  DrawText("( U/J ) for Amplitude", 5, bottom - (3 * lineHeight + margin), 10,
           color);
  DrawText("( Y/H ) for Std Dev", 5, bottom - (2 * lineHeight + margin), 10,
           color);
  DrawText("( 1, 2, ..., 9 ) for Options", 5,
           bottom - (1 * lineHeight + margin), 10, color);
  DrawText("( R ) to Reset", 5, bottom - (0 * lineHeight + margin), 10, color);
}

void TilesetUnload(Tileset *tileset) {
  UnloadTextures(tileset);
  tileset->loaded = false;
}
