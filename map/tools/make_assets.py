#!/usr/bin/env python3
"""Draws every picture of the map project's ground and objects into resources/.

- resources/tiles/tile_NNN.png: the original tiles, from tools/source_tiles/.
- resources/tiles/<biome>_*.png: ground tiles of the desert, snow and volcano
  biomes, recolored from the original tiles.
- resources/objects/*.png: plants, objects and buildings that stand on tiles.

Everything is first drawn small, in the palette of the original tiles, with a
tile 32x16 pixels: an object's picture is centered on, and its bottom edge
sits at, the front corner of the tiles it stands on. On its way to resources/
every picture is then brought closer to the pictures of the player and the
monsters (see finish): twice the size with its steps smoothed, so that its
pixels are as fine as theirs, and in their dusty, muted colors.

Run from the project directory:  python3 tools/make_assets.py
Needs ImageMagick's "convert" to read the original tiles.
"""
import os, random, struct, subprocess, zlib

SOURCE_TILES = "tools/source_tiles"
TILES = "resources/tiles"
OBJECTS = "resources/objects"


def rgb(hexa):
    hexa = hexa.lstrip("#")
    return (int(hexa[0:2], 16), int(hexa[2:4], 16), int(hexa[4:6], 16), 255)


# The palette of the original tiles, dark to light
BROWN = [rgb(c) for c in ("241527", "341c27", "602c2c", "884b2b", "be772b", "de9e41", "e8c170")]
GREEN = [rgb(c) for c in ("19332d", "25562e", "468232", "75a743", "a8ca58", "d0da91")]
BLUE = [rgb(c) for c in ("172038", "253a5e", "3c5e8b", "4f8fba", "73bed3", "a4dddb")]
RED = [rgb(c) for c in ("411d31", "752438", "a53030", "cf573c", "da863e", "e8c170")]
GREY = [rgb(c) for c in ("090a14", "10141f", "151d28", "202e37", "394a50", "577277",
                         "819796", "a8b5b2", "c7cfcc", "ebede9")]
TAN = [rgb(c) for c in ("4d2b32", "7a4841", "ad7757", "c09473", "d7b594", "e7d5b3")]
PURPLE = [rgb(c) for c in ("1e1d39", "402751", "7a367b", "a23e8c", "c65197", "df84a5")]
WHITE = rgb("ffffff")


