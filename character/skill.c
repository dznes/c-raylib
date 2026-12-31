#include "skill.h"

#include <stddef.h>

//------------------------------------------------------------------------------
// The skills
//------------------------------------------------------------------------------
// The four slots of every job are laid out alike, so that the jobs can be
// weighed against each other:
// 1. a quick skill: cheap, back after 3 seconds
// 2. a stronger one, back after 7 to 9
// 3. the job's heaviest, back after 10 to 13
// 4. a buff, or for the acolyte and the priest a heal in slot 3 too
// The numbers are tuned with the fights skill_test.c plays out: at the
// same level, with the stats and the weapon a job is built for, the first
// jobs deal about the same damage as each other, the second jobs about a
// quarter more, and the novice less. The acolyte and the priest deal less
// than the others of their rank: they heal instead.

#define FX(style, red, green, blue, count, sprite)                            \
  { SKILL_FX_##style, red, green, blue, count, SKILL_SPRITE_##sprite }

static const Skill SKILLS[JOB_COUNT][SKILLS_PER_JOB] = {
    [JOB_NOVICE] =
        {
            {.name = "Power Hit", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 175, .spCost = 3, .cooldown = 3.0f,
             .fx = FX(BURST, 232, 226, 200, 6, HIT)},
            {.name = "Sure Strike", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 165, .alwaysHits = true, .spCost = 4, .cooldown = 7.0f,
             .fx = FX(STAB, 205, 205, 225, 1, IMPACT_DUST)},
            {.name = "Flurry", .kind = SKILL_PHYSICAL, .hits = 3,
             .percent = 75, .spCost = 5, .cooldown = 10.0f,
             .fx = FX(SLASH, 224, 200, 160, 3, STRIKE)},
            {.name = "First Aid", .kind = SKILL_HEAL, .healFactor = 6,
             .spCost = 4, .cooldown = 10.0f, .fx = FX(HEAL, 140, 220, 140, 4, NONE)},
        },
    [JOB_SWORDMAN] =
        {
            {.name = "Bash", .kind = SKILL_PHYSICAL, .hits = 1, .percent = 230,
             .spCost = 5, .cooldown = 3.0f, .fx = FX(SLASH, 240, 90, 60, 1, STRIKE)},
            {.name = "Magnum Break", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 320, .spCost = 9, .cooldown = 7.0f,
             .fx = FX(SHOCKWAVE, 255, 140, 40, 2, FIRE_RING)},
            {.name = "Sword Dance", .kind = SKILL_PHYSICAL, .hits = 3,
             .percent = 140, .spCost = 11, .cooldown = 10.0f,
             .fx = FX(SPIN, 225, 228, 240, 3, NONE)},
            {.name = "Battle Cry", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_STR, 8}}, .buffSeconds = 30.0f,
             .spCost = 8, .cooldown = 40.0f, .fx = FX(AURA, 240, 80, 60, 10, WOLF)},
        },
    [JOB_MAGE] =
        {
            {.name = "Fire Bolt", .kind = SKILL_MAGIC, .hits = 3,
             .percent = 55, .spCost = 20, .cooldown = 3.0f,
             .castSeconds = 0.7f, .fx = FX(BOLTS, 255, 110, 40, 3, FIREBALL)},
            {.name = "Frost Diver", .kind = SKILL_MAGIC, .hits = 1,
             .percent = 180, .spCost = 36, .cooldown = 7.0f,
             .castSeconds = 0.5f, .fx = FX(PILLAR, 120, 200, 255, 1, BLUE_FIRE)},
            {.name = "Thunderstorm", .kind = SKILL_MAGIC, .hits = 4,
             .percent = 75, .spCost = 48, .cooldown = 10.0f,
             .castSeconds = 1.5f, .fx = FX(RAIN, 250, 230, 90, 10, LIGHTNING)},
            {.name = "Focus", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_INT, 8}}, .buffSeconds = 30.0f,
             .spCost = 36, .cooldown = 40.0f,
             .fx = FX(AURA, 150, 120, 255, 10, RAINBOW)},
        },
    [JOB_ARCHER] =
        {
            {.name = "Double Strafe", .kind = SKILL_PHYSICAL, .hits = 2,
             .percent = 120, .spCost = 5, .cooldown = 3.0f,
             .fx = FX(SHOTS, 230, 200, 120, 2, HIT)},
            {.name = "Arrow Shower", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 290, .spCost = 9, .cooldown = 7.0f,
             .fx = FX(RAIN, 200, 170, 110, 12, NONE)},
            {.name = "Charge Arrow", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 405, .critBonus = 30, .spCost = 11, .cooldown = 10.0f,
             .fx = FX(BEAM, 255, 240, 170, 1, RINGS)},
            {.name = "Concentration", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_DEX, 8}, {SKILL_RAISES_AGI, 6}},
             .buffSeconds = 30.0f, .spCost = 8, .cooldown = 40.0f,
             .fx = FX(AURA, 120, 220, 160, 8, NONE)},
        },
    [JOB_KNIGHT] =
        {
            {.name = "Pierce", .kind = SKILL_PHYSICAL, .hits = 3,
             .percent = 145, .spCost = 7, .cooldown = 3.0f,
             .fx = FX(STAB, 200, 220, 255, 3, IMPACT_DUST)},
            {.name = "Bowling Bash", .kind = SKILL_PHYSICAL, .hits = 2,
             .percent = 305, .spCost = 13, .cooldown = 7.0f,
             .fx = FX(SHOCKWAVE, 230, 230, 250, 3, DUST_RING)},
            {.name = "Brandish", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 810, .spCost = 16, .cooldown = 11.0f,
             .fx = FX(SLASH, 255, 200, 90, 4, STRIKE)},
            {.name = "Quicken", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_ASPD, 25}}, .buffSeconds = 30.0f,
             .spCost = 12, .cooldown = 40.0f,
             .fx = FX(AURA, 255, 220, 100, 14, NONE)},
        },
    [JOB_WIZARD] =
        {
            {.name = "Jupitel Thunder", .kind = SKILL_MAGIC, .hits = 4,
             .percent = 50, .spCost = 32, .cooldown = 3.0f,
             .castSeconds = 0.8f, .fx = FX(BEAM, 140, 180, 255, 4, THUNDER_BALL)},
            {.name = "Storm Gust", .kind = SKILL_MAGIC, .hits = 5,
             .percent = 60, .spCost = 58, .cooldown = 8.0f,
             .castSeconds = 1.5f, .fx = FX(STORM, 170, 220, 255, 14, ICE_SHARD)},
            {.name = "Meteor Storm", .kind = SKILL_MAGIC, .hits = 3,
             .percent = 165, .spCost = 72, .cooldown = 13.0f,
             .castSeconds = 2.5f, .fx = FX(METEOR, 255, 100, 40, 3, ROCK)},
            {.name = "Amplify", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_INT, 12}}, .buffSeconds = 30.0f,
             .spCost = 52, .cooldown = 40.0f,
             .fx = FX(AURA, 200, 120, 255, 14, RAINBOW)},
        },
    [JOB_HUNTER] =
        {
            {.name = "Rapid Shot", .kind = SKILL_PHYSICAL, .hits = 2,
             .percent = 135, .spCost = 9, .cooldown = 3.0f,
             .fx = FX(SHOTS, 150, 220, 120, 4, HIT)},
            {.name = "Blitz Beat", .kind = SKILL_PHYSICAL, .hits = 3,
             .percent = 110, .alwaysHits = true, .spCost = 17, .cooldown = 7.0f,
             .fx = FX(STORM, 210, 190, 150, 6, FEATHER)},
            {.name = "Sharp Shooting", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 475, .critBonus = 40, .spCost = 21, .cooldown = 11.0f,
             .fx = FX(BEAM, 120, 255, 200, 2, FLASH_SIGN)},
            {.name = "True Sight", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_DEX, 10}, {SKILL_RAISES_CRIT, 10}},
             .buffSeconds = 30.0f, .spCost = 15, .cooldown = 40.0f,
             .fx = FX(AURA, 255, 200, 80, 9, NONE)},
        },
    [JOB_ACOLYTE] =
        {
            {.name = "Holy Light", .kind = SKILL_MAGIC, .hits = 1,
             .percent = 130, .spCost = 18, .cooldown = 3.0f,
             .castSeconds = 0.4f, .fx = FX(CROSS, 255, 245, 170, 1, LIGHT_BALL)},
            {.name = "Holy Strike", .kind = SKILL_MAGIC, .hits = 2,
             .percent = 110, .spCost = 32, .cooldown = 7.0f,
             .castSeconds = 0.8f, .fx = FX(PILLAR, 255, 255, 200, 2, FLAME)},
            {.name = "Heal", .kind = SKILL_HEAL, .healFactor = 10,
             .spCost = 30, .cooldown = 8.0f, .fx = FX(HEAL, 150, 240, 170, 6, NONE)},
            {.name = "Blessing", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_STR, 5},
                        {SKILL_RAISES_INT, 5},
                        {SKILL_RAISES_DEX, 5}},
             .buffSeconds = 40.0f, .spCost = 30, .cooldown = 45.0f,
             .fx = FX(AURA, 255, 230, 120, 12, CHERUB)},
        },
    [JOB_MERCHANT] =
        {
            {.name = "Mammonite", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 245, .spCost = 7, .cooldown = 3.0f,
             .fx = FX(BURST, 250, 210, 60, 8, SPIKE)},
            {.name = "Cart Revolution", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 310, .alwaysHits = true, .spCost = 13, .cooldown = 7.0f,
             .fx = FX(SHOCKWAVE, 170, 120, 70, 1, DUST_RING)},
            {.name = "Coin Toss", .kind = SKILL_PHYSICAL, .hits = 3,
             .percent = 135, .spCost = 16, .cooldown = 10.0f,
             .fx = FX(SHOTS, 255, 220, 90, 3, HIT)},
            {.name = "Loud Voice", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_STR, 8}}, .buffSeconds = 30.0f,
             .spCost = 12, .cooldown = 40.0f, .fx = FX(AURA, 250, 170, 60, 6, WOLF)},
        },
    [JOB_THIEF] =
        {
            {.name = "Double Attack", .kind = SKILL_PHYSICAL, .hits = 2,
             .percent = 200, .spCost = 5, .cooldown = 3.0f,
             .fx = FX(STAB, 220, 220, 230, 2, IMPACT_DUST)},
            {.name = "Envenom", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 480, .spCost = 9, .cooldown = 7.0f,
             .fx = FX(BURST, 130, 200, 70, 5, POISON)},
            {.name = "Back Stab", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 670, .alwaysHits = true, .spCost = 11,
             .cooldown = 10.0f, .fx = FX(SLASH, 150, 60, 160, 2, FLASH_SIGN)},
            {.name = "Quickstep", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_AGI, 8}, {SKILL_RAISES_ASPD, 10}},
             .buffSeconds = 30.0f, .spCost = 8, .cooldown = 40.0f,
             .fx = FX(AURA, 130, 230, 230, 8, NONE)},
        },
    [JOB_PRIEST] =
        {
            {.name = "Holy Light", .kind = SKILL_MAGIC, .hits = 1,
             .percent = 150, .spCost = 28, .cooldown = 3.0f,
             .castSeconds = 0.4f, .fx = FX(CROSS, 255, 255, 220, 2, LIGHT_BALL)},
            {.name = "Magnus", .kind = SKILL_MAGIC, .hits = 5, .percent = 70,
             .spCost = 50, .cooldown = 9.0f, .castSeconds = 1.8f,
             .fx = FX(NOVA, 255, 240, 160, 3, FLAME)},
            {.name = "Sanctuary", .kind = SKILL_HEAL, .healFactor = 16,
             .spCost = 44, .cooldown = 8.0f, .fx = FX(HEAL, 170, 255, 210, 8, ANGEL)},
            {.name = "Gloria", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_STR, 8},
                        {SKILL_RAISES_INT, 8},
                        {SKILL_RAISES_DEX, 8}},
             .buffSeconds = 40.0f, .spCost = 45, .cooldown = 45.0f,
             .fx = FX(AURA, 255, 250, 180, 16, WINGS)},
        },
    [JOB_BLACKSMITH] =
        {
            {.name = "Hammer Fall", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 300, .spCost = 9, .cooldown = 3.0f,
             .fx = FX(NOVA, 200, 200, 210, 2, CRACKS)},
            {.name = "Power Thrust", .kind = SKILL_PHYSICAL, .hits = 2,
             .percent = 220, .spCost = 17, .cooldown = 7.0f,
             .fx = FX(STAB, 255, 150, 60, 2, FIST)},
            {.name = "Cart Crash", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 580, .spCost = 21, .cooldown = 11.0f,
             .fx = FX(METEOR, 190, 140, 90, 1, LAVA_BLAST)},
            {.name = "Adrenaline", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_ASPD, 25}}, .buffSeconds = 30.0f,
             .spCost = 15, .cooldown = 40.0f, .fx = FX(AURA, 255, 90, 90, 12, NONE)},
        },
    [JOB_ASSASSIN] =
        {
            {.name = "Grimtooth", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 330, .alwaysHits = true, .spCost = 9, .cooldown = 3.0f,
             .fx = FX(PILLAR, 130, 110, 150, 3, CLAW)},
            {.name = "Sonic Blow", .kind = SKILL_PHYSICAL, .hits = 8,
             .percent = 70, .spCost = 17, .cooldown = 7.0f,
             .fx = FX(SLASH, 190, 160, 255, 8, STRIKE)},
            {.name = "Venom Splasher", .kind = SKILL_PHYSICAL, .hits = 1,
             .percent = 660, .spCost = 21, .cooldown = 11.0f,
             .fx = FX(BURST, 150, 230, 80, 12, POISON)},
            {.name = "Enchant Poison", .kind = SKILL_BUFF,
             .raises = {{SKILL_RAISES_CRIT, 15}, {SKILL_RAISES_MASTERY, 10}},
             .buffSeconds = 30.0f, .spCost = 15, .cooldown = 40.0f,
             .fx = FX(AURA, 160, 220, 90, 10, POISON)},
        },
};

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------
static bool IsSlot(int slot) { return slot >= 0 && slot < SKILLS_PER_JOB; }

