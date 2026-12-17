#include <cassert>
#include <cstring>
#include <initializer_list>

#include "configuration/RuntimeConfiguration.h"

int main() {
    ConfigurationParser parser;
    ConfigurationUpdate update;
    const auto parse = [&](const char* json) {
        return parser.parse(json, std::strlen(json), update);
    };

    assert(parse(R"({"configuration":{"light":{"effect":0}}})") == ConfigurationParseResult::Complete);
    assert(update.hasLightEffect && update.lightSettings.effect == LightEffectType::HorizontalSplit);
    assert(parse(R"({"configuration":{"light":{"effect":1,"color":{"r":255,"g":0,"b":42}},"audio":{"volume":50}}})") ==
           ConfigurationParseResult::Complete);
    assert(update.hasLightEffect && update.lightSettings.effect == LightEffectType::Solid);
    assert(update.hasLightColor && update.lightSettings.red == 255 && update.lightSettings.blue == 42);
    assert(update.hasVolume && update.volume == 50);
    assert(parse(R"({"configuration":{"light":{"effect":2}}})") == ConfigurationParseResult::Complete);
    assert(update.lightSettings.effect == LightEffectType::LavaGlow);
    for (const char* invalid : {
             R"({"configuration":{"light":{"effect":3}}})",
             R"({"configuration":{"light":{"effect":-1}}})",
             R"({"configuration":{"light":{"effect":"1"}}})",
             R"({"configuration":{"light":{"effect":true}}})",
             R"({"configuration":{"light":{"effect":1.5}}})"}) {
        assert(parse(invalid) == ConfigurationParseResult::Invalid);
        assert(update.lightSettings.effect == LightEffectType::LavaGlow);
    }
    assert(parse(R"({"configuration":{"ota":{"enabled":true}}})") == ConfigurationParseResult::Complete);
    assert(update.hasOtaEnabled && update.otaEnabled);
    assert(parse(R"({"configuration":{"ota":{"enabled":false},"audio":{"volume":20}}})") ==
           ConfigurationParseResult::Complete);
    assert(update.hasOtaEnabled && !update.otaEnabled && update.hasVolume);
    for (const char* invalid : {
             R"({"configuration":{"ota":{"enabled":1}}})",
             R"({"configuration":{"ota":{"enabled":"true"}}})",
             R"({"configuration":{"ota":{}}})"}) {
        assert(parse(invalid) == ConfigurationParseResult::Invalid);
        assert(update.hasOtaEnabled && !update.otaEnabled && update.hasVolume);
    }
}
