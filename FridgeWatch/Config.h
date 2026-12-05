// Settings of FridgeWatch.
#pragma once

// ---------------------------------------------------------------- role
// The same sketch runs on both devices. Upload it once with each role
// (or pass -DFRIDGE_ROLE=2 to the compiler instead of editing this line):
//   FRIDGE_SENSOR   the device stuck on the fridge door (needs an IMU)
//   FRIDGE_MONITOR  the device that tells you, from anywhere in the house
#define FRIDGE_SENSOR  1
#define FRIDGE_MONITOR 2

#ifndef FRIDGE_ROLE
#define FRIDGE_ROLE FRIDGE_SENSOR
#endif

namespace Settings
{
	// ------------------------------------------------------------ door detection (sensor)
	constexpr float OPEN_ANGLE_DEG = 12;        // door counts as open beyond this angle
	constexpr float CLOSE_ANGLE_DEG = 4;        // ...and as closed again below this one
	constexpr float SLAM_G = 0.35f;             // acceleration bump (in g) that means "the door hit the frame"
	constexpr float SLAM_MAX_ANGLE_DEG = 30;    // a bump only closes the door if it was already nearly closed
	constexpr float STILL_DPS = 3;              // rotation below this (deg/s) counts as "not moving"
	constexpr float ZERO_DRIFT_S = 2;           // while closed and still, the angle relaxes to 0 with this time constant
	constexpr float BIAS_TRACK_S = 10;          // ...and the gyro bias is re-learnt with this one
	constexpr uint32_t CALIBRATION_MS = 1500;   // keep the door closed and still this long after power on

	// ------------------------------------------------------------ alarm
	constexpr uint32_t DOOR_ALARM_S = 30;       // door open longer than this: alarm
	constexpr uint32_t ALARM_BEEP_PERIOD_MS = 1000;

	// ------------------------------------------------------------ radio (ESP-NOW)
	constexpr uint8_t ESPNOW_CHANNEL = 1;       // both devices must use the same one
	constexpr uint32_t SEND_FAST_MS = 100;      // while the door moves or is open
	constexpr uint32_t SEND_SLOW_MS = 1000;     // heartbeat while closed
	constexpr uint32_t OFFLINE_MS = 3500;       // monitor: no message for this long means "sensor offline"

	// ------------------------------------------------------------ sound and screen
	constexpr bool SOUND_ENABLED = true;
	constexpr uint8_t SOUND_VOLUME = 96;        // 0-255
	constexpr bool MONITOR_CHIME = true;        // monitor beeps when the door opens
	constexpr uint8_t BRIGHTNESS = 128;         // 0-255
	constexpr uint32_t FRAME_MS = 40;           // ~25 fps
}
