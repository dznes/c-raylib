#include "stats.h"

#include <stddef.h>

//------------------------------------------------------------------------------
// Tables
//------------------------------------------------------------------------------

// How a job's HP and SP grow with its level
typedef struct {
  const char *name;
  int hpA100;   // HP factor A times 100: whole numbers have no rounding errors
  int hpB;      // HP per level
  int spFactor; // SP per level
} JobTable;

static const JobTable JOBS[JOB_COUNT] = {
    [JOB_NOVICE] = {"Novice", 0, 5, 1},
    [JOB_SWORDMAN] = {"Swordman", 70, 5, 2},
    [JOB_MAGE] = {"Mage", 30, 5, 6},
    [JOB_ARCHER] = {"Archer", 50, 5, 2},
    [JOB_KNIGHT] = {"Knight", 150, 5, 3},
    [JOB_WIZARD] = {"Wizard", 55, 5, 9},
    [JOB_HUNTER] = {"Hunter", 85, 5, 4},
    // PLACEHOLDERS to tune: these six were not in the table given
    [JOB_ACOLYTE] = {"Acolyte", 40, 5, 5},
    [JOB_MERCHANT] = {"Merchant", 40, 5, 3},
    [JOB_THIEF] = {"Thief", 50, 5, 2},
    [JOB_PRIEST] = {"Priest", 75, 5, 8},
    [JOB_BLACKSMITH] = {"Blacksmith", 90, 5, 4},
    [JOB_ASSASSIN] = {"Assassin", 110, 5, 4},
};

typedef struct {
  const char *name;
  bool isRanged; // its base attack comes from DEX, not STR
  bool isBow;    // rolled like a bow, with an arrow
  bool isKatar;  // doubles the critical chance
} WeaponTable;

static const WeaponTable WEAPONS[STATS_WEAPON_COUNT] = {
    [STATS_WEAPON_UNARMED] = {"Unarmed", false, false, false},
    [STATS_WEAPON_DAGGER] = {"Dagger", false, false, false},
    [STATS_WEAPON_SWORD] = {"Sword", false, false, false},
    [STATS_WEAPON_TWO_HANDED_SWORD] = {"Two-handed sword", false, false, false},
    [STATS_WEAPON_AXE] = {"Axe", false, false, false},
    [STATS_WEAPON_KATAR] = {"Katar", false, false, true},
    [STATS_WEAPON_BOW] = {"Bow", true, true, false},
    [STATS_WEAPON_STAFF] = {"Staff", false, false, false},
};

// Weapon delay (WD) by weapon, the same for every job for now. Lower is
// faster. Only the two-handed sword's is a real value: every other one is a
// PLACEHOLDER to tune.
static const int WEAPON_DELAYS[STATS_WEAPON_COUNT] = {
    [STATS_WEAPON_UNARMED] = 40,          // PLACEHOLDER
    [STATS_WEAPON_DAGGER] = 50,           // PLACEHOLDER
    [STATS_WEAPON_SWORD] = 55,            // PLACEHOLDER
    [STATS_WEAPON_TWO_HANDED_SWORD] = 55, // the real value
    [STATS_WEAPON_AXE] = 70,              // PLACEHOLDER
    [STATS_WEAPON_KATAR] = 42,            // PLACEHOLDER
    [STATS_WEAPON_BOW] = 70,              // PLACEHOLDER
    [STATS_WEAPON_STAFF] = 65,            // PLACEHOLDER
};

// What a job adds to or takes off a weapon's delay: the same weapon is
// faster in the hands of a job trained in it. All PLACEHOLDERS to tune.
static const int JOB_DELAY_CHANGES[JOB_COUNT] = {
    [JOB_NOVICE] = 0,   // PLACEHOLDER
    [JOB_SWORDMAN] = 0, // PLACEHOLDER
    [JOB_MAGE] = 0,     // PLACEHOLDER
    [JOB_ARCHER] = 0,   // PLACEHOLDER
    [JOB_KNIGHT] = 0,   // PLACEHOLDER
    [JOB_WIZARD] = 0,   // PLACEHOLDER
    [JOB_HUNTER] = 0,   // PLACEHOLDER
    [JOB_ACOLYTE] = 0,  // PLACEHOLDER
    [JOB_MERCHANT] = 0, // PLACEHOLDER
    [JOB_THIEF] = 0,    // PLACEHOLDER
    [JOB_PRIEST] = 0,   // PLACEHOLDER
    [JOB_BLACKSMITH] = 0, // PLACEHOLDER
    [JOB_ASSASSIN] = 0,   // PLACEHOLDER
};

