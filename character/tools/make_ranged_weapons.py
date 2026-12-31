#!/usr/bin/env python3
"""Draws the bow, the staff, the arrow and the magic sphere into
resources/weapons.png, in a second row under the pictures that are there:
the sword, the dagger, the axe, the katar and the two sweeps, which it
leaves alone.

Run from the project directory (needs Pillow and numpy):
    python3 tools/make_ranged_weapons.py

Running it again draws the second row again. Where each picture is, is
printed: weapon.c and projectile.c have the same rectangles.
"""
import numpy as np
from PIL import Image

PATH = "resources/weapons.png"
FIRST_ROW_HEIGHT = 58   # the pictures that were there
SECOND_ROW_TOP = 60
HEIGHT = 108

OUTLINE = (59, 35, 49, 255)        # the dark of the other pictures' outlines
WOOD = (150, 88, 52, 255)
WOOD_LIGHT = (198, 134, 84, 255)
WOOD_DARK = (104, 52, 44, 255)
STRING = (226, 220, 204, 255)
STEEL = (214, 214, 224, 255)
FEATHER = (222, 84, 72, 255)
GOLD = (236, 184, 84, 255)
ORB = (86, 156, 248, 255)
ORB_LIGHT = (170, 220, 255, 255)
ORB_CORE = (244, 252, 255, 255)
ORB_GLOW = (86, 156, 248, 110)


def canvas(width, height):
    return np.zeros((height, width, 4), np.uint8)


def outlined(picture):
    """The picture with a dark line around everything opaque in it."""
    solid = picture[:, :, 3] == 255
    around = np.zeros_like(solid)
    around[1:, :] |= solid[:-1, :]
    around[:-1, :] |= solid[1:, :]
    around[:, 1:] |= solid[:, :-1]
    around[:, :-1] |= solid[:, 1:]
    picture[around & ~solid] = OUTLINE
    return picture


def bow():
    """Aimed to the right: the stave bulges that way, the string is behind
    it. The hand holds the middle of the stave."""
    picture = canvas(13, 45)
    for y in range(1, 44):
        along = (y - 22) / 21.0                 # -1 at the top tip, 1 at the bottom
        x = 2 + int(round(7 * (1 - along * along)))
        picture[y, x] = WOOD
        picture[y, x + 1] = WOOD_LIGHT if abs(along) < 0.8 else WOOD
        picture[y, 2] = STRING
    picture[19:26, 9:11] = WOOD_DARK            # the grip
    picture[1:3, 2:4] = GOLD                    # the tips, where the string is tied
    picture[42:44, 2:4] = GOLD
    return outlined(picture)


def staff():
    """Pointing to the right, its head a blue stone in a golden claw. The
    hand holds it a third of the way up."""
    picture = canvas(56, 13)
    picture[6, 1:44] = WOOD
    picture[5, 1:44] = WOOD_LIGHT
    picture[7, 1:44] = WOOD_DARK
    picture[5:8, 1:3] = GOLD                    # the foot
    picture[5:8, 14:20] = WOOD_DARK             # the grip
    for x, y in ((43, 4), (44, 3), (45, 2), (46, 2), (43, 8), (44, 9), (45, 10),
                 (46, 10), (43, 5), (43, 6), (43, 7), (47, 1), (47, 11)):
        picture[y, x] = GOLD
    for y in range(13):                         # the stone
        for x in range(42, 56):
            far = (x - 49.5) ** 2 + (y - 6) ** 2
            if far <= 16:
                picture[y, x] = ORB_CORE if far <= 2 else ORB_LIGHT if far <= 7 else ORB
    return outlined(picture)


def arrow():
    """Flying to the right."""
    picture = canvas(28, 7)
    picture[3, 3:23] = WOOD_LIGHT
    for i in range(4):                          # the head
        picture[3 - (3 - i) // 2:4 + (3 - i) // 2, 22 + i] = STEEL
    for x in range(2, 7):                       # the feathers
        picture[1, x] = FEATHER
        picture[5, x] = FEATHER
    picture[2, 3:8] = FEATHER
    picture[4, 3:8] = FEATHER
    return outlined(picture)


def sphere():
    """A ball of light, brightest in the middle and fading at the rim."""
    size = 19
    picture = canvas(size, size)
    middle = (size - 1) / 2
    for y in range(size):
        for x in range(size):
            far = np.hypot(x - middle, y - middle)
            if far <= 3:
                picture[y, x] = ORB_CORE
            elif far <= 5.2:
                picture[y, x] = ORB_LIGHT
            elif far <= 7.2:
                picture[y, x] = ORB
            elif far <= 9.2:
                picture[y, x] = ORB_GLOW
    return picture


def main():
    old = np.asarray(Image.open(PATH).convert("RGBA"))
    sheet = canvas(old.shape[1], HEIGHT)
    sheet[:FIRST_ROW_HEIGHT] = old[:FIRST_ROW_HEIGHT]

    x = 2
    for name, picture in (("bow", bow()), ("staff", staff()), ("arrow", arrow()),
                          ("sphere", sphere())):
        height, width = picture.shape[:2]
        sheet[SECOND_ROW_TOP:SECOND_ROW_TOP + height, x:x + width] = picture
        print("%s: {%d, %d, %d, %d}" % (name, x, SECOND_ROW_TOP, width, height))
        x += width + 2
    Image.fromarray(sheet).save(PATH)


if __name__ == "__main__":
    main()
