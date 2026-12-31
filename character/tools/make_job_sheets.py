#!/usr/bin/env python3
"""Draws the sprite sheet of every job into resources/jobs/.

A job's sheet is put together the way resources/assassin-walk.png is: every
frame is a body from the job's own sheet of bodies (resources/jobs/source/)
with a head from resources/male-head.png on its neck, drawn 96 x 96 pixels
and then doubled. The layout is the one job.h asks for. The upper 5 rows,
one per direction, are those of the player's own sheet: 1 standing, 8
walking, 3 hurt, 8 swinging and 8 rolling frames. The lower 5 rows, the same
directions again, have the other attacks: 8 thrusting, 8 shooting and 8
casting frames.

- Standing and walking: the body of that direction and step, on the ground
  and with its neck as far across as the assassin's is in the same frame.
- Hurt and attacking: the sheets of bodies have these facing the screen and
  away from it only. As on the assassin's sheet, the three directions facing
  the screen share one set of frames and the two facing away the other.
  A sheet of bodies has several attacks. Four are used, one for each way a
  weapon is used: the swing for a sword or an axe, the thrust for a dagger
  or a katar, the shot for a bow and the cast for a staff. Each is spread
  over 8 frames so that the blow lands, or the arrow or the sphere leaves,
  on the fifth, where player.c has it. A job whose sheet has no picture of
  one of them uses the nearest it has.
- Rolling: there are no pictures of that. It is the sitting body, turned
  around itself for the sideways directions, and tumbling head over heels for
  the two straight ones.

It also writes job_holds.h, where the hand that holds the weapon is in every
hurt and attacking frame: weapon.c draws the weapon there.

Run from the project directory:  python3 tools/make_job_sheets.py
Needs Pillow and numpy. With --review it also writes review_<job>.png, the
hurt and attacking frames with a green cross on the neck it found on every
body and a red line from the hand along the weapon.
"""
import os
import sys

import numpy as np
from PIL import Image

SOURCES = "resources/jobs/source"
HEADS = "resources/male-head.png"
JOBS = "resources/jobs"
HOLDS = "job_holds.h"

FRAME = 96            # a frame as it is drawn; in the sheet it is twice that
COLUMNS, ROWS = 28, 5   # of one band of the sheet; there are two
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

# The columns of the sheet. The attacks: (name, band, first column); the
# upper band is the rows of the player's own sheet, the lower one has the
# attacks that sheet doesn't have.
HURT_COLUMN, ROLL_COLUMN = 9, 20
ATTACKS = (("swing", 0, 12), ("thrust", 1, 0), ("shoot", 1, 8), ("cast", 1, 16))

# Some sheets of bodies have outlines of pure black, harsher than the dark
# outlines of the others: they are drawn in this instead
OUTLINE = (59, 35, 49)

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


def soften_outlines(pixels):
    """Pure black becomes the dark of the other outlines."""
    black = (pixels[:, :, 3] > 0) & (pixels[:, :, :3].sum(axis=2) == 0)
    pixels[black, :3] = OUTLINE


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


class Bodies:
    """The bodies of a job: lists of sprites, all facing left.
    stand, sit: one per direction. walk: 8 per direction.
    hurt: [towards the screen, away from it], 3 sprites each.
    attacks: for each name in ATTACKS, the same two sides, 8 sprites each.
    necks: (sprite, the neck in it) of the sprites whose neck is given.
    hands: (sprite, (x, y, angle)) of the hurt and attacking sprites: where
    the hand that holds the weapon is in the sprite and which way the weapon
    points, in degrees clockwise from "to the right".
    attack_hands: for the name of an attack, hands that count in that attack
    only: a sprite that two attacks share is held differently in each.
    heads: for a direction, how far the head of the standing and walking
    bodies goes from the top of the body, where it is put otherwise:
    (forward, down) in pixels of the sprite. The top of a body is not
    always where its head sits: a collar stands higher than the neck, and
    seen from the side a neck may lean ahead of the shoulders. For
    "actions", how far down the head of the hurt and attacking bodies
    goes: (facing the screen, facing away)."""

    def __init__(self, stand, sit, walk, hurt, attacks, necks=(), hands=(),
                 attack_hands=None, heads=None):
        self.stand, self.sit, self.walk = stand, sit, walk
        self.hurt, self.attacks = hurt, attacks
        self.necks, self.hands = necks, hands
        self.attack_hands = attack_hands or {}
        self.heads = heads or {}


def job_bodies(path, hurt, swing, thrust, shoot, cast, necks=None, hands=None,
               attack_hands=None, heads=None):
    """The bodies of a sheet laid out the way most are: a row of 5 standing
    and 5 sitting, then 5 rows of 8 walking, everything else to the right.
    hurt and the four attacks say where those are: for each side, (row, the
    column of each frame). A column can be there more than once: that pose is
    held. A frame from another row is given as (row, column).
    necks gives the neck of the sprites it is not found on: for a
    (row, column), its (x, y) in the sprite. hands gives the hand of the
    hurt and attacking sprites the same way, as (x, y, angle); attack_hands
    does for one attack only, by its name. heads moves the head of the
    standing and walking bodies of a direction: see Bodies."""
    pixels = load(path)
    soften_outlines(pixels)
    rows = in_rows(find_sprites(pixels))
    sprites = {}

    def sprite(row, column):
        # One array per sprite, however often it is used: necks go by that
        if (row, column) not in sprites:
            sprites[(row, column)] = cut(pixels, rows[row][column])
        return sprites[(row, column)]

    def sides(where):
        # A frame from another row is given as (row, column)
        return [[sprite(*c) if isinstance(c, tuple) else sprite(row, c)
                 for c in columns] for row, columns in where]

    def given(points):
        return [(sprite(*where), point) for where, point in (points or {}).items()]

    return Bodies(
        stand=[sprite(0, d) for d in range(5)],
        sit=[sprite(0, 5 + d) for d in range(5)],
        walk=[[sprite(1 + d, step) for step in range(8)] for d in range(5)],
        hurt=sides(hurt),
        attacks={"swing": sides(swing), "thrust": sides(thrust),
                 "shoot": sides(shoot), "cast": sides(cast)},
        necks=given(necks),
        hands=given(hands),
        attack_hands={attack: given(points)
                      for attack, points in (attack_hands or {}).items()},
        heads=heads,
    )


