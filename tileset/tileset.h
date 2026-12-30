#ifndef TILESET_H
#define TILESET_H

#include <stdbool.h>

#include "lighting.h"
#include "raylib.h"

#define TILESET_TEXTURE_COUNT 31 // number of images used as ground tiles
#define TILESET_PROP_COUNT 25    // number of images of things lying on tiles
#define TILESET_MAX_GRID_SIZE 50 // the grid never grows past this
#define TILESET_CORNER_COUNT 4   // the grid's floor is a diamond
#define TILESET_MAX_FUNNEL_REACH 3 // rows of tiles in the deepest funnel
#define TILESET_MAX_MARKS 32     // tiles that can be marked at once

// An isometric, square grid of tiles that oscillate up and down.
// Treat the fields as read-only outside tileset.c.
typedef struct {
  Texture2D textures[TILESET_TEXTURE_COUNT];   // ground: blocks of earth
  Texture2D propTextures[TILESET_PROP_COUNT];  // flowers, logs, rocks
  int tileScale; // textures are the source images enlarged by this

  // How far what grows on each ground stands above the block's top face, in
  // pixels: grass is higher than bare earth. Things on a tile stand on it.
  int surfaceRises[TILESET_TEXTURE_COUNT];
  bool loaded;   // false if any texture failed to load

  int gridSize; // the grid is gridSize * gridSize tiles

  float amplitude;        // height of the oscillation, in pixels
  float oscillationSpeed;
  int oscillationPattern; // 1 .. 9, selects the altitude function
  float deviation;        // how mixed the ground is: 0 = all grass

  // Texture index of each tile, row by row. Only the first
  // gridSize * gridSize entries are in use.
  int tileMap[TILESET_MAX_GRID_SIZE * TILESET_MAX_GRID_SIZE];

  // What lies on each tile, laid out like tileMap: a place in propTextures,
  // or -1 for nothing. Props are only pictures: they are walked through.
  int propMap[TILESET_MAX_GRID_SIZE * TILESET_MAX_GRID_SIZE];

  // Light color of each tile, laid out like tileMap. Set by TilesetLight;
  // white (full brightness) until then.
  Color tileLights[TILESET_MAX_GRID_SIZE * TILESET_MAX_GRID_SIZE];

  // Tiles drawn with a color laid over their top face: their places in
  // tileMap, and the color of each. Set with TilesetMarkHitBox and
  // TilesetMarkFunnel.
  int markedTiles[TILESET_MAX_MARKS];
  Color markColors[TILESET_MAX_MARKS];
  int markCount;
} Tileset;

// Loads the tile textures and arranges the tiles at random.
// Call after InitWindow, and seed rand() first for a different map each run.
// Check the loaded field of the result.
Tileset TilesetCreate(void);

// Reads the keyboard (U/J, I/K, O/L, Y/H, 1-9, R) and follows window resizes.
// Call once per game frame.
void TilesetUpdate(Tileset *tileset);

// Works out the light color of every tile of a grid centered on center:
// tiles facing the light are brighter, raised tiles shade the ones behind
// them, and the torch at torchPosition (on screen) lights the tiles near it.
// Call once per game frame, after TilesetUpdate.
void TilesetLight(Tileset *tileset, Vector2 center, const Lighting *lighting,
                  Vector2 torchPosition);

// Light color of the tile under a screen position, for a grid centered on
// center. Positions outside the grid get the color of the nearest tile.
Color TilesetLightAt(const Tileset *tileset, Vector2 center, Vector2 position);

// Turns a movement on the ground, in tiles along the columns (x) and the rows
// (y), into the same movement on screen, in pixels.
Vector2 TilesetGroundOffset(const Tileset *tileset, Vector2 tiles);

// Draws the grid centered on center. Every tile is drawn with its light
// color multiplied by tint.
// Call between BeginDrawing and EndDrawing.
void TilesetDraw(const Tileset *tileset, Vector2 center, Color tint);

// To draw things standing on the grid so that raised tiles in front hide
// them: the tiles are drawn in a fixed order, from the back of the grid to
// the front, and each thing is drawn in the middle of it.
//
// TilesetDrawOrder gives the number of tiles to draw before something one
// tile wide standing at position; TilesetDrawTiles draws the tiles from
// number first up to, but not including, number end. For example, with one
// thing: draw tiles 0 .. order, then the thing, then order .. TilesetTileCount.
int TilesetTileCount(const Tileset *tileset);
int TilesetDrawOrder(const Tileset *tileset, Vector2 center, Vector2 position);
void TilesetDrawTiles(const Tileset *tileset, Vector2 center, Color tint,
                      int first, int end);

// The direction on screen from the tile under from to the tile under to, for
// a grid centered on center: x is -1 (left), 0 or 1 (right), y is -1 (up), 0
// or 1 (down). Both are 0 when the two are on the same tile.
Vector2 TilesetFacing(const Tileset *tileset, Vector2 center, Vector2 from,
                      Vector2 to);

// True if target is inside the hit box of something standing at position and
// facing the screen direction facing (as TilesetFacing gives it): the tile it
// stands on and the next tile in that direction. A wide hit box also has the
// two tiles next to that one, diagonally in front on either side.
bool TilesetInHitBox(const Tileset *tileset, Vector2 center, Vector2 position,
                     Vector2 facing, bool wide, Vector2 target);

// True if target is inside a hit box shaped like a funnel, of something
// standing at position and facing the screen direction facing: the tile it
// stands on, then row after row of tiles in front of it, reach rows in all,
// each wider than the last: 3 tiles, then 5, and so on. With a reach of 1 it
// is the wide hit box of TilesetInHitBox. The reach is at most
// TILESET_MAX_FUNNEL_REACH.
bool TilesetInFunnel(const Tileset *tileset, Vector2 center, Vector2 position,
                     Vector2 facing, int reach, Vector2 target);

// Marks the tiles of a hit box (see TilesetInHitBox; tiles past the edge of
// the grid are left out): until the marks are cleared, they are drawn with
// color laid over their top face. Use a see-through color. The marks add up
// with the ones there were; a tile marked already keeps its first color.
void TilesetMarkHitBox(Tileset *tileset, Vector2 center, Vector2 position,
                       Vector2 facing, bool wide, Color color);

// The same for a hit box shaped like a funnel (see TilesetInFunnel).
void TilesetMarkFunnel(Tileset *tileset, Vector2 center, Vector2 position,
                       Vector2 facing, int reach, Color color);

// No tile is marked any more.
void TilesetClearMarks(Tileset *tileset);

// Size on screen of the top face of one tile, a diamond.
Vector2 TilesetTileSize(const Tileset *tileset);

// Writes the corners of the floor of a grid centered on center: the diamond
// made by the top faces of the tiles at rest. Clockwise, starting at the top.
void TilesetGetCorners(const Tileset *tileset, Vector2 center,
                       Vector2 corners[TILESET_CORNER_COUNT]);

// How far above the floor of the grid the surface of the tile under a screen
// position is right now, in pixels (negative = below), for a grid centered
// on center: the tile's oscillation, plus the height of what grows on it.
// Positions outside the grid get the altitude of the nearest tile.
float TilesetAltitudeAt(const Tileset *tileset, Vector2 center,
                        Vector2 position);

// Draws the current settings and the key help on the left of the window.
// Call between BeginDrawing and EndDrawing.
void TilesetDrawInfo(const Tileset *tileset, Color color);

// Frees the textures. Call before CloseWindow.
void TilesetUnload(Tileset *tileset);

#endif // TILESET_H
