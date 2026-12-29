#pragma once

#include <stdbool.h>

#define FULLSCREEN false
#define SCREEN_WIDTH 1200
#define SCREEN_HEIGHT 800
#define FPS 60
#define SCREEN_TITLE "Isometric Tiles Experiment"
#define BG_COLOR BLACK

#define TILE_SCALE 2                      // used to change the size of the tiles
#define IMG_ARRAY_SIZE 5                  // number of assets to be used as tiles
#define AMPLITUDE 32                      // determins the height of each individual tile
#define MAX_AMPLITUDE (AMPLITUDE * 5)     // max height of an individual tile allowed
#define OSCIl_SPEED 2                     // oscillation speed
#define MAX_OSCIL_SPEED (OSCIl_SPEED * 3) // max oscillation speed allowed
#define GRID_SIZE 15                      // GRID_SIZE * GRID_SIZE is the total number of tiles
#define MAX_GRID_SIZE 50                  // max grid size allowed
#define OSCIL_OPTION 9                    // different height functions for an indivdual tile
#define DIST_STDDEV 2                     // standard deviation for the normal distribution
#define SHOW_TEXT true                    // whether to show text or not
