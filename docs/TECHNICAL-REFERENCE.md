# Visioball: technical reference

For an accessible introduction and upload instructions, see the
[README](../README.md). Paths such as `src/` and `platformio.ini` refer to
the firmware project root, not the `docs/` folder.

Visioball is an innovative ball for blind and visually impaired users, developed for Koninklijke Visio.

The ball contains a gyroscope, electronics, rechargeable batteries, and six speakers. It produces sound both while rolling and while stationary.

The sound is designed to help users locate the ball and provide feedback about its speed and direction of movement.

## Choosing a board

The board is selected with the PlatformIO environment, defined in
`platformio.ini`:

- Terminal: `pio run -e esp32-s3-devkitc1-n16r2`,
  `pio run -e seeed_xiao_esp32s3` or
  `pio run -e esp32-s3-devkitc1-n32r16`, with `-t upload` to flash. For
  DevKit OTA, use `esp32-s3-devkitc1-n32r16-ota`.
- VS Code: use the PlatformIO environment switcher in the status bar
  (the folder icon with the env name) to pick the board for build,
  upload and monitor.

Startup messages are printed at 115200 baud. Once startup completes, project
serial logging is off by default. Send `L` in the serial monitor to switch it
on or off; each command prints a confirmation. Startup messages are not
replayed, and logging returns to its default after a restart or deep-sleep
wake. On BMI270 builds `P` separately toggles the periodic benchmark.
The deep-sleep announcement is visible only while logging is enabled.

On BMI270 builds, send `T` to run a one-shot three-second chain benchmark.
It prints even when normal logging is off. Connect the app and enable audio
first; otherwise the audio measurement has no samples. The report includes
update rate, motion processing, audio-control update, actuator/LED-send time,
and motion-start to DSP and I2S-write timing. Audio blocks use the latest
motion update, so not every motion update produces a separate audio sample.
The same measurement reports update interval, BMI270 gyro data-ready status
immediately before each sensor read, completed audio write attempts and
failures, render-deadline misses, audio-render lock contention, and BLE
connection/disconnection events during the window. Gyro status requires an
extra SPI read only during the test, so the benchmark itself affects timing;
a sample can arrive between the status check and the data read. Data-ready
does not reveal how many samples were overwritten between reads.
Render-deadline misses compare render computation time with the nominal
block duration; they are not actual I2S underrun or audible dropout counts.
BLE radio packet loss is not exposed by this measurement.
I2S write completion does not mean sound has reached the speaker; LED send
completion excludes the LED latch delay. The sensor's internal sampling/filter
latency is also not included, and the reported update rate does not guarantee
a fresh sensor sample on every iteration. Hardware instrumentation is needed
for true movement-to-light and movement-to-sound latency. The older `P`
interrupt-latency figures do not apply on the DevKit, where INT1 is reserved
for motion wake.

The BMI270 system task delay is set to 1 ms in `Config::System::TASK_DELAY_MS`
(previously 5 ms); changing it requires a firmware rebuild. The complete
update cycle also includes sensor processing, LED transmission and scheduling.

All three board profiles are stored in `boards/`. The N16R2 and XIAO profiles
match the installed pioarduino platform 55.3.311 profiles; local profiles take
precedence over platform profiles and must be reviewed when upgrading the
platform. Project-specific pin assignments remain in `src/configuration/config.h`.

## Build configurations

All three boards use the same model in `src/` and the same `src/main.cpp`:

- `esp32-s3-devkitc1-n16r2`: the MPU9250 LED demo. Audio and BLE are
  disabled on this board; a stub actuator reports sound updates as
  successful.
- `seeed_xiao_esp32s3`: the BMI270 LED demo with audio and BLE
  (`-DVISIOBALL_BMI270`). Upload the audio files to LittleFS with
  `pio run -e seeed_xiao_esp32s3 -t uploadfs` before starting the firmware.
