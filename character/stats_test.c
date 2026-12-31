// Tests of stats.c. No window is opened.
//
// Compile and run:
//   cc -Wall -Wextra stats_test.c stats.c -o stats_test -lm && ./stats_test
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "stats.h"

// Rolls that aren't random: always the lowest, or always the highest
static int RollMin(int min, int max) {
  (void)max;
  return min;
}

static int RollMax(int min, int max) {
  (void)min;
  return max;
}

// Two attack speeds are the same if they show the same with one decimal
static bool IsClose(float value, float expected) {
  return fabsf(value - expected) < 0.05f;
}

// A character with these totals, for a formula that reads a whole character
static Stats WithStats(JobId job, int level, int str, int agi, int vit,
                       int intel, int dex, int luk) {
  Stats stats = Stats_Create(job);
  stats.level = level;
  stats.str.base = str;
  stats.agi.base = agi;
  stats.vit.base = vit;
  stats.intel.base = intel;
  stats.dex.base = dex;
  stats.luk.base = luk;
  Stats_Recalculate(&stats);
  return stats;
}

int main(void) {
  // Base attack
  assert(Stats_BaseAtk(99, 1, 1, false) == 180);
  assert(Stats_BaseAtk(100, 1, 1, false) == 200);

  // Magic attack
  assert(Stats_MatkMin(99) == 295 && Stats_MatkMax(99) == 460);
  assert(Stats_MatkMin(105) == 330 && Stats_MatkMax(105) == 546);
  assert(Stats_MatkMin(120) == 409 && Stats_MatkMax(120) == 696);

  // HP and SP
  assert(Stats_MaxHp(JOB_KNIGHT, 99, 0, false) == 7978);
  assert(Stats_MaxHp(JOB_KNIGHT, 99, 100, false) == 15956);
  assert(Stats_MaxHp(JOB_KNIGHT, 99, 100, true) == 19945);
  assert(Stats_MaxSp(JOB_WIZARD, 99, 99, false) == 1792);
  // A base SP given counts in place of the job's, and INT still adds to it
  assert(Stats_MaxSpFromBase(500, 0, false) == 500);
  Stats roomy = WithStats(JOB_NOVICE, 1, 1, 1, 1, 20, 1, 1);
  roomy.fixedBaseSp = 500;
  Stats_Recalculate(&roomy);
  assert(roomy.derived.maxSp == 600);

  // Soft defense
  assert(Stats_SoftDef(50, RollMin) == 40 && Stats_SoftDef(50, RollMax) == 40);
  assert(Stats_SoftDef(100, RollMin) == 80);
  assert(Stats_SoftDef(100, RollMax) == 115);

  // Attack speed
  assert(IsClose(Stats_Aspd(55, 90, 40, 0.0f), 167.0f));
  assert(IsClose(Stats_Aspd(55, 90, 40, 0.30f), 176.9f));
  assert(Stats_WeaponDelay(JOB_KNIGHT, STATS_WEAPON_TWO_HANDED_SWORD) == 55);
  assert(Stats_Aspd(1, 99, 99, 0.9f) <= STATS_ASPD_CAP);

  // A blow: 100 STR, 40 DEX, 1 LUK, a level 3 weapon of 150 attack, a 400%
  // skill, against 20 hard DEF and 20 VIT, not critical
  Stats attacker = WithStats(JOB_KNIGHT, 99, 100, 1, 1, 1, 40, 1);
  attacker.weapon = (StatsWeapon){.type = STATS_WEAPON_TWO_HANDED_SWORD,
                                  .atk = 150,
                                  .level = 3};
  Stats_Recalculate(&attacker);
  Stats target = WithStats(JOB_NOVICE, 1, 1, 1, 20, 1, 1, 1);
  target.hardDef = 20;
  StatsAttack attack = Stats_BasicAttack();
  attack.skillPercent = 400;
  assert(Stats_PhysicalDamage(&attacker, &target, &attack, false, RollMin) == 828);
  assert(Stats_PhysicalDamage(&attacker, &target, &attack, false, RollMax) == 1129);

  // A critical blow ignores defense and rolls nothing: (208 + 150) * 4
  assert(Stats_PhysicalDamage(&attacker, &target, &attack, true, RollMin) == 1432);
  // Immune to the element
  attack.elementPercent = 0;
  assert(Stats_PhysicalDamage(&attacker, &target, &attack, false, RollMax) == 0);

  // Stat points
  int cost = 0;
  for (int base = 1; base < 99; base++)
    cost += Stats_RaiseCost(base);
  assert(cost == 628);
  assert(Stats_TotalPointsAt(99) == 1273);

  // Raising a stat: it costs points and changes what derives from it
  Stats fresh = Stats_Create(JOB_SWORDMAN);
  assert(fresh.statPoints == 48 && fresh.str.base == 1);
  int atkBefore = fresh.derived.atk;
  assert(Stats_CanRaise(&fresh, STAT_STR) && Stats_Raise(&fresh, STAT_STR));
  assert(fresh.str.base == 2 && fresh.statPoints == 46);
  assert(fresh.derived.atk > atkBefore);
  fresh.statPoints = 1;
  assert(!Stats_CanRaise(&fresh, STAT_STR) && !Stats_Raise(&fresh, STAT_STR));
  fresh.statPoints = 100;
  fresh.str.base = 99;
  assert(!Stats_CanRaise(&fresh, STAT_STR)); // at the cap

  // A lower maximum brings HP down with it
  Stats sturdy = WithStats(JOB_KNIGHT, 50, 1, 1, 50, 1, 1, 1);
  sturdy.hp = sturdy.derived.maxHp;
  sturdy.vit.base = 1;
  Stats_Recalculate(&sturdy);
  assert(sturdy.hp == sturdy.derived.maxHp);

  // Hit chance stays between 5 and 95; a crowd lowers flee
  Stats nimble = WithStats(JOB_NOVICE, 99, 1, 99, 1, 1, 1, 1);
  Stats clumsy = WithStats(JOB_NOVICE, 1, 1, 1, 1, 1, 1, 1);
  assert(Stats_HitChance(&clumsy, &nimble, 1) == 5);
  assert(Stats_HitChance(&nimble, &clumsy, 1) == 95);
  assert(Stats_HitChance(&clumsy, &nimble, 12) == 82); // flee is gone: 80 + 2

  // Regen comes on the timer, and attacks wait their interval
  Stats hurt = WithStats(JOB_SWORDMAN, 10, 1, 1, 10, 1, 1, 1);
  hurt.hp = 1;
  Stats_Update(&hurt, 5.9f);
  assert(hurt.hp == 1);
  Stats_Update(&hurt, 0.2f);
  assert(hurt.hp == 1 + hurt.derived.hpRegen);
  assert(Stats_CanAttack(&hurt));
  Stats_StartAttack(&hurt);
  assert(!Stats_CanAttack(&hurt));
  Stats_Update(&hurt, hurt.derived.attackInterval + 0.01f);
  assert(Stats_CanAttack(&hurt));

  // Cast time: DEX shortens it, to nothing at 150
  Stats caster = WithStats(JOB_WIZARD, 99, 1, 1, 1, 99, 75, 1);
  assert(IsClose(Stats_CastTime(&caster, 10.0f), 5.0f));

  printf("All stats tests passed\n");
  return 0;
}
