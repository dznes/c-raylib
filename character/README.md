# Character

The player character and what goes with it, as modules other programs
compile in (the tileset game in `../tileset` does):

- `player.c`, `player.h`: movement, the states (idle, walk, attack, hurt,
  roll) and their animations, blows, and drawing with a shadow.
- `weapon.c`, `weapon.h`: the weapon in the player's hand, following the hand
  frame by frame, and the sweep of its blow. Six kinds: the sword and the
  axe are swung, the dagger and the katar thrust, the bow is shot and the
  staff cast with.
- `projectile.c`, `projectile.h`: what the bow and the staff send at their
  target, an arrow and a magic sphere.
- `tools/make_ranged_weapons.py`: draws the bow, the staff, the arrow and
  the sphere into `resources/weapons.png`.

- `job.c`, `job.h`: the sprite sheet of each job, from `resources/jobs/`
  (see the README there for the layout a sheet needs), and where the weapon
  hand is in its hurt and attacking frames (`job_holds.h`). The player wears
  the sheet of its job, or its own where a job has none.
- `tools/make_job_sheets.py`: draws those sheets, from the bodies in
  `resources/jobs/source/` and the heads in `resources/male-head.png`, and
  writes `job_holds.h`.
- `stats.c`, `stats.h`: a character's numbers and the rules of combat:
  primary stats, what derives from them, HP and SP, attack speed, physical
  and magic damage, leveling and stat points. No raylib in it.
- `stats_ui.c`, `stats_ui.h`: what the player sees of them: HP and SP bars,
  the stat window (C), and the numbers that rise from whoever is hit.
- `stats_test.c`: tests of `stats.c`, without a window.
- `skill.c`, `skill.h`: the four active skills of every job, with their SP
  cost, cooldown and cast time, and the buffs in effect. No raylib in it.
- `skill_fx.c`, `skill_fx.h`: what each skill looks like when it goes off,
  drawn with no pictures, the way effects are in animation: see-through two-tone
  shapes with pointed ends, stars of light and spiked bursts where a blow
  lands, and a glow over them. Every skill has a look of its own, and gives
  off light in its color.
- `tools/make_effect_sheets.py`: cuts the pictures the skills are shown with
  (fires, lightning, dust, cuts, wings...) out of the sheets of effects in
  `resources/effects/source/` into `resources/effects.png`, and writes where
  they are to `skill_sprites.h`. Which skill has which picture is in the
  table in `skill.c`; where a picture goes and how it plays, in
  `skill_fx.c`. Run it after changing a sheet or the list of frames in it,
  and compile again.
- `skill_ui.c`, `skill_ui.h`: the skill bar at the bottom of the window, in
  the middle.
- `skill_test.c`: tests of `skill.c`, and of the balance of the jobs.

The animations are played by `../animation`, which `player.h` includes.

`main.c` is a small program that shows them on their own, with a training
dummy to hit: hold A to attack, 1 to 4 (or a click on the bar) for the skills
of the job, C for the stat window, L to level up, J for the next job, S for
the next weapon, H to lose HP (so that there is something to heal). The player
has a base SP of 500 here whatever its job and level (`TEST_BASE_SP` in
`main.c`), and all its SP back every frame (`HAS_INFINITE_SP`), so the skills
can be tried without waiting for it. The floor
and whoever stands on it are lit by `../tileset/lighting.c`, by its sun and
its moon: T turns the lighting on and off, N held down moves the time of
day on. The player carries no light of its own (the torch of that module is
not used here): what lights the floor, the player and the dummy besides is
a skill going off, in its own color, which shows best at night. A blow that
lands shakes the scene, and the heaviest flash over it. Every job has four attacks of its own,
a swing, a thrust, a bow shot and a cast: which one it shows goes by the
weapon. An arrow or a sphere flies to the dummy if that is in range and in
front of the player, and does its damage when it arrives.

# Compile

    cc main.c player.c weapon.c projectile.c job.c stats.c stats_ui.c skill.c skill_fx.c skill_ui.c ../animation/animation.c ../tileset/lighting.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main

# Test

    cc -Wall -Wextra stats_test.c stats.c -o stats_test -lm && ./stats_test
    cc -Wall -Wextra skill_test.c skill.c stats.c -o skill_test -lm && ./skill_test

# Skills

Every job has four active skills, in the slots of the skill bar. A skill is
struck with the weapon in hand and shown by that weapon's own attack of the
job, with an effect of its own on top. It takes its SP when it is used and
can't be used again until its cooldown is over; a spell is cast first, the
player standing still, for a time that DEX shortens.

What a skill does goes by its kind:

- Physical: blows of the weapon, each the skill's percent of a normal one,
  from the wielder's ATK: STR with a melee weapon, DEX with a bow. It
  reaches as far as the weapon does, and can miss or be critical like any
  blow, unless the skill says otherwise.
- Magic: a percent of MATK, which comes from INT. It reaches as far as an
  arrow whatever the weapon, and always lands.
- Heal: HP for the user, `[(level + INT) / 8]` times the skill's factor.
- Buff: raises some of the user's numbers for a while.

The slots are laid out alike for every job: a quick skill (back after 3
seconds), a stronger one (7 to 9), the job's heaviest (10 to 13) and a buff.
The acolyte and the priest have a heal in the third slot instead.

The numbers are in the table in `skill.c`, and are tuned with the fights
`skill_test.c` plays out: every job at levels 40, 60 and 80, built as a
player would build it (its stat points on the stats it fights with, its
weapon in hand), 30 seconds against a monster of its level, using its buff,
then the strongest skill that is ready, and its weapon in between. The test
fails unless, at level 60:

- every first job deals within 12% of the average of the first jobs, and
  every second job of that of the second jobs;
- the second jobs deal about 1.25 times what the first jobs do, and the
  novice about 0.55 times;
- the acolyte and the priest deal about 0.8 times the others of their rank:
  they heal instead;
- no job is better off with its weapon alone.

At levels 40 and 80 a job may be 25% off: magic attack grows faster with INT
than base attack with STR, which pulls the jobs apart away from the middle.
The SP a skill costs goes by the SP its job has: every job can keep its
skills up for about as long. `./skill_test table` prints the fights.

Change a number in `skill.c` and run the test: it says which job is off.

The pictures, `resources/assassin-walk.png`, `resources/weapons.png` and
`resources/effects.png`, are kept here only. They are loaded as `../character/resources/...`, so a program
that uses the player has to be run from a directory next to this one.
