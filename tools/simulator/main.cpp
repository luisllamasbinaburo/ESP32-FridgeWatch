// PC simulator for FridgeWatch.
//
// Builds the real door detector (DoorDetector.cpp) and screen (Screen.cpp) of the sketch against a
// fake M5GFX canvas. A script swings a virtual fridge door; the simulated IMU of a stick stuck on it
// (tilted on purpose, with gyro bias and noise, centripetal acceleration and a bump when the door hits
// the frame) feeds the detector, and both screens are recorded:
//   demo.gif     sensor on an M5StickC Plus and monitor on an M5Stack Core2, side by side
//   states.png   the sensor screen while calibrating, closed, open and in alarm
//   monitor.png  the monitor on an M5StickC Plus, in landscape
//
// Usage: fridge_sim <output folder>

#include "Arduino.h"
#include "M5Unified.h"
#include "Config.h"
#include "DoorDetector.h"
#include "Screen.h"

#include "GifWriter.h"
#include <map>
#include <string>
#include <vector>

// ---------------------------------------------------------------- stage: devices drawn around the screens

static constexpr uint16_t KEY = 0x0841;   // RGB565 colour used as "transparent" (not used by the sketch)
static constexpr int SCALE = 2;

static constexpr uint16_t Rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static constexpr uint16_t STICK_BODY = Rgb(255, 106, 19), STICK_EDGE = Rgb(196, 80, 12);
static constexpr uint16_t CORE_BODY = Rgb(48, 50, 56), CORE_EDGE = Rgb(28, 30, 34);
static constexpr uint16_t BEZEL = Rgb(10, 10, 12), BUTTON = Rgb(42, 42, 48), CAPTION = Rgb(140, 150, 160);
static constexpr uint16_t WAVES = Rgb(90, 170, 255);

static void Blit(SimGfx& dst, const SimGfx& src, int x, int y)
{
	for (int j = 0; j < src.height(); j++)
		for (int i = 0; i < src.width(); i++) dst.drawPixel(x + i, y + j, src.px[j * src.width() + i]);
}

// M5StickC Plus seen from the front (just the shape, no logos). Returns its size.
static void DrawStick(SimGfx& g, int x, int y, const SimGfx& screen, int& w, int& h)
{
	const bool portrait = screen.height() > screen.width();
	const int padX = portrait ? 14 : 20, padTop = portrait ? 20 : 14;
	const int padBottom = portrait ? 62 : 14, padRight = portrait ? 14 : 62;
	w = padX + screen.width() + padRight;
	h = padTop + screen.height() + padBottom;
	g.fillRoundRect(x, y, w, h, 18, STICK_EDGE);
	g.fillRoundRect(x + 2, y + 2, w - 4, h - 4, 16, STICK_BODY);
	g.fillRoundRect(x + padX - 5, y + padTop - 5, screen.width() + 10, screen.height() + 10, 4, BEZEL);
	if (portrait) g.fillRoundRect(x + (w - 46) / 2, y + padTop + screen.height() + 23, 46, 18, 6, BUTTON);
	else g.fillRoundRect(x + padX + screen.width() + 23, y + (h - 46) / 2, 18, 46, 6, BUTTON);
	Blit(g, screen, x + padX, y + padTop);
}

// M5Stack Core2-like box: dark body, screen and three touch button marks
static void DrawCore(SimGfx& g, int x, int y, const SimGfx& screen, int& w, int& h)
{
	const int pad = 16, bottom = 34;
	w = screen.width() + 2 * pad;
	h = screen.height() + pad + bottom;
	g.fillRoundRect(x, y, w, h, 14, CORE_EDGE);
	g.fillRoundRect(x + 2, y + 2, w - 4, h - 4, 12, CORE_BODY);
	g.fillRoundRect(x + pad - 5, y + pad - 5, screen.width() + 10, screen.height() + 10, 4, BEZEL);
	for (int i = 0; i < 3; i++) g.fillCircle(x + pad + screen.width() * (2 * i + 1) / 6, y + pad + screen.height() + bottom / 2, 3, BUTTON);
	Blit(g, screen, x + pad, y + pad);
}

static void Caption(SimGfx& g, const char* text, int x, int y, uint16_t color = CAPTION)
{
	g.setTextSize(1);
	g.setTextColor(color);
	g.setTextDatum(textdatum_t::top_center);
	g.drawString(text, x, y);
}

