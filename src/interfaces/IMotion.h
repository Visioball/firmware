#pragma once

struct MotionState;

class IMotion {
public:
  virtual ~IMotion() = default;
  virtual bool begin() = 0;
  virtual bool update() = 0;
  virtual const MotionState &state() const = 0;

  virtual bool clearMotionInterrupt() = 0;
};
