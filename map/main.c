// Maps: several maps of tiles with plants, objects and buildings standing on
// them, which the user can walk around in, edit, create, rename and delete.
//
// Compile and run (see README.md):
//   cc main.c minimap.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "raymath.h"

#include "minimap.h"

//------------------------------------------------------------------------------
// Settings
//------------------------------------------------------------------------------
#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720
#define SCREEN_TITLE "Maps"
#define FPS 60

// The pictures are drawn this many times as big as they are in their files:
// their pixels are as fine as those of the player and the monsters
#define PICTURE_SCALE 1

// Half the size on screen of the top face of one tile, a diamond
#define TILE_HALF_WIDTH (32.0f * PICTURE_SCALE)
#define TILE_HALF_HEIGHT (16.0f * PICTURE_SCALE)
// A tile's picture has this much room above its top face, for what grows there
#define TILE_HEADROOM (16.0f * PICTURE_SCALE)

#define MAX_MAPS 16
#define MAX_MAP_SIZE 256 // tiles along one side
#define DEFAULT_MAP_SIZE 240 // of the maps the program starts with
#define MAP_NAME_LENGTH 24
#define MAPS_DIRECTORY "maps"
#define MAP_FILE_FORMAT MAPS_DIRECTORY "/map_%03d.map"
#define MAP_FILE_VERSION 1

#define MONSTERS_PER_MAP 8
// Monsters arrive within this many tiles of the player
#define MONSTER_ARRIVAL_REACH 22

#define MIN_ZOOM 0.25f
#define MAX_ZOOM 3.0f

//------------------------------------------------------------------------------
// Biomes
//------------------------------------------------------------------------------
typedef enum {
  BIOME_FOREST = 0,
  BIOME_DESERT,
  BIOME_SNOW,
  BIOME_VOLCANO,
  BIOME_CITY,
  BIOME_COUNT
} Biome;

static const char *BIOME_NAMES[BIOME_COUNT] = {"forest", "desert", "snow",
                                               "volcano", "city"};

// What is behind the tiles
static const Color BIOME_BACKGROUNDS[BIOME_COUNT] = {
    {23, 32, 56, 255}, {77, 43, 50, 255}, {37, 58, 94, 255},
    {16, 20, 31, 255}, {32, 46, 55, 255}};

//------------------------------------------------------------------------------
// Tile kinds: the grounds a tile can be
//
// A map file names a kind by its place in this list: add new kinds at the
// end, or the maps already saved show other grounds.
//------------------------------------------------------------------------------
typedef struct {
  const char *file; // in resources/tiles/, without ".png"
  Biome biome;      // where the editor lists it
  bool blocks;      // nothing can walk on it: water, lava
} TileKind;

static const TileKind TILE_KINDS[] = {
    // Forest
    {"tile_022", BIOME_FOREST, false},  {"tile_023", BIOME_FOREST, false},
    {"tile_024", BIOME_FOREST, false},  {"tile_037", BIOME_FOREST, false},
    {"tile_038", BIOME_FOREST, false},  {"tile_039", BIOME_FOREST, false},
    {"tile_040", BIOME_FOREST, false},  {"tile_027", BIOME_FOREST, false},
    {"tile_000", BIOME_FOREST, false},  {"tile_004", BIOME_FOREST, false},
    {"tile_012", BIOME_FOREST, false},  {"tile_061", BIOME_FOREST, false},
    {"tile_063", BIOME_FOREST, false},  {"tile_086", BIOME_FOREST, true},
    {"tile_088", BIOME_FOREST, true},   {"tile_092", BIOME_FOREST, true},
    // Desert
    {"desert_sand_0", BIOME_DESERT, false},
    {"desert_sand_1", BIOME_DESERT, false},
    {"desert_sand_2", BIOME_DESERT, false},
    {"desert_rough_0", BIOME_DESERT, false},
    {"desert_rough_1", BIOME_DESERT, false},
    {"desert_cracked_0", BIOME_DESERT, false},
    {"desert_cracked_1", BIOME_DESERT, false},
    {"desert_dry_grass_0", BIOME_DESERT, false},
    {"desert_dry_grass_1", BIOME_DESERT, false},
    {"desert_sandstone_0", BIOME_DESERT, false},
    {"desert_sandstone_1", BIOME_DESERT, false},
    {"tile_105", BIOME_DESERT, true}, // oasis water
    // Snow
    {"snow_0", BIOME_SNOW, false},      {"snow_1", BIOME_SNOW, false},
    {"snow_2", BIOME_SNOW, false},      {"snow_3", BIOME_SNOW, false},
    {"snow_deep_0", BIOME_SNOW, false},
    {"snow_frozen_earth_0", BIOME_SNOW, false},
    {"snow_frozen_earth_1", BIOME_SNOW, false},
    {"tile_106", BIOME_SNOW, false}, // ice
    {"tile_109", BIOME_SNOW, false},    {"tile_114", BIOME_SNOW, false},
    {"tile_096", BIOME_SNOW, true}, // cold water
    // Volcano
    {"volcano_basalt_0", BIOME_VOLCANO, false},
    {"volcano_basalt_1", BIOME_VOLCANO, false},
    {"volcano_basalt_2", BIOME_VOLCANO, false},
    {"volcano_basalt_3", BIOME_VOLCANO, false},
    {"volcano_ash_0", BIOME_VOLCANO, false},
    {"volcano_ash_1", BIOME_VOLCANO, false},
    {"volcano_ember_0", BIOME_VOLCANO, false},
    {"volcano_ember_1", BIOME_VOLCANO, false},
    {"volcano_obsidian_0", BIOME_VOLCANO, false},
    {"volcano_obsidian_1", BIOME_VOLCANO, false},
    {"volcano_lava_0", BIOME_VOLCANO, true},
    {"volcano_lava_1", BIOME_VOLCANO, true},
    {"volcano_lava_2", BIOME_VOLCANO, true},
    {"volcano_lava_3", BIOME_VOLCANO, true},
    // City
    {"city_paving_0", BIOME_CITY, false},
    {"city_paving_1", BIOME_CITY, false},
    {"city_street_0", BIOME_CITY, false},
    {"city_street_1", BIOME_CITY, false},
    {"city_plaza_0", BIOME_CITY, false},
    {"city_plaza_1", BIOME_CITY, false},
    {"city_bridge_0", BIOME_CITY, false},
};
#define TILE_KIND_COUNT ((int)(sizeof TILE_KINDS / sizeof TILE_KINDS[0]))

// Places in TILE_KINDS that the maps made by the program are built from
enum {
  TILE_GRASS = 0,
  TILE_DARK_GRASS = 6,
  TILE_THICK_GRASS = 7,
  TILE_EARTH = 8,
  TILE_COBBLES = 11,
  TILE_WATER = 13,
  TILE_DEEP_WATER = 15,
  TILE_SAND = 16,
  TILE_ROUGH_SAND = 19,
  TILE_CRACKED_SAND = 21,
  TILE_DRY_GRASS = 23,
  TILE_SANDSTONE = 25,
  TILE_OASIS = 27,
  TILE_SNOW = 28,
  TILE_DEEP_SNOW = 32,
  TILE_FROZEN_EARTH = 33,
  TILE_ICE = 35,
  TILE_COLD_WATER = 38,
  TILE_BASALT = 39,
  TILE_ASH = 43,
  TILE_EMBER = 45,
  TILE_OBSIDIAN = 47,
  TILE_LAVA = 49,
  TILE_CITY_PAVING = 53,
  TILE_CITY_STREET = 55,
  TILE_CITY_PLAZA = 57,
  TILE_CITY_BRIDGE = 59,
};

//------------------------------------------------------------------------------
// Object kinds: the plants, objects and buildings that stand on tiles
//
// An object takes up a square of tiles, and nothing can walk onto a tile it
// takes up. Like tile kinds, a map file names a kind by its place in the
// list: add new kinds at the end.
//------------------------------------------------------------------------------
typedef struct {
  const char *file; // in resources/, without ".png"
  Biome biome;      // where the editor lists it
  int tiles;        // it takes up tiles x tiles tiles
  // How far the bottom of the picture is below the front corner of the tiles
  // it stands on, in pixels of the picture. The pictures made for this
  // program end at that corner; the ones that were made as tiles end a tile
  // side lower.
  int sink;
  bool blocks; // false for what can be walked over: flowers
} ObjectKind;

#define OWN(name, biome, tiles) {"objects/" name, biome, tiles, 0, true}
#define FROM_TILE(name, biome) {name, biome, 1, 16, true}
#define FLOWER(name) {"tiles/" name, BIOME_FOREST, 1, 16, false}

static const ObjectKind OBJECT_KINDS[] = {
    // Forest
    OWN("forest_oak", BIOME_FOREST, 1),
    OWN("forest_pine", BIOME_FOREST, 1),
    OWN("forest_bush", BIOME_FOREST, 1),
    OWN("forest_berry_bush", BIOME_FOREST, 1),
    OWN("forest_mushrooms", BIOME_FOREST, 1),
    OWN("forest_cottage", BIOME_FOREST, 2),
    OWN("forest_well", BIOME_FOREST, 1),
    OWN("forest_fence", BIOME_FOREST, 1),
    OWN("forest_signpost", BIOME_FOREST, 1),
    OWN("forest_barrel", BIOME_FOREST, 1),
    OWN("forest_crate", BIOME_FOREST, 1),
    FROM_TILE("tiles/tile_048", BIOME_FOREST), // logs
    FROM_TILE("tiles/tile_050", BIOME_FOREST),
    FROM_TILE("tiles/tile_052", BIOME_FOREST),
    FROM_TILE("tiles/tile_054", BIOME_FOREST), // earth rocks
    FROM_TILE("tiles/tile_056", BIOME_FOREST),
    FROM_TILE("tiles/tile_059", BIOME_FOREST),
    FROM_TILE("tiles/tile_064", BIOME_FOREST), // stones
    FROM_TILE("tiles/tile_067", BIOME_FOREST),
    FLOWER("tile_041"),
    FLOWER("tile_042"),
    FLOWER("tile_044"),
    FLOWER("tile_046"),
    // Desert
    OWN("desert_palm", BIOME_DESERT, 1),
    OWN("desert_cactus", BIOME_DESERT, 1),
    OWN("desert_shrub", BIOME_DESERT, 1),
    OWN("desert_house", BIOME_DESERT, 2),
    OWN("desert_tent", BIOME_DESERT, 1),
    OWN("desert_stall", BIOME_DESERT, 1),
    OWN("desert_pot", BIOME_DESERT, 1),
    OWN("desert_pillar", BIOME_DESERT, 1),
    FROM_TILE("objects/desert_rock_0", BIOME_DESERT),
    FROM_TILE("objects/desert_rock_1", BIOME_DESERT),
    FROM_TILE("objects/desert_rock_2", BIOME_DESERT),
    // Snow
    OWN("snow_pine", BIOME_SNOW, 1),
    OWN("snow_bush", BIOME_SNOW, 1),
    OWN("snow_crystal", BIOME_SNOW, 1),
    OWN("snow_cabin", BIOME_SNOW, 2),
    OWN("snow_snowman", BIOME_SNOW, 1),
    OWN("snow_lamp", BIOME_SNOW, 1),
    FROM_TILE("objects/snow_rock_0", BIOME_SNOW),
    FROM_TILE("objects/snow_rock_1", BIOME_SNOW),
    // Volcano
    OWN("volcano_dead_tree", BIOME_VOLCANO, 1),
    OWN("volcano_crystal", BIOME_VOLCANO, 1),
    OWN("volcano_forge", BIOME_VOLCANO, 2),
    OWN("volcano_brazier", BIOME_VOLCANO, 1),
    OWN("volcano_pillar", BIOME_VOLCANO, 1),
    FROM_TILE("objects/volcano_rock_0", BIOME_VOLCANO),
    FROM_TILE("objects/volcano_rock_1", BIOME_VOLCANO),
    FROM_TILE("objects/volcano_rock_2", BIOME_VOLCANO),
    // City. The pictures called kit_... are put together from the pieces of
    // the Kenney Retro Medieval Kit by tools/render_kit.c.
    OWN("kit_house", BIOME_CITY, 2),
    OWN("kit_house_paint", BIOME_CITY, 2),
    OWN("kit_house_fortified", BIOME_CITY, 2),
    OWN("kit_house_tall", BIOME_CITY, 2),
    OWN("kit_house_tall_paint", BIOME_CITY, 2),
    OWN("kit_shop", BIOME_CITY, 2),
    OWN("kit_hall", BIOME_CITY, 3),
    OWN("kit_inn", BIOME_CITY, 3),
    OWN("kit_wall_columns", BIOME_CITY, 1),
    OWN("kit_tower", BIOME_CITY, 2),
    OWN("kit_castle_keep", BIOME_CITY, 3),
    OWN("kit_castle_wing", BIOME_CITY, 2),
    OWN("kit_castle_tower", BIOME_CITY, 1),
    OWN("city_fountain", BIOME_CITY, 2),
    OWN("city_statue", BIOME_CITY, 1),
    OWN("city_bench", BIOME_CITY, 1),
    OWN("city_flowerbed", BIOME_CITY, 1),
    OWN("city_cypress", BIOME_CITY, 1),
    OWN("kit_tree", BIOME_CITY, 1),
    OWN("city_lamp", BIOME_CITY, 1),
    OWN("kit_stall", BIOME_CITY, 1),
    OWN("kit_crates", BIOME_CITY, 1),
    OWN("city_hay_cart", BIOME_CITY, 1),
    OWN("kit_wall_rows", BIOME_CITY, 1),
    OWN("kit_shrub", BIOME_CITY, 1),
    OWN("kit_barrel", BIOME_CITY, 1),
    OWN("kit_barrels", BIOME_CITY, 1),
    OWN("kit_crate", BIOME_CITY, 1),
    OWN("kit_fence_columns", BIOME_CITY, 1),
    OWN("kit_fence_rows", BIOME_CITY, 1),
    OWN("kit_castle", BIOME_CITY, 6),
    OWN("kit_manor", BIOME_CITY, 3),
    OWN("kit_chapel", BIOME_CITY, 4),
    OWN("kit_market_hall", BIOME_CITY, 4),
    OWN("kit_watchtower", BIOME_CITY, 1),
};
#define OBJECT_KIND_COUNT ((int)(sizeof OBJECT_KINDS / sizeof OBJECT_KINDS[0]))

// Places in OBJECT_KINDS that the maps made by the program are built from
enum {
  OBJECT_OAK = 0,
  OBJECT_PINE,
  OBJECT_BUSH,
  OBJECT_BERRY_BUSH,
  OBJECT_MUSHROOMS,
  OBJECT_COTTAGE,
  OBJECT_WELL,
  OBJECT_FENCE,
  OBJECT_SIGNPOST,
  OBJECT_BARREL,
  OBJECT_CRATE,
  OBJECT_LOG,
  OBJECT_LOG_2,
  OBJECT_LOG_3,
  OBJECT_ROCK,
  OBJECT_ROCK_2,
  OBJECT_ROCK_3,
  OBJECT_STONE,
  OBJECT_STONE_2,
  OBJECT_FLOWER,
  OBJECT_FLOWER_2,
  OBJECT_FLOWER_3,
  OBJECT_FLOWER_4,
  OBJECT_PALM,
  OBJECT_CACTUS,
  OBJECT_SHRUB,
  OBJECT_DESERT_HOUSE,
  OBJECT_TENT,
  OBJECT_STALL,
  OBJECT_POT,
  OBJECT_DESERT_PILLAR,
  OBJECT_DESERT_ROCK,
  OBJECT_DESERT_ROCK_2,
  OBJECT_DESERT_ROCK_3,
  OBJECT_SNOW_PINE,
  OBJECT_SNOW_BUSH,
  OBJECT_ICE_CRYSTAL,
  OBJECT_CABIN,
  OBJECT_SNOWMAN,
  OBJECT_LAMP,
  OBJECT_SNOW_ROCK,
  OBJECT_SNOW_ROCK_2,
  OBJECT_DEAD_TREE,
  OBJECT_FIRE_CRYSTAL,
  OBJECT_FORGE,
  OBJECT_BRAZIER,
  OBJECT_VOLCANO_PILLAR,
  OBJECT_VOLCANO_ROCK,
  OBJECT_VOLCANO_ROCK_2,
  OBJECT_VOLCANO_ROCK_3,
  OBJECT_HOUSE, // the first of CITY_HOUSE_COUNT houses on 2 x 2 tiles
  OBJECT_HOUSE_ORANGE,
  OBJECT_HOUSE_STONE,
  OBJECT_HOUSE_TALL,
  OBJECT_HOUSE_TALL_STONE,
  OBJECT_SHOP,
  OBJECT_HALL, // 3 x 3 tiles, like the inn
  OBJECT_INN,
  OBJECT_WALL, // where the wall runs along the columns
  OBJECT_TOWER,
  OBJECT_CASTLE_KEEP,
  OBJECT_CASTLE_WING,
  OBJECT_CASTLE_TOWER,
  OBJECT_FOUNTAIN,
  OBJECT_STATUE,
  OBJECT_BENCH,
  OBJECT_FLOWERBED,
  OBJECT_CYPRESS,
  OBJECT_CITY_TREE,
  OBJECT_CITY_LAMP,
  OBJECT_CITY_STALL,
  OBJECT_CITY_CRATES,
  OBJECT_HAY_CART,
  OBJECT_WALL_ROWS, // where the wall runs along the rows
  OBJECT_CITY_SHRUB,
  OBJECT_CITY_BARREL,
  OBJECT_CITY_BARRELS,
  OBJECT_CITY_CRATE,
  OBJECT_CITY_FENCE,
  OBJECT_CITY_FENCE_ROWS,
  OBJECT_CASTLE, // 6 x 6 tiles
  OBJECT_MANOR,  // 3 x 3
  OBJECT_CHAPEL, // 4 x 4
  OBJECT_MARKET_HALL,
  OBJECT_WATCHTOWER,
};
#define CITY_HOUSE_COUNT 6

