#include "Ball.h"

Ball::Ball(IMotion &motion, ILight &light, ISound &sound)
    : motion_(motion), light_(light), sound_(sound) {}

bool Ball::begin() { return motion_.begin(); }

bool Ball::update() {
  return updateMotion() && updateOutputs();
}

bool Ball::updateMotion() { return motion_.update(); }

bool Ball::updateOutputs() {
  const bool soundUpdated = sound_.update();
  const bool lightUpdated = light_.update();
  return lightUpdated && soundUpdated;
}
