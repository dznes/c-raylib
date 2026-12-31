#!/usr/bin/env python3
"""Draws the sprite sheet of every job into resources/jobs/.

A job's sheet is put together the way resources/assassin-walk.png is: every
frame is a body from the job's own sheet of bodies (resources/jobs/source/)
with a head from resources/male-head.png on its neck, drawn 96 x 96 pixels
and then doubled. The layout is the one job.h asks for: 5 rows, one per
direction, of 1 standing, 8 walking, 3 hurt, 8 attacking and 8 rolling
frames.

- Standing and walking: the body of that direction and step, on the ground
  and with its neck as far across as the assassin's is in the same frame.
- Hurt and attacking: the sheets of bodies have these facing the screen and
  away from it only. As on the assassin's sheet, the three directions facing
  the screen share one set of frames and the two facing away the other.
- Rolling: there are no pictures of that. It is the sitting body, turned
  around itself for the sideways directions, and tumbling head over heels for
  the two straight ones.

Run from the project directory:  python3 tools/make_job_sheets.py
Needs Pillow and numpy. With --review it also writes review_<job>.png, the
frames with the neck it found marked on every body.
"""
import os
import sys

import numpy as np
from PIL import Image

SOURCES = "resources/jobs/source"
HEADS = "resources/male-head.png"
JOBS = "resources/jobs"

FRAME = 96            # a frame as it is drawn; in the sheet it is twice that
COLUMNS, ROWS = 28, 5
GROUND = 93           # the row under the feet of a standing body

# Rows of the sheet: down, down and sideways, sideways, up and sideways, up.
# The sheets of bodies and heads face left, the job sheets right: the three
# sideways directions are mirrored.
MIRRORED = (False, True, True, True, False)

# Where a head goes: its left and top edge, from the middle of the top edge
# of the neck. Measured on assassin-walk.png, for the heads of the five
# directions as they are in the sheet of heads (before mirroring).
HEAD_OFFSET = ((-14, -17), (-15.5, -16), (-14.5, -16), (-15.5, -16), (-14, -17))
HAIR = 0              # the row of the sheet of heads that is used

# How far across the assassin's neck is in the standing and the 8 walking
# frames of each direction. Measured on assassin-walk.png.
ASSASSIN_NECK = (
    (48.0, 48.0, 48.0, 47.0, 48.0, 48.0, 48.0, 48.0, 48.0),
    (46.5, 43.5, 44.5, 45.5, 44.5, 44.5, 43.5, 43.5, 43.5),
    (45.5, 45.5, 45.5, 45.5, 45.5, 45.5, 45.5, 45.5, 45.5),
    (44.5, 44.5, 44.5, 44.5, 44.5, 44.5, 45.5, 44.5, 45.5),
    (48.0, 48.0, 48.0, 48.0, 48.0, 48.0, 48.0, 48.0, 48.0),
)
# Where the middle of the feet is in the hurt and the attacking frames: about
# where the assassin's are
ACTION_FEET = 52

# The sideways roll: how far the sitting body is turned in each frame,
# counterclockwise as the sheet faces
ROLL_TURNS = (0, 315, 260, 200, 145, 90, 35, 0)
# The roll towards the screen and away from it: how tall the body is in each
# frame. Negative is upside down, and shows the body's other side.
TUMBLE_TOWARDS = (1.0, 0.55, -0.3, -0.75, -1.0, -0.5, 0.3, 1.0)
TUMBLE_AWAY = (1.0, 0.9, 0.5, -0.4, -1.0, -0.75, 0.3, 1.0)


# ------------------------------------------------------------------------------
# Sheets of bodies
# ------------------------------------------------------------------------------
def load(path):
    """A picture as an array of RGBA, its background see-through."""
    pixels = np.array(Image.open(path).convert("RGBA"))
    background = pixels[0, 0].copy()
    if background[3] != 0:
        pixels[(pixels[:, :, :3] == background[:3]).all(axis=2)] = 0
    pixels[pixels[:, :, 3] == 0] = 0
    return pixels


def erase_rules(pixels):
    """Takes out the black lines that divide a sheet into boxes."""
    black = (pixels[:, :, 3] > 0) & (pixels[:, :, :3].sum(axis=2) == 0)
    ruled = (black.sum(axis=1) > 60)[:, None] | (black.sum(axis=0) > 60)[None, :]
    pixels[black & ruled] = 0


