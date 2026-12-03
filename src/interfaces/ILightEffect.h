#pragma once

class Spatial;
struct LED;
struct MotionState;

class ILightEffect {
public:
  virtual ~ILightEffect() = default;
  virtual bool update(LED &led, const Spatial &spatial, const MotionState &motion) const = 0;
};
