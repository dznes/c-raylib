#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "raylib.h"
#include "raymath.h"

// The player and its weapon are in ../character and the monster in
// ../monster; both play their animations with ../animation
#include "../character/player.h"
#include "../character/weapon.h"
#include "../monster/monster.h"
#include "definitions.h" // window constants
#include "enemy.h"
#include "lighting.h"
#include "tileset.h"

// Laid over the tiles an attack reaches: a subtle gray for the player's, a
// light red for the monster's
#define ATTACK_SHADE_COLOR ((Color){130, 130, 130, 90})
#define MONSTER_ATTACK_SHADE_COLOR ((Color){255, 95, 95, 120})

// The weapon the player starts with: see WeaponKind in weapon.h for the
// others, which this key switches to, one after the other
#define PLAYER_WEAPON WEAPON_SWORD
#define SWITCH_WEAPON_KEY KEY_S

#define PLAYER_HELP_TEXT \
  "arrow keys to move, A to attack, S to switch weapon, space to roll"
#define PLAYER_HELP_FONT_SIZE 20
#define LIGHTING_HELP_FONT_SIZE 10

// Height of a character for its shadow, in tiles: sets the shadow's length.
// Lower than the sprite really is, to keep the shadow subtle.
#define CHARACTER_HEIGHT_IN_TILES 0.8f

// Where the enemy starts: this many tile widths to the right of the player
#define ENEMY_START_TILES_RIGHT 3.0f

// Where the monster starts: this many tile widths to the left of the player
#define MONSTER_START_TILES_LEFT 3.0f

// Everything standing on the grid, for drawing it between the right tiles
typedef enum {
  STANDER_PLAYER,
  STANDER_ENEMY,
  STANDER_MONSTER,
  STANDER_COUNT
} StanderKind;

typedef struct {
  StanderKind kind;
  int order;     // number of tiles drawn before it (see TilesetDrawOrder)
  float screenY; // on the same tile, the one higher up the screen is behind
} Stander;

// True if a is drawn before b: it stands further back
static bool StandsBehind(Stander a, Stander b) {
  return (a.order < b.order) ||
         (a.order == b.order && a.screenY < b.screenY);
}

// Draws the player or the enemy's body as high and as lit as the tile it
// stands on. tint is multiplied into its picture (WHITE = as it is).
static void DrawCharacter(const Player *character, Color tint,
                          const Tileset *tileset, Vector2 center) {
  float elevation = TilesetAltitudeAt(tileset, center, character->position);
  Color light = TilesetLightAt(tileset, center, character->position);

  PlayerDraw(character, elevation, ColorTint(light, tint));
}

// Draws a character's shadow lying on the ground, pointing away from the light
static void DrawCharacterShadow(const Player *character,
                                const Tileset *tileset, Vector2 center,
                                const Lighting *lighting) {
  float elevation = TilesetAltitudeAt(tileset, center, character->position);
  Vector2 shadow = TilesetGroundOffset(
      tileset, Vector2Scale(LightingShadowDirection(lighting),
                            CHARACTER_HEIGHT_IN_TILES));

  PlayerDrawShadow(character, elevation, shadow,
                   LightingShadowStrength(lighting));
}

// Draws the monster as high and as lit as the tile it stands on
static void DrawMonster(const Monster *monster, const Tileset *tileset,
                        Vector2 center) {
  float elevation = TilesetAltitudeAt(tileset, center, monster->position);
  Color light = TilesetLightAt(tileset, center, monster->position);

  MonsterDraw(monster, elevation, light);
}

// Draws the monster's shadow, like a character's
static void DrawMonsterShadow(const Monster *monster, const Tileset *tileset,
                              Vector2 center, const Lighting *lighting) {
  float elevation = TilesetAltitudeAt(tileset, center, monster->position);
  Vector2 shadow = TilesetGroundOffset(
      tileset, Vector2Scale(LightingShadowDirection(lighting),
                            CHARACTER_HEIGHT_IN_TILES));

  MonsterDrawShadow(monster, elevation, shadow,
                    LightingShadowStrength(lighting));
}

