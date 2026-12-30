// Renders pieces of the Kenney Retro Medieval Kit (resources/
// kenney_retro-medieval-kit, CC0) into the pictures the map program draws.
// See the end of the file for what it makes; "catalog" as the first argument
// makes a sheet of every piece on its own instead, turned all four ways.
//
// Compile and run from the project directory:
//   cc tools/render_kit.c -o tools/render_kit $(pkg-config --cflags --libs raylib) -lm && ./tools/render_kit
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

#define KIT_MODELS "resources/kenney_retro-medieval-kit/Models/OBJ format"
#define OUTPUT_DIRECTORY "resources"

// The map program's view: a tile, one unit of the kit, is a diamond 64
// pixels wide and 32 high. Columns run down and to the right, rows down and
// to the left.
#define TILE_WIDTH 64.0f
#define PIXELS_PER_UNIT (TILE_WIDTH / 1.41421356f)
#define CAMERA_PITCH (30.0f * DEG2RAD) // above the ground: makes 2:1 diamonds

#define CANVAS_SIZE 1024 // room to render in, before the picture is cut out

//------------------------------------------------------------------------------
// Pieces
//------------------------------------------------------------------------------
#define MAX_PIECES 128

typedef struct {
  char name[48];
  Model model;
} Piece;

static Piece pieces[MAX_PIECES];
static int pieceCount = 0;
static Shader lighting;

// Lit from the top left, as the pictures drawn for the map are; texture
// pixels that are see-through are left out, for leaves and fences
static const char *VERTEX_SHADER =
    "#version 330\n"
    "in vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal;\n"
    "uniform mat4 mvp; uniform mat4 matNormal;\n"
    "out vec2 fragTexCoord; out vec3 fragNormal;\n"
    "void main() {\n"
    "  fragTexCoord = vertexTexCoord;\n"
    "  fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));\n"
    "  gl_Position = mvp * vec4(vertexPosition, 1.0);\n"
    "}\n";
static const char *FRAGMENT_SHADER =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec3 fragNormal;\n"
    "uniform sampler2D texture0; uniform vec4 colDiffuse; uniform vec3 light;\n"
    "uniform vec3 toCamera;\n"
    "out vec4 finalColor;\n"
    "void main() {\n"
    "  vec4 texel = texture(texture0, fragTexCoord) * colDiffuse;\n"
    "  if (texel.a < 0.5) discard;\n"
    "  vec3 normal = normalize(fragNormal);\n"
    "  if (dot(normal, toCamera) < 0.0) normal = -normal;\n" // seen from behind
    "  float lit = 0.95 + 0.45 * dot(normal, light);\n"
    "  finalColor = vec4(min(texel.rgb * lit, vec3(1.0)), 1.0);\n"
    "}\n";

static Model *FindPiece(const char *name) {
  for (int i = 0; i < pieceCount; i++)
    if (strcmp(pieces[i].name, name) == 0)
      return &pieces[i].model;

  if (pieceCount >= MAX_PIECES)
    return NULL;
  Piece *piece = &pieces[pieceCount];
  snprintf(piece->name, sizeof piece->name, "%s", name);
  piece->model = LoadModel(TextFormat("%s/%s.obj", KIT_MODELS, name));
  if (piece->model.meshCount == 0) {
    printf("No piece called %s\n", name);
    return NULL;
  }
  for (int i = 0; i < piece->model.materialCount; i++) {
    piece->model.materials[i].shader = lighting;
    // Smoothed, or the stones of a wall turn to noise at this size
    Texture2D *texture = &piece->model.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture;
    if (texture->id > 1) {
      GenTextureMipmaps(texture);
      SetTextureFilter(*texture, TEXTURE_FILTER_TRILINEAR);
    }
  }
  pieceCount++;
  return &piece->model;
}

//------------------------------------------------------------------------------
// A structure: pieces put together
//------------------------------------------------------------------------------
// One piece of a structure. col and row are the tile it stands on, counted
// from the structure's back corner; level is how many units up; turns is how
// many quarter turns it is turned.
typedef struct {
  const char *piece;
  float col, row, level;
  int turns;
  float scale; // 0 = as big as it is
} Part;

#define MAX_PARTS 256

