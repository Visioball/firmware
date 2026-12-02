#pragma once

class ILight {
public:
  virtual ~ILight() = default;
  virtual bool update() = 0;
};
