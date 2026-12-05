# Simulator

Runs the door detector and the screen of `FridgeWatch` on a PC, with a virtual fridge door, and records the result to generate the images of the README.

## Build and run

Needs CMake and a C++17 compiler (Visual Studio, GCC or Clang). From the repository root:

```bash
bash tools/simulator/make_images.sh
```

or by hand:

```bash
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
tools/simulator/build/Release/fridge_sim docs/images      # tools/simulator/build/fridge_sim with GCC/Clang
magick docs/images/demo.gif -layers Optimize docs/images/demo.gif   # optional, ~8 MB -> ~0.25 MB
```

It writes:

| File | Content |
|---|---|
| `demo.gif` | Two raids on the fridge: the sensor on an M5StickC Plus and the monitor on an M5Stack Core2, side by side |
| `states.png` | The sensor screen while calibrating, closed, open and in alarm |
| `monitor.png` | The monitor on an M5StickC Plus, in landscape |

## How it works

- Only the hardware-free files of the sketch are compiled: `DoorDetector.cpp` (IMU readings → door angle and state) and `Screen.cpp` (drawing), unchanged. The `.ino` (IMU, buttons, speaker) and `FridgeLink.cpp` (ESP-NOW) stay out.
- `fake/M5Unified.h` is an RGB565 canvas with the few drawing calls the screen uses. Text uses the classic 5x7 font (`fake/glcdfont.h`, from Adafruit GFX, BSD license), the same as the default font on the device.
- A virtual door swings to a script. The IMU of a stick stuck on it a bit crooked is simulated with gyro bias and noise, the centripetal acceleration of the swing and a bump when the door hits the frame, so the detector works on realistic data, not on the true angle.
- The monitor gets a copy of the sensor status at the same rate the sketch sends it, and keeps its clock running between messages like the real one.
- The 30 seconds before the alarm are played ten times faster in the GIF (it says so on screen).
- `GifWriter.h` is a tiny GIF encoder (from [ESP32_Faces](https://github.com/luisllamasbinaburo/ESP32_Faces)), with a transparent colour for the background around the devices.