typedef struct {
  const char *file; // under OUTPUT_DIRECTORY, without ".png"
  int tiles;        // it stands on tiles x tiles tiles
  int partCount;
  Part parts[MAX_PARTS];
} Structure;

// The kit's x runs along the map's columns and its z along the rows: seen
// by this camera, that puts columns down and to the right
static Vector3 TilePosition(float col, float row, float level) {
  return (Vector3){col, level, row};
}

static Camera3D KitCamera(Vector3 target, float canvasSize) {
  Camera3D camera = {0};
  float flat = cosf(CAMERA_PITCH);
  camera.target = target;
  camera.position =
      Vector3Add(target, (Vector3){flat * 0.70710678f * 50.0f,
                                   sinf(CAMERA_PITCH) * 50.0f,
                                   flat * 0.70710678f * 50.0f});
  camera.up = (Vector3){0, 1, 0};
  camera.projection = CAMERA_ORTHOGRAPHIC;
  camera.fovy = canvasSize / PIXELS_PER_UNIT; // units from top to bottom
  return camera;
}

static void DrawParts(const Part *parts, int partCount) {
  for (int i = 0; i < partCount; i++) {
    Model *model = FindPiece(parts[i].piece);
    if (model == NULL)
      continue;
    DrawModelEx(*model,
                TilePosition(parts[i].col + 0.5f, parts[i].row + 0.5f,
                             parts[i].level),
                (Vector3){0, 1, 0}, parts[i].turns * 90.0f,
                Vector3Scale(Vector3One(),
                             parts[i].scale > 0.0f ? parts[i].scale : 1.0f),
                WHITE);
  }
}

// Renders a structure and cuts its picture out: as wide as it needs,
// centered on the front corner of the tiles it stands on, and ending there
static Image RenderStructure(const Structure *structure, RenderTexture2D canvas) {
  float tiles = (float)structure->tiles;
  // The front corner is put a little above the bottom of the canvas
  Vector3 frontCorner = TilePosition(tiles, tiles, 0.0f);
  Camera3D camera = KitCamera(frontCorner, CANVAS_SIZE);
  float cornerY = CANVAS_SIZE * 0.5f, cornerX = CANVAS_SIZE * 0.5f;

  BeginTextureMode(canvas);
  ClearBackground(BLANK);
  BeginMode3D(camera);
  rlDisableBackfaceCulling();
  DrawParts(structure->parts, structure->partCount);
  EndMode3D();
  EndTextureMode();

  Image image = LoadImageFromTexture(canvas.texture);
  ImageFlipVertical(&image);

  // How far the picture reaches from the corner, to the sides and up
  Color *pixels = LoadImageColors(image);
  int reach = 1, top = (int)cornerY, below = 0;
  for (int y = 0; y < image.height; y++)
    for (int x = 0; x < image.width; x++) {
      if (pixels[y * image.width + x].a == 0)
        continue;
      if (abs(x - (int)cornerX) + 1 > reach)
        reach = abs(x - (int)cornerX) + 1;
      if (y < top)
        top = y;
      if (y > (int)cornerY)
        below++;
    }
  UnloadImageColors(pixels);
  if (below > 0)
    printf("%s: %d pixels below its front corner are cut off\n",
           structure->file, below);

  ImageCrop(&image, (Rectangle){cornerX - reach, (float)top, 2.0f * reach,
                                cornerY - top});
  return image;
}

//------------------------------------------------------------------------------
// The catalog: every piece on its own, turned all four ways
//------------------------------------------------------------------------------
static void RenderCatalog(RenderTexture2D canvas) {
  FilePathList files = LoadDirectoryFilesEx(KIT_MODELS, ".obj", false);
  const int cell = 112, columns = 8;
  int rows = ((int)files.count + 1) / 2;
  Image sheet = GenImageColor(cell * columns, rows * (cell + 12), (Color){110, 120, 110, 255});

  for (unsigned int i = 0; i < files.count; i++) {
    char name[48];
    snprintf(name, sizeof name, "%s", GetFileNameWithoutExt(files.paths[i]));
    for (int turns = 0; turns < 4; turns++) {
      Structure one = {"catalog", 1, 1, {{name, 0, 0, 0, turns, 0}}};
      Image picture = RenderStructure(&one, canvas);
      int x = ((int)(i % 2) * 4 + turns) * cell, y = (int)(i / 2) * (cell + 12);
      ImageDrawImage(&sheet, picture, x + (cell - picture.width) / 2,
                     y + cell - picture.height, WHITE);
      UnloadImage(picture);
    }
    ImageDrawText(&sheet, name, (int)(i % 2) * 4 * cell + 4,
                  (int)(i / 2) * (cell + 12) + cell, 10, BLACK);
  }
  ExportImage(sheet, "tools/kit_catalog.png");
  UnloadImage(sheet);
  UnloadDirectoryFiles(files);
}