// Every picture of a ground or an object is a part of one big texture: a
// map shows thousands of them at once, and parts of one texture are drawn
// far faster than as many textures of their own
#define SHEET_WIDTH 4096
#define SHEET_HEIGHT 2048
#define SHEET_GAP 2 // pixels between the pictures, so that they don't mix

static Texture2D pictureSheet;
static Rectangle tilePictures[TILE_KIND_COUNT];
static Rectangle objectPictures[OBJECT_KIND_COUNT];
// What each looks like from far away: the one color of all of it together
static Color tileColors[TILE_KIND_COUNT];
static Color objectColors[OBJECT_KIND_COUNT];

// Where the next picture goes on the sheet: they are laid in rows
typedef struct {
  Image sheet;
  int x, y, rowHeight;
} SheetLayout;

// The one color a picture looks like from far away: all its pixels that
// aren't see-through, mixed. With topOnly, only those of its upper half: of
// a tile, that leaves out most of its sides, which a map doesn't show.
static Color MixedColor(Image picture, bool topOnly) {
  Color *pixels = LoadImageColors(picture);
  long red = 0, green = 0, blue = 0, count = 0;
  int rows = topOnly ? picture.height * 5 / 8 : picture.height;

  for (int i = 0; pixels != NULL && i < picture.width * rows; i++)
    if (pixels[i].a == 255) {
      red += pixels[i].r;
      green += pixels[i].g;
      blue += pixels[i].b;
      count++;
    }
  UnloadImageColors(pixels);

  if (count == 0)
    return GRAY;
  return (Color){(unsigned char)(red / count), (unsigned char)(green / count),
                 (unsigned char)(blue / count), 255};
}

// Copies the picture in a file onto the sheet. Returns where it is there,
// or an empty rectangle if the file can't be read or the sheet is full.
// mixed gets the color of the whole picture (see MixedColor).
static Rectangle AddToSheet(SheetLayout *layout, const char *path,
                            bool topOnly, Color *mixed) {
  Image picture = LoadImage(path);
  if (picture.data == NULL)
    return (Rectangle){0};
  *mixed = MixedColor(picture, topOnly);

  if (layout->x + picture.width > SHEET_WIDTH) {
    layout->x = 0;
    layout->y += layout->rowHeight + SHEET_GAP;
    layout->rowHeight = 0;
  }
  Rectangle place = {(float)layout->x, (float)layout->y, (float)picture.width,
                     (float)picture.height};
  if (layout->y + picture.height > SHEET_HEIGHT) {
    UnloadImage(picture);
    return (Rectangle){0};
  }

  ImageDrawImage(&layout->sheet, picture, layout->x, layout->y, WHITE);
  layout->x += picture.width + SHEET_GAP;
  if (picture.height > layout->rowHeight)
    layout->rowHeight = picture.height;
  UnloadImage(picture);
  return place;
}

// Loads every ground and object picture. False if one is missing.
static bool LoadPictures(void) {
  SheetLayout layout = {GenImageColor(SHEET_WIDTH, SHEET_HEIGHT, BLANK), 0, 0,
                        0};
  bool isLoaded = true;

  for (int i = 0; i < TILE_KIND_COUNT; i++) {
    tilePictures[i] = AddToSheet(
        &layout, TextFormat("resources/tiles/%s.png", TILE_KINDS[i].file),
        true, &tileColors[i]);
    isLoaded = isLoaded && tilePictures[i].width > 0;
  }
  for (int i = 0; i < OBJECT_KIND_COUNT; i++) {
    objectPictures[i] = AddToSheet(
        &layout, TextFormat("resources/%s.png", OBJECT_KINDS[i].file), false,
        &objectColors[i]);
    isLoaded = isLoaded && objectPictures[i].width > 0;
  }

  pictureSheet = LoadTextureFromImage(layout.sheet);
  UnloadImage(layout.sheet);
  return isLoaded && pictureSheet.id != 0;
}

// Draws a part of the sheet with its top left corner at position
static void DrawPicture(Rectangle picture, Vector2 position, float scale,
                        Color tint) {
  DrawTexturePro(pictureSheet, picture,
                 (Rectangle){position.x, position.y, picture.width * scale,
                             picture.height * scale},
                 (Vector2){0}, 0.0f, tint);
}

//------------------------------------------------------------------------------
// A map
//------------------------------------------------------------------------------
#define NO_OBJECT 0

typedef struct {
  int fileNumber; // it is kept in the file MAP_FILE_FORMAT with this number
  char name[MAP_NAME_LENGTH + 1];
  Biome biome;
  int size; // tiles along one side

  // By [row][col]. A tile's ground is a place in TILE_KINDS.
  unsigned char tiles[MAX_MAP_SIZE][MAX_MAP_SIZE];
  // What stands on a tile: NO_OBJECT, or a place in OBJECT_KINDS plus one.
  // An object that takes up several tiles is written on the one nearest the
  // front (the highest column and row) and takes up the ones behind it.
  unsigned char objects[MAX_MAP_SIZE][MAX_MAP_SIZE];

  // Not kept in the file, worked out from objects: whether an object takes
  // up the tile, and the tile its object is written on
  // (row * MAX_MAP_SIZE + col), or -1
  bool blocked[MAX_MAP_SIZE][MAX_MAP_SIZE];
  int holder[MAX_MAP_SIZE][MAX_MAP_SIZE];

  bool isChanged; // since it was last saved
} Map;

static Map maps[MAX_MAPS];
static int mapCount = 0;
static int currentMap = 0;

static bool MapHasTile(const Map *map, int col, int row) {
  return col >= 0 && row >= 0 && col < map->size && row < map->size;
}

// Notes, or forgets, on the tiles an object takes up that it does. The
// object's front tile is (col, row).
static void MapMarkObject(Map *map, int objectKind, int col, int row,
                          bool isThere) {
  const ObjectKind *kind = &OBJECT_KINDS[objectKind];

  for (int r = row - kind->tiles + 1; r <= row; r++)
    for (int c = col - kind->tiles + 1; c <= col; c++)
      if (MapHasTile(map, c, r)) {
        map->holder[r][c] = isThere ? row * MAX_MAP_SIZE + col : -1;
        map->blocked[r][c] = isThere && kind->blocks;
      }
}

// Works out which tiles are taken up by objects, for the whole map
static void MapFindBlocked(Map *map) {
  for (int row = 0; row < map->size; row++)
    for (int col = 0; col < map->size; col++) {
      map->blocked[row][col] = false;
      map->holder[row][col] = -1;
    }

  for (int row = 0; row < map->size; row++)
    for (int col = 0; col < map->size; col++)
      if (map->objects[row][col] != NO_OBJECT)
        MapMarkObject(map, map->objects[row][col] - 1, col, row, true);
}

// Whether nothing can walk on a tile: it is off the map, its ground can't be
// walked on, or an object takes it up
static bool MapBlocks(const Map *map, int col, int row) {
  if (!MapHasTile(map, col, row))
    return true;

  return map->blocked[row][col] || TILE_KINDS[map->tiles[row][col]].blocks;
}

// Whether an object of this kind fits with its front tile on (col, row):
// on the map, and on no tile that another object already has
static bool MapObjectFits(const Map *map, int objectKind, int col, int row) {
  int tiles = OBJECT_KINDS[objectKind].tiles;

  for (int r = row - tiles + 1; r <= row; r++)
    for (int c = col - tiles + 1; c <= col; c++)
      if (!MapHasTile(map, c, r) || map->holder[r][c] >= 0)
        return false;

  return true;
}

static bool MapPlaceObject(Map *map, int objectKind, int col, int row) {
  if (!MapObjectFits(map, objectKind, col, row))
    return false;

  map->objects[row][col] = (unsigned char)(objectKind + 1);
  map->isChanged = true;
  MapMarkObject(map, objectKind, col, row, true);
  return true;
}

// Takes away the object that takes up a tile, if there is one
static bool MapRemoveObject(Map *map, int col, int row) {
  if (!MapHasTile(map, col, row) || map->holder[row][col] < 0)
    return false;

  int holderRow = map->holder[row][col] / MAX_MAP_SIZE;
  int holderCol = map->holder[row][col] % MAX_MAP_SIZE;
  MapMarkObject(map, map->objects[holderRow][holderCol] - 1, holderCol,
                holderRow, false);
  map->objects[holderRow][holderCol] = NO_OBJECT;
  map->isChanged = true;
  return true;
}

//------------------------------------------------------------------------------
// Map files
//
// A text file: "map <version>", the name, the biome, the size, then the
// ground of every tile and what stands on every tile, a line per row.
//------------------------------------------------------------------------------
static bool MapSave(Map *map) {
  if (!DirectoryExists(MAPS_DIRECTORY))
    MakeDirectory(MAPS_DIRECTORY);

  FILE *file = fopen(TextFormat(MAP_FILE_FORMAT, map->fileNumber), "w");
  if (file == NULL)
    return false;

  fprintf(file, "map %d\nname %s\nbiome %d\nsize %d\ntiles\n", MAP_FILE_VERSION,
          map->name, (int)map->biome, map->size);
  for (int row = 0; row < map->size; row++) {
    for (int col = 0; col < map->size; col++)
      fprintf(file, "%d ", map->tiles[row][col]);
    fprintf(file, "\n");
  }
  fprintf(file, "objects\n");
  for (int row = 0; row < map->size; row++) {
    for (int col = 0; col < map->size; col++)
      fprintf(file, "%d ", map->objects[row][col]);
    fprintf(file, "\n");
  }

  bool isWritten = (ferror(file) == 0);
  if (fclose(file) != 0)
    isWritten = false;
  if (isWritten)
    map->isChanged = false;
  return isWritten;
}

// Reads size x size numbers below limit into cells. False if the file ends
// early or holds something else.
static bool ReadCells(FILE *file, int size, int limit,
                      unsigned char cells[MAX_MAP_SIZE][MAX_MAP_SIZE]) {
  for (int row = 0; row < size; row++)
    for (int col = 0; col < size; col++) {
      int value;
      if (fscanf(file, "%d", &value) != 1 || value < 0 || value >= limit)
        return false;
      cells[row][col] = (unsigned char)value;
    }
  return true;
}

static bool MapLoad(Map *map, const char *path, int fileNumber) {
  FILE *file = fopen(path, "r");
  if (file == NULL)
    return false;

  memset(map, 0, sizeof *map);
  map->fileNumber = fileNumber;

  int version = 0, biome = 0;
  char nameLine[64] = {0};
  bool isRead = fscanf(file, "map %d\n", &version) == 1 &&
                version == MAP_FILE_VERSION &&
                fgets(nameLine, sizeof nameLine, file) != NULL &&
                strncmp(nameLine, "name ", 5) == 0 &&
                fscanf(file, "biome %d\nsize %d\ntiles\n", &biome,
                       &map->size) == 2 &&
                biome >= 0 && biome < BIOME_COUNT && map->size >= 1 &&
                map->size <= MAX_MAP_SIZE &&
                ReadCells(file, map->size, TILE_KIND_COUNT, map->tiles) &&
                fscanf(file, " objects") == 0 &&
                ReadCells(file, map->size, OBJECT_KIND_COUNT + 1, map->objects);
  fclose(file);
  if (!isRead)
    return false;

  nameLine[strcspn(nameLine, "\r\n")] = '\0';
  snprintf(map->name, sizeof map->name, "%s", nameLine + 5);
  map->biome = (Biome)biome;
  MapFindBlocked(map);
  return true;
}

// A number no map file has yet
static int FreeFileNumber(void) {
  int number = 0;
  for (int i = 0; i < mapCount; i++)
    if (maps[i].fileNumber >= number)
      number = maps[i].fileNumber + 1;
  return number;
}

static void SaveChangedMaps(void) {
  for (int i = 0; i < mapCount; i++)
    if (maps[i].isChanged)
      MapSave(&maps[i]);
}

//------------------------------------------------------------------------------
// Maps made by the program: the four it starts with, and new ones the user
// asks to have filled in
//------------------------------------------------------------------------------

// Random numbers of its own, so that a seed always makes the same map
static unsigned int randomState = 1;

static int Random(int count) { // 0 .. count - 1
  randomState = randomState * 1664525u + 1013904223u;
  return (int)((randomState >> 8) % (unsigned int)(count > 0 ? count : 1));
}

static bool Chance(int percent) { return Random(100) < percent; }

// What a biome's maps are made of
typedef struct {
  int ground;        // first of groundCount grounds that cover the map
  int groundCount;
  int patches;       // first of patchCount grounds found in patches
  int patchCount;
  int road;          // first of two grounds of the roads and under buildings
  int liquid;        // first of liquidCount grounds of the ponds
  int liquidCount;
  int liquidPercent; // roughly the share of the map that ponds cover
  int building;
  int props[4];      // what stands around the buildings of a village
  int trees[2];      // what grows along the edges and in the woods
  int scattered[8];  // what else lies around
  int scatterPercent; // of the free tiles that get something
} BiomeRecipe;

static const BiomeRecipe RECIPES[BIOME_COUNT] = {
    [BIOME_FOREST] = {TILE_GRASS, 6, TILE_DARK_GRASS, 2, TILE_EARTH,
                      TILE_WATER, 2, 6, OBJECT_COTTAGE,
                      {OBJECT_WELL, OBJECT_BARREL, OBJECT_CRATE, OBJECT_FENCE},
                      {OBJECT_OAK, OBJECT_PINE},
                      {OBJECT_BUSH, OBJECT_BERRY_BUSH, OBJECT_MUSHROOMS,
                       OBJECT_LOG, OBJECT_ROCK_2, OBJECT_FLOWER,
                       OBJECT_FLOWER_2, OBJECT_FLOWER_3},
                      5},
    [BIOME_DESERT] = {TILE_SAND, 3, TILE_ROUGH_SAND, 4, TILE_SANDSTONE,
                      TILE_OASIS, 1, 3, OBJECT_DESERT_HOUSE,
                      {OBJECT_STALL, OBJECT_TENT, OBJECT_POT,
                       OBJECT_DESERT_PILLAR},
                      {OBJECT_PALM, OBJECT_CACTUS},
                      {OBJECT_SHRUB, OBJECT_DESERT_ROCK, OBJECT_DESERT_ROCK_2,
                       OBJECT_POT, OBJECT_DESERT_PILLAR, OBJECT_CACTUS,
                       OBJECT_DESERT_ROCK_3, OBJECT_SHRUB},
                      3},
    [BIOME_SNOW] = {TILE_SNOW, 4, TILE_DEEP_SNOW, 1, TILE_FROZEN_EARTH,
                    TILE_ICE, 3, 8, OBJECT_CABIN,
                    {OBJECT_LAMP, OBJECT_SNOWMAN, OBJECT_SNOW_BUSH,
                     OBJECT_LAMP},
                    {OBJECT_SNOW_PINE, OBJECT_SNOW_PINE},
                    {OBJECT_SNOW_BUSH, OBJECT_ICE_CRYSTAL, OBJECT_SNOW_ROCK,
                     OBJECT_SNOW_ROCK_2, OBJECT_SNOWMAN, OBJECT_SNOW_BUSH,
                     OBJECT_ICE_CRYSTAL, OBJECT_SNOW_ROCK},
                    4},
    [BIOME_VOLCANO] = {TILE_BASALT, 4, TILE_ASH, 4, TILE_OBSIDIAN, TILE_LAVA,
                       4, 10, OBJECT_FORGE,
                       {OBJECT_BRAZIER, OBJECT_VOLCANO_PILLAR,
                        OBJECT_FIRE_CRYSTAL, OBJECT_BRAZIER},
                       {OBJECT_DEAD_TREE, OBJECT_VOLCANO_ROCK},
                       {OBJECT_FIRE_CRYSTAL, OBJECT_VOLCANO_ROCK_2,
                        OBJECT_VOLCANO_ROCK_3, OBJECT_BRAZIER,
                        OBJECT_VOLCANO_PILLAR, OBJECT_DEAD_TREE,
                        OBJECT_VOLCANO_ROCK, OBJECT_FIRE_CRYSTAL},
                       4},
    // A city is built street by street (see MapGenerateCity): of this, only
    // the ground is used, for a bare map, and what the editor picks first
    [BIOME_CITY] = {TILE_CITY_PAVING, 2, TILE_CITY_PLAZA, 2, TILE_CITY_STREET,
                    TILE_WATER, 2, 4, OBJECT_HOUSE,
                    {OBJECT_CITY_LAMP, OBJECT_BENCH, OBJECT_FLOWERBED,
                     OBJECT_STATUE},
                    {OBJECT_HOUSE, OBJECT_CITY_TREE},
                    {OBJECT_CITY_BARREL, OBJECT_CITY_CRATE, OBJECT_HAY_CART,
                     OBJECT_CITY_BARRELS, OBJECT_FLOWERBED, OBJECT_BENCH,
                     OBJECT_CYPRESS, OBJECT_CITY_TREE},
                    3},
};

