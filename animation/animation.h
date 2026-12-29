#ifndef ANIMATION_H
#define ANIMATION_H

#include <stdbool.h>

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

#endif // !ANIMATION_H
