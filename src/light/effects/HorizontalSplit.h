#pragma once

#include "light/Color.h"
#include "interfaces/ILightEffect.h"

class HorizontalSplit : public ILightEffect {
public:
  HorizontalSplit(const Color &topColor = Color{},
                  const Color &bottomColor = Color{});
  void setTopColor(const Color &color) { topColor_ = color; }
  bool update(LED &led, const Spatial &spatial, const MotionState &motion) const override;

private:
  Color topColor_;
  Color bottomColor_;
};