// In the snow the ponds are frozen over and can be walked on
static bool RecipeLiquidIsPond(Biome biome) { return biome != BIOME_SNOW; }

// A number from 0 to 1 for a place, the same every time for the same seed,
// and close to that of the places around it: hills of numbers, each about
// one unit across. Maps are laid out by it: where it is high there is a
// pond, a patch, a wood.
static float Hills(float x, float y, unsigned int seed) {
  int cornerX = (int)floorf(x), cornerY = (int)floorf(y);
  float alongX = x - cornerX, alongY = y - cornerY;
  float heights[2][2];

  for (int dy = 0; dy < 2; dy++)
    for (int dx = 0; dx < 2; dx++) {
      unsigned int hash = (unsigned int)(cornerX + dx) * 374761393u +
                          (unsigned int)(cornerY + dy) * 668265263u +
                          seed * 2246822519u;
      hash = (hash ^ (hash >> 13)) * 1274126177u;
      heights[dy][dx] = (float)((hash ^ (hash >> 16)) & 0xFFFFu) / 65535.0f;
    }

  // Eased, so that the hills are round and not pointed
  alongX = alongX * alongX * (3.0f - 2.0f * alongX);
  alongY = alongY * alongY * (3.0f - 2.0f * alongY);
  return Lerp(Lerp(heights[0][0], heights[0][1], alongX),
              Lerp(heights[1][0], heights[1][1], alongX), alongY);
}

// A map with nothing on it but its first ground
static void MapClear(Map *map, const char *name, Biome biome, int size) {
  int fileNumber = map->fileNumber;
  memset(map, 0, sizeof *map);

  map->fileNumber = fileNumber;
  snprintf(map->name, sizeof map->name, "%s", name);
  map->biome = biome;
  map->size = Clamp(size, 8, MAX_MAP_SIZE);
  memset(map->tiles, RECIPES[biome].ground, sizeof map->tiles);
  map->isChanged = true;
  MapFindBlocked(map);
}

static bool IsRoad(const Map *map, const BiomeRecipe *recipe, int col,
                   int row) {
  return MapHasTile(map, col, row) && map->tiles[row][col] >= recipe->road &&
         map->tiles[row][col] < recipe->road + 2;
}

static bool IsLiquid(const Map *map, const BiomeRecipe *recipe, int col,
                     int row) {
  return MapHasTile(map, col, row) && map->tiles[row][col] >= recipe->liquid &&
         map->tiles[row][col] < recipe->liquid + recipe->liquidCount;
}

// A village around (col, row): buildings on ground of the road's kind, and
// between them what a village has standing around
static void BuildVillage(Map *map, const BiomeRecipe *recipe, int col,
                         int row) {
  int buildingCount = 3 + Random(4);
  for (int i = 0; i < buildingCount * 3 && buildingCount > 0; i++) {
    int c = col + Random(19) - 9, r = row + Random(19) - 9;

    // Not on the road, and with a tile of room on every side
    bool hasRoom = true;
    for (int rr = r - 2; rr <= r + 1 && hasRoom; rr++)
      for (int cc = c - 2; cc <= c + 1 && hasRoom; cc++)
        hasRoom = MapHasTile(map, cc, rr) && map->holder[rr][cc] < 0 &&
                  !IsRoad(map, recipe, cc, rr);
    if (!hasRoom)
      continue;

    for (int rr = r - 2; rr <= r + 1; rr++)
      for (int cc = c - 2; cc <= c + 1; cc++)
        map->tiles[rr][cc] = (unsigned char)(recipe->road + Random(2));
    MapPlaceObject(map, recipe->building, c, r);
    buildingCount--;
  }

  for (int i = 0; i < 10; i++) {
    int c = col + Random(21) - 10, r = row + Random(21) - 10;
    if (MapHasTile(map, c, r) && !IsRoad(map, recipe, c, r) &&
        !(IsLiquid(map, recipe, c, r) && RecipeLiquidIsPond(map->biome)))
      MapPlaceObject(map, recipe->props[Random(4)], c, r);
  }
}

//------------------------------------------------------------------------------
// A city: not grown like the other maps, but laid out
//
// A walled square in the middle of fields and woods, with a gate in the
// middle of every side. Two avenues cross at a round square with a fountain;
// around it a ring street; between them narrow streets in a grid, and houses
// along all of them, with yards behind. A canal crosses the lower part, with
// a bridge wherever a street meets it. One quarter inside the ring is a
// market around a market hall and one a park, behind the square stands a
// chapel, and the corner furthest back is the castle, in a court behind a
// wall of its own. Every kind of ground has one picture only, and the houses
// stand apart: with buildings this detailed, anything more is noise.
//------------------------------------------------------------------------------

// Lays one of count grounds, from first on, on every tile of a rectangle.
// What is off the map is left out.
static void FillTiles(Map *map, int firstCol, int firstRow, int lastCol,
                      int lastRow, int first, int count) {
  for (int row = firstRow; row <= lastRow; row++)
    for (int col = firstCol; col <= lastCol; col++)
      if (MapHasTile(map, col, row))
        map->tiles[row][col] = (unsigned char)(first + Random(count));
}

static bool TileIs(const Map *map, int col, int row, int first, int count) {
  return MapHasTile(map, col, row) && map->tiles[row][col] >= first &&
         map->tiles[row][col] < first + count;
}

static bool IsStreet(const Map *map, int col, int row) {
  return TileIs(map, col, row, TILE_CITY_STREET, 2) ||
         TileIs(map, col, row, TILE_CITY_BRIDGE, 1);
}

// Whether a street runs along any side of a square of tiles x tiles tiles,
// the front one (col, row)
static bool IsBesideStreet(const Map *map, int col, int row, int tiles) {
  for (int along = -tiles + 1; along <= 0; along++)
    if (IsStreet(map, col + along, row + 1) ||
        IsStreet(map, col + along, row - tiles) ||
        IsStreet(map, col + 1, row + along) ||
        IsStreet(map, col - tiles, row + along))
      return true;
  return false;
}

// Whether something stands right next to a square of tiles x tiles tiles,
// the front one (col, row), corners included
static bool HasNeighbor(const Map *map, int col, int row, int tiles) {
  for (int r = row - tiles; r <= row + 1; r++)
    for (int c = col - tiles; c <= col + 1; c++)
      if (MapHasTile(map, c, r) && map->holder[r][c] >= 0)
        return true;
  return false;
}

// A wall around a rectangle of tiles, with a tower on every corner. Where a
// street or water crosses it there is no wall: a gate. gateCol and gateRow,
// if not negative, also leave a gate four tiles wide in the sides nearest
// the front, at that column and that row.
static void BuildWall(Map *map, int firstCol, int firstRow, int lastCol,
                      int lastRow, int gateCol, int gateRow) {
  if (lastCol - firstCol < 6 || lastRow - firstRow < 6)
    return;

  MapPlaceObject(map, OBJECT_TOWER, firstCol + 1, firstRow + 1);
  MapPlaceObject(map, OBJECT_TOWER, lastCol, firstRow + 1);
  MapPlaceObject(map, OBJECT_TOWER, firstCol + 1, lastRow);
  MapPlaceObject(map, OBJECT_TOWER, lastCol, lastRow);

  for (int row = firstRow; row <= lastRow; row++)
    for (int col = firstCol; col <= lastCol; col++) {
      bool isOnWall = (row == firstRow || row == lastRow || col == firstCol ||
                       col == lastCol);
      bool isGate = (row == lastRow && gateCol >= 0 && abs(col - gateCol) < 2) ||
                    (col == lastCol && gateRow >= 0 && abs(row - gateRow) < 2);
      if (!isOnWall || isGate || IsStreet(map, col, row) ||
          TILE_KINDS[map->tiles[row][col]].blocks)
        continue;
      // Its battlements are along its two long sides
      bool runsAlongColumns = (row == firstRow || row == lastRow);
      MapPlaceObject(map, runsAlongColumns ? OBJECT_WALL : OBJECT_WALL_ROWS,
                     col, row);
    }
}

static void MapGenerateCity(Map *map, const char *name, int size,
                            unsigned int seed) {
  MapClear(map, name, BIOME_CITY, size);
  size = map->size;
  randomState = seed;

  int middle = size / 2;
  int reach = size * 36 / 100; // from the middle to the city wall
  int ring = reach / 2;        // from the middle to the ring street
  int first = middle - reach, last = middle + reach;

  // The country around the city, and the ground inside its wall
  for (int row = 0; row < size; row++)
    for (int col = 0; col < size; col++)
      map->tiles[row][col] = (unsigned char)(
          Hills(col / 7.0f, row / 7.0f, seed + 2u) > 0.62f
              ? TILE_DARK_GRASS
              : TILE_GRASS);
  FillTiles(map, first, first, last, last, TILE_CITY_PAVING, 1);

  // Streets. The avenues run on to the edges of the map, as roads.
  FillTiles(map, middle - 2, 0, middle + 1, size - 1, TILE_CITY_STREET, 1);
  FillTiles(map, 0, middle - 2, size - 1, middle + 1, TILE_CITY_STREET, 1);
  for (int side = -1; side <= 1; side += 2) {
    // The ring, and a street along the inside of the wall
    int at = middle + side * ring;
    FillTiles(map, middle - ring - 1, at - 1, middle + ring + 1, at + 1,
              TILE_CITY_STREET, 1);
    FillTiles(map, at - 1, middle - ring - 1, at + 1, middle + ring + 1,
              TILE_CITY_STREET, 1);
    at = middle + side * (reach - 2) - (side > 0 ? 1 : 0);
    FillTiles(map, first + 1, at, last - 1, at + 1, TILE_CITY_STREET, 1);
    FillTiles(map, at, first + 1, at + 1, last - 1, TILE_CITY_STREET, 1);

    // The grid of narrow streets, where they don't run into the ring
    for (int away = 28; away < reach - 5; away += 28) {
      if (abs(away - ring) < 6)
        continue;
      at = middle + side * away;
      FillTiles(map, first + 1, at, last - 1, at + 1, TILE_CITY_STREET, 1);
      FillTiles(map, at, first + 1, at + 1, last - 1, TILE_CITY_STREET, 1);
    }
  }

  // The canal, across the whole map: a bridge where a street was
  int canal = middle + ring + (reach - ring) / 3;
  for (int row = canal; row < canal + 4; row++)
    for (int col = 0; col < size; col++)
      if (MapHasTile(map, col, row))
        map->tiles[row][col] = (unsigned char)(
            IsStreet(map, col, row) ? TILE_CITY_BRIDGE : TILE_WATER);

  MapPlaceObject(map, OBJECT_WATCHTOWER, middle - 4, canal - 1);
  MapPlaceObject(map, OBJECT_WATCHTOWER, middle + 3, canal - 1);

  // The round square in the middle, with the fountain
  int squareReach = (ring > 14) ? 10 : ring / 2;
  for (int row = middle - squareReach; row <= middle + squareReach; row++)
    for (int col = middle - squareReach; col <= middle + squareReach; col++) {
      float away = Vector2Length((Vector2){col - middle + 0.5f,
                                           row - middle + 0.5f});
      if (away <= squareReach && MapHasTile(map, col, row))
        map->tiles[row][col] = (unsigned char)TILE_CITY_PLAZA;
    }
  MapPlaceObject(map, OBJECT_FOUNTAIN, middle, middle);
  for (int cornerRow = -1; cornerRow <= 1; cornerRow += 2)
    for (int cornerCol = -1; cornerCol <= 1; cornerCol += 2) {
      int away = squareReach * 6 / 10;
      MapPlaceObject(map, OBJECT_CITY_LAMP, middle + cornerCol * away,
                     middle + cornerRow * away);
      MapPlaceObject(map, OBJECT_BENCH, middle + cornerCol * (away + 1),
                     middle + cornerRow * (away - 2));
    }

  // The chapel, on white stone of its own, behind the square
  int chapel = middle - squareReach + 1;
  FillTiles(map, chapel - 5, chapel - 5, chapel + 1, chapel + 1,
            TILE_CITY_PLAZA, 1);
  MapPlaceObject(map, OBJECT_CHAPEL, chapel, chapel);

  // The castle, in the corner furthest back: a court of white stone behind
  // its own wall, with gates towards the middle of the city
  int courtFirst = first + 7, courtLast = middle - ring - 5;
  int court = (courtFirst + courtLast) / 2;
  if (courtLast - courtFirst >= 16) {
    FillTiles(map, courtFirst, courtFirst, courtLast, courtLast,
              TILE_CITY_PLAZA, 1);
    BuildWall(map, courtFirst, courtFirst, courtLast, courtLast, court, court);

    MapPlaceObject(map, OBJECT_CASTLE, court + 2, court + 2);
    // Its guard: a hall on either side, and a watchtower in each corner of
    // the court
    MapPlaceObject(map, OBJECT_HALL, court - 7, court + 1);
    MapPlaceObject(map, OBJECT_HALL, court + 1, court - 7);
    for (int cornerRow = 0; cornerRow < 2; cornerRow++)
      for (int cornerCol = 0; cornerCol < 2; cornerCol++)
        MapPlaceObject(map, OBJECT_WATCHTOWER,
                       cornerCol ? courtLast - 3 : courtFirst + 3,
                       cornerRow ? courtLast - 3 : courtFirst + 3);

    // In front of it a fountain between two statues, and a garden on
    // either side
    MapPlaceObject(map, OBJECT_FOUNTAIN, court + 8, court + 8);
    MapPlaceObject(map, OBJECT_STATUE, court + 5, court + 10);
    MapPlaceObject(map, OBJECT_STATUE, court + 10, court + 5);
    for (int side = 0; side < 2; side++) {
      int col = side ? court + 8 : court - 9;
      int row = side ? court - 9 : court + 8;
      FillTiles(map, col - 2, row - 2, col + 2, row + 2, TILE_GRASS, 1);
      MapPlaceObject(map, OBJECT_FLOWERBED, col, row);
      for (int cornerRow = -2; cornerRow <= 2; cornerRow += 4)
        for (int cornerCol = -2; cornerCol <= 2; cornerCol += 4)
          MapPlaceObject(map, OBJECT_CYPRESS, col + cornerCol, row + cornerRow);
    }

    // A street from each of its gates to the ring
    FillTiles(map, court - 2, courtLast + 1, court + 1, middle - ring,
              TILE_CITY_STREET, 1);
    FillTiles(map, courtLast + 1, court - 2, middle - ring, court + 1,
              TILE_CITY_STREET, 1);

    // Gardens along the inside of its wall, in front and at the sides
    for (int along = courtFirst + 3; along <= courtLast - 3; along++) {
      if (abs(along - court) < 3)
        continue;
      for (int side = 0; side < 2; side++) {
        int col = side ? along : courtLast - 3;
        int row = side ? courtLast - 3 : along;
        FillTiles(map, col - (side ? 0 : 1), row - (side ? 1 : 0), col, row,
                  TILE_GRASS, 1);
        if (along % 3 == 0)
          MapPlaceObject(map, OBJECT_CYPRESS, col, row);
        else if (along % 3 == 1)
          MapPlaceObject(map, OBJECT_FLOWERBED, col, row);
      }
    }
  }

  // The market, in the quarter nearest the front: stalls in rows
  int quarterFirst = middle + 7, quarterLast = middle + ring - 4;
  if (quarterLast - quarterFirst >= 8) {
    static const int goods[4] = {OBJECT_CITY_CRATES, OBJECT_CITY_BARRELS,
                                 OBJECT_HAY_CART, OBJECT_CITY_CRATE};
    FillTiles(map, quarterFirst, quarterFirst, quarterLast, quarterLast,
              TILE_CITY_PLAZA, 1);
    int hall = (quarterFirst + quarterLast) / 2 + 2;
    MapPlaceObject(map, OBJECT_MARKET_HALL, hall, hall);
    for (int row = quarterFirst + 3; row < quarterLast - 1; row += 5)
      for (int col = quarterFirst + 3; col < quarterLast - 1; col += 5) {
        if (Chance(60))
          MapPlaceObject(map, OBJECT_CITY_STALL, col, row);
        if (Chance(20))
          MapPlaceObject(map, goods[Random(4)], col - 1, row);
      }
  }

  // The park, in the quarter to the right: grass and trees around a statue
  int parkFirstRow = middle - ring + 4, parkLastRow = middle - 8;
  if (parkLastRow - parkFirstRow >= 8) {
    int parkCol = (quarterFirst + quarterLast) / 2;
    int parkRow = (parkFirstRow + parkLastRow) / 2;
    static const int plants[4] = {OBJECT_CITY_TREE, OBJECT_CITY_TREE,
                                  OBJECT_CYPRESS, OBJECT_CITY_SHRUB};
    FillTiles(map, quarterFirst, parkFirstRow, quarterLast, parkLastRow,
              TILE_GRASS, 1);
    FillTiles(map, parkCol - 1, parkFirstRow, parkCol, parkLastRow,
              TILE_CITY_PAVING, 1);
    FillTiles(map, quarterFirst, parkRow - 1, quarterLast, parkRow,
              TILE_CITY_PAVING, 1);
    FillTiles(map, parkCol - 3, parkRow - 3, parkCol + 2, parkRow + 2,
              TILE_CITY_PLAZA, 1);
    MapPlaceObject(map, OBJECT_STATUE, parkCol, parkRow);

    for (int row = parkFirstRow; row <= parkLastRow; row++)
      for (int col = quarterFirst; col <= quarterLast; col++) {
        if (!TileIs(map, col, row, TILE_GRASS, 6))
          continue;
        if (Chance(7))
          MapPlaceObject(map, plants[Random(4)], col, row);
        else if (Chance(1))
          MapPlaceObject(map, Chance(60) ? OBJECT_FLOWERBED : OBJECT_BENCH,
                         col, row);
      }
  }

  // Lamps along both avenues
  for (int along = first + 6; along < last - 3; along += 16)
    for (int side = 0; side < 2; side++) {
      int beside = side ? middle + 2 : middle - 3;
      if (TileIs(map, beside, along, TILE_CITY_PAVING, 2))
        MapPlaceObject(map, OBJECT_CITY_LAMP, beside, along);
      if (TileIs(map, along, beside, TILE_CITY_PAVING, 2))
        MapPlaceObject(map, OBJECT_CITY_LAMP, along, beside);
    }

  // The city wall: towers beside the gates and along it, then the wall
  for (int along = first; along <= last; along += 2 * reach)
    for (int side = -1; side <= 1; side += 2) {
      MapPlaceObject(map, OBJECT_TOWER, middle + (side < 0 ? -3 : 3), along + 1);
      MapPlaceObject(map, OBJECT_TOWER, along + 1, middle + (side < 0 ? -3 : 3));
      for (int away = 24; away < reach - 8; away += 24) {
        MapPlaceObject(map, OBJECT_TOWER, middle + side * away, along + 1);
        MapPlaceObject(map, OBJECT_TOWER, along + 1, middle + side * away);
      }
    }
  BuildWall(map, first, first, last, last, -1, -1);

  // Houses along the streets, each standing on its own with a tile
  // between it and the next; now and then a bigger building
  static const int bigHouses[3] = {OBJECT_HALL, OBJECT_INN, OBJECT_MANOR};
  for (int row = first + 3; row <= last - 2; row++)
    for (int col = first + 3; col <= last - 2; col++) {
      int kind = Chance(10) ? bigHouses[Random(3)]
                            : OBJECT_HOUSE + Random(CITY_HOUSE_COUNT);
      int tiles = OBJECT_KINDS[kind].tiles;
      if (!TileIs(map, col, row, TILE_CITY_PAVING, 2))
        continue;

      bool fits = MapObjectFits(map, kind, col, row) &&
                  IsBesideStreet(map, col, row, tiles) &&
                  !HasNeighbor(map, col, row, tiles);
      for (int r = row - tiles + 1; r <= row && fits; r++)
        for (int c = col - tiles + 1; c <= col && fits; c++)
          fits = TileIs(map, c, r, TILE_CITY_PAVING, 2);
      if (fits)
        MapPlaceObject(map, kind, col, row);
    }

  // Yards: the paving that is left behind the houses turns to grass, with
  // a tree here and there
  for (int row = first + 1; row < last; row++)
    for (int col = first + 1; col < last; col++) {
      if (!TileIs(map, col, row, TILE_CITY_PAVING, 2) ||
          map->holder[row][col] >= 0 || IsBesideStreet(map, col, row, 1))
        continue;
      map->tiles[row][col] = (unsigned char)TILE_GRASS;
      if (Chance(3))
        MapPlaceObject(map, OBJECT_CITY_TREE, col, row);
    }

  // The country: woods, thick along the edges of the map
  for (int row = 0; row < size; row++)
    for (int col = 0; col < size; col++) {
      bool isInside = col >= first - 2 && col <= last + 2 && row >= first - 2 &&
                      row <= last + 2;
      if (isInside || !TileIs(map, col, row, TILE_GRASS, 8))
        continue;

      int fromEdge = (int)fminf(fminf(col, row),
                                fminf(size - 1 - col, size - 1 - row));
      float wood = Hills(col / 16.0f, row / 16.0f, seed + 3u);
      int treePercent = (fromEdge == 0)   ? 70
                        : (fromEdge == 1) ? 30
                        : (wood > 0.6f)   ? 25
                        : (wood > 0.5f)   ? 8
                                          : 1;
      if (Chance(treePercent))
        MapPlaceObject(map, Chance(50) ? OBJECT_OAK : OBJECT_PINE, col, row);
      else if (fromEdge > 1 && Chance(1))
        MapPlaceObject(map, OBJECT_BUSH, col, row);
    }

  map->isChanged = true;
}

