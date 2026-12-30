#ifndef ANIMATION_H
#define ANIMATION_H

#include <stdbool.h>

#include "raylib.h"

// A run of frames laid out side by side in one row of a sprite sheet.
// Describes the animation only; declare it once and share it.
typedef struct {
  int firstColumn;     // sheet column of the first frame
  int frameCount;
  float frameDuration; // seconds each frame stays on screen
  bool loops;          // false = stop on the last frame
} AnimationClip;

// Playback state of one clip. Each animated thing owns one.
// Only picks the frame: the owner keeps the texture and draws it.
typedef struct {
  const AnimationClip *clip;
  float timer;   // seconds spent on the current frame
  int frame;     // 0 .. frameCount - 1, relative to the clip
  bool finished; // true once a non-looping clip reached its last frame's end
} Animation;

// Plays clip from its first frame. Also restarts a clip already playing.
void Animation_Start(Animation *animation, const AnimationClip *clip);

// Advances the playback. Call once per game frame, e.g. with GetFrameTime().
void Animation_Update(Animation *animation, float deltaTime);

// Sheet column of the frame to draw.
int Animation_Column(const Animation *animation);

// How much of the clip has played: 0 (just started) .. 1 (over), counting
// the time spent on the current frame. For moving something along with a
// clip that plays once, so that it arrives exactly when the clip ends. A
// still picture is always at 0.
float Animation_Progress(const Animation *animation);

// True if the playback got to frame (0 = the clip's first) since it was on
// frameBefore: read animation->frame into frameBefore, call
// Animation_Update, then ask. True on one game frame only, even if a long
// game frame skips past the frame: for something that happens once at a
// point of a clip, like the blow of an attack.
bool Animation_ReachedFrame(const Animation *animation, int frameBefore,
                            int frame);

// The part of a sprite sheet to draw now, for a sheet of frames frameWidth x
// frameHeight pixels with one clip frame per column: the current column of
// the row given. side is 1 for the frame as it is in the sheet and -1 for
// its mirror image (a negative width, as DrawTexturePro takes it).
Rectangle Animation_SourceFrame(const Animation *animation, float frameWidth,
                                float frameHeight, int row, int side);

#endif // !ANIMATION_H
