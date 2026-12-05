#include "FridgeLink.h"
#include "Config.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>

namespace
{
	constexpr uint32_t MAGIC = 0x47445246;   // "FRDG"
	constexpr uint8_t VERSION = 1;
	const uint8_t BROADCAST[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

	// What travels over the air. Fixed sizes and packed, so it does not depend on the compiler.
	struct __attribute__((packed)) Packet
	{
		uint32_t magic;
		uint8_t version;
		uint8_t state;
		uint8_t alarm;
		uint8_t reserved;
		int16_t angleDeci;   // tenths of a degree
		uint16_t raids;
		uint32_t openMs;
		uint32_t seq;
	};

	Packet received;
	volatile bool hasNew = false;
	portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

	void OnPacket(const uint8_t* data, int len)
	{
		if (len != sizeof(Packet)) return;
		Packet p;
		memcpy(&p, data, sizeof(p));
		if (p.magic != MAGIC || p.version != VERSION) return;   // not ours: other ESP-NOW traffic
		portENTER_CRITICAL(&mux);
		received = p;
		hasNew = true;
		portEXIT_CRITICAL(&mux);
	}

	// The receive callback signature changed with ESP32 core 3.x (ESP-IDF 5)
#if ESP_ARDUINO_VERSION_MAJOR >= 3
	void OnReceive(const esp_now_recv_info_t*, const uint8_t* data, int len) { OnPacket(data, len); }
#else
	void OnReceive(const uint8_t*, const uint8_t* data, int len) { OnPacket(data, len); }
#endif
}

bool FridgeLink::Begin()
{
	WiFi.mode(WIFI_STA);
	WiFi.disconnect();
	esp_wifi_set_channel(Settings::ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);

	if (esp_now_init() != ESP_OK) return false;

#if FRIDGE_ROLE == FRIDGE_SENSOR
	esp_now_peer_info_t peer = {};
	memcpy(peer.peer_addr, BROADCAST, 6);
	peer.channel = Settings::ESPNOW_CHANNEL;
	peer.ifidx = WIFI_IF_STA;
	peer.encrypt = false;
	return esp_now_add_peer(&peer) == ESP_OK;
#else
	return esp_now_register_recv_cb(OnReceive) == ESP_OK;
#endif
}

bool FridgeLink::Send(const FridgeStatus& status)
{
	static uint32_t seq = 0;
	Packet p = {};
	p.magic = MAGIC;
	p.version = VERSION;
	p.state = (uint8_t)status.state;
	p.alarm = status.alarm;
	p.angleDeci = (int16_t)constrain(status.angleDeg * 10, -32000.0f, 32000.0f);
	p.raids = status.raids;
	p.openMs = status.openMs;
	p.seq = ++seq;
	return esp_now_send(BROADCAST, (const uint8_t*)&p, sizeof(p)) == ESP_OK;
}

bool FridgeLink::Receive(FridgeStatus& status)
{
	if (!hasNew) return false;
	Packet p;
	portENTER_CRITICAL(&mux);
	p = received;
	hasNew = false;
	portEXIT_CRITICAL(&mux);

	if (p.state > (uint8_t)DoorState::Open) return false;
	status.state = (DoorState)p.state;
	status.alarm = p.alarm;
	status.angleDeg = p.angleDeci / 10.0f;
	status.raids = p.raids;
	status.openMs = p.openMs;
	return true;
}