// Puts what a buff raises on stats (sign 1) or takes it off again (-1).
static void ApplyBuff(Stats *stats, const Skill *skill, int sign) {
  for (int i = 0; i < SKILL_BUFF_EFFECTS; i++) {
    int amount = sign * skill->raises[i].amount;

    switch (skill->raises[i].what) {
    case SKILL_RAISES_STR:
      stats->str.bonus += amount;
      break;
    case SKILL_RAISES_AGI:
      stats->agi.bonus += amount;
      break;
    case SKILL_RAISES_VIT:
      stats->vit.bonus += amount;
      break;
    case SKILL_RAISES_INT:
      stats->intel.bonus += amount;
      break;
    case SKILL_RAISES_DEX:
      stats->dex.bonus += amount;
      break;
    case SKILL_RAISES_LUK:
      stats->luk.bonus += amount;
      break;
    case SKILL_RAISES_ASPD:
      stats->skillSpeedMod += (float)amount / 100.0f;
      break;
    case SKILL_RAISES_CRIT:
      stats->critBonus += (float)amount;
      break;
    case SKILL_RAISES_HIT:
      stats->hitBonus += amount;
      break;
    case SKILL_RAISES_FLEE:
      stats->fleeBonus += amount;
      break;
    case SKILL_RAISES_DEF:
      stats->hardDef += amount;
      break;
    case SKILL_RAISES_MASTERY:
      stats->masteryBonus += amount;
      break;
    case SKILL_RAISES_NOTHING:
      break;
    }
  }
  Stats_Recalculate(stats);
}

