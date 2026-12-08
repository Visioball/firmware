# Light class diagram

This diagram shows the light subsystem, its direct dependencies, and the
callers that configure or update it. Motion and hardware classes are shown
only where they connect to the light subsystem. Method signatures are
abbreviated; consult the headers for exact C++ types and qualifiers.

```mermaid
classDiagram
    class Ball {
        +begin() bool
        +update() bool
    }
    class BleController {
        +applyConfiguration() void
        +updateConnection(now) void
    }
    class ILight {
        <<interface>>
        +update() bool
    }
    class Light {
        +begin(connectionAllowsLight) bool
        +update() bool
        +settings() LightSettings
        +setSettings(settings) bool
        +applyConnectionState(connectionAllowsLight) void
        +updateStatus(charging, now) void
        +clear() void
        +showStartupBatteryLevel(percent) bool
    }
    class LightSettings {
        +bool enabled
        +uint8_t intensity
        +uint8_t red
        +uint8_t green
        +uint8_t blue
        +LightEffectType effect
    }
    class LightEffectType {
        <<enumeration>>
        HorizontalSplit
        Solid
        LavaGlow
    }
    class LightEffectRegistry {
        +configure(settings) ILightEffect*
        +chargingEffect() ILightEffect&
        +updateStatus(charging, now) void
    }
    class ILightEffect {
        <<interface>>
        +update(led, spatial, motion) bool
    }
    class HorizontalSplit {
        +setTopColor(color) void
        +update(led, spatial, motion) bool
    }
    class Solid {
        +setColor(color) void
        +update(led, spatial, motion) bool
    }
    class LavaGlow {
        +setControls(x, y, z, time) void
        +setFrameTime(time) void
        +update(led, spatial, motion) bool
    }
    class ChargingFlow {
        +setFrameTime(time) void
        +setCharging(charging) void
        +setNfcIndicator(enabled) void
        +startupBatteryColor(ledId, percent, elapsed) Color
        +update(led, spatial, motion) bool
    }
    class LED {
        +size_t id
        +Vector3 position
        +bool hasPosition
        +Color color
    }
    class Color {
        +uint8_t red
        +uint8_t green
        +uint8_t blue
        +uint8_t white
    }
    class Vector3 {
        +float x
        +float y
        +float z
    }
    class ILightOutput {
        <<interface>>
        +clear() void
        +setBrightness(brightness) void
        +setPixel(index, color) void
        +show() void
    }
    class LEDOutput {
        +begin() void
        +clear() void
        +setBrightness(brightness) void
        +setPixel(index, color) void
        +show() void
    }
    class Adafruit_NeoPixel
    class IMotion {
        <<interface>>
        +begin() bool
        +update() bool
        +state() MotionState
        +clearMotionInterrupt() bool
    }
    class Motion
    class MotionState
    class Spatial {
        +getUpValue(position, value) bool
        +getWorldPosition(position, worldPosition) bool
        +isUpperHalf(position, upper) bool
    }
    class Orientation

    ILight <|.. Light
    ILightOutput <|.. LEDOutput
    ILightEffect <|.. HorizontalSplit
    ILightEffect <|.. Solid
    ILightEffect <|.. LavaGlow
    ILightEffect <|.. ChargingFlow
    IMotion <|.. Motion

    Ball --> ILight : updates
    BleController --> Light : configures
    Light *-- LightSettings
    Light *-- LightEffectRegistry
    Light *-- "72" LED
    Light --> ILightEffect : selected effect
    Light --> ILightOutput : renders through
    Light --> IMotion : reads state
    Light --> Spatial
    Light --> Vector3 : positions
    LightSettings --> LightEffectType
    LightEffectRegistry *-- HorizontalSplit
    LightEffectRegistry *-- Solid
    LightEffectRegistry *-- LavaGlow
    LightEffectRegistry *-- ChargingFlow
    LightEffectRegistry ..> LightSettings : configures from
    ILightEffect ..> LED : updates
    ILightEffect ..> Spatial
    ILightEffect ..> MotionState
    LED *-- Color
    LED *-- Vector3
    LEDOutput --> Adafruit_NeoPixel : drives
    Motion *-- MotionState
    Motion --> Orientation
    Spatial --> Orientation
```

`Light` owns the registry and LED array; it references the output, motion,
spatial data and positions supplied by the application. The selected effect
is a non-owning pointer to an effect in the registry. The 72 LEDs are the
maximum capacity, not necessarily the number in use. The startup battery
method is available only in Arduino builds.

In the BMI270 builds, `main` currently updates motion, sound and light
directly to measure the audio chain; the other build uses `Ball::update()`.