static const char *STAT_NAMES[STAT_COUNT] = {"STR", "AGI", "VIT",
                                             "INT", "DEX", "LUK"};

//------------------------------------------------------------------------------
// Helpers
//------------------------------------------------------------------------------
static int Min(int a, int b) { return (a < b) ? a : b; }
static int Max(int a, int b) { return (a > b) ? a : b; }
static int Clamp(int value, int low, int high) {
  return Max(low, Min(value, high));
}

// a / b rounded to the nearest whole number, halves up. For a and b that
// are not negative.
static int RoundedDivision(int a, int b) { return (2 * a + b) / (2 * b); }

// True percent times out of a hundred. Hundredths of a percent count, for
// chances like 1.3%.
static bool Chance(float percent, StatsRoll roll) {
  return roll(0, 9999) < (int)(percent * 100.0f);
}

//------------------------------------------------------------------------------
// Names and access
//------------------------------------------------------------------------------
int Stats_Total(Stat stat) { return stat.base + stat.bonus; }

Stat *Stats_Primary(Stats *stats, StatKind kind) {
  switch (kind) {
  case STAT_STR:
    return &stats->str;
  case STAT_AGI:
    return &stats->agi;
  case STAT_VIT:
    return &stats->vit;
  case STAT_INT:
    return &stats->intel;
  case STAT_DEX:
    return &stats->dex;
  default:
    return &stats->luk;
  }
}

const char *Stats_Name(StatKind kind) {
  return (kind >= 0 && kind < STAT_COUNT) ? STAT_NAMES[kind] : "?";
}

const char *Stats_JobName(JobId job) {
  return (job >= 0 && job < JOB_COUNT) ? JOBS[job].name : "?";
}

const char *Stats_WeaponName(StatsWeaponType type) {
  return (type >= 0 && type < STATS_WEAPON_COUNT) ? WEAPONS[type].name : "?";
}

//------------------------------------------------------------------------------
// The formulas
//------------------------------------------------------------------------------

// Melee:  STR + [STR/10]^2 + [DEX/5] + [LUK/5]
// Ranged: DEX + [DEX/10]^2 + [STR/5] + [LUK/5]
int Stats_BaseAtk(int str, int dex, int luk, bool isRanged) {
  int main = isRanged ? dex : str;
  int other = isRanged ? str : dex;

  return main + (main / 10) * (main / 10) + other / 5 + luk / 5;
}

// INT + [INT/7]^2
int Stats_MatkMin(int intel) { return intel + (intel / 7) * (intel / 7); }

// INT + [INT/5]^2
int Stats_MatkMax(int intel) { return intel + (intel / 5) * (intel / 5); }

// baseHp = 35 + level*hpB + sum for i = 2 .. level of round(hpA * i)
// maxHp  = [baseHp * (100 + VIT)/100], then *125/100 if transcendent
int Stats_MaxHp(JobId job, int level, int vit, bool isTranscendent) {
  const JobTable *table = &JOBS[job];
  int baseHp = 35 + level * table->hpB;

  for (int i = 2; i <= level; i++)
    baseHp += RoundedDivision(table->hpA100 * i, 100);

  int maxHp = baseHp * (100 + vit) / 100;
  if (isTranscendent)
    maxHp = maxHp * 125 / 100;
  return maxHp;
}

// baseSp = 10 + level*spFactor
// maxSp  = [baseSp * (100 + INT)/100], then *125/100 if transcendent
int Stats_MaxSp(JobId job, int level, int intel, bool isTranscendent) {
  return Stats_MaxSpFromBase(10 + level * JOBS[job].spFactor, intel,
                             isTranscendent);
}

int Stats_MaxSpFromBase(int baseSp, int intel, bool isTranscendent) {
  int maxSp = baseSp * (100 + intel) / 100;

  if (isTranscendent)
    maxSp = maxSp * 125 / 100;
  return maxSp;
}

int Stats_WeaponDelay(JobId job, StatsWeaponType type) {
  return Max(1, WEAPON_DELAYS[type] + JOB_DELAY_CHANGES[job]);
}