# ------------------------------------------------------------------------------
# A picture: a grid of colors, None where it is see-through
# ------------------------------------------------------------------------------
class Picture:
    def __init__(self, width, height):
        self.width, self.height = width, height
        self.pixels = [[None] * width for _ in range(height)]

    def set(self, x, y, color):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.width and 0 <= y < self.height:
            self.pixels[y][x] = color

    def get(self, x, y):
        if 0 <= x < self.width and 0 <= y < self.height:
            return self.pixels[y][x]
        return None

    def rect(self, x, y, width, height, color):
        for yy in range(int(y), int(y + height)):
            for xx in range(int(x), int(x + width)):
                self.set(xx, yy, color)

    def ellipse(self, cx, cy, rx, ry, color, only_on=False):
        for y in range(int(cy - ry - 1), int(cy + ry + 2)):
            for x in range(int(cx - rx - 1), int(cx + rx + 2)):
                if ((x - cx) / (rx + 0.35)) ** 2 + ((y - cy) / (ry + 0.35)) ** 2 <= 1.0:
                    if not only_on or self.get(x, y) is not None:
                        self.set(x, y, color)

    def polygon(self, points, color):
        ys = [p[1] for p in points]
        for y in range(int(min(ys)), int(max(ys)) + 1):
            crossings = []
            for i in range(len(points)):
                (x1, y1), (x2, y2) = points[i], points[(i + 1) % len(points)]
                if y1 == y2:
                    if y == y1:
                        crossings += [x1, x2]
                    continue
                if min(y1, y2) <= y <= max(y1, y2):
                    crossings.append(x1 + (y - y1) * (x2 - x1) / (y2 - y1))
            if crossings:
                for x in range(int(round(min(crossings))), int(round(max(crossings))) + 1):
                    self.set(x, y, color)

    def line(self, x1, y1, x2, y2, color):
        steps = int(max(abs(x2 - x1), abs(y2 - y1))) or 1
        for i in range(steps + 1):
            self.set(x1 + (x2 - x1) * i / steps, y1 + (y2 - y1) * i / steps, color)

    def blob(self, cx, cy, rx, ry, ramp):
        """A ball lit from the top left: ramp is dark, middle, light."""
        self.ellipse(cx, cy, rx, ry, ramp[0])
        self.ellipse(cx - rx * 0.12, cy - ry * 0.18, rx * 0.82, ry * 0.78, ramp[1], True)
        if len(ramp) > 2:
            self.ellipse(cx - rx * 0.3, cy - ry * 0.4, rx * 0.45, ry * 0.4, ramp[2], True)

    def speckle(self, rng, where, color, chance):
        """Dots of color over the pixels that have the color where."""
        for y in range(self.height):
            for x in range(self.width):
                if self.pixels[y][x] == where and rng.random() < chance:
                    self.pixels[y][x] = color

    def shadow(self, cx, cy, rx, ry):
        """A dark patch on the ground, under whatever is drawn after it."""
        self.ellipse(cx, cy, rx, ry, (36, 21, 39, 110))

    def paste(self, other, left, top):
        for y in range(other.height):
            for x in range(other.width):
                if other.pixels[y][x] is not None:
                    self.set(left + x, top + y, other.pixels[y][x])

    def save(self, path):
        rows = b""
        for row in self.pixels:
            rows += b"\x00" + b"".join(bytes(p) if p else b"\x00\x00\x00\x00" for p in row)

        def chunk(kind, data):
            body = kind + data
            return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

        header = struct.pack(">IIBBBBB", self.width, self.height, 8, 6, 0, 0, 0)
        with open(path, "wb") as png:
            png.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
                      chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def load(path):
    size = subprocess.run(["identify", "-format", "%w %h", path], capture_output=True,
                          check=True).stdout.split()
    width, height = int(size[0]), int(size[1])
    raw = subprocess.run(["convert", path, "-depth", "8", "rgba:-"], capture_output=True,
                         check=True).stdout
    picture = Picture(width, height)
    for i in range(width * height):
        r, g, b, a = raw[i * 4:i * 4 + 4]
        if a > 0:
            picture.pixels[i // width][i % width] = (r, g, b, a)
    return picture


# ------------------------------------------------------------------------------
# Recolored ground tiles
# ------------------------------------------------------------------------------
def brightness(color):
    return 0.299 * color[0] + 0.587 * color[1] + 0.114 * color[2]


def family(color):
    """Which of the original ramps a color belongs to."""
    r, g, b, _ = color
    if max(r, g, b) - min(r, g, b) < 20 and b >= r:
        return "grey"
    if g > r and g >= b:
        return "green"
    if b > r:
        return "blue"
    return "brown"


def recolor(source, ramps):
    """ramps: for a family of colors, the ramp that replaces it, dark to
    light. The darkest and lightest of the picture's colors of that family go
    to the ends of the ramp. The family "all" is every color."""
    if "all" in ramps:  # one ramp for the whole picture
        family_of = lambda color: "all"
    else:
        family_of = family
    picture = Picture(source.width, source.height)
    spans = {}
    for row in source.pixels:
        for color in row:
            if color:
                low, high = spans.get(family_of(color), (255, 0))
                spans[family_of(color)] = (min(low, brightness(color)), max(high, brightness(color)))
    for y, row in enumerate(source.pixels):
        for x, color in enumerate(row):
            if not color:
                continue
            ramp = ramps.get(family_of(color))
            if ramp is None:
                picture.pixels[y][x] = color
                continue
            low, high = spans[family_of(color)]
            share = (brightness(color) - low) / (high - low) if high > low else 0.5
            new = ramp[min(int(share * len(ramp)), len(ramp) - 1)]
            picture.pixels[y][x] = (new[0], new[1], new[2], color[3])
    return picture


SAND = [TAN[1], TAN[2], TAN[3], TAN[4], TAN[5]]
SAND_SIDE = [TAN[0], TAN[1], TAN[2], TAN[3], TAN[4], TAN[5]]
DRY_GRASS = [BROWN[3], BROWN[4], BROWN[5], BROWN[6], rgb("f0dc9a")]
SNOW = [BLUE[3], BLUE[4], BLUE[5], GREY[8], GREY[9], WHITE]
FROZEN_EARTH = [GREY[2], GREY[3], GREY[4], GREY[5]]
BASALT = [GREY[0], GREY[1], GREY[2], GREY[3], GREY[4]]
ASH = [GREY[1], GREY[2], GREY[3], GREY[4], GREY[5], GREY[6]]
LAVA = [RED[0], RED[1], RED[2], RED[3], RED[4], RED[5]]
# Cracked rock: what is darkest, the cracks, glows
EMBER = [RED[4], RED[2], GREY[1], GREY[2], GREY[3], GREY[4]]
OBSIDIAN = [GREY[0], GREY[1], PURPLE[0], PURPLE[1], GREY[4]]
SANDSTONE = [TAN[0], TAN[1], TAN[2], TAN[3], TAN[4]]

# new tile: (original tile number, ramps by color family)
RECOLORED_TILES = {
    "desert_sand_0": (0, {"brown": SAND_SIDE}),
    "desert_sand_1": (4, {"brown": SAND_SIDE}),
    "desert_sand_2": (9, {"brown": SAND_SIDE}),
    "desert_rough_0": (12, {"brown": SAND_SIDE}),
    "desert_rough_1": (14, {"brown": SAND_SIDE}),
    "desert_cracked_0": (17, {"brown": SAND_SIDE}),
    "desert_cracked_1": (18, {"brown": SAND_SIDE}),
    "desert_dry_grass_0": (22, {"green": DRY_GRASS, "brown": SAND_SIDE}),
    "desert_dry_grass_1": (38, {"green": DRY_GRASS, "brown": SAND_SIDE}),
    "desert_sandstone_0": (61, {"all": SANDSTONE}),
    "desert_sandstone_1": (63, {"all": SANDSTONE}),
    "snow_0": (22, {"green": SNOW, "brown": FROZEN_EARTH}),
    "snow_1": (23, {"green": SNOW, "brown": FROZEN_EARTH}),
    "snow_2": (24, {"green": SNOW, "brown": FROZEN_EARTH}),
    "snow_3": (38, {"green": SNOW, "brown": FROZEN_EARTH}),
    "snow_deep_0": (27, {"green": SNOW, "brown": FROZEN_EARTH}),
    "snow_frozen_earth_0": (0, {"brown": ASH}),
    "snow_frozen_earth_1": (17, {"brown": ASH}),
    "volcano_basalt_0": (0, {"brown": BASALT}),
    "volcano_basalt_1": (4, {"brown": BASALT}),
    "volcano_basalt_2": (12, {"brown": BASALT}),
    "volcano_basalt_3": (14, {"brown": BASALT}),
    "volcano_ash_0": (9, {"brown": ASH}),
    "volcano_ash_1": (21, {"brown": ASH}),
    "volcano_ember_0": (17, {"brown": EMBER}),
    "volcano_ember_1": (18, {"brown": EMBER}),
    "volcano_obsidian_0": (63, {"all": OBSIDIAN}),
    "volcano_obsidian_1": (61, {"all": OBSIDIAN}),
    "volcano_lava_0": (86, {"blue": LAVA}),
    "volcano_lava_1": (87, {"blue": LAVA}),
    "volcano_lava_2": (88, {"blue": LAVA}),
    "volcano_lava_3": (96, {"blue": LAVA}),
}

# The city: pale paving, warm cobbled streets, white squares, wooden bridges
PAVING = [GREY[4], GREY[5], GREY[6], GREY[7], GREY[8]]
COBBLES = [GREY[3], TAN[0], TAN[1], TAN[2], TAN[3], TAN[4]]
MARBLE = [GREY[5], GREY[7], GREY[8], GREY[9], WHITE]
PLANKS = [BROWN[1], BROWN[2], BROWN[3], BROWN[4], BROWN[5]]
RECOLORED_TILES.update({
    "city_paving_0": (63, {"all": PAVING}),
    "city_paving_1": (61, {"all": PAVING}),
    "city_street_0": (61, {"all": COBBLES}),
    "city_street_1": (61, {"all": COBBLES[1:]}),
    "city_plaza_0": (63, {"all": MARBLE}),
    "city_plaza_1": (61, {"all": MARBLE}),
    "city_bridge_0": (61, {"all": PLANKS}),
})

# Things that lie on the original tiles, turned into objects of other biomes
RECOLORED_OBJECTS = {
    "desert_rock_0": (56, {"brown": SANDSTONE}),
    "desert_rock_1": (58, {"brown": SANDSTONE}),
    "desert_rock_2": (54, {"brown": SANDSTONE}),
    "snow_rock_0": (64, {"all": [BLUE[2], BLUE[3], GREY[6], GREY[8], GREY[9]]}),
    "snow_rock_1": (67, {"all": [BLUE[2], BLUE[3], GREY[6], GREY[8], GREY[9]]}),
    "volcano_rock_0": (56, {"brown": BASALT}),
    "volcano_rock_1": (58, {"brown": BASALT}),
    "volcano_rock_2": (59, {"brown": EMBER}),
}


def original_tile(number):
    return load("%s/tile_%03d.png" % (SOURCE_TILES, number))


# ------------------------------------------------------------------------------
# The look of the player and the monsters
# ------------------------------------------------------------------------------
# Their pictures keep to dusty mauves and maroons: nothing in them is very
# bright, very dark or very colorful
SATURATION = 0.66          # share of a color's saturation that is kept
DARKEST, LIGHTEST = 0.13, 0.93  # brightness is squeezed in between these
DUST = (136, 111, 130)     # the mauve grey every color is pulled towards
DUST_SHARE = 0.13
GRAIN = 0.035              # how much single pixels differ, for a rougher surface


def smooth_double(source):
    """Twice the size. Corners of the steps along slanted edges are filled
    in (the Scale2x rule), so that the edges get finer and not just bigger."""
    picture = Picture(source.width * 2, source.height * 2)
    for y in range(source.height):
        for x in range(source.width):
            middle = source.get(x, y)
            up, down = source.get(x, y - 1), source.get(x, y + 1)
            left, right = source.get(x - 1, y), source.get(x + 1, y)
            corners = [middle] * 4
            if left == up and left != down and up != right:
                corners[0] = up
            if up == right and up != left and right != down:
                corners[1] = right
            if down == left and down != right and left != up:
                corners[2] = left
            if right == down and right != up and down != left:
                corners[3] = down
            for i, color in enumerate(corners):
                picture.pixels[y * 2 + i // 2][x * 2 + i % 2] = color
    return picture


def dusty(color, grain=0.0):
    import colorsys
    r, g, b, a = color
    hue, saturation, value = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
    value = DARKEST + value * (LIGHTEST - DARKEST) + grain
    r, g, b = colorsys.hsv_to_rgb(hue, saturation * SATURATION, min(max(value, 0.0), 1.0))
    mixed = [channel * 255 * (1 - DUST_SHARE) + dust * DUST_SHARE
             for channel, dust in zip((r, g, b), DUST)]
    return (int(round(mixed[0])), int(round(mixed[1])), int(round(mixed[2])), a)


def finish(source, rng):
    picture = smooth_double(source)
    for y in range(picture.height):
        for x in range(picture.width):
            color = picture.pixels[y][x]
            if color is not None:
                # Shadows on the ground stay smooth
                grain = rng.uniform(-GRAIN, GRAIN) if color[3] == 255 else 0.0
                picture.pixels[y][x] = dusty(color, grain)
    return picture


# ------------------------------------------------------------------------------
# Plants
# ------------------------------------------------------------------------------
def trunk(picture, x, bottom, top, width, ramp=None):
    dark, middle, light = ramp or (BROWN[1], BROWN[2], BROWN[3])
    for y in range(top, bottom + 1):
        flare = 1 if y > bottom - 3 else 0
        picture.rect(x - width // 2 - flare, y, width + 2 * flare, 1, middle)
        picture.set(x - width // 2 - flare, y, light)
        picture.set(x + (width - 1) // 2 + flare, y, dark)
    picture.set(x - width // 2 - 2, bottom, middle)
    picture.set(x + (width - 1) // 2 + 2, bottom, dark)


def canopy(picture, rng, balls, ramp):
    """Leaves: balls of (x, y, radius), lit from the top left."""
    dark, middle, light, lightest = ramp
    for x, y, r in balls:
        picture.ellipse(x, y + 1, r, r * 0.85, dark)
    for x, y, r in balls:
        picture.ellipse(x - 1, y - 1, r * 0.8, r * 0.68, middle, True)
    for x, y, r in balls:
        picture.ellipse(x - r * 0.3, y - r * 0.38, r * 0.45, r * 0.36, light, True)
    picture.speckle(rng, middle, dark, 0.07)
    picture.speckle(rng, middle, light, 0.1)
    picture.speckle(rng, light, lightest, 0.16)
    picture.speckle(rng, dark, middle, 0.08)


def oak_tree(rng):
    picture = Picture(48, 64)
    picture.shadow(24, 56, 12, 4)
    trunk(picture, 24, 56, 34, 5)
    picture.line(22, 38, 16, 32, BROWN[2])
    picture.line(26, 37, 32, 31, BROWN[1])
    canopy(picture, rng, [(24, 22, 13), (13, 27, 9), (35, 27, 9), (18, 14, 9), (31, 14, 9),
                          (24, 9, 8)], (GREEN[1], GREEN[2], GREEN[3], GREEN[4]))
    return picture


def pine_tree(rng, snowy=False):
    picture = Picture(32, 64)
    picture.shadow(16, 56, 9, 3)
    trunk(picture, 16, 56, 46, 3)
    greens = (GREEN[0], GREEN[1], GREEN[2])
    for i, (top, bottom, half) in enumerate([(30, 50, 13), (18, 39, 11), (8, 28, 8), (1, 16, 5)]):
        for y in range(top, bottom + 1):
            reach = half * (y - top + 1) / (bottom - top + 1)
            for x in range(int(16 - reach), int(16 + reach) + 1):
                side = (x - 16) / (reach + 0.01)
                color = greens[2] if side < -0.25 else greens[1] if side < 0.45 else greens[0]
                if y > bottom - 2:
                    color = greens[0]
                if (x + y * 3) % 5 == 0 and y < bottom - 1:
                    color = greens[1] if color == greens[2] else color
                picture.set(x, y, color)
            if snowy and y - top < 0.45 * (bottom - top):
                for x in range(int(16 - reach), int(16 + reach * 0.55) + 1):
                    edge = y - top > 0.34 * (bottom - top) and (x % 3 == 0)
                    if not edge:
                        picture.set(x, y, WHITE if x < 16 else GREY[8])
        # ragged lower edge
        for x in range(16 - half, 16 + half + 1, 3):
            picture.set(x, bottom + 1, greens[0])
    if snowy:
        picture.speckle(rng, greens[1], GREY[9], 0.05)
    return picture


def bush(rng, ramp=None, berries=None):
    picture = Picture(32, 28)
    picture.shadow(16, 20, 12, 4)
    canopy(picture, rng, [(16, 13, 8), (9, 16, 6), (23, 16, 6), (16, 9, 6)],
           ramp or (GREEN[1], GREEN[2], GREEN[3], GREEN[4]))
    if berries:
        for x, y in [(10, 14), (15, 9), (20, 13), (13, 18), (22, 17), (17, 15)]:
            picture.set(x, y, berries[0])
            picture.set(x, y - 1, berries[1])
    return picture


def mushrooms(rng):
    picture = Picture(32, 30)
    picture.shadow(16, 22, 11, 4)
    for x, y, r, stem in [(11, 14, 7, 7), (22, 17, 5, 5), (17, 22, 3, 3)]:
        picture.rect(x - 1, y, 3, stem, TAN[5])
        picture.rect(x + 1, y, 1, stem, TAN[3])
        picture.ellipse(x, y - 1, r, r * 0.6, RED[1])
        picture.ellipse(x - 1, y - 2, r * 0.85, r * 0.5, RED[2], True)
        picture.ellipse(x - r * 0.35, y - 1 - r * 0.3, r * 0.35, r * 0.2, RED[3], True)
        picture.rect(x - r + 1, y + int(r * 0.45), 2 * r - 1, 1, RED[0])
        for dx, dy in [(-r * 0.5, -1), (r * 0.3, -r * 0.35), (r * 0.1, 0.5)]:
            picture.set(x + dx, y - 1 + dy, GREY[9])
    return picture


def palm_tree(rng):
    picture = Picture(48, 64)
    picture.shadow(24, 56, 10, 3)
    # A trunk that leans, in rings
    for i, y in enumerate(range(56, 19, -1)):
        x = 22 + (56 - y) * 0.12
        width = 4 if y > 30 else 3
        color = TAN[1] if (y // 3) % 2 else TAN[2]
        picture.rect(x - width / 2, y, width, 1, color)
        picture.set(x - width / 2, y, TAN[3])
        picture.set(x + width / 2 - 0.5, y, TAN[0])
    top = (26, 19)
    fronds = [(-21, 6), (-17, -6), (-8, -14), (4, -15), (15, -8), (20, 4), (-12, 12), (12, 12)]
    for i, (dx, dy) in enumerate(fronds):
        for step in range(0, 25):
            share = step / 24
            x = top[0] + dx * share
            y = top[1] + dy * share + 9 * share * share  # the tip hangs
            color = GREEN[3] if dy < 0 else GREEN[2]
            picture.set(x, y, color)
            picture.set(x, y + 1, GREEN[1])
            if step % 2 == 0 and 0.15 < share < 0.95:
                length = 3 if share < 0.7 else 2
                for k in range(1, length + 1):
                    picture.set(x + (1 if dx < 0 else -1) * 0.4 * k, y + k + 1, GREEN[2] if k < 2 else GREEN[1])
                    picture.set(x, y - k if dy > 0 else y + k + 1, GREEN[3] if dy < 0 else GREEN[2])
    picture.ellipse(25, 21, 2, 2, BROWN[2])
    picture.ellipse(28, 22, 2, 2, BROWN[3])
    return picture


def cactus(rng):
    picture = Picture(32, 46)
    picture.shadow(16, 38, 9, 3)

    def column(x, bottom, top, half):
        for y in range(top, bottom + 1):
            round_off = 1 if y < top + 2 else 0
            for xx in range(x - half + round_off, x + half + 1 - round_off):
                side = xx - x
                color = GREEN[3] if side < -half * 0.4 else GREEN[2] if side < half * 0.5 else GREEN[1]
                if side == 0:
                    color = GREEN[1] if y % 3 else GREEN[2]
                picture.set(xx, y, color)
        picture.rect(x - half + 2, top - 1, 2 * half - 3, 1, GREEN[3])

    column(16, 38, 8, 4)
    picture.rect(7, 22, 6, 4, GREEN[2])
    column(8, 24, 14, 2)
    picture.rect(20, 26, 6, 4, GREEN[1])
    column(25, 28, 17, 2)
    for x, y in [(13, 12), (19, 16), (14, 22), (18, 28), (13, 32), (8, 17), (25, 21)]:
        picture.set(x, y, GREY[9])
    picture.set(16, 6, RED[3])
    picture.set(15, 7, RED[2])
    picture.set(17, 7, RED[4])
    return picture


def dry_shrub(rng):
    picture = Picture(32, 24)
    picture.shadow(16, 17, 10, 3)
    for i in range(26):
        angle = rng.uniform(3.3, 6.1)
        length = rng.uniform(6, 12)
        import math
        x2, y2 = 16 + math.cos(angle) * length, 17 + math.sin(angle) * length * 0.9
        picture.line(16, 17, x2, y2, BROWN[3] if i % 3 else BROWN[2])
        picture.set(x2, y2, BROWN[5] if i % 2 else GREEN[3])
    return picture


def dead_tree(rng):
    import math
    picture = Picture(40, 58)
    picture.shadow(20, 50, 9, 3)
    wood = (GREY[1], GREY[3], GREY[4])
    trunk(picture, 20, 50, 26, 4, wood)

    def branch(x, y, angle, length, depth):
        x2, y2 = x + math.cos(angle) * length, y + math.sin(angle) * length
        picture.line(x, y, x2, y2, wood[1])
        if depth < 2:
            picture.line(x + 1, y, x2 + 1, y2, wood[0])
        if depth < 3:
            branch(x2, y2, angle - rng.uniform(0.35, 0.8), length * 0.7, depth + 1)
            branch(x2, y2, angle + rng.uniform(0.35, 0.8), length * 0.65, depth + 1)

    branch(19, 28, -2.1, 10, 0)
    branch(21, 27, -1.0, 10, 0)
    branch(20, 34, -2.7, 7, 1)
    return picture


def crystal(rng, ramp):
    picture = Picture(32, 42)
    picture.shadow(16, 34, 10, 3)
    dark, middle, light, lightest = ramp

    def shard(x, bottom, top, half, lean):
        tip = (x + lean, top)
        picture.polygon([(x - half, bottom), (x - half + lean * 0.5, top + half * 1.6), tip,
                         (x, bottom)], light)
        picture.polygon([(x, bottom), tip, (x + half + lean * 0.5, top + half * 1.6),
                         (x + half, bottom)], dark)
        picture.line(x, bottom, tip[0], tip[1], middle)
        picture.line(x - half + 1, bottom - 2, x - half + 1 + lean * 0.5, top + half * 1.6 + 1, lightest)

    shard(9, 34, 16, 4, -2)
    shard(23, 34, 13, 4, 2)
    shard(16, 35, 3, 5, 0)
    shard(12, 36, 24, 3, -1)
    shard(21, 36, 26, 3, 1)
    return picture


# ------------------------------------------------------------------------------
# Objects
# ------------------------------------------------------------------------------
def barrel(rng):
    picture = Picture(32, 30)
    picture.shadow(16, 23, 9, 3)
    for y in range(7, 25):
        bulge = 7 if 10 < y < 21 else 6
        for x in range(16 - bulge, 16 + bulge + 1):
            side = x - 16
            color = BROWN[4] if side < -3 else BROWN[3] if side < 3 else BROWN[2]
            if (x + 1) % 4 == 0:
                color = BROWN[2] if color != BROWN[2] else BROWN[1]
            picture.set(x, y, color)
    for y in (10, 20):
        for x in range(9, 24):
            picture.set(x, y + (1 if 11 < x < 21 else 0), GREY[5] if x < 14 else GREY[4])
    picture.ellipse(16, 7, 6, 2, BROWN[5])
    picture.ellipse(16, 7, 4, 1, BROWN[4])
    picture.ellipse(16, 25, 6, 1, BROWN[1], True)
    return picture


def crate(rng):
    picture = Picture(32, 30)
    front, left, right, back = (16, 27), (5, 21), (27, 21), (16, 15)
    lift = 11
    up = lambda p: (p[0], p[1] - lift)
    picture.shadow(16, 23, 11, 4)
    picture.polygon([left, front, up(front), up(left)], BROWN[4])
    picture.polygon([front, right, up(right), up(front)], BROWN[2])
    picture.polygon([up(left), up(front), up(right), up(back)], BROWN[5])
    for a, b in [(left, up(left)), (front, up(front)), (right, up(right))]:
        picture.line(a[0], a[1], b[0], b[1], BROWN[1])
    for a, b in [(up(left), up(front)), (up(front), up(right)), (up(right), up(back)),
                 (up(back), up(left)), (left, front), (front, right)]:
        picture.line(a[0], a[1], b[0], b[1], BROWN[1])
    picture.line(left[0] + 1, left[1] - lift + 1, front[0] - 1, front[1] - 1, BROWN[3])
    picture.line(front[0] + 1, front[1] - lift + 1, right[0] - 1, right[1] - 1, BROWN[1])
    picture.line(up(left)[0] + 3, up(left)[1], up(right)[0] - 3, up(right)[1], BROWN[4])
    return picture


def well(rng):
    picture = Picture(32, 46)
    picture.shadow(16, 38, 12, 4)
    # Stone ring
    for y in range(26, 39):
        for x in range(5, 28):
            inside = ((x - 16) / 11.5) ** 2 + ((y - 34) / 4.8) ** 2 <= 1 or \
                     (26 <= y <= 34 and 5 <= x <= 27 and ((x - 16) / 11.5) ** 2 + ((y - 28) / 4.8) ** 2 <= 1) or \
                     (28 <= y <= 34 and 5 <= x <= 27)
            if inside:
                color = GREY[7] if x < 11 else GREY[6] if x < 21 else GREY[5]
                if (y % 4 == 0) or ((x + (y // 4) * 3) % 6 == 0):
                    color = GREY[4]
                picture.set(x, y, color)
    picture.ellipse(16, 28, 11, 4.5, GREY[7])
    picture.ellipse(16, 28, 8, 3, BLUE[1])
    picture.ellipse(15, 28, 5, 1.6, BLUE[2], True)
    picture.set(13, 27, BLUE[4])
    # Posts and roof
    picture.rect(6, 12, 2, 16, BROWN[2])
    picture.rect(24, 12, 2, 16, BROWN[1])
    picture.rect(7, 16, 18, 1, BROWN[3])
    picture.rect(15, 17, 1, 8, TAN[4])
    picture.rect(14, 24, 3, 3, BROWN[3])
    picture.polygon([(2, 13), (16, 3), (29, 13), (16, 15)], RED[1])
    picture.polygon([(2, 13), (16, 3), (16, 15)], RED[2])
    picture.line(2, 13, 16, 3, RED[3])
    picture.line(2, 13, 16, 15, RED[0])
    picture.line(16, 15, 29, 13, RED[0])
    return picture


def signpost(rng):
    picture = Picture(32, 38)
    picture.shadow(16, 31, 6, 2)
    picture.rect(15, 12, 2, 20, BROWN[2])
    picture.rect(16, 12, 1, 20, BROWN[1])
    picture.rect(6, 8, 20, 9, BROWN[4])
    picture.rect(6, 16, 20, 1, BROWN[2])
    picture.rect(6, 8, 20, 1, BROWN[5])
    picture.rect(25, 8, 1, 9, BROWN[2])
    for x in range(9, 23, 2):
        picture.set(x, 11, BROWN[1])
    for x in range(9, 20, 2):
        picture.set(x, 13, BROWN[1])
    return picture


def fence(rng):
    picture = Picture(32, 26)
    picture.shadow(16, 20, 13, 3)
    # Runs along a tile, from its left corner to its right one
    for x, y in [(5, 20), (16, 20), (27, 20)]:
        picture.rect(x - 1, y - 13, 3, 14, BROWN[3])
        picture.rect(x + 1, y - 13, 1, 14, BROWN[1])
        picture.rect(x - 1, y - 14, 3, 1, BROWN[5])
    for y in (11, 16):
        picture.rect(4, y, 24, 2, BROWN[4])
        picture.rect(4, y + 1, 24, 1, BROWN[2])
    return picture


def lamp_post(rng):
    picture = Picture(32, 52)
    picture.shadow(16, 45, 5, 2)
    picture.rect(15, 14, 2, 32, GREY[3])
    picture.rect(16, 14, 1, 32, GREY[1])
    picture.rect(13, 43, 6, 3, GREY[3])
    picture.rect(13, 45, 6, 1, GREY[1])
    picture.rect(12, 5, 8, 9, BROWN[6])
    picture.rect(14, 7, 4, 5, rgb("fff4c0"))
    picture.rect(12, 5, 1, 9, GREY[3])
    picture.rect(19, 5, 1, 9, GREY[2])
    picture.rect(11, 13, 10, 1, GREY[3])
    picture.polygon([(10, 5), (16, 1), (21, 5)], GREY[2])
    picture.rect(10, 4, 12, 1, GREY[4])
    return picture


def snowman(rng):
    picture = Picture(32, 40)
    picture.shadow(16, 33, 10, 3)
    snow = (BLUE[4], GREY[9], WHITE)
    picture.blob(16, 27, 9, 7, snow)
    picture.blob(16, 16, 6, 5.5, snow)
    picture.rect(11, 20, 11, 2, RED[2])
    picture.rect(19, 21, 2, 5, RED[1])
    picture.set(14, 15, GREY[0])
    picture.set(18, 15, GREY[0])
    picture.rect(16, 17, 3, 1, RED[4])
    for y in (24, 27, 30):
        picture.set(16, y, GREY[1])
    picture.rect(12, 9, 9, 2, GREY[1])
    picture.rect(13, 4, 7, 5, GREY[2])
    picture.rect(13, 8, 7, 1, RED[2])
    picture.line(7, 23, 2, 18, BROWN[2])
    picture.line(25, 23, 30, 18, BROWN[2])
    return picture


def clay_pot(rng):
    picture = Picture(32, 30)
    picture.shadow(16, 24, 8, 3)
    picture.blob(16, 18, 8, 7, (BROWN[2], RED[3], RED[4]))
    picture.rect(12, 8, 9, 4, RED[3])
    picture.rect(11, 7, 11, 2, RED[4])
    picture.rect(13, 7, 7, 1, BROWN[1])
    picture.rect(19, 9, 2, 3, BROWN[2])
    for x in range(9, 24, 2):
        picture.set(x, 17, TAN[5])
        picture.set(x + 1, 18, BROWN[1])
    return picture


def brazier(rng):
    picture = Picture(32, 40)
    picture.shadow(16, 34, 8, 3)
    picture.rect(15, 22, 2, 12, GREY[3])
    picture.polygon([(11, 35), (16, 31), (21, 35)], GREY[3])
    picture.rect(11, 34, 11, 1, GREY[1])
    picture.polygon([(8, 16), (24, 16), (20, 23), (12, 23)], GREY[4])
    picture.polygon([(16, 16), (24, 16), (20, 23), (16, 23)], GREY[2])
    picture.rect(8, 15, 17, 2, GREY[5])
    picture.rect(10, 15, 13, 1, RED[1])
    for x, top, color in [(12, 9, RED[2]), (16, 3, RED[2]), (20, 8, RED[2]), (14, 7, RED[3]),
                          (18, 6, RED[3]), (16, 7, RED[4]), (15, 10, RED[5]), (17, 11, RED[5])]:
        picture.polygon([(x - 2, 15), (x, top), (x + 2, 15)], color)
    picture.rect(15, 13, 3, 2, rgb("fff4c0"))
    return picture


def pillar(rng, ramp, broken=True):
    picture = Picture(32, 52)
    dark, middle, light, lightest = ramp
    picture.shadow(16, 45, 10, 3)
    picture.polygon([(6, 42), (16, 47), (26, 42), (16, 38)], middle)
    picture.polygon([(6, 42), (16, 47), (16, 49), (6, 44)], light)
    picture.polygon([(16, 47), (26, 42), (26, 44), (16, 49)], dark)
    top = 12 if broken else 6
    for y in range(top, 44):
        for x in range(10, 23):
            side = x - 16
            color = light if side < -3 else middle if side < 3 else dark
            if x % 3 == 1:
                color = middle if color == light else dark
            if broken and y < top + 6 and (x * 7 + y * 3) % 11 < (top + 6 - y):
                continue
            picture.set(x, y, color)
    if not broken:
        picture.rect(8, 4, 17, 3, lightest)
        picture.rect(8, 6, 17, 1, middle)
    for x, y in [(12, 20), (13, 21), (13, 22), (19, 30), (18, 31), (11, 35)]:
        picture.set(x, y, dark)
    return picture


def tent(rng):
    picture = Picture(40, 40)
    picture.shadow(20, 32, 16, 5)
    picture.polygon([(3, 30), (20, 4), (20, 37)], TAN[4])
    picture.polygon([(20, 4), (37, 30), (20, 37)], TAN[2])
    for i in range(1, 5):
        picture.line(20, 4, 3 + i * 3.4, 30 + i * 1.4, TAN[3])
    picture.polygon([(20, 14), (27, 34), (20, 37)], BROWN[0])
    picture.polygon([(20, 14), (24, 34.5), (20, 36)], BROWN[1])
    picture.line(20, 4, 20, 1, BROWN[2])
    picture.polygon([(20, 1), (26, 3), (20, 5)], RED[2])
    for i in range(0, 17, 4):
        picture.set(3 + i, 30 + i * 0.42, RED[2])
        picture.set(37 - i, 30 + i * 0.42, RED[1])
    return picture


# ------------------------------------------------------------------------------
# Buildings: boxes drawn on tiles x tiles tiles, seen from the front corner
# ------------------------------------------------------------------------------
class Box:
    """The walls of a building. Points on a wall are given by how far along
    it they are, 0..1 from its outer corner to the front corner (left wall)
    or from the front corner to the outer one (right wall), and how high."""

    def __init__(self, picture, tiles, wall_height, margin=3):
        self.picture = picture
        half = 16 * tiles - margin
        self.half = half
        middle = picture.width // 2
        bottom = picture.height - 1 - margin // 2
        self.front = (middle, bottom)
        self.left = (middle - half, bottom - half / 2)
        self.right = (middle + half, bottom - half / 2)
        self.back = (middle, bottom - half)
        self.height = wall_height

    def on_left(self, along, up):
        x = self.left[0] + (self.front[0] - self.left[0]) * along
        y = self.left[1] + (self.front[1] - self.left[1]) * along
        return (x, y - up)

    def on_right(self, along, up):
        x = self.front[0] + (self.right[0] - self.front[0]) * along
        y = self.front[1] + (self.right[1] - self.front[1]) * along
        return (x, y - up)

    def on_top(self, along_left, along_right, up=0):
        """A point of the flat top: (0, 0) is the left corner, (1, 0) the
        front one, (0, 1) the back one."""
        x = self.left[0] + (self.front[0] - self.left[0]) * along_left + \
            (self.back[0] - self.left[0]) * along_right
        y = self.left[1] + (self.front[1] - self.left[1]) * along_left + \
            (self.back[1] - self.left[1]) * along_right
        return (x, y - self.height - up)

    def patch(self, wall, along1, up1, along2, up2, color):
        on = self.on_left if wall == "left" else self.on_right
        self.picture.polygon([on(along1, up1), on(along2, up1), on(along2, up2), on(along1, up2)],
                             color)

    def walls(self, left_color, right_color):
        self.patch("left", 0, 0, 1, self.height, left_color)
        self.patch("right", 0, 0, 1, self.height, right_color)

    def courses(self, wall, color, every, bricks=0):
        """Lines along a wall: planks, or courses of bricks."""
        on = self.on_left if wall == "left" else self.on_right
        row = 0
        up = every
        while up < self.height:
            a, b = on(0, up), on(1, up)
            self.picture.line(a[0], a[1], b[0], b[1], color)
            if bricks:
                for i in range(bricks):
                    along = (i + (0.5 if row % 2 else 0.0)) / bricks
                    if 0.02 < along < 0.98:
                        p, q = on(along, up), on(along, up - every + 1)
                        self.picture.line(p[0], p[1], q[0], q[1], color)
            up += every
            row += 1

    def edges(self, color):
        for a, b in [(self.left, (self.left[0], self.left[1] - self.height)),
                     (self.front, (self.front[0], self.front[1] - self.height)),
                     (self.right, (self.right[0], self.right[1] - self.height))]:
            self.picture.line(a[0], a[1], b[0], b[1], color)

    def gable_roof(self, rise, colors, overhang=3, tiles_color=None):
        """A ridge running from the left wall to the back right one."""
        dark, middle, light, edge = colors
        h = self.height
        left, front, right, back = [(p[0], p[1] - h) for p in
                                    (self.left, self.front, self.right, self.back)]
        ridge1 = ((left[0] + front[0]) / 2, (left[1] + front[1]) / 2 - rise)
        ridge2 = ((back[0] + right[0]) / 2, (back[1] + right[1]) / 2 - rise)
        # The gable end of the left wall, under the roof
        self.picture.polygon([left, front, ridge1], self.gable_color)
        # Far slope, then the near one, hanging over the walls
        self.picture.polygon([(left[0] - overhang, left[1] + 1), ridge1, ridge2,
                              (back[0] - overhang, back[1] + 1)], dark)
        low1 = (front[0] + overhang * 0.6, front[1] + overhang)
        low2 = (right[0] + overhang * 0.6, right[1] + overhang)
        self.picture.polygon([low1, low2, ridge2, ridge1], middle)
        if tiles_color:
            for i in range(1, 6):
                share = i / 6
                a = (ridge1[0] + (low1[0] - ridge1[0]) * share, ridge1[1] + (low1[1] - ridge1[1]) * share)
                b = (ridge2[0] + (low2[0] - ridge2[0]) * share, ridge2[1] + (low2[1] - ridge2[1]) * share)
                self.picture.line(a[0], a[1], b[0], b[1], tiles_color)
        self.picture.line(ridge1[0], ridge1[1], ridge2[0], ridge2[1], light)
        self.picture.line(low1[0], low1[1], low2[0], low2[1], edge)
        self.picture.line(ridge1[0], ridge1[1], low1[0], low1[1], light)
        self.picture.line(left[0] - overhang, left[1] + 1, ridge1[0], ridge1[1], edge)
        return ridge1, ridge2

    def flat_roof(self, color, rim_light, rim_dark, rim=3):
        h = self.height
        left, front, right, back = [(p[0], p[1] - h) for p in
                                    (self.left, self.front, self.right, self.back)]
        self.picture.polygon([left, front, right, back], color)
        self.patch("left", 0, h - rim, 1, h, rim_light)
        self.patch("right", 0, h - rim, 1, h, rim_dark)
        for a, b in [(left, front), (front, right), (right, back), (back, left)]:
            self.picture.line(a[0], a[1], b[0], b[1], rim_light)


def cottage(rng, snowy=False):
    picture = Picture(64, 84)
    picture.shadow(32, 64, 30, 15)
    box = Box(picture, 2, 22)
    if snowy:
        box.walls(BROWN[3], BROWN[2])
        box.courses("left", BROWN[2], 4)
        box.courses("right", BROWN[1], 4)
        box.gable_color = BROWN[3]
    else:
        box.walls(TAN[5], TAN[3])
        box.gable_color = TAN[5]
        # Timber frame
        for along in (0.02, 0.5, 0.98):
            box.patch("left", along - 0.02, 0, along + 0.02, 22, BROWN[2])
            box.patch("right", along - 0.02, 0, along + 0.02, 22, BROWN[1])
        box.patch("left", 0, 10, 1, 11.5, BROWN[2])
        box.patch("right", 0, 10, 1, 11.5, BROWN[1])
    # Stone footing
    box.patch("left", 0, 0, 1, 3, GREY[6])
    box.patch("right", 0, 0, 1, 3, GREY[4])
    # Door in the right wall, window in the left
    box.patch("right", 0.36, 0, 0.64, 15, BROWN[1])
    box.patch("right", 0.4, 0, 0.6, 13, BROWN[3])
    picture.set(*box.on_right(0.56, 6), BROWN[6])
    box.patch("left", 0.2, 9, 0.44, 17, BROWN[1])
    box.patch("left", 0.23, 10, 0.41, 16, BLUE[1] if not snowy else BROWN[6])
    box.patch("left", 0.23, 13, 0.41, 13.2, BROWN[1])
    box.patch("left", 0.62, 9, 0.86, 17, BROWN[1])
    box.patch("left", 0.65, 10, 0.83, 16, BLUE[1] if not snowy else BROWN[6])
    box.patch("left", 0.65, 13, 0.83, 13.2, BROWN[1])
    box.edges(BROWN[1])
    if snowy:
        ridge1, ridge2 = box.gable_roof(16, (BLUE[4], GREY[9], WHITE, BLUE[4]), 4, GREY[8])
    else:
        ridge1, ridge2 = box.gable_roof(16, (RED[0], RED[2], RED[3], RED[0]), 4, RED[1])
    # Chimney on the near slope
    cx, cy = (ridge1[0] + ridge2[0]) / 2 + 9, (ridge1[1] + ridge2[1]) / 2 + 2
    picture.rect(cx, cy - 9, 3, 12, GREY[6])
    picture.rect(cx + 3, cy - 9, 2, 13, GREY[4])
    picture.rect(cx - 1, cy - 10, 7, 2, WHITE if snowy else GREY[7])
    return picture


def desert_house(rng):
    picture = Picture(64, 84)
    picture.shadow(32, 64, 30, 15)
    box = Box(picture, 2, 26)
    box.walls(TAN[4], TAN[2])
    box.courses("left", TAN[3], 5, 5)
    box.courses("right", TAN[1], 5, 5)
    # Arched door and narrow windows
    box.patch("right", 0.36, 0, 0.64, 14, BROWN[0])
    a, b = box.on_right(0.36, 14), box.on_right(0.64, 14)
    picture.ellipse((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 4, 3.5, BROWN[0])
    box.patch("right", 0.41, 0, 0.6, 12, BROWN[1])
    for along in (0.22, 0.5, 0.78):
        box.patch("left", along - 0.06, 9, along + 0.06, 18, BROWN[0])
        box.patch("left", along - 0.03, 10, along + 0.03, 17, BLUE[0])
    # A band of color under the roof
    box.patch("left", 0, 20.5, 1, 22.5, BLUE[3])
    box.patch("right", 0, 20.5, 1, 22.5, BLUE[2])
    box.edges(TAN[1])
    box.flat_roof(TAN[5], TAN[5], TAN[3])
    # Dome
    cx, cy = box.on_top(0.5, 0.5)
    picture.ellipse(cx, cy, 13, 6, TAN[2])
    for y in range(int(cy - 14), int(cy + 1)):
        share = (cy - y) / 14
        reach = 12 * max(0.0, 1 - share ** 2) ** 0.5
        for x in range(int(cx - reach), int(cx + reach) + 1):
            side = (x - cx) / (reach + 0.01)
            picture.set(x, y, BLUE[4] if side < -0.35 else BLUE[3] if side < 0.4 else BLUE[2])
    picture.rect(cx, cy - 18, 1, 5, BROWN[5])
    picture.set(cx, cy - 19, BROWN[6])
    return picture


def forge(rng):
    picture = Picture(64, 88)
    picture.shadow(32, 68, 30, 15)
    box = Box(picture, 2, 32)
    box.walls(GREY[4], GREY[2])
    box.courses("left", GREY[3], 5, 5)
    box.courses("right", GREY[1], 5, 5)
    # A glowing mouth and slits
    box.patch("right", 0.3, 0, 0.7, 17, GREY[0])
    box.patch("right", 0.36, 0, 0.64, 14, RED[2])
    box.patch("right", 0.42, 0, 0.58, 10, RED[4])
    box.patch("right", 0.46, 0, 0.54, 5, RED[5])
    for along in (0.25, 0.55, 0.8):
        box.patch("left", along - 0.04, 12, along + 0.04, 22, GREY[0])
        box.patch("left", along - 0.02, 13, along + 0.02, 21, RED[3])
    # Glowing cracks
    for (a1, u1), (a2, u2) in [((0.05, 4), (0.16, 9)), ((0.16, 9), (0.12, 14)), ((0.85, 26), (0.95, 20))]:
        p, q = box.on_left(a1, u1), box.on_left(a2, u2)
        picture.line(p[0], p[1], q[0], q[1], RED[2])
    box.edges(GREY[1])
    box.flat_roof(GREY[3], GREY[5], GREY[3], 4)
    # Battlements
    for i in range(4):
        along = 0.04 + i * 0.25
        box.patch("left", along, 32, along + 0.15, 37, GREY[5])
        box.patch("right", along, 32, along + 0.15, 37, GREY[3])
    # Chimney with fire
    cx, cy = box.on_top(0.45, 0.55)
    picture.rect(cx - 4, cy - 12, 5, 14, GREY[4])
    picture.rect(cx + 1, cy - 12, 4, 15, GREY[2])
    picture.rect(cx - 4, cy - 13, 9, 2, GREY[5])
    for x, top, color in [(cx - 2, cy - 19, RED[2]), (cx + 1, cy - 22, RED[2]), (cx + 3, cy - 18, RED[3]),
                          (cx, cy - 18, RED[4])]:
        picture.polygon([(x - 2, cy - 13), (x, top), (x + 2, cy - 13)], color)
    return picture


def market_stall(rng, cloth=None):
    stripes = cloth or (RED[2], GREY[9], RED[1], GREY[8], RED[3])
    picture = Picture(40, 44)
    picture.shadow(20, 36, 16, 5)
    for x, y in [(5, 33), (20, 40), (35, 33), (20, 27)]:
        picture.rect(x - 1, y - 24, 2, 25, BROWN[2])
    picture.polygon([(5, 30), (20, 37), (20, 31), (5, 24)], BROWN[4])
    picture.polygon([(20, 37), (35, 30), (35, 24), (20, 31)], BROWN[2])
    picture.polygon([(5, 24), (20, 31), (35, 24), (20, 18)], BROWN[5])
    for x, y, color in [(13, 24, RED[2]), (17, 26, BROWN[6]), (22, 26, GREEN[3]), (26, 24, RED[4]),
                        (20, 22, PURPLE[3])]:
        picture.ellipse(x, y, 1.5, 1.2, color)
    for i in range(6):
        color = stripes[0] if i % 2 == 0 else stripes[1]
        x1, x2 = 2 + i * 3, 2 + (i + 1) * 3
        picture.polygon([(x1, 9 + i * 1.5), (x2, 10.5 + i * 1.5), (x2, 16.5 + i * 1.5),
                         (x1, 15 + i * 1.5)], color)
        color = stripes[2] if i % 2 == 0 else stripes[3]
        x1, x2 = 20 + i * 3, 20 + (i + 1) * 3
        picture.polygon([(x1, 18 - i * 1.5), (x2, 16.5 - i * 1.5), (x2, 22.5 - i * 1.5),
                         (x1, 24 - i * 1.5)], color)
    picture.polygon([(2, 9), (20, 18), (38, 9), (20, 2)], stripes[4])
    picture.line(2, 9, 20, 18, GREY[9])
    picture.line(20, 18, 38, 9, GREY[8])
    return picture


# ------------------------------------------------------------------------------
# The city: what stands in its squares and yards. Its buildings, walls and
# towers are made from the Kenney kit, by tools/render_kit.c.
# ------------------------------------------------------------------------------
def fountain(rng):
    picture = Picture(64, 66)
    picture.shadow(32, 48, 29, 14)
    for y, color in ((50, GREY[5]), (46, GREY[7])):
        picture.ellipse(32, y, 27, 13, color)
    picture.ellipse(32, 45, 23, 10.5, BLUE[2])
    picture.ellipse(30, 44, 17, 7, BLUE[3], True)
    for x, y in [(18, 44), (27, 49), (41, 41), (45, 47), (24, 40)]:
        picture.rect(x, y, 3, 1, BLUE[5])
    picture.rect(29, 22, 6, 24, GREY[7])
    picture.rect(33, 22, 2, 24, GREY[5])
    picture.ellipse(32, 23, 11, 4, GREY[5])
    picture.ellipse(32, 21, 11, 4, GREY[8])
    picture.ellipse(32, 21, 8, 2.5, BLUE[3])
    picture.rect(31, 9, 2, 12, GREY[7])
    picture.ellipse(32, 9, 3, 2, GREY[8])
    for dx in (-1, 1):
        for step in range(10):
            picture.set(32 + dx * (2 + step * 0.9), 10 + step * step * 0.11, BLUE[5])
        for step in range(13):
            picture.set(32 + dx * (9 + step * 0.8), 22 + step * step * 0.13, BLUE[4])
    return picture


def statue(rng):
    picture = Picture(32, 54)
    picture.shadow(16, 46, 10, 4)
    picture.polygon([(6, 43), (16, 48), (26, 43), (16, 38)], GREY[7])
    picture.polygon([(6, 43), (16, 48), (16, 51), (6, 46)], GREY[6])
    picture.polygon([(16, 48), (26, 43), (26, 46), (16, 51)], GREY[4])
    picture.rect(11, 30, 11, 12, GREY[6])
    picture.rect(17, 30, 5, 12, GREY[4])
    picture.rect(10, 29, 13, 2, GREY[7])
    # A figure with a raised sword
    bronze = (BROWN[3], BROWN[5], BROWN[6])
    picture.rect(13, 16, 7, 13, bronze[1])
    picture.rect(18, 16, 2, 13, bronze[0])
    picture.ellipse(16, 12, 3, 3, bronze[1])
    picture.set(15, 11, bronze[2])
    picture.rect(13, 23, 3, 6, bronze[1])
    picture.rect(17, 23, 3, 6, bronze[0])
    picture.line(20, 17, 24, 11, bronze[1])
    picture.line(24, 11, 24, 1, bronze[2])
    picture.rect(22, 11, 5, 1, bronze[0])
    picture.polygon([(12, 17), (8, 27), (13, 28)], RED[1])
    return picture


def bench(rng):
    picture = Picture(32, 22)
    picture.shadow(16, 16, 12, 3)
    picture.polygon([(4, 12), (20, 18), (27, 14), (11, 8)], BROWN[4])
    picture.polygon([(4, 12), (20, 18), (20, 20), (4, 14)], BROWN[2])
    picture.polygon([(11, 2), (27, 8), (27, 14), (11, 8)], BROWN[3])
    picture.line(11, 5, 27, 11, BROWN[1])
    for x, y in [(5, 14), (19, 19), (26, 15)]:
        picture.rect(x, y, 2, 3, BROWN[1])
    return picture


def flowerbed(rng):
    picture = Picture(32, 24)
    picture.polygon([(2, 15), (16, 22), (30, 15), (16, 8)], GREY[6])
    picture.polygon([(2, 15), (16, 22), (16, 24), (2, 17)], GREY[7])
    picture.polygon([(16, 22), (30, 15), (30, 17), (16, 24)], GREY[4])
    picture.polygon([(5, 15), (16, 20), (27, 15), (16, 10)], GREEN[1])
    for i in range(34):
        x, y = rng.uniform(7, 25), rng.uniform(9, 19)
        if abs(x - 16) / 11 + abs(y - 14.5) / 5.5 < 1:
            picture.set(x, y, GREEN[3] if i % 2 else GREEN[2])
            if i % 3 == 0:
                picture.set(x, y - 1, (RED[3], PURPLE[4], BROWN[6], GREY[9])[i % 4])
    return picture


def cypress(rng):
    picture = Picture(32, 66)
    picture.shadow(16, 58, 8, 3)
    trunk(picture, 16, 58, 52, 3)
    for y in range(4, 54):
        share = (y - 4) / 50
        reach = 1 + 6.5 * (share ** 0.6) * (1.0 if share < 0.85 else (1 - share) / 0.15 * 0.5 + 0.5)
        for x in range(int(16 - reach), int(16 + reach) + 1):
            side = (x - 16) / (reach + 0.01)
            color = GREEN[2] if side < -0.3 else GREEN[1] if side < 0.4 else GREEN[0]
            if (x * 3 + y * 5) % 7 == 0:
                color = GREEN[1] if color == GREEN[2] else GREEN[0]
            picture.set(x, y, color)
    return picture


def hay_cart(rng):
    picture = Picture(32, 30)
    picture.shadow(16, 24, 12, 4)
    picture.polygon([(4, 18), (18, 24), (28, 19), (14, 13)], BROWN[3])
    picture.polygon([(4, 18), (18, 24), (18, 20), (4, 14)], BROWN[4])
    picture.polygon([(18, 24), (28, 19), (28, 15), (18, 20)], BROWN[2])
    picture.blob(16, 12, 10, 6, (BROWN[4], BROWN[5], BROWN[6]))
    picture.speckle(rng, BROWN[5], BROWN[6], 0.2)
    for x, y in [(8, 23), (23, 24)]:
        picture.ellipse(x, y, 3, 3, BROWN[1])
        picture.ellipse(x, y, 1, 1, BROWN[3])
    picture.line(28, 18, 31, 21, BROWN[2])
    return picture


# ------------------------------------------------------------------------------
def main():
    rng = random.Random(7)
    os.makedirs(TILES, exist_ok=True)
    os.makedirs(OBJECTS, exist_ok=True)

    grain = random.Random(11)
    originals = sorted(name for name in os.listdir(SOURCE_TILES) if name.endswith(".png"))
    for name in originals:
        finish(load("%s/%s" % (SOURCE_TILES, name)), grain).save("%s/%s" % (TILES, name))
    for name, (number, ramps) in RECOLORED_TILES.items():
        finish(recolor(original_tile(number), ramps), grain).save("%s/%s.png" % (TILES, name))
    for name, (number, ramps) in RECOLORED_OBJECTS.items():
        finish(recolor(original_tile(number), ramps), grain).save("%s/%s.png" % (OBJECTS, name))

    ice = (BLUE[2], BLUE[3], BLUE[4], BLUE[5])
    fire = (RED[0], RED[2], RED[3], RED[5])
    drawn = {
        "forest_oak": oak_tree(rng),
        "forest_pine": pine_tree(rng),
        "forest_bush": bush(rng),
        "forest_berry_bush": bush(rng, berries=(RED[2], RED[3])),
        "forest_mushrooms": mushrooms(rng),
        "forest_cottage": cottage(rng),
        "forest_well": well(rng),
        "forest_fence": fence(rng),
        "forest_signpost": signpost(rng),
        "forest_barrel": barrel(rng),
        "forest_crate": crate(rng),
        "desert_palm": palm_tree(rng),
        "desert_cactus": cactus(rng),
        "desert_shrub": dry_shrub(rng),
        "desert_house": desert_house(rng),
        "desert_tent": tent(rng),
        "desert_stall": market_stall(rng),
        "desert_pot": clay_pot(rng),
        "desert_pillar": pillar(rng, (TAN[1], TAN[3], TAN[4], TAN[5])),
        "snow_pine": pine_tree(rng, snowy=True),
        "snow_bush": bush(rng, (BLUE[3], BLUE[5], GREY[9], WHITE)),
        "snow_crystal": crystal(rng, ice),
        "snow_cabin": cottage(rng, snowy=True),
        "snow_snowman": snowman(rng),
        "snow_lamp": lamp_post(rng),
        "volcano_dead_tree": dead_tree(rng),
        "volcano_crystal": crystal(rng, fire),
        "volcano_forge": forge(rng),
        "volcano_brazier": brazier(rng),
        "volcano_pillar": pillar(rng, (GREY[1], GREY[3], GREY[4], GREY[5])),
    }
    # The city's, with random numbers of their own: adding to them leaves the
    # pictures above as they are
    rng = random.Random(23)
    drawn.update({
        "city_fountain": fountain(rng),
        "city_statue": statue(rng),
        "city_bench": bench(rng),
        "city_flowerbed": flowerbed(rng),
        "city_cypress": cypress(rng),
        "city_lamp": lamp_post(rng),
        "city_hay_cart": hay_cart(rng),
    })
    for name, picture in drawn.items():
        finish(picture, grain).save("%s/%s.png" % (OBJECTS, name))
    print("%d tiles and %d objects drawn" % (len(originals) + len(RECOLORED_TILES),
                                             len(RECOLORED_OBJECTS) + len(drawn)))


if __name__ == "__main__":
    main()
