#ifndef MINIMAP_H
#define MINIMAP_H

#include "raylib.h"

// A small picture of a whole map of tiles, seen the way the map itself is:
// columns run down and to the right, rows down and to the left. One place of
// the map, where the player is, is always in its middle; the map moves under
// it. Two buttons on it, the wheel while the mouse is over it, and the plus
// and minus keys zoom it, from close up all the way out to where the whole
// map fits whatever place is in the middle.
//
// It knows nothing of what a map is made of: it is given one color per tile.
// Treat the fields as read-only outside minimap.c.
typedef struct {
  Texture2D tiles; // one pixel per tile
  int mapSize;     // tiles along one side of the map
  float zoom;      // pixels on screen per tile, across
} Minimap;

// Something to point out on the minimap, e.g. a monster
typedef struct {
  Vector2 cell; // where it is on the map: column and row, with fractions
  Color color;
} MinimapMarker;

// Call after InitWindow.
Minimap MinimapCreate(void);

// Gives the minimap the map to show: the color of every tile of a map of
// mapSize x mapSize tiles, tile (col, row) at colors[row * mapSize + col].
// Call again whenever the map changes.
void MinimapSetTiles(Minimap *minimap, const Color *colors, int mapSize);

// Where the minimap is on screen: in the top right corner of the part of the
// window that ends at rightEdge (the window's width, or less to keep clear
// of something on the right), a little away from the borders.
Rectangle MinimapBounds(float rightEdge);

// Takes the clicks on the zoom buttons, the wheel and the zoom keys. Returns
// true while the mouse is over the minimap: clicks and the wheel are then
// meant for it and not for what is under it. Call once per game frame.
bool MinimapUpdate(Minimap *minimap, Rectangle bounds);

// Draws the minimap in bounds with the place center of the map in its
// middle, marked as the player, and the markers that fall inside it.
// Call between BeginDrawing and EndDrawing, outside any camera mode.
void MinimapDraw(const Minimap *minimap, Rectangle bounds, Vector2 center,
                 const MinimapMarker *markers, int markerCount);

// Call before CloseWindow.
void MinimapUnload(Minimap *minimap);

#endif // MINIMAP_H
