#include "tileset.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "raymath.h"

//------------------------------------------------------------------------------
// Tile images
//------------------------------------------------------------------------------
// The images are resources/tile_000.png, tile_001.png and so on: each is
// named here by its number.
#define TILE_IMAGE_PATH_FORMAT "resources/tile_%03d.png"

// Ground tiles, ordered from bare to overgrown. The random choice favors the
// middle of the list, the grass, and gets rarer towards both ends.
static const int GROUND_IMAGES[TILESET_TEXTURE_COUNT] = {
    63, 61,                         // stone
    3,  18, 21,                     // dark earth
    11, 14, 25,                     // rough earth
    0,  4,  9,                      // earth
    19, 20, 26,                     // earth with sprouts
    40, 24, 22, 23, 37, 38, 39,     // grass
    27, 28,                         // thick grass
    29, 30, 31, 32, 33, 34, 35, 36, // plants
};

// Grounds from this place of the list on are covered in plants: nothing lies
// on them
#define FIRST_OVERGROWN_GROUND 23

// Things lying on tiles
static const int PROP_IMAGES[TILESET_PROP_COUNT] = {
    41, 42, 44, 46, 47,             // flowers
    43, 45,                         // weeds
    48, 49, 50, 51, 52,             // logs
    53, 54, 55, 56, 57, 58, 59, 60, // earth rocks
    62, 64, 65, 67, 68,             // stones
};

// One tile in this many has something lying on it
#define TILES_PER_PROP 12

#define TILE_SCALE 2            // 32x32 images become 64x64 textures
#define SHOW_TILE_OUTLINE false // debug: outline each tile's texture

// The side of a block of ground is 1 / this much of the image's height, and
// so is the room left above the block in its image
#define TILE_SIDE_HEIGHT_SHARE 4

//------------------------------------------------------------------------------
// Starting values, restored by the R key
//------------------------------------------------------------------------------
#define GRID_SIZE 15
#define AMPLITUDE 32.0f
#define OSCILLATION_SPEED 2.0f
#define OSCILLATION_PATTERN 9
#define DEVIATION 1.0f

// A deviation of this much spreads the choice of ground over the whole list
#define DEVIATION_LIST_SHARE 4.0f

//------------------------------------------------------------------------------
// Limits and key steps
//------------------------------------------------------------------------------
#define MAX_AMPLITUDE (AMPLITUDE * 5)
#define MAX_OSCILLATION_SPEED (OSCILLATION_SPEED * 3)
#define MAX_DEVIATION 3.0f

#define AMPLITUDE_STEP 0.5f // per frame while the key is held

//------------------------------------------------------------------------------
// Light
//------------------------------------------------------------------------------
// For the light, heights count this many times more than they are drawn, so
// that gentle waves still show slopes and shadows
#define LIGHT_HEIGHT_SCALE 1.5f
#define SHADOW_STEPS 8         // tiles searched towards the light
#define SHADOW_SOFTNESS 6.0f   // pixels above the light ray for a full shadow
#define NO_TORCH_DISTANCE 1.0e9f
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

static void UnloadTextureList(Texture2D *textures, size_t count) {
  for (size_t i = 0; i < count; i++) {
    if (textures[i].id)
      UnloadTexture(textures[i]);
    textures[i] = (Texture2D){0};
  }
}

static void UnloadTextures(Tileset *tileset) {
  UnloadTextureList(tileset->textures, TILESET_TEXTURE_COUNT);
  UnloadTextureList(tileset->propTextures, TILESET_PROP_COUNT);
}

// (Re)loads the textures of a list of images, enlarged by scale.
// If surfaceRises isn't NULL, it gets how far each picture reaches above a
// block's top face. Stops at the first failure.
static bool LoadTextureList(Texture2D *textures, const int *imageNumbers,
                            size_t count, int scale, int *surfaceRises) {
  for (size_t i = 0; i < count; i++) {
    if (textures[i].id)
      UnloadTexture(textures[i]);

    // Nearest neighbour keeps the pixel art sharp
    Image image = LoadImage(TextFormat(TILE_IMAGE_PATH_FORMAT, imageNumbers[i]));
    ImageResizeNN(&image, image.width * scale, image.height * scale);
    textures[i] = LoadTextureFromImage(image);

    // A bare block begins one side height down its image; what is drawn
    // above that grows on it
    if (surfaceRises != NULL) {
      int pictureTop = (int)GetImageAlphaBorder(image, 0.0f).y;
      int blockTop = image.height / TILE_SIDE_HEIGHT_SHARE;
      surfaceRises[i] = (pictureTop < blockTop) ? blockTop - pictureTop : 0;
    }
    UnloadImage(image);

    if (!textures[i].id)
      return false;
  }
  return true;
}