def find_sprites(pixels, gap=2):
    """The boxes (left, top, right, bottom) of the sprites of a sheet: the
    blobs of pixels, those closer than twice gap counting as one."""
    filled = pixels[:, :, 3] > 0
    height, width = filled.shape
    grown = filled.copy()
    for _ in range(gap):
        wider = grown.copy()
        wider[1:] |= grown[:-1]
        wider[:-1] |= grown[1:]
        wider[:, 1:] |= grown[:, :-1]
        wider[:, :-1] |= grown[:, 1:]
        wider[1:, 1:] |= grown[:-1, :-1]
        wider[:-1, :-1] |= grown[1:, 1:]
        wider[1:, :-1] |= grown[:-1, 1:]
        wider[:-1, 1:] |= grown[1:, :-1]
        grown = wider

    seen = np.zeros_like(grown)
    boxes = []
    for start_y, start_x in zip(*np.nonzero(grown)):
        if seen[start_y, start_x]:
            continue
        seen[start_y, start_x] = True
        todo = [(start_y, start_x)]
        left, top, right, bottom, count = width, height, -1, -1, 0
        while todo:
            y, x = todo.pop()
            if filled[y, x]:
                count += 1
                left, right = min(left, x), max(right, x)
                top, bottom = min(top, y), max(bottom, y)
            for ny in range(max(y - 1, 0), min(y + 2, height)):
                for nx in range(max(x - 1, 0), min(x + 2, width)):
                    if grown[ny, nx] and not seen[ny, nx]:
                        seen[ny, nx] = True
                        todo.append((ny, nx))
        if count >= 30:
            boxes.append((left, top, right + 1, bottom + 1))
    return boxes


def in_rows(boxes):
    """Boxes as rows from the top, every row from the left."""
    rows = []
    for box in sorted(boxes, key=lambda box: box[1] + box[3]):
        middle = (box[1] + box[3]) / 2
        if rows and rows[-1]["top"] <= middle <= rows[-1]["bottom"]:
            row = rows[-1]
            row["boxes"].append(box)
            row["top"] = min(row["top"], box[1])
            row["bottom"] = max(row["bottom"], box[3])
        else:
            rows.append({"boxes": [box], "top": box[1], "bottom": box[3]})
    return [sorted(row["boxes"]) for row in rows]


def cut(pixels, box):
    return pixels[box[1]:box[3], box[0]:box[2]]


def stretch(indexes, count=8):
    """count indexes spread evenly over the given ones, first and last kept."""
    last = len(indexes) - 1
    return [indexes[int(i * last / (count - 1) + 0.5)] for i in range(count)]


class Bodies:
    """The bodies of a job: lists of sprites, all facing left.
    stand, sit: one per direction. walk: 8 per direction.
    hurt, attack: [towards the screen, away from it], 3 and 8 sprites.
    necks: (sprite, the neck in it) of the sprites whose neck is given."""

    def __init__(self, stand, sit, walk, hurt, attack, necks=()):
        self.stand, self.sit, self.walk = stand, sit, walk
        self.hurt, self.attack = hurt, attack
        self.necks = necks


def job_bodies(path, hurt, attack, necks=None):
    """The bodies of a sheet laid out the way most are: a row of 5 standing
    and 5 sitting, then 5 rows of 8 walking, everything else to the right.
    hurt and attack say where those are: for each side (row, columns).
    necks gives the neck of the sprites it is not found on: for a
    (row, column), its (x, y) in the sprite."""
    pixels = load(path)
    rows = in_rows(find_sprites(pixels))
    sprites = {}

    def sprite(row, column):
        # One array per sprite, however often it is used: necks go by that
        if (row, column) not in sprites:
            sprites[(row, column)] = cut(pixels, rows[row][column])
        return sprites[(row, column)]

    return Bodies(
        stand=[sprite(0, d) for d in range(5)],
        sit=[sprite(0, 5 + d) for d in range(5)],
        walk=[[sprite(1 + d, step) for step in range(8)] for d in range(5)],
        hurt=[[sprite(row, c) for c in columns] for row, columns in hurt],
        attack=[[sprite(row, c) for c in stretch(list(columns))] for row, columns in attack],
        necks=[(sprite(*where), neck) for where, neck in (necks or {}).items()],
    )