- `esp32-s3-devkitc1-n32r16`: the ESP32-S3-DevKitC-1 v1.1 BMI270, audio and
  BLE build. GPIO 40 drives all 72 LEDs. GPIO 39 can optionally drive LEDs
  37-72 by enabling `Config::Light::SECOND_OUTPUT_ENABLED` and rebuilding.
  Upload the audio files to LittleFS with
  `pio run -e esp32-s3-devkitc1-n32r16 -t uploadfs`.
  This board uses `partitions-n32r16.csv` for the larger audio filesystem.
  Flash the firmware and its partition table before uploading LittleFS. The
  full WAV in `data/` does not fit the XIAO's smaller filesystem.
  Its custom PlatformIO board profile is `esp32-s3-devkitc1-n32r16`
  (32 MB octal flash, 16 MB octal PSRAM). The serial monitor uses the
  board's USB/UART connector at 115200 baud.

### Local DevKit OTA

The DevKit starts the `VISIOBALL_OTA` Wi-Fi access point while GPIO 8 detects
charger input. The app can also enable or disable it over BLE, including on
battery, via `{"configuration":{"ota":{"enabled":true}}}` or `false`. The
manual choice lasts until reboot; at reboot automatic charger control resumes.
The read-only OTA status characteristic
`a1b2c3d4-1111-2222-3333-abcdefabcdf2` contains one byte: `0` off, `1` active.
The app checks that status rather than treating a BLE write as confirmation.
Connect the PC to that network, then upload firmware with
`pio run -e esp32-s3-devkitc1-n32r16-ota -t upload`. Upload the LittleFS image
with `pio run -e esp32-s3-devkitc1-n32r16-ota -t uploadfsota`. The access point
uses `192.168.4.1`. In automatic mode it remains available for 60 seconds after
charger input is removed; manual mode remains active until turned off or reboot.

The first install of the new partition table must be done over USB. The
partition table provides two OTA firmware slots; startup verification enables
rollback if a new firmware image fails to boot. Filesystem images are written
in place and do not have rollback, so do not disconnect power during a
filesystem upload. The temporary access point has no Wi-Fi password and is
also available on battery when enabled manually. Use only in a trusted location.

The MPU9250 DevKit uses the 18-position test mapping; the XIAO and BMI270
DevKit v1.1 use the 72-position Fusion mapping below. All builds continuously
show `HorizontalSplit`, with a smoothstep fade only just above the horizontal
boundary (world heights 0 to +0.15 on the unit sphere). The lower half stays
completely off. The number of LEDs in this narrow transition depends on their
positions and orientation. BLE can change the BMI270 builds' color, brightness
and enabled state.
The light output scales the requested intensity (0-255) to a maximum brightness
of 100/255 on every board, regardless of its source. BLE status reports the
requested intensity, so 100% in the app corresponds to the safe maximum.
The BMI270 builds switch the light off after a deliberate BLE disconnect and
restore the configured light status on connection. On unexpected connection
loss, the current light and audio settings are retained while advertising
continues for reconnection.

The BMI270 builds start with audio muted and BLE available. Write the text
`PLAY` to the BLE command characteristic to enable audio, or `PAUSE` to mute
it again. The initial volume is 1%; volume and audio mode changes via BLE or
serial do not unmute it. A deliberate disconnect pauses audio; unexpected loss
does not. Audio and I2S tasks continue while the device is awake.
Tap gesture controls are not used.

`Config::Sound::OUTPUT_GAIN` in `src/configuration/config.h` applies digital
gain to every sound mode at all app volume levels. The default 1.995 is +6 dB;
set it to 1.0 for no extra gain and rebuild. Samples are capped at the 16-bit
output limits, so loud material can clip and distort. Digital gain cannot
exceed the amplifier's physical output limit. Start at a low app volume when
testing.