// Fills a map in the way of its biome: ground with patches and ponds, two
// roads that cross in the middle with villages along them, woods, and plants
// and objects all over. The very middle stays clear, for whoever arrives.
static void MapGenerate(Map *map, const char *name, Biome biome, int size,
                        unsigned int seed) {
  if (biome == BIOME_CITY) {
    MapGenerateCity(map, name, size, seed);
    return;
  }

  const BiomeRecipe *recipe = &RECIPES[biome];
  MapClear(map, name, biome, size);
  size = map->size;
  randomState = seed;
  int middle = size / 2;

  // Ground: ponds on the highest hills of one set, patches on another
  float pondLevel = 1.0f - recipe->liquidPercent / 45.0f;
  for (int row = 0; row < size; row++)
    for (int col = 0; col < size; col++) {
      bool isMiddle = abs(col - middle) <= 5 && abs(row - middle) <= 5;
      int ground = recipe->ground + Random(recipe->groundCount);

      if (Hills(col / 7.0f, row / 7.0f, seed + 2u) > 0.62f)
        ground = recipe->patches + Random(recipe->patchCount);
      if (!isMiddle && Hills(col / 13.0f, row / 13.0f, seed + 1u) > pondLevel)
        ground = recipe->liquid + Random(recipe->liquidCount);
      map->tiles[row][col] = (unsigned char)ground;
    }

  // Two roads, two tiles wide, wandering a little: one along the columns
  // and one along the rows, both through the middle
  int roadRow = middle, roadCol = middle;
  for (int along = 0; along < size; along++) {
    bool isNearMiddle = abs(along - middle) < 6;
    if (along % 4 == 0 && !isNearMiddle) {
      roadRow = Clamp(roadRow + Random(3) - 1, middle - size / 8, middle + size / 8);
      roadCol = Clamp(roadCol + Random(3) - 1, middle - size / 8, middle + size / 8);
    }
    if (isNearMiddle)
      roadRow = roadCol = middle;

    for (int side = 0; side < 2; side++) {
      if (MapHasTile(map, along, roadRow + side))
        map->tiles[roadRow + side][along] =
            (unsigned char)(recipe->road + Random(2));
      // A small map has one road only
      if (size >= 48 && MapHasTile(map, roadCol + side, along))
        map->tiles[along][roadCol + side] =
            (unsigned char)(recipe->road + Random(2));
    }
  }

  // Villages: one near the middle and one every so often along the roads,
  // wherever the road happens to be there
  BuildVillage(map, recipe, middle, middle - 8);
  for (int along = 20; along < size - 12; along += 44) {
    if (abs(along - middle) < 24)
      continue;
    for (int across = 2; across < size - 2; across++) {
      if (IsRoad(map, recipe, along, across) && abs(across - middle) <= size / 8 + 1) {
        BuildVillage(map, recipe, along, across);
        break;
      }
    }
    for (int across = 2; size >= 48 && across < size - 2; across++) {
      if (IsRoad(map, recipe, across, along) && abs(across - middle) <= size / 8 + 1) {
        BuildVillage(map, recipe, across, along);
        break;
      }
    }
  }

  // Plants and objects: thick along the edges and in the woods, thin
  // everywhere else
  for (int row = 0; row < size; row++)
    for (int col = 0; col < size; col++) {
      int fromEdge = (int)fminf(fminf(col, row),
                                fminf(size - 1 - col, size - 1 - row));
      bool isMiddle = abs(col - middle) <= 3 && abs(row - middle) <= 3;
      bool isLiquid = IsLiquid(map, recipe, col, row);
      if (isMiddle || IsRoad(map, recipe, col, row) ||
          (isLiquid && RecipeLiquidIsPond(biome)))
        continue;

      float wood = Hills(col / 16.0f, row / 16.0f, seed + 3u);
      int treePercent = (fromEdge == 0)   ? 70
                        : (fromEdge == 1) ? 30
                        : (wood > 0.66f)  ? 30
                        : (wood > 0.55f)  ? 10
                                          : 1;
      if (Chance(treePercent))
        MapPlaceObject(map, recipe->trees[Random(2)], col, row);
      else if (fromEdge > 1 && !isLiquid && Chance(recipe->scatterPercent))
        MapPlaceObject(map, recipe->scattered[Random(8)], col, row);
    }

  map->isChanged = true;
}

// Reads every map in the maps directory. If there is none, makes the five
// maps the program starts with, one per biome.
static void LoadAllMaps(void) {
  mapCount = 0;

  if (DirectoryExists(MAPS_DIRECTORY)) {
    FilePathList files = LoadDirectoryFilesEx(MAPS_DIRECTORY, ".map", false);
    // In the order of their numbers, whatever order the directory gives
    for (int number = 0; number < 1000 && mapCount < MAX_MAPS; number++) {
      const char *wanted = TextFormat("map_%03d", number);
      for (unsigned int i = 0; i < files.count; i++)
        if (strcmp(GetFileNameWithoutExt(files.paths[i]), wanted) == 0 &&
            MapLoad(&maps[mapCount], files.paths[i], number))
          mapCount++;
    }
    UnloadDirectoryFiles(files);
  }

  if (mapCount > 0)
    return;

  static const char *names[BIOME_COUNT] = {"Greenwood", "Sunscorch Dunes",
                                           "Frostvale", "Emberdeep",
                                           "Capital"};
  for (int biome = 0; biome < BIOME_COUNT; biome++) {
    maps[biome].fileNumber = biome;
    MapGenerate(&maps[biome], names[biome], (Biome)biome, DEFAULT_MAP_SIZE,
                1000u + (unsigned int)biome * 77u);
    MapSave(&maps[biome]);
  }
  mapCount = BIOME_COUNT;
}

//------------------------------------------------------------------------------
// Where things are
//
// A place on a map is a column and a row, with fractions: tile (col, row)
// goes from (col, row) to (col + 1, row + 1). On screen, columns run down
// and to the right, rows down and to the left.
//------------------------------------------------------------------------------
static Vector2 CellToWorld(Vector2 cell) {
  return (Vector2){(cell.x - cell.y) * TILE_HALF_WIDTH,
                   (cell.x + cell.y) * TILE_HALF_HEIGHT};
}

static Vector2 WorldToCell(Vector2 world) {
  float across = world.x / TILE_HALF_WIDTH, down = world.y / TILE_HALF_HEIGHT;
  return (Vector2){(down + across) / 2.0f, (down - across) / 2.0f};
}

// A movement on screen (x right, y down), as a movement on the map
static Vector2 ScreenDirectionToCells(Vector2 direction) {
  return (Vector2){direction.x + direction.y, direction.y - direction.x};
}

//------------------------------------------------------------------------------
// What moves: the player and the monsters
//------------------------------------------------------------------------------
// It takes up a square this far around where it stands, in tiles
#define MOVER_REACH 0.3f

// What a mover is doing. Each has its own animation.
typedef enum {
  ACT_STAND = 0,
  ACT_WALK,
  ACT_ATTACK, // ends when its animation does
  ACT_HURT,   // staggering from a blow; ends by itself
  ACT_ROLL,   // the player only; ends when its animation does
  ACT_DEAD    // monsters only; stays that way
} Act;

typedef struct {
  Vector2 cell;   // where it stands on the map
  Vector2 facing; // on screen: x is -1, 0 or 1, y is -1, 0 or 1
  Act act;
  float actSeconds; // for how long it has been doing that

  // True only on the one frame in which an attack lands its blow
  bool isStriking;

  // A roll in progress: the whole way it covers, in tiles, and how much of
  // it is done, 0 (just started) .. 1 (over)
  Vector2 rollTravel;
  float rollProgress;

  Vector2 push; // a blow sends it sliding this fast, in tiles a second

  // For monsters: blows they can still take, time before they may attack
  // again, and where they wander: the way they want to go, on screen
  // ((0, 0) = stand), and for how long still
  int health;
  float restSeconds;
  Vector2 wish;
  float wishSeconds;
} Mover;

// Does something else, from the start of its animation. Asking for what it
// is doing already changes nothing.
static void MoverDo(Mover *mover, Act act) {
  if (mover->act == act)
    return;
  mover->act = act;
  mover->actSeconds = 0.0f;
}

// Whether a mover can stand at cell: none of the tiles it reaches is blocked
static bool CanStandAt(const Map *map, Vector2 cell) {
  for (int cornerRow = -1; cornerRow <= 1; cornerRow += 2)
    for (int cornerCol = -1; cornerCol <= 1; cornerCol += 2)
      if (MapBlocks(map, (int)floorf(cell.x + cornerCol * MOVER_REACH),
                    (int)floorf(cell.y + cornerRow * MOVER_REACH)))
        return false;
  return true;
}

// Moves a mover by step, in tiles. It stops at, and slides along, the tiles
// it can't walk on. Returns false if it couldn't move at all.
static bool MoverStep(Mover *mover, const Map *map, Vector2 step) {
  bool hasMoved = false;

  // Columns and rows on their own, so that it slides along what is in the way
  Vector2 alongColumns = {mover->cell.x + step.x, mover->cell.y};
  if (step.x != 0.0f && CanStandAt(map, alongColumns)) {
    mover->cell = alongColumns;
    hasMoved = true;
  }
  Vector2 alongRows = {mover->cell.x, mover->cell.y + step.y};
  if (step.y != 0.0f && CanStandAt(map, alongRows)) {
    mover->cell = alongRows;
    hasMoved = true;
  }
  return hasMoved;
}

// Walks a mover the way direction points on screen, at speed tiles a
// second, turning it that way. Returns false if it couldn't move at all.
static bool MoverWalk(Mover *mover, const Map *map, Vector2 direction,
                      float speed) {
  Vector2 step = Vector2Scale(
      Vector2Normalize(ScreenDirectionToCells(direction)),
      speed * GetFrameTime());
  bool hasMoved = MoverStep(mover, map, step);

  mover->facing = direction;
  MoverDo(mover, hasMoved ? ACT_WALK : ACT_STAND);
  return hasMoved;
}

// Puts a mover that stands where it can't on the nearest tile where it can:
// after the map changed under it, or when it arrives on a map
static void MoverFindRoom(Mover *mover, const Map *map) {
  if (CanStandAt(map, mover->cell))
    return;

  int col = (int)floorf(mover->cell.x), row = (int)floorf(mover->cell.y);
  for (int distance = 0; distance < 2 * MAX_MAP_SIZE; distance++)
    for (int r = row - distance; r <= row + distance; r++) {
      // Only the ring this far away: the tiles inside it were looked at
      bool isEndRow = (abs(r - row) == distance);
      for (int c = col - distance; c <= col + distance;
           c += (isEndRow || distance == 0) ? 1 : 2 * distance)
        if (!MapBlocks(map, c, r)) {
          mover->cell = (Vector2){c + 0.5f, r + 0.5f};
          return;
        }
    }
}

// The frame of its animation a mover is on, when each lasts frameSeconds
static int MoverFrame(const Mover *mover, float frameSeconds) {
  return (int)(mover->actSeconds / frameSeconds);
}

// Whether a mover's animation reached frame during the last game frame
static bool ReachedFrame(const Mover *mover, float secondsBefore, int frame,
                         float frameSeconds) {
  float frameStart = frame * frameSeconds;
  return secondsBefore < frameStart && mover->actSeconds >= frameStart;
}

