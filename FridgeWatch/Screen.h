// Draws the fridge screen into an off-screen canvas. Used by the sensor and by the monitor,
// in portrait or landscape: the layout comes from the size of the canvas.
#pragma once

#include <M5Unified.h>
#include "FridgeStatus.h"

void DrawScreen(M5Canvas& canvas, const FridgeStatus& status, uint32_t nowMs);
