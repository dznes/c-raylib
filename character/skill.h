#ifndef SKILL_H
#define SKILL_H

#include <stdbool.h>

#include "stats.h"

// The active skills of the jobs: every job has SKILLS_PER_JOB of them, in
// the slots of the skill bar (skill_ui.h). Like stats.c this is pure logic:
// nothing here draws or knows about raylib, so it is tested without a window
// (skill_test.c, which also checks that the jobs are balanced).
//
// A skill is used with the weapon in hand and shown by that weapon's own
// attack. What it does goes by its kind:
// - Physical: blows of the weapon, each skill's percent of a normal one. The
//   base attack is the wielder's ATK, from STR with a melee weapon and from
//   DEX with a bow, as for a normal attack (Stats_PhysicalAttack).
// - Magic: spells, each a percent of MATK, which comes from INT. Magic
//   always lands (Stats_MagicDamage).
// - Heal: gives the user HP back, by its level and INT.
// - Buff: raises some of the user's numbers for a while.
// A skill costs SP when it is used and then can't be used again until its
// cooldown is over. A spell may take time to cast, which DEX shortens
// (Stats_CastTime).

#define SKILLS_PER_JOB 4
#define SKILL_MAX_HITS 8
#define SKILL_BUFF_EFFECTS 3

typedef enum {
  SKILL_PHYSICAL = 0,
  SKILL_MAGIC,
  SKILL_HEAL,
  SKILL_BUFF,
} SkillKind;

// What a buff raises
typedef enum {
  SKILL_RAISES_NOTHING = 0,
  SKILL_RAISES_STR,
  SKILL_RAISES_AGI,
  SKILL_RAISES_VIT,
  SKILL_RAISES_INT,
  SKILL_RAISES_DEX,
  SKILL_RAISES_LUK,
  SKILL_RAISES_ASPD,    // percent faster attacks
  SKILL_RAISES_CRIT,    // percent
  SKILL_RAISES_HIT,
  SKILL_RAISES_FLEE,
  SKILL_RAISES_DEF,     // hard defense, percent
  SKILL_RAISES_MASTERY, // flat damage on every blow
} SkillRaise;

typedef struct {
  SkillRaise what;
  int amount;
} SkillBuffEffect;

// How a skill looks when it goes off: skill_fx.c draws it. Every skill has
// its own, a shape in a color, and most a picture besides.
typedef enum {
  SKILL_FX_SLASH = 0, // arcs cut across the target
  SKILL_FX_STAB,      // streaks driven through the target
  SKILL_FX_BURST,     // a ring and spikes thrown out from the target
  SKILL_FX_BOLTS,     // bolts falling on the target from above
  SKILL_FX_PILLAR,    // a column rising where the target stands
  SKILL_FX_NOVA,      // rings widening on the ground under the target
  SKILL_FX_STORM,     // shards whirling around the target
  SKILL_FX_METEOR,    // balls falling aslant and bursting
  SKILL_FX_SHOTS,     // streaks flying from the user to the target
  SKILL_FX_BEAM,      // a ray from the user to the target
  SKILL_FX_AURA,      // sparks rising around the user
  SKILL_FX_HEAL,      // crosses rising around the user
  SKILL_FX_SHOCKWAVE, // a ring widening on the ground around the user
  SKILL_FX_CROSS,     // a cross of light on the target
  SKILL_FX_SPIN,      // blades circling the target
  SKILL_FX_RAIN,      // many small streaks falling around the target
  SKILL_FX_STYLE_COUNT
} SkillFxStyle;