In WAV mode, the motion engine estimates rolling speed from the gyroscope
component perpendicular to gravity. The WAV always plays forwards: below
0.4 rad/s it plays at normal speed, then accelerates linearly up to 2x at
24 rad/s. Assuming a 25 cm diameter ball rolling without slipping, this
corresponds to approximately 0.05-3 m/s. The 3 m/s limit is a tuning estimate
for a gym floor, not a measured maximum; faster motion remains capped at 2x.
The BMI270 gyroscope is configured for +/-2000 degrees/s per axis (approximately
4.36 m/s for a 25 cm ball rotating around one sensor axis).
The speed estimate is smoothed and depends on a valid orientation; it does not
distinguish rolling from other horizontal rotations or detect slipping.
Playback uses resampling,
so pitch rises with speed. WAV delay and bitcrusher effects are disabled.

For example, in nRF Connect connect to `Visioball`, find service
`4fafc201-1fb5-459e-8fcc-c5c9c331914b`, and write `PLAY` or `PAUSE` as text
to characteristic `beb5483e-36e1-4688-b7f5-ea07361b26a8`.

The XIAO LED data pin is D5, the BMI270 uses SPI and INT1, and I2S uses
BCK D1, WS D0 and DATA D2. See `src/configuration/config.h` for pin
definitions; the BLE JSON protocol is implemented in
`src/configuration/RuntimeConfiguration.cpp` and `src/connections/ble.cpp`.
The audio output duplicates mono over I2S stereo; it is not a
six-channel driver.

### ESP32-S3-DevKitC-1 v1.1 pinout

Select the `esp32-s3-devkitc1-n32r16` PlatformIO environment. The firmware uses
the Fusion 72-LED position map. GPIO 40 sends LEDs 1-72; GPIO 39 is disabled by
default and can send a duplicate of LEDs 37-72:

| ESP32-S3 pin | Component | Component pin | Note |
|---|---|---|---|
| 5V (VIN) | Protected battery / HW-373 B+ | B+ | Verify supply voltage against the board input specification |
| GND | Protected battery / HW-373 B- | B- | Common ground |
| 3V3 | BMI270 | VCC / VIN | Sensor supply |
| GPIO 4 | MAX98357A | SD | LOW while muted; HIGH while BLE playback is enabled |
| GPIO 5 | MAX98357A | DIN | I2S data |
| GPIO 6 | MAX98357A | BCLK | I2S bit clock |
| GPIO 7 | MAX98357A | LRC | I2S word select |
| GPIO 15 | LED/audio load MOSFET | Gate | Active-low shared power enable; LOW when LEDs or nonzero-volume audio are active, HIGH/off in deep sleep |
| GPIO 16 | Reserved | - | Planned separate LED MOSFET control |
| GPIO 10 | BMI270 | CS / CSB | SPI chip select |
| GPIO 11 | BMI270 | SDA / MOSI | SPI MOSI |
| GPIO 12 | BMI270 | SCL / SCK | SPI clock |
| GPIO 13 | BMI270 | SDO / MISO | SPI MISO |
| GPIO 14 | BMI270 | INT1 | Active-high any-motion interrupt |
| GPIO 9 (D9) | Battery divider | 47 kΩ from battery/VBAT, 100 kΩ to GND | ADC; 100 nF from ADC node to GND recommended for stability |
| GPIO 8 | HW-373 VIN divider | 470 kΩ from VIN, 470 kΩ to GND | Digital VIN-presence detection, not a charge-current measurement |
| GPIO 40 | SK6812 LED 1 | DIN | Add 330-470 ohm series resistor near first LED |
| GPIO 39 | SK6812 LED 37 (optional split wiring) | DIN | Enable second output in config; add 330-470 ohm series resistor |

The DevKit enters deep sleep after 60 seconds without BMI270 INT1 motion when
disconnected deliberately, or after ten consecutive minutes without motion
after an unexpected loss. Motion resets the timer and wakes the ESP32 via
GPIO 14; before sleep, BMI270 Any-Motion and Significant-Motion are mapped to
INT1, the accelerometer uses its power-optimized 25 Hz mode, and the gyroscope
is disabled. The BMI270 must remain powered during sleep. Wake restarts the
firmware, including sensor calibration and BLE initialization. The XIAO and
MPU9250 builds do not use this deep-sleep policy. Change the timeouts in the
`Energy` section of `src/configuration/config.h` and rebuild the firmware;
`config.json` is a documentation-only snapshot and is not loaded by the
firmware; update it when changing `config.h`.