// One blow of a physical skill
static StatsHit PhysicalHit(const Stats *user, const Stats *target,
                            const Skill *skill, StatsRoll roll) {
  StatsAttack attack = Stats_BasicAttack();
  attack.skillPercent = skill->percent;

  if (skill->alwaysHits)
    return (StatsHit){STATS_HIT_NORMAL, Stats_PhysicalDamage(user, target,
                                                             &attack, false,
                                                             roll)};

  // A skill that finds weak spots is the same attack by a luckier user
  Stats keen = *user;
  keen.derived.crit += (float)skill->critBonus;
  return Stats_PhysicalAttack(&keen, target, &attack, roll);
}

//------------------------------------------------------------------------------
// Public functions
//------------------------------------------------------------------------------
const Skill *Skill_OfJob(JobId job, int slot) {
  if (job < 0 || job >= JOB_COUNT || !IsSlot(slot))
    return NULL;
  return &SKILLS[job][slot];
}

SkillBook Skills_Create(JobId job) {
  SkillBook book = {0};

  book.job = (job >= 0 && job < JOB_COUNT) ? job : JOB_NOVICE;
  return book;
}

void Skills_SetJob(SkillBook *book, Stats *stats, JobId job) {
  for (int slot = 0; slot < SKILLS_PER_JOB; slot++)
    if (book->buffSeconds[slot] > 0.0f)
      ApplyBuff(stats, &SKILLS[book->job][slot], -1);

  *book = Skills_Create(job);
  stats->job = book->job;
  Stats_Recalculate(stats);
}