//------------------------------------------------------------------------------
// What is made
//
// Seen in the picture, the tiles of a structure with the highest row show
// their left side, and those with the highest column their right side. A
// wall piece with a door or a window shows it on the left turned twice and
// on the right turned three times.
//------------------------------------------------------------------------------
#define LEFT 2  // quarter turns that put a piece's front on the left side
#define RIGHT 3 // ... and on the right side

// A gabled roof over two rows of tiles, its ridge along the columns
#define ROOF_2(level)                                                        \
  {"roof-high-side", 0, 1, level, 1}, {"roof-high-side", 1, 1, level, 1},    \
  {"roof-high-side", 0, 0, level, 3}, {"roof-high-side", 1, 0, level, 3}

// The same over three rows: the middle one stands a floor higher
#define ROOF_3(level)                                                        \
  {"roof-high-side", 0, 2, level, 1}, {"roof-high-side", 1, 2, level, 1},    \
  {"roof-high-side", 2, 2, level, 1}, {"roof-high-side", 0, 0, level, 3},    \
  {"roof-high-side", 1, 0, level, 3}, {"roof-high-side", 2, 0, level, 3},    \
  {"wall-paint", 0, 1, level, 0}, {"wall-paint", 1, 1, level, 0},            \
  {"wall-paint-window", 2, 1, level, RIGHT},                                 \
  {"roof", 0, 1, level + 1, 1}, {"roof", 1, 1, level + 1, 1},                \
  {"roof", 2, 1, level + 1, 1}

// One floor of a house on 2 x 2 tiles: back, the two sides, and the front
#define FLOOR_2(level, back, left, right, front)                             \
  {back, 0, 0, level, 0}, {left, 0, 1, level, LEFT},                         \
  {right, 1, 0, level, RIGHT}, {front, 1, 1, level, LEFT}

// One floor on 3 x 3 tiles: plain behind, windows along both sides, and
// door in the middle of the right side
#define FLOOR_3(level, wall, window, door)                                   \
  {wall, 0, 0, level, 0}, {wall, 1, 0, level, 0}, {wall, 0, 1, level, 0},    \
  {wall, 1, 1, level, 0}, {window, 0, 2, level, LEFT},                       \
  {wall, 1, 2, level, LEFT}, {window, 2, 2, level, LEFT},                    \
  {window, 2, 0, level, RIGHT}, {door, 2, 1, level, RIGHT}

#define COUNT(...) (sizeof((Part[]){__VA_ARGS__}) / sizeof(Part))
#define STRUCTURE(file, tiles, ...)                                          \
  {file, tiles, (int)COUNT(__VA_ARGS__), {__VA_ARGS__}}

