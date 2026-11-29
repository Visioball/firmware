#include "Ball.h"


Ball::Ball(Motion &motion, Light &light, IActuator &sound) //ctor
    : motion_(motion), light_(light), sound_(sound) {}

bool Ball::begin() { return motion_.begin(); } //start de motion sensor

bool Ball::update() {
  return updateMotion() && updateActuators();
}

bool Ball::updateMotion() { return motion_.update(); }

bool Ball::updateActuators() {
  const bool soundUpdated = sound_.update();
  const bool lightUpdated = light_.update();
  return lightUpdated && soundUpdated;
}

Motion &Ball::motion() { return motion_; }