// Radio waves from left to right, moving while `phase` changes
static void DrawWaves(SimGfx& g, int x0, int x1, int y, float phase, bool active)
{
	for (int k = 0; k < 3; k++)
	{
		const float f = fmodf(phase + k / 3.0f, 1.0f);
		const int cx = x0 + (int)(f * (x1 - x0));
		for (int dy = -10; dy <= 10; dy++)
		{
			const int dx = (int)(sqrtf(144.0f - dy * dy * 1.0f) - 12 + 4);   // arc of a circle, opening to the right
			g.drawPixel(cx + dx, y + dy, active ? WAVES : CAPTION);
			g.drawPixel(cx + dx + 1, y + dy, active ? WAVES : CAPTION);
		}
	}
	Caption(g, "ESP-NOW", (x0 + x1) / 2, y + 18, active ? WAVES : CAPTION);
}

// ---------------------------------------------------------------- image output

static uint32_t Rgb888(uint16_t c)
{
	uint32_t r = (c >> 11) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
	return (r << 16) | (g << 8) | b;
}

static void WriteGif(const std::string& path, const std::vector<std::vector<uint16_t>>& frames, int w, int h, int delayCs)
{
	std::map<uint16_t, int> index = { { KEY, 0 } };
	std::vector<uint32_t> palette = { 0 };
	for (auto& f : frames)
		for (uint16_t c : f)
			if (index.emplace(c, (int)palette.size()).second) palette.push_back(Rgb888(c));
	if (palette.size() > 256) { printf("Too many colours for a GIF: %zu\n", palette.size()); return; }

	GifWriter gif;
	if (!gif.Open(path.c_str(), w, h, SCALE, palette)) { printf("Cannot write %s\n", path.c_str()); return; }
	gif.SetTransparent(0);
	std::vector<uint8_t> idx(size_t(w) * h);
	for (auto& f : frames)
	{
		for (size_t i = 0; i < f.size(); i++) idx[i] = (uint8_t)index[f[i]];
		gif.AddFrame(idx, delayCs);
	}
	gif.Close();
	printf("Wrote %s (%zu frames, %zu colours)\n", path.c_str(), frames.size(), palette.size());
}

static uint32_t Crc32(const uint8_t* data, size_t len, uint32_t crc = 0)
{
	crc = ~crc;
	for (size_t i = 0; i < len; i++)
	{
		crc ^= data[i];
		for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
	}
	return ~crc;
}

// PNG with stored (uncompressed) deflate blocks: no zlib needed. make_images.sh recompresses it.
static void WritePng(const std::string& path, const SimGfx& img)
{
	const int w = img.width() * SCALE, h = img.height() * SCALE;
	std::vector<uint8_t> raw;
	for (int y = 0; y < h; y++)
	{
		raw.push_back(0);
		for (int x = 0; x < w; x++)
		{
			const uint16_t c = img.px[size_t(y / SCALE) * img.width() + x / SCALE];
			const uint32_t rgb = Rgb888(c);
			const bool clear = c == KEY;
			raw.push_back(clear ? 0 : (rgb >> 16) & 255);
			raw.push_back(clear ? 0 : (rgb >> 8) & 255);
			raw.push_back(clear ? 0 : rgb & 255);
			raw.push_back(clear ? 0 : 255);
		}
	}
	std::vector<uint8_t> z = { 0x78, 0x01 };
	for (size_t pos = 0; pos < raw.size(); pos += 65535)
	{
		size_t n = std::min<size_t>(65535, raw.size() - pos);
		z.push_back(pos + n == raw.size() ? 1 : 0);
		z.push_back(uint8_t(n & 255)); z.push_back(uint8_t(n >> 8));
		z.push_back(uint8_t(~n & 255)); z.push_back(uint8_t((~n >> 8) & 255));
		z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
	}
	uint32_t a = 1, b = 0;
	for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
	const uint32_t adler = (b << 16) | a;
	for (int i = 3; i >= 0; i--) z.push_back((adler >> (i * 8)) & 255);

	FILE* f = fopen(path.c_str(), "wb");
	if (!f) { printf("Cannot write %s\n", path.c_str()); return; }
	auto be32 = [&](uint32_t v) { uint8_t t[4] = { uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v) }; fwrite(t, 1, 4, f); };
	auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
		be32((uint32_t)data.size());
		std::vector<uint8_t> td(type, type + 4);
		td.insert(td.end(), data.begin(), data.end());
		fwrite(td.data(), 1, td.size(), f);
		be32(Crc32(td.data(), td.size()));
	};
	fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
	std::vector<uint8_t> ihdr = { uint8_t(w >> 24), uint8_t(w >> 16), uint8_t(w >> 8), uint8_t(w),
		uint8_t(h >> 24), uint8_t(h >> 16), uint8_t(h >> 8), uint8_t(h), 8, 6, 0, 0, 0 };
	chunk("IHDR", ihdr);
	chunk("IDAT", z);
	chunk("IEND", {});
	fclose(f);
	printf("Wrote %s\n", path.c_str());
}