//------------------------------------------------------------------------------
// Blows
//
// An attack reaches the tile the attacker stands on and a funnel of tiles in
// front of it: row after row, each wider than the last, 3 tiles, then 5, and
// so on.
//------------------------------------------------------------------------------
#define PLAYER_ATTACK_REACH 1  // rows of tiles in front of it
#define MONSTER_ATTACK_REACH 2

// Laid over the tiles an attack reaches: a subtle gray for the player's, a
// light red for a monster's
#define ATTACK_SHADE_COLOR ((Color){200, 200, 200, 70})
#define MONSTER_ATTACK_SHADE_COLOR ((Color){255, 95, 95, 90})

// The way to the next tile in front of something facing a direction on
// screen: -1, 0 or 1 along the columns (x) and the rows (y). Straight left,
// right, up or down on screen is the tile touching by a corner; a diagonal
// is the tile touching by a side.
static Vector2 FrontTile(Vector2 facing) {
  Vector2 cells = ScreenDirectionToCells(facing);
  return (Vector2){(float)((cells.x > 0) - (cells.x < 0)),
                   (float)((cells.y > 0) - (cells.y < 0))};
}

// Whether the tile (col, row) is reached by an attack from the tile
// (fromCol, fromRow) facing a direction on screen
static bool TileInFunnel(int fromCol, int fromRow, Vector2 facing, int reach,
                         int col, int row) {
  Vector2 front = FrontTile(facing);
  int frontCol = (int)front.x, frontRow = (int)front.y;
  int awayCol = col - fromCol, awayRow = row - fromRow;

  if (awayCol == 0 && awayRow == 0)
    return true;
  if (frontCol == 0 && frontRow == 0)
    return false;

  // How far in front it is, and how far to the side
  int ahead, aside;
  if (frontCol != 0 && frontRow != 0) {
    // Towards a corner: the tiles of a row lie on two sides of a square
    if (awayCol * frontCol < 0 || awayRow * frontRow < 0)
      return false;
    ahead = (abs(awayCol) > abs(awayRow)) ? abs(awayCol) : abs(awayRow);
    aside = ahead - ((abs(awayCol) < abs(awayRow)) ? abs(awayCol) : abs(awayRow));
  } else {
    ahead = awayCol * frontCol + awayRow * frontRow;
    aside = abs(awayCol * frontRow) + abs(awayRow * frontCol);
  }
  return ahead >= 1 && ahead <= reach && aside <= ahead;
}

static bool MoverReaches(const Mover *attacker, int reach,
                         const Mover *target) {
  return TileInFunnel((int)floorf(attacker->cell.x),
                      (int)floorf(attacker->cell.y), attacker->facing, reach,
                      (int)floorf(target->cell.x), (int)floorf(target->cell.y));
}

//------------------------------------------------------------------------------
// The player
//
// resources/characters/assassin-walk.png has a row per direction (down, down
// and sideways, sideways, up and sideways, up; left is mirrored) and a
// column per frame: standing, then walking, hurt, attacking and rolling.
//------------------------------------------------------------------------------
#define PLAYER_SHEET_COLUMNS 28
#define PLAYER_SHEET_ROWS 5
#define PLAYER_WALK_FIRST_COLUMN 1
#define PLAYER_HURT_FIRST_COLUMN 9
#define PLAYER_ATTACK_FIRST_COLUMN 12
#define PLAYER_ROLL_FIRST_COLUMN 20
#define PLAYER_ROLL_FRAMES 8
#define PLAYER_WALK_FRAME_SECONDS (5.0f / 60.0f)
#define PLAYER_HURT_FRAME_SECONDS (8.0f / 60.0f)
#define PLAYER_ATTACK_FRAME_SECONDS (4.0f / 60.0f)
#define PLAYER_ROLL_FRAME_SECONDS (4.0f / 60.0f)
// The blow lands when the attack reaches this frame (0 = its first)
#define PLAYER_STRIKE_FRAME 4

#define PLAYER_TILE_WIDTHS 1.5f  // a frame is drawn this many tiles wide
#define PLAYER_FEET_HEIGHT 0.93f // where the feet are, down the frame
#define PLAYER_SPEED 4.0f        // tiles a second

#define ROLL_TILES 2.0f // how far a roll goes, in tiles
// Blows pass the player by until this much of the roll is done (0 .. 1)
#define ROLL_UNHITTABLE_PART 0.5f

#define HIT_PUSH_SPEED 5.0f // tiles a second, at the start of the slide
#define HURT_FRICTION 0.95f // share of that speed kept each 1/60 second

#define ATTACK_KEY KEY_A
#define ROLL_KEY KEY_SPACE
#define SWITCH_WEAPON_KEY KEY_S

//------------------------------------------------------------------------------
// The weapon in the player's hand: resources/characters/weapons.png and
// where the hand is in every frame, as in the tileset project's weapon.c
//------------------------------------------------------------------------------
typedef enum {
  WEAPON_SWORD = 0,
  WEAPON_DAGGER,
  WEAPON_AXE,
  WEAPON_KATAR,
  WEAPON_KIND_COUNT
} WeaponKind;

// A weapon picture is drawn this many times as big as the player's frames
#define SHEET_SCALE 2.0f

// One weapon's picture
typedef struct {
  Rectangle source; // where it is in the image
  Vector2 grip;     // where the hand holds it, from the picture's corner
  float angle;      // which way it points in the picture, from the grip:
                    // degrees clockwise from "to the right"
  Rectangle sweep;  // the picture of the sweep of its blow
} WeaponPicture;

#define SWORD_SWEEP {120, 2, 90, 49}
#define KATAR_SWEEP {212, 2, 90, 54}

static const WeaponPicture WEAPON_PICTURES[WEAPON_KIND_COUNT] = {
    [WEAPON_SWORD] = {{2, 2, 39, 17}, {3, 8}, 0.0f, SWORD_SWEEP},
    [WEAPON_DAGGER] = {{43, 2, 20, 12}, {2, 6}, 0.0f, SWORD_SWEEP},
    [WEAPON_AXE] = {{65, 2, 24, 34}, {19, 4}, 118.0f, SWORD_SWEEP},
    [WEAPON_KATAR] = {{91, 2, 27, 26}, {21, 6}, 136.0f, KATAR_SWEEP},
};

// In both sweep pictures the curve bulges this way: down and to the left
#define SWEEP_PICTURE_ANGLE 135.0f

//------------------------------------------------------------------------------
// Where the hand is in the player's frames, and which way the weapon points
// there. Read off the player's sprite sheet by eye: positions are in pixels
// of a frame as it is in the sheet, facing right; angles are degrees
// clockwise from "to the right".
//------------------------------------------------------------------------------
typedef struct {
  float x, y;
  float angle;
} Hold;

// The player's sheet has five rows, one per direction
#define DIRECTION_ROW_COUNT 5
// Rows from this one on show the player from behind
#define FIRST_BACK_ROW 3

#define WALK_FRAME_COUNT 8
#define HURT_FRAME_COUNT 3
#define ATTACK_FRAME_COUNT 8

// Standing and walking, the weapon is carried low in the hand that hangs at
// the player's side while it walks, its point forward and down. That is the
// hand on the right of the picture seen straight from the front, and the one
// on the left seen straight from behind: the other one is up at the chest.

// Standing: the arm hangs still
static const Hold IDLE_HOLDS[DIRECTION_ROW_COUNT] = {
    {127, 105, 57}, {73, 108, 50}, {94, 110, 45},
    {121, 107, 55}, {65, 106, 115},
};

// Walking: the hand swings with the arm, one hold per frame, and the weapon
// tips a little with it
static const Hold WALK_HOLDS[DIRECTION_ROW_COUNT][WALK_FRAME_COUNT] = {
    {{128, 113, 52}, {125, 112, 55}, {118, 104, 62}, {128, 101, 52},
     {127, 113, 53}, {121, 116, 59}, {114, 117, 66}, {122, 105, 58}},
    {{69, 117, 52}, {68, 116, 54}, {68, 117, 54}, {68, 109, 54},
     {70, 113, 51}, {74, 121, 46}, {82, 125, 37}, {72, 117, 49}},
    {{95, 118, 45}, {90, 119, 50}, {84, 124, 56}, {88, 120, 52},
     {95, 115, 45}, {99, 117, 41}, {107, 119, 33}, {100, 124, 40}},
    {{123, 115, 54}, {118, 113, 59}, {110, 125, 67}, {120, 126, 57},
     {123, 115, 54}, {129, 109, 48}, {124, 116, 53}, {128, 119, 49}},
    {{65, 109, 116}, {68, 108, 117}, {74, 114, 114}, {70, 126, 108},
     {64, 108, 117}, {65, 105, 118}, {67, 108, 117}, {68, 122, 110}},
};

// Hurt and attack have one set of pictures from the front and one from behind
static const Hold HURT_HOLDS[2][HURT_FRAME_COUNT] = {
    {{124, 138, 90}, {126, 160, 60}, {129, 92, -40}},
    {{140, 114, 90}, {61, 91, 180}, {131, 111, 90}},
};

// The attack: the weapon is drawn back, cuts down in front, and ends up
// raised
static const Hold ATTACK_HOLDS[2][ATTACK_FRAME_COUNT] = {
    {{106, 62, -120}, {122, 104, -60}, {122, 104, -60}, {124, 84, 15},
     {124, 84, 30}, {124, 84, 45}, {118, 36, -80}, {118, 36, -80}},
    {{104, 88, -60}, {118, 82, -30}, {118, 82, -30}, {148, 92, 25},
     {148, 92, 25}, {148, 92, 25}, {58, 58, -155}, {58, 58, -155}},
};

//------------------------------------------------------------------------------
// The sweep of the blow
//------------------------------------------------------------------------------
// Shown on these frames of the attack, around the one on which the blow
// lands, fading out
#define SWEEP_FIRST_FRAME 3
#define SWEEP_FRAME_COUNT 3
static const float SWEEP_OPACITIES[SWEEP_FRAME_COUNT] = {0.9f, 0.7f, 0.4f};

// Its middle is this far in front of the player, in tiles (footprints), and
// this high above the ground, in footprint heights
#define SWEEP_DISTANCE 0.75f
#define SWEEP_HEIGHT 1.1f

// The row of the player's sheet for the way it faces
static int PlayerSheetRow(const Mover *player) {
  if (player->facing.y > 0)
    return (player->facing.x == 0) ? 0 : 1;
  if (player->facing.y < 0)
    return (player->facing.x == 0) ? 4 : 3;
  return 2; // sideways
}

// The frame of its animation the player is on, 0 = the first
static int PlayerFrame(const Mover *player) {
  switch (player->act) {
  case ACT_WALK:
    return MoverFrame(player, PLAYER_WALK_FRAME_SECONDS) % WALK_FRAME_COUNT;
  case ACT_HURT:
    return (int)Clamp(MoverFrame(player, PLAYER_HURT_FRAME_SECONDS), 0,
                      HURT_FRAME_COUNT - 1);
  case ACT_ATTACK:
    return (int)Clamp(MoverFrame(player, PLAYER_ATTACK_FRAME_SECONDS), 0,
                      ATTACK_FRAME_COUNT - 1);
  case ACT_ROLL:
    return (int)Clamp(MoverFrame(player, PLAYER_ROLL_FRAME_SECONDS), 0,
                      PLAYER_ROLL_FRAMES - 1);
  default:
    return 0;
  }
}

// Size on screen of one pixel of the player's sheet
static float PlayerScale(Texture2D sheet) {
  return 2.0f * TILE_HALF_WIDTH * PLAYER_TILE_WIDTHS * PLAYER_SHEET_COLUMNS /
         (float)sheet.width;
}

static void DrawWeapon(const Mover *player, Texture2D playerSheet,
                       Texture2D weapons, WeaponKind kind) {
  int row = PlayerSheetRow(player);
  int view = (row >= FIRST_BACK_ROW) ? 1 : 0;
  int frame = PlayerFrame(player);
  Hold hold;

  switch (player->act) {
  case ACT_STAND:
    hold = IDLE_HOLDS[row];
    break;
  case ACT_WALK:
    hold = WALK_HOLDS[row][frame];
    break;
  case ACT_HURT:
    hold = HURT_HOLDS[view][frame];
    break;
  case ACT_ATTACK:
    hold = ATTACK_HOLDS[view][frame];
    break;
  default: // rolling: tucked away
    return;
  }

  const WeaponPicture *picture = &WEAPON_PICTURES[kind];
  float playerScale = PlayerScale(playerSheet);
  float scale = playerScale * SHEET_SCALE;
  float side = (player->facing.x < 0) ? -1.0f : 1.0f;
  float frameWidth = (float)playerSheet.width / PLAYER_SHEET_COLUMNS;
  float frameHeight = (float)playerSheet.height / PLAYER_SHEET_ROWS;
  Vector2 feet = CellToWorld(player->cell);

  // The hand, from where it is in the frame: the frame stands with its feet
  // on the player's place, and is mirrored when the player faces left
  Vector2 hand = {
      feet.x + (hold.x - frameWidth / 2) * side * playerScale,
      feet.y + (hold.y - frameHeight * PLAYER_FEET_HEIGHT) * playerScale};

  // Turned around the grip, which sits on the hand, until it points the way
  // the hold says. Mirrored, it turns the other way around.
  Rectangle source = picture->source;
  Vector2 grip = Vector2Scale(picture->grip, scale);
  float rotation = hold.angle - picture->angle;
  if (side < 0) {
    source.width = -source.width;
    grip.x = picture->source.width * scale - grip.x;
    rotation = -rotation;
  }
  DrawTexturePro(weapons, source,
                 (Rectangle){hand.x, hand.y, picture->source.width * scale,
                             picture->source.height * scale},
                 grip, rotation, WHITE);

  // The sweep of the blow, around the frame on which it lands
  int sweepFrame = frame - SWEEP_FIRST_FRAME;
  if (player->act != ACT_ATTACK || sweepFrame < 0 ||
      sweepFrame >= SWEEP_FRAME_COUNT)
    return;

  // One tile the way the player faces, on screen
  bool isDiagonal = (player->facing.x != 0.0f && player->facing.y != 0.0f);
  float tileStep = isDiagonal ? 1.0f : 2.0f;
  Vector2 forward = {player->facing.x * TILE_HALF_WIDTH * tileStep,
                     player->facing.y * TILE_HALF_HEIGHT * tileStep};
  Rectangle sweep = picture->sweep;
  Rectangle destination = {
      feet.x + forward.x * SWEEP_DISTANCE,
      feet.y + forward.y * SWEEP_DISTANCE -
          2.0f * TILE_HALF_HEIGHT * SWEEP_HEIGHT,
      sweep.width * scale, sweep.height * scale};

  DrawTexturePro(weapons, sweep, destination,
                 (Vector2){destination.width / 2, destination.height / 2},
                 atan2f(forward.y, forward.x) * RAD2DEG - SWEEP_PICTURE_ANGLE,
                 Fade(WHITE, SWEEP_OPACITIES[sweepFrame]));
}

static void DrawPlayer(const Mover *player, Texture2D sheet, Texture2D weapons,
                       WeaponKind weaponKind) {
  static const int firstColumns[] = {
      [ACT_STAND] = 0,
      [ACT_WALK] = PLAYER_WALK_FIRST_COLUMN,
      [ACT_ATTACK] = PLAYER_ATTACK_FIRST_COLUMN,
      [ACT_HURT] = PLAYER_HURT_FIRST_COLUMN,
      [ACT_ROLL] = PLAYER_ROLL_FIRST_COLUMN,
      [ACT_DEAD] = 0,
  };
  float frameWidth = (float)sheet.width / PLAYER_SHEET_COLUMNS;
  float frameHeight = (float)sheet.height / PLAYER_SHEET_ROWS;
  int column = firstColumns[player->act] + PlayerFrame(player);

  float side = (player->facing.x < 0) ? -1.0f : 1.0f;
  float width = frameWidth * PlayerScale(sheet);
  float height = frameHeight * PlayerScale(sheet);
  Vector2 feet = CellToWorld(player->cell);

  DrawTexturePro(sheet,
                 (Rectangle){column * frameWidth,
                             PlayerSheetRow(player) * frameHeight,
                             frameWidth * side, frameHeight},
                 (Rectangle){feet.x, feet.y, width, height},
                 (Vector2){width / 2, height * PLAYER_FEET_HEIGHT}, 0.0f,
                 WHITE);
  DrawWeapon(player, sheet, weapons, weaponKind);
}