void Skills_Update(SkillBook *book, Stats *stats, float deltaTime) {
  for (int slot = 0; slot < SKILLS_PER_JOB; slot++) {
    if (book->cooldown[slot] > 0.0f)
      book->cooldown[slot] -= deltaTime;

    if (book->buffSeconds[slot] > 0.0f) {
      book->buffSeconds[slot] -= deltaTime;
      if (book->buffSeconds[slot] <= 0.0f)
        ApplyBuff(stats, &SKILLS[book->job][slot], -1);
    }
  }
}

SkillState Skills_State(const SkillBook *book, const Stats *stats, int slot) {
  if (!IsSlot(slot) || Stats_IsDead(stats))
    return SKILL_UNAVAILABLE;
  if (book->cooldown[slot] > 0.0f)
    return SKILL_ON_COOLDOWN;
  if (stats->sp < SKILLS[book->job][slot].spCost)
    return SKILL_NEEDS_SP;
  return SKILL_READY;
}

bool Skills_Begin(SkillBook *book, Stats *stats, int slot) {
  if (Skills_State(book, stats, slot) != SKILL_READY)
    return false;

  const Skill *skill = &SKILLS[book->job][slot];
  stats->sp -= skill->spCost;
  book->cooldown[slot] = skill->cooldown;
  return true;
}

