#include "StartupBatteryEffect.h"
#include "Mappers/BatteryColorMapper.h"
#include "configuration/config.h"

bool StartupBatteryEffect::start(uint8_t percent, uint32_t now)
{
  if (percent > 100) return false;
  critical_ = percent <= Config::Energy::EMPTY_BATTERY_PERCENT;

  baseColor_ = BatteryColorMapper::Map(percent);
  startedAt_ = now;
  active_ = true;
  setFrameTime(now);
  return true;
}

void StartupBatteryEffect::setFrameTime(uint32_t now)
{
  if (!active_) return;
  
  const uint32_t elapsedMs = now - startedAt_;
  color_ ={};
  if (elapsedMs >= DURATION_MS)
  {
    active_ = false;
    color_ = {};
    return;
  }

  if (critical_)
  {
    color_ = (elapsedMs % 500 < 250) ? baseColor_ : Color{}; //Red-> on for 250ms, off for 250ms (fast flashing)
    return;
  }
  //Else-> Standard fading effect
  const uint32_t position = elapsedMs % 1000;
  const float phase = static_cast<float>(position <= 500 ? position : 1000 - position) / 500.0f;
  const float brightness = phase * phase * (3.0f - 2.0f * phase);

  color_ = baseColor_;
  color_.red = static_cast<uint8_t>(color_.red * brightness + 0.5f);
  color_.green = static_cast<uint8_t>(color_.green * brightness + 0.5f);
}
