#include "minimap.h"

#include <math.h>
#include <stddef.h>

#include "raymath.h"
#include "rlgl.h"

//------------------------------------------------------------------------------
// Settings
//------------------------------------------------------------------------------
#define MINIMAP_SIZE 200.0f  // width and height on screen
#define MINIMAP_MARGIN 12.0f // room between it and the borders of the window

#define DEFAULT_ZOOM 2.0f // pixels per tile, across
#define MAX_ZOOM 8.0f
#define ZOOM_STEP 1.5f // one click of a button zooms by this much

#define BUTTON_SIZE 22.0f
#define BUTTON_GAP 4.0f

#define BACKGROUND_COLOR ((Color){9, 10, 20, 255})
#define BORDER_COLOR ((Color){87, 114, 119, 255})
#define BUTTON_COLOR ((Color){32, 46, 55, 230})
#define BUTTON_HOVER_COLOR ((Color){57, 74, 80, 255})
#define BUTTON_OFF_COLOR ((Color){87, 114, 119, 255}) // nothing left to zoom
#define TEXT_COLOR ((Color){235, 237, 233, 255})
#define PLAYER_COLOR ((Color){255, 255, 255, 255})
#define PLAYER_OUTLINE_COLOR ((Color){9, 10, 20, 255})

#define FONT_SIZE 10

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------

// The zoom at which the whole map is inside the minimap even with a corner
// of the map in its middle
static float FarthestZoom(const Minimap *minimap) {
  if (minimap->mapSize <= 0)
    return DEFAULT_ZOOM;

  // Across, the map is as many tiles from the middle to a corner as it has
  // tiles along a side
  return fminf(MINIMAP_SIZE / 2.0f / (float)minimap->mapSize, DEFAULT_ZOOM);
}

static void SetZoom(Minimap *minimap, float zoom) {
  minimap->zoom = Clamp(zoom, FarthestZoom(minimap), MAX_ZOOM);
}

// The buttons sit in the bottom right corner: zoom out, then zoom in
static Rectangle ZoomInButton(Rectangle bounds) {
  return (Rectangle){bounds.x + bounds.width - BUTTON_SIZE - BUTTON_GAP,
                     bounds.y + bounds.height - BUTTON_SIZE - BUTTON_GAP,
                     BUTTON_SIZE, BUTTON_SIZE};
}

static Rectangle ZoomOutButton(Rectangle bounds) {
  Rectangle button = ZoomInButton(bounds);
  button.x -= BUTTON_SIZE + BUTTON_GAP;
  return button;
}

// Where a place of the map is on screen, with center in the middle of the
// minimap: seen like the map itself, half as high as wide
static Vector2 CellToMinimap(const Minimap *minimap, Rectangle bounds,
                             Vector2 center, Vector2 cell) {
  float cols = cell.x - center.x, rows = cell.y - center.y;

  return (Vector2){
      bounds.x + bounds.width / 2 + (cols - rows) * minimap->zoom,
      bounds.y + bounds.height / 2 + (cols + rows) * minimap->zoom / 2.0f,
  };
}