The app sends `DISCONNECT` before a deliberate disconnect; a disconnect without
that command is treated as unexpected. If a disconnect attempt fails while
still connected, `CANCEL_DISCONNECT` clears the pending intention. Update both
app and firmware for this distinction. Automatic reconnection requires the
app to be running and is subject to OS and browser background restrictions.

For a single 72-LED chain, connect GPIO 40 to LED 1 and leave GPIO 39
unconnected. For two 36-LED strings, set `Config::Light::SECOND_OUTPUT_ENABLED`
to `true`, rebuild and flash the firmware, then connect GPIO 40 to LED 1 and
GPIO 39 to LED 37. GPIO 40 still sends all 72 positions. Do not connect GPIO 39
to LED 37 when LED 36's output is connected to LED 37's input: each LED data
input must have only one driver. Separate strings do not increase the available
power by themselves; size the power supply and wiring for the total LED load.
The optional outputs are sent sequentially, not in parallel. A 72-pixel GRB
frame at 800 kHz alone takes about 2.16 ms on the wire, excluding overhead.

The system task samples motion and publishes the latest audio controls before
updating the LEDs; the separate audio task can render while LEDs are sent.
`Config::Motion::ANGULAR_SMOOTHING` controls filtering of angular speed
inputs, and `ROLLING_SMOOTHING` controls the shared rolling-speed input. Values
near 1 react faster but can be noisier; 0.3 restores the previous filtering.
These settings do not change the orientation filter used for the LEDs.

Power distribution as provided: battery/HW-373 B+ to the ESP32-S3 5V/VIN,
MAX98357A VIN and both LED-string VDD/5V pins; battery/HW-373 B- to ESP32-S3,
MAX98357A, BMI270 and both LED-string grounds. Leave HW-373 OUT+ and OUT-
unconnected. Use suitably thick power wires for the LED strings, a 470-1000 uF
capacitor near the LEDs, and a 100-470 uF capacitor near the amplifier. Keep
the grounds common.

**Power check:** a protected single-cell battery supplies about 3.3-4.2 V; it
does not provide regulated 5 V. Do not assume that connecting it directly to
the DevKit's 5V/VIN pin or to 5 V LED strips supplies the required voltage.
Confirm the exact board and component input ranges, and add an appropriately
rated boost/regulator if 5 V is required. Also verify the 3.3 V LED data signal
is accepted by the SK6812 strips at their supply voltage; use a suitable logic
level shifter if required.

### BLE communication protocol

The common UUIDs and status encoding are defined in
`src/connections/CommunicationProtocol.h`. The status characteristic
`a1b2c3d4-1111-2222-3333-abcdefabcdf0` is readable and notifies when its
value changes. Version 2 contains six bytes, so it fits the minimum BLE MTU:

| Byte | Meaning |
|---|---|
| 0 | Protocol version: `2` |
| 1 | Flags: bit 0 configured light enabled, bit 1 audio playing, bit 2 battery level available, bit 3 charging state available, bit 4 charging |
| 2 | Configured light intensity, 0–255 |
| 3 | Audio master volume, 0–100 |
| 4 | Battery percentage, 0–100, valid only if bit 2 is set |
| 5 | Active audio catalog index; `255` means no loaded/active selection |

Light settings use the same JSON configuration envelope as audio. For example,
`{"configuration":{"light":{"effect":1,"color":{"r":255,"g":0,"b":0}}}}`
selects Solid and sets red. Effect values are `0` HorizontalSplit, `1` Solid,
and `2` LavaGlow; other values are rejected. Effect, color, status, and intensity
can also be sent independently. HorizontalSplit uses the selected color for
the upper half, Solid uses it throughout, and LavaGlow uses its own colors.
Charging and the startup indication temporarily override the selected effect.
The status characteristic does not report effect or color; a successful BLE
write does not confirm that an older firmware applied them.

