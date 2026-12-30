# Maps

Several isometric maps, each with its own biome, that you can walk around in,
edit, create, rename and delete. Plants, objects and buildings stand on the
tiles and take them up: the player and the monsters can't walk onto a tile
that something stands on.

# Compile

    cc main.c minimap.c ../animation/animation.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main

The sprite sheet animations are played by `../animation`.

# Walking around

| Key | |
|---|---|
| arrows | walk |
| A | attack: the blow reaches the tile in front and the two beside it |
| S | switch weapon: sword, dagger, axe, katar |
| SPACE | roll two tiles the way the player faces; blows miss during its first half |
| PAGE UP / PAGE DOWN, or 1-9 | go to another map |
| mouse wheel | zoom, far enough out to see a good part of a map |
| TAB | edit the maps |

The minimap in the top right corner shows the whole map around the player,
who is always in its middle, with the monsters in red and the player's tile
written under it. Its `-` and `+` buttons zoom it, and so do the wheel while
the mouse is over it and the `-` and `+` keys. All the way out, the whole map
fits wherever the player stands. While editing it shows the map around the
middle of the view. It is in `minimap.c`.

Monsters wander until the player comes within seven tiles, then go after it
and attack. Their blow hurts the player and sends it sliding. A monster
staggers when hit and dies after three blows. The tiles an attack reaches are
shaded while it lasts. Rolls and slides stop at tiles that are taken up, like
walking does.

The Capital is laid out, not grown: a wall with a gate in the middle of every
side, two avenues crossing at a square with a fountain, a ring street and a
few narrow ones lined with houses that stand apart, a canal with bridges and
watchtowers, a chapel behind the square, a market around a market hall, a
park, and the castle in a court behind its own wall in the corner furthest
back. It is kept plain on purpose: one picture per kind of ground, grass
yards, little clutter. A new map of
the biome "city" that the program fills in is laid out the same way.

# Editing

| Key or button | |
|---|---|
| 1 / 2 | the brush lays ground / puts objects |
| left mouse | lay the ground picked (hold to paint), or put the object picked |
| right mouse | take away the object under the mouse |
| B | the palette lists the map's biome only / every biome |
| F | cover the whole map in the ground picked |
| G | show the grid: tiles nothing can walk on are outlined in red |
| W A S D, arrows, middle mouse | move the view (hold SHIFT to move it faster) |
| N | new map: name, biome, size (24 to 240 tiles a side), filled in by the program or bare |
| F2 | rename the map |
| DELETE | delete the map and its file (asks first) |
| CTRL+S | save |
| TAB | back to walking |

Maps are also saved when you go to another map and when you close the window.

# Files

- `maps/map_NNN.map`: one text file per map. If there is none, the program
  makes five, each 240 x 240 tiles: a forest, a desert, a snow field, a
  volcano, and the Capital, a walled city. Delete the files to have them made
  again.
- The pictures of the player, its weapons and the monster are not here: they
  are loaded from `../character/resources` and `../monster/resources`.
- `tools/source_tiles/`: the tiles of the tileset project, as they are there.
- `resources/tiles/`, `resources/objects/`: the grounds, and the plants,
  objects and buildings, all made by `tools/make_assets.py`: the original
  tiles, the grounds of the other biomes recolored from them, and the
  objects, which it draws. It makes every picture twice the size of the
  original tiles, with smoothed edges, and in muted, dusty colors, to go with
  the player and the monsters. The numbers at "The look of the player and
  the monsters" in the script set how far that goes. Run
  `python3 tools/make_assets.py` here after changing it (needs ImageMagick).

- `resources/kenney_retro-medieval-kit/`: the Retro Medieval Kit by Kenney
  (www.kenney.nl), whole and as it came: 3D building pieces, under the
  Creative Commons Zero licence (see its `License.txt`).
- `resources/objects/kit_*.png`: the Capital's houses, shops, hall, inn,
  manor, chapel, market hall, watchtower, city wall, towers, castle (on 6 x 6
  tiles: curtain wall, round towers, hall, wing and belfry in one picture),
  trees, barrels, crates, stalls and fences, put
  together from pieces of the kit and rendered at the map's angle by
  `tools/render_kit.c`. Which pieces make up each one is listed near the end
  of that file. After changing it:

      cc tools/render_kit.c -o tools/render_kit $(pkg-config --cflags --libs raylib) -lm && ./tools/render_kit

  `./tools/render_kit catalog` makes `tools/kit_catalog.png` instead: every
  piece of the kit on its own, turned all four ways.

# Adding a ground or an object

Put its picture in `resources/`, then add a line at the **end** of
`TILE_KINDS` or `OBJECT_KINDS` in `main.c`: map files name a kind by its place
in the list. An object's picture is centered on, and ends at, the front corner
of the tiles it stands on (the top face of a tile is 64x32 pixels in the
pictures).
