// Tests of skill.c, and of the balance of the jobs' skills. No window is
// opened.
//
// Compile and run:
//   cc -Wall -Wextra skill_test.c skill.c stats.c -o skill_test -lm && ./skill_test
//
// With an argument, any, it also prints the table of the fights the
// balance is judged by.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "skill.h"
#include "stats.h"

//------------------------------------------------------------------------------
// Rolls
//------------------------------------------------------------------------------
static int RollMin(int min, int max) {
  (void)max;
  return min;
}

// Random, but the same numbers every run: the fights below come out the
// same each time
static unsigned int rollState = 1;

static int RollRandom(int min, int max) {
  rollState = rollState * 1664525u + 1013904223u;
  if (max <= min)
    return min;
  return min + (int)((rollState >> 8) % (unsigned int)(max - min + 1));
}

//------------------------------------------------------------------------------
// The character each job is built as
//------------------------------------------------------------------------------
// The balance is judged between characters as a player would build them:
// the stat points of their level spent on the stats their job fights with,
// in these shares, and the weapon of their job in hand. The weapons are
// those of main.c.
typedef struct {
  int shares[STAT_COUNT]; // STR, AGI, VIT, INT, DEX, LUK
  StatsWeapon weapon;
  int rank; // 0 = novice, 1 = first job, 2 = second job
  bool isHealer;
} Build;

#define SWORD {.type = STATS_WEAPON_SWORD, .atk = 60, .level = 2}
#define DAGGER {.type = STATS_WEAPON_DAGGER, .atk = 35, .level = 1}
#define AXE {.type = STATS_WEAPON_AXE, .atk = 90, .level = 3}
#define KATAR {.type = STATS_WEAPON_KATAR, .atk = 50, .level = 3}
#define BOW {.type = STATS_WEAPON_BOW, .atk = 45, .level = 2}
#define STAFF {.type = STATS_WEAPON_STAFF, .atk = 25, .level = 2}

static const Build BUILDS[JOB_COUNT] = {
    [JOB_NOVICE] = {{3, 2, 2, 0, 2, 1}, DAGGER, 0, false},
    [JOB_SWORDMAN] = {{4, 2, 2, 0, 2, 0}, SWORD, 1, false},
    [JOB_MAGE] = {{0, 0, 1, 5, 3, 0}, STAFF, 1, false},
    [JOB_ARCHER] = {{0, 3, 1, 0, 5, 1}, BOW, 1, false},
    [JOB_ACOLYTE] = {{0, 0, 2, 5, 2, 0}, STAFF, 1, true},
    [JOB_MERCHANT] = {{4, 1, 3, 0, 2, 0}, AXE, 1, false},
    [JOB_THIEF] = {{3, 4, 1, 0, 2, 1}, DAGGER, 1, false},
    [JOB_KNIGHT] = {{4, 2, 3, 0, 2, 0}, SWORD, 2, false},
    [JOB_WIZARD] = {{0, 0, 1, 5, 3, 0}, STAFF, 2, false},
    [JOB_HUNTER] = {{0, 3, 1, 0, 5, 1}, BOW, 2, false},
    [JOB_PRIEST] = {{0, 0, 2, 5, 2, 0}, STAFF, 2, true},
    [JOB_BLACKSMITH] = {{4, 2, 2, 0, 2, 0}, AXE, 2, false},
    [JOB_ASSASSIN] = {{3, 4, 1, 0, 1, 2}, KATAR, 2, false},
};

static Stats Built(JobId job, int level) {
  const Build *build = &BUILDS[job];
  Stats stats = Stats_Create(job);

  while (stats.level < level)
    Stats_LevelUp(&stats);
  stats.weapon = build->weapon;

  // A point at a time to the stat furthest behind its share
  for (;;) {
    int chosen = -1;
    float lowest = 0.0f;
    for (int kind = 0; kind < STAT_COUNT; kind++) {
      if (build->shares[kind] == 0 || !Stats_CanRaise(&stats, (StatKind)kind))
        continue;
      float filled = (float)Stats_Primary(&stats, (StatKind)kind)->base /
                     (float)build->shares[kind];
      if (chosen < 0 || filled < lowest) {
        chosen = kind;
        lowest = filled;
      }
    }
    if (chosen < 0)
      break;
    Stats_Raise(&stats, (StatKind)chosen);
  }

  Stats_Recalculate(&stats);
  stats.hp = stats.derived.maxHp;
  stats.sp = stats.derived.maxSp;
  return stats;
}

