#include "Ball.h"


Ball::Ball(IMotion &motion, ILight &light, ISound &sound)
    : motion_(motion), light_(light), sound_(sound) {}

bool Ball::begin() { return motion_.begin(); }

bool Ball::update() {
  if (!motion_.update()) {
    return false;
  }
  const bool lightUpdated = light_.update();
  const bool soundUpdated = sound_.update();
  return lightUpdated && soundUpdated;
}
