#ifndef STATS_H
#define STATS_H

#include <stdbool.h>

// A character's numbers and the rules of combat. Pure logic: nothing here
// draws, reads the keyboard or knows about raylib, so it can be tested
// without a window (see stats_test.c) and used by the player, an enemy or a
// monster alike.
//
// Three kinds of data are kept apart:
// - Primary stats, which the player raises: STR, AGI, VIT, INT, DEX, LUK.
// - Derived stats, worked out from them by Stats_Recalculate.
// - Runtime state, which changes all the time: HP, SP and timers.
//
// [x] in the comments means rounded down; all values are non-negative.

//------------------------------------------------------------------------------
// Primary stats
//------------------------------------------------------------------------------
#define STAT_BASE_CAP 99      // highest base value of a primary stat
#define STATS_MAX_LEVEL 99
#define STATS_START_POINTS 48 // stat points of a new character

typedef enum {
  STAT_STR = 0,
  STAT_AGI,
  STAT_VIT,
  STAT_INT,
  STAT_DEX,
  STAT_LUK,
  STAT_COUNT
} StatKind;

// One primary stat. The formulas use the total; only base costs points.
typedef struct {
  int base;  // raised with stat points
  int bonus; // from gear and buffs
} Stat;

//------------------------------------------------------------------------------
// Jobs and weapons: their values are in tables in stats.c
//------------------------------------------------------------------------------
typedef enum {
  JOB_NOVICE = 0,
  JOB_SWORDMAN,
  JOB_MAGE,
  JOB_ARCHER,
  JOB_KNIGHT,
  JOB_WIZARD,
  JOB_HUNTER,
  JOB_ACOLYTE,
  JOB_MERCHANT,
  JOB_THIEF,
  JOB_PRIEST,
  JOB_BLACKSMITH,
  JOB_ASSASSIN,
  JOB_COUNT
} JobId;

typedef enum {
  STATS_WEAPON_UNARMED = 0,
  STATS_WEAPON_DAGGER,
  STATS_WEAPON_SWORD,
  STATS_WEAPON_TWO_HANDED_SWORD,
  STATS_WEAPON_AXE,
  STATS_WEAPON_KATAR,
  STATS_WEAPON_BOW,
  STATS_WEAPON_STAFF,
  STATS_WEAPON_COUNT
} StatsWeaponType;

// The weapon in hand
typedef struct {
  StatsWeaponType type;
  int atk;         // its attack
  int level;       // 1 .. 4: a higher level rolls closer to its attack
  int refineBonus; // flat damage from refining
  int arrowAtk;    // bows only: the attack of the arrow
  int matkPercent; // staffs: percent added to magic attack
} StatsWeapon;

//------------------------------------------------------------------------------
// Derived stats: never set by hand, always by Stats_Recalculate
//------------------------------------------------------------------------------
typedef struct {
  int maxHp, maxSp;
  int atk;              // base attack, before the weapon's roll
  int matkMin, matkMax; // magic attack is rolled between these
  int hit, flee;
  float crit;           // percent, before the target's luck is taken off
  int perfectDodge;     // percent
  int softMdef;
  float aspd;           // attack speed, at most STATS_ASPD_CAP
  float hitsPerSecond;
  float attackInterval; // seconds from one attack to the next
  float castMultiplier; // what a skill's cast time is multiplied by
  int hpRegen, spRegen; // gained each time the regen timer comes round
} DerivedStats;

#define STATS_ASPD_CAP 190.0f
#define STATS_HP_REGEN_SECONDS 6.0f
#define STATS_SP_REGEN_SECONDS 8.0f

//------------------------------------------------------------------------------
// Everything about one character
//------------------------------------------------------------------------------
typedef struct {
  // What it is. After changing any of this, call Stats_Recalculate.
  int level;
  JobId job;
  bool isTranscendent;
  Stat str, agi, vit, intel, dex, luk; // "intel": int is a C keyword
  int statPoints;                      // left to spend
  StatsWeapon weapon;

  // From gear and buffs. After changing any, call Stats_Recalculate.
  int hitBonus, fleeBonus;
  float critBonus;       // percent
  int hardDef, hardMdef; // percent of a blow that armor takes off, 0 .. 100
  int masteryBonus;      // flat damage from weapon mastery
  int fixedBaseSp;       // above 0: its base SP, whatever its job and level
  float potionSpeedMod;  // of the strongest speed potion in effect
  float skillSpeedMod;   // of all speed skills in effect, added together

  DerivedStats derived;

  // Runtime state
  int hp, sp;
  float attackTimer; // seconds until it may attack again
  float castTimer;   // seconds left of the skill being cast
  float hpRegenTimer, spRegenTimer;
} Stats;

// A new character of a job: level 1, every stat at 1, STATS_START_POINTS
// points, unarmed, full HP and SP.
Stats Stats_Create(JobId job);

// Works out derived from everything else. Call it when the level, a stat,
// the job, the gear or a buff changes: not every frame. HP and SP above
// their new maximum are brought down to it.
void Stats_Recalculate(Stats *stats);

// Base plus bonus: what the formulas use.
int Stats_Total(Stat stat);

