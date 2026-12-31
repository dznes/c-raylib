#include "skill_ui.h"

#include <stddef.h>

#include "skill_fx.h"

//------------------------------------------------------------------------------
// Settings
//------------------------------------------------------------------------------
#define FIRST_SLOT_KEY KEY_ONE // then 2, 3 and 4

#define SLOT_SIZE 52.0f
#define SLOT_PITCH 92.0f // from one slot to the next: room for the names
#define PADDING 8.0f
#define NAME_GAP 4.0f
#define BAR_MARGIN 8.0f // between the bar and the bottom of the window
#define TIP_WIDTH 300.0f
#define TIP_LINE 14

#define FONT_SIZE 20
#define SMALL_FONT_SIZE 10

#define PANEL_COLOR ((Color){16, 20, 31, 235})
#define SLOT_COLOR ((Color){32, 46, 55, 255})
#define LINE_COLOR ((Color){87, 114, 119, 255})
#define HOVER_COLOR ((Color){168, 181, 178, 255})
#define TEXT_COLOR ((Color){235, 237, 233, 255})
#define DIM_TEXT_COLOR ((Color){168, 181, 178, 255})
#define ACTIVE_COLOR ((Color){232, 193, 112, 255})
#define BUFF_COLOR ((Color){168, 202, 88, 255})
#define SP_COLOR ((Color){115, 190, 211, 255})
#define NO_SP_COLOR ((Color){207, 87, 60, 255})
#define COOLDOWN_COLOR ((Color){9, 10, 20, 200})

static const char *RAISE_NAMES[] = {
    [SKILL_RAISES_NOTHING] = "",     [SKILL_RAISES_STR] = "STR",
    [SKILL_RAISES_AGI] = "AGI",      [SKILL_RAISES_VIT] = "VIT",
    [SKILL_RAISES_INT] = "INT",      [SKILL_RAISES_DEX] = "DEX",
    [SKILL_RAISES_LUK] = "LUK",      [SKILL_RAISES_ASPD] = "attack speed %",
    [SKILL_RAISES_CRIT] = "critical %", [SKILL_RAISES_HIT] = "HIT",
    [SKILL_RAISES_FLEE] = "FLEE",    [SKILL_RAISES_DEF] = "DEF %",
    [SKILL_RAISES_MASTERY] = "damage",
};

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------
static Rectangle BarBounds(void) {
  float width = SLOT_PITCH * SKILLS_PER_JOB + 2.0f * PADDING;
  float height = 2.0f * PADDING + SLOT_SIZE + NAME_GAP + SMALL_FONT_SIZE;

  return (Rectangle){((float)GetScreenWidth() - width) / 2.0f,
                     (float)GetScreenHeight() - height - BAR_MARGIN, width,
                     height};
}

// SkillUi_Wanted and SkillUi_Draw both ask here, so a slot is where it is
// drawn.
static Rectangle SlotBounds(int slot) {
  Rectangle bar = BarBounds();

  return (Rectangle){bar.x + PADDING + SLOT_PITCH * (float)slot +
                         (SLOT_PITCH - SLOT_SIZE) / 2.0f,
                     bar.y + PADDING, SLOT_SIZE, SLOT_SIZE};
}

static int SlotUnderMouse(void) {
  for (int slot = 0; slot < SKILLS_PER_JOB; slot++)
    if (CheckCollisionPointRec(GetMousePosition(), SlotBounds(slot)))
      return slot;
  return -1;
}

static void Centered(const char *text, float middle, float y, int size,
                     Color color) {
  DrawText(text, (int)(middle - (float)MeasureText(text, size) / 2.0f), (int)y,
           size, color);
}

// What a skill does, in words, for the user it would be used by
static const char *Describe(const Skill *skill, const Stats *stats) {
  switch (skill->kind) {
  case SKILL_PHYSICAL:
    // The attack of a blow comes from STR, that of a bow from DEX
    return TextFormat(
        "Physical: %d x %d%% of ATK (%s)%s%s", skill->hits, skill->percent,
        stats->weapon.type == STATS_WEAPON_BOW ? "DEX" : "STR",
        skill->alwaysHits ? ", never misses" : "",
        skill->critBonus > 0
            ? TextFormat(", critical +%d%%", skill->critBonus)
            : "");
  case SKILL_MAGIC:
    return TextFormat("Magic: %d x %d%% of MATK (INT), never misses",
                      skill->hits, skill->percent);
  case SKILL_HEAL:
    return TextFormat("Heals %d HP (level and INT)",
                      Skills_HealAmount(stats, skill));
  default: {
    const char *text = "";
    for (int i = 0; i < SKILL_BUFF_EFFECTS; i++)
      if (skill->raises[i].what != SKILL_RAISES_NOTHING)
        text = TextFormat("%s%s%s +%d", text, (i > 0) ? ", " : "",
                          RAISE_NAMES[skill->raises[i].what],
                          skill->raises[i].amount);
    return TextFormat("%s for %.0f s", text, skill->buffSeconds);
  }
  }
}