// ---------------------------------------------------------------- virtual fridge

static constexpr uint32_t IMU_STEP_MS = 10;    // the sketch reads the IMU about this often
static constexpr uint32_t FRAME_MS = 50;       // GIF frame, 20 fps

// The stick is stuck on the door a bit crooked: "up" is not along any IMU axis
static const float UP[3] = { 0.20f, 0.95f, 0.24f };
static const float GYRO_BIAS[3] = { 0.8f, -0.5f, 0.4f };   // deg/s, typical for an MPU6886
static const float RADIUS_M = 0.45f;                       // distance from the hinges to the stick

static std::mt19937 noiseRng(42);
static float Noise(float sigma) { return std::normal_distribution<float>(0, sigma)(noiseRng); }

struct VirtualDoor
{
	float angle = 0;      // degrees, the real one
	float rate = 0;       // deg/s
	float target = 0;
	float speed = 0;      // deg/s towards the target
	uint32_t slamUntilMs = 0;

	void MoveTo(float deg, float seconds) { target = deg; speed = fabsf(deg - angle) / seconds; }

	void Step(uint32_t nowMs, float dt)
	{
		const float prev = angle;
		const float d = target - angle, maxStep = speed * dt;
		angle = fabsf(d) <= maxStep ? target : angle + (d > 0 ? maxStep : -maxStep);
		rate = (angle - prev) / dt;
		if (prev > 0.01f && angle <= 0.01f) slamUntilMs = nowMs + 30;   // hits the frame
	}

	// What the IMU on the door reads
	void Imu(uint32_t nowMs, float accel[3], float gyro[3]) const
	{
		float n[3];
		for (int i = 0; i < 3; i++) n[i] = UP[i];
		const float len = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
		const float w = rate * 3.14159265f / 180;                 // rad/s
		const float centripetal = w * w * RADIUS_M / 9.81f;      // in g, along the door (IMU x, roughly)
		const float slam = nowMs < slamUntilMs ? 0.9f : 0.0f;    // in g, across the door (IMU z, roughly)
		for (int i = 0; i < 3; i++)
		{
			accel[i] = n[i] / len + Noise(0.01f);
			gyro[i] = rate * n[i] / len + GYRO_BIAS[i] + Noise(0.4f);
		}
		accel[0] -= centripetal;
		accel[2] += slam;
	}
};

struct Sim
{
	VirtualDoor door;
	DoorDetector detector;
	uint32_t now = 0;

	// Monitor side: gets a copy of the sensor status at the rate the sketch sends it
	FridgeStatus received;
	uint32_t lastReceiveMs = 0, lastSendMs = 0;

	void Start()
	{
		now = 0;
		g_simMillis = 0;
		noiseRng.seed(42);
		door = VirtualDoor();
		detector = DoorDetector();
		detector.Begin(now);
		lastSendMs = lastReceiveMs = 0;
		received = FridgeStatus();
	}

	void Step()
	{
		now += IMU_STEP_MS;
		g_simMillis = now;
		door.Step(now, IMU_STEP_MS / 1000.0f);
		float a[3], g[3];
		door.Imu(now, a, g);
		detector.Update(now, a, g);

		const FridgeStatus s = detector.Status(now);
		const bool busy = s.state == DoorState::Open || fabsf(s.angleDeg) > 1;
		if (detector.JustOpened() || detector.JustClosed() || now - lastSendMs >= (busy ? Settings::SEND_FAST_MS : Settings::SEND_SLOW_MS))
		{
			received = s;
			lastSendMs = lastReceiveMs = now;
		}
	}

	void Run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += IMU_STEP_MS) Step(); }

	FridgeStatus Sensor() const { return detector.Status(now); }

	FridgeStatus Monitor() const   // same as the loop() of the monitor
	{
		FridgeStatus s = received;
		if (s.state == DoorState::Open) s.openMs += now - lastReceiveMs;
		return s;
	}
};

// ---------------------------------------------------------------- demo script

