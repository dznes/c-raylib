# Character

The player character and what goes with it, as modules other programs
compile in (the tileset game in `../tileset` does):

- `player.c`, `player.h`: movement, the states (idle, walk, attack, hurt,
  roll) and their animations, blows, and drawing with a shadow.
- `weapon.c`, `weapon.h`: the weapon in the player's hand, following the hand
  frame by frame, and the sweep of its blow. Four kinds.

- `job.c`, `job.h`: the sprite sheet of each job, from `resources/jobs/`
  (see the README there for the layout a sheet needs). The player wears the
  sheet of its job, or its own where a job has none.
- `tools/make_job_sheets.py`: draws those sheets, from the bodies in
  `resources/jobs/source/` and the heads in `resources/male-head.png`.
- `stats.c`, `stats.h`: a character's numbers and the rules of combat:
  primary stats, what derives from them, HP and SP, attack speed, physical
  and magic damage, leveling and stat points. No raylib in it.
- `stats_ui.c`, `stats_ui.h`: what the player sees of them: HP and SP bars,
  the stat window (C), and the numbers that rise from whoever is hit.
- `stats_test.c`: tests of `stats.c`, without a window.

The animations are played by `../animation`, which `player.h` includes.

`main.c` is a small program that shows them on their own, with a training
dummy to hit: hold A to attack, C for the stat window, L to level up, J for
the next job, S for the next weapon.

# Compile

    cc main.c player.c weapon.c job.c stats.c stats_ui.c ../animation/animation.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main

# Test

    cc -Wall -Wextra stats_test.c stats.c -o stats_test -lm && ./stats_test

The pictures, `resources/assassin-walk.png` and `resources/weapons.png`, are
kept here only. They are loaded as `../character/resources/...`, so a program
that uses the player has to be run from a directory next to this one.