// aspd = 200 - (WD - (round(WD*AGI/25) + round(WD*DEX/100))/10.0)
//              * (1 - speedMods), at most STATS_ASPD_CAP
float Stats_Aspd(int weaponDelay, int agi, int dex, float speedMods) {
  int fromStats = RoundedDivision(weaponDelay * agi, 25) +
                  RoundedDivision(weaponDelay * dex, 100);
  float delay = ((float)weaponDelay - (float)fromStats / 10.0f) *
                (1.0f - speedMods);
  float aspd = 200.0f - delay;

  return (aspd > STATS_ASPD_CAP) ? STATS_ASPD_CAP : aspd;
}

// castTime = baseCast * max(0, 1 - DEX/150). INT doesn't shorten it.
float Stats_CastTime(const Stats *stats, float baseCast) {
  return baseCast * stats->derived.castMultiplier;
}

void Stats_Recalculate(Stats *stats) {
  DerivedStats *derived = &stats->derived;
  const WeaponTable *weapon = &WEAPONS[stats->weapon.type];
  int str = Stats_Total(stats->str), agi = Stats_Total(stats->agi);
  int vit = Stats_Total(stats->vit), intel = Stats_Total(stats->intel);
  int dex = Stats_Total(stats->dex), luk = Stats_Total(stats->luk);

  derived->maxHp =
      Stats_MaxHp(stats->job, stats->level, vit, stats->isTranscendent);
  derived->maxSp =
      (stats->fixedBaseSp > 0)
          ? Stats_MaxSpFromBase(stats->fixedBaseSp, intel,
                                stats->isTranscendent)
          : Stats_MaxSp(stats->job, stats->level, intel,
                        stats->isTranscendent);

  derived->atk = Stats_BaseAtk(str, dex, luk, weapon->isRanged);

  // A staff's percent goes on both ends of the magic attack
  int matkPercent = 100 + stats->weapon.matkPercent;
  derived->matkMin = Stats_MatkMin(intel) * matkPercent / 100;
  derived->matkMax = Stats_MatkMax(intel) * matkPercent / 100;

  derived->hit = stats->level + dex + stats->hitBonus;
  derived->flee = stats->level + agi + stats->fleeBonus;

  // crit = (1 + LUK*0.3 + bonus) * (katar ? 2 : 1); the target's luck is
  // taken off when the blow is struck
  derived->crit = (1.0f + (float)luk * 0.3f + stats->critBonus) *
                  (weapon->isKatar ? 2.0f : 1.0f);
  derived->perfectDodge = 1 + luk / 10;
  derived->softMdef = intel + vit / 2;

  // Potions don't stack with each other, but skills add to them
  float speedMods = stats->potionSpeedMod + stats->skillSpeedMod;
  derived->aspd = Stats_Aspd(Stats_WeaponDelay(stats->job, stats->weapon.type),
                             agi, dex, speedMods);
  derived->hitsPerSecond = 50.0f / (200.0f - derived->aspd);
  derived->attackInterval = 1.0f / derived->hitsPerSecond;

  float castMultiplier = 1.0f - (float)dex / 150.0f;
  derived->castMultiplier = (castMultiplier > 0.0f) ? castMultiplier : 0.0f;

  // HP every 6 s: max(1, [maxHp/200] + [VIT/5])
  // SP every 8 s: [maxSp/100] + [INT/6] + 1, plus [INT/2] - 56 if INT >= 120
  derived->hpRegen = Max(1, derived->maxHp / 200 + vit / 5);
  derived->spRegen = derived->maxSp / 100 + intel / 6 + 1;
  if (intel >= 120)
    derived->spRegen += intel / 2 - 56;

  // A lower maximum takes what is above it away
  stats->hp = Min(stats->hp, derived->maxHp);
  stats->sp = Min(stats->sp, derived->maxSp);
}

Stats Stats_Create(JobId job) {
  Stats stats = {0};

  stats.level = 1;
  stats.job = (job >= 0 && job < JOB_COUNT) ? job : JOB_NOVICE;
  stats.statPoints = STATS_START_POINTS;
  for (int kind = 0; kind < STAT_COUNT; kind++)
    Stats_Primary(&stats, (StatKind)kind)->base = 1;
  stats.weapon.level = 1;

  Stats_Recalculate(&stats);
  stats.hp = stats.derived.maxHp;
  stats.sp = stats.derived.maxSp;
  return stats;
}

//------------------------------------------------------------------------------
// Leveling and stat points
//------------------------------------------------------------------------------

// [(x - 1)/10] + 2: two points a step up to 11, three up to 21, and so on
int Stats_RaiseCost(int base) { return (base - 1) / 10 + 2; }

