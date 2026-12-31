#ifndef SKILL_UI_H
#define SKILL_UI_H

#include "raylib.h"

#include "skill.h"

// The skill bar: the SKILLS_PER_JOB skills of the character's job (skill.h)
// side by side at the bottom of the window, in the middle. Each slot shows
// the skill's picture (skill_fx.h), its key, what it costs, and how long it
// is until it can be used again. A skill is asked for with its key, 1 to 4,
// or a click on its slot; the mouse over a slot says what the skill does.
// skill.c knows nothing of this file.

// The slot whose key was pressed or that was clicked this frame, or -1.
// Whether the skill can be used is for the caller to ask (Skills_State).
// Call once per game frame.
int SkillUi_Wanted(void);

// True while the mouse is over the bar: a click is then meant for it.
bool SkillUi_HasMouse(void);

// Draws the bar. activeSlot is the skill being cast or striking now, or -1;
// castShare is how far through its casting it is, 0 .. 1 (1 = cast).
// Call between BeginDrawing and EndDrawing, after the game.
void SkillUi_Draw(const SkillBook *book, const Stats *stats, int activeSlot,
                  float castShare);

#endif // SKILL_UI_H
