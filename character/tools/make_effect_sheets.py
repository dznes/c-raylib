#!/usr/bin/env python3
"""Cuts the pictures the skills are shown with out of the sheets of effects
in resources/effects/source/, and puts them side by side into
resources/effects.png.

A sheet of effects has many animations on it, each a run of pictures on a
background of one color. Every animation used is listed in SPRITES below
with where its frames are. Its frames are put into cells of one size, one
after the other, so that skill_fx.c can show frame after frame; where the
cells are is written to skill_sprites.h.

- The background, white on most sheets, is made see-through: only what is
  connected to the edge of a frame, so that the white inside a picture
  stays. On the sheet with a black background the darkness itself is the
  see-through part: the brighter a pixel, the more solid.
- A frame goes into its cell by its middle, or with the middle of its lower
  edge on that of the cell ("bottom"), for what stands on the ground. Frames
  given as a "grid" are cells of the sheet as they are, which keeps what
  moves from frame to frame where it is.
- "gray": the pictures are made gray, light where they were light, so
  that a skill can show them in its own color.
- "holes": pure black inside a picture is see-through too.
- "hollow": so is the background's color inside a picture, for one that has
  none of its own: a ring is then a ring and not a disc.

Run from the project directory (needs Pillow and numpy), and compile again:
    python3 tools/make_effect_sheets.py
With --review it also writes review_effects.png: the atlas on a dark
ground with every cell outlined.
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

SOURCES = "resources/effects/source"
ATLAS = "resources/effects.png"
HEADER = "skill_sprites.h"
ATLAS_WIDTH = 2048
PADDING = 1   # see-through pixels around every frame in its cell


def row(x, y, width, height, count, step):
    """count boxes of one size in a row, step apart."""
    return [(x + step * i, y, width, height) for i in range(count)]


def grid(cell, cells):
    """Cells (column, row) of a sheet cut into squares of cell pixels."""
    return [(column * cell, line * cell, cell, cell) for line, column in cells]


# name (SKILL_SPRITE_<name> in skill.h): the sheet, how its frames are put
# into their cells, and the frames: (x, y, width, height) on the sheet
SPRITES = [
    ("FIRE_RING", "effect-fire-ring.png", dict(place="grid"),
     grid(150, [(0, c) for c in range(1, 7)] + [(1, c) for c in range(7)]
          + [(2, c) for c in range(5)])),
    ("EXPLOSION", "effects-explosion.png", dict(place="bottom"),
     row(220, 0, 110, 90, 8, 110)),
    ("LAVA_BLAST", "effect-smoke-explosions.png", dict(place="bottom"),
     [(27, 190, 56, 47), (121, 188, 64, 51), (228, 186, 69, 58),
      (341, 183, 71, 63), (454, 180, 63, 61), (558, 178, 61, 50),
      (677, 184, 57, 51), (798, 180, 57, 51)]),
    ("DUST_RING", "effect-smoke-explosions.png", dict(place="center"),
     [(45, 61, 27, 23), (154, 52, 61, 41), (283, 38, 103, 69),
      (432, 36, 106, 73), (578, 36, 114, 73), (728, 36, 114, 73),
      (900, 30, 108, 75)]),
    ("HIT", "effects-shots.png", dict(place="center", holes=True),
     [(8, 11, 45, 44), (65, 7, 45, 52), (122, 9, 43, 48), (178, 9, 44, 47),
      (233, 11, 45, 44), (290, 11, 45, 43), (348, 9, 44, 47),
      (403, 10, 45, 45), (460, 11, 45, 44)]),
    # Ten cuts, not an animation: one is shown for each blow
    ("STRIKE", "strike-effects.png", dict(place="center", gray=True),
     [(17, 4, 56, 82), (206, 5, 38, 80), (460, 22, 69, 45), (751, 21, 27, 48),
      (110, 25, 49, 40), (296, 25, 37, 39), (381, 31, 48, 28)]),
    ("LIGHT_BALL", "effect-light-ball.png", dict(place="center"),
     [(35, 34, 71, 51), (183, 21, 115, 77), (335, 9, 152, 101),
      (510, 9, 141, 101), (694, 23, 113, 74), (879, 35, 84, 50)]),
    ("BLUE_FIRE", "effect-blue-fire.png", dict(place="bottom"),
     [(40, 34, 93, 127), (261, 30, 91, 136), (437, 21, 179, 153),
      (657, 10, 179, 176), (15, 256, 179, 181), (255, 255, 139, 184),
      (490, 262, 110, 169), (713, 270, 74, 115), (63, 510, 67, 95),
      (276, 518, 47, 137)]),
    # The same flames, for a skill to color
    ("FLAME", "effect-blue-fire.png", dict(place="bottom", gray=True),
     [(437, 21, 179, 153), (657, 10, 179, 176), (15, 256, 179, 181),
      (255, 255, 139, 184), (490, 262, 110, 169), (713, 270, 74, 115),
      (63, 510, 67, 95), (276, 518, 47, 137)]),
    ("CLAW", "effects-misc.png", dict(place="bottom", hollow=True),
     [(7, 200, 59, 18), (76, 189, 59, 40), (145, 180, 77, 58),
      (232, 171, 83, 76), (325, 166, 85, 86), (421, 159, 84, 100),
      (12, 279, 98, 104), (139, 278, 109, 106), (285, 286, 91, 91),
      (447, 308, 73, 60)]),
    # The sign for a flash of the blade, drawn with the brush: it is struck
    # across and then stands
    ("FLASH_SIGN", "effects-misc.png", dict(place="center"),
     [(259, 430, 87, 49), (176, 426, 71, 57), (93, 426, 72, 57),
      (7, 413, 73, 84), (358, 413, 73, 84), (443, 413, 73, 84)]),
    ("IMPACT_DUST", "effects-misc.png", dict(place="center"),
     [(8, 531, 82, 63), (100, 526, 89, 74), (199, 526, 89, 74),
      (298, 525, 73, 76), (382, 527, 76, 72), (462, 527, 84, 72)]),
    ("POISON", "effects-misc.png", dict(place="bottom", gray=True),
     [(10, 762, 27, 35), (49, 742, 55, 75), (116, 726, 61, 93),
      (189, 724, 81, 89), (283, 723, 84, 91), (378, 731, 93, 75),
      (483, 736, 100, 66), (620, 738, 115, 62), (770, 738, 112, 60)]),
    ("CRACKS", "effects-misc.png", dict(place="center"),
     [(5, 982, 52, 27), (67, 965, 83, 62), (160, 958, 153, 76),
      (323, 958, 153, 76), (486, 958, 153, 76)]),
    ("RINGS", "effects-misc.png", dict(place="center", gray=True, hollow=True),
     [(8, 639, 19, 50), (60, 641, 17, 46), (110, 636, 30, 54),
      (170, 636, 28, 51), (227, 635, 40, 59), (298, 636, 38, 55),
      (364, 636, 38, 51), (434, 638, 36, 49), (497, 642, 24, 40),
      (547, 643, 23, 37), (596, 648, 11, 28), (634, 650, 9, 25)]),
    ("SPIKE", "effects-misc.png", dict(place="center", gray=True),
     [(629, 200, 222, 157)]),
    ("FIREBALL", "magic-effects.png", dict(place="center"),
     row(5, 10, 40, 62, 6, 74)),
    ("ROCK", "magic-effects.png", dict(place="center"),
     [(27, 666, 92, 92), (137, 666, 92, 92), (247, 666, 92, 92),
      (357, 666, 92, 92), (476, 664, 92, 92), (586, 664, 92, 92)]),
    ("THUNDER_BALL", "magic-effects.png", dict(place="center"),
     [(29, 822, 78, 78), (134, 822, 78, 78), (241, 822, 78, 78),
      (346, 822, 78, 78), (453, 822, 78, 78), (569, 821, 78, 78)]),
    ("LIGHTNING", "magic-effects.png", dict(place="bottom"),
     [(30, 936, 96, 262), (170, 936, 76, 256), (320, 940, 76, 246),
      (485, 938, 62, 246), (640, 936, 48, 246)]),
    ("ICE_SHARD", "magic-effects.png", dict(place="center"),
     row(20, 1362, 28, 83, 4, 38)),
    ("RAINBOW", "magic-effects.png", dict(place="center"),
     [(28, 1690, 62, 62), (103, 1690, 62, 62), (180, 1693, 62, 62),
      (253, 1694, 62, 62), (327, 1693, 62, 62), (401, 1693, 62, 62),
      (473, 1690, 62, 62), (547, 1690, 62, 62), (624, 1693, 62, 62),
      (35, 1785, 62, 62), (109, 1784, 62, 62), (183, 1783, 62, 62),
      (258, 1784, 62, 62), (333, 1786, 62, 62), (413, 1783, 62, 62),
      (488, 1782, 62, 62), (559, 1780, 62, 62)]),
    ("WOLF", "effects-misc-2.png", dict(place="center"),
     [(488, 17, 67, 65), (488, 17, 67, 65), (567, 15, 67, 70),
      (567, 15, 67, 70)]),
    ("WINGS", "angels-effects.png", dict(place="center"),
     [(122, 179, 66, 129), (200, 184, 96, 119), (307, 182, 130, 124)]),
    ("ANGEL", "angels-effects.png", dict(place="bottom"),
     [(15, 15, 99, 120), (145, 15, 99, 120), (273, 15, 104, 120),
      (405, 15, 100, 120)]),
    ("FEATHER", "angels-effects.png", dict(place="center"),
     row(13, 363, 21, 7, 11, 40) + [(456, 362, 16, 9), (494, 363, 19, 7),
                                    (536, 363, 16, 7), (581, 359, 6, 15),
                                    (617, 362, 13, 9)]),
    ("CHERUB", "blessing-effect.png", dict(place="center"),
     [(8, 7, 34, 41), (158, 13, 34, 41), (303, 13, 36, 43),
      (430, 12, 36, 43), (552, 11, 36, 45), (660, 10, 38, 45)]),
    ("FIST", "rocket-punch.png", dict(place="center"),
     [(23, 101, 35, 27), (102, 100, 38, 29)]),
]


# ------------------------------------------------------------------------------
def loaded(name, sheets={}):
    """A sheet as RGB with what its background is: its color, or "black"
    for the sheet whose darkness is the see-through part."""
    if name not in sheets:
        picture = Image.open(os.path.join(SOURCES, name)).convert("RGBA")
        pixels = np.array(picture)
        # What was see-through already is background, in white
        pixels[pixels[:, :, 3] == 0] = (255, 255, 255, 255)
        background = tuple(int(c) for c in pixels[0, 0, :3])
        sheets[name] = (pixels[:, :, :3].copy(),
                        "black" if sum(background) < 30 else background)
    return sheets[name]


def cut(name, box, holes, hollow=False):
    """A frame as RGBA, its background see-through."""
    pixels, background = loaded(name)
    x, y, width, height = box
    x, y = max(x, 0), max(y, 0)
    part = pixels[y:y + height, x:x + width].astype(np.int32)
    height, width = part.shape[:2]
    frame = np.zeros((height, width, 4), np.uint8)

    if background == "black":
        # The brighter, the more solid, and as bright as it can be: laid
        # over anything it then looks as it did on black
        brightness = part.max(axis=2)
        solid = brightness > 6
        scale = 255.0 / np.maximum(brightness, 1)
        frame[:, :, :3] = np.clip(part * scale[:, :, None], 0, 255)
        frame[:, :, 3] = np.where(solid, brightness, 0)
        frame[~solid] = 0
        return frame

    # Background: its color, and connected to the edge of the frame
    like = np.abs(part - np.array(background)).sum(axis=2) < 16
    outside = np.zeros_like(like)
    todo = [(r, c) for r in range(height) for c in (0, width - 1) if like[r, c]]
    todo += [(r, c) for c in range(width) for r in (0, height - 1) if like[r, c]]
    for r, c in todo:
        outside[r, c] = True
    while todo:
        r, c = todo.pop()
        for nr, nc in ((r - 1, c), (r + 1, c), (r, c - 1), (r, c + 1)):
            if (0 <= nr < height and 0 <= nc < width and like[nr, nc]
                    and not outside[nr, nc]):
                outside[nr, nc] = True
                todo.append((nr, nc))

    frame[:, :, :3] = part
    frame[:, :, 3] = np.where(outside, 0, 255)
    if holes:
        frame[part.sum(axis=2) < 40, 3] = 0
    if hollow:
        frame[like, 3] = 0
    frame[frame[:, :, 3] == 0] = 0
    return frame


def grayed(frames):
    """Frames in grays, the lightest of them white."""
    lightest = 1.0
    grays = []
    for frame in frames:
        gray = (frame[:, :, 0] * 0.30 + frame[:, :, 1] * 0.59
                + frame[:, :, 2] * 0.11)
        grays.append(gray)
        if (frame[:, :, 3] > 0).any():
            lightest = max(lightest, np.percentile(gray[frame[:, :, 3] > 0], 97))
    out = []
    for frame, gray in zip(frames, grays):
        new = frame.copy()
        # Not darker than a middle gray: a color laid over it still shows
        value = np.clip(70 + gray / lightest * 185, 0, 255).astype(np.uint8)
        new[:, :, 0] = new[:, :, 1] = new[:, :, 2] = value
        new[new[:, :, 3] == 0] = 0
        out.append(new)
    return out


def main():
    cells = []    # (name, how, cell width, cell height, frames as RGBA)
    for name, sheet, how, boxes in SPRITES:
        frames = [cut(sheet, box, how.get("holes", False),
                      how.get("hollow", False)) for box in boxes]
        if how.get("gray"):
            frames = grayed(frames)
        width = max(frame.shape[1] for frame in frames) + 2 * PADDING
        height = max(frame.shape[0] for frame in frames) + 2 * PADDING
        placed = []
        for frame in frames:
            cell = np.zeros((height, width, 4), np.uint8)
            if how["place"] == "grid":
                x, y = PADDING, PADDING
            else:
                x = (width - frame.shape[1]) // 2
                y = (height - PADDING - frame.shape[0] if how["place"] == "bottom"
                     else (height - frame.shape[0]) // 2)
            cell[y:y + frame.shape[0], x:x + frame.shape[1]] = frame
            placed.append(cell)
        cells.append((name, how, width, height, placed))

    # One animation after the other, each on as many lines as it takes
    areas, lines, top = [], [], 0
    for name, how, width, height, placed in cells:
        per_line = max(1, min(len(placed), ATLAS_WIDTH // width))
        line_count = (len(placed) + per_line - 1) // per_line
        areas.append((name, 0, top, width, height, len(placed), per_line,
                      how["place"] == "bottom"))
        lines.append((top, per_line, placed))
        top += line_count * height

    atlas = np.zeros((top, ATLAS_WIDTH, 4), np.uint8)
    for (name, _, y, width, height, _, per_line, _), (_, _, placed) in zip(areas, lines):
        for i, cell in enumerate(placed):
            left = (i % per_line) * width
            up = y + (i // per_line) * height
            atlas[up:up + height, left:left + width] = cell
    used = max(per_line * width for _, _, _, width, _, _, per_line, _ in areas)
    atlas = atlas[:, :used]
    Image.fromarray(atlas).save(ATLAS, optimize=True)
    print("%s: %d x %d, %d animations" % (ATLAS, atlas.shape[1], atlas.shape[0],
                                          len(areas)))

    text = [
        "// Written by tools/make_effect_sheets.py: change the frames there, not",
        "// here.",
        "//",
        "// Where the frames of every picture of the skills are in",
        "// resources/effects.png: the first cell, the size of a cell, how many",
        "// frames there are and how many to a line, and whether a frame stands on",
        "// the lower edge of its cell (else it is in its middle).",
        "// Included by skill_fx.c only.",
        "",
        "static const SpriteArea SPRITE_AREAS[SKILL_SPRITE_COUNT] = {",
    ]
    for name, x, y, width, height, count, per_line, bottom in areas:
        text.append("    [SKILL_SPRITE_%s] = {%d, %d, %d, %d, %d, %d, %s}," % (
            name, x, y, width, height, count, per_line,
            "true" if bottom else "false"))
    text.append("};")
    with open(HEADER, "w") as header:
        header.write("\n".join(text) + "\n")
    print(HEADER)

    if "--review" in sys.argv:
        ground = np.zeros_like(atlas)
        ground[:, :] = (52, 60, 82, 255)
        alpha = atlas[:, :, 3:4].astype(np.float32) / 255
        ground[:, :, :3] = (atlas[:, :, :3] * alpha
                            + ground[:, :, :3] * (1 - alpha)).astype(np.uint8)
        picture = Image.fromarray(ground)
        draw = ImageDraw.Draw(picture)
        for name, x, y, width, height, count, per_line, _ in areas:
            for i in range(count):
                left, up = (i % per_line) * width, y + (i // per_line) * height
                draw.rectangle([left, up, left + width - 1, up + height - 1],
                               outline=(110, 120, 150))
            draw.text((3, y + 2), name, fill=(255, 255, 0))
        picture.save("review_effects.png")
        print("review_effects.png")


if __name__ == "__main__":
    main()