static const Structure STRUCTURES[] = {
    // Houses
    STRUCTURE("objects/kit_house", 2,
              FLOOR_2(0, "wall", "wall-window", "wall-door", "wall"),
              ROOF_2(1)),
    STRUCTURE("objects/kit_house_paint", 2,
              FLOOR_2(0, "wall-paint", "wall-paint-door", "wall-paint-window",
                      "wall-paint"),
              ROOF_2(1)),
    STRUCTURE("objects/kit_house_fortified", 2,
              FLOOR_2(0, "wall-fortified", "wall-fortified-window",
                      "wall-fortified-door", "wall-fortified-window"),
              ROOF_2(1)),
    STRUCTURE("objects/kit_house_tall", 2,
              FLOOR_2(0, "wall", "wall-window", "wall-door", "wall"),
              FLOOR_2(1, "wall-paint", "wall-paint-window", "wall-paint-window",
                      "wall-paint"),
              ROOF_2(2)),
    STRUCTURE("objects/kit_house_tall_paint", 2,
              FLOOR_2(0, "wall-fortified-paint", "wall-fortified-paint-door",
                      "wall-fortified-paint-window", "wall-fortified-paint"),
              FLOOR_2(1, "wall", "wall-window", "wall-window", "wall-window"),
              ROOF_2(2)),
    STRUCTURE("objects/kit_shop", 2,
              FLOOR_2(0, "wall-paint", "wall-paint-window", "wall-paint-gate",
                      "wall-paint"),
              ROOF_2(1), {"detail-barrel", 1.55f, 0.1f, 0, 0},
              {"detail-crate", 1.55f, 1.2f, 0, 0}),
    STRUCTURE("objects/kit_hall", 3,
              FLOOR_3(0, "wall-fortified", "wall-fortified-window",
                      "wall-fortified-gate"),
              FLOOR_3(1, "wall-paint", "wall-paint-window", "wall-paint-window"),
              ROOF_3(2)),
    STRUCTURE("objects/kit_inn", 3,
              FLOOR_3(0, "wall-paint", "wall-paint-window", "wall-paint-door"),
              ROOF_3(1)),

    // The city wall, two floors high with battlements on both sides: one
    // piece for where it runs along the columns and one for along the rows
    // (a battlement turned 0, 1, 2 or 3 times is on the edge at the top
    // right, top left, bottom left or bottom right of the picture)
    STRUCTURE("objects/kit_wall_columns", 1, {"wall-fortified", 0, 0, 0, 0},
              {"wall-fortified", 0, 0, 1, 0}, {"battlement", 0, 0, 2, 0},
              {"battlement", 0, 0, 2, 2}),
    STRUCTURE("objects/kit_wall_rows", 1, {"wall-fortified", 0, 0, 0, 0},
              {"wall-fortified", 0, 0, 1, 0}, {"battlement", 0, 0, 2, 1},
              {"battlement", 0, 0, 2, 3}),
    // A square tower on 2 x 2 tiles
    STRUCTURE("objects/kit_tower", 2,
              FLOOR_2(0, "wall-fortified", "wall-fortified", "wall-fortified",
                      "wall-fortified"),
              FLOOR_2(1, "wall-fortified", "wall-fortified-window",
                      "wall-fortified-window", "wall-fortified"),
              FLOOR_2(2, "wall-fortified-paint", "wall-fortified-paint",
                      "wall-fortified-paint", "wall-fortified-paint"),
              {"battlement", 0, 0, 3, 0}, {"battlement", 0, 0, 3, 1},
              {"battlement", 0, 1, 3, 1}, {"battlement", 0, 1, 3, 2},
              {"battlement", 1, 1, 3, 2}, {"battlement", 1, 1, 3, 3},
              {"battlement", 1, 0, 3, 3}, {"battlement", 1, 0, 3, 0}),

    // The castle
    STRUCTURE("objects/kit_castle_keep", 3,
              FLOOR_3(0, "wall-fortified", "wall-fortified-window",
                      "wall-fortified-gate"),
              FLOOR_3(1, "wall-fortified-paint", "wall-fortified-paint-window",
                      "wall-fortified-paint-window"),
              FLOOR_3(2, "wall-fortified", "wall-fortified-window",
                      "wall-fortified-window"),
              ROOF_3(3)),
    STRUCTURE("objects/kit_castle_wing", 2,
              FLOOR_2(0, "wall-fortified", "wall-fortified-window",
                      "wall-fortified-window", "wall-fortified"),
              FLOOR_2(1, "wall-fortified-paint", "wall-fortified-paint-window",
                      "wall-fortified-paint-window", "wall-fortified-paint"),
              ROOF_2(2)),
    STRUCTURE("objects/kit_castle_tower", 1, {"tower-base", 0, 0, 0, 0},
              {"tower", 0, 0, 1, 0}, {"tower-paint", 0, 0, 2, 0},
              {"tower", 0, 0, 3, 0}, {"tower-edge", 0, 0, 4, 0},
              {"tower-top", 0, 0, 4.4f, 0}),

    // Bigger buildings, of several parts at several heights
    //
    // (a piece's front, where its door, window or battlement is, faces up
    // the rows turned 0 times, up the columns turned once, down the rows
    // turned twice and down the columns turned three times; a roof's slope
    // faces down the rows turned once, down the columns turned twice, up
    // the rows turned three times and up the columns turned 0 times)

    // The castle, on 6 x 6 tiles: a curtain wall with round towers on three
    // corners and a gate, and inside it a tall hall, a lower wing, a timber
    // belfry on the hall's roof and a scaffold in the yard
    STRUCTURE(
        "objects/kit_castle", 6,
        // Curtain wall: back, left back, front left, front right
        {"wall-fortified", 0, 0, 0, 0}, {"wall-fortified", 1, 0, 0, 0},
        {"wall-fortified", 2, 0, 0, 0}, {"wall-fortified", 3, 0, 0, 0},
        {"wall-fortified", 4, 0, 0, 0}, {"wall-fortified", 0, 1, 0, 0},
        {"wall-fortified", 0, 2, 0, 0}, {"wall-fortified", 0, 3, 0, 0},
        {"wall-fortified", 0, 4, 0, 0},
        {"wall-fortified", 1, 5, 0, 0}, {"wall-fortified-window", 2, 5, 0, 2},
        {"wall-fortified", 3, 5, 0, 0}, {"wall-fortified-window", 4, 5, 0, 2},
        {"wall-fortified", 5, 1, 0, 0}, {"wall-fortified", 5, 2, 0, 0},
        {"wall-fortified-gate", 5, 3, 0, 3}, {"wall-fortified", 5, 4, 0, 0},
        {"battlement", 1, 0, 1, 0}, {"battlement", 2, 0, 1, 0},
        {"battlement", 3, 0, 1, 0}, {"battlement", 4, 0, 1, 0},
        {"battlement", 0, 1, 1, 1}, {"battlement", 0, 2, 1, 1},
        {"battlement", 0, 3, 1, 1}, {"battlement", 0, 4, 1, 1},
        {"battlement", 1, 5, 1, 2}, {"battlement", 2, 5, 1, 2},
        {"battlement", 3, 5, 1, 2}, {"battlement", 4, 5, 1, 2},
        {"battlement", 5, 1, 1, 3}, {"battlement", 5, 2, 1, 3},
        {"battlement", 5, 3, 1, 3}, {"battlement", 5, 4, 1, 3},
        {"battlement", 0, 0, 1, 0}, {"battlement", 0, 0, 1, 1},
        // Round towers on the left, front and right corners
        {"tower-base", 0, 5, 0, 0}, {"tower-paint", 0, 5, 1, 0},
        {"tower-edge", 0, 5, 2, 0}, {"tower-top", 0, 5, 2.4f, 0},
        {"tower-base", 5, 5, 0, 0}, {"tower", 5, 5, 1, 0},
        {"tower-paint", 5, 5, 2, 0}, {"tower-edge", 5, 5, 3, 0},
        {"tower-top", 5, 5, 3.4f, 0},
        {"tower-base", 5, 0, 0, 0}, {"tower-paint", 5, 0, 1, 0},
        {"tower-edge", 5, 0, 2, 0}, {"tower-top", 5, 0, 2.4f, 0},
        // The hall: four tiles long, three floors, its roof along the columns
        {"wall-fortified", 1, 1, 0, 0}, {"wall-fortified", 2, 1, 0, 0},
        {"wall-fortified", 3, 1, 0, 0}, {"wall-fortified", 4, 1, 0, 3},
        {"wall-fortified", 1, 2, 0, 0}, {"wall-fortified", 2, 2, 0, 0},
        {"wall-fortified-door", 3, 2, 0, 2}, {"wall-fortified-window", 4, 2, 0, 2},
        {"wall-paint", 1, 1, 1, 0}, {"wall-paint", 2, 1, 1, 0},
        {"wall-paint", 3, 1, 1, 0}, {"wall-paint-window", 4, 1, 1, 3},
        {"wall-paint", 1, 2, 1, 0}, {"wall-paint", 2, 2, 1, 0},
        {"wall-paint-window", 3, 2, 1, 2}, {"wall-paint-window", 4, 2, 1, 2},
        {"wall", 1, 1, 2, 0}, {"wall", 2, 1, 2, 0}, {"wall", 3, 1, 2, 0},
        {"wall-window", 4, 1, 2, 3}, {"wall", 1, 2, 2, 0},
        {"wall-window", 2, 2, 2, 2}, {"wall-window", 3, 2, 2, 2},
        {"wall-window", 4, 2, 2, 3},
        {"roof-high-side", 2, 2, 3, 1}, {"roof-high-side", 3, 2, 3, 1},
        {"roof-high-side", 4, 2, 3, 1}, {"roof-high-side", 2, 1, 3, 3},
        {"roof-high-side", 3, 1, 3, 3}, {"roof-high-side", 4, 1, 3, 3},
        // The belfry, of timber, on the hall's far end
        {"structure-cross", 1, 1, 3, 0}, {"structure-cross", 1, 2, 3, 0},
        {"roof", 1, 1, 4, 0}, {"roof", 1, 2, 4, 0},
        // The wing in front of the hall: two floors, its roof along the rows
        {"wall-fortified", 1, 3, 0, 0}, {"wall-fortified", 2, 3, 0, 3},
        {"wall-fortified-window", 1, 4, 0, 2}, {"wall-fortified-door", 2, 4, 0, 3},
        {"wall-paint", 1, 3, 1, 0}, {"wall-paint-window", 2, 3, 1, 3},
        {"wall-paint-window", 1, 4, 1, 2}, {"wall-paint-window", 2, 4, 1, 2},
        {"roof-high-side", 2, 3, 2, 2}, {"roof-high-side", 2, 4, 2, 2},
        {"roof-high-side", 1, 3, 2, 0}, {"roof-high-side", 1, 4, 2, 0},
        // In the yard: a scaffold with barrels on it, stairs up to it, crates
        {"structure", 3, 3, 0, 0}, {"barrels", 3, 3, 1.12f, 1},
        {"stairs-wood", 4, 3, 0, 1}, {"detail-crate", 3.2f, 4.1f, 0, 0},
        {"detail-crate-ropes", 3.6f, 3.9f, 0, 0}, {"detail-barrel", 4.2f, 4.2f, 0, 0}),

    // A manor, on 3 x 3 tiles: a tall house with its gable to the left, a
    // lean-to beside it, and a porch with a balcony behind that
    STRUCTURE(
        "objects/kit_manor", 3,
        {"wall", 0, 0, 0, 0}, {"wall", 1, 0, 0, 3}, {"wall", 0, 1, 0, 0},
        {"wall-window", 1, 1, 0, 3}, {"wall-window", 0, 2, 0, 2},
        {"wall-door", 1, 2, 0, 2},
        {"wall-paint", 0, 0, 1, 0}, {"wall-paint-window", 1, 0, 1, 3},
        {"wall-paint", 0, 1, 1, 0}, {"wall-paint-window", 1, 1, 1, 3},
        {"wall-paint-window", 0, 2, 1, 2}, {"wall-paint-window", 1, 2, 1, 2},
        {"roof-high-side", 1, 0, 2, 2}, {"roof-high-side", 1, 1, 2, 2},
        {"roof-high-side", 1, 2, 2, 2}, {"roof-high-side", 0, 0, 2, 0},
        {"roof-high-side", 0, 1, 2, 0}, {"roof-high-side", 0, 2, 2, 0},
        {"wall-paint", 2, 1, 0, 0}, {"wall-paint-door", 2, 2, 0, 3},
        {"roof-side", 2, 1, 1, 2}, {"roof-side", 2, 2, 1, 2},
        {"structure", 2, 0, 0, 0}, {"wood-floor-railing", 2, 0, 1.12f, 0},
        {"detail-barrel", 2.1f, -0.1f, 0, 0}),

    // A chapel, on 4 x 4 tiles: a nave along the back and a bell tower
    // with a pointed roof at the front, beside a small yard with a tree
    STRUCTURE(
        "objects/kit_chapel", 4,
        {"wall-fortified", 0, 0, 0, 0}, {"wall-fortified", 1, 0, 0, 0},
        {"wall-fortified", 2, 0, 0, 0}, {"wall-fortified-window", 3, 0, 0, 3},
        {"wall-fortified-window", 0, 1, 0, 2}, {"wall-fortified-window", 1, 1, 0, 2},
        {"wall-fortified", 2, 1, 0, 0}, {"wall-fortified-door", 3, 1, 0, 3},
        {"wall-paint", 0, 0, 1, 0}, {"wall-paint", 1, 0, 1, 0},
        {"wall-paint", 2, 0, 1, 0}, {"wall-paint-window", 3, 0, 1, 3},
        {"wall-paint-window", 0, 1, 1, 2}, {"wall-paint-window", 1, 1, 1, 2},
        {"wall-paint", 2, 1, 1, 0}, {"wall-paint-window", 3, 1, 1, 3},
        {"roof-high-side", 0, 1, 2, 1}, {"roof-high-side", 1, 1, 2, 1},
        {"roof-high-side", 2, 1, 2, 1}, {"roof-high-side", 3, 1, 2, 1},
        {"roof-high-side", 0, 0, 2, 3}, {"roof-high-side", 1, 0, 2, 3},
        {"roof-high-side", 2, 0, 2, 3}, {"roof-high-side", 3, 0, 2, 3},
        // The bell tower
        {"wall-fortified", 2, 2, 0, 0}, {"wall-fortified", 3, 2, 0, 3},
        {"wall-fortified", 2, 3, 0, 2}, {"wall-fortified-window", 3, 3, 0, 3},
        {"wall-fortified", 2, 2, 1, 0}, {"wall-fortified", 3, 2, 1, 3},
        {"wall-fortified-window", 2, 3, 1, 2}, {"wall-fortified", 3, 3, 1, 3},
        {"wall-fortified-paint", 2, 2, 2, 0}, {"wall-fortified-paint", 3, 2, 2, 3},
        {"wall-fortified-paint", 2, 3, 2, 2}, {"wall-fortified-paint", 3, 3, 2, 3},
        {"wall-gate", 2, 2, 3, 0}, {"wall-gate", 3, 2, 3, 3},
        {"wall-gate", 2, 3, 3, 2}, {"wall-gate", 3, 3, 3, 3},
        {"roof-high-side-corner", 2, 2, 4, 0}, {"roof-high-side-corner", 3, 2, 4, 3},
        {"roof-high-side-corner", 2, 3, 4, 1}, {"roof-high-side-corner", 3, 3, 4, 2},
        {"tree-large", 0.4f, 2.4f, 0, 0, 1.5f}, {"fence-wood", 0, 3.45f, 0, 0},
        {"fence-wood", 1, 3.45f, 0, 0}),

    // A market hall, on 4 x 4 tiles: a roof on timber posts, open all
    // around, with goods under it
    STRUCTURE(
        "objects/kit_market_hall", 4,
        {"structure-poles", 0, 0, 0, 0}, {"structure-poles", 3, 0, 0, 0},
        {"structure-poles", 0, 3, 0, 0}, {"structure-poles", 3, 3, 0, 0},
        {"structure-poles", 1, 0, 0, 0}, {"structure-poles", 2, 0, 0, 0},
        {"structure-poles", 1, 3, 0, 0}, {"structure-poles", 2, 3, 0, 0},
        {"structure-poles", 0, 1, 0, 0}, {"structure-poles", 0, 2, 0, 0},
        {"structure-poles", 3, 1, 0, 0}, {"structure-poles", 3, 2, 0, 0},
        {"roof-high-side", 0, 3, 1, 1}, {"roof-high-side", 1, 3, 1, 1},
        {"roof-high-side", 2, 3, 1, 1}, {"roof-high-side", 3, 3, 1, 1},
        {"roof-high-side", 0, 0, 1, 3}, {"roof-high-side", 1, 0, 1, 3},
        {"roof-high-side", 2, 0, 1, 3}, {"roof-high-side", 3, 0, 1, 3},
        {"structure-cross", 0, 1, 1, 0}, {"structure-cross", 1, 1, 1, 0},
        {"structure-cross", 2, 1, 1, 0}, {"structure-cross", 3, 1, 1, 0},
        {"structure-cross", 0, 2, 1, 0}, {"structure-cross", 1, 2, 1, 0},
        {"structure-cross", 2, 2, 1, 0}, {"structure-cross", 3, 2, 1, 0},
        {"roof-high-side", 0, 2, 2, 1}, {"roof-high-side", 1, 2, 2, 1},
        {"roof-high-side", 2, 2, 2, 1}, {"roof-high-side", 3, 2, 2, 1},
        {"roof-high-side", 0, 1, 2, 3}, {"roof-high-side", 1, 1, 2, 3},
        {"roof-high-side", 2, 1, 2, 3}, {"roof-high-side", 3, 1, 2, 3},
        {"barrels", 1, 2, 0, 1}, {"detail-crate", 2.1f, 2.2f, 0, 0},
        {"detail-crate-ropes", 2.5f, 1.9f, 0, 0}, {"detail-barrel", 2.9f, 2.9f, 0, 0},
        {"detail-crate", 0.9f, 2.9f, 0, 0}, {"detail-barrel", 1.3f, 3.1f, 0, 0}),

    // A watchtower of timber
    STRUCTURE("objects/kit_watchtower", 1, {"structure-cross", 0, 0, 0, 0},
              {"structure-cross", 0, 0, 1, 0},
              {"wood-floor-railing", 0, 0, 2, 0},
              {"structure-poles", 0, 0, 2.12f, 0}, {"roof", 0, 0, 3.12f, 1}),

    // What stands in streets, yards and the market
    // The kit's tree is small beside the player: it is made bigger
    STRUCTURE("objects/kit_tree", 1, {"tree-large", 0, 0, 0, 0, 1.9f}),
    STRUCTURE("objects/kit_shrub", 1, {"tree-shrub", 0, 0, 0, 0, 1.3f}),
    STRUCTURE("objects/kit_barrel", 1, {"detail-barrel", 0, 0, 0, 0}),
    STRUCTURE("objects/kit_barrels", 1, {"barrels", 0, 0, 0, 1}),
    STRUCTURE("objects/kit_crate", 1, {"detail-crate", -0.12f, 0.1f, 0, 0},
              {"detail-crate-small", 0.2f, -0.15f, 0, 0}),
    STRUCTURE("objects/kit_crates", 1, {"detail-crate-ropes", -0.15f, -0.15f, 0, 0},
              {"detail-crate", 0.18f, 0.12f, 0, 0},
              {"detail-crate-small", -0.1f, -0.1f, 0.3f, 1}),
    STRUCTURE("objects/kit_stall", 1, {"structure-wall", 0, 0, 0, 0},
              {"detail-crate", -0.15f, 0.1f, 0, 0},
              {"detail-barrel", 0.2f, -0.1f, 0, 0}),
    STRUCTURE("objects/kit_fence_columns", 1, {"fence-wood", 0, 0, 0, 0}),
    STRUCTURE("objects/kit_fence_rows", 1, {"fence-wood", 0, 0, 0, 1}),
};
#define STRUCTURE_COUNT ((int)(sizeof STRUCTURES / sizeof STRUCTURES[0]))