The read-only audio catalog characteristic
`a1b2c3d4-1111-2222-3333-abcdefabcdf1` contains an ASCII JSON document, at most
512 bytes. Clients must read the complete value (GATT long read if needed):

```json
{"version":1,"modes":[{"index":0,"name":"Musicbox","type":"sf2"},{"index":1,"name":"Piano","type":"sf2"},{"index":2,"name":"Xylophone","type":"sf2"},{"index":3,"name":"Fireball","type":"wav"},{"index":4,"name":"Synth","type":"synth"}]}
```

The catalog is scanned from LittleFS at startup: SF2 files alphabetically,
then WAV files alphabetically, then Synth. Names omit the extension.
Indices are session-local; reread the catalog after every connection rather
than hardcoding them. The current N32R16 `data/` directory contains exactly
these four files. Source originals remain in `assets/`.

Write `MODE:<index>` as text to the command characteristic, using an index
from the catalog (0-24). The audio engine loads the selected file and updates
status byte 5 only after success. On load failure it logs the error and reports
`255`; invalid indices are rejected without changing the existing selection.
The app waits up to 15 seconds for the selected index before sending `PLAY`.
Selection itself does not unmute audio. `PAUSE` mutes playback; `VOL:0` through
`VOL:100` change master volume. The catalog transfers metadata, not audio.
`PING` is a no-op used for a BLE write-with-response connectivity check; its
GATT response confirms the write, not a separate firmware-level response or
the ball's location. The radar starts and stops checks as it opens and closes.
`PING_STOP` is accepted for compatibility and has no effect on the ball.
While a file is being loaded, the audio task streams silence. Only one
file-backed playback effect is kept in memory at a time, plus a dedicated
Xylophone SF2 for status sounds; switching WAV tracks restarts
the new track at its beginning, using the existing output sample rate.
SF2 playback chooses random notes in a low register at rest (roughly every
1.28-1.92 seconds). Rolling and estimated linear acceleration both increase
the number of strikes and their velocity; a new movement triggers a note
immediately. Lower rolling speeds have extra sensitivity: at 3 rad/s notes
follow roughly every 148-222 ms, and at 24 rad/s every 53-80 ms. Pitch rises
with rolling speed, not acceleration alone. Linear acceleration subtracts
estimated gravity, with a noise deadband and a short decay; it is an estimate
and may drift as the orientation estimate adjusts to sustained acceleration.
At higher speeds the rolling direction also shifts the random note range.
Direction is relative to the estimated orientation at startup and can drift.
The speed range for both SF2 and WAV is configured by `Config::Motion::MAX_ROLLING_SPEED`
in `config.h`; `ACCEL_DEADBAND` and `MAX_LINEAR_ACCEL` tune the shared
acceleration response.
If a WAV allocation fails, the serial log reports the required size, total
free PSRAM and largest contiguous PSRAM block. A large file needs a contiguous
block and at least 256 KB of PSRAM to remain free; free memory can be
fragmented even when its total is sufficient.

Status sounds use `/Xylophone.sf2` at a fixed 10% volume, independently of
playback volume and `PLAY`/`PAUSE`. Startup plays a rising welcome melody.
Connecting/disconnecting the charger plays a rising/falling three-note phrase;
Bluetooth connection/disconnection uses a distinct rising/falling two-note
phrase. Charger changes are debounced for 300 ms. Simultaneous events are
queued, and playback is temporarily softened while a status sound plays.
At 10% battery or lower (approximately 3.50 V), a short, lower three-note
warning repeats every 10 seconds. It stops while charging or when battery
readings are unavailable, and clears above 15%. A charger already connected
at startup does not produce an extra connection sound. Missing status SF2
data is logged and disables only the status sounds.

