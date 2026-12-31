#include "stats_ui.h"

//------------------------------------------------------------------------------
// Settings
//------------------------------------------------------------------------------
#define TOGGLE_WINDOW_KEY KEY_C

#define WINDOW_WIDTH 300.0f
#define WINDOW_HEIGHT 452.0f
#define WINDOW_MARGIN 10.0f // between the window and the edge of the screen
#define WINDOW_TOP 50.0f
#define PADDING 12
#define ROW_HEIGHT 24
#define FIRST_STAT_ROW 62 // from the top of the window to the first stat
#define BUTTON_SIZE 20.0f

#define BAR_WIDTH 220
#define BAR_HEIGHT 16
#define BAR_GAP 4

#define NUMBER_SECONDS 0.9f // how long a damage number is shown
#define NUMBER_RISE 70.0f   // pixels it rises in that time

#define FONT_SIZE 20
#define SMALL_FONT_SIZE 10

#define PANEL_COLOR ((Color){16, 20, 31, 235})
#define LINE_COLOR ((Color){87, 114, 119, 255})
#define TEXT_COLOR ((Color){235, 237, 233, 255})
#define DIM_TEXT_COLOR ((Color){168, 181, 178, 255})
#define BONUS_COLOR ((Color){168, 202, 88, 255})
#define BUTTON_COLOR ((Color){32, 46, 55, 255})
#define BUTTON_HOVER_COLOR ((Color){57, 74, 80, 255})
#define HP_COLOR ((Color){165, 48, 48, 255})
#define SP_COLOR ((Color){60, 94, 139, 255})
#define BAR_BACK_COLOR ((Color){36, 21, 39, 255})
#define CRITICAL_COLOR ((Color){232, 193, 112, 255})
#define MISS_COLOR ((Color){168, 181, 178, 255})

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------
static Rectangle WindowBounds(void) {
  return (Rectangle){(float)GetScreenWidth() - WINDOW_WIDTH - WINDOW_MARGIN,
                     WINDOW_TOP, WINDOW_WIDTH, WINDOW_HEIGHT};
}

// The [+] of a stat's row. StatsUi_Update and StatsUi_DrawWindow both ask
// here, so the button is where it is drawn.
static Rectangle RaiseButton(StatKind kind) {
  Rectangle window = WindowBounds();

  return (Rectangle){window.x + window.width - PADDING - BUTTON_SIZE,
                     window.y + FIRST_STAT_ROW + (float)kind * ROW_HEIGHT,
                     BUTTON_SIZE, BUTTON_SIZE};
}

static void DrawBar(int x, int y, int width, int height, int value, int max,
                    Color color) {
  float share = (max > 0) ? (float)value / (float)max : 0.0f;

  DrawRectangle(x, y, width, height, BAR_BACK_COLOR);
  DrawRectangle(x, y, (int)((float)width * share), height, color);
  DrawRectangleLines(x, y, width, height, LINE_COLOR);
}