def base_bodies(path):
    """The bare body's sheet is laid out differently, in ruled boxes: the
    standing and the sitting bodies on top, the walking ones under them with
    the ones bending down beside them, the hurt and the dead ones at the
    bottom. It has 2 hurt frames a side, and no attack: bending down to pick
    something up stands in for the blow."""
    pixels = load(path)
    erase_rules(pixels)
    boxes = sorted(find_sprites(pixels))
    part = lambda test: [cut(pixels, box) for box in boxes if test(box)]

    stand = part(lambda b: b[3] < 91 and b[0] < 272)
    low = part(lambda b: b[1] > 594)   # 2 hurt towards, 2 hurt away, 2 dead
    attack = []
    for ready, top in ((stand[1], 412), (stand[3], 500)):
        down, further = part(lambda b: b[0] > 493 and top <= b[1] < top + 88)
        attack.append([ready, ready, down, further, further, further, down, ready])
    return Bodies(
        stand=stand,
        sit=part(lambda b: b[3] < 91 and b[0] > 272),
        walk=[part(lambda b: b[0] < 493 and top <= b[1] < top + 30)
              for top in (100, 200, 300, 400, 500)],
        hurt=[[low[0], low[1], low[1]], [low[2], low[3], low[3]]],
        attack=attack,
    )


# ------------------------------------------------------------------------------
# Necks
# ------------------------------------------------------------------------------
def top_run(sprite):
    columns = np.nonzero(sprite[0, :, 3])[0]
    return columns.min(), columns.max()


class Necks:
    """Finds the neck of a body: the stump the head goes on. Where a body
    stands, walks or sits the neck is its top; the colors and widths of all
    those tops are what a neck is then looked for by on the other bodies,
    where an arm may reach higher."""

    def __init__(self, bodies):
        known = bodies.stand + bodies.sit + [s for row in bodies.walk for s in row]
        self.colors = set()
        widths = []
        for sprite in known:
            left, right = top_run(sprite)
            widths.append(right - left + 1)
            for y in (0, 1):
                for x in range(left, right + 1):
                    if sprite[y, x, 3]:
                        self.colors.add(tuple(sprite[y, x]))
        self.narrowest, self.widest = min(widths) - 2, max(widths) + 2

    def find(self, sprite):
        """The middle of the top edge of the neck: (x, y) in the sprite."""
        height, width = sprite.shape[:2]
        filled = sprite[:, :, 3] > 0
        neck_colored = np.zeros((height, width), bool)
        for color in self.colors:
            neck_colored |= (sprite == np.array(color, np.uint8)).all(axis=2)
        covered = np.vstack([np.zeros((1, width), bool), filled[:-1]])
        edge = neck_colored & ~covered

        # The highest run of neck along the top of something, as wide as a
        # neck and with body under it
        for y in range(height - 1):
            x = 0
            while x < width:
                if not edge[y, x]:
                    x += 1
                    continue
                left = x
                while x < width and edge[y, x]:
                    x += 1
                if (self.narrowest <= x - left <= self.widest
                        and filled[y + 1:y + 4, left:x].mean() > 0.9):
                    return ((left + x - 1) / 2, y)
        left, right = top_run(sprite)
        return ((left + right) / 2, 0)


# ------------------------------------------------------------------------------
# Frames
# ------------------------------------------------------------------------------
def paste(target, sprite, x, y):
    """sprite over target, its left top corner at (x, y); what sticks out is
    cut off."""
    height, width = sprite.shape[:2]
    left, top = max(x, 0), max(y, 0)
    right, bottom = min(x + width, target.shape[1]), min(y + height, target.shape[0])
    if right <= left or bottom <= top:
        return
    part = sprite[top - y:bottom - y, left - x:right - x]
    filled = part[:, :, 3] > 0
    target[top:bottom, left:right][filled] = part[filled]


def trimmed(pixels):
    rows, columns = np.nonzero(pixels[:, :, 3])
    return pixels[rows.min():rows.max() + 1, columns.min():columns.max() + 1]


def doubled(pixels):
    return pixels.repeat(2, axis=0).repeat(2, axis=1)


def feet_middle(sprite):
    """The middle of the lowest fifth of a body, from its left edge."""
    low = sprite[int(sprite.shape[0] * 0.8):, :, 3].any(axis=0)
    columns = np.nonzero(low)[0]
    return (columns.min() + columns.max() + 1) / 2


