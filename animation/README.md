# Animation

Playback of sprite sheet animations, for every other program here: the
player in `../character`, the monster in `../monster`, the tileset game and
the map project compile it in.

- An `AnimationClip` describes a run of frames laid out side by side in a
  sheet: first column, frame count, seconds per frame, whether it loops.
  Declare it once and share it.
- An `Animation` is the playback of one clip: `Animation_Start`,
  `Animation_Update` once per game frame, then `Animation_Column` or
  `Animation_SourceFrame` for what to draw. `Animation_Progress` and
  `Animation_ReachedFrame` tie movement and one-off events to the playback.

See `animation.h`. `main.c` is a small program that shows two clips.

# Use

    #include "../animation/animation.h"

    cc main.c ... ../animation/animation.c ...
