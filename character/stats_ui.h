#ifndef STATS_UI_H
#define STATS_UI_H

#include "raylib.h"

#include "stats.h"

// What the player sees of a character's stats (stats.h): bars for HP and SP,
// a window to spend stat points in, and the numbers that rise from whoever
// is hit. stats.c knows nothing of this file: the rules stay testable
// without a window.

#define STATS_UI_MAX_NUMBERS 32

// One number rising from where a blow landed
typedef struct {
  bool isActive;
  Vector2 position; // on screen
  float seconds;    // for how long it has been shown
  StatsHit hit;
} DamageNumber;

// Treat the fields as read-only outside stats_ui.c.
typedef struct {
  bool isWindowOpen;
  DamageNumber numbers[STATS_UI_MAX_NUMBERS];
} StatsUi;

StatsUi StatsUi_Create(void);

// Takes the keys and the mouse: C opens and closes the stat window, and a
// click on a [+] in it raises that stat. Also moves the damage numbers on.
// Call once per game frame.
void StatsUi_Update(StatsUi *ui, Stats *stats);

// True while the stat window is open and the mouse is over it: a click is
// then meant for the window and not for the game under it.
bool StatsUi_HasMouse(const StatsUi *ui);

// Shows the outcome of an attack rising from position: the damage in white,
// a critical one bigger and in yellow, "Miss" or "Lucky".
void StatsUi_AddHit(StatsUi *ui, Vector2 position, StatsHit hit);

// The HP and SP bars, with their numbers, with their top left corner at
// (x, y). Call between BeginDrawing and EndDrawing, like the two below.
void StatsUi_DrawBars(const Stats *stats, int x, int y);

// A thin HP bar, width pixels wide and centered on position: for above the
// head of an enemy.
void StatsUi_DrawSmallHpBar(const Stats *stats, Vector2 position, float width);

void StatsUi_DrawNumbers(const StatsUi *ui);

// The stat window, if it is open: every primary stat as base + bonus with
// the cost of its next point and a [+], and every derived stat.
void StatsUi_DrawWindow(const StatsUi *ui, const Stats *stats);

#endif // STATS_UI_H
