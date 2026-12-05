#include "Screen.h"
#include "Config.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static constexpr uint16_t Rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }

static constexpr uint16_t COLOR_BG = Rgb(16, 20, 26);
static constexpr uint16_t COLOR_ALARM_BG = Rgb(150, 0, 16);
static constexpr uint16_t COLOR_TEXT = Rgb(235, 240, 245);
static constexpr uint16_t COLOR_DIM = Rgb(120, 132, 145);
static constexpr uint16_t COLOR_CLOSED = Rgb(70, 220, 110);
static constexpr uint16_t COLOR_OPEN = Rgb(255, 80, 60);
static constexpr uint16_t COLOR_WAIT = Rgb(255, 190, 40);

static constexpr uint16_t COLOR_BODY = Rgb(215, 225, 232);
static constexpr uint16_t COLOR_INSIDE_DARK = Rgb(70, 90, 110);
static constexpr uint16_t COLOR_INSIDE_LIT = Rgb(250, 248, 225);
static constexpr uint16_t COLOR_DOOR = Rgb(245, 248, 250);
static constexpr uint16_t COLOR_DOOR_EDGE = Rgb(150, 165, 178);
static constexpr uint16_t COLOR_GLOW = Rgb(92, 86, 40);
static constexpr uint16_t COLOR_APPLE = Rgb(225, 40, 40);
static constexpr uint16_t COLOR_LEAF = Rgb(60, 180, 60);
static constexpr uint16_t COLOR_CHEESE = Rgb(255, 200, 30);
static constexpr uint16_t COLOR_MILK = Rgb(250, 250, 255);
static constexpr uint16_t COLOR_MILK_LABEL = Rgb(40, 110, 230);

static constexpr float DEG = 3.14159265f / 180;

// ---------------------------------------------------------------- text helpers

// Largest integer text size (up to maxSize) at which `text` fits in maxW pixels
static int FitSize(const char* text, int maxW, int maxSize)
{
	int size = maxW / (6 * (int)strlen(text));
	return size < 1 ? 1 : (size > maxSize ? maxSize : size);
}

static void Text(M5Canvas& c, const char* text, int x, int y, int size, uint16_t color)
{
	c.setTextSize(size);
	c.setTextColor(color);
	c.setTextDatum(textdatum_t::middle_center);
	c.drawString(text, x, y);
}

