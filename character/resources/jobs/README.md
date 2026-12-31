# Job sprite sheets

One picture per job, named after the job in lower case:

    novice.png  swordman.png  mage.png  archer.png  knight.png  wizard.png
    hunter.png  acolyte.png  merchant.png  thief.png  priest.png
    blacksmith.png  assassin.png

A job with no file here uses the player's own sheet,
`../assassin-walk.png`. Every job has one.

Every sheet has the layout of that one, and a second band of rows under
it:

- 5 rows, one per direction: down, down and sideways, sideways, up and
  sideways, up. Facing left is drawn mirrored.
- 28 columns, one per frame: 1 standing, 8 walking, 3 hurt, 8 attacking with
  a swing, 8 rolling.
- 5 more rows, the same directions again, with the other attacks: 8 frames
  of the thrust, 8 of the bow shot, 8 of the cast with a staff. The last 4
  columns are empty. The player's own sheet has no such band; a job's sheet
  may leave it out too, and the player then swings whatever its weapon.
- Every frame 192 x 192 pixels (the whole sheet 5376 x 1920), with the body
  where `assassin-walk.png` has it: standing and walking, the weapon is
  drawn at hand positions measured on that sheet (`weapon.c`).

A file that isn't 28 columns and 5 or 10 rows of square frames is not used;
the log says so. See `job.h`.

# The four attacks

The sword and the axe are swung, the dagger and the katar thrust, the bow is
shot and the staff cast with (`WeaponAttackKind` in `weapon.h`). Each job
has its own pictures of all four, picked from the attacks on its sheet of
bodies:

| Job        | Swing                              | Thrust                           | Bow shot                           | Cast                               |
|------------|------------------------------------|----------------------------------|------------------------------------|------------------------------------|
| novice     | bends down (it has no attack)      | the same                         | leans forward                      | the same                           |
| swordman   | both fists overhead, into a lunge  | arm up, then a lunge             | arm held out, the other drawn back | arm held up high, then a crouch    |
| mage       | arm held out, leaning far into it  | arm held out, upright            | arm held out, upright (no shot)    | fist held up, then a crouch        |
| archer     | arm up, down into a crouch         | fists at the chest, then a lunge | arm held out, the other drawn back | hands together at the chest        |
| knight     | arm up high, down into a crouch    | a charge, the cape flying        | arm held out (no shot)             | a turn under the cape              |
| wizard     | arm swept out to the side          | a step forward, the hand low     | arm held out ahead (no shot)       | arm raised high, then a crouch     |
| hunter     | standing ready, then arms wide     | arm up, then a lunge             | arm held out, the other drawn back | a crouch, then up tall             |
| acolyte    | fists back, overhead, into a lunge | arm up, down into a crouch       | arms spread wide (no shot)         | its prayer: hands up, down         |
| merchant   | both fists overhead, into a crouch | arm back to the side, a crouch   | its throw (no shot)                | its throw                          |
| thief      | arm up, down into a crouch         | arm drawn back, then forward     | arm held out, the other drawn back | arm pointing ahead, rising         |
| priest     | arm up, then a lunge               | fists at the chest, then a lunge | arm pointing at the target (no shot) | a hand overhead, then arms spread |
| blacksmith | arm raised high, into a lunge      | a punch                          | the punch held out (no shot)       | arm up, then down                  |
| assassin   | arm straight up, down into a crouch | a crouch, a lunge, the arm thrown up | a lunge, the arm held out (no shot) | a hand raised, two fingers up   |

The thief's, the archer's, the swordman's and the hunter's sheets of bodies
have a bow shot: the others use the nearest they have.

Seen from behind, the swordman's and the priest's sheets start their blows
with bodies that still face the screen, and the knight's has only the last
body of its blow. Those frames are the body standing, or for the knight
other bodies with the cape to the screen, in their place.

All are spread over 8 frames so that the blow lands, or the arrow or the
sphere leaves, on the fifth, where `player.c` has it. Where the weapon hand
is in every hurt and attacking frame, and which way the weapon points (for
a bow, where it aims; for a staff, where its stone is), is in
`../../job_holds.h`.

# Where the sheets come from

`tools/make_job_sheets.py` draws them, from the sheets of headless bodies in
`source/` and the heads in `../male-head.png`, the way `assassin-walk.png` is
put together. From the project directory (needs Pillow and numpy):

    python3 tools/make_job_sheets.py

It writes the thirteen sheets and `job_holds.h`: compile again after running it.

Every job but the novice has a sheet of bodies of its own, named
`<job>-male-job.png`; the novice's is `base-male-job.png`. The blacksmith's
has bodies drawn with a hammer in the hand: those are left out, the weapon
being drawn by the game.

The assassin's, `assassin-male-job.png`, is the sheet the player's own was
made from (`../male-assassin.png`): standing and walking the two look the
same. The blow of the player's own sheet is the assassin's thrust.

To add a job, put its sheet of bodies in `source/` and add it to `JOB_BODIES`
in the script, with where its hurt and attack frames are, and where the
weapon hand is in each of them (`attack_hands` where a body is used in two
attacks and held differently in each). A frame from another row of the
sheet is given as (row, column). Run it with `--review` to get
`review_<job>.png`: the hurt and attacking frames with a green cross on the
neck found on every body and a red line from the hand along the weapon.
Where the cross is not on the neck, give the neck by hand (`necks`): an arm
raised in front of the neck, or a fist above it, is what the search takes
for one.

Standing and walking, the head goes on the top of the body. That is not
always where it sits: a collar or a hood stands higher than the neck, and
seen from the side the neck may lean ahead of the shoulders. `heads` in a
job's entry moves the head of a direction (forward, down), in pixels of the
sheet of bodies; its `"actions"` moves it down in the hurt and attacking
frames. The body stays where it is, so the weapon stays in the hand.

What the sheets of bodies don't have is made up:

- Rolling is the sitting body turned around itself, as on the assassin's
  sheet.
- The novice is the bare body, `source/base-male-job.png`. It has no attack:
  bending down to pick something up stands in for all four, and its third
  hurt frame repeats the second.
- A job's attack has 4 to 9 pictures on its sheet of bodies; some are held
  for two frames to make 8.
- The sheets of bodies don't say where a body stands. A hurt or attacking
  body is put where its legs lie over those of the frame before, so a foot
  that stays on the ground stays where it is.
- Outlines of pure black, which some sheets of bodies have, are drawn in the
  dark of the other sheets' outlines.
