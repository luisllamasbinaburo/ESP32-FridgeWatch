// What the screens show. The sensor builds it from the IMU, the monitor gets it over the radio.
#pragma once

#include <stdint.h>

enum class DoorState : uint8_t
{
	Calibrating = 0,   // sensor just powered on, learning which way is up
	Closed = 1,
	Open = 2,
	Offline = 3,       // monitor only: no news from the sensor
};

struct FridgeStatus
{
	DoorState state = DoorState::Calibrating;
	float angleDeg = 0;       // door angle, signed (the sign depends on which side the hinges are)
	uint32_t openMs = 0;      // open: how long it has been open. Closed: how long it was open last time
	uint16_t raids = 0;       // times the door has been opened
	bool alarm = false;       // open for longer than Settings::DOOR_ALARM_S
};