// A mover takes a blow struck from the place from: it staggers, and slides
// away from there at pushSpeed tiles a second. Does nothing to one that is
// staggering already or dead, or to the player during the first half of a
// roll, when blows pass it by.
static void MoverHit(Mover *mover, Vector2 from, float pushSpeed) {
  if (mover->act == ACT_HURT || mover->act == ACT_DEAD)
    return;
  if (mover->act == ACT_ROLL && mover->rollProgress < ROLL_UNHITTABLE_PART)
    return;

  // Away from the blow; struck from its own spot, the way it isn't facing
  Vector2 away = Vector2Subtract(mover->cell, from);
  if (Vector2Length(away) < 0.001f)
    away = Vector2Negate(FrontTile(mover->facing));
  mover->push = Vector2Scale(Vector2Normalize(away), pushSpeed);

  mover->act = ACT_HURT; // also from the start if it was hurt before
  mover->actSeconds = 0.0f;
}

// Makes the player act for one game frame: the arrow keys walk, and
// ATTACK_KEY and ROLL_KEY start an attack and a roll, which play to their
// end and can't be steered. A roll covers ROLL_TILES tiles the way the
// player faces, stopped short by whatever can't be walked on.
static void PlayerUpdate(Mover *player, const Map *map) {
  float secondsBefore = player->actSeconds;
  player->actSeconds += GetFrameTime();
  player->isStriking = false;

  switch (player->act) {
  case ACT_ATTACK:
    player->isStriking = ReachedFrame(player, secondsBefore, PLAYER_STRIKE_FRAME,
                                      PLAYER_ATTACK_FRAME_SECONDS);
    if (MoverFrame(player, PLAYER_ATTACK_FRAME_SECONDS) >= ATTACK_FRAME_COUNT)
      MoverDo(player, ACT_STAND);
    return;

  case ACT_ROLL: {
    // As far as the animation got, so that the roll covers its whole way
    // exactly when the animation ends
    float progress =
        fminf(1.0f, player->actSeconds /
                        (PLAYER_ROLL_FRAMES * PLAYER_ROLL_FRAME_SECONDS));
    MoverStep(player, map,
              Vector2Scale(player->rollTravel, progress - player->rollProgress));
    player->rollProgress = progress;
    if (progress >= 1.0f)
      MoverDo(player, ACT_STAND);
    return;
  }

  case ACT_HURT:
    MoverStep(player, map, Vector2Scale(player->push, GetFrameTime()));
    player->push = Vector2Scale(player->push,
                                powf(HURT_FRICTION, GetFrameTime() * 60.0f));
    if (MoverFrame(player, PLAYER_HURT_FRAME_SECONDS) >= HURT_FRAME_COUNT)
      MoverDo(player, ACT_STAND);
    return;

  default:
    break;
  }

  Vector2 arrows = {(float)(IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT)),
                    (float)(IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP))};
  bool hasDirection = (arrows.x != 0.0f || arrows.y != 0.0f);

  // Turning comes first, so an attack or a roll goes the way the keys say
  if (hasDirection)
    player->facing = arrows;

  if (IsKeyPressed(ROLL_KEY)) {
    MoverDo(player, ACT_ROLL);
    player->rollTravel = Vector2Scale(FrontTile(player->facing), ROLL_TILES);
    player->rollProgress = 0.0f;
  } else if (IsKeyPressed(ATTACK_KEY)) {
    MoverDo(player, ACT_ATTACK);
  } else if (hasDirection) {
    MoverWalk(player, map, arrows, PLAYER_SPEED);
  } else {
    MoverDo(player, ACT_STAND);
  }
}

//------------------------------------------------------------------------------
// The monsters
//
// resources/characters/undead-knight.png has a row from the front and one
// from the back, turned to the left (right is mirrored), and a column per
// frame: standing, then walking, attacking, hurt and dead.
//------------------------------------------------------------------------------
#define MONSTER_SHEET_COLUMNS 25
#define MONSTER_SHEET_ROWS 2
#define MONSTER_IDLE_FRAMES 6
#define MONSTER_WALK_FRAMES 8
#define MONSTER_ATTACK_FRAMES 8
#define MONSTER_HURT_FRAMES 2
#define MONSTER_WALK_FIRST_COLUMN MONSTER_IDLE_FRAMES
#define MONSTER_ATTACK_FIRST_COLUMN (MONSTER_WALK_FIRST_COLUMN + MONSTER_WALK_FRAMES)
#define MONSTER_HURT_FIRST_COLUMN (MONSTER_ATTACK_FIRST_COLUMN + MONSTER_ATTACK_FRAMES)
#define MONSTER_DEAD_COLUMN (MONSTER_HURT_FIRST_COLUMN + MONSTER_HURT_FRAMES)
#define MONSTER_FRAME_SECONDS (8.0f / 60.0f)
#define MONSTER_ATTACK_FRAME_SECONDS (5.0f / 60.0f)
// The blow lands when the attack reaches this frame: the first one with the
// sweep of the sword
#define MONSTER_STRIKE_FRAME 5
// How long a blow makes it stagger, unable to attack or walk
#define MONSTER_STAGGER_SECONDS 0.2f
// Pause between the start of one attack and the start of the next
#define MONSTER_REST_SECONDS 1.6f
#define MONSTER_HEALTH 3 // blows it takes to kill it
// It goes after a player this close, in tiles; further away it wanders
#define MONSTER_SIGHT 7.0f

#define MONSTER_TILE_WIDTHS 2.0f
#define MONSTER_FEET_HEIGHT (102.0f / 104.0f)
#define MONSTER_SPEED 1.5f

static void DrawMonster(const Mover *monster, Texture2D sheet) {
  float frameWidth = (float)sheet.width / MONSTER_SHEET_COLUMNS;
  float frameHeight = (float)sheet.height / MONSTER_SHEET_ROWS;

  int frame = MoverFrame(monster, MONSTER_FRAME_SECONDS);
  int column = frame % MONSTER_IDLE_FRAMES;
  if (monster->act == ACT_WALK)
    column = MONSTER_WALK_FIRST_COLUMN + frame % MONSTER_WALK_FRAMES;
  if (monster->act == ACT_ATTACK)
    column = MONSTER_ATTACK_FIRST_COLUMN +
             (int)Clamp(MoverFrame(monster, MONSTER_ATTACK_FRAME_SECONDS), 0,
                        MONSTER_ATTACK_FRAMES - 1);
  if (monster->act == ACT_HURT)
    column = MONSTER_HURT_FIRST_COLUMN +
             (int)Clamp(MoverFrame(monster, MONSTER_STAGGER_SECONDS /
                                                MONSTER_HURT_FRAMES),
                        0, MONSTER_HURT_FRAMES - 1);
  if (monster->act == ACT_DEAD)
    column = MONSTER_DEAD_COLUMN;

  int row = (monster->facing.y < 0) ? 1 : 0;
  float side = (monster->facing.x > 0) ? -1.0f : 1.0f;
  float width = 2.0f * TILE_HALF_WIDTH * MONSTER_TILE_WIDTHS;
  float height = width * frameHeight / frameWidth;
  Vector2 feet = CellToWorld(monster->cell);

  DrawTexturePro(sheet,
                 (Rectangle){column * frameWidth, row * frameHeight,
                             frameWidth * side, frameHeight},
                 (Rectangle){feet.x, feet.y, width, height},
                 (Vector2){width / 2, height * MONSTER_FEET_HEIGHT}, 0.0f,
                 WHITE);
}

// A monster with nothing to go after wanders: it walks one way for a while,
// then stands for a while. Walking into something it can't pass, it thinks
// of something else.
static void MonsterWander(Mover *monster, const Map *map) {
  monster->wishSeconds -= GetFrameTime();

  bool isStuck = false;
  if (monster->wish.x != 0.0f || monster->wish.y != 0.0f)
    isStuck = !MoverWalk(monster, map, monster->wish, MONSTER_SPEED);
  else
    MoverDo(monster, ACT_STAND);

  if (monster->wishSeconds <= 0.0f || isStuck) {
    bool willWalk = (GetRandomValue(0, 2) > 0) && !isStuck;
    monster->wish = (Vector2){0};
    while (willWalk && monster->wish.x == 0.0f && monster->wish.y == 0.0f)
      monster->wish = (Vector2){(float)GetRandomValue(-1, 1),
                                (float)GetRandomValue(-1, 1)};
    monster->wishSeconds = (float)GetRandomValue(8, 25) / 10.0f;
  }
}

// Makes a monster act for one game frame, and settles the blows between it
// and the player: the player's blow makes it stagger, and kills it after
// MONSTER_HEALTH of them; its own blow hurts the player and sends it
// sliding. It goes after a player it sees, and attacks once the player is
// within its reach. Call after PlayerUpdate.
static void MonsterUpdate(Mover *monster, const Map *map, Mover *player) {
  float secondsBefore = monster->actSeconds;
  monster->actSeconds += GetFrameTime();
  monster->isStriking = false;
  monster->restSeconds = fmaxf(monster->restSeconds - GetFrameTime(), 0.0f);

  if (monster->act == ACT_DEAD)
    return;

  // The player's blow lands on the monster. It is not pushed back.
  if (player->isStriking && monster->act != ACT_HURT &&
      MoverReaches(player, PLAYER_ATTACK_REACH, monster)) {
    MoverHit(monster, player->cell, 0.0f);
    if (--monster->health <= 0)
      monster->act = ACT_DEAD;
  }

  if (monster->act == ACT_DEAD)
    return;
  if (monster->act == ACT_HURT) {
    if (monster->actSeconds >= MONSTER_STAGGER_SECONDS)
      MoverDo(monster, ACT_STAND);
    return;
  }
  if (monster->act == ACT_ATTACK) {
    // Its blow lands on the player, if it hasn't stepped away since the
    // attack started
    monster->isStriking =
        ReachedFrame(monster, secondsBefore, MONSTER_STRIKE_FRAME,
                     MONSTER_ATTACK_FRAME_SECONDS);
    if (monster->isStriking &&
        MoverReaches(monster, MONSTER_ATTACK_REACH, player))
      MoverHit(player, monster->cell, HIT_PUSH_SPEED);
    if (MoverFrame(monster, MONSTER_ATTACK_FRAME_SECONDS) >=
        MONSTER_ATTACK_FRAMES)
      MoverDo(monster, ACT_STAND);
    return;
  }

  if (Vector2Distance(monster->cell, player->cell) > MONSTER_SIGHT) {
    MonsterWander(monster, map);
    return;
  }

  // The way to the player on screen. Nearly straight counts as straight.
  Vector2 away = Vector2Subtract(CellToWorld(player->cell),
                                 CellToWorld(monster->cell));
  Vector2 towards = {
      (float)((away.x > TILE_HALF_WIDTH / 2) - (away.x < -TILE_HALF_WIDTH / 2)),
      (float)((away.y > TILE_HALF_HEIGHT / 2) -
              (away.y < -TILE_HALF_HEIGHT / 2))};
  if (towards.x != 0.0f || towards.y != 0.0f)
    monster->facing = towards;

  if (!MoverReaches(monster, MONSTER_ATTACK_REACH, player)) {
    MoverWalk(monster, map, monster->facing, MONSTER_SPEED);
  } else if (monster->restSeconds <= 0.0f) {
    MoverDo(monster, ACT_ATTACK);
    monster->restSeconds = MONSTER_REST_SECONDS;
  } else {
    MoverDo(monster, ACT_STAND);
  }
}

// Puts the player in the middle of a map and the monsters around it
static void ArriveOnMap(const Map *map, Mover *player, Mover *monsters) {
  *player = (Mover){.cell = {map->size / 2 + 0.5f, map->size / 2 + 0.5f},
                    .facing = {0, 1}};
  MoverFindRoom(player, map);

  for (int i = 0; i < MONSTERS_PER_MAP; i++) {
    int reach = MONSTER_ARRIVAL_REACH;
    monsters[i] = (Mover){
        .cell = {Clamp(map->size / 2 + GetRandomValue(-reach, reach), 1,
                       map->size - 2) + 0.5f,
                 Clamp(map->size / 2 + GetRandomValue(-reach, reach), 1,
                       map->size - 2) + 0.5f},
        .facing = {-1, 1},
        .actSeconds = (float)i,
        .health = MONSTER_HEALTH,
    };
    MoverFindRoom(&monsters[i], map);
  }
}

//------------------------------------------------------------------------------
// Drawing a map
//------------------------------------------------------------------------------
static void DrawTile(int tileKind, int col, int row, Color tint) {
  Vector2 top = CellToWorld((Vector2){(float)col, (float)row});

  DrawPicture(tilePictures[tileKind],
              (Vector2){top.x - TILE_HALF_WIDTH, top.y - TILE_HEADROOM},
              PICTURE_SCALE, tint);
}

// An object whose front tile is (col, row)
static void DrawObject(int objectKind, int col, int row, Color tint) {
  const ObjectKind *kind = &OBJECT_KINDS[objectKind];
  Rectangle picture = objectPictures[objectKind];
  Vector2 frontCorner = CellToWorld((Vector2){col + 1.0f, row + 1.0f});

  DrawPicture(
      picture,
      (Vector2){frontCorner.x - picture.width * PICTURE_SCALE / 2.0f,
                frontCorner.y - (picture.height - kind->sink) * PICTURE_SCALE},
      PICTURE_SCALE, tint);
}

// The outline of the top face of tiles x tiles tiles, the front one (col, row)
static void DrawTileOutline(int col, int row, int tiles, Color color) {
  Vector2 back = CellToWorld((Vector2){col - tiles + 1.0f, row - tiles + 1.0f});
  Vector2 right = CellToWorld((Vector2){col + 1.0f, row - tiles + 1.0f});
  Vector2 front = CellToWorld((Vector2){col + 1.0f, row + 1.0f});
  Vector2 left = CellToWorld((Vector2){col - tiles + 1.0f, row + 1.0f});

  DrawLineEx(back, right, 2.0f, color);
  DrawLineEx(right, front, 2.0f, color);
  DrawLineEx(front, left, 2.0f, color);
  DrawLineEx(left, back, 2.0f, color);
}

// Lays color over the top faces of the tiles an attack reaches
static void ShadeAttack(const Map *map, const Mover *attacker, int reach,
                        Color color) {
  int fromCol = (int)floorf(attacker->cell.x);
  int fromRow = (int)floorf(attacker->cell.y);

  for (int row = fromRow - reach; row <= fromRow + reach; row++)
    for (int col = fromCol - reach; col <= fromCol + reach; col++) {
      if (!MapHasTile(map, col, row) ||
          !TileInFunnel(fromCol, fromRow, attacker->facing, reach, col, row))
        continue;
      Vector2 back = CellToWorld((Vector2){(float)col, (float)row});
      Vector2 right = CellToWorld((Vector2){col + 1.0f, (float)row});
      Vector2 front = CellToWorld((Vector2){col + 1.0f, row + 1.0f});
      Vector2 left = CellToWorld((Vector2){(float)col, row + 1.0f});
      DrawTriangle(back, left, front, color);
      DrawTriangle(back, front, right, color);
    }
}

// Something standing on the map, to be drawn in its turn: what is further
// back first
typedef struct {
  float depth;  // column plus row of its middle: further front is higher
  int kind;     // an object kind, DRAWN_PLAYER or DRAWN_MONSTER
  int col, row; // for objects: the front tile
  const Mover *mover;
} Drawn;

#define DRAWN_PLAYER -1
#define DRAWN_MONSTER -2

static int CompareDrawn(const void *a, const void *b) {
  float difference = ((const Drawn *)a)->depth - ((const Drawn *)b)->depth;
  return (difference > 0) - (difference < 0);
}

// The tiles that can be seen, or that something seen may stand on
typedef struct {
  int firstCol, lastCol, firstRow, lastRow;
  Rectangle world; // what the screen shows, with room around it
} View;

// Pictures reach this far beyond the tile they stand on, in pixels
#define VIEW_MARGIN 480.0f

static View VisibleTiles(const Map *map, Camera2D camera) {
  Vector2 topLeft = GetScreenToWorld2D((Vector2){0, 0}, camera);
  Vector2 bottomRight = GetScreenToWorld2D(
      (Vector2){(float)GetScreenWidth(), (float)GetScreenHeight()}, camera);
  View view;
  view.world = (Rectangle){topLeft.x - VIEW_MARGIN, topLeft.y - VIEW_MARGIN,
                           bottomRight.x - topLeft.x + 2 * VIEW_MARGIN,
                           bottomRight.y - topLeft.y + 2 * VIEW_MARGIN};

  // The screen is a diamond on the map: its corners are the tiles furthest
  // along the columns and the rows
  Vector2 left = WorldToCell((Vector2){view.world.x, view.world.y + view.world.height});
  Vector2 right = WorldToCell((Vector2){view.world.x + view.world.width, view.world.y});
  Vector2 top = WorldToCell((Vector2){view.world.x, view.world.y});
  Vector2 bottom = WorldToCell((Vector2){view.world.x + view.world.width,
                                         view.world.y + view.world.height});
  view.firstCol = (int)Clamp(floorf(top.x), 0, map->size - 1);
  view.lastCol = (int)Clamp(floorf(bottom.x), 0, map->size - 1);
  view.firstRow = (int)Clamp(floorf(right.y), 0, map->size - 1);
  view.lastRow = (int)Clamp(floorf(left.y), 0, map->size - 1);
  return view;
}

