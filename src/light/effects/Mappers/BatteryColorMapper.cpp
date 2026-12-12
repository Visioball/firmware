#include "BatteryColorMapper.h"
#include "configuration/config.h"

Color BatteryColorMapper::Map(const uint8_t percent)
{
    if (percent <= Config::Energy::EMPTY_BATTERY_PERCENT)
        return Config::Light::EMPTY_BATTERY_COLOR;
    else if (percent <= Config::Energy::LOW_BATTERY_PERCENT)
        return Config::Light::LOW_BATTERY_COLOR;
    else if (percent <= Config::Energy::MEDIUM_BATTERY_PERCENT)
        return Config::Light::MEDIUM_BATTERY_COLOR;
    else if (percent <= Config::Energy::HIGH_BATTERY_PERCENT)
        return Config::Light::HIGH_BATTERY_COLOR;
    else
        return Config::Light::FULL_BATTERY_COLOR;
}