//------------------------------------------------------------------------------
int main(int argc, char **argv) {
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  InitWindow(320, 200, "render_kit");

  lighting = LoadShaderFromMemory(VERTEX_SHADER, FRAGMENT_SHADER);
  // From the left of the picture and above: x runs down and to the left
  Vector3 light = Vector3Normalize((Vector3){0.8f, 1.0f, -0.1f});
  SetShaderValue(lighting, GetShaderLocation(lighting, "light"), &light,
                 SHADER_UNIFORM_VEC3);
  Vector3 toCamera = Vector3Normalize(KitCamera(Vector3Zero(), 1.0f).position);
  SetShaderValue(lighting, GetShaderLocation(lighting, "toCamera"), &toCamera,
                 SHADER_UNIFORM_VEC3);
  RenderTexture2D canvas = LoadRenderTexture(CANVAS_SIZE, CANVAS_SIZE);

  if (argc > 1 && strcmp(argv[1], "catalog") == 0) {
    RenderCatalog(canvas);
  } else {
    for (int i = 0; i < STRUCTURE_COUNT; i++) {
      Image picture = RenderStructure(&STRUCTURES[i], canvas);
      ExportImage(picture, TextFormat("%s/%s.png", OUTPUT_DIRECTORY,
                                      STRUCTURES[i].file));
      UnloadImage(picture);
    }
    printf("%d pictures made from the kit\n", STRUCTURE_COUNT);
  }

  UnloadRenderTexture(canvas);
  CloseWindow();
  return 0;
}