bool Stats_CanRaise(const Stats *stats, StatKind kind) {
  // Reading only: the cast drops the const for Stats_Primary, nothing more
  int base = Stats_Primary((Stats *)stats, kind)->base;

  return base < STAT_BASE_CAP && stats->statPoints >= Stats_RaiseCost(base);
}

bool Stats_Raise(Stats *stats, StatKind kind) {
  if (!Stats_CanRaise(stats, kind))
    return false;

  Stat *stat = Stats_Primary(stats, kind);
  stats->statPoints -= Stats_RaiseCost(stat->base);
  stat->base++;
  Stats_Recalculate(stats);
  return true;
}

// 3 + [L/5]
int Stats_PointsForLeaving(int level) { return 3 + level / 5; }

int Stats_TotalPointsAt(int level) {
  int points = STATS_START_POINTS;

  for (int left = 1; left < level; left++)
    points += Stats_PointsForLeaving(left);
  return points;
}

bool Stats_LevelUp(Stats *stats) {
  if (stats->level >= STATS_MAX_LEVEL)
    return false;

  stats->statPoints += Stats_PointsForLeaving(stats->level);
  stats->level++;
  Stats_Recalculate(stats);
  return true;
}

//------------------------------------------------------------------------------
// Combat
//------------------------------------------------------------------------------
StatsAttack Stats_BasicAttack(void) {
  return (StatsAttack){.skillPercent = 100,
                       .sizePercent = 100,
                       .elementPercent = 100,
                       .attackerCount = 1};
}

// softDef = [VIT/2] + roll(a, max(a, [VIT*VIT/150] - 1)), a = [VIT*3/10]
int Stats_SoftDef(int vit, StatsRoll roll) {
  int low = vit * 3 / 10;

  return vit / 2 + roll(low, Max(low, vit * vit / 150 - 1));
}

// What the weapon adds to a blow.
// dexMin = [DEX * (4 + weaponLevel) / 5]
// Melee: roll(min(dexMin, weaponAtk), weaponAtk)
// Bow:   low = [weaponAtk * min(dexMin, weaponAtk) / 100]
//        roll(low, max(low, weaponAtk)) + roll(0, max(0, arrowAtk - 1))
// A critical blow gets all of the weapon (and of the arrow), with no roll.
static int WeaponRoll(const Stats *attacker, bool isCritical, StatsRoll roll) {
  const StatsWeapon *weapon = &attacker->weapon;
  const WeaponTable *table = &WEAPONS[weapon->type];

  if (weapon->type == STATS_WEAPON_UNARMED)
    return 0;
  if (isCritical)
    return weapon->atk + (table->isBow ? weapon->arrowAtk : 0);

  int dexMin = Stats_Total(attacker->dex) * (4 + weapon->level) / 5;
  if (table->isBow) {
    int low = weapon->atk * Min(dexMin, weapon->atk) / 100;
    return roll(low, Max(low, weapon->atk)) +
           roll(0, Max(0, weapon->arrowAtk - 1));
  }
  return roll(Min(dexMin, weapon->atk), weapon->atk);
}

// The steps, in this order. The damage is rounded down after each
// multiplication. There is no extra multiplier for a critical blow: it
// ignores defense and gets the whole weapon instead.
int Stats_PhysicalDamage(const Stats *attacker, const Stats *target,
                         const StatsAttack *attack, bool isCritical,
                         StatsRoll roll) {
  // 4. Base attack plus the weapon's roll; size affects the weapon only
  int damage = attacker->derived.atk +
               WeaponRoll(attacker, isCritical, roll) * attack->sizePercent / 100;

  // 5. The skill
  damage = damage * attack->skillPercent / 100;

  // 6. and 7. Hard defense takes a percent off, soft defense a flat amount.
  // A critical blow ignores both.
  if (!isCritical) {
    damage = damage * (100 - Clamp(target->hardDef, 0, 100)) / 100;
    damage -= Stats_SoftDef(Stats_Total(target->vit), roll);
  }

  // 8. At least 1, then the flat bonuses, which defense doesn't touch
  damage = Max(damage, 1);
  damage += attacker->weapon.refineBonus + attacker->masteryBonus;

  // 9. The element
  damage = damage * attack->elementPercent / 100;

  // 10. Cards: one multiplication per kind
  damage = damage * (100 + attack->raceBonus) / 100;
  damage = damage * (100 + attack->sizeBonus) / 100;
  damage = damage * (100 + attack->elementBonus) / 100;

  // 11. At least 1, unless the target is immune to the element
  if (attack->elementPercent == 0)
    return 0;
  return Max(damage, 1);
}

