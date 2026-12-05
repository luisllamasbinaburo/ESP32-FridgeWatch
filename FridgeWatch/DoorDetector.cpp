#include "DoorDetector.h"
#include "Config.h"
#include <math.h>

static float Dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float Norm(const float a[3]) { return sqrtf(Dot(a, a)); }

void DoorDetector::Begin(uint32_t nowMs)
{
	_state = DoorState::Calibrating;
	_calStartMs = nowMs;
	_calSamples = 0;
	for (int i = 0; i < 3; i++) _calAccel[i] = _calGyro[i] = 0;
	_angle = _prevRate = 0;
	_lastMs = nowMs;
}

void DoorDetector::Update(uint32_t nowMs, const float accel[3], const float gyro[3])
{
	_justOpened = _justClosed = false;
	float dt = (nowMs - _lastMs) / 1000.0f;
	_lastMs = nowMs;
	if (dt > 0.1f) dt = 0.1f;   // after a stall, better to lose a bit of angle than to add a big wrong step

	if (_state == DoorState::Calibrating)
	{
		Calibrate(nowMs, accel, gyro);
		return;
	}

	// Rotation around the vertical axis = rotation of the door
	float g[3] = { gyro[0] - _bias[0], gyro[1] - _bias[1], gyro[2] - _bias[2] };
	const float rate = Dot(g, _up);
	_angle += (rate + _prevRate) / 2 * dt;
	_prevRate = rate;

	const bool still = Norm(g) < Settings::STILL_DPS;
	const float absAngle = fabsf(_angle);
	// A bump in the acceleration while the door swings back is the door hitting the frame.
	// While it swings open there are bumps too (the pull, the centripetal acceleration): ignored.
	const bool closing = rate * _angle <= 0;
	const bool slam = closing && fabsf(Norm(accel) - 1) > Settings::SLAM_G;

	if (_state == DoorState::Closed)
	{
		if (absAngle > Settings::OPEN_ANGLE_DEG)
			Open(nowMs);
		else if (slam)
			_angle = 0;   // a bump with the door closed: it is surely at 0
		else if (still)
		{
			// A closed door does not move: whatever angle is left is gyro drift. Let it relax to 0
			// and keep learning the gyro bias, which changes with temperature (and it is a fridge).
			_angle *= expf(-dt / Settings::ZERO_DRIFT_S);
			const float k = dt / Settings::BIAS_TRACK_S;
			for (int i = 0; i < 3; i++) _bias[i] += (gyro[i] - _bias[i]) * k;
		}
	}
	else if (_state == DoorState::Open)
	{
		// Closed when back near 0, or when the door hits the frame on the way back
		if (absAngle < Settings::CLOSE_ANGLE_DEG || (slam && absAngle < Settings::SLAM_MAX_ANGLE_DEG))
		{
			if (slam) _angle = 0;
			Close(nowMs);
		}
	}
}

void DoorDetector::Calibrate(uint32_t nowMs, const float accel[3], const float gyro[3])
{
	// Start again if the device moves: the averages would be wrong
	const bool moving = fabsf(Norm(accel) - 1) > 0.1f || Norm(gyro) > 20;
	if (moving)
	{
		Begin(nowMs);
		return;
	}

	for (int i = 0; i < 3; i++)
	{
		_calAccel[i] += accel[i];
		_calGyro[i] += gyro[i];
	}
	_calSamples++;

	if (nowMs - _calStartMs < Settings::CALIBRATION_MS || _calSamples < 10) return;

	// The accelerometer at rest reads +1 g pointing up (the reaction to gravity)
	const float n = Norm(_calAccel);
	for (int i = 0; i < 3; i++)
	{
		_up[i] = _calAccel[i] / n;
		_bias[i] = _calGyro[i] / _calSamples;
	}
	_angle = _prevRate = 0;
	_state = DoorState::Closed;
}

void DoorDetector::Open(uint32_t nowMs)
{
	_state = DoorState::Open;
	_openSinceMs = nowMs;
	if (_raids < 65535) _raids++;
	_justOpened = true;
}

void DoorDetector::Close(uint32_t nowMs)
{
	_state = DoorState::Closed;
	_lastOpenMs = nowMs - _openSinceMs;
	_justClosed = true;
}

FridgeStatus DoorDetector::Status(uint32_t nowMs) const
{
	FridgeStatus s;
	s.state = _state;
	s.angleDeg = _angle;
	s.raids = _raids;
	s.openMs = _state == DoorState::Open ? nowMs - _openSinceMs : _lastOpenMs;
	s.alarm = _state == DoorState::Open && s.openMs >= Settings::DOOR_ALARM_S * 1000;
	return s;
}
