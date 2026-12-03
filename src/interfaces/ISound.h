#pragma once

class ISound {
public:
  virtual ~ISound() = default;
  virtual bool update() = 0;
};