// What they all fight: a monster of their level that never dies
static Stats Monster(int level) {
  Stats monster = Stats_Create(JOB_NOVICE);

  monster.level = level;
  monster.vit.base = 10 + level / 3;
  monster.agi.base = 5 + level / 3;
  monster.intel.base = 5 + level / 4;
  monster.luk.base = 5 + level / 10;
  monster.hardDef = 10;
  monster.hardMdef = 10;
  Stats_Recalculate(&monster);
  return monster;
}

//------------------------------------------------------------------------------
// A fight
//------------------------------------------------------------------------------
#define FIGHT_SECONDS 30.0f
#define FIGHT_STEP 0.05f
#define FIGHT_COUNT 60
// A skill is shown by an attack of the weapon: as long as main.c gives it
#define SKILL_MOTION_SECONDS 0.5f

static int HitsDamage(const StatsHit *hits, int count) {
  int damage = 0;
  for (int i = 0; i < count; i++)
    damage += hits[i].damage;
  return damage;
}

// The damage a second a job deals over FIGHT_SECONDS, starting with full SP
// and every skill ready. With skills it buffs itself when it can, then uses
// the strongest skill that is ready, and attacks with its weapon in between.
static float DamagePerSecond(JobId job, int level, bool usesSkills) {
  Stats monster = Monster(level);
  long total = 0;

  for (int fight = 0; fight < FIGHT_COUNT; fight++) {
    Stats stats = Built(job, level);
    SkillBook book = Skills_Create(job);
    float busy = 0.0f;

    for (float time = 0.0f; time < FIGHT_SECONDS; time += FIGHT_STEP) {
      Stats_Update(&stats, FIGHT_STEP);
      Skills_Update(&book, &stats, FIGHT_STEP);
      busy -= FIGHT_STEP;
      if (busy > 0.0f)
        continue;

      int chosen = -1, chosenPower = 0;
      for (int slot = 0; usesSkills && slot < SKILLS_PER_JOB; slot++) {
        const Skill *skill = Skill_OfJob(job, slot);
        if (Skills_State(&book, &stats, slot) != SKILL_READY)
          continue;
        int power = 0;
        if (skill->kind == SKILL_BUFF && book.buffSeconds[slot] <= 0.0f)
          power = 1000000;
        else if (skill->kind == SKILL_PHYSICAL || skill->kind == SKILL_MAGIC)
          power = skill->hits * skill->percent;
        if (power > chosenPower) {
          chosen = slot;
          chosenPower = power;
        }
      }

      if (chosen >= 0) {
        const Skill *skill = Skill_OfJob(job, chosen);
        busy = Skills_CastSeconds(&stats, skill) + SKILL_MOTION_SECONDS;
        Skills_Begin(&book, &stats, chosen);
        SkillResult result =
            Skills_Strike(&book, &stats, &monster, chosen, RollRandom);
        total += HitsDamage(result.hits, result.hitCount);
      } else if (Stats_CanAttack(&stats)) {
        StatsAttack attack = Stats_BasicAttack();
        Stats_StartAttack(&stats);
        busy = stats.derived.attackInterval;
        // A staff sends a sphere of magic, any other weapon is a blow
        total += (stats.weapon.type == STATS_WEAPON_STAFF)
                     ? Stats_MagicDamage(&stats, &monster, &attack, RollRandom)
                     : Stats_PhysicalAttack(&stats, &monster, &attack,
                                            RollRandom)
                           .damage;
      }
    }
  }
  return (float)total / (FIGHT_SECONDS * FIGHT_COUNT);
}

//------------------------------------------------------------------------------
// Balance
//------------------------------------------------------------------------------
// The levels the jobs are weighed at, and how far from the others of its
// rank a job may be at each. At the middle level they are tuned to be
// close; further out the formulas pull them apart (magic attack grows with
// the square of INT/5, base attack with that of STR/10), and more is
// allowed.
static const int LEVELS[] = {40, 60, 80};
static const float ALLOWED[] = {0.25f, 0.12f, 0.25f};
#define LEVEL_COUNT 3

// A second job deals this much of what a first job does, a novice this
// much, and a healer this much of the others of its rank
#define SECOND_JOB_SHARE 1.25f
#define NOVICE_SHARE 0.55f
#define HEALER_SHARE 0.80f
#define SHARE_ALLOWED 0.10f