class Job:
    def __init__(self, name, bodies, heads):
        self.name, self.bodies, self.heads = name, bodies, heads
        self.necks = Necks(bodies)
        self.marks = []   # (column, row, x, y) of every neck, for the review

    def neck(self, sprite):
        for fixed, neck in self.bodies.necks:
            if fixed is sprite:
                return neck
        return self.necks.find(sprite)

    def with_head(self, frame, body, x, y, direction, mark=None):
        """Draws body with its left top corner at (x, y) and the head of
        direction on its neck. Mirrors both if the direction is mirrored."""
        neck = self.neck(body)
        head = self.heads[direction]
        if MIRRORED[direction]:
            body, head = body[:, ::-1], head[:, ::-1]
            neck = (body.shape[1] - 1 - neck[0], neck[1])
            head_x = neck[0] - HEAD_OFFSET[direction][0] - head.shape[1] + 1
        else:
            head_x = neck[0] + HEAD_OFFSET[direction][0]
        paste(frame, body, x, y)
        paste(frame, head, x + int(np.floor(head_x + 0.5)), y + int(neck[1]) + HEAD_OFFSET[direction][1])
        if mark is not None:
            self.marks.append(mark + (x + neck[0], y + neck[1]))

    def by_neck(self, body, direction, neck_at, ground, mark):
        """A frame with body standing on the row ground, its neck as far
        across as neck_at."""
        frame = np.zeros((FRAME, FRAME, 4), np.uint8)
        neck = self.neck(body)
        neck_x = body.shape[1] - 1 - neck[0] if MIRRORED[direction] else neck[0]
        x = int(np.floor(neck_at - neck_x + 0.5))
        self.with_head(frame, body, x, ground - body.shape[0], direction, mark)
        return frame

    def by_feet(self, body, direction, feet_at, mark):
        """A frame with body standing on the ground, the middle of its feet
        at feet_at. direction is that of the head; the body is mirrored."""
        frame = np.zeros((FRAME, FRAME, 4), np.uint8)
        x = int(np.floor(feet_at - feet_middle(body[:, ::-1]) + 0.5))
        self.with_head(frame, body, x, GROUND - body.shape[0], direction, mark)
        return frame

    def sitting(self, direction):
        """The sitting body and its head, apart: (body, head, where the head's
        left top corner is from the body's). Mirrored like the direction."""
        body = self.bodies.sit[direction]
        neck = self.neck(body)
        head = self.heads[direction]
        if MIRRORED[direction]:
            body, head = body[:, ::-1], head[:, ::-1]
            neck_x = body.shape[1] - 1 - neck[0]
            head_x = neck_x - HEAD_OFFSET[direction][0] - head.shape[1] + 1
        else:
            head_x = neck[0] + HEAD_OFFSET[direction][0]
        return body, head, (int(np.floor(head_x + 0.5)), int(neck[1]) + HEAD_OFFSET[direction][1])

    def roll_sideways(self, direction, turn):
        body, head, (head_x, head_y) = self.sitting(direction)
        left, top = min(head_x, 0), min(head_y, 0)
        whole = np.zeros((max(body.shape[0], head_y + head.shape[0]) - top,
                          max(body.shape[1], head_x + head.shape[1]) - left, 4), np.uint8)
        paste(whole, body, -left, -top)
        paste(whole, head, head_x - left, head_y - top)
        turned = Image.fromarray(doubled(whole)).rotate(turn, resample=Image.NEAREST, expand=True)
        return on_the_ground(trimmed(np.array(turned)))

    def roll_tumbling(self, direction, tallness):
        """Head over heels: the body gets shorter as it tips over, and comes
        up again upside down showing its other side; the head stays as big as
        it is and goes around with the neck."""
        shown = direction if tallness > 0 else 4 - direction
        body, head, (head_x, head_y) = self.sitting(shown)
        body, head = doubled(body), doubled(head)
        head_x, head_y = head_x * 2, head_y * 2

        squashed_height = max(int(round(body.shape[0] * abs(tallness))), 2)
        squashed = np.array(Image.fromarray(body).resize(
            (body.shape[1], squashed_height), Image.NEAREST))
        # The middle of the head, from the top of the body, tips with it
        head_middle = (head_y + head.shape[0] / 2) * tallness
        if tallness < 0:
            squashed, head = squashed[::-1], head[::-1]
            head_middle = squashed_height + (head_y + head.shape[0] / 2) * tallness
        head_top = int(round(head_middle - head.shape[0] / 2))

        left, top = min(head_x, 0), min(head_top, 0)
        whole = np.zeros((max(squashed_height, head_top + head.shape[0]) - top,
                          max(body.shape[1], head_x + head.shape[1]) - left, 4), np.uint8)
        # A face is in front of its body; hair seen from behind is in front
        # only while the body is upright
        head_in_front = shown == 0 or tallness == 1.0
        parts = [(squashed, -left, -top), (head, head_x - left, head_top - top)]
        for part in parts if head_in_front else reversed(parts):
            paste(whole, *part)
        return on_the_ground(trimmed(whole))

    def sheet(self):
        """The whole sheet, as big as it is in the file."""
        sheet = np.zeros((ROWS * FRAME * 2, COLUMNS * FRAME * 2, 4), np.uint8)

        def put(column, row, frame):
            if frame.shape[0] == FRAME:
                frame = doubled(frame)
            sheet[row * FRAME * 2:(row + 1) * FRAME * 2,
                  column * FRAME * 2:(column + 1) * FRAME * 2] = frame

        for row in range(ROWS):
            bodies = self.bodies
            poses = [bodies.stand[row]] + bodies.walk[row]
            for column, pose in enumerate(poses):
                # As on the assassin's sheet, a step is a pixel lower
                ground = GROUND if column == 0 else GROUND + 1
                put(column, row, self.by_neck(pose, row, ASSASSIN_NECK[row][column],
                                              ground, (column, row)))

            # Facing the screen or away from it, with the head of the
            # diagonal direction of that side
            away = row >= 3
            head_direction = 3 if away else 1
            actions = bodies.hurt[away] + bodies.attack[away]
            for i, pose in enumerate(actions):
                put(9 + i, row, self.by_feet(pose, head_direction, ACTION_FEET, (9 + i, row)))

            for i in range(8):
                if row in (0, 4):
                    tallness = (TUMBLE_TOWARDS if row == 0 else TUMBLE_AWAY)[i]
                    put(20 + i, row, self.roll_tumbling(row, tallness))
                else:
                    put(20 + i, row, self.roll_sideways(row, ROLL_TURNS[i]))
        return sheet


