# Compile

The player and its weapon come from `../character`, the monster from
`../monster`, and the animations they play from `../animation`:

    cc main.c tileset.c enemy.c lighting.c ../character/player.c ../character/weapon.c ../animation/animation.c ../monster/monster.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main

Their pictures are in `../character/resources` and `../monster/resources`,
and are loaded from there: run the program from this directory.
