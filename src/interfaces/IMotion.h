#pragma once

class IMotion {
public:
  virtual ~IMotion() = default;
  virtual bool begin() = 0;
  virtual bool update() = 0;
};