int main(int argc, char** argv)
{
	std::string out = argc > 1 ? argv[1] : ".";
	if (!out.empty() && out.back() != '/' && out.back() != '\\') out += '/';

	M5Canvas stickScreen, coreScreen, stickLandscape;
	stickScreen.createSprite(135, 240);
	coreScreen.createSprite(320, 240);
	stickLandscape.createSprite(240, 135);

	// Stage layout
	const int stickX = 8, coreX = stickX + 163 + 88, top = 8;
	const int stageW = coreX + 352 + 8, stageH = top + 322 + 26;
	SimGfx stage;
	stage.Resize(stageW, stageH);

	Sim sim;
	sim.Start();
	std::vector<std::vector<uint16_t>> frames;
	float wavePhase = 0;
	int speedup = 1;

	auto record = [&] {
		const FridgeStatus s = sim.Sensor(), m = sim.Monitor();
		DrawScreen(stickScreen, s, sim.now);
		DrawScreen(coreScreen, m, sim.now);
		stage.fillScreen(KEY);
		int w, h;
		DrawStick(stage, stickX, top, stickScreen, w, h);
		Caption(stage, "SENSOR", stickX + w / 2, top + h + 6);
		Caption(stage, "on the fridge door", stickX + w / 2, top + h + 16);
		const int stickRight = stickX + w;
		DrawCore(stage, coreX, top + 10, coreScreen, w, h);
		Caption(stage, "MONITOR", coreX + w / 2, top + 10 + h + 6);
		Caption(stage, "anywhere in the house", coreX + w / 2, top + 10 + h + 16);
		const bool busy = s.state == DoorState::Open || fabsf(s.angleDeg) > 1;
		wavePhase += busy ? 0.08f : 0.02f;
		DrawWaves(stage, stickRight + 14, coreX - 14, top + 120, wavePhase, busy);
		if (speedup > 1)
		{
			char buf[16];
			snprintf(buf, sizeof(buf), "time x%d >>", speedup);
			Caption(stage, buf, (stickRight + coreX) / 2, top + 200, Rgb(255, 190, 40));
		}
		frames.push_back(stage.px);
	};
	auto play = [&](uint32_t ms) {
		for (uint32_t t = 0; t < ms; t += FRAME_MS * speedup)
		{
			sim.Run(FRAME_MS * speedup);
			record();
		}
	};

	// Power on with the door closed: calibration
	play(2000);
	// First raid: open, have a look, close it with a bang
	sim.door.MoveTo(95, 0.8f);
	play(2400);
	sim.door.MoveTo(0, 0.45f);
	play(1800);
	// Second raid: open... and stay there thinking about it
	sim.door.MoveTo(105, 0.9f);
	play(2000);
	speedup = 10;
	while (sim.Sensor().openMs < (Settings::DOOR_ALARM_S - 2) * 1000) play(FRAME_MS * speedup);
	speedup = 1;
	play(3600);
	sim.door.MoveTo(0, 0.5f);
	play(2500);
	WriteGif(out + "demo.gif", frames, stageW, stageH, FRAME_MS / 10);
	printf("Raids %u, last open %u ms\n", sim.Sensor().raids, sim.Sensor().openMs);

	// States of the sensor screen, side by side
	SimGfx states;
	states.Resize(4 * 163 + 3 * 16, 322);
	states.fillScreen(KEY);
	auto shot = [&](int i) {
		DrawScreen(stickScreen, sim.Sensor(), sim.now);
		int w, h;
		DrawStick(states, i * (163 + 16), 0, stickScreen, w, h);
	};
	sim.Start();
	sim.Run(500);
	shot(0);                                        // calibrating
	sim.Run(2000); sim.door.MoveTo(70, 0.6f); sim.Run(1200); sim.door.MoveTo(0, 0.4f); sim.Run(1000);
	sim.door.MoveTo(55, 0.5f); sim.Run(1000); sim.door.MoveTo(0, 0.4f); sim.Run(1000);
	shot(1);                                        // closed, after two raids
	sim.door.MoveTo(80, 0.7f); sim.Run(7000);
	shot(2);                                        // open
	sim.Run(Settings::DOOR_ALARM_S * 1000);
	while ((sim.now / 400) % 2) sim.Run(IMU_STEP_MS);   // catch the red half of the flashing
	shot(3);                                        // alarm
	WritePng(out + "states.png", states);

	// Monitor on a second M5StickC Plus, in landscape
	SimGfx mon;
	mon.Resize(62 + 240 + 20, 135 + 28);
	mon.fillScreen(KEY);
	sim.Start();
	sim.Run(2000); sim.door.MoveTo(100, 0.8f); sim.Run(13400);
	DrawScreen(stickLandscape, sim.Monitor(), sim.now);
	int w, h;
	DrawStick(mon, 0, 0, stickLandscape, w, h);
	WritePng(out + "monitor.png", mon);
	return 0;
}