static bool ViewShowsTile(const View *view, int col, int row) {
  return CheckCollisionPointRec(CellToWorld((Vector2){col + 0.5f, row + 0.5f}),
                                view->world);
}

// Draws the ground, then everything standing on it from the back to the
// front, so that what is in front hides what is behind. Only what the
// camera shows is drawn: a map can be far bigger than the screen.
static void DrawMap(const Map *map, Camera2D camera, const Mover *player,
                    const Mover *monsters, Texture2D playerSheet,
                    Texture2D monsterSheet, Texture2D weapons,
                    WeaponKind weaponKind) {
  static Drawn drawn[MAX_MAP_SIZE * MAX_MAP_SIZE + MONSTERS_PER_MAP + 1];
  int drawnCount = 0;
  View view = VisibleTiles(map, camera);

  for (int row = view.firstRow; row <= view.lastRow; row++)
    for (int col = view.firstCol; col <= view.lastCol; col++) {
      if (!ViewShowsTile(&view, col, row))
        continue;
      DrawTile(map->tiles[row][col], col, row, WHITE);

      if (map->objects[row][col] == NO_OBJECT)
        continue;
      int kind = map->objects[row][col] - 1;
      float middle = 1.0f - OBJECT_KINDS[kind].tiles / 2.0f;
      // What can be walked over lies under whoever walks over it
      float lying = OBJECT_KINDS[kind].blocks ? 0.0f : -1.0f;
      drawn[drawnCount++] = (Drawn){col + row + 2.0f * middle + lying, kind,
                                    col, row, NULL};
    }

  // While the player or a monster attacks, the tiles its blow reaches are
  // shaded
  if (player->act == ACT_ATTACK)
    ShadeAttack(map, player, PLAYER_ATTACK_REACH, ATTACK_SHADE_COLOR);
  for (int i = 0; i < MONSTERS_PER_MAP; i++)
    if (monsters[i].act == ACT_ATTACK)
      ShadeAttack(map, &monsters[i], MONSTER_ATTACK_REACH,
                  MONSTER_ATTACK_SHADE_COLOR);

  drawn[drawnCount++] = (Drawn){player->cell.x + player->cell.y, DRAWN_PLAYER,
                                0, 0, player};
  for (int i = 0; i < MONSTERS_PER_MAP; i++) {
    // A dead one lies under whoever walks over it
    float lying = (monsters[i].act == ACT_DEAD) ? -1.0f : 0.0f;
    drawn[drawnCount++] =
        (Drawn){monsters[i].cell.x + monsters[i].cell.y + lying,
                DRAWN_MONSTER, 0, 0, &monsters[i]};
  }

  qsort(drawn, (size_t)drawnCount, sizeof drawn[0], CompareDrawn);

  for (int i = 0; i < drawnCount; i++) {
    if (drawn[i].kind == DRAWN_PLAYER)
      DrawPlayer(drawn[i].mover, playerSheet, weapons, weaponKind);
    else if (drawn[i].kind == DRAWN_MONSTER)
      DrawMonster(drawn[i].mover, monsterSheet);
    else
      DrawObject(drawn[i].kind, drawn[i].col, drawn[i].row, WHITE);
  }
}

//------------------------------------------------------------------------------
// The editor's panels
//------------------------------------------------------------------------------
#define PANEL_COLOR ((Color){16, 20, 31, 235})
#define PANEL_LINE_COLOR ((Color){87, 114, 119, 255})
#define TEXT_COLOR ((Color){235, 237, 233, 255})
#define DIM_TEXT_COLOR ((Color){168, 181, 178, 255})
#define BUTTON_COLOR ((Color){32, 46, 55, 255})
#define BUTTON_HOVER_COLOR ((Color){57, 74, 80, 255})
#define SELECTED_COLOR ((Color){232, 193, 112, 255})
#define BAD_COLOR ((Color){207, 87, 60, 255})
#define GOOD_COLOR ((Color){168, 202, 88, 255})
#define MINIMAP_MONSTER_COLOR ((Color){207, 87, 60, 255})

#define FONT_SIZE 20
#define SMALL_FONT_SIZE 10

#define PALETTE_WIDTH 244
#define PALETTE_COLUMNS 4
#define PALETTE_CELL 56
#define PALETTE_TOP 76
#define MAPS_PANEL_WIDTH 250
#define BUTTON_HEIGHT 28

typedef enum { MODE_PLAY = 0, MODE_EDIT } Mode;
typedef enum { PALETTE_TILES = 0, PALETTE_OBJECTS } PaletteTab;
typedef enum {
  DIALOG_NONE = 0,
  DIALOG_NEW_MAP,
  DIALOG_RENAME_MAP,
  DIALOG_DELETE_MAP
} Dialog;

typedef struct {
  Mode mode;
  PaletteTab tab;
  int tileKind;    // the ground the brush lays
  int objectKind;  // the object the brush puts down
  bool showsAllBiomes; // the palette lists every biome's kinds, not the map's
  float paletteScroll;
  bool showsGrid;

  Dialog dialog;
  char typedName[MAP_NAME_LENGTH + 1];
  int newBiome;
  int newSize;
  bool newIsFilled; // a new map is filled in by the program, not left bare
  int dialogField;  // which line of the new map dialog the arrow keys change

  const char *message; // shown for a while at the bottom
  float messageSeconds;
} Editor;

static void Say(Editor *editor, const char *message) {
  editor->message = message;
  editor->messageSeconds = 3.0f;
}

// A button: draws it, and returns true when it is clicked
static bool Button(Rectangle bounds, const char *label, bool isEnabled) {
  bool isHovered = isEnabled && CheckCollisionPointRec(GetMousePosition(), bounds);

  DrawRectangleRec(bounds, isHovered ? BUTTON_HOVER_COLOR : BUTTON_COLOR);
  DrawRectangleLinesEx(bounds, 1.0f, PANEL_LINE_COLOR);
  int width = MeasureText(label, SMALL_FONT_SIZE);
  DrawText(label, (int)(bounds.x + (bounds.width - width) / 2),
           (int)(bounds.y + (bounds.height - SMALL_FONT_SIZE) / 2),
           SMALL_FONT_SIZE, isEnabled ? TEXT_COLOR : PANEL_LINE_COLOR);

  return isHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static Rectangle PaletteBounds(void) {
  return (Rectangle){0, 0, PALETTE_WIDTH, (float)GetScreenHeight()};
}

static Rectangle MapsPanelBounds(void) {
  return (Rectangle){(float)GetScreenWidth() - MAPS_PANEL_WIDTH, 0,
                     MAPS_PANEL_WIDTH, (float)GetScreenHeight()};
}

// Gives the minimap the colors of a map's tiles: the color of what stands on
// a tile, a little darker to tell it from the ground, or else of its ground
static void ShowOnMinimap(Minimap *minimap, const Map *map) {
  static Color colors[MAX_MAP_SIZE * MAX_MAP_SIZE];

  for (int row = 0; row < map->size; row++)
    for (int col = 0; col < map->size; col++) {
      Color color = tileColors[map->tiles[row][col]];
      if (map->blocked[row][col]) {
        int holder = map->holder[row][col];
        int kind = map->objects[holder / MAX_MAP_SIZE][holder % MAX_MAP_SIZE];
        color = ColorBrightness(objectColors[kind - 1], -0.25f);
      }
      colors[row * map->size + col] = color;
    }

  MinimapSetTiles(minimap, colors, map->size);
}

// The minimap is in the top right corner; while the maps are edited, of
// what the panel on the right leaves of the window
static Rectangle MinimapPlace(const Editor *editor) {
  float rightEdge = (float)GetScreenWidth();
  if (editor->mode == MODE_EDIT)
    rightEdge -= MAPS_PANEL_WIDTH;
  return MinimapBounds(rightEdge);
}

// Whether the mouse is over a panel and not over the map
static bool MouseIsOverPanels(const Editor *editor) {
  if (CheckCollisionPointRec(GetMousePosition(), MinimapPlace(editor)))
    return true;
  if (editor->mode != MODE_EDIT)
    return false;
  Vector2 mouse = GetMousePosition();
  return CheckCollisionPointRec(mouse, PaletteBounds()) ||
         CheckCollisionPointRec(mouse, MapsPanelBounds());
}

// The palette on the left: the grounds or the objects the brush can use.
// Clicking one picks it.
static void DrawPalette(Editor *editor, const Map *map) {
  Rectangle bounds = PaletteBounds();
  DrawRectangleRec(bounds, PANEL_COLOR);
  DrawLineEx((Vector2){bounds.width, 0}, (Vector2){bounds.width, bounds.height},
             1.0f, PANEL_LINE_COLOR);

  float half = (PALETTE_WIDTH - 24) / 2.0f;
  if (Button((Rectangle){8, 8, half, BUTTON_HEIGHT},
             editor->tab == PALETTE_TILES ? "[ GROUND (1) ]" : "GROUND (1)",
             true))
    editor->tab = PALETTE_TILES;
  if (Button((Rectangle){16 + half, 8, half, BUTTON_HEIGHT},
             editor->tab == PALETTE_OBJECTS ? "[ OBJECTS (2) ]" : "OBJECTS (2)",
             true))
    editor->tab = PALETTE_OBJECTS;
  if (Button((Rectangle){8, 42, PALETTE_WIDTH - 16, BUTTON_HEIGHT - 4},
             editor->showsAllBiomes
                 ? "showing every biome (B)"
                 : TextFormat("showing %s only (B)", BIOME_NAMES[map->biome]),
             true))
    editor->showsAllBiomes = !editor->showsAllBiomes;

  int kindCount =
      (editor->tab == PALETTE_TILES) ? TILE_KIND_COUNT : OBJECT_KIND_COUNT;
  int *picked =
      (editor->tab == PALETTE_TILES) ? &editor->tileKind : &editor->objectKind;

  BeginScissorMode(0, PALETTE_TOP, PALETTE_WIDTH, GetScreenHeight() - PALETTE_TOP);
  int shown = 0;
  for (int kind = 0; kind < kindCount; kind++) {
    Biome biome = (editor->tab == PALETTE_TILES) ? TILE_KINDS[kind].biome
                                                 : OBJECT_KINDS[kind].biome;
    if (!editor->showsAllBiomes && biome != map->biome)
      continue;

    Rectangle cell = {
        10.0f + (shown % PALETTE_COLUMNS) * PALETTE_CELL,
        PALETTE_TOP + (shown / PALETTE_COLUMNS) * PALETTE_CELL -
            editor->paletteScroll,
        PALETTE_CELL - 4, PALETTE_CELL - 4};
    shown++;

    bool isHovered = CheckCollisionPointRec(GetMousePosition(), cell) &&
                     GetMouseY() >= PALETTE_TOP;
    DrawRectangleRec(cell, isHovered ? BUTTON_HOVER_COLOR : BUTTON_COLOR);

    // The picture, shrunk to fit if it is bigger than the cell
    Rectangle picture = (editor->tab == PALETTE_TILES) ? tilePictures[kind]
                                                       : objectPictures[kind];
    float room = cell.width - 6;
    float scale = fminf(1.0f, fminf(room / picture.width, room / picture.height));
    DrawPicture(picture,
                (Vector2){cell.x + (cell.width - picture.width * scale) / 2,
                          cell.y + (cell.height - picture.height * scale) / 2},
                scale, WHITE);

    if (*picked == kind)
      DrawRectangleLinesEx(cell, 2.0f, SELECTED_COLOR);
    if (isHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
      *picked = kind;
  }
  EndScissorMode();

  // The wheel scrolls the palette while the mouse is over it
  float rows = ceilf((float)shown / PALETTE_COLUMNS);
  float highestScroll =
      fmaxf(0.0f, rows * PALETTE_CELL - (GetScreenHeight() - PALETTE_TOP) + 8);
  if (CheckCollisionPointRec(GetMousePosition(), bounds))
    editor->paletteScroll -= GetMouseWheelMove() * PALETTE_CELL;
  editor->paletteScroll = Clamp(editor->paletteScroll, 0.0f, highestScroll);
}

static void OpenDialog(Editor *editor, Dialog dialog) {
  editor->dialog = dialog;
  editor->dialogField = 0;
  editor->typedName[0] = '\0';

  if (dialog == DIALOG_RENAME_MAP)
    snprintf(editor->typedName, sizeof editor->typedName, "%s",
             maps[currentMap].name);
  if (dialog == DIALOG_NEW_MAP) {
    snprintf(editor->typedName, sizeof editor->typedName, "Map %d",
             FreeFileNumber() + 1);
    editor->newBiome = maps[currentMap].biome;
    editor->newSize = 96;
    editor->newIsFilled = true;
  }
}

// The panel on the right: the maps there are, and what can be done to them.
// Returns the map the user clicked, or -1.
static int DrawMapsPanel(Editor *editor) {
  Rectangle bounds = MapsPanelBounds();
  int clickedMap = -1;

  DrawRectangleRec(bounds, PANEL_COLOR);
  DrawLineEx((Vector2){bounds.x, 0}, (Vector2){bounds.x, bounds.height}, 1.0f,
             PANEL_LINE_COLOR);
  DrawText("MAPS", (int)bounds.x + 10, 10, FONT_SIZE, TEXT_COLOR);

  float y = 40;
  for (int i = 0; i < mapCount; i++) {
    Rectangle line = {bounds.x + 8, y, bounds.width - 16, 34};
    bool isHovered = CheckCollisionPointRec(GetMousePosition(), line);

    DrawRectangleRec(line, isHovered ? BUTTON_HOVER_COLOR : BUTTON_COLOR);
    if (i == currentMap)
      DrawRectangleLinesEx(line, 2.0f, SELECTED_COLOR);
    DrawText(TextFormat("%d  %s%s", i + 1, maps[i].name,
                        maps[i].isChanged ? " *" : ""),
             (int)line.x + 8, (int)line.y + 5, SMALL_FONT_SIZE, TEXT_COLOR);
    DrawText(TextFormat("%s, %d x %d tiles", BIOME_NAMES[maps[i].biome],
                        maps[i].size, maps[i].size),
             (int)line.x + 8, (int)line.y + 19, SMALL_FONT_SIZE,
             DIM_TEXT_COLOR);

    if (isHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
      clickedMap = i;
    y += 38;
  }

  y += 6;
  float half = (bounds.width - 24) / 2;
  if (Button((Rectangle){bounds.x + 8, y, half, BUTTON_HEIGHT}, "NEW (N)",
             mapCount < MAX_MAPS))
    OpenDialog(editor, DIALOG_NEW_MAP);
  if (Button((Rectangle){bounds.x + 16 + half, y, half, BUTTON_HEIGHT},
             "RENAME (F2)", true))
    OpenDialog(editor, DIALOG_RENAME_MAP);
  y += BUTTON_HEIGHT + 6;
  if (Button((Rectangle){bounds.x + 8, y, half, BUTTON_HEIGHT}, "DELETE (DEL)",
             mapCount > 1))
    OpenDialog(editor, DIALOG_DELETE_MAP);
  if (Button((Rectangle){bounds.x + 16 + half, y, half, BUTTON_HEIGHT},
             "SAVE (CTRL+S)", true)) {
    SaveChangedMaps();
    Say(editor, "Maps saved");
  }
  y += BUTTON_HEIGHT + 14;

  static const char *help[] = {
      "left mouse: lay ground / put object",
      "right mouse: take the object away",
      "F: cover the whole map in the ground",
      "G: show or hide the grid",
      "W A S D or arrows: move the view",
      "  (hold SHIFT to move it faster)",
      "middle mouse: drag the view",
      "wheel: zoom",
      "PAGE UP / PAGE DOWN: other map",
      "TAB: walk around the map",
      "",
      "Objects take up their tiles: nothing",
      "walks onto them. Water and lava",
      "can't be walked on either.",
  };
  for (int i = 0; i < (int)(sizeof help / sizeof help[0]); i++)
    DrawText(help[i], (int)bounds.x + 10, (int)y + i * 14, SMALL_FONT_SIZE,
             DIM_TEXT_COLOR);

  return clickedMap;
}

// Letters typed go to the end of the name; backspace takes one away
static void TypeName(Editor *editor) {
  size_t length = strlen(editor->typedName);

  for (int letter = GetCharPressed(); letter > 0; letter = GetCharPressed())
    if (letter >= 32 && letter < 127 && length < MAP_NAME_LENGTH) {
      editor->typedName[length++] = (char)letter;
      editor->typedName[length] = '\0';
    }

  if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) &&
      length > 0)
    editor->typedName[length - 1] = '\0';
}

typedef enum { ANSWER_NONE = 0, ANSWER_YES, ANSWER_NO } Answer;

// Draws the dialog that is open and takes its keys. Returns ANSWER_YES when
// the user confirms it and ANSWER_NO when they call it off.
static Answer RunDialog(Editor *editor) {
  static const int sizes[] = {24, 48, 96, 160, 240};
  const int sizeCount = (int)(sizeof sizes / sizeof sizes[0]);

  DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.6f));
  Rectangle box = {GetScreenWidth() / 2.0f - 220, GetScreenHeight() / 2.0f - 110,
                   440, 220};
  DrawRectangleRec(box, PANEL_COLOR);
  DrawRectangleLinesEx(box, 2.0f, PANEL_LINE_COLOR);
  int x = (int)box.x + 20, y = (int)box.y + 16;

  if (editor->dialog == DIALOG_DELETE_MAP) {
    DrawText("Delete this map?", x, y, FONT_SIZE, TEXT_COLOR);
    DrawText(maps[currentMap].name, x, y + 40, FONT_SIZE, SELECTED_COLOR);
    DrawText("Its file is deleted too. This can't be undone.", x, y + 80,
             SMALL_FONT_SIZE, DIM_TEXT_COLOR);
    DrawText("ENTER or Y: delete        ESC or N: keep it", x, y + 170,
             SMALL_FONT_SIZE, DIM_TEXT_COLOR);

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_Y))
      return ANSWER_YES;
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_N))
      return ANSWER_NO;
    return ANSWER_NONE;
  }

  bool isNew = (editor->dialog == DIALOG_NEW_MAP);
  DrawText(isNew ? "New map" : "Rename map", x, y, FONT_SIZE, TEXT_COLOR);

  if (isNew) {
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_TAB))
      editor->dialogField = (editor->dialogField + 1) % 4;
    if (IsKeyPressed(KEY_UP))
      editor->dialogField = (editor->dialogField + 3) % 4;

    int change = IsKeyPressed(KEY_RIGHT) - IsKeyPressed(KEY_LEFT);
    if (editor->dialogField == 1)
      editor->newBiome = (editor->newBiome + change + BIOME_COUNT) % BIOME_COUNT;
    if (editor->dialogField == 2)
      for (int i = 0; i < sizeCount && change != 0; i++)
        if (sizes[i] == editor->newSize) {
          editor->newSize = sizes[(i + change + sizeCount) % sizeCount];
          break;
        }
    if (editor->dialogField == 3 && change != 0)
      editor->newIsFilled = !editor->newIsFilled;
  }
  if (editor->dialogField == 0)
    TypeName(editor);

  const char *lines[4] = {
      TextFormat("Name:    %s_", editor->typedName),
      TextFormat("Biome:   < %s >", BIOME_NAMES[editor->newBiome]),
      TextFormat("Size:    < %d x %d tiles >", editor->newSize, editor->newSize),
      TextFormat("Start:   < %s >", editor->newIsFilled
                                        ? "filled in by the program"
                                        : "bare ground"),
  };
  for (int i = 0; i < (isNew ? 4 : 1); i++)
    DrawText(lines[i], x, y + 44 + i * 28, FONT_SIZE,
             (i == editor->dialogField) ? SELECTED_COLOR : TEXT_COLOR);

  DrawText(isNew ? "UP / DOWN: line    LEFT / RIGHT: change    ENTER: create    "
                   "ESC: cancel"
                 : "ENTER: rename        ESC: cancel",
           x, y + 170, SMALL_FONT_SIZE, DIM_TEXT_COLOR);

  if (IsKeyPressed(KEY_ENTER) && editor->typedName[0] != '\0')
    return ANSWER_YES;
  if (IsKeyPressed(KEY_ESCAPE))
    return ANSWER_NO;
  return ANSWER_NONE;
}

