# Character

The player character and what goes with it, as modules other programs
compile in (the tileset game in `../tileset` does):

- `player.c`, `player.h`: movement, the states (idle, walk, attack, hurt,
  roll) and their animations, blows, and drawing with a shadow.
- `weapon.c`, `weapon.h`: the weapon in the player's hand, following the hand
  frame by frame, and the sweep of its blow. Four kinds.

The animations are played by `../animation`, which `player.h` includes.

`main.c` is a small program that shows them on their own.

# Compile

    cc main.c player.c weapon.c ../animation/animation.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main

The pictures, `resources/assassin-walk.png` and `resources/weapons.png`, are
kept here only. They are loaded as `../character/resources/...`, so a program
that uses the player has to be run from a directory next to this one.