// Where a position on the grid is on screen after the grid moved from
// oldCenter to newCenter and its tiles went from oldTileSize to newTileSize:
// on the same spot of the same tile
static Vector2 FollowGrid(Vector2 position, Vector2 oldCenter,
                          Vector2 oldTileSize, Vector2 newCenter,
                          Vector2 newTileSize) {
  if (oldTileSize.x <= 0.0f || oldTileSize.y <= 0.0f)
    return position;

  return (Vector2){
      newCenter.x + (position.x - oldCenter.x) * newTileSize.x / oldTileSize.x,
      newCenter.y + (position.y - oldCenter.y) * newTileSize.y / oldTileSize.y,
  };
}

int main(void) {
  // Initialization
  //----------------------------------------------------------------------------
  srand((unsigned int)time(NULL)); // the tileset picks its tiles with rand()

  const Color backgroundColor = BG_COLOR;
  // Opposite of the background color
  const Color foregroundColor = {(unsigned char)(255 - backgroundColor.r),
                                 (unsigned char)(255 - backgroundColor.g),
                                 (unsigned char)(255 - backgroundColor.b), 255};

  SetTargetFPS(FPS);
  SetTraceLogLevel(LOG_ERROR);
  SetConfigFlags(FLAG_WINDOW_RESIZABLE); // must come BEFORE InitWindow

  if (FULLSCREEN) {
    // The monitor size can't be queried before InitWindow;
    // 0x0 means "use the monitor size"
    InitWindow(0, 0, SCREEN_TITLE);
    ToggleFullscreen();
  } else {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_TITLE);
  }

  Tileset tileset = TilesetCreate();
  if (!tileset.loaded) {
    printf("Texture loading failed\n");
    TilesetUnload(&tileset);
    CloseWindow();
    return EXIT_FAILURE;
  }
  printf("Loaded texture successfully\n");

  Lighting lighting = LightingCreate();

  const Vector2 startPosition = {(float)GetScreenWidth() / 2.0f,
                                 (float)GetScreenHeight() / 2.0f};
  Player player = PlayerCreate(startPosition);

  Weapon weapon = WeaponCreate(PLAYER_WEAPON);
  if (!weapon.sprites.id)
    printf("Weapon texture loading failed\n");

  const float enemyDistance =
      TilesetTileSize(&tileset).x * ENEMY_START_TILES_RIGHT;
  Enemy enemy = EnemyCreate(
      (Vector2){startPosition.x + enemyDistance, startPosition.y});

  // The monster stands guard to the left
  Monster monster = MonsterCreate((Vector2){
      startPosition.x - TilesetTileSize(&tileset).x * MONSTER_START_TILES_LEFT,
      startPosition.y});
  if (!monster.spriteSheet.id)
    printf("Monster texture loading failed\n");

  // Where the grid was and how big its tiles were, the last game frame
  Vector2 gridCenter = startPosition;
  Vector2 gridTileSize = TilesetTileSize(&tileset);

  // Main game loop
  while (!WindowShouldClose()) {
    // Update
    //--------------------------------------------------------------------------
    TilesetUpdate(&tileset);
    LightingUpdate(&lighting);

    const Vector2 screenCenter = {(float)GetScreenWidth() / 2.0f,
                                  (float)GetScreenHeight() / 2.0f};

    // Positions are in screen pixels, but the grid follows the middle of the
    // window and its tiles are resized with it: everything standing on the
    // grid is moved along, so that it stays on its tile
    const Vector2 tileSize = TilesetTileSize(&tileset);
    player.position = FollowGrid(player.position, gridCenter, gridTileSize,
                                 screenCenter, tileSize);
    enemy.body.position = FollowGrid(enemy.body.position, gridCenter,
                                     gridTileSize, screenCenter, tileSize);
    monster.position = FollowGrid(monster.position, gridCenter, gridTileSize,
                                  screenCenter, tileSize);
    gridCenter = screenCenter;
    gridTileSize = tileSize;

    // The player takes up one tile and stops at the edges of the tile grid
    PlayerSetFootprint(&player, TilesetTileSize(&tileset));
    Vector2 gridCorners[TILESET_CORNER_COUNT];
    TilesetGetCorners(&tileset, screenCenter, gridCorners);
    PlayerUpdate(&player, gridCorners, TILESET_CORNER_COUNT);

    // Not in the middle of a blow, which would change its sweep
    if (IsKeyPressed(SWITCH_WEAPON_KEY) && player.state != PLAYER_ATTACK)
      WeaponSwitch(&weapon);

    // The enemy acts, and blows are exchanged
    EnemyUpdate(&enemy, &player, &tileset, screenCenter);

    // The monster acts too, and blows are exchanged with it
    MonsterUpdate(&monster, &player, &tileset, screenCenter);

    // While the player or the monster attacks, the tiles its blow reaches
    // are shaded
    TilesetClearMarks(&tileset);
    if (player.state == PLAYER_ATTACK)
      TilesetMarkHitBox(&tileset, screenCenter, player.position,
                        PlayerFacing(&player), PLAYER_HIT_BOX_IS_WIDE,
                        ATTACK_SHADE_COLOR);
    MonsterMarkHitBox(&monster, &tileset, screenCenter,
                      MONSTER_ATTACK_SHADE_COLOR);

    // The player carries the torch
    TilesetLight(&tileset, screenCenter, &lighting, player.position);

    // Draw
    //--------------------------------------------------------------------------
    BeginDrawing();

    ClearBackground(backgroundColor);

    // The tiles are drawn from the back of the grid to the front. Everything
    // standing on the grid is drawn in the middle of that, after the tiles
    // behind it and before the ones in front, which hide it when they are
    // raised.
    Stander standers[STANDER_COUNT] = {
        {STANDER_PLAYER,
         TilesetDrawOrder(&tileset, screenCenter, player.position),
         player.position.y},
        {STANDER_ENEMY,
         TilesetDrawOrder(&tileset, screenCenter, enemy.body.position),
         enemy.body.position.y},
        {STANDER_MONSTER,
         TilesetDrawOrder(&tileset, screenCenter, monster.position),
         monster.position.y},
    };

    // From the back to the front (an insertion sort: there are only a few)
    for (int i = 1; i < STANDER_COUNT; i++) {
      Stander moved = standers[i];
      int place = i;
      while (place > 0 && StandsBehind(moved, standers[place - 1])) {
        standers[place] = standers[place - 1];
        place--;
      }
      standers[place] = moved;
    }

    int tilesDrawn = 0;
    for (int i = 0; i < STANDER_COUNT; i++) {
      TilesetDrawTiles(&tileset, screenCenter, foregroundColor, tilesDrawn,
                       standers[i].order);
      tilesDrawn = standers[i].order;

      switch (standers[i].kind) {
      case STANDER_PLAYER:
        DrawCharacter(&player, WHITE, &tileset, screenCenter);
        WeaponDraw(&weapon, &player,
                   TilesetAltitudeAt(&tileset, screenCenter, player.position),
                   TilesetLightAt(&tileset, screenCenter, player.position));
        break;
      case STANDER_ENEMY:
        DrawCharacter(&enemy.body, ENEMY_TINT, &tileset, screenCenter);
        break;
      default: // STANDER_MONSTER
        DrawMonster(&monster, &tileset, screenCenter);
        break;
      }
    }
    TilesetDrawTiles(&tileset, screenCenter, foregroundColor, tilesDrawn,
                     TilesetTileCount(&tileset));

    // The light is always behind the scene, so shadows fall on the tiles in
    // front and are drawn after them
    DrawCharacterShadow(&player, &tileset, screenCenter, &lighting);
    DrawCharacterShadow(&enemy.body, &tileset, screenCenter, &lighting);
    DrawMonsterShadow(&monster, &tileset, screenCenter, &lighting);

    if (SHOW_TEXT) {
      TilesetDrawInfo(&tileset, foregroundColor);

      // Top right: the tileset's own text fills the left side
      int helpWidth = MeasureText(PLAYER_HELP_TEXT, PLAYER_HELP_FONT_SIZE);
      DrawText(PLAYER_HELP_TEXT, GetScreenWidth() - helpWidth - 5, 5,
               PLAYER_HELP_FONT_SIZE, foregroundColor);

      const char *lightingHelp = LightingDescribe(&lighting);
      helpWidth = MeasureText(lightingHelp, LIGHTING_HELP_FONT_SIZE);
      DrawText(lightingHelp, GetScreenWidth() - helpWidth - 5,
               5 + PLAYER_HELP_FONT_SIZE + 5, LIGHTING_HELP_FONT_SIZE,
               foregroundColor);
    }

    EndDrawing();
  }

  // De-Initialization
  //----------------------------------------------------------------------------
  WeaponUnload(&weapon);
  MonsterUnload(&monster);
  EnemyUnload(&enemy);
  PlayerUnload(&player);
  TilesetUnload(&tileset);
  CloseWindow();

  return EXIT_SUCCESS;
}
