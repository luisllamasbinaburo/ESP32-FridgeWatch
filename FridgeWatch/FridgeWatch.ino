/***************************************************
Copyright (c) 2021-2026 Luis Llamas
(www.luisllamas.es)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License along with this program.  If not, see <http://www.gnu.org/licenses
****************************************************/

// FridgeWatch: know who opens the fridge, and for how long.
//
// SENSOR  (FRIDGE_ROLE = FRIDGE_SENSOR): an M5StickC Plus stuck on the fridge door. It works out the
//         door angle from the gyroscope, counts the "raids" and beeps if the door stays open.
// MONITOR (FRIDGE_ROLE = FRIDGE_MONITOR): any other M5Stack device, anywhere in the house. It shows
//         the same screen, received over ESP-NOW.
//
// Choose the role in Config.h and upload the sketch to each device.

#include <M5Unified.h>
#include "Config.h"
#include "FridgeStatus.h"
#include "FridgeLink.h"
#include "Screen.h"

#if FRIDGE_ROLE == FRIDGE_SENSOR
#include "DoorDetector.h"
#endif

M5Canvas canvas(&M5.Display);
FridgeStatus status;
uint32_t lastFrameMs = 0;
uint32_t lastBeepMs = 0;

void Beep(uint16_t freq, uint32_t ms)
{
	if (Settings::SOUND_ENABLED) M5.Speaker.tone(freq, ms);
}

// Two short beeps every ALARM_BEEP_PERIOD_MS while the door is open for too long
void AlarmSound(uint32_t now, bool alarm)
{
	if (!alarm || now - lastBeepMs < Settings::ALARM_BEEP_PERIOD_MS) return;
	lastBeepMs = now;
	Beep(2800, 80);
	delay(120);
	Beep(2800, 80);
}

void ShowError(const char* message)
{
	M5.Display.fillScreen(TFT_BLACK);
	M5.Display.setTextColor(TFT_RED);
	M5.Display.setTextDatum(textdatum_t::middle_center);
	M5.Display.drawString(message, M5.Display.width() / 2, M5.Display.height() / 2);
	while (true) delay(1000);
}

void Render(uint32_t now)
{
	if (now - lastFrameMs < Settings::FRAME_MS) return;
	lastFrameMs = now;
	DrawScreen(canvas, status, now);
	canvas.pushSprite(0, 0);
}

#if FRIDGE_ROLE == FRIDGE_SENSOR
// ---------------------------------------------------------------- sensor

DoorDetector door;
uint32_t lastSendMs = 0;

void setup()
{
	auto cfg = M5.config();
	M5.begin(cfg);
	if (M5.Display.width() > M5.Display.height()) M5.Display.setRotation(0);   // portrait, like the door
	M5.Display.setBrightness(Settings::BRIGHTNESS);
	M5.Speaker.setVolume(Settings::SOUND_VOLUME);
	canvas.createSprite(M5.Display.width(), M5.Display.height());

	if (!M5.Imu.isEnabled()) ShowError("No IMU found");
	if (!FridgeLink::Begin()) ShowError("ESP-NOW failed");

	door.Begin(millis());
}

void loop()
{
	M5.update();
	const uint32_t now = millis();

	if (M5.BtnA.wasPressed()) door.Begin(now);   // re-calibrate (door closed!)
	if (M5.BtnB.wasPressed()) door.ResetRaids();

	// The IMU is read as fast as the loop goes: the angle is an integral, it likes short steps
	if (M5.Imu.update())
	{
		const auto& d = M5.Imu.getImuData();
		door.Update(now, d.accel.value, d.gyro.value);
	}
	status = door.Status(now);

	if (door.JustOpened()) Beep(1800, 40);
	if (door.JustClosed()) Beep(1200, 40);
	AlarmSound(now, status.alarm);

	// Send at once on a change, often while the door is open or moving, slowly otherwise
	const bool busy = status.state == DoorState::Open || fabsf(status.angleDeg) > 1;
	const uint32_t period = busy ? Settings::SEND_FAST_MS : Settings::SEND_SLOW_MS;
	if (door.JustOpened() || door.JustClosed() || now - lastSendMs >= period)
	{
		FridgeLink::Send(status);
		lastSendMs = now;
	}

	Render(now);
}

#else
// ---------------------------------------------------------------- monitor

FridgeStatus received;
uint32_t lastReceiveMs = 0;
bool everReceived = false;
bool muted = false;

void setup()
{
	auto cfg = M5.config();
	M5.begin(cfg);
	if (M5.Display.width() < M5.Display.height()) M5.Display.setRotation(1);   // landscape
	M5.Display.setBrightness(Settings::BRIGHTNESS);
	M5.Speaker.setVolume(Settings::SOUND_VOLUME);
	canvas.createSprite(M5.Display.width(), M5.Display.height());

	if (!FridgeLink::Begin()) ShowError("ESP-NOW failed");
	status.state = DoorState::Offline;
}

void loop()
{
	M5.update();
	const uint32_t now = millis();

	FridgeStatus incoming;
	if (FridgeLink::Receive(incoming))
	{
		const bool wasOpen = everReceived && received.state == DoorState::Open;
		if (incoming.state == DoorState::Open && !wasOpen)
		{
			muted = false;
			if (Settings::MONITOR_CHIME) { Beep(1568, 90); delay(100); Beep(2093, 140); }
		}
		received = incoming;
		lastReceiveMs = now;
		everReceived = true;
	}

	// Silence the alarm until the door opens again
	if (M5.BtnA.wasPressed()) muted = true;

	status = received;
	if (!everReceived || now - lastReceiveMs > Settings::OFFLINE_MS)
		status.state = DoorState::Offline;
	else if (status.state == DoorState::Open)
		status.openMs += now - lastReceiveMs;   // keep the clock running between messages

	AlarmSound(now, status.alarm && status.state == DoorState::Open && !muted);
	Render(now);
}

#endif