float Skills_CastSeconds(const Stats *stats, const Skill *skill) {
  return Stats_CastTime(stats, skill->castSeconds);
}

int Skills_HealAmount(const Stats *stats, const Skill *skill) {
  return (stats->level + Stats_Total(stats->intel)) / 8 * skill->healFactor;
}

SkillResult Skills_Strike(SkillBook *book, Stats *user, const Stats *target,
                          int slot, StatsRoll roll) {
  SkillResult result = {0};
  if (!IsSlot(slot))
    return result;

  const Skill *skill = &SKILLS[book->job][slot];
  switch (skill->kind) {
  case SKILL_PHYSICAL:
  case SKILL_MAGIC:
    if (target == NULL)
      break;
    for (int i = 0; i < skill->hits && i < SKILL_MAX_HITS; i++) {
      if (skill->kind == SKILL_PHYSICAL) {
        result.hits[i] = PhysicalHit(user, target, skill, roll);
      } else {
        StatsAttack attack = Stats_BasicAttack();
        attack.skillPercent = skill->percent;
        result.hits[i] = (StatsHit){
            STATS_HIT_NORMAL, Stats_MagicDamage(user, target, &attack, roll)};
      }
      result.hitCount++;
    }
    break;

  case SKILL_HEAL: {
    int before = user->hp;
    Stats_Heal(user, Skills_HealAmount(user, skill), 0);
    result.healed = user->hp - before;
    break;
  }

  case SKILL_BUFF:
    // Used again while it lasts, it only lasts longer
    if (book->buffSeconds[slot] <= 0.0f)
      ApplyBuff(user, skill, 1);
    book->buffSeconds[slot] = skill->buffSeconds;
    result.isBuffed = true;
    break;
  }
  return result;
}
