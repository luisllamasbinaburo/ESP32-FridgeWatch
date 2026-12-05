# ESP32-FridgeWatch

Stick an M5StickC Plus on the fridge door and find out who opens it, how often and for how long. A second M5Stack device anywhere in the house shows it live, and both start beeping if the door is left open.

<p align="center">
  <img src="docs/images/demo.gif" alt="An M5StickC Plus on the fridge door and an M5Stack Core2 next to it show the same screen: a fridge seen from above whose door swings open to 95 degrees, the word OPEN, a timer and a raid counter. The door closes, opens again and after 30 seconds both screens flash red with CLOSE IT!" width="760">
</p>

<p align="center">
  <img alt="Platform: ESP32" src="https://img.shields.io/badge/platform-ESP32-E7352C">
  <img alt="Device: M5StickC Plus" src="https://img.shields.io/badge/device-M5StickC%20Plus-FF6A13">
  <img alt="Framework: Arduino" src="https://img.shields.io/badge/framework-Arduino-00979D">
  <img alt="Radio: ESP-NOW" src="https://img.shields.io/badge/radio-ESP--NOW-5AAAFF">
  <img alt="License: AGPL-3.0" src="https://img.shields.io/badge/license-AGPL--3.0-blue">
</p>

A silly project with a serious bit of maths inside. There is no switch or magnet on the door: the stick works out the angle of the door from its own gyroscope, so it is stuck on with tape and that's it. It counts the "raids", times every one of them, and tells a second device over ESP-NOW, with no Wi-Fi network, router or broker involved. Leave the door open for 30 seconds and both devices flash red and beep until someone closes it.

## Features

- Door angle from the IMU, live on screen, with a fridge seen from above whose door swings as the real one does.
- Works whatever way the stick is stuck on the door: upright, sideways, crooked.
- Raid counter, open-time clock and the duration of the last raid.
- "Door left open" alarm after 30 seconds, on the sensor and on the monitor.
- ESP-NOW broadcast: nothing to configure, and any number of monitors can follow the same fridge.
- One sketch for both devices; the role is a line in `Config.h`.
- The monitor runs on any M5Stack with a screen and adapts the layout to portrait or landscape.
- A PC simulator that runs the same detector and screen code and generates the images of this README.

<p align="center">
  <img src="docs/images/states.png" alt="Four sensor screens: WAIT while calibrating, CLOSED with the last raid time and 2 raids, OPEN at 80 degrees for 6 seconds, and CLOSE IT! on a red background after 37 seconds" width="700">
</p>

## How it works

<p align="center">
  <img src="docs/images/how-it-works.svg" alt="Diagram: the accelerometer gives the up vector during calibration and the gyroscope minus its bias is projected onto it to get the door rate, which is integrated into the door angle. Above 12 degrees the door is open; below 4 degrees, or when it bumps into the frame, it is closed" width="760">
</p>

**The door turns around a vertical axis.** Hinges are vertical, so however the stick is stuck on the door, the rotation of the door is the part of the gyroscope reading along the vertical. And the vertical is easy to find: with the device at rest, the accelerometer reads 1 g pointing up. So the door rate is just a dot product, `rate = (gyro − bias) · up`, and the door angle is its integral over time.

**Calibration.** For 1.5 seconds after power on (door closed, please) the stick averages both sensors: the accelerometer gives the `up` vector and the gyroscope gives its bias, the small rotation it reads when nothing moves. If it moves during that time, it starts again.

**Drift.** Integrating a gyroscope always drifts. Two tricks keep it at bay: while the door is closed and still, whatever angle is left must be drift, so it relaxes to 0 with a 2 s time constant, and the gyro bias keeps being re-learnt slowly (it changes with temperature, and this lives on a fridge). While the door is open, a few degrees of drift in a minute do not matter.

**Open or closed.** Open above 12°, closed again below 4°. The gap (hysteresis) stops it from flickering around a single threshold. Also, when the door is swinging shut and the acceleration jumps away from 1 g, that is the door hitting the frame: it is closed, and the angle is reset to exactly 0. Bumps while the door swings open (the pull, the centripetal acceleration) are ignored.