// Returns how many things are out of balance, having said which.
static int CheckBalance(bool prints) {
  int wrongCount = 0;

  for (int l = 0; l < LEVEL_COUNT; l++) {
    int level = LEVELS[l];
    float dps[JOB_COUNT], plain[JOB_COUNT];
    float mean[3] = {0}, healerMean[3] = {0};
    int count[3] = {0}, healerCount[3] = {0};

    for (int job = 0; job < JOB_COUNT; job++) {
      rollState = 12345u + (unsigned int)job;
      dps[job] = DamagePerSecond((JobId)job, level, true);
      plain[job] = DamagePerSecond((JobId)job, level, false);
      const Build *build = &BUILDS[job];
      if (build->isHealer) {
        healerMean[build->rank] += dps[job];
        healerCount[build->rank]++;
      } else {
        mean[build->rank] += dps[job];
        count[build->rank]++;
      }
    }
    for (int rank = 0; rank < 3; rank++) {
      mean[rank] /= (float)count[rank];
      if (healerCount[rank] > 0)
        healerMean[rank] /= (float)healerCount[rank];
    }

    if (prints) {
      printf("\nLevel %d: damage a second over %.0f s\n", level,
             FIGHT_SECONDS);
      printf("  %-11s %5s %8s %8s %7s %6s\n", "job", "rank", "weapon",
             "skills", "of rank", "heal");
      for (int job = 0; job < JOB_COUNT; job++) {
        const Build *build = &BUILDS[job];
        Stats stats = Built((JobId)job, level);
        float healed = 0.0f;
        for (int slot = 0; slot < SKILLS_PER_JOB; slot++) {
          const Skill *skill = Skill_OfJob((JobId)job, slot);
          if (skill->kind == SKILL_HEAL)
            healed += (float)Skills_HealAmount(&stats, skill) /
                      skill->cooldown;
        }
        printf("  %-11s %5d %8.1f %8.1f %6.0f%% %6.1f\n",
               Stats_JobName((JobId)job), build->rank, plain[job], dps[job],
               100.0f * dps[job] / mean[build->rank], healed);
      }
      printf("  second jobs / first jobs: %.2f   novice / first jobs: %.2f\n",
             mean[2] / mean[1], mean[0] / mean[1]);
    }

    // Every job is close to the others of its rank; a healer to its share
    for (int job = 0; job < JOB_COUNT; job++) {
      const Build *build = &BUILDS[job];
      float share = dps[job] / mean[build->rank];
      float wanted = build->isHealer ? HEALER_SHARE : 1.0f;
      if (fabsf(share - wanted) > ALLOWED[l]) {
        printf("%s at level %d deals %.0f%% of its rank, not %.0f%%\n",
               Stats_JobName((JobId)job), level, share * 100.0f,
               wanted * 100.0f);
        wrongCount++;
      }
      // A skill is worth using: no job is better off with its weapon alone
      if (dps[job] <= plain[job]) {
        printf("%s at level %d is better off without its skills\n",
               Stats_JobName((JobId)job), level);
        wrongCount++;
      }
    }

    // The ranks are apart as they are meant to be, at the middle level
    if (ALLOWED[l] <= 0.12f &&
        (fabsf(mean[2] / mean[1] - SECOND_JOB_SHARE) > SHARE_ALLOWED ||
         fabsf(mean[0] / mean[1] - NOVICE_SHARE) > SHARE_ALLOWED)) {
      printf("At level %d the second jobs deal %.2f of the first jobs and "
             "the novice %.2f, not %.2f and %.2f\n",
             level, mean[2] / mean[1], mean[0] / mean[1], SECOND_JOB_SHARE,
             NOVICE_SHARE);
      wrongCount++;
    }
  }
  return wrongCount;
}