// hitChance = clamp(80 + HIT - FLEE, 5, 95). With more than two enemies on
// it, a target loses 10% of its flee for each one beyond the second.
int Stats_HitChance(const Stats *attacker, const Stats *target,
                    int attackerCount) {
  int flee = target->derived.flee;

  if (attackerCount > 2)
    flee = flee * Max(0, 100 - 10 * (attackerCount - 2)) / 100;
  return Clamp(80 + attacker->derived.hit - flee, 5, 95);
}

StatsHit Stats_PhysicalAttack(const Stats *attacker, const Stats *target,
                              const StatsAttack *attack, StatsRoll roll) {
  // 1. Perfect dodge
  if (Chance((float)target->derived.perfectDodge, roll))
    return (StatsHit){STATS_HIT_LUCKY, 0};

  // 2. Critical: the target's luck takes [LUK/5] percent off the chance.
  // A critical blow always lands: the hit check is skipped.
  float critChance =
      attacker->derived.crit - (float)Stats_Total(target->luk) / 5.0f;
  bool isCritical = critChance > 0.0f && Chance(critChance, roll);

  // 3. Hit
  if (!isCritical &&
      !Chance((float)Stats_HitChance(attacker, target, attack->attackerCount),
              roll))
    return (StatsHit){STATS_HIT_MISS, 0};

  return (StatsHit){
      isCritical ? STATS_HIT_CRITICAL : STATS_HIT_NORMAL,
      Stats_PhysicalDamage(attacker, target, attack, isCritical, roll)};
}

// damage = roll(matkMin, matkMax) * skillPercent/100 * (100 - hardMdef)/100
//          - softMdef, then * elementPercent/100
int Stats_MagicDamage(const Stats *attacker, const Stats *target,
                      const StatsAttack *attack, StatsRoll roll) {
  int damage = roll(attacker->derived.matkMin, attacker->derived.matkMax);

  damage = damage * attack->skillPercent / 100;
  damage = damage * (100 - Clamp(target->hardMdef, 0, 100)) / 100;
  damage -= target->derived.softMdef;
  damage = Max(damage, 1);
  damage = damage * attack->elementPercent / 100;

  if (attack->elementPercent == 0)
    return 0;
  return Max(damage, 1);
}

//------------------------------------------------------------------------------
// Runtime
//------------------------------------------------------------------------------
void Stats_Update(Stats *stats, float deltaTime) {
  if (stats->attackTimer > 0.0f)
    stats->attackTimer -= deltaTime;
  if (stats->castTimer > 0.0f)
    stats->castTimer -= deltaTime;

  // The dead don't recover
  if (Stats_IsDead(stats))
    return;

  stats->hpRegenTimer += deltaTime;
  // A loop, not an if: a long frame may hold more than one turn
  while (stats->hpRegenTimer >= STATS_HP_REGEN_SECONDS) {
    stats->hpRegenTimer -= STATS_HP_REGEN_SECONDS;
    Stats_Heal(stats, stats->derived.hpRegen, 0);
  }

  stats->spRegenTimer += deltaTime;
  while (stats->spRegenTimer >= STATS_SP_REGEN_SECONDS) {
    stats->spRegenTimer -= STATS_SP_REGEN_SECONDS;
    Stats_Heal(stats, 0, stats->derived.spRegen);
  }
}

bool Stats_CanAttack(const Stats *stats) { return stats->attackTimer <= 0.0f; }

void Stats_StartAttack(Stats *stats) {
  stats->attackTimer = stats->derived.attackInterval;
}

void Stats_TakeDamage(Stats *stats, int damage) {
  stats->hp = Max(0, stats->hp - Max(0, damage));
}

void Stats_Heal(Stats *stats, int hp, int sp) {
  stats->hp = Clamp(stats->hp + hp, 0, stats->derived.maxHp);
  stats->sp = Clamp(stats->sp + sp, 0, stats->derived.maxSp);
}

bool Stats_IsDead(const Stats *stats) { return stats->hp <= 0; }

void Stats_DrinkSpeedPotion(Stats *stats, float mod) {
  if (mod > stats->potionSpeedMod)
    stats->potionSpeedMod = mod;
  Stats_Recalculate(stats);
}
