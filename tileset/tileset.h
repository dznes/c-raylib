#ifndef TILESET_H
#define TILESET_H

#include <stdbool.h>

#include "raylib.h"

#define TILESET_TEXTURE_COUNT 5  // number of images used as tiles
#define TILESET_MAX_GRID_SIZE 50 // the grid never grows past this
#define TILESET_CORNER_COUNT 4   // the grid's floor is a diamond

// An isometric, square grid of tiles that oscillate up and down.
// Treat the fields as read-only outside tileset.c.
typedef struct {
  Texture2D textures[TILESET_TEXTURE_COUNT];
  int tileScale; // textures are the source images enlarged by this
  bool loaded;   // false if any texture failed to load

  int gridSize; // the grid is gridSize * gridSize tiles

  float amplitude;        // height of the oscillation, in pixels
  float oscillationSpeed;
  int oscillationPattern; // 1 .. 9, selects the altitude function
  float deviation;        // standard deviation of the random tile choice

  // Texture index of each tile, row by row. Only the first
  // gridSize * gridSize entries are in use.
  int tileMap[TILESET_MAX_GRID_SIZE * TILESET_MAX_GRID_SIZE];
} Tileset;

// Loads the tile textures and arranges the tiles at random.
// Call after InitWindow, and seed rand() first for a different map each run.
// Check the loaded field of the result.
Tileset TilesetCreate(void);

// Reads the keyboard (U/J, I/K, O/L, Y/H, 1-9, R) and follows window resizes.
// Call once per game frame.
void TilesetUpdate(Tileset *tileset);

// Draws the grid centered on center.
// Call between BeginDrawing and EndDrawing.
void TilesetDraw(const Tileset *tileset, Vector2 center, Color tint);

// Same as TilesetDraw, in two layers, so that something one tile wide standing
// at position can be drawn between them and be hidden by the raised tiles in
// front of it. Behind also has the tiles under it; InFront has the tiles
// nearer to the viewer.
void TilesetDrawBehind(const Tileset *tileset, Vector2 center, Color tint,
                       Vector2 position);
void TilesetDrawInFront(const Tileset *tileset, Vector2 center, Color tint,
                        Vector2 position);

// Size on screen of the top face of one tile, a diamond.
Vector2 TilesetTileSize(const Tileset *tileset);

// Writes the corners of the floor of a grid centered on center: the diamond
// made by the top faces of the tiles at rest. Clockwise, starting at the top.
void TilesetGetCorners(const Tileset *tileset, Vector2 center,
                       Vector2 corners[TILESET_CORNER_COUNT]);

// How far above its resting place the tile under a screen position is drawn
// right now, in pixels (negative = below), for a grid centered on center.
// Positions outside the grid get the altitude of the nearest tile.
float TilesetAltitudeAt(const Tileset *tileset, Vector2 center,
                        Vector2 position);

// Draws the current settings and the key help on the left of the window.
// Call between BeginDrawing and EndDrawing.
void TilesetDrawInfo(const Tileset *tileset, Color color);

// Frees the textures. Call before CloseWindow.
void TilesetUnload(Tileset *tileset);

#endif // TILESET_H
