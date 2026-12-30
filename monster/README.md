# Monster

The undead knight: a monster that stands on a tile grid, turns to face the
player, swings its sword when the player steps into its hit box, and staggers
when hit. See `monster.h`.

It is a module, not a program: it has no `main.c`. It uses the player from
`../character`, the tile grid from `../tileset` and the animations of
`../animation`, and is compiled into the
program that uses it, for example the one in `../tileset`:

    #include "../monster/monster.h"

    cc main.c ... ../monster/monster.c ...

Its picture, `resources/undead-knight.png`, is kept here only. It is loaded
as `../monster/resources/undead-knight.png`, so a program that uses the
monster has to be run from a directory next to this one.