def on_the_ground(picture):
    """A frame of the sheet's own size with picture in the middle of its
    width, standing on the ground."""
    size = FRAME * 2
    frame = np.zeros((size, size, 4), np.uint8)
    paste(frame, picture, int(round(size / 2 - picture.shape[1] / 2)),
          GROUND * 2 - picture.shape[0])
    return frame


# ------------------------------------------------------------------------------
# The jobs
# ------------------------------------------------------------------------------
def source(name):
    return os.path.join(SOURCES, name + "-male-job.png")


# For each job: its bodies. Of the hurt and attack frames, the side facing
# the screen first: (row of the sheet of bodies, columns in that row). necks
# are the ones the search gets wrong, an arm being in front of them.
JOB_BODIES = {
    "novice": lambda: base_bodies(source("base")),
    "acolyte": lambda: job_bodies(source("acolyte"),
                                  hurt=[(0, range(12, 15)), (1, range(10, 13))],
                                  attack=[(6, range(7, 15)), (7, range(7, 15))],
                                  necks={(6, 10): (26, 16)}),
    "archer": lambda: job_bodies(source("archer"),
                                 hurt=[(0, range(10, 13)), (1, range(10, 13))],
                                 attack=[(4, range(8, 15)), (5, range(8, 14))],
                                 necks={(4, 11): (31, 11), (5, 9): (28, 8), (5, 10): (24, 18),
                                        (5, 11): (25, 10), (5, 12): (24, 7), (5, 13): (25, 4)}),
    "merchant": lambda: job_bodies(source("merchant"),
                                   hurt=[(0, range(12, 15)), (1, range(10, 13))],
                                   attack=[(2, range(8, 15)), (3, range(8, 15))]),
    "mage": lambda: job_bodies(source("mage"),
                               hurt=[(2, range(10, 13)), (3, range(8, 11))],
                               attack=[(6, range(6, 11)), (7, range(6, 11))]),
    "thief": lambda: job_bodies(source("thief"),
                                hurt=[(0, range(10, 13)), (1, range(10, 13))],
                                attack=[(6, range(6, 12)), (7, range(6, 12))],
                                necks={(7, 9): (25, 13)}),
}

def review(job, sheet):
    """The sheet with a cross on every neck found, for looking them over."""
    marked = sheet.copy()
    for column, row, x, y in job.marks:
        px, py = int(column * FRAME * 2 + x * 2), int(row * FRAME * 2 + y * 2)
        marked[py - 1:py + 1, px - 6:px + 8] = (0, 255, 0, 255)
        marked[py - 7:py + 7, px:px + 2] = (0, 255, 0, 255)
    Image.fromarray(marked).save("review_%s.png" % job.name)


def main():
    heads_sheet = load(HEADS)
    head_rows = in_rows(find_sprites(heads_sheet, gap=1))
    heads = [cut(heads_sheet, head_rows[HAIR][d]) for d in range(5)]

    for name, bodies in JOB_BODIES.items():
        job = Job(name, bodies(), heads)
        sheet = job.sheet()
        path = os.path.join(JOBS, name + ".png")
        Image.fromarray(sheet).save(path, optimize=True)
        print(path)
        if "--review" in sys.argv:
            review(job, sheet)


if __name__ == "__main__":
    main()