// One line of the list of derived stats, at *y, which moves down a line
static void DerivedLine(int x, int *y, const char *text) {
  DrawText(text, x, *y, SMALL_FONT_SIZE, TEXT_COLOR);
  *y += 14;
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------
StatsUi StatsUi_Create(void) { return (StatsUi){0}; }

void StatsUi_Update(StatsUi *ui, Stats *stats) {
  if (IsKeyPressed(TOGGLE_WINDOW_KEY))
    ui->isWindowOpen = !ui->isWindowOpen;

  if (ui->isWindowOpen && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    for (int kind = 0; kind < STAT_COUNT; kind++)
      if (CheckCollisionPointRec(GetMousePosition(),
                                 RaiseButton((StatKind)kind)))
        Stats_Raise(stats, (StatKind)kind); // does nothing if it can't

  for (int i = 0; i < STATS_UI_MAX_NUMBERS; i++) {
    DamageNumber *number = &ui->numbers[i];
    if (!number->isActive)
      continue;
    number->seconds += GetFrameTime();
    if (number->seconds >= NUMBER_SECONDS)
      number->isActive = false;
  }
}

bool StatsUi_HasMouse(const StatsUi *ui) {
  return ui->isWindowOpen &&
         CheckCollisionPointRec(GetMousePosition(), WindowBounds());
}

void StatsUi_AddHit(StatsUi *ui, Vector2 position, StatsHit hit) {
  // The first one free, or else the oldest
  DamageNumber *chosen = &ui->numbers[0];
  for (int i = 0; i < STATS_UI_MAX_NUMBERS; i++) {
    DamageNumber *number = &ui->numbers[i];
    if (!number->isActive) {
      chosen = number;
      break;
    }
    if (number->seconds > chosen->seconds)
      chosen = number;
  }

  // A little to one side or the other, so that numbers in a row don't hide
  // each other
  position.x += (float)GetRandomValue(-14, 14);
  *chosen = (DamageNumber){true, position, 0.0f, hit};
}

void StatsUi_DrawBars(const Stats *stats, int x, int y) {
  DrawBar(x, y, BAR_WIDTH, BAR_HEIGHT, stats->hp, stats->derived.maxHp,
          HP_COLOR);
  DrawText(TextFormat("HP %d / %d", stats->hp, stats->derived.maxHp), x + 6,
           y + 3, SMALL_FONT_SIZE, TEXT_COLOR);

  y += BAR_HEIGHT + BAR_GAP;
  DrawBar(x, y, BAR_WIDTH, BAR_HEIGHT, stats->sp, stats->derived.maxSp,
          SP_COLOR);
  DrawText(TextFormat("SP %d / %d", stats->sp, stats->derived.maxSp), x + 6,
           y + 3, SMALL_FONT_SIZE, TEXT_COLOR);
}

void StatsUi_DrawSmallHpBar(const Stats *stats, Vector2 position, float width) {
  DrawBar((int)(position.x - width / 2), (int)position.y, (int)width, 6,
          stats->hp, stats->derived.maxHp, HP_COLOR);
}

void StatsUi_DrawNumbers(const StatsUi *ui) {
  for (int i = 0; i < STATS_UI_MAX_NUMBERS; i++) {
    const DamageNumber *number = &ui->numbers[i];
    if (!number->isActive)
      continue;

    const char *text = TextFormat("%d", number->hit.damage);
    Color color = WHITE;
    int size = FONT_SIZE;
    if (number->hit.kind == STATS_HIT_CRITICAL) {
      text = TextFormat("%d!", number->hit.damage);
      color = CRITICAL_COLOR;
      size = FONT_SIZE + 10;
    } else if (number->hit.kind == STATS_HIT_MISS) {
      text = "Miss";
      color = MISS_COLOR;
    } else if (number->hit.kind == STATS_HIT_LUCKY) {
      text = "Lucky";
      color = BONUS_COLOR;
    }

    // It rises, and fades out over its second half
    float age = number->seconds / NUMBER_SECONDS;
    float opacity = (age < 0.5f) ? 1.0f : 2.0f * (1.0f - age);
    int x = (int)number->position.x - MeasureText(text, size) / 2;
    int y = (int)(number->position.y - age * NUMBER_RISE);

    DrawText(text, x + 1, y + 1, size, Fade(BLACK, opacity)); // a shadow
    DrawText(text, x, y, size, Fade(color, opacity));
  }
}

void StatsUi_DrawWindow(const StatsUi *ui, const Stats *stats) {
  if (!ui->isWindowOpen)
    return;

  Rectangle window = WindowBounds();
  int x = (int)window.x + PADDING, y = (int)window.y + PADDING;
  const DerivedStats *derived = &stats->derived;

  DrawRectangleRec(window, PANEL_COLOR);
  DrawRectangleLinesEx(window, 1.0f, LINE_COLOR);
  DrawText(TextFormat("%s  level %d", Stats_JobName(stats->job), stats->level),
           x, y, FONT_SIZE, TEXT_COLOR);
  DrawText(TextFormat("Stat points: %d", stats->statPoints), x, y + 26,
           SMALL_FONT_SIZE, DIM_TEXT_COLOR);

  // The primary stats, each with the cost of its next point and a [+]
  for (int kind = 0; kind < STAT_COUNT; kind++) {
    // Reading only: the cast drops the const for Stats_Primary
    const Stat *stat = Stats_Primary((Stats *)stats, (StatKind)kind);
    Rectangle button = RaiseButton((StatKind)kind);
    int rowY = (int)button.y;
    bool canRaise = Stats_CanRaise(stats, (StatKind)kind);

    DrawText(Stats_Name((StatKind)kind), x, rowY, FONT_SIZE, TEXT_COLOR);
    DrawText(TextFormat("%d", stat->base), x + 60, rowY, FONT_SIZE, TEXT_COLOR);
    DrawText(TextFormat("+ %d", stat->bonus), x + 100, rowY, FONT_SIZE,
             (stat->bonus > 0) ? BONUS_COLOR : DIM_TEXT_COLOR);
    if (stat->base < STAT_BASE_CAP)
      DrawText(TextFormat("next: %d pt", Stats_RaiseCost(stat->base)), x + 160,
               rowY + 5, SMALL_FONT_SIZE, DIM_TEXT_COLOR);

    bool isHovered =
        canRaise && CheckCollisionPointRec(GetMousePosition(), button);
    DrawRectangleRec(button, isHovered ? BUTTON_HOVER_COLOR : BUTTON_COLOR);
    DrawRectangleLinesEx(button, 1.0f, LINE_COLOR);
    DrawText("+", (int)button.x + 5, (int)button.y, FONT_SIZE,
             canRaise ? TEXT_COLOR : LINE_COLOR);
  }

  // The derived stats
  y = (int)window.y + FIRST_STAT_ROW + STAT_COUNT * ROW_HEIGHT + 10;
  DrawLine(x, y, (int)(window.x + window.width) - PADDING, y, LINE_COLOR);
  y += 10;

  // Each line is drawn as soon as it is made: TextFormat reuses a few
  // buffers, so text made earlier doesn't last
  DerivedLine(x, &y, TextFormat("Weapon  %s",
                                Stats_WeaponName(stats->weapon.type)));
  DerivedLine(x, &y,
              TextFormat("ATK  %d + %d", derived->atk, stats->weapon.atk));
  DerivedLine(x, &y, TextFormat("MATK  %d ~ %d", derived->matkMin,
                                derived->matkMax));
  DerivedLine(x, &y, TextFormat("HIT  %d", derived->hit));
  DerivedLine(x, &y, TextFormat("FLEE  %d", derived->flee));
  DerivedLine(x, &y, TextFormat("CRIT  %.1f%%", derived->crit));
  DerivedLine(x, &y,
              TextFormat("Perfect dodge  %d%%", derived->perfectDodge));
  DerivedLine(x, &y, TextFormat("Soft MDEF  %d", derived->softMdef));
  DerivedLine(x, &y, TextFormat("ASPD  %.1f", derived->aspd));
  DerivedLine(x, &y,
              TextFormat("Hits per second  %.2f", derived->hitsPerSecond));
  DerivedLine(x, &y, TextFormat("Cast time  x%.2f", derived->castMultiplier));
  DerivedLine(x, &y, TextFormat("Max HP  %d", derived->maxHp));
  DerivedLine(x, &y, TextFormat("Max SP  %d", derived->maxSp));
  DerivedLine(x, &y, TextFormat("HP regen  %d / %.0f s", derived->hpRegen,
                                STATS_HP_REGEN_SECONDS));
  DerivedLine(x, &y, TextFormat("SP regen  %d / %.0f s", derived->spRegen,
                                STATS_SP_REGEN_SECONDS));
}