static void DrawButton(Rectangle button, const char *label, bool isEnabled) {
  bool isHovered =
      isEnabled && CheckCollisionPointRec(GetMousePosition(), button);

  DrawRectangleRec(button, isHovered ? BUTTON_HOVER_COLOR : BUTTON_COLOR);
  DrawRectangleLinesEx(button, 1.0f, BORDER_COLOR);
  int width = MeasureText(label, 2 * FONT_SIZE);
  DrawText(label, (int)(button.x + (button.width - width) / 2),
           (int)(button.y + (button.height - 2 * FONT_SIZE) / 2) + 1,
           2 * FONT_SIZE, isEnabled ? TEXT_COLOR : BUTTON_OFF_COLOR);
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------

Minimap MinimapCreate(void) {
  Minimap minimap = {0};
  minimap.zoom = DEFAULT_ZOOM;
  return minimap;
}

void MinimapSetTiles(Minimap *minimap, const Color *colors, int mapSize) {
  if (colors == NULL || mapSize <= 0)
    return;

  // A map of another size needs a texture of another size
  if (minimap->tiles.id != 0 && minimap->mapSize != mapSize) {
    UnloadTexture(minimap->tiles);
    minimap->tiles = (Texture2D){0};
  }

  if (minimap->tiles.id == 0) {
    Image image = {.data = (void *)colors,
                   .width = mapSize,
                   .height = mapSize,
                   .mipmaps = 1,
                   .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    minimap->tiles = LoadTextureFromImage(image); // copies the colors
    SetTextureFilter(minimap->tiles, TEXTURE_FILTER_POINT);
  } else {
    UpdateTexture(minimap->tiles, colors);
  }

  minimap->mapSize = mapSize;
  SetZoom(minimap, minimap->zoom); // the farthest zoom depends on the size
}

Rectangle MinimapBounds(float rightEdge) {
  return (Rectangle){rightEdge - MINIMAP_SIZE - MINIMAP_MARGIN, MINIMAP_MARGIN,
                     MINIMAP_SIZE, MINIMAP_SIZE};
}

bool MinimapUpdate(Minimap *minimap, Rectangle bounds) {
  Vector2 mouse = GetMousePosition();
  bool isHovered = CheckCollisionPointRec(mouse, bounds);
  bool isClicked = isHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

  if (isClicked && CheckCollisionPointRec(mouse, ZoomInButton(bounds)))
    SetZoom(minimap, minimap->zoom * ZOOM_STEP);
  if (isClicked && CheckCollisionPointRec(mouse, ZoomOutButton(bounds)))
    SetZoom(minimap, minimap->zoom / ZOOM_STEP);

  if (isHovered && GetMouseWheelMove() != 0.0f)
    SetZoom(minimap, minimap->zoom * powf(ZOOM_STEP, GetMouseWheelMove()));

  if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD))
    SetZoom(minimap, minimap->zoom * ZOOM_STEP);
  if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT))
    SetZoom(minimap, minimap->zoom / ZOOM_STEP);

  return isHovered;
}

void MinimapDraw(const Minimap *minimap, Rectangle bounds, Vector2 center,
                 const MinimapMarker *markers, int markerCount) {
  DrawRectangleRec(bounds, BACKGROUND_COLOR);

  // Nothing is drawn outside the minimap, however far the map reaches
  BeginScissorMode((int)bounds.x, (int)bounds.y, (int)bounds.width,
                   (int)bounds.height);

  if (minimap->tiles.id != 0) {
    // The texture has a pixel per tile, columns across and rows down. Read
    // from the bottom up: center is moved to the origin, the square is
    // turned onto its corner (and made as big as CellToMinimap makes it),
    // flattened to half its height, and put in the middle of the minimap.
    rlPushMatrix();
    rlTranslatef(bounds.x + bounds.width / 2, bounds.y + bounds.height / 2,
                 0.0f);
    rlScalef(minimap->zoom, minimap->zoom / 2.0f, 1.0f);
    rlRotatef(45.0f, 0.0f, 0.0f, 1.0f);
    rlScalef(sqrtf(2.0f), sqrtf(2.0f), 1.0f);
    rlTranslatef(-center.x, -center.y, 0.0f);
    DrawTexture(minimap->tiles, 0, 0, WHITE);
    rlPopMatrix();
  }

  for (int i = 0; i < markerCount; i++) {
    Vector2 place = CellToMinimap(minimap, bounds, center, markers[i].cell);
    DrawCircleV(place, 3.0f, PLAYER_OUTLINE_COLOR);
    DrawCircleV(place, 2.0f, markers[i].color);
  }

  // The player: always in the middle
  Vector2 middle = {bounds.x + bounds.width / 2, bounds.y + bounds.height / 2};
  DrawCircleV(middle, 5.0f, PLAYER_OUTLINE_COLOR);
  DrawCircleV(middle, 3.5f, PLAYER_COLOR);

  EndScissorMode();

  // Where the player is, in tiles
  const char *place = TextFormat("%d, %d", (int)floorf(center.x),
                                 (int)floorf(center.y));
  DrawRectangle((int)bounds.x + 1, (int)(bounds.y + bounds.height) - 16,
                MeasureText(place, FONT_SIZE) + 10, 15, BUTTON_COLOR);
  DrawText(place, (int)bounds.x + 6, (int)(bounds.y + bounds.height) - 13,
           FONT_SIZE, TEXT_COLOR);

  DrawButton(ZoomOutButton(bounds), "-",
             minimap->zoom > FarthestZoom(minimap) * 1.001f);
  DrawButton(ZoomInButton(bounds), "+", minimap->zoom < MAX_ZOOM * 0.999f);

  DrawRectangleLinesEx(bounds, 1.0f, BORDER_COLOR);
}

void MinimapUnload(Minimap *minimap) {
  if (minimap->tiles.id != 0)
    UnloadTexture(minimap->tiles);
  minimap->tiles = (Texture2D){0};
}