**The radio.** The sensor sends a 20-byte packet by ESP-NOW broadcast: every 100 ms while the door is open or moving, once a second otherwise, and at once on every change. The monitor checks a "magic" header to ignore other ESP-NOW traffic, keeps the clock running between packets, and shows *NO SIGNAL* if nothing arrives for 3.5 s. More about ESP-NOW: [What is ESP-NOW and how to use it on an ESP32](https://www.luisllamas.es/en/what-is-esp-now-esp32/).

The detector (`DoorDetector`) and the screen (`Screen`) have no hardware code, which is what lets the simulator run them on a PC.

<p align="center">
  <img src="docs/images/monitor.png" alt="The monitor on a second M5StickC Plus in landscape: the fridge open at 101 degrees, OPEN, open for 00:13, 1 raid" width="420">
</p>

## Hardware

You need two ESP32 devices: a **sensor** with an IMU, and a **monitor** with a screen.

| Device | As sensor | As monitor | Notes |
|---|---|---|---|
| M5StickC Plus | 🟡 compiles, not tested on hardware | 🟡 compiles, not tested on hardware | Main target. The 2021 prototype of this project ran on it |
| M5StickC Plus2 | 🟡 compiles, not tested on hardware | 🟡 compiles, not tested on hardware | Same screen and IMU as the Plus |
| M5StickC | 🟡 compiles, not tested on hardware | 🟡 compiles, not tested on hardware | 80x160, smaller text |
| M5Stack Core2 | 🟡 compiles, not tested on hardware | 🟡 compiles, not tested on hardware | 320x240 |
| M5Stack CoreS3 | 🟡 compiles, not tested on hardware | 🟡 compiles, not tested on hardware | No physical buttons: the button functions are not available |
| M5Stack AtomS3 | 🟡 compiles, not tested on hardware | 🟡 compiles, not tested on hardware | 128x128, no buzzer |
| M5Stack Cardputer | ❌ no IMU | 🟡 compiles, not tested on hardware | |

It uses [M5Unified](https://github.com/m5stack/M5Unified), so the board is detected at run time and the same code runs on any of them. Since the detector only needs the vertical, the axes of the IMU do not matter: any board with an IMU should work as the sensor.

**Mounting the sensor.** Stick it on the outside of the door, the further from the hinges the better (the gyroscope reads the same anywhere on the door, but a bump is easier to feel at the handle side). Double-sided tape is enough. Power it with its own battery for a demo, or with a USB cable for longer.

## Controls

| Device | Input | Action |
|---|---|---|
| Sensor | Button A (front) | Calibrate again. Close the door first |
| Sensor | Button B (side) | Reset the raid counter |
| Monitor | Button A (front) | Silence the alarm until the door opens again |

## Getting started (Arduino IDE)

1. **ESP32 core.** In *File → Preferences → Additional boards manager URLs* add
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`,
   then install **esp32** by Espressif Systems from *Tools → Board → Boards Manager*. Built with version 4.0.0.
2. **Libraries.** From *Sketch → Include Library → Manage Libraries*, install:
   - **M5Unified** by M5Stack, 0.3.1 or later
   - **M5GFX** by M5Stack, 0.3.1 or later (normally installed with M5Unified)

   ESP-NOW and Wi-Fi come with the ESP32 core.
3. **Sensor.** Open `FridgeWatch/FridgeWatch.ino`. In `Config.h` leave `#define FRIDGE_ROLE FRIDGE_SENSOR`. Choose *Tools → Board → esp32 → M5StickCPlus*, select the port and upload.
4. **Monitor.** In `Config.h` change it to `#define FRIDGE_ROLE FRIDGE_MONITOR`, choose the board of the second device (for example *M5Core2*) and upload.
5. Stick the sensor on the door, close the door and press button A (or power it on) to calibrate. Then open the fridge.

With `arduino-cli`, the role can be passed without editing `Config.h`:

```bash
arduino-cli compile -b esp32:esp32:m5stack_stickc_plus FridgeWatch
arduino-cli upload  -b esp32:esp32:m5stack_stickc_plus -p <SENSOR_PORT> FridgeWatch

arduino-cli compile -b esp32:esp32:m5stack_core2 --build-property "compiler.cpp.extra_flags=-DFRIDGE_ROLE=2" FridgeWatch
arduino-cli upload  -b esp32:esp32:m5stack_core2 -p <MONITOR_PORT> FridgeWatch
```

## Configuration

In `FridgeWatch/Config.h`:

| Constant | Default | Meaning |
|---|---|---|
| `FRIDGE_ROLE` | `FRIDGE_SENSOR` | `FRIDGE_SENSOR` or `FRIDGE_MONITOR` |
| `OPEN_ANGLE_DEG`, `CLOSE_ANGLE_DEG` | `12`, `4` | The door is open above the first angle and closed again below the second |
| `SLAM_G` | `0.35` | Acceleration bump, in g, that means "the door hit the frame" |
| `SLAM_MAX_ANGLE_DEG` | `30` | A bump only closes the door if it was already nearly closed |
| `STILL_DPS` | `3` | Rotation below this, in °/s, counts as not moving |
| `ZERO_DRIFT_S`, `BIAS_TRACK_S` | `2`, `10` | Time constants of the drift correction while closed |
| `CALIBRATION_MS` | `1500` | Calibration time after power on |
| `DOOR_ALARM_S` | `30` | Seconds open before the alarm |
| `ESPNOW_CHANNEL` | `1` | Radio channel, the same on both devices |
| `SEND_FAST_MS`, `SEND_SLOW_MS` | `100`, `1000` | Send period while open or moving, and while closed |
| `OFFLINE_MS` | `3500` | Monitor: time without packets before showing *NO SIGNAL* |
| `SOUND_ENABLED`, `SOUND_VOLUME` | `true`, `96` | Beeps |
| `MONITOR_CHIME` | `true` | The monitor chimes when the door opens |
| `BRIGHTNESS` | `128` | Screen brightness, 0-255 |

## Simulator

`tools/simulator` compiles the detector and the screen of the sketch for the PC and feeds them with the simulated IMU of a stick on a virtual door (tilted, with gyro bias, noise and a bump when it closes). To regenerate `docs/images` (needs CMake, a C++17 compiler and, optionally, ImageMagick to shrink the GIF):

```bash
bash tools/simulator/make_images.sh
```

See [tools/simulator/README.md](tools/simulator/README.md) for details.

## Project structure

```
FridgeWatch/
├── FridgeWatch.ino   setup() and loop() of the sensor and of the monitor: IMU, buttons, sound
├── Config.h          role and settings
├── FridgeStatus.h    what the screens show and the radio carries
├── DoorDetector.*    IMU readings -> door angle, open / closed, raids, alarm
├── FridgeLink.*      ESP-NOW broadcast
└── Screen.*          draws the screen into an off-screen canvas
tools/simulator/      PC simulator that generates the README images
docs/images/          README images
```

## License

[GNU Affero General Public License v3.0](LICENSE).

Made by [Luis Llamas](https://www.luisllamas.es).