//------------------------------------------------------------------------------
// Managing the maps
//------------------------------------------------------------------------------
static void CreateMap(const Editor *editor) {
  Map *map = &maps[mapCount];
  memset(map, 0, sizeof *map);
  map->fileNumber = FreeFileNumber();

  if (editor->newIsFilled)
    MapGenerate(map, editor->typedName, (Biome)editor->newBiome,
                editor->newSize, (unsigned int)GetRandomValue(1, 1000000));
  else
    MapClear(map, editor->typedName, (Biome)editor->newBiome, editor->newSize);

  MapSave(map);
  currentMap = mapCount++;
}

// Deletes the current map and its file. The map before it becomes current.
static void DeleteCurrentMap(void) {
  remove(TextFormat(MAP_FILE_FORMAT, maps[currentMap].fileNumber));

  for (int i = currentMap; i < mapCount - 1; i++)
    maps[i] = maps[i + 1];
  mapCount--;
  if (currentMap > 0)
    currentMap--;
}

//------------------------------------------------------------------------------
// Main
//------------------------------------------------------------------------------
int main(void) {
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_RESIZABLE);
  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_TITLE);
  SetTargetFPS(FPS);
  SetExitKey(KEY_NULL); // escape closes dialogs, not the program

  // The resources and the maps are next to the program
  ChangeDirectory(GetApplicationDirectory());

  bool isLoaded = LoadPictures();
  Texture2D playerSheet = LoadTexture("resources/characters/assassin-walk.png");
  Texture2D monsterSheet =
      LoadTexture("resources/characters/undead-knight.png");
  Texture2D weapons = LoadTexture("resources/characters/weapons.png");
  WeaponKind weaponKind = WEAPON_SWORD;
  if (!isLoaded || !playerSheet.id || !monsterSheet.id || !weapons.id)
    printf("Some pictures failed to load: is resources/ next to the program?\n");

  LoadAllMaps();

  Minimap minimap = MinimapCreate();
  ShowOnMinimap(&minimap, &maps[currentMap]);

  Editor editor = {.tileKind = RECIPES[maps[0].biome].ground,
                   .objectKind = RECIPES[maps[0].biome].trees[0]};
  Mover player, monsters[MONSTERS_PER_MAP];
  ArriveOnMap(&maps[currentMap], &player, monsters);

  Camera2D camera = {.zoom = 1.0f};
  camera.target = CellToWorld(player.cell);
  int shownMap = currentMap; // to notice when the current map changes

  while (!WindowShouldClose()) {
    // Update
    //--------------------------------------------------------------------------
    Map *map = &maps[currentMap];
    bool hasDialog = (editor.dialog != DIALOG_NONE);
    bool minimapIsStale = false; // the map changed: it has to be shown again
    int wantedMap = currentMap;

    camera.offset =
        (Vector2){GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f};

    // The tile under the mouse
    Vector2 mouseCell =
        WorldToCell(GetScreenToWorld2D(GetMousePosition(), camera));
    int mouseCol = (int)floorf(mouseCell.x), mouseRow = (int)floorf(mouseCell.y);
    bool mouseIsOnMap = !hasDialog && !MouseIsOverPanels(&editor) &&
                        MapHasTile(map, mouseCol, mouseRow);

    if (!hasDialog)
      MinimapUpdate(&minimap, MinimapPlace(&editor));

    if (!hasDialog) {
      bool isControlDown =
          IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);

      if (IsKeyPressed(KEY_TAB)) {
        editor.mode = (editor.mode == MODE_PLAY) ? MODE_EDIT : MODE_PLAY;
        // Whatever was put where they stood, they step off it
        MoverFindRoom(&player, map);
        for (int i = 0; i < MONSTERS_PER_MAP; i++)
          MoverFindRoom(&monsters[i], map);
      }
      if (IsKeyPressed(KEY_PAGE_DOWN))
        wantedMap = (currentMap + 1) % mapCount;
      if (IsKeyPressed(KEY_PAGE_UP))
        wantedMap = (currentMap + mapCount - 1) % mapCount;
      if (isControlDown && IsKeyPressed(KEY_S)) {
        SaveChangedMaps();
        Say(&editor, "Maps saved");
      }

      if (!MouseIsOverPanels(&editor))
        camera.zoom = Clamp(camera.zoom * (1.0f + 0.1f * GetMouseWheelMove()),
                            MIN_ZOOM, MAX_ZOOM);

      Vector2 arrows = {
          (float)((IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) -
                  (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A))),
          (float)((IsKeyDown(KEY_DOWN) || (IsKeyDown(KEY_S) && !isControlDown)) -
                  (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)))};

      if (editor.mode == MODE_PLAY) {
        // The number keys go straight to a map
        for (int i = 0; i < mapCount && i < 9; i++)
          if (IsKeyPressed(KEY_ONE + i))
            wantedMap = i;

        PlayerUpdate(&player, map);
        for (int i = 0; i < MONSTERS_PER_MAP; i++)
          MonsterUpdate(&monsters[i], map, &player);

        // Not in the middle of a blow, which would change its sweep
        if (IsKeyPressed(SWITCH_WEAPON_KEY) && player.act != ACT_ATTACK)
          weaponKind = (WeaponKind)((weaponKind + 1) % WEAPON_KIND_COUNT);

        // The view follows the player, a little behind
        camera.target = Vector2Lerp(camera.target, CellToWorld(player.cell),
                                    fminf(1.0f, 8.0f * GetFrameTime()));
      } else {
        // The view moves on its own, faster with shift: the maps are big
        float viewSpeed = IsKeyDown(KEY_LEFT_SHIFT) ? 2400.0f : 800.0f;
        camera.target = Vector2Add(
            camera.target,
            Vector2Scale(arrows, viewSpeed * GetFrameTime() / camera.zoom));
        if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE))
          camera.target = Vector2Subtract(
              camera.target,
              Vector2Scale(GetMouseDelta(), 1.0f / camera.zoom));

        if (IsKeyPressed(KEY_ONE))
          editor.tab = PALETTE_TILES;
        if (IsKeyPressed(KEY_TWO))
          editor.tab = PALETTE_OBJECTS;
        if (IsKeyPressed(KEY_B))
          editor.showsAllBiomes = !editor.showsAllBiomes;
        if (IsKeyPressed(KEY_G))
          editor.showsGrid = !editor.showsGrid;
        if (IsKeyPressed(KEY_N) && mapCount < MAX_MAPS)
          OpenDialog(&editor, DIALOG_NEW_MAP);
        if (IsKeyPressed(KEY_F2))
          OpenDialog(&editor, DIALOG_RENAME_MAP);
        if (IsKeyPressed(KEY_DELETE)) {
          if (mapCount > 1)
            OpenDialog(&editor, DIALOG_DELETE_MAP);
          else
            Say(&editor, "The last map can't be deleted");
        }
        if (IsKeyPressed(KEY_F)) {
          memset(map->tiles, editor.tileKind, sizeof map->tiles);
          map->isChanged = true;
          Say(&editor, "The whole map is covered in the ground picked");
        }

        // The minimap follows what the brush does
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) ||
            IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || IsKeyPressed(KEY_F))
          minimapIsStale = true;

        // The brush
        if (mouseIsOnMap) {
          if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
            MapRemoveObject(map, mouseCol, mouseRow);
          else if (editor.tab == PALETTE_TILES &&
                   IsMouseButtonDown(MOUSE_BUTTON_LEFT) &&
                   map->tiles[mouseRow][mouseCol] != editor.tileKind) {
            map->tiles[mouseRow][mouseCol] = (unsigned char)editor.tileKind;
            map->isChanged = true;
          } else if (editor.tab == PALETTE_OBJECTS &&
                     IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
                     !MapPlaceObject(map, editor.objectKind, mouseCol,
                                     mouseRow))
            Say(&editor, "It doesn't fit there: the tiles are taken");
        }
      }
    }

    // Draw
    //--------------------------------------------------------------------------
    BeginDrawing();
    ClearBackground(BIOME_BACKGROUNDS[map->biome]);

    BeginMode2D(camera);
    DrawMap(map, camera, &player, monsters, playerSheet, monsterSheet, weapons,
            weaponKind);

    if (editor.mode == MODE_EDIT) {
      if (editor.showsGrid) {
        View view = VisibleTiles(map, camera);
        for (int row = view.firstRow; row <= view.lastRow; row++)
          for (int col = view.firstCol; col <= view.lastCol; col++)
            if (ViewShowsTile(&view, col, row))
              DrawTileOutline(col, row, 1,
                              MapBlocks(map, col, row) ? Fade(BAD_COLOR, 0.7f)
                                                       : Fade(WHITE, 0.15f));
      }

      // What the brush would do to the tile under the mouse
      if (mouseIsOnMap && editor.tab == PALETTE_TILES) {
        DrawTile(editor.tileKind, mouseCol, mouseRow, Fade(WHITE, 0.7f));
        DrawTileOutline(mouseCol, mouseRow, 1, SELECTED_COLOR);
      }
      if (mouseIsOnMap && editor.tab == PALETTE_OBJECTS) {
        bool fits = MapObjectFits(map, editor.objectKind, mouseCol, mouseRow);
        DrawObject(editor.objectKind, mouseCol, mouseRow,
                   Fade(fits ? WHITE : BAD_COLOR, 0.7f));
        DrawTileOutline(mouseCol, mouseRow,
                        OBJECT_KINDS[editor.objectKind].tiles,
                        fits ? GOOD_COLOR : BAD_COLOR);
      }
    }
    EndMode2D();

    if (editor.mode == MODE_EDIT) {
      DrawPalette(&editor, map);
      int clickedMap = DrawMapsPanel(&editor);
      if (clickedMap >= 0 && !hasDialog)
        wantedMap = clickedMap;
    } else {
      DrawRectangle(0, 0, GetScreenWidth(), 54, PANEL_COLOR);
      DrawText(TextFormat("%s  (%s, map %d of %d)", map->name,
                          BIOME_NAMES[map->biome], currentMap + 1, mapCount),
               10, 10, FONT_SIZE, TEXT_COLOR);
      DrawText("arrows: walk    A: attack    S: switch weapon    SPACE: roll"
               "    PAGE UP / PAGE DOWN or 1-9: other map    wheel: zoom    "
               "+ / -: zoom the minimap    TAB: edit the maps",
               10, 36, SMALL_FONT_SIZE, DIM_TEXT_COLOR);
    }

    // The minimap: around the player, or around the middle of the view while
    // the maps are edited
    if (minimapIsStale)
      ShowOnMinimap(&minimap, map);
    MinimapMarker markers[MONSTERS_PER_MAP];
    int markerCount = 0;
    for (int i = 0; i < MONSTERS_PER_MAP; i++)
      if (monsters[i].act != ACT_DEAD)
        markers[markerCount++] =
            (MinimapMarker){monsters[i].cell, MINIMAP_MONSTER_COLOR};
    MinimapDraw(&minimap, MinimapPlace(&editor),
                (editor.mode == MODE_PLAY) ? player.cell
                                           : WorldToCell(camera.target),
                markers, markerCount);

    if (editor.messageSeconds > 0.0f) {
      editor.messageSeconds -= GetFrameTime();
      int width = MeasureText(editor.message, FONT_SIZE);
      DrawRectangle((GetScreenWidth() - width) / 2 - 10,
                    GetScreenHeight() - 44, width + 20, 32, PANEL_COLOR);
      DrawText(editor.message, (GetScreenWidth() - width) / 2,
               GetScreenHeight() - 38, FONT_SIZE, TEXT_COLOR);
    }

    // The dialog that was open when this frame started: one opened during
    // it waits for the next frame, so that it doesn't get the key or the
    // click that opened it
    if (hasDialog) {
      Answer answer = RunDialog(&editor);

      if (answer == ANSWER_YES) {
        if (editor.dialog == DIALOG_NEW_MAP) {
          SaveChangedMaps();
          CreateMap(&editor);
          wantedMap = currentMap;
          shownMap = -1; // arrive on it
          Say(&editor, "Map created");
        } else if (editor.dialog == DIALOG_RENAME_MAP) {
          snprintf(map->name, sizeof map->name, "%s", editor.typedName);
          MapSave(map);
          Say(&editor, "Map renamed");
        } else if (editor.dialog == DIALOG_DELETE_MAP) {
          DeleteCurrentMap();
          wantedMap = currentMap;
          shownMap = -1;
          Say(&editor, "Map deleted");
        }
      }
      if (answer != ANSWER_NONE)
        editor.dialog = DIALOG_NONE;
    }

    EndDrawing();

    // Going to another map: what was changed on this one is saved first
    if (wantedMap != currentMap || shownMap != currentMap) {
      SaveChangedMaps();
      currentMap = wantedMap;
      shownMap = currentMap;
      ArriveOnMap(&maps[currentMap], &player, monsters);
      ShowOnMinimap(&minimap, &maps[currentMap]);
      camera.target = CellToWorld(player.cell);
      editor.paletteScroll = 0.0f;
      if (!editor.showsAllBiomes) {
        editor.tileKind = RECIPES[maps[currentMap].biome].ground;
        editor.objectKind = RECIPES[maps[currentMap].biome].trees[0];
      }
    }
  }

  // De-Initialization
  //----------------------------------------------------------------------------
  SaveChangedMaps();

  UnloadTexture(pictureSheet);
  UnloadTexture(playerSheet);
  UnloadTexture(monsterSheet);
  UnloadTexture(weapons);
  MinimapUnload(&minimap);
  CloseWindow();

  return EXIT_SUCCESS;
}
