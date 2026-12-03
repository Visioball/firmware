#pragma once

class IMotionInterrupt {
public:
  virtual ~IMotionInterrupt() = default;
  virtual bool clearMotionInterrupt() = 0;
};