static void FormatTime(uint32_t ms, char* buf, size_t len)
{
	const uint32_t s = ms / 1000;
	if (s >= 3600) snprintf(buf, len, "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
	else snprintf(buf, len, "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}

// ---------------------------------------------------------------- fridge seen from above

// A thick segment from (x0,y0) of length len in direction (dx,dy), thickness t to its left
static void FillSlab(M5Canvas& c, float x0, float y0, float dx, float dy, float len, float t, uint16_t color)
{
	const float nx = -dy * t, ny = dx * t;
	const int ax = lroundf(x0), ay = lroundf(y0);
	const int bx = lroundf(x0 + dx * len), by = lroundf(y0 + dy * len);
	const int cx = lroundf(x0 + dx * len + nx), cy = lroundf(y0 + dy * len + ny);
	const int ex = lroundf(x0 + nx), ey = lroundf(y0 + ny);
	c.fillTriangle(ax, ay, bx, by, cx, cy, color);
	c.fillTriangle(ax, ay, cx, cy, ex, ey, color);
}

static void DrawFridge(M5Canvas& c, int bx, int by, int bw, int bh, const FridgeStatus& s)
{
	// Body width W and depth D; the door is as long as the body is wide and swings below it
	const float W = fminf(bw * 0.5f, bh / 1.8f);
	const float D = W * 0.7f;
	const float fx = bx + (bw - W) / 2, fy = by + (bh - D - W) / 2;
	const float wall = fmaxf(2, W * 0.06f);
	const bool known = s.state == DoorState::Closed || s.state == DoorState::Open;
	// Closed: the door is drawn shut unless it is already moving past the "closed" band
	float angle = known ? fminf(fabsf(s.angleDeg), 130) : 0;
	if (s.state == DoorState::Closed && angle < Settings::CLOSE_ANGLE_DEG) angle = 0;
	const bool lit = s.state == DoorState::Open;

	// Light coming out of the open door, between the door and the front of the fridge
	const float hx = fx, hy = fy + D;            // hinge
	const float dx = cosf(angle * DEG), dy = sinf(angle * DEG);
	if (angle > 1)
		c.fillTriangle(lroundf(hx), lroundf(hy), lroundf(hx + W), lroundf(hy), lroundf(hx + dx * W), lroundf(hy + dy * W), COLOR_GLOW);

	// Body, inside and some food
	c.fillRoundRect(lroundf(fx), lroundf(fy), lroundf(W), lroundf(D), 3, known ? COLOR_BODY : COLOR_DIM);
	const int ix = lroundf(fx + wall), iy = lroundf(fy + wall), iw = lroundf(W - 2 * wall), ih = lroundf(D - wall);
	c.fillRect(ix, iy, iw, ih, lit ? COLOR_INSIDE_LIT : COLOR_INSIDE_DARK);

	const int r = (int)fmaxf(2, W * 0.09f);
	const int appleX = ix + iw / 5 + 1, appleY = iy + ih / 2 + 1;
	c.fillCircle(appleX, appleY, r, COLOR_APPLE);
	c.fillCircle(appleX + r / 2, appleY - r, (r + 2) / 3, COLOR_LEAF);
	const int cheeseX = ix + iw / 2, cheeseY = iy + ih / 2 + r / 2;
	c.fillTriangle(cheeseX - r - 1, cheeseY + r, cheeseX + r + 1, cheeseY + r, cheeseX + r + 1, cheeseY - r, COLOR_CHEESE);
	const int milkW = r * 2, milkH = (int)(r * 2.6f), milkX = ix + iw * 4 / 5 - milkW / 2, milkY = iy + ih / 2 - milkH / 2;
	c.fillRect(milkX, milkY, milkW, milkH, COLOR_MILK);
	c.fillRect(milkX, milkY + milkH / 3, milkW, (milkH + 2) / 4, COLOR_MILK_LABEL);

	// The door, turning around the hinge
	const float t = fmaxf(3, W * 0.09f);
	FillSlab(c, hx, hy, dx, dy, W, t, known ? COLOR_DOOR_EDGE : COLOR_DIM);
	FillSlab(c, hx + dx, hy + dy, dx, dy, W - 2, t - 1.5f, known ? COLOR_DOOR : COLOR_DIM);
	c.fillCircle(lroundf(hx), lroundf(hy), (int)(t / 2), COLOR_DOOR_EDGE);

	// Angle: dotted arc and number
	if (lit && angle > 1)
	{
		const float ar = W * 0.45f;
		for (float a = 0; a <= angle; a += 8)
			c.fillCircle(lroundf(hx + cosf(a * DEG) * ar), lroundf(hy + sinf(a * DEG) * ar), 1, COLOR_WAIT);

		char buf[8];
		snprintf(buf, sizeof(buf), "%d", (int)lroundf(angle));
		const int size = W > 90 ? 2 : 1;
		const float la = fminf(angle, 90) / 2 * DEG;
		const int lx = lroundf(hx + cosf(la) * W * 0.78f) + 4 * size, ly = lroundf(hy + sinf(la) * W * 0.78f);
		Text(c, buf, lx, ly, size, COLOR_WAIT);
		c.drawCircle(lx + (int)strlen(buf) * 3 * size + 2 * size, ly - 3 * size, size + 1, COLOR_WAIT);   // degree sign
	}
}

// ---------------------------------------------------------------- whole screen

void DrawScreen(M5Canvas& c, const FridgeStatus& s, uint32_t nowMs)
{
	const int w = c.width(), h = c.height();
	const bool flash = s.alarm && (nowMs / 400) % 2 == 0;
	c.fillScreen(flash ? COLOR_ALARM_BG : COLOR_BG);

	// Landscape: fridge on the left, text on the right. Portrait: one above the other.
	const bool landscape = w > h;
	const int headerH = h >= 200 ? 16 : 12;
	int picX = 0, picY = headerH, picW, picH, colX, colW, colY, colH;
	if (landscape)
	{
		picW = h - headerH;
		if (picW > w / 2) picW = w / 2;
		picH = h - headerH;
		colX = picW; colW = w - picW; colY = headerH; colH = h - headerH;
	}
	else
	{
		picW = w;
		picH = (h - headerH) * 50 / 100;
		colX = 0; colW = w; colY = headerH + picH; colH = h - colY;
	}

	Text(c, "FRIDGE WATCH", w / 2, headerH / 2 + 1, 1, flash ? COLOR_TEXT : COLOR_DIM);
	DrawFridge(c, picX, picY, picW, picH, s);

	// Text column: state, timer and raids. Text sizes grow with the room there is.
	const int cx = colX + colW / 2, maxW = colW - 6;
	const int big = colH / 36 < 1 ? 1 : (colH / 36 > 4 ? 4 : colH / 36), mid = big > 3 ? 3 : big;
	auto row = [&](float f) { return colY + (int)(colH * f); };
	char buf[16];

	const char* state;
	uint16_t stateColor;
	switch (s.state)
	{
	case DoorState::Calibrating: state = "WAIT"; stateColor = COLOR_WAIT; break;
	case DoorState::Offline: state = "NO SIGNAL"; stateColor = COLOR_WAIT; break;
	case DoorState::Open: state = s.alarm ? "CLOSE IT!" : "OPEN"; stateColor = s.alarm ? COLOR_TEXT : COLOR_OPEN; break;
	default: state = "CLOSED"; stateColor = COLOR_CLOSED; break;
	}
	Text(c, state, cx, row(0.13f), FitSize(state, maxW, big), stateColor);

	const uint16_t labelColor = flash ? COLOR_TEXT : COLOR_DIM;
	if (s.state == DoorState::Calibrating)
	{
		Text(c, "keep the door", cx, row(0.36f), 1, labelColor);
		Text(c, "closed and still", cx, row(0.36f) + 10, 1, labelColor);
	}
	else if (s.state == DoorState::Offline)
	{
		Text(c, "is the sensor on?", cx, row(0.36f), 1, labelColor);
	}
	else
	{
		const bool open = s.state == DoorState::Open;
		const bool never = !open && s.raids == 0;
		Text(c, open ? "open for" : "last time", cx, row(0.36f), 1, labelColor);
		if (never) strcpy(buf, "--:--");
		else FormatTime(s.openMs, buf, sizeof(buf));
		Text(c, buf, cx, row(0.52f), FitSize(buf, maxW, mid), open ? COLOR_TEXT : COLOR_DIM);

		Text(c, "raids", cx, row(0.73f), 1, labelColor);
		snprintf(buf, sizeof(buf), "%u", (unsigned)s.raids);
		Text(c, buf, cx, row(0.88f), FitSize(buf, maxW, mid), COLOR_TEXT);
	}
}