def base_bodies(path, hands):
    """The bare body's sheet is laid out differently, in ruled boxes: the
    standing and the sitting bodies on top, the walking ones under them with
    the ones bending down beside them, the hurt and the dead ones at the
    bottom. It has 2 hurt frames a side, and no attack. Bending down to pick
    something up stands in for the swing and the thrust; for the shot and
    the cast it only leans forward.
    hands: (x, y, angle) for the standing body, the one bending down, the one
    further down and the two hurt ones, towards the screen and then away."""
    pixels = load(path)
    erase_rules(pixels)
    soften_outlines(pixels)
    boxes = sorted(find_sprites(pixels))
    part = lambda test: [cut(pixels, box) for box in boxes if test(box)]

    stand = part(lambda b: b[3] < 91 and b[0] < 272)
    low = part(lambda b: b[1] > 594)   # 2 hurt towards, 2 hurt away, 2 dead
    blow, lean, held, aimed = [], [], [], {}
    for side, (ready, top) in enumerate(((stand[1], 412), (stand[3], 500))):
        down, further = part(lambda b: b[0] > 493 and top <= b[1] < top + 88)
        blow.append([ready, ready, down, further, further, further, down, ready])
        lean.append([ready, ready, ready, ready, down, down, ready, ready])
        poses = (ready, down, further, low[side * 2], low[side * 2 + 1])
        held += list(zip(poses, hands[side]))
        # A bow aims ahead and a staff is held up, where a blade in the
        # same hand points at the ground
        for attack, angles in (("shoot", (165, -165)), ("cast", (-105, -110))):
            aimed.setdefault(attack, [])
            aimed[attack] += [(pose, hand[:2] + (angles[side],))
                              for pose, hand in zip(poses[:2], hands[side][:2])]
    return Bodies(
        stand=stand,
        sit=part(lambda b: b[3] < 91 and b[0] > 272),
        walk=[part(lambda b: b[0] < 493 and top <= b[1] < top + 30)
              for top in (100, 200, 300, 400, 500)],
        hurt=[[low[0], low[1], low[1]], [low[2], low[3], low[3]]],
        attacks={"swing": blow, "thrust": blow, "shoot": lean, "cast": lean},
        hands=held,
        attack_hands=aimed,
        # Seen from the side the neck leans ahead of the shoulders
        heads={1: (-1, 0), 2: (-3, 0), 3: (-1, 0)},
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


# The legs of a body: its lowest rows, and how far a foot is looked for from
# where the feet of the pose before were
LEGS, LEG_REACH = 14, 16


def planted_shift(before, body, expected):
    """How far right of before the body goes for its legs to lie over those
    of before, both standing on the same ground: the shift with the most
    pixels alike, so that a foot that stays on the ground stays where it is.
    Where no foot stays, expected."""
    rows = min(LEGS, before.shape[0], body.shape[0])
    under, over = before[-rows:], body[-rows:]
    best, best_alike = expected, 0
    for shift in range(-LEG_REACH, LEG_REACH + 1):
        left = max(shift, 0)
        right = min(shift + over.shape[1], under.shape[1])
        if right <= left:
            continue
        a, b = under[:, left:right], over[:, left - shift:right - shift]
        alike = ((a == b).all(axis=2) & (a[:, :, 3] > 0)).sum()
        closer = abs(shift - expected) < abs(best - expected)
        if alike > best_alike or (alike == best_alike and alike > 0 and closer):
            best, best_alike = shift, alike
    return best if best_alike >= 12 else expected


class Job:
    def __init__(self, name, bodies, heads):
        self.name, self.bodies, self.heads = name, bodies, heads
        self.necks = Necks(bodies)
        self.marks = []   # (column, row, x, y) of every neck, for the review
        # (run, row): the hands of the frames of "hurt" or of an attack in
        # that row, as weapon.c takes them
        self.holds = {}

    def neck(self, sprite):
        for fixed, neck in self.bodies.necks:
            if fixed is sprite:
                return neck
        return self.necks.find(sprite)

    def placed_neck(self, body, direction, standing):
        """The neck of body, and for a standing or walking one where the
        head goes if that is not on it: the bodies face left."""
        neck = self.neck(body)
        if standing:
            forward, down = self.bodies.heads.get(direction, (0, 0))
            neck = (neck[0] - forward, neck[1] + down)
        else:
            # Hurt or attacking: direction is 1 facing the screen, 3 away
            down = self.bodies.heads.get("actions", (0, 0))[direction == 3]
            neck = (neck[0], neck[1] + down)
        return neck

    def with_head(self, frame, body, x, y, direction, mark=None, standing=False):
        """Draws body with its left top corner at (x, y) and the head of
        direction on its neck. Mirrors both if the direction is mirrored."""
        neck = self.placed_neck(body, direction, standing)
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
        # The body stays where its top puts it, whatever its head is moved
        # by: the weapon is drawn at hands measured on the assassin's sheet
        neck = self.neck(body)
        neck_x = body.shape[1] - 1 - neck[0] if MIRRORED[direction] else neck[0]
        x = int(np.floor(neck_at - neck_x + 0.5))
        self.with_head(frame, body, x, ground - body.shape[0], direction, mark,
                       standing=True)
        return frame

    def hand(self, sprite, run):
        for held, hand in (self.bodies.attack_hands.get(run, [])
                           + list(self.bodies.hands)):
            if held is sprite:
                return hand
        # Not given: about where the arm of a standing body hangs
        print("  %s: a body of its %s has no hand given" % (self.name, run))
        return (sprite.shape[1] * 0.15, sprite.shape[0] * 0.45, 100)

    def planted(self, poses):
        """Where the left edge of each of a run of poses goes, mirrored as
        they are drawn: the first with the middle of its feet at ACTION_FEET,
        every next one with its legs over those of the one before. The
        sheets of bodies don't say where a body stands; set by the middle of
        its feet alone it would jump about as a leg reaches out."""
        bodies = [pose[:, ::-1] for pose in poses]
        places = [int(np.floor(ACTION_FEET - feet_middle(bodies[0]) + 0.5))]
        for i in range(1, len(bodies)):
            if poses[i] is poses[i - 1]:
                places.append(places[-1])
                continue
            expected = int(np.floor(feet_middle(bodies[i - 1]) - feet_middle(bodies[i]) + 0.5))
            places.append(places[-1] + planted_shift(bodies[i - 1], bodies[i], expected))

        # The whole run moved over as far as it takes to stay in the frame
        left = min(places)
        right = max(place + body.shape[1] for place, body in zip(places, bodies))
        move = 0
        if right - left > FRAME:
            move = (FRAME - right - left) // 2
        elif left < 0:
            move = -left
        elif right > FRAME:
            move = FRAME - right
        return [place + move for place in places]

    def action(self, run, poses, direction, row, mark):
        """The frames of a run of poses, "hurt" or an attack: every body on
        the ground where planted() has it. direction is that of the head; the
        body is mirrored. Notes the hand of every frame in holds. mark is
        (column, row) of the first frame in the sheet, for the review."""
        frames, hands = [], []
        for i, (body, x) in enumerate(zip(poses, self.planted(poses))):
            frame = np.zeros((FRAME, FRAME, 4), np.uint8)
            y = GROUND - body.shape[0]
            self.with_head(frame, body, x, y, direction, (mark[0] + i, mark[1]))
            frames.append(frame)

            # The hand as weapon.c takes it: in pixels of the sheet, and the
            # way the weapon points with the body mirrored
            hand_x, hand_y, angle = self.hand(body, run)
            if MIRRORED[direction]:
                hand_x, angle = body.shape[1] - 1 - hand_x, 180 - angle
            hands.append(((x + hand_x) * 2 + 1, (y + hand_y) * 2 + 1,
                          (angle + 180) % 360 - 180))
        self.holds[(run, row)] = hands
        return frames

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
        size = FRAME * 2
        sheet = np.zeros((2 * ROWS * size, COLUMNS * size, 4), np.uint8)

        def put(column, row, frame):
            if frame.shape[0] == FRAME:
                frame = doubled(frame)
            sheet[row * size:(row + 1) * size, column * size:(column + 1) * size] = frame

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
            runs = [("hurt", bodies.hurt[away], HURT_COLUMN, row)]
            runs += [(attack, bodies.attacks[attack][away], column, row + band * ROWS)
                     for attack, band, column in ATTACKS]
            for run, poses, first_column, sheet_row in runs:
                frames = self.action(run, poses, head_direction, row,
                                     (first_column, sheet_row))
                for i, frame in enumerate(frames):
                    put(first_column + i, sheet_row, frame)

            for i in range(8):
                if row in (0, 4):
                    tallness = (TUMBLE_TOWARDS if row == 0 else TUMBLE_AWAY)[i]
                    put(ROLL_COLUMN + i, row, self.roll_tumbling(row, tallness))
                else:
                    put(ROLL_COLUMN + i, row, self.roll_sideways(row, ROLL_TURNS[i]))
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


def held(column):
    """The same column for two frames."""
    return [column, column]


# For each sheet of bodies, what job_bodies() takes. heads moves the head of
# the standing and walking bodies of a direction (forward, down) from the
# top of the body: read off the sheets drawn, beside the assassin's.
# Of hurt and the four attacks, the side facing the screen first: (row of
# the sheet of bodies, the column of each frame). The blow lands on the fifth frame of an attack.
# necks are the ones the search gets wrong, an arm being in front of them.
# hands are read off the sheet by eye: (x, y) in the sprite and the way the
# weapon points, clockwise from "to the right", the sprite facing left.
THIEF = dict(
    heads={1: (-1, 0), 2: (-3, 0), 3: (-2, 0)},
    hurt=[(0, [10, 11, 12]), (1, [10, 11, 12])],
    # An arm up, then down into a crouch
    swing=[(2, held(10) + held(11) + held(12) + held(13)),
           (3, held(8) + held(9) + held(10) + held(11))],
    # An arm drawn back to the side, then forward into a crouch
    thrust=[(4, [8, 9, 9, 10, 11, 11, 12, 12]), (5, [8, 9, 9, 10, 11, 11, 12, 12])],
    # Its bow shot: one arm held out at the target, the other drawn back
    # over the head and let go
    shoot=[(6, [6, 7, 8, 9, 10, 10, 11, 11]), (7, [6, 7, 8, 9, 10, 10, 11, 11])],
    # An arm pointing ahead and rising, then a crouch
    cast=[(8, [0, 1, 2, 2, 3, 3, 4, 5]), (8, [6, 7, 8, 8, 9, 9, 10, 11])],
    necks={(7, 9): (25, 13), (7, 10): (29, 4), (7, 11): (31, 5), (2, 10): (18, 7),
           (2, 11): (18, 8), (3, 8): (26, 7), (3, 9): (28, 7), (3, 10): (18, 1)},
    hands={
        (0, 10): (4, 17, 100), (0, 11): (5, 15, 100), (0, 12): (5, 14, 100),
        (1, 10): (5, 12, 100), (1, 11): (5, 12, 100), (1, 12): (17, 18, 100),
        (2, 10): (35, 4, -100), (2, 11): (30, 4, -100),
        (2, 12): (4, 14, 150), (2, 13): (4, 13, 150),
        (3, 8): (28, 3, -80), (3, 9): (30, 3, -80),
        (3, 10): (3, 9, -160), (3, 11): (3, 9, -160),
        (4, 8): (38, 21, 30), (4, 9): (42, 12, 0), (4, 10): (40, 13, 0),
        (4, 11): (4, 12, 170), (4, 12): (4, 12, 170),
        (5, 8): (33, 12, -60), (5, 9): (15, 18, -90), (5, 10): (14, 18, -90),
        (5, 11): (3, 10, -165), (5, 12): (3, 8, -165),
        # The bow is in the hand held out
        (6, 6): (5, 33, 150), (6, 7): (3, 22, 170), (6, 8): (3, 22, 170),
        (6, 9): (5, 5, -160), (6, 10): (3, 14, 165), (6, 11): (3, 12, 165),
        (7, 6): (3, 17, -165), (7, 7): (3, 14, -165), (7, 8): (3, 12, -165),
        (7, 9): (10, 5, -150), (7, 10): (5, 6, -165), (7, 11): (7, 6, -165),
        (8, 0): (3, 20, -115), (8, 1): (3, 18, -115), (8, 2): (3, 14, -115),
        (8, 3): (3, 10, -125), (8, 4): (3, 18, -135), (8, 5): (3, 20, -135),
        (8, 6): (10, 14, -115), (8, 7): (10, 14, -115), (8, 8): (10, 14, -115),
        (8, 9): (10, 14, -120), (8, 10): (12, 14, -130), (8, 11): (12, 14, -130),
    })

ARCHER = dict(
    heads={1: (-2, 0), 2: (-4, 0), 3: (-3, 0)},
    hurt=[(0, [10, 11, 12]), (1, [10, 11, 12])],
    swing=[(2, held(10) + held(11) + held(12) + held(13)),
           (3, held(8) + held(9) + held(10) + held(11))],
    # Fists at the chest, then a lunge
    thrust=[(6, held(6) + held(7) + held(8) + held(9)), (7, [6, 6, 7, 8, 9, 9, 10, 10])],
    # Its bow shot
    shoot=[(4, [8, 9, 10, 11, 12, 12, 13, 14]), (5, [8, 9, 10, 10, 11, 11, 12, 13])],
    # The hands together at the chest
    cast=[(8, [0, 1, 2, 2, 3, 3, 4, 5]), (8, [6, 7, 8, 8, 9, 9, 10, 11])],
    necks={(4, 10): (30, 3), (4, 11): (31, 11), (5, 8): (27, 1), (5, 9): (28, 8),
           (5, 10): (24, 18), (5, 11): (25, 10), (5, 12): (24, 7), (5, 13): (25, 4),
           (6, 7): (19, 1)},
    hands={
        (0, 10): (3, 25, 100), (0, 11): (3, 24, 100), (0, 12): (4, 24, 100),
        (1, 10): (10, 26, 100), (1, 11): (10, 26, 100), (1, 12): (8, 24, 100),
        (2, 10): (44, 5, -80), (2, 11): (44, 5, -80),
        (2, 12): (3, 13, 160), (2, 13): (4, 10, 160),
        (3, 8): (4, 12, -110), (3, 9): (4, 10, -110),
        (3, 10): (10, 6, -150), (3, 11): (10, 6, -150),
        (6, 6): (5, 14, -110), (6, 7): (5, 14, -110),
        (6, 8): (4, 20, 170), (6, 9): (4, 20, 170),
        (7, 6): (5, 16, -110), (7, 7): (5, 17, -110), (7, 8): (5, 17, -110),
        (7, 9): (3, 4, -160), (7, 10): (3, 3, -160),
        (4, 8): (4, 14, 160), (4, 9): (4, 24, 170), (4, 10): (13, 4, -150),
        (4, 11): (5, 5, -150), (4, 12): (3, 14, 165), (4, 13): (4, 17, 165),
        (4, 14): (3, 17, 165),
        (5, 8): (3, 13, -165), (5, 9): (5, 5, -155), (5, 10): (4, 5, -140),
        (5, 11): (4, 5, -155), (5, 12): (4, 5, -160), (5, 13): (4, 5, -160),
        (8, 0): (27, 17, -100), (8, 1): (27, 17, -100), (8, 2): (27, 17, -100),
        (8, 3): (27, 17, -110), (8, 4): (27, 17, -120), (8, 5): (26, 17, -120),
        (8, 6): (10, 19, -100), (8, 7): (10, 19, -100), (8, 8): (10, 19, -100),
        (8, 9): (10, 19, -110), (8, 10): (10, 19, -120), (8, 11): (10, 19, -120),
    })

MAGE = dict(
    # The hood stands higher than the neck
    heads={0: (0, 2), 1: (-1, 2), 2: (-2, 2), 3: (-2, 3), 4: (0, 3), "actions": (2, 3)},
    hurt=[(2, [10, 11, 12]), (3, [8, 9, 10])],
    # Two of its blows are with the arm held out: the first leans far into
    # it, the second stays upright. It has no bow shot: the second is that
    # too.
    swing=[(6, [6, 6, 7, 8, 9, 9, 10, 10]), (7, [6, 6, 7, 8, 9, 9, 10, 10])],
    thrust=[(8, [0, 0, 1, 2, 3, 3, 4, 4]), (8, [5, 5, 6, 7, 8, 8, 9, 9])],
    shoot=[(8, [0, 0, 1, 2, 3, 3, 4, 4]), (8, [5, 5, 6, 7, 8, 8, 9, 9])],
    # A fist held up, then a crouch
    cast=[(4, [8, 9, 10, 11, 12, 12, 13, 13]), (5, [8, 9, 10, 11, 12, 12, 13, 13])],
    necks={(4, 8): (26, 9), (4, 9): (26, 9), (4, 10): (27, 10), (4, 11): (27, 8)},
    hands={
        (2, 10): (4, 22, 110), (2, 11): (5, 24, 110), (2, 12): (8, 34, 110),
        (3, 8): (8, 22, 110), (3, 9): (10, 22, 110), (3, 10): (20, 22, 110),
        (6, 6): (3, 28, -110), (6, 7): (3, 27, -100), (6, 8): (4, 27, -80),
        (6, 9): (4, 30, 160), (6, 10): (4, 30, 150),
        (7, 6): (8, 14, -100), (7, 7): (8, 14, -100), (7, 8): (8, 13, -80),
        (7, 9): (6, 7, -150), (7, 10): (6, 7, -150),
        (8, 0): (3, 28, 175), (8, 1): (3, 28, 175), (8, 2): (4, 27, 175),
        (8, 3): (5, 28, 165), (8, 4): (4, 26, 165),
        (8, 5): (8, 14, -150), (8, 6): (8, 14, -150), (8, 7): (8, 13, -150),
        (8, 8): (4, 10, -165), (8, 9): (4, 12, -165),
        (4, 8): (10, 5, -95), (4, 9): (11, 5, -95), (4, 10): (12, 5, -95),
        (4, 11): (10, 6, -95), (4, 12): (5, 22, -140), (4, 13): (5, 22, -140),
        (5, 8): (6, 12, -95), (5, 9): (6, 12, -95), (5, 10): (6, 12, -95),
        (5, 11): (6, 12, -95), (5, 12): (3, 20, -150), (5, 13): (3, 20, -150),
    })

ACOLYTE = dict(
    heads={1: (-1, 0), 2: (-3, 0), 3: (-2, 0)},
    hurt=[(0, [12, 13, 14]), (1, [10, 11, 12])],
    # The fists drawn back, up over the head, and down into a lunge
    swing=[(6, [6, 7, 9, 10, 11, 12, 13, 14]), (7, [6, 7, 9, 10, 11, 12, 13, 14])],
    thrust=[(2, held(8) + held(9) + held(10) + held(11)),
            (3, held(8) + held(9) + held(10) + held(11))],
    # It has no bow shot: the arms spread wide of its prayer are the bow
    # drawn
    shoot=[(4, [8, 8, 9, 9, 9, 9, 8, 8]), (5, [8, 8, 9, 9, 9, 9, 8, 8])],
    # Its prayer: the arms spread, the hands up, then down
    cast=[(4, [8, 9, 9, 10, 11, 11, 12, 12]), (5, [8, 9, 9, 10, 11, 11, 12, 12])],
    necks={(6, 10): (26, 16), (7, 10): (22, 6), (3, 8): (19, 3), (3, 9): (19, 3),
           (3, 10): (15, 1), (3, 11): (15, 1), (4, 10): (17, 9), (4, 12): (19, 4)},
    hands={
        (0, 12): (8, 8, -100), (0, 13): (10, 8, -100), (0, 14): (16, 8, -100),
        (1, 10): (16, 5, -90), (1, 11): (16, 5, -90), (1, 12): (22, 5, -90),
        (6, 6): (32, 25, -60), (6, 7): (41, 12, -45), (6, 9): (38, 10, -60),
        (6, 10): (33, 5, -90), (6, 11): (10, 25, 150), (6, 12): (19, 28, 150),
        (6, 13): (15, 29, 150), (6, 14): (13, 29, 150),
        (7, 6): (3, 24, -120), (7, 7): (5, 17, -100), (7, 9): (12, 12, -80),
        (7, 10): (5, 5, -100), (7, 11): (6, 22, -160), (7, 12): (6, 22, -160),
        (7, 13): (6, 22, -160), (7, 14): (6, 22, -160),
        (2, 8): (35, 5, -90), (2, 9): (35, 5, -90),
        (2, 10): (4, 17, 150), (2, 11): (4, 17, 150),
        (3, 8): (35, 5, -90), (3, 9): (35, 5, -90),
        (3, 10): (6, 10, -160), (3, 11): (6, 10, -160),
        (4, 8): (5, 24, -100), (4, 9): (4, 7, -110), (4, 10): (13, 3, -95),
        (4, 11): (10, 5, -120), (4, 12): (10, 6, -130),
        (5, 8): (8, 22, -100), (5, 9): (5, 12, -110), (5, 10): (8, 5, -95),
        (5, 11): (5, 8, -130), (5, 12): (5, 8, -130),
    },
    attack_hands={"shoot": {
        (4, 8): (5, 24, 150), (4, 9): (4, 7, 175),
        (5, 8): (8, 22, -165), (5, 9): (5, 12, -165),
    }})

MERCHANT = dict(
    heads={2: (-3, 0), 3: (-1, 0)},
    hurt=[(0, [12, 13, 14]), (1, [10, 11, 12])],
    swing=[(2, [8, 9, 11, 12, 13, 13, 14, 14]), (3, [8, 9, 11, 12, 13, 13, 14, 14])],
    # An arm drawn back to the side, then into a crouch
    thrust=[(4, [8, 9, 10, 11, 12, 12, 13, 13]), (5, [8, 9, 10, 11, 12, 12, 13, 13])],
    # Its throw is both the bow shot, which it has none of, and the cast
    # (seen from behind, without the body that has the arm far back: a bow
    # is not swung)
    shoot=[(8, [0, 1, 2, 2, 3, 3, 4, 4]), (8, [5, 5, 6, 6, 8, 8, 9, 9])],
    cast=[(8, [0, 1, 2, 2, 3, 3, 4, 4]), (8, [5, 6, 7, 7, 8, 8, 9, 9])],
    necks={(2, 12): (20, 3), (4, 12): (20, 3), (4, 13): (19, 4), (8, 2): (20, 6),
           (8, 6): (27, 1), (8, 7): (22, 18), (8, 9): (26, 1)},
    hands={
        (0, 12): (5, 24, 100), (0, 13): (5, 24, 100), (0, 14): (8, 26, 100),
        (1, 10): (10, 20, 100), (1, 11): (10, 22, 100), (1, 12): (10, 22, 100),
        (2, 8): (28, 16, -100), (2, 9): (25, 14, -100), (2, 11): (33, 5, -70),
        (2, 12): (33, 5, -80), (2, 13): (4, 14, 150), (2, 14): (4, 14, 150),
        (3, 8): (6, 22, -110), (3, 9): (5, 14, -100), (3, 11): (6, 6, -90),
        (3, 12): (5, 6, -100), (3, 13): (6, 12, -160), (3, 14): (6, 12, -160),
        (4, 8): (27, 16, -60), (4, 9): (35, 14, -30), (4, 10): (40, 17, -20),
        (4, 11): (27, 17, -90), (4, 12): (3, 20, 170), (4, 13): (3, 20, 170),
        (5, 8): (5, 14, -100), (5, 9): (4, 13, -100), (5, 10): (8, 12, -90),
        (5, 11): (6, 24, -90), (5, 12): (3, 5, -155), (5, 13): (3, 5, -155),
        # Holding a staff
        (8, 0): (6, 22, -100), (8, 1): (6, 22, -100), (8, 2): (10, 3, -100),
        (8, 3): (4, 20, -130), (8, 4): (4, 22, -130),
        (8, 5): (4, 14, -110), (8, 6): (5, 5, -120), (8, 7): (43, 5, -80),
        (8, 8): (4, 4, -150), (8, 9): (4, 4, -150),
    },
    attack_hands={"shoot": {
        (8, 0): (6, 22, 150), (8, 1): (6, 22, 150), (8, 2): (10, 3, 170),
        (8, 3): (4, 20, 170), (8, 4): (4, 22, 170),
        (8, 5): (4, 14, -165), (8, 6): (5, 5, -165), (8, 7): (43, 5, -165),
        (8, 8): (4, 4, -165), (8, 9): (4, 4, -165),
    }})

# The swordman's and the wizard's sheets have a row more than the others,
# and are laid out alike
SWORDMAN = dict(
    heads={1: (-2, 0), 2: (-2, 0)},
    hurt=[(0, [10, 11, 12]), (1, [10, 11, 12])],
    # Both fists drawn back, up over the shoulder, and down into a lunge.
    # Seen from behind, the sheet starts its blows with bodies that still
    # face the screen: the body standing (0, 3) is there in their place.
    swing=[(8, [6, 7, 9, 10, 11, 11, 12, 12]),
           (9, [(0, 3), (0, 3), (0, 3), (0, 3), 11, 11, 12, 12])],
    # An arm up, then a lunge
    thrust=[(2, held(10) + held(11) + held(12) + held(13)),
            (3, [(0, 3), (0, 3), (0, 3), (0, 3), 10, 10, 11, 11])],
    # One arm held out at the target, the other drawn back over the head
    # and let go: the bow shot
    shoot=[(8, [0, 1, 2, 3, 4, 4, 5, 5]), (9, [0, 1, 2, 3, 4, 4, 5, 5])],
    # An arm held up high, then a crouch
    cast=[(6, [0, 1, 1, 2, 3, 3, 4, 4]),
          (7, [(0, 3), (0, 3), (0, 3), (0, 3), 3, 3, 4, 4])],
    # Shooting, the body is turned so far that no neck shows: its top is
    # the shoulder pad, to one side of where the head sits
    necks={(8, 0): (26, 1), (8, 1): (18, 1), (8, 2): (17, 1), (8, 3): (17, 1),
           (8, 4): (28, 1), (8, 5): (29, 1),
           (9, 0): (23, 1), (9, 1): (23, 1), (9, 2): (20, 1), (9, 3): (18, 1),
           (9, 4): (26, 1), (9, 5): (26, 1)},
    hands={
        (0, 10): (6, 19, 100), (0, 11): (6, 19, 100), (0, 12): (22, 16, 100),
        (1, 10): (5, 21, 100), (1, 11): (5, 21, 100), (1, 12): (5, 30, 100),
        (8, 6): (31, 18, -100), (8, 7): (31, 20, -90), (8, 9): (35, 14, -70),
        (8, 10): (40, 10, -60), (8, 11): (4, 24, 150), (8, 12): (4, 24, 150),
        (0, 3): (4, 28, -110), (9, 11): (3, 12, -165), (9, 12): (3, 12, -165),
        (2, 10): (36, 3, -100), (2, 11): (33, 4, -100),
        (2, 12): (3, 16, 150), (2, 13): (3, 16, 150),
        (3, 10): (3, 10, -160), (3, 11): (3, 10, -160),
        # The bow is in the hand held out
        (8, 0): (4, 20, 165), (8, 1): (4, 19, 165), (8, 2): (5, 20, 165),
        (8, 3): (4, 19, 165), (8, 4): (3, 22, 165), (8, 5): (3, 22, 165),
        (9, 0): (4, 7, -165), (9, 1): (4, 9, -165), (9, 2): (4, 14, -165),
        (9, 3): (6, 10, -165), (9, 4): (4, 8, -165), (9, 5): (4, 8, -165),
        (6, 0): (38, 5, -90), (6, 1): (36, 4, -95), (6, 2): (33, 3, -95),
        (6, 3): (6, 18, -140), (6, 4): (6, 18, -140),
        (7, 3): (33, 12, -120), (7, 4): (33, 12, -120),
    })

WIZARD = dict(
    heads={2: (-2, 0), 3: (-2, 0)},
    hurt=[(0, [10, 11, 12]), (1, [10, 11, 12])],
    # A hand at the chest, then the arm swept out to the side, the cape
    # flying. The sheet has the two sides in different rows: these are the
    # ones whose arm goes back across the body.
    swing=[(8, [0, 1, 2, 3, 4, 4, 5, 6]), (7, [0, 0, 1, 1, 2, 2, 3, 4])],
    # A step forward with the hand low
    thrust=[(2, [10, 10, 11, 11, 12, 12, 12, 11]), (3, [8, 8, 9, 10, 11, 11, 11, 10])],
    # It has no bow shot: the arm held out ahead is that
    shoot=[(6, [1, 2, 2, 2, 2, 3, 4, 4]), (9, [3, 4, 4, 4, 4, 5, 6, 6])],
    # Its spell: an arm raised high, then down into a crouch, the cape wide
    cast=[(8, [7, 8, 9, 10, 11, 12, 13, 13]), (9, [7, 8, 9, 10, 11, 12, 13, 13])],
    # The raised hand is higher than the collar
    necks={(8, 9): (27, 4), (8, 10): (27, 6), (9, 9): (19, 7), (9, 10): (19, 8)},
    hands={
        (0, 10): (5, 22, 100), (0, 11): (9, 20, 100), (0, 12): (13, 15, 100),
        (1, 10): (4, 38, 100), (1, 11): (4, 37, 100), (1, 12): (4, 28, 100),
        (8, 0): (5, 23, -110), (8, 1): (3, 20, -110), (8, 2): (3, 19, -100),
        (8, 3): (3, 19, -100), (8, 4): (62, 21, -10), (8, 5): (50, 26, 10),
        (8, 6): (25, 26, 60),
        (7, 0): (4, 30, -120), (7, 1): (4, 30, -120), (7, 2): (36, 22, -30),
        (7, 3): (38, 22, -10), (7, 4): (42, 26, 10),
        (2, 10): (3, 21, 150), (2, 11): (3, 19, 160), (2, 12): (16, 27, 165),
        (3, 8): (4, 28, -120), (3, 9): (30, 26, -100), (3, 10): (28, 13, -120),
        (3, 11): (4, 16, -165),
        (6, 1): (24, 16, 165), (6, 2): (3, 16, 170), (6, 3): (3, 17, 170),
        (6, 4): (3, 17, 165),
        (9, 3): (31, 21, -120), (9, 4): (4, 17, -165), (9, 5): (4, 17, -165),
        (9, 6): (4, 24, -150),
        (8, 7): (4, 22, -100), (8, 8): (8, 10, -95), (8, 9): (8, 5, -95),
        (8, 10): (8, 4, -95), (8, 11): (10, 27, -130), (8, 12): (10, 27, -135),
        (8, 13): (10, 27, -135),
        (9, 7): (3, 27, -100), (9, 8): (3, 24, -100), (9, 9): (20, 3, -90),
        (9, 10): (20, 2, -90), (9, 11): (3, 24, -120), (9, 12): (3, 26, -125),
        (9, 13): (3, 26, -125),
    })

# Its sheet has the bow shot: an arm held out at the target, the other
# drawing the string back
HUNTER = dict(
    heads={1: (-3, 0), 2: (-6, 0), 3: (-3, 0)},
    hurt=[(0, [10, 11, 12]), (1, [11, 12, 13])],
    # Standing ready, then the arms thrown wide
    swing=[(4, [8, 9, 10, 11, 12, 12, 13, 13]), (5, [8, 9, 10, 11, 12, 12, 13, 13])],
    # An arm up, then a lunge
    thrust=[(2, held(11) + held(12) + held(13) + held(14)),
            (3, held(8) + held(9) + held(10) + held(11))],
    shoot=[(6, [6, 7, 8, 9, 10, 11, 12, 13]), (7, [6, 7, 8, 9, 10, 11, 12, 13])],
    # A crouch, then up tall and the arms wide
    cast=[(8, [0, 1, 2, 3, 4, 4, 5, 5]), (8, [6, 7, 8, 9, 10, 10, 11, 11])],
    # The neck is the color of the fists, which are often higher
    necks={(2, 12): (14, 24), (3, 9): (22, 11), (3, 10): (19, 2), (3, 11): (20, 2),
           (5, 9): (20, 0), (5, 10): (19, 0), (5, 12): (24, 4), (5, 13): (24, 4),
           (6, 7): (33, 4), (6, 8): (33, 10), (6, 9): (37, 4), (6, 10): (30, 2),
           (6, 11): (30, 2), (6, 12): (30, 2), (6, 13): (30, 5),
           (7, 7): (23, 5), (7, 8): (25, 12), (7, 9): (26, 8), (7, 10): (28, 7),
           (7, 11): (28, 7), (7, 12): (28, 7), (7, 13): (27, 7),
           (8, 0): (21, 0), (8, 1): (21, 0), (8, 2): (21, 0),
           (8, 6): (22, 0), (8, 7): (22, 0), (8, 8): (22, 0), (8, 9): (19, 0),
           (8, 10): (20, 0), (8, 11): (24, 5)},
    hands={
        (0, 10): (8, 6, 100), (0, 11): (7, 7, 100), (0, 12): (15, 5, 100),
        (1, 11): (3, 18, 100), (1, 12): (3, 12, 100), (1, 13): (15, 18, 100),
        (4, 8): (4, 22, -100), (4, 9): (3, 20, -100), (4, 10): (2, 22, -100),
        (4, 11): (2, 24, -100), (4, 12): (3, 16, 170), (4, 13): (3, 16, 170),
        (5, 8): (4, 24, -100), (5, 9): (5, 25, -100), (5, 10): (6, 20, -100),
        (5, 11): (5, 18, -100), (5, 12): (5, 5, -150), (5, 13): (5, 5, -150),
        (2, 11): (36, 6, -80), (2, 12): (20, 4, -90),
        (2, 13): (4, 18, 150), (2, 14): (3, 19, 150),
        (3, 8): (45, 9, -80), (3, 9): (43, 3, -80),
        (3, 10): (3, 8, -160), (3, 11): (3, 8, -160),
        # The bow is in the hand held out
        (6, 6): (4, 14, 165), (6, 7): (4, 6, 175), (6, 8): (4, 4, -170),
        (6, 9): (5, 5, 175), (6, 10): (4, 14, 165), (6, 11): (4, 14, 165),
        (6, 12): (4, 14, 165), (6, 13): (3, 15, 165),
        (7, 6): (3, 7, -165), (7, 7): (4, 5, -160), (7, 8): (4, 4, -150),
        (7, 9): (4, 4, -160), (7, 10): (3, 6, -165), (7, 11): (3, 6, -165),
        (7, 12): (3, 6, -165), (7, 13): (3, 5, -165),
        (8, 0): (4, 5, -100), (8, 1): (4, 5, -100), (8, 2): (4, 5, -100),
        (8, 3): (3, 22, -100), (8, 4): (3, 24, -100), (8, 5): (3, 13, -120),
        (8, 6): (4, 22, -100), (8, 7): (4, 22, -100), (8, 8): (4, 22, -100),
        (8, 9): (3, 16, -100), (8, 10): (3, 18, -100), (8, 11): (3, 4, -120),
    })

# Seen from behind, the priest's sheet starts every attack with bodies that
# still face the screen: the body standing (0, 3) is there in their place.
PRIEST = dict(
    # The collar stands higher than the neck
    heads={0: (0, 3), 1: (-2, 3), 2: (-4, 3), 3: (-3, 2), 4: (0, 2), "actions": (3, 2)},
    hurt=[(0, [12, 13, 14]), (1, [10, 11, 12])],
    # An arm up, then a lunge
    swing=[(2, held(10) + held(11) + held(12) + held(13)),
           (3, [(0, 3), (0, 3), (0, 3), (0, 3), 10, 10, 11, 11])],
    # The fists at the chest, then a lunge
    thrust=[(4, [8, 9, 10, 11, 12, 12, 13, 13]),
            (5, [(0, 3), (0, 3), (0, 3), (0, 3), 12, 12, 13, 13])],
    # It has no bow shot: out of a crouch, an arm pointing at the target
    shoot=[(8, [1, 2, 3, 3, 4, 4, 4, 3]), (9, [(0, 3), 9, 10, 11, 11, 11, 10, 9])],
    # Its blessing: a hand over the head, then the arms spread
    cast=[(8, [5, 6, 7, 8, 9, 10, 11, 11]),
          (9, [(0, 3), (0, 3), (0, 3), (0, 3), 9, 10, 11, 11])],
    # A raised hand is higher than the collar
    necks={(2, 10): (16, 9), (2, 11): (12, 10), (8, 5): (16, 9), (8, 6): (12, 10),
           (8, 7): (12, 10)},
    hands={
        (0, 12): (12, 26, 100), (0, 13): (12, 26, 100), (0, 14): (22, 22, 100),
        (1, 10): (4, 22, 100), (1, 11): (3, 24, 100), (1, 12): (3, 28, 100),
        (2, 10): (36, 8, -70), (2, 11): (34, 5, -60),
        (2, 12): (4, 10, 160), (2, 13): (5, 8, 160),
        (0, 3): (4, 30, -110),
        (3, 10): (12, 8, -160), (3, 11): (12, 8, -160),
        (4, 8): (30, 14, 170), (4, 9): (22, 10, 170), (4, 10): (22, 10, 170),
        (4, 11): (18, 26, 170), (4, 12): (13, 8, 170), (4, 13): (13, 8, 170),
        (5, 12): (8, 8, -160), (5, 13): (8, 8, -160),
        (8, 1): (22, 24, 160), (8, 2): (22, 24, 160),
        (8, 3): (4, 13, 170), (8, 4): (4, 12, 170),
        (8, 5): (36, 8, -80), (8, 6): (32, 5, -80), (8, 7): (32, 5, -80),
        (8, 8): (5, 26, -110), (8, 9): (6, 9, -100), (8, 10): (6, 8, -100),
        (8, 11): (6, 8, -100),
        (9, 9): (6, 12, -110), (9, 10): (6, 12, -110), (9, 11): (6, 12, -110),
    },
    # The bow aims ahead, where a staff in the same hand is held up
    attack_hands={"shoot": {
        (0, 3): (4, 30, -150), (9, 9): (6, 12, -165), (9, 10): (6, 12, -165),
        (9, 11): (6, 12, -165),
    }})

# The knight's sheet has two hurt bodies a side. Seen from behind it has no
# attack of its own, only its last body: those are put together from the
# bodies with the cape to the screen: standing ready (7, 9), a fist raised
# (7, 3), the arms spread (6, 0 to 2) and the lunge (3, 11).
KNIGHT = dict(
    heads={2: (-3, 0), 3: (-2, 0)},
    hurt=[(0, [10, 11, 11]), (1, [12, 13, 13])],
    # An arm up high, the body turning with it, then down into a crouch
    swing=[(2, [8, 9, 9, 10, 11, 11, 11, 11]),
           (7, [9, 3, 3, 3, (3, 11), (3, 11), (3, 11), (3, 11)])],
    # A charge, the cape flying
    thrust=[(4, [8, 9, 10, 11, 12, 13, 14, 14]),
            (7, [9, 10, 10, (3, 11), (3, 11), (3, 11), (3, 11), 9])],
    # It has no bow shot: an arm held out, or both spread
    shoot=[(6, [9, 8, 8, 8, 8, 8, 9, 9]),
           (6, [(7, 9), 0, 1, 2, 2, 2, 1, (7, 9)])],
    # A turn under the cape; from behind, a fist raised and the arms spread
    cast=[(6, [3, 3, 4, 5, 6, 7, 7, 7]),
          (6, [(7, 9), (7, 3), (7, 3), (7, 3), 0, 1, 2, 2])],
    # A raised fist or the cape is higher than the collar
    necks={(2, 10): (24, 12), (3, 11): (16, 1), (7, 3): (27, 4),
           (6, 3): (19, 12), (6, 4): (15, 22), (6, 5): (18, 23), (6, 6): (15, 9),
           (6, 7): (18, 8)},
    hands={
        (0, 10): (4, 24, 100), (0, 11): (4, 25, 100),
        (1, 12): (12, 22, 100), (1, 13): (12, 20, 100),
        (2, 8): (3, 22, -100), (2, 9): (48, 7, -60), (2, 10): (45, 6, -70),
        (2, 11): (6, 12, 150),
        (3, 11): (3, 10, -160), (7, 3): (42, 5, -90), (7, 10): (3, 24, -120),
        (4, 8): (8, 24, 160), (4, 9): (8, 26, 165), (4, 10): (8, 27, 165),
        (4, 11): (8, 27, 170), (4, 12): (6, 26, 170), (4, 13): (4, 22, 170),
        (4, 14): (3, 22, 170),
        (6, 9): (3, 20, 150), (6, 8): (3, 20, 165),
        (7, 9): (3, 24, -120), (7, 8): (4, 6, -150),
        (6, 3): (20, 5, -90), (6, 4): (33, 24, -80), (6, 5): (30, 20, -80),
        (6, 6): (34, 12, -70), (6, 7): (50, 5, -30),
        (6, 0): (5, 16, -110), (6, 1): (5, 16, -110), (6, 2): (5, 16, -110),
    },
    # The bow aims ahead, where a staff in the same hand is held up
    attack_hands={"shoot": {
        (6, 0): (5, 16, -165), (6, 1): (5, 16, -165), (6, 2): (5, 16, -165),
    }})

# The blacksmith's sheet has two hurt bodies a side. The bodies drawn with a
# hammer in the hand are left out: the weapon is drawn by the game.
BLACKSMITH = dict(
    heads={0: (6, 0), 1: (-5, 2), 2: (-5, 1), 3: (-1, 0)},
    hurt=[(1, [8, 9, 9]), (2, [8, 9, 9])],
    # An arm raised high, then down into a lunge
    swing=[(8, [0, 1, 2, 2, 3, 4, 5, 5]), (9, [0, 1, 2, 2, 3, 4, 5, 5])],
    # A punch
    thrust=[(6, [0, 1, 2, 3, 4, 4, 5, 5]), (7, [0, 1, 2, 3, 4, 4, 5, 5])],
    # It has no bow shot: the arm of the punch held out
    shoot=[(6, [2, 3, 4, 4, 4, 5, 5, 5]), (7, [2, 3, 4, 4, 4, 5, 5, 5])],
    # An arm up, then down
    cast=[(3, [8, 9, 9, 9, 10, 10, 11, 11]), (4, [8, 9, 9, 9, 10, 10, 11, 11])],
    # The neck is the color of the fists, which are often higher
    necks={(3, 8): (22, 3), (3, 9): (15, 6), (4, 9): (14, 8), (7, 4): (27, 5),
           (7, 5): (27, 5), (8, 0): (24, 12), (8, 1): (25, 12), (8, 2): (17, 9),
           (9, 0): (14, 5), (9, 1): (15, 5), (9, 2): (12, 5)},
    hands={
        (1, 8): (20, 24, 100), (1, 9): (26, 24, 100),
        (2, 8): (3, 14, 100), (2, 9): (14, 12, 100),
        (8, 0): (44, 4, -70), (8, 1): (42, 3, -70), (8, 2): (38, 3, -80),
        (8, 3): (3, 17, 150), (8, 4): (3, 14, 150), (8, 5): (3, 14, 150),
        (9, 0): (26, 4, -80), (9, 1): (28, 4, -80), (9, 2): (22, 4, -80),
        (9, 3): (5, 10, -160), (9, 4): (5, 10, -160), (9, 5): (5, 10, -160),
        (6, 0): (5, 22, 150), (6, 1): (5, 22, 150), (6, 2): (5, 22, 160),
        (6, 3): (5, 18, 165), (6, 4): (3, 19, 170), (6, 5): (3, 19, 170),
        (7, 0): (6, 26, -120), (7, 1): (6, 26, -120), (7, 2): (5, 24, -130),
        (7, 3): (3, 18, -150), (7, 4): (4, 5, -155), (7, 5): (4, 5, -155),
        (3, 8): (38, 18, -90), (3, 9): (34, 4, -80),
        (3, 10): (4, 20, -140), (3, 11): (4, 14, -140),
        (4, 8): (5, 22, -100), (4, 9): (15, 4, -90),
        (4, 10): (8, 10, -140), (4, 11): (8, 10, -140),
    })

# The assassin's sheet has two hurt bodies a side and a third falling over,
# which is the third hurt frame as on the player's own sheet. Its blow with
# the katar, the one the player's own sheet has, is the thrust.
ASSASSIN = dict(
    hurt=[(0, [10, 11, 12]), (1, [8, 9, 10])],
    # An arm straight up, then down into a crouch
    swing=[(2, held(8) + held(9) + held(10) + held(11)),
           (3, held(8) + held(9) + held(10) + held(11))],
    # A crouch, a lunge with the fist ahead and the cape flying, then the
    # arm thrown up
    thrust=[(6, [6, 7, 8, 9, 10, 11, 12, 13]), (7, [6, 7, 8, 9, 10, 11, 12, 13])],
    # It has no bow shot: out of a crouch, a lunge with the arm held out at
    # the target
    shoot=[(4, [8, 9, 10, 10, 11, 12, 13, 14]), (5, [8, 9, 10, 10, 11, 12, 13, 14])],
    # A hand raised beside the head, two fingers up
    cast=[(8, [5, 5, 2, 3, 4, 4, 3, 2]), (8, [11, 11, 8, 9, 10, 10, 9, 8])],
    # The raised fist is higher than the collar
    necks={(3, 9): (17, 21)},
    hands={
        (0, 10): (10, 32, 100), (0, 11): (7, 13, 100), (0, 12): (6, 22, 100),
        (1, 8): (3, 32, 100), (1, 9): (3, 33, 100), (1, 10): (5, 22, 100),
        (2, 8): (6, 21, -110), (2, 9): (12, 6, -95),
        (2, 10): (5, 30, 150), (2, 11): (5, 30, 150),
        (3, 8): (10, 21, -110), (3, 9): (28, 4, -70),
        (3, 10): (15, 24, -160), (3, 11): (13, 24, -160),
        (6, 6): (6, 21, 150), (6, 7): (5, 22, 160), (6, 8): (5, 22, 160),
        (6, 9): (4, 14, 175), (6, 10): (4, 14, 175), (6, 11): (4, 15, 175),
        (6, 12): (9, 5, -95), (6, 13): (9, 5, -95),
        (7, 6): (10, 21, -150), (7, 7): (9, 21, -150), (7, 8): (9, 21, -150),
        (7, 9): (4, 20, -170), (7, 10): (4, 20, -170), (7, 11): (4, 20, -170),
        (7, 12): (54, 4, -30), (7, 13): (56, 4, -30),
        # The bow is in the hand held out
        (4, 8): (6, 21, 150), (4, 9): (6, 21, 150), (4, 10): (6, 22, 160),
        (4, 11): (5, 31, 170), (4, 12): (4, 30, 170), (4, 13): (4, 29, 170),
        (4, 14): (5, 30, 170),
        (5, 8): (10, 21, -150), (5, 9): (10, 21, -150), (5, 10): (9, 28, -150),
        (5, 11): (5, 6, -160), (5, 12): (5, 7, -160), (5, 13): (5, 7, -160),
        (5, 14): (5, 7, -160),
        (8, 5): (5, 22, -100), (8, 2): (4, 15, -100), (8, 3): (5, 9, -95),
        (8, 4): (5, 8, -95),
        (8, 11): (10, 20, -100), (8, 8): (8, 28, -100), (8, 9): (5, 28, -105),
        (8, 10): (3, 27, -110),
    })

# The bare body: standing, bending down, further down, hurt, hurt again
NOVICE_HANDS = (
    ((3, 28, 100), (6, 37, 130), (13, 44, 160), (3, 24, 100), (3, 24, 100)),
    ((5, 35, 100), (4, 37, 120), (4, 38, 150), (3, 23, 100), (3, 23, 100)),
)


JOB_BODIES = {
    "novice": lambda: base_bodies(source("base"), NOVICE_HANDS),
    "swordman": lambda: job_bodies(source("swordman"), **SWORDMAN),
    "mage": lambda: job_bodies(source("mage"), **MAGE),
    "archer": lambda: job_bodies(source("archer"), **ARCHER),
    "knight": lambda: job_bodies(source("knight"), **KNIGHT),
    "wizard": lambda: job_bodies(source("wizard"), **WIZARD),
    "hunter": lambda: job_bodies(source("hunter"), **HUNTER),
    "acolyte": lambda: job_bodies(source("acolyte"), **ACOLYTE),
    "merchant": lambda: job_bodies(source("merchant"), **MERCHANT),
    "thief": lambda: job_bodies(source("thief"), **THIEF),
    "priest": lambda: job_bodies(source("priest"), **PRIEST),
    "blacksmith": lambda: job_bodies(source("blacksmith"), **BLACKSMITH),
    "assassin": lambda: job_bodies(source("assassin"), **ASSASSIN),
}


# ------------------------------------------------------------------------------
# What is written
# ------------------------------------------------------------------------------
def review(job, sheet):
    """The hurt and attacking frames of both sides, with a cross on every
    neck found and a line from every hand along the weapon, for looking them
    over. Two lines a side: hurt, swing and cast, then thrust and shot."""
    size = FRAME * 2
    runs = {"hurt": (0, HURT_COLUMN, 3)}
    runs.update({attack: (band, column, 8) for attack, band, column in ATTACKS})
    lines = [(row, names) for row in (0, 3)
             for names in (("hurt", "swing", "cast"), ("thrust", "shoot"))]
    picture = np.zeros((len(lines) * size, 19 * size, 4), np.uint8)
    picture[:, :] = (90, 110, 130, 255)
    for line, (row, names) in enumerate(lines):
        at = 0
        for name in names:
            band, first_column, count = runs[name]
            for i in range(count):
                column, sheet_row = first_column + i, row + band * ROWS
                frame = sheet[sheet_row * size:(sheet_row + 1) * size,
                              column * size:(column + 1) * size]
                target = picture[line * size:(line + 1) * size, at * size:(at + 1) * size]
                at += 1
                target[frame[:, :, 3] > 0] = frame[frame[:, :, 3] > 0]
                target[:, 0] = (0, 0, 0, 255)
                for mark_column, mark_row, x, y in job.marks:
                    if (mark_column, mark_row) == (column, sheet_row):
                        px, py = int(x * 2), int(y * 2)
                        target[py - 1:py + 1, max(px - 6, 0):px + 8] = (0, 255, 0, 255)
                        target[max(py - 7, 0):py + 7, px:px + 2] = (0, 255, 0, 255)
                hand_x, hand_y, angle = job.holds[(name, row)][i]
                for step in range(40):
                    x = int(hand_x + np.cos(np.radians(angle)) * step)
                    y = int(hand_y + np.sin(np.radians(angle)) * step)
                    if 0 <= x < size - 1 and 0 <= y < size - 1:
                        target[y:y + 2, x:x + 2] = ((255, 255, 0, 255) if step < 4
                                                    else (255, 0, 0, 255))
    Image.fromarray(picture).save("review_%s.png" % job.name)


def holds_text(jobs):
    """job_holds.h: the hands of every job, as a table for weapon.c."""
    def sides(job, run, indent):
        # The rows facing the screen share their frames, and so do the two
        # facing away. Three hands to a line.
        text = "{\n"
        for row in (0, 3):
            hands = ["{%g, %g, %g}" % hand for hand in job.holds[(run, row)]]
            lines = [", ".join(hands[i:i + 3]) for i in range(0, len(hands), 3)]
            text += indent + "{" + (",\n " + indent).join(lines) + "},\n"
        return text + indent[:-4] + "}"

    lines = [
        "// Written by tools/make_job_sheets.py: change the hands there, not here.",
        "//",
        "// Where the hand that holds the weapon is in the hurt and the attacking",
        "// frames of every job's sheet, and which way the weapon points there. For",
        "// each, the frames seen from the front and then those seen from behind.",
        "// Included by job.c only.",
        "",
        "static const WeaponHolds JOB_HOLDS[JOB_COUNT] = {",
    ]
    for job in jobs:
        lines.append("    [JOB_%s] = {" % job.name.upper())
        lines.append("        .hurt = %s," % sides(job, "hurt", " " * 12))
        lines.append("        .attack = {")
        for attack, _, _ in ATTACKS:
            lines.append("            [PLAYER_ATTACK_%s] = %s,"
                         % (attack.upper(), sides(job, attack, " " * 16)))
        lines.append("        },")
        lines.append("    },")
    lines.append("};")
    return "\n".join(lines) + "\n"


def main():
    heads_sheet = load(HEADS)
    head_rows = in_rows(find_sprites(heads_sheet, gap=1))
    heads = [cut(heads_sheet, head_rows[HAIR][d]) for d in range(5)]

    jobs = []
    for name, bodies in JOB_BODIES.items():
        job = Job(name, bodies(), heads)
        sheet = job.sheet()
        path = os.path.join(JOBS, name + ".png")
        Image.fromarray(sheet).save(path, optimize=True)
        print(path)
        if "--review" in sys.argv:
            review(job, sheet)
        jobs.append(job)

    with open(HOLDS, "w") as holds:
        holds.write(holds_text(jobs))
    print(HOLDS)


if __name__ == "__main__":
    main()