The app reads the catalog on native BLE and Web Bluetooth, and supports status
v1 for older devices, but file selection requires this catalog and status v2.
Update both the app and firmware; the old app cannot decode status v2.

Light enabled is the configured setting; a deliberate BLE disconnect can
temporarily turn the LEDs off. Audio playing is independent of volume, so
zero volume mutes without pausing playback. On the DevKit, battery percentage
is estimated from the single-cell battery voltage on GPIO 9 (D9) using the
47 kΩ/100 kΩ divider. The estimate uses a typical Li-ion voltage curve and is
approximate, especially under load. GPIO 8 reports whether HW-373 VIN is
present through its 470 kΩ/470 kΩ divider and continues to control OTA access
point availability; it does not determine the BLE charging status. Charging is
inferred from battery voltage: samples are taken once per minute, and charging
is confirmed after two consecutive intervals rising at least 15 mV/min. A
voltage of at least 4.18 V that remains below that rise rate for two intervals
is reported as full (not charging) and presented as 100%; full status clears
below 4.15 V. Charger connection sounds still follow GPIO 8. At startup or deep-sleep wake, all
72 LEDs show the measured battery level for five seconds while the system
task, Bluetooth and audio continue running. Levels 0–10% flash red twice per
second; 11–25% pulse orange, 26–50% yellow, 51–75% lime and 76–100% green,
each smoothly once per second. The indication overrides the selected light effect and
charging display until it ends, then normal light behavior resumes.
Unavailable battery readings skip this indication and log a warning.
While BLE is disconnected, the blue NFC indicator repeatedly moves along
zero-based LED indices 12-to-14, 17-to-15, 39-to-41 and 44-to-42. During
charging, a green glow continuously cycles in parallel along the one-based
LEDs 3-to-1, 7-to-9, 19-to-21 and 24-to-22; both effects remain visible while
charging and BLE is disconnected. The XIAO build does not report battery or charging status.
Existing JSON configuration and legacy battery commands remain unchanged.

The XIAO build addresses 72 LEDs as one string. Its position array contains
Fusion LED lens centers projected onto a unit sphere, in BMI270 sensor axes:
+X points toward the ESP and +Z toward top PCB 4. Indices 0-35 correspond to
B01-B36 and indices 36-71 to T01-T36. Confirm the sensor orientation and LED
wiring on hardware. On the DevKit v1.1, the output adapter sends indices 0-71 to
GPIO 40 and can duplicate indices 36-71 on GPIO 39 when enabled.
Power the LED strip from a separate 5 V supply and connect its ground to XIAO
ground.

## Hardware

- ESP32-S3-DevKitC-1-N16R2 with MPU9250 over I²C (test setup)
- Seeed XIAO ESP32S3 with BMI270 over SPI and I2S audio (test setup)
- ESP32-S3-DevKitC-1 v1.1 with BMI270 over SPI, MAX98357A I2S audio and two
  SK6812 strings (third build target; hardware wiring must be verified)
- 18 SK6812MINI-E addressable LEDs (DevKit test setup); the XIAO build supports
  72 LEDs in a 2-by-36 arrangement

## Structure

The architecture follows the main, light, motion and sound diagrams in
[class-diagrams](class-diagrams/). Hardware adapters, diagnostics and additional effects are retained
where the diagrams omit implementation details.

- `src/Ball.h` and `src/Ball.cpp`: the ball coordinating `IMotion`,
  `ILight` and `ISound`.
- `src/interfaces/`: motion, light, sound, effect and hardware interfaces.
- `src/light/`: `Light` (72 `LED`s), `LightSettings`,
  `Color`, `LightEffectType`, the `LEDOutput` adapter and the LED test mapping in
  `LEDPositions.h`; `LightEffectRegistry` and concrete effects (`Solid`,
  `HorizontalSplit`, `LavaGlow`, `ChargingFlow`, `StartupBatteryEffect`) live
  in `effects/`. The startup battery effect is a temporary override, not a
  user-selectable effect.