// (Re)loads every tile and prop texture, enlarged by scale.
static bool LoadTextures(Tileset *tileset, int scale) {
  tileset->tileScale = scale;

  return LoadTextureList(tileset->textures, GROUND_IMAGES,
                         TILESET_TEXTURE_COUNT, scale,
                         tileset->surfaceRises) &&
         LoadTextureList(tileset->propTextures, PROP_IMAGES,
                         TILESET_PROP_COUNT, scale, NULL);
}

// Normally distributed random number (Box-Muller transform)
static float RandomNormal(float mean, float deviation) {
  // u1 is in (0, 1], which avoids log(0)
  float u1 = (float)(((double)rand() + 1.0) / ((double)RAND_MAX + 1.0));
  float u2 = (float)((double)rand() / ((double)RAND_MAX + 1.0));

  return mean + deviation * sqrtf(-2.0f * logf(u1)) * cosf(2.0f * PI * u2);
}

// Gives every tile of the grid a random ground, favoring the middle of the
// list, and lays a random prop on a few of them
static void ArrangeRandomTiles(Tileset *tileset) {
  size_t tileCount = (size_t)tileset->gridSize * (size_t)tileset->gridSize;
  float lastTexture = (float)(TILESET_TEXTURE_COUNT - 1);
  float mean = floorf((float)TILESET_TEXTURE_COUNT / 2.0f);

  // The deviation setting is a share of the list, so that it means the same
  // however many grounds there are
  float spread = tileset->deviation * lastTexture / DEVIATION_LIST_SHARE;

  for (size_t i = 0; i < tileCount; i++) {
    float textureIndex;
    do {
      textureIndex = RandomNormal(mean, spread);
    } while (textureIndex < 0.0f || textureIndex > lastTexture);

    tileset->tileMap[i] = (int)roundf(textureIndex);

    bool hasProp = (tileset->tileMap[i] < FIRST_OVERGROWN_GROUND &&
                    rand() % TILES_PER_PROP == 0);
    tileset->propMap[i] = hasProp ? rand() % TILESET_PROP_COUNT : -1;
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

// Column and row of the tile under a screen position, for a grid centered on
// center. Positions outside the grid get the nearest tile. False if the
// textures give the tiles no size.
static bool NearestTile(const Tileset *tileset, Vector2 center,
                        Vector2 position, int *colIndex, int *rowIndex) {
  float col, row;
  if (!ScreenToGrid(tileset, center, position, &col, &row))
    return false;

  float lastIndex = (float)(tileset->gridSize - 1);
  *colIndex = (int)Clamp(floorf(col), 0.0f, lastIndex);
  *rowIndex = (int)Clamp(floorf(row), 0.0f, lastIndex);
  return true;
}

// Altitude of a tile from the altitudes worked out for this frame. Just
// outside the grid there is no tile, but the waves go on: their height there
// gives the border tiles a slope.
static float AltitudeNear(const Tileset *tileset, const float *altitudes,
                          int rowIndex, int colIndex, Vector2 center) {
  int gridSize = tileset->gridSize;

  if (rowIndex >= 0 && rowIndex < gridSize && colIndex >= 0 &&
      colIndex < gridSize)
    return altitudes[(rowIndex * gridSize) + colIndex];

  return Altitude(tileset, rowIndex, colIndex, center);
}

// How much of the sun or moon reaches a tile: 1, or less if a higher tile
// stands between it and the light. stepTowardsLight is one tile long;
// riseStep is how much the light ray climbs over that distance.
static float DirectLight(const Tileset *tileset, const float *altitudes,
                         int rowIndex, int colIndex, Vector2 stepTowardsLight,
                         float riseStep) {
  int gridSize = tileset->gridSize;
  float tileAltitude = altitudes[(rowIndex * gridSize) + colIndex];
  float directLight = 1.0f;

  // Walk from the middle of the tile towards the light, one tile at a time
  for (int step = 1; step <= SHADOW_STEPS; step++) {
    int col = (int)floorf((float)colIndex + 0.5f + stepTowardsLight.x * step);
    int row = (int)floorf((float)rowIndex + 0.5f + stepTowardsLight.y * step);

    if (col < 0 || col >= gridSize || row < 0 || row >= gridSize)
      break; // nothing past the edge of the grid to cast a shadow

    // A tile reaching above the ray blocks it, fully if it reaches far above
    float rayAltitude = tileAltitude + riseStep * (float)step;
    float above = altitudes[(row * gridSize) + col] - rayAltitude;
    float blocked = Clamp(above / SHADOW_SOFTNESS, 0.0f, 1.0f);

    directLight = fminf(directLight, 1.0f - blocked);
  }

  return directLight;
}

// prop is what lies on the tile, or NULL for nothing. A mark is drawn
// surfaceRise pixels above the block's top face: on what grows there.
static void DrawTile(const Texture2D *texture, const Texture2D *prop,
                     int colIndex, int rowIndex, Vector2 center, int gridSize,
                     float altitude, int surfaceRise, Color tint,
                     Color mark) {
  Vector2 position = ToIsometric((Vector2){(float)(colIndex * texture->width),
                                           (float)(rowIndex * texture->height)});
  position.x = center.x + (position.x / 2.0f) - (float)(texture->width / 2);
  position.y =
      center.y + (position.y / 2.0f) - (float)(texture->height * gridSize / 4);

  position.y -= altitude; // makes the tile appear elevated

  // position is where the top face begins. In the image the block leaves
  // room above itself, as much as its side is high, for what grows on it.
  int sideHeight = texture->height / TILE_SIDE_HEIGHT_SHARE;
  int imageX = (int)position.x;
  int imageY = (int)position.y - sideHeight;

  if (SHOW_TILE_OUTLINE)
    DrawRectangleLines(imageX, imageY, texture->width, texture->height, RED);

  DrawTexture(*texture, imageX, imageY, tint);

  // A mark: the top face, a diamond half as high as the image, as two
  // triangles
  if (mark.a > 0) {
    float x = floorf(position.x);
    float y = floorf(position.y) - (float)surfaceRise;
    float width = (float)texture->width;
    float faceHeight = (float)texture->height / 2.0f;

    Vector2 top = {x + width / 2.0f, y};
    Vector2 right = {x + width, y + faceHeight / 2.0f};
    Vector2 bottom = {x + width / 2.0f, y + faceHeight};
    Vector2 left = {x, y + faceHeight / 2.0f};

    DrawTriangle(top, left, bottom, mark);
    DrawTriangle(top, bottom, right, mark);
  }

  // The prop's picture stands on the bottom of its image: raised by the
  // height of a tile's side again, it stands on the top face
  if (prop != NULL)
    DrawTexture(*prop, imageX, imageY - sideHeight, tint);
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

  // Full brightness until TilesetLight says otherwise
  size_t maxTileCount = sizeof tileset.tileLights / sizeof tileset.tileLights[0];
  for (size_t i = 0; i < maxTileCount; i++)
    tileset.tileLights[i] = WHITE;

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

void TilesetLight(Tileset *tileset, Vector2 center, const Lighting *lighting,
                  Vector2 torchPosition) {
  int gridSize = tileset->gridSize;
  int tileCount = gridSize * gridSize;

  // The length of a tile's side, the unit that turns heights in pixels into
  // slopes. The top face is a square seen from a corner: its width on screen
  // is the square's diagonal.
  float tileSide = (float)tileset->textures[0].width / sqrtf(2.0f);

  if (!lighting->enabled || tileSide <= 0.0f) {
    for (int i = 0; i < tileCount; i++)
      tileset->tileLights[i] = WHITE;
    return;
  }

  // Every tile's altitude is needed several times: work them out once
  float altitudes[TILESET_MAX_GRID_SIZE * TILESET_MAX_GRID_SIZE];
  for (int rowIndex = 0; rowIndex < gridSize; rowIndex++) {
    for (int colIndex = 0; colIndex < gridSize; colIndex++)
      altitudes[(rowIndex * gridSize) + colIndex] =
          Altitude(tileset, rowIndex, colIndex, center);
  }

  // The light's direction, split into its part along the ground (made one
  // tile long) and how much a ray climbs over that tile, in drawn pixels
  Vector3 lightDirection = lighting->lightDirection;
  Vector2 stepTowardsLight = {lightDirection.x, lightDirection.y};
  float flatLength = Vector2Length(stepTowardsLight);
  bool castsShadows = (flatLength > 0.001f);
  float riseStep = 0.0f;
  if (castsShadows) {
    stepTowardsLight = Vector2Scale(stepTowardsLight, 1.0f / flatLength);
    riseStep = (lightDirection.z / flatLength) * tileSide / LIGHT_HEIGHT_SCALE;
  }

  float torchCol, torchRow;
  bool hasTorch =
      ScreenToGrid(tileset, center, torchPosition, &torchCol, &torchRow);

  float slopeScale = LIGHT_HEIGHT_SCALE / tileSide;

  for (int rowIndex = 0; rowIndex < gridSize; rowIndex++) {
    for (int colIndex = 0; colIndex < gridSize; colIndex++) {
      // Slope: how much the ground climbs per tile along the columns and the
      // rows, from the neighbours on both sides
      float colSlope =
          (AltitudeNear(tileset, altitudes, rowIndex, colIndex + 1, center) -
           AltitudeNear(tileset, altitudes, rowIndex, colIndex - 1, center)) /
          2.0f * slopeScale;
      float rowSlope =
          (AltitudeNear(tileset, altitudes, rowIndex + 1, colIndex, center) -
           AltitudeNear(tileset, altitudes, rowIndex - 1, colIndex, center)) /
          2.0f * slopeScale;

      // The normal leans away from the uphill side; flat ground gives
      // straight up
      Vector3 normal =
          Vector3Normalize((Vector3){-colSlope, -rowSlope, 1.0f});

      float directLight = 1.0f;
      if (castsShadows)
        directLight = DirectLight(tileset, altitudes, rowIndex, colIndex,
                                  stepTowardsLight, riseStep);

      float torchDistance = NO_TORCH_DISTANCE;
      if (hasTorch)
        torchDistance =
            Vector2Distance((Vector2){(float)colIndex + 0.5f,
                                      (float)rowIndex + 0.5f},
                            (Vector2){torchCol, torchRow});

      tileset->tileLights[(rowIndex * gridSize) + colIndex] =
          LightingShade(lighting, normal, directLight, torchDistance);
    }
  }
}

Color TilesetLightAt(const Tileset *tileset, Vector2 center, Vector2 position) {
  int colIndex, rowIndex;
  if (!NearestTile(tileset, center, position, &colIndex, &rowIndex))
    return WHITE;

  return tileset->tileLights[(rowIndex * tileset->gridSize) + colIndex];
}

Vector2 TilesetGroundOffset(const Tileset *tileset, Vector2 tiles) {
  const Texture2D *texture = &tileset->textures[0]; // all tiles share one size

  // GridToScreen without the centering: a movement has no starting point
  Vector2 offset = ToIsometric((Vector2){tiles.x * (float)texture->width,
                                         tiles.y * (float)texture->height});
  return Vector2Scale(offset, 0.5f);
}

int TilesetTileCount(const Tileset *tileset) {
  return tileset->gridSize * tileset->gridSize;
}

int TilesetDrawOrder(const Tileset *tileset, Vector2 center,
                     Vector2 position) {
  float col, row;
  if (!ScreenToGrid(tileset, center, position, &col, &row))
    return TilesetTileCount(tileset);

  // Half a tile from its middle to its front borders. The last tile that
  // doesn't start past either border is the last one drawn before it; the
  // tiles after that one are nearer to the viewer.
  int lastIndex = tileset->gridSize - 1;
  int lastCol = (int)Clamp(ceilf(col + 0.5f) - 1.0f, 0.0f, (float)lastIndex);
  int lastRow = (int)Clamp(ceilf(row + 0.5f) - 1.0f, 0.0f, (float)lastIndex);

  return (lastRow * tileset->gridSize) + lastCol + 1;
}

void TilesetDrawTiles(const Tileset *tileset, Vector2 center, Color tint,
                      int first, int end) {
  int gridSize = tileset->gridSize;
  int tileCount = TilesetTileCount(tileset);

  if (first < 0)
    first = 0;
  if (end > tileCount)
    end = tileCount;

  // Row by row from the back corner of the grid: every tile is drawn after
  // the tiles it can cover
  for (int tileIndex = first; tileIndex < end; tileIndex++) {
    int rowIndex = tileIndex / gridSize;
    int colIndex = tileIndex % gridSize;
    int textureIndex = tileset->tileMap[tileIndex];
    float altitude = Altitude(tileset, rowIndex, colIndex, center);

    // A marked tile gets the mark's color too, in the tile's own light
    Color mark = BLANK;
    for (int i = 0; i < tileset->markCount; i++) {
      if (tileset->markedTiles[i] == tileIndex)
        mark = ColorTint(tileset->markColors[i], tileset->tileLights[tileIndex]);
    }

    int propIndex = tileset->propMap[tileIndex];
    const Texture2D *prop =
        (propIndex >= 0) ? &tileset->propTextures[propIndex] : NULL;

    DrawTile(&tileset->textures[textureIndex], prop, colIndex, rowIndex,
             center, gridSize, altitude, tileset->surfaceRises[textureIndex],
             ColorTint(tileset->tileLights[tileIndex], tint), mark);
  }
}

void TilesetDraw(const Tileset *tileset, Vector2 center, Color tint) {
  TilesetDrawTiles(tileset, center, tint, 0, TilesetTileCount(tileset));
}

// -1, 0 or 1
static int Sign(int value) { return (value > 0) - (value < 0); }

Vector2 TilesetFacing(const Tileset *tileset, Vector2 center, Vector2 from,
                      Vector2 to) {
  int fromCol, fromRow, toCol, toRow;
  if (!NearestTile(tileset, center, from, &fromCol, &fromRow) ||
      !NearestTile(tileset, center, to, &toCol, &toRow))
    return (Vector2){0};

  // On screen the columns run to the lower right and the rows to the lower
  // left: more columns than rows is to the right, more of both is down
  int cols = toCol - fromCol;
  int rows = toRow - fromRow;

  return (Vector2){(float)Sign(cols - rows), (float)Sign(cols + rows)};
}

// The eight directions, going around clockwise from "right": as seen on
// screen, and as the step they are on the grid. On screen the columns run to
// the lower right and the rows to the lower left, so straight right, left, up
// and down lead to the tile touching by a corner (one column and one row
// away) and the four diagonals to a tile touching by a side.
#define DIRECTION_COUNT 8
static const int SCREEN_DIRECTIONS[DIRECTION_COUNT][2] = {
    {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1},
};
static const int GRID_STEPS[DIRECTION_COUNT][2] = { // {columns, rows}
    {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1},
};

// Which of the eight directions a facing is, as a place in the two lists
// above; -1 if it is none
static int DirectionIndex(Vector2 facing) {
  for (int i = 0; i < DIRECTION_COUNT; i++) {
    if (SCREEN_DIRECTIONS[i][0] == Sign((int)facing.x) &&
        SCREEN_DIRECTIONS[i][1] == Sign((int)facing.y))
      return i;
  }
  return -1;
}

// The steps from a tile to the other tiles of its hit box: the one in front,
// and for a wide hit box the ones one direction to either side of it. Writes
// the places of those steps in GRID_STEPS and returns how many there are.
static int HitBoxSteps(Vector2 facing, bool wide, int steps[3]) {
  int facingIndex = DirectionIndex(facing);
  if (facingIndex < 0)
    return 0; // facing nowhere: only its own tile

  int count = 0;
  int reach = wide ? 1 : 0;
  for (int turn = -reach; turn <= reach; turn++)
    steps[count++] = (facingIndex + turn + DIRECTION_COUNT) % DIRECTION_COUNT;
  return count;
}

bool TilesetInHitBox(const Tileset *tileset, Vector2 center, Vector2 position,
                     Vector2 facing, bool wide, Vector2 target) {
  int col, row, targetCol, targetRow;
  if (!NearestTile(tileset, center, position, &col, &row) ||
      !NearestTile(tileset, center, target, &targetCol, &targetRow))
    return false;

  int cols = targetCol - col;
  int rows = targetRow - row;
  if (cols == 0 && rows == 0)
    return true;

  int steps[3];
  int stepCount = HitBoxSteps(facing, wide, steps);
  for (int i = 0; i < stepCount; i++) {
    if (cols == GRID_STEPS[steps[i]][0] && rows == GRID_STEPS[steps[i]][1])
      return true;
  }
  return false;
}

// Most tiles a funnel can have in front of its own: 3, then 5, then 7...
#define MAX_FUNNEL_STEPS \
  (TILESET_MAX_FUNNEL_REACH * (TILESET_MAX_FUNNEL_REACH + 2))

// The steps from a tile to the other tiles of its funnel, as {columns, rows}.
// Returns how many there are.
static int FunnelSteps(Vector2 facing, int reach,
                       int steps[MAX_FUNNEL_STEPS][2]) {
  int facingIndex = DirectionIndex(facing);
  if (facingIndex < 0)
    return 0; // facing nowhere: only its own tile

  if (reach > TILESET_MAX_FUNNEL_REACH)
    reach = TILESET_MAX_FUNNEL_REACH;

  // The steps to the tile in front and to the ones diagonally in front, to
  // its left and to its right
  const int *front = GRID_STEPS[facingIndex];
  const int *left =
      GRID_STEPS[(facingIndex - 1 + DIRECTION_COUNT) % DIRECTION_COUNT];
  const int *right = GRID_STEPS[(facingIndex + 1) % DIRECTION_COUNT];

  // The tiles of a row are that many steps away: all of them to the front in
  // its middle, more and more of them to one side towards its ends
  int count = 0;
  for (int distance = 1; distance <= reach; distance++) {
    for (int sideSteps = -distance; sideSteps <= distance; sideSteps++) {
      const int *side = (sideSteps < 0) ? left : right;
      int sideCount = abs(sideSteps);
      int frontCount = distance - sideCount;

      steps[count][0] = side[0] * sideCount + front[0] * frontCount;
      steps[count][1] = side[1] * sideCount + front[1] * frontCount;
      count++;
    }
  }
  return count;
}

bool TilesetInFunnel(const Tileset *tileset, Vector2 center, Vector2 position,
                     Vector2 facing, int reach, Vector2 target) {
  int col, row, targetCol, targetRow;
  if (!NearestTile(tileset, center, position, &col, &row) ||
      !NearestTile(tileset, center, target, &targetCol, &targetRow))
    return false;

  int cols = targetCol - col;
  int rows = targetRow - row;
  if (cols == 0 && rows == 0)
    return true;

  int steps[MAX_FUNNEL_STEPS][2];
  int stepCount = FunnelSteps(facing, reach, steps);
  for (int i = 0; i < stepCount; i++) {
    if (cols == steps[i][0] && rows == steps[i][1])
      return true;
  }
  return false;
}

// Marks one tile, unless it is past the edge of the grid, marked already, or
// there is no room for more marks
static void MarkTile(Tileset *tileset, int col, int row, Color color) {
  int gridSize = tileset->gridSize;
  if (col < 0 || col >= gridSize || row < 0 || row >= gridSize)
    return;

  int tileIndex = (row * gridSize) + col;
  for (int i = 0; i < tileset->markCount; i++) {
    if (tileset->markedTiles[i] == tileIndex)
      return;
  }

  if (tileset->markCount >= TILESET_MAX_MARKS)
    return;

  tileset->markedTiles[tileset->markCount] = tileIndex;
  tileset->markColors[tileset->markCount] = color;
  tileset->markCount++;
}

void TilesetMarkHitBox(Tileset *tileset, Vector2 center, Vector2 position,
                       Vector2 facing, bool wide, Color color) {
  int col, row;
  if (!NearestTile(tileset, center, position, &col, &row))
    return;

  MarkTile(tileset, col, row, color);

  int steps[3];
  int stepCount = HitBoxSteps(facing, wide, steps);
  for (int i = 0; i < stepCount; i++)
    MarkTile(tileset, col + GRID_STEPS[steps[i]][0],
             row + GRID_STEPS[steps[i]][1], color);
}

void TilesetMarkFunnel(Tileset *tileset, Vector2 center, Vector2 position,
                       Vector2 facing, int reach, Color color) {
  int col, row;
  if (!NearestTile(tileset, center, position, &col, &row))
    return;

  MarkTile(tileset, col, row, color);

  int steps[MAX_FUNNEL_STEPS][2];
  int stepCount = FunnelSteps(facing, reach, steps);
  for (int i = 0; i < stepCount; i++)
    MarkTile(tileset, col + steps[i][0], row + steps[i][1], color);
}

void TilesetClearMarks(Tileset *tileset) { tileset->markCount = 0; }

Vector2 TilesetTileSize(const Tileset *tileset) {
  const Texture2D *texture = &tileset->textures[0]; // all tiles share one size

  // The top face is as wide as the image and half as high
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
  int colIndex, rowIndex;
  if (!NearestTile(tileset, center, position, &colIndex, &rowIndex))
    return 0.0f;

  int textureIndex = tileset->tileMap[(rowIndex * tileset->gridSize) + colIndex];

  return Altitude(tileset, rowIndex, colIndex, center) +
         (float)tileset->surfaceRises[textureIndex];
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
