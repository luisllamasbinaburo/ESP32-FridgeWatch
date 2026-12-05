// Radio link between the sensor and the monitor: ESP-NOW broadcast.
// No router, no broker and no MAC addresses to copy: the sensor shouts, every monitor on the
// same channel listens. Any number of monitors can follow the same fridge.
#pragma once

#include "FridgeStatus.h"

namespace FridgeLink
{
	bool Begin();

	// Sensor
	bool Send(const FridgeStatus& status);

	// Monitor: true if a new status arrived since the last call
	bool Receive(FridgeStatus& status);
}