- `src/sound/`: the `Sound` engine (six `Speaker`s) with the
  `ISoundEffect` implementations `Beep`, `Synth`, `SoundFont` and `WAV`,
  plus the `I2sOutput` adapter. SoundFont, WAV and Synth each have their
  own `soundfont/`, `wav/` and `synth/` folders. This subsystem requires
  the ESP32 and is built for the BMI270 boards.
- `src/sound/dsp/`: the shared `DSP` class contains audio
  rendering and reusable filters; each effect keeps its own playback state.
- `src/motion/`: `Motion` derives and filters speed, direction and
  acceleration from `MotionSample`. Its `MotionState` snapshot, including
  validity flags and activity, is available to both light and sound effects.
  `Orientation` estimates the ball's rotation from the sensor data.
- `src/motion/sensors/`: `MPU9250Sensor` and `Bmi270Sensor` are the
  board-specific `IMotionSensor` adapters.
- `src/motion/spatial/`: `Vector3`, `Quaternion` and `Spatial` provide
  coordinate transformations and position queries; they do not choose
  light colours or sounds.
- `src/energy/`: `Energy` applies the connection and motion inactivity policy
  and can obtain a battery percentage from a `BatteryLevelMeter` implementation.
  A meter, if provided, must outlive the `Energy`
  instance; `getBatteryLevel` returns false without changing its output when
  a reading fails or is outside 0-100%.
  `getCachedBatteryLevel` keeps the latest result for ten seconds.
  On the DevKit v1.1 its inactivity policy enters deep sleep and uses BMI270
  INT1 as the wake source through `IMotion` and its sensor. The policy is not enabled
  on the other boards.
- `src/configuration/`, `src/connections/`, `src/debug/`: BLE JSON
  configuration, BLE transport and diagnostic logging. Motion logging is
  available on the MPU9250 board; BLE and detailed diagnostics use BMI270.
  The shared serial logging controls live in `src/debug/SerialLogging.h`;
  subsystem-specific error messages and measurement collection stay close to
  the code they describe.
  `BleController` in the existing `ble.h`/`ble.cpp` applies received settings,
  builds device status and publishes the audio catalog.
- `Light` owns its settings and effect registry, renders the selected
  `ILightEffect` through an `ILightOutput`, and temporarily overrides the
  selected effect while charging. It also supplies the startup battery display.
  The LED positions passed to `Light` must outlive it.
  `Sound::begin()` owns filesystem/audio
  initialization, soundfont scanning and status-sound startup.
- `LEDOutput::begin()` initializes and clears the configured LED strips;
  `Sound::updateMotion()` reports unavailable motion values used by audio.
- `src/main.cpp`: initializes the board-specific hardware and connects a
  shared `Orientation` to `Motion` and `Spatial`, and implementations of
  `IMotion`, `ILight` and `ISound` to `Ball`. It retains startup order, interrupt/task
  wiring and the runtime coordination of the existing classes. On BMI270 builds,
  it updates motion, feeds the motion state to sound, then updates sound and light
  directly so the audio-chain timings can be measured between those steps.
- `test/architecture/`: hardware-independent C++ checks with fake
  output, sensor, motion, light and sound.

The per-board source selection is done with `build_src_filter` in
`platformio.ini`; headers shared by all boards must stay free of
board-specific dependencies.

`Ball` holds references to `IMotion`, `ILight`, and `ISound`. Its
`update()` reads motion and then updates sound and light. `Light` contains up
to **72 LEDs**, and `Sound` contains six speakers. The MPU9250 DevKit firmware
configures the 18-LED test setup. It starts with `HorizontalSplit` (upper half
on) using the default color and intensity from `LightSettings`. On the MPU9250
DevKit sound remains disabled.

