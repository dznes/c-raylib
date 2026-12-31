# Job sprite sheets

Put one picture per job here, named after the job in lower case:

    novice.png  swordman.png  mage.png  archer.png  knight.png  wizard.png
    hunter.png  acolyte.png  merchant.png  thief.png

A job with no file here uses the player's own sheet,
`../assassin-walk.png`. There are sheets for the novice, acolyte, archer,
merchant, mage and thief; the swordman, knight, wizard and hunter have none
yet.

Every sheet has the layout of that one:

- 5 rows, one per direction: down, down and sideways, sideways, up and
  sideways, up. Facing left is drawn mirrored.
- 28 columns, one per frame: 1 standing, 8 walking, 3 hurt, 8 attacking,
  8 rolling.
- Every frame 192 x 192 pixels (the whole sheet 5376 x 960), with the body
  where `assassin-walk.png` has it: the weapon is drawn at hand positions
  measured on that sheet (`weapon.c`).

A file that doesn't divide into 28 x 5 equal frames is not used; the log
says so. See `job.h`.

# Where the sheets come from

`tools/make_job_sheets.py` draws them, from the sheets of headless bodies in
`source/` and the heads in `../male-head.png`, the way `assassin-walk.png` is
put together. From the project directory (needs Pillow and numpy):

    python3 tools/make_job_sheets.py

To add a job, put its sheet of bodies in `source/` and add it to `JOB_BODIES`
in the script, which says where the hurt and the attack frames are in it. Run
it with `--review` to get `review_<job>.png`, with a cross on the neck found
on every body: where the cross is not on the neck, give the neck by hand
(`necks`).

What the bodies have no pictures of is made up:

- Rolling is the sitting body turned around itself, as on the assassin's
  sheet.
- The novice is the bare body, `source/base-male-job.png`. It has no attack:
  bending down to pick something up stands in for it, and its third hurt
  frame repeats the second.
- A job's attack has as many pictures as its sheet of bodies has (5 to 8),
  spread over the 8 frames. The hands are not where the assassin's are in
  them, so the weapon, which follows the assassin's hands, is off the hand
  while these jobs attack.
