#pragma once

#include "interfaces/ILight.h"
#include "interfaces/IMotion.h"
#include "interfaces/ISound.h"

class Ball {
private:
  IMotion &motion_;
  ILight &light_;
  ISound &sound_;

public:
  Ball(IMotion &motion, ILight &light, ISound &sound);

  bool begin();
  bool update();
  bool updateMotion();
  bool updateOutputs();
};