//------------------------------------------------------------------------------
int main(int argc, char **argv) {
  (void)argv;
  setvbuf(stdout, NULL, _IONBF, 0); // what is printed shows even if a check fails

  // Every job has its four skills, each with a name, a cost, a cooldown and
  // a look of its own
  for (int job = 0; job < JOB_COUNT; job++) {
    int attackCount = 0;
    for (int slot = 0; slot < SKILLS_PER_JOB; slot++) {
      const Skill *skill = Skill_OfJob((JobId)job, slot);
      assert(skill != NULL && skill->name != NULL);
      assert(skill->spCost > 0 && skill->cooldown > 0.0f);
      if (skill->kind == SKILL_PHYSICAL || skill->kind == SKILL_MAGIC) {
        assert(skill->hits >= 1 && skill->hits <= SKILL_MAX_HITS);
        assert(skill->percent > 0);
        attackCount++;
      }
      if (skill->kind == SKILL_HEAL)
        assert(skill->healFactor > 0);
      if (skill->kind == SKILL_BUFF)
        assert(skill->buffSeconds > 0.0f &&
               skill->raises[0].what != SKILL_RAISES_NOTHING);

      for (int other = 0; other < JOB_COUNT; other++)
        for (int otherSlot = 0; otherSlot < SKILLS_PER_JOB; otherSlot++) {
          const Skill *twin = Skill_OfJob((JobId)other, otherSlot);
          if (twin != skill)
            assert(memcmp(&twin->fx, &skill->fx, sizeof(SkillFx)) != 0);
        }
    }
    assert(attackCount >= 2);
  }
  assert(Skill_OfJob(JOB_COUNT, 0) == NULL);
  assert(Skill_OfJob(JOB_NOVICE, SKILLS_PER_JOB) == NULL);

  // A skill takes its SP and then waits out its cooldown
  Stats knight = Built(JOB_KNIGHT, 60);
  SkillBook book = Skills_Create(JOB_KNIGHT);
  const Skill *pierce = Skill_OfJob(JOB_KNIGHT, 0);
  int spBefore = knight.sp;
  assert(Skills_State(&book, &knight, 0) == SKILL_READY);
  assert(Skills_Begin(&book, &knight, 0));
  assert(knight.sp == spBefore - pierce->spCost);
  assert(Skills_State(&book, &knight, 0) == SKILL_ON_COOLDOWN);
  assert(!Skills_Begin(&book, &knight, 0) &&
         knight.sp == spBefore - pierce->spCost);
  Skills_Update(&book, &knight, pierce->cooldown + 0.01f);
  assert(Skills_State(&book, &knight, 0) == SKILL_READY);
  knight.sp = pierce->spCost - 1;
  assert(Skills_State(&book, &knight, 0) == SKILL_NEEDS_SP);
  knight.sp = knight.derived.maxSp;

  // A physical skill is as many blows as it says, each its percent of a
  // normal one: with a sword the base attack comes from STR
  Stats monster = Monster(60);
  SkillResult result = Skills_Strike(&book, &knight, &monster, 0, RollRandom);
  assert(result.hitCount == pierce->hits);
  // One that always hits is exactly that blow, whatever is rolled for luck
  Stats assassin = Built(JOB_ASSASSIN, 60);
  SkillBook assassinBook = Skills_Create(JOB_ASSASSIN);
  StatsAttack attack = Stats_BasicAttack();
  attack.skillPercent = Skill_OfJob(JOB_ASSASSIN, 0)->percent;
  result = Skills_Strike(&assassinBook, &assassin, &monster, 0, RollMin);
  assert(result.hitCount == 1 && result.hits[0].kind == STATS_HIT_NORMAL);
  assert(result.hits[0].damage ==
         Stats_PhysicalDamage(&assassin, &monster, &attack, false, RollMin));
  attack.skillPercent = pierce->percent;
  Stats strong = knight;
  strong.str.bonus += 20;
  Stats_Recalculate(&strong);
  assert(Stats_PhysicalDamage(&strong, &monster, &attack, false, RollMin) >
         Stats_PhysicalDamage(&knight, &monster, &attack, false, RollMin));
  Stats clever = knight;
  clever.intel.bonus += 50;
  Stats_Recalculate(&clever);
  assert(Stats_PhysicalDamage(&clever, &monster, &attack, false, RollMin) ==
         Stats_PhysicalDamage(&knight, &monster, &attack, false, RollMin));
  // Nothing in reach: nothing is hit
  assert(Skills_Strike(&book, &knight, NULL, 0, RollMin).hitCount == 0);

  // With a bow it comes from DEX
  Stats hunter = Built(JOB_HUNTER, 60);
  SkillBook hunterBook = Skills_Create(JOB_HUNTER);
  Stats deft = hunter, brawny = hunter;
  deft.dex.bonus += 20;
  brawny.str.bonus += 20;
  Stats_Recalculate(&deft);
  Stats_Recalculate(&brawny);
  int plainShot =
      Skills_Strike(&hunterBook, &hunter, &monster, 1, RollMin).hits[0].damage;
  int deftShot =
      Skills_Strike(&hunterBook, &deft, &monster, 1, RollMin).hits[0].damage;
  int brawnyShot =
      Skills_Strike(&hunterBook, &brawny, &monster, 1, RollMin).hits[0].damage;
  assert(deftShot - plainShot > 4 * (brawnyShot - plainShot));

  // A spell is a percent of MATK, which comes from INT and nothing else,
  // and takes time to cast, which DEX shortens
  Stats wizard = Built(JOB_WIZARD, 60);
  SkillBook wizardBook = Skills_Create(JOB_WIZARD);
  const Skill *thunder = Skill_OfJob(JOB_WIZARD, 0);
  result = Skills_Strike(&wizardBook, &wizard, &monster, 0, RollMin);
  attack.skillPercent = thunder->percent;
  assert(result.hitCount == thunder->hits);
  assert(result.hits[0].kind == STATS_HIT_NORMAL);
  assert(result.hits[0].damage ==
         Stats_MagicDamage(&wizard, &monster, &attack, RollMin));
  Stats wise = wizard, burly = wizard;
  wise.intel.bonus += 20;
  burly.str.bonus += 50;
  Stats_Recalculate(&wise);
  Stats_Recalculate(&burly);
  assert(Stats_MagicDamage(&wise, &monster, &attack, RollMin) >
         Stats_MagicDamage(&wizard, &monster, &attack, RollMin));
  assert(Stats_MagicDamage(&burly, &monster, &attack, RollMin) ==
         Stats_MagicDamage(&wizard, &monster, &attack, RollMin));
  float cast = Skills_CastSeconds(&wizard, thunder);
  assert(cast > 0.0f && cast < thunder->castSeconds);
  assert(Skills_CastSeconds(&knight, pierce) == 0.0f);

  // A heal gives HP by level and INT, and no more than there is room for
  Stats priest = Built(JOB_PRIEST, 60);
  SkillBook priestBook = Skills_Create(JOB_PRIEST);
  const Skill *sanctuary = Skill_OfJob(JOB_PRIEST, 2);
  int heal = Skills_HealAmount(&priest, sanctuary);
  assert(heal ==
         (60 + Stats_Total(priest.intel)) / 8 * sanctuary->healFactor);
  priest.hp = 1;
  assert(Skills_Strike(&priestBook, &priest, NULL, 2, RollMin).healed == heal);
  assert(priest.hp == 1 + heal);
  priest.hp = priest.derived.maxHp - 3;
  assert(Skills_Strike(&priestBook, &priest, NULL, 2, RollMin).healed == 3);

  // A buff raises what it says for as long as it says, once, and is gone
  // with the job
  const Skill *gloria = Skill_OfJob(JOB_PRIEST, 3);
  int intBefore = Stats_Total(priest.intel), matkBefore = priest.derived.matkMax;
  assert(Skills_Strike(&priestBook, &priest, NULL, 3, RollMin).isBuffed);
  assert(Stats_Total(priest.intel) == intBefore + gloria->raises[1].amount);
  assert(priest.derived.matkMax > matkBefore);
  Skills_Strike(&priestBook, &priest, NULL, 3, RollMin);
  assert(Stats_Total(priest.intel) == intBefore + gloria->raises[1].amount);
  Skills_Update(&priestBook, &priest, gloria->buffSeconds - 1.0f);
  assert(Stats_Total(priest.intel) > intBefore);
  Skills_Update(&priestBook, &priest, 1.1f);
  assert(Stats_Total(priest.intel) == intBefore &&
         priest.derived.matkMax == matkBefore);
  Skills_Strike(&priestBook, &priest, NULL, 3, RollMin);
  Skills_Begin(&priestBook, &priest, 0);
  Skills_SetJob(&priestBook, &priest, JOB_ACOLYTE);
  assert(priest.job == JOB_ACOLYTE && priestBook.job == JOB_ACOLYTE);
  assert(Stats_Total(priest.intel) == intBefore);
  assert(Skills_State(&priestBook, &priest, 0) == SKILL_READY);

  assert(CheckBalance(argc > 1) == 0);

  printf("All skill tests passed\n");
  return 0;
}
