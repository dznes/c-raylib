#include "animation.h"

void Animation_Start(Animation *animation, const AnimationClip *clip){
  animation->clip = clip;
  animation->timer = 0;
  animation->frame = 0;
  animation->finished = false;
}

void Animation_Update(Animation *animation, float deltaTime){
  const AnimationClip *clip = animation->clip;

  // Nothing to advance: no clip yet, a clip that ended, or a still image
  if(clip == 0 || animation->finished || clip->frameDuration <= 0){
    return;
  }

  animation->timer += deltaTime;

  // A loop, not an if: a long game frame may skip several animation frames.
  // Subtracting keeps the leftover time, so the speed doesn't drift.
  while(animation->timer >= clip->frameDuration){
    animation->timer -= clip->frameDuration;
    animation->frame++;

    if(animation->frame >= clip->frameCount){
      if(clip->loops){
        animation->frame = 0;
      } else {
        animation->frame = clip->frameCount - 1;
        animation->finished = true;
        return;
      }
    }
  }
}

int Animation_Column(const Animation *animation){
  if(animation->clip == 0){
    return 0;
  }

  return animation->clip->firstColumn + animation->frame;
}