// The picture a skill is shown with besides: an animation out of
// resources/effects.png, which tools/make_effect_sheets.py puts together.
// skill_fx.c knows where each one goes and how it plays.
typedef enum {
  SKILL_SPRITE_NONE = 0,
  SKILL_SPRITE_FIRE_RING,    // a ring of fire flaring up on the ground
  SKILL_SPRITE_EXPLOSION,    // fire turning to smoke
  SKILL_SPRITE_LAVA_BLAST,   // the ground thrown up, glowing
  SKILL_SPRITE_DUST_RING,    // dust driven out over the ground
  SKILL_SPRITE_HIT,          // the star of a blow landing
  SKILL_SPRITE_STRIKE,       // the cut of a blade
  SKILL_SPRITE_LIGHT_BALL,   // a ball of light coming down on the target
  SKILL_SPRITE_BLUE_FIRE,    // cold flames rising
  SKILL_SPRITE_FLAME,        // the same in the skill's color
  SKILL_SPRITE_CLAW,         // a hand reaching up out of the ground
  SKILL_SPRITE_FLASH_SIGN,   // the brushed sign of a flash of the blade
  SKILL_SPRITE_IMPACT_DUST,  // dust and lines thrown from a thrust
  SKILL_SPRITE_POISON,       // clouds, in the skill's color
  SKILL_SPRITE_CRACKS,       // the ground cracking, glowing
  SKILL_SPRITE_RINGS,        // rings left in the air by something fast
  SKILL_SPRITE_SPIKE,        // a spiked burst thrown one way
  SKILL_SPRITE_FIREBALL,     // a drop of fire
  SKILL_SPRITE_ROCK,         // a glowing rock
  SKILL_SPRITE_THUNDER_BALL, // a ball of lightning
  SKILL_SPRITE_LIGHTNING,    // a bolt of lightning striking the ground
  SKILL_SPRITE_ICE_SHARD,    // a splinter of ice, turning
  SKILL_SPRITE_RAINBOW,      // a shimmer of many colors
  SKILL_SPRITE_WOLF,         // the head of a wolf, baring its teeth
  SKILL_SPRITE_WINGS,        // a pair of wings opening
  SKILL_SPRITE_ANGEL,        // an angel
  SKILL_SPRITE_FEATHER,      // a feather, turning
  SKILL_SPRITE_CHERUB,       // a small winged helper
  SKILL_SPRITE_FIST,         // a fist flying
  SKILL_SPRITE_COUNT
} SkillSprite;

typedef struct {
  SkillFxStyle style;
  unsigned char red, green, blue;
  int count; // of arcs, bolts, sparks...
  SkillSprite sprite;
} SkillFx;

typedef struct {
  const char *name;
  SkillKind kind;

  // Physical and magic: how many blows, and the percent of a normal attack
  // (of MATK for magic) each of them is
  int hits, percent;
  bool alwaysHits; // physical: the target's flee and luck don't save it
  int critBonus;   // physical: percent added to the chance of a critical

  int healFactor; // heal: HP = [(level + INT) / 8] * healFactor

  // Buff: what it raises, and for how long
  SkillBuffEffect raises[SKILL_BUFF_EFFECTS];
  float buffSeconds;

  int spCost;
  float cooldown;    // seconds
  float castSeconds; // at 0 DEX

  SkillFx fx;
} Skill;

// The skill in a slot (0 .. SKILLS_PER_JOB - 1) of a job's bar. NULL for a
// slot or a job there isn't.
const Skill *Skill_OfJob(JobId job, int slot);

// What a character has of its job's skills at the moment: the cooldowns
// running and the buffs in effect.
// Treat the fields as read-only outside skill.c.
typedef struct {
  JobId job;
  float cooldown[SKILLS_PER_JOB];    // seconds left
  float buffSeconds[SKILLS_PER_JOB]; // seconds left of the slot's buff
} SkillBook;

SkillBook Skills_Create(JobId job);

// Gives stats another job. The buffs of the old job end and no cooldown is
// left running. Recalculates.
void Skills_SetJob(SkillBook *book, Stats *stats, JobId job);

// Lets time pass: cooldowns run down, and a buff that runs out is taken off
// stats again. Call once per game frame.
void Skills_Update(SkillBook *book, Stats *stats, float deltaTime);

typedef enum {
  SKILL_READY = 0,
  SKILL_ON_COOLDOWN,
  SKILL_NEEDS_SP,
  SKILL_UNAVAILABLE, // no such slot, or the user is dead
} SkillState;

SkillState Skills_State(const SkillBook *book, const Stats *stats, int slot);

// Starts a skill: takes its SP and starts its cooldown. False, and nothing
// changes, unless it is SKILL_READY. What the skill does happens later,
// when the blow lands: Skills_Strike.
bool Skills_Begin(SkillBook *book, Stats *stats, int slot);

// Seconds the user takes to cast a skill before it strikes.
float Skills_CastSeconds(const Stats *stats, const Skill *skill);

// The HP a heal gives a user.
int Skills_HealAmount(const Stats *stats, const Skill *skill);

typedef struct {
  int hitCount; // of a physical or magic skill that had a target
  StatsHit hits[SKILL_MAX_HITS];
  int healed; // HP a heal gave back
  bool isBuffed;
} SkillResult;

// A skill that was begun goes off. A physical or magic one strikes target,
// if there is one (NULL = it strikes nothing): the hits are in the result,
// and like Stats_PhysicalAttack this takes nothing off the target's HP. A
// heal gives user its HP, a buff raises user's numbers and recalculates.
SkillResult Skills_Strike(SkillBook *book, Stats *user, const Stats *target,
                          int slot, StatsRoll roll);

#endif // SKILL_H
