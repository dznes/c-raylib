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

The animations are played by `../animation`, which `player.h` includes.

`main.c` is a small program that shows them on their own, with a training
dummy to hit: hold A to attack, C for the stat window, L to level up, J for
the next job, S for the next weapon. Every job has four attacks of its own,
a swing, a thrust, a bow shot and a cast: which one it shows goes by the
weapon. An arrow or a sphere flies to the dummy if that is in range and in
front of the player, and does its damage when it arrives.

# Compile

    cc main.c player.c weapon.c projectile.c job.c stats.c stats_ui.c ../animation/animation.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main

# Test

    cc -Wall -Wextra stats_test.c stats.c -o stats_test -lm && ./stats_test

The pictures, `resources/assassin-walk.png` and `resources/weapons.png`, are
kept here only. They are loaded as `../character/resources/...`, so a program
that uses the player has to be run from a directory next to this one.