The test mapping is in `src/light/LEDPositions.h`. LEDs 1-9 are on
the lower face and 10-18 are on the sensor face, following the photographed
arrow on each face; array indices are zero-based. The nine LEDs on each
triangular board are approximated as equally spaced around a circular ring on
a sphere, not measured physical coordinates. Sensor axes are +Y toward the
USB end, +Z toward the sensor face, and +X toward the right when viewing that
face with USB at the top. Confirm the wiring order and mapping on hardware
before relying on it.

## MPU9250 test (DevKit)

Connect MPU9250 SDA to GPIO16 and SCL to GPIO17, with suitable power, common
ground and I²C pull-up resistors, and the LED data line to GPIO18. The
firmware expects the sensor at I²C address 0x68. The firmware samples the IMU
approximately every 10 ms and prints
acceleration (g), gyroscope rotation rate (degrees per second), normalized
acceleration direction, and orientation quaternion every 250 ms at 115200
baud. Keep the ball still when starting to initialize its orientation.
`Motion` uses `Orientation` to integrate gyro rates and correct tilt using
acceleration near 1 g. `Spatial` reads the same `Orientation` for position
calculations. The quaternion rotates sensor-local coordinates to
world coordinates, where Z points up. Mount the sensor axes to match the
local coordinates used for LEDs and speakers.

This is a basic estimate, not a compass: yaw is arbitrary at startup and
drifts without a magnetometer. Acceleration during motion can also disturb the
tilt estimate. Orientation is unavailable until a usable acceleration sample
arrives, and is reinitialized after a sampling gap over 250 ms. Initialization
failure is reported over serial and stops sensor sampling. The existing
sensor adapter does not yet detect failed reads.
The MPU9250 DevKit uses the ESP32-S3 USB-Serial/JTAG connection for `Serial`;
the N32R16 build uses the USB/UART connector. Close the serial monitor before
uploading new firmware.

## Known limitations

- The test LED positions approximate the ball geometry; speaker positions are
  axis-based defaults. Spatial light effects need a valid orientation.
- The MPU9250 adapter needs reliable I2C read failure reporting. More robust
  sensor fusion is not implemented.
- On the MPU9250 DevKit no audio is produced. The audio output duplicates mono
  to both I2S channels; six discrete speaker channels still need a
  PCM1681-style driver.
- `LightEffectType` selects the registry's local effects; the BLE JSON
  protocol does not yet accept an effect selection. LavaGlow uses its own
  animated colors rather than the configured RGB color.
- Battery measurement is available on the DevKit build through its GPIO 9
  voltage divider. The XIAO build has no battery measurement connection.
  The DevKit infers charging status from the VBAT trend; GPIO 8 only indicates
  HW-373 VIN presence and controls OTA access point availability. See
  [Seeed's battery usage documentation](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#battery-usage).

The motion, light, and sound services must outlive the `Ball` that references
them. The shared `Orientation` must outlive both `Motion` and `Spatial`.
Output adapters must also outlive the actuator using them; `Light` owns its effects.
`update()` returns `false` when an effect or required data is unavailable.
Callers must report or handle that failure instead of treating it as a
successful update.

## Future architecture

The hardware-independent model and hardware adapters are a starting point for
clean architecture, not a complete implementation of it. As the project grows,
add input handling and scheduling in an application layer and keep injecting
the concrete hardware implementations at startup in `main.cpp`. Define
hardware geometry and ownership before implementing spatial effects.

## Tests

With a native C++ compiler, the model checks can be run without an ESP32:

```powershell
g++ -std=c++17 -Itest\architecture -Isrc test\architecture\main.cpp src\Ball.cpp src\energy\Energy.cpp src\light\Light.cpp src\light\LEDOutput.cpp (Get-ChildItem src\light\effects -Recurse -Filter *.cpp | ForEach-Object { $_.FullName }) src\motion\Motion.cpp src\motion\Orientation.cpp src\motion\spatial\Spatial.cpp -o architecture-tests.exe
.\architecture-tests.exe
```

The checks cover the startup battery display using explicit simulated times.

Firmware builds for all three boards are listed above. Device behavior, LED
wiring, audio playback and BLE should also be verified on the respective
hardware.