// The primary stat of a kind, to read or change it by its kind.
Stat *Stats_Primary(Stats *stats, StatKind kind);
const char *Stats_Name(StatKind kind);
const char *Stats_JobName(JobId job);
const char *Stats_WeaponName(StatsWeaponType type);

//------------------------------------------------------------------------------
// Leveling and stat points
//------------------------------------------------------------------------------

// Points it costs to raise a base stat from base to base + 1.
int Stats_RaiseCost(int base);

// Whether a stat can be raised: it is under the cap and there are points.
bool Stats_CanRaise(const Stats *stats, StatKind kind);

// Raises a base stat by one and pays for it. False, and nothing changes, if
// it can't be raised. Recalculates.
bool Stats_Raise(Stats *stats, StatKind kind);

// Points gained when leaving a level for the next.
int Stats_PointsForLeaving(int level);

// All the points a character has had by the time it reaches a level.
int Stats_TotalPointsAt(int level);

// One level up, with its points. False at the highest level. Recalculates.
bool Stats_LevelUp(Stats *stats);

//------------------------------------------------------------------------------
// The formulas on their own: Stats_Recalculate uses them, and so do the tests
//------------------------------------------------------------------------------
int Stats_BaseAtk(int str, int dex, int luk, bool isRanged);
int Stats_MatkMin(int intel);
int Stats_MatkMax(int intel);
int Stats_MaxHp(JobId job, int level, int vit, bool isTranscendent);
int Stats_MaxSp(JobId job, int level, int intel, bool isTranscendent);
// The same from a base SP given, in place of the one a job has at a level.
int Stats_MaxSpFromBase(int baseSp, int intel, bool isTranscendent);
float Stats_Aspd(int weaponDelay, int agi, int dex, float speedMods);

// The delay of a weapon in the hands of a job: lower is faster.
int Stats_WeaponDelay(JobId job, StatsWeaponType type);

// Seconds a skill takes to cast, from its cast time at 0 DEX.
float Stats_CastTime(const Stats *stats, float baseCast);

//------------------------------------------------------------------------------
// Combat
//------------------------------------------------------------------------------

// A random whole number from min to max, both included. The game passes a
// wrapper around raylib's GetRandomValue; the tests pass one that always
// answers min or max, so that a result can be checked exactly.
typedef int (*StatsRoll)(int min, int max);

// What is particular to one attack. Stats_BasicAttack gives a plain one.
typedef struct {
  int skillPercent;   // 100 = a normal attack
  int sizePercent;    // of the weapon against the target's size
  int elementPercent; // of the attack's element against the target's; 0 = immune
  // Card bonuses in percent. Cards of one kind add up into one number;
  // the three kinds multiply.
  int raceBonus, sizeBonus, elementBonus;
  int attackerCount; // enemies attacking the target, this one included
} StatsAttack;

StatsAttack Stats_BasicAttack(void);

typedef enum {
  STATS_HIT_NORMAL = 0,
  STATS_HIT_CRITICAL,
  STATS_HIT_MISS,  // the target's flee was too high
  STATS_HIT_LUCKY, // the target's perfect dodge
} StatsHitKind;

typedef struct {
  StatsHitKind kind;
  int damage; // 0 for a miss
} StatsHit;

// The part of soft defense that is rolled, for a VIT.
int Stats_SoftDef(int vit, StatsRoll roll);

// Chance in percent, 5 .. 95, that an attack lands on a target.
int Stats_HitChance(const Stats *attacker, const Stats *target,
                    int attackerCount);

// The damage of a physical blow that lands, critical or not: steps 4 to 11
// of the rules in stats.c. No dodge, critical or hit check.
int Stats_PhysicalDamage(const Stats *attacker, const Stats *target,
                         const StatsAttack *attack, bool isCritical,
                         StatsRoll roll);

// One physical attack from start to end: perfect dodge, critical, hit, then
// the damage. Takes nothing off the target's HP: see Stats_TakeDamage.
StatsHit Stats_PhysicalAttack(const Stats *attacker, const Stats *target,
                              const StatsAttack *attack, StatsRoll roll);

// The damage of a spell. Magic always lands: flee and perfect dodge don't
// count against it.
int Stats_MagicDamage(const Stats *attacker, const Stats *target,
                      const StatsAttack *attack, StatsRoll roll);

//------------------------------------------------------------------------------
// Runtime
//------------------------------------------------------------------------------

// Lets time pass: timers run down, HP and SP come back. Call once per game
// frame with the seconds since the last one (raylib's GetFrameTime()).
void Stats_Update(Stats *stats, float deltaTime);

// Whether enough time has passed since the last attack.
bool Stats_CanAttack(const Stats *stats);

// Starts the wait until the next attack. Call when an attack starts.
void Stats_StartAttack(Stats *stats);

void Stats_TakeDamage(Stats *stats, int damage);
void Stats_Heal(Stats *stats, int hp, int sp);
bool Stats_IsDead(const Stats *stats);

// A speed potion takes effect: only the strongest one in effect counts.
// A mod of 0.2 makes attacks 20% faster. Recalculates.
void Stats_DrinkSpeedPotion(Stats *stats, float mod);

#endif // STATS_H
