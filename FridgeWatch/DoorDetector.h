// Turns IMU readings of a device stuck on a door into a door angle and an open / closed state.
//
// A door turns around its hinges, and hinges are vertical. So the rotation of the door is the
// part of the gyroscope reading along the vertical, and the vertical is given by gravity, which
// the accelerometer measures. That makes it work whatever way the device is stuck on the door.
// No hardware code here: the PC simulator runs this same class.
#pragma once

#include <stdint.h>
#include "FridgeStatus.h"

class DoorDetector
{
public:
	// Starts (or restarts) calibration: the door must be closed and still for Settings::CALIBRATION_MS
	void Begin(uint32_t nowMs);

	// accel in g, gyro in degrees per second, both in the IMU's own axes
	void Update(uint32_t nowMs, const float accel[3], const float gyro[3]);

	void ResetRaids() { _raids = 0; }

	FridgeStatus Status(uint32_t nowMs) const;

	// True during the Update() call in which the door opened / closed
	bool JustOpened() const { return _justOpened; }
	bool JustClosed() const { return _justClosed; }

private:
	void Calibrate(uint32_t nowMs, const float accel[3], const float gyro[3]);
	void Open(uint32_t nowMs);
	void Close(uint32_t nowMs);

	DoorState _state = DoorState::Calibrating;
	uint32_t _lastMs = 0;

	// Calibration: averages while the device is still
	uint32_t _calStartMs = 0;
	int _calSamples = 0;
	float _calAccel[3] = {};
	float _calGyro[3] = {};

	float _up[3] = { 0, 0, 1 };      // unit vector pointing up, in IMU axes
	float _bias[3] = {};             // gyro reading at rest
	float _angle = 0;                // degrees
	float _prevRate = 0;             // degrees per second, for trapezoidal integration

	uint32_t _openSinceMs = 0;
	uint32_t _lastOpenMs = 0;
	uint16_t _raids = 0;
	bool _justOpened = false, _justClosed = false;
};