static void DrawTip(const Skill *skill, const Stats *stats, Rectangle slot) {
  Rectangle bar = BarBounds();
  Rectangle tip = {slot.x + slot.width / 2.0f - TIP_WIDTH / 2.0f, 0,
                   TIP_WIDTH, 3.0f * TIP_LINE + 2.0f * PADDING + 8.0f};
  float cast = Skills_CastSeconds(stats, skill);

  tip.y = bar.y - tip.height - 4.0f;
  if (tip.x < 4.0f)
    tip.x = 4.0f;
  if (tip.x + tip.width > (float)GetScreenWidth() - 4.0f)
    tip.x = (float)GetScreenWidth() - 4.0f - tip.width;

  DrawRectangleRec(tip, PANEL_COLOR);
  DrawRectangleLinesEx(tip, 1.0f, LINE_COLOR);
  int x = (int)(tip.x + PADDING), y = (int)(tip.y + PADDING);
  DrawText(skill->name, x, y, FONT_SIZE, TEXT_COLOR);
  y += FONT_SIZE + 4;
  // TextFormat answers in a few buffers by turns: each text is drawn
  // before the next is made
  DrawText(Describe(skill, stats), x, y, SMALL_FONT_SIZE, TEXT_COLOR);
  y += TIP_LINE;
  DrawText(cast > 0.0f
               ? TextFormat("SP %d    cooldown %.0f s    cast %.1f s",
                            skill->spCost, skill->cooldown, cast)
               : TextFormat("SP %d    cooldown %.0f s", skill->spCost,
                            skill->cooldown),
           x, y, SMALL_FONT_SIZE, DIM_TEXT_COLOR);
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------
int SkillUi_Wanted(void) {
  for (int slot = 0; slot < SKILLS_PER_JOB; slot++)
    if (IsKeyPressed(FIRST_SLOT_KEY + slot))
      return slot;
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    return SlotUnderMouse();
  return -1;
}

bool SkillUi_HasMouse(void) {
  return CheckCollisionPointRec(GetMousePosition(), BarBounds());
}

void SkillUi_Draw(const SkillBook *book, const Stats *stats, int activeSlot,
                  float castShare) {
  Rectangle bar = BarBounds();
  int hovered = SlotUnderMouse();

  DrawRectangleRec(bar, PANEL_COLOR);
  DrawRectangleLinesEx(bar, 1.0f, LINE_COLOR);

  for (int slot = 0; slot < SKILLS_PER_JOB; slot++) {
    const Skill *skill = Skill_OfJob(book->job, slot);
    if (skill == NULL)
      continue;
    Rectangle box = SlotBounds(slot);
    SkillState state = Skills_State(book, stats, slot);
    float middle = box.x + box.width / 2.0f;

    DrawRectangleRec(box, SLOT_COLOR);
    SkillFx_DrawIcon(skill->fx, box);

    // What can't be used is dimmed: a cooldown from the top down, as much
    // as is left of it
    if (state == SKILL_ON_COOLDOWN) {
      float left = book->cooldown[slot] / skill->cooldown;
      DrawRectangleRec((Rectangle){box.x, box.y, box.width, box.height * left},
                       COOLDOWN_COLOR);
      Centered(TextFormat(book->cooldown[slot] < 10.0f ? "%.1f" : "%.0f",
                          book->cooldown[slot]),
               middle, box.y + (box.height - FONT_SIZE) / 2.0f, FONT_SIZE,
               TEXT_COLOR);
    } else if (state != SKILL_READY) {
      DrawRectangleRec(box, COOLDOWN_COLOR);
    }

    // The key, and the SP it costs
    DrawText(TextFormat("%d", slot + 1), (int)box.x + 4, (int)box.y + 3,
             SMALL_FONT_SIZE, TEXT_COLOR);
    const char *cost = TextFormat("%d", skill->spCost);
    DrawText(cost,
             (int)(box.x + box.width) - 4 - MeasureText(cost, SMALL_FONT_SIZE),
             (int)(box.y + box.height) - 3 - SMALL_FONT_SIZE, SMALL_FONT_SIZE,
             state == SKILL_NEEDS_SP ? NO_SP_COLOR : SP_COLOR);

    // A buff in effect: how long it still lasts, along the bottom
    if (book->buffSeconds[slot] > 0.0f && skill->buffSeconds > 0.0f)
      DrawRectangleRec((Rectangle){box.x, box.y + box.height - 3.0f,
                                   box.width * book->buffSeconds[slot] /
                                       skill->buffSeconds,
                                   3.0f},
                       BUFF_COLOR);

    Color edge = LINE_COLOR;
    if (slot == activeSlot)
      edge = ACTIVE_COLOR;
    else if (book->buffSeconds[slot] > 0.0f)
      edge = BUFF_COLOR;
    else if (slot == hovered)
      edge = HOVER_COLOR;
    DrawRectangleLinesEx(box, (slot == activeSlot) ? 2.0f : 1.0f, edge);

    // Being cast: a bar that fills over the slot
    if (slot == activeSlot && castShare < 1.0f)
      DrawRectangleRec((Rectangle){box.x, box.y - 5.0f, box.width * castShare,
                                   3.0f},
                       ACTIVE_COLOR);

    Centered(skill->name, middle, box.y + box.height + NAME_GAP,
             SMALL_FONT_SIZE, state == SKILL_READY ? TEXT_COLOR : DIM_TEXT_COLOR);
  }

  if (hovered >= 0 && Skill_OfJob(book->job, hovered) != NULL)
    DrawTip(Skill_OfJob(book->job, hovered), stats, SlotBounds(hovered));
}
