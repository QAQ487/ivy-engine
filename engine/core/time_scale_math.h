/**===========================================================================
 File   : time_scale_math.h
 Brief  : Pure time-scale rules shared by DebugSystem (no engine / D3D
          dependency; Linux-tested by tests/time_scale_math_test.cpp).
 ===========================================================================**/
#pragma once

#include <algorithm>
#include <cmath>

namespace time_scale {

// A script's game time scale (ScriptApi_SetGameTimeScale, v58): 0 pauses the
// world, 1 is normal speed. Non-finite -> 1; clamped to 0..1.
inline float ClampGameScale(float scale) {
	if (!std::isfinite(scale))
		return 1.0f;
	return std::clamp(scale, 0.0f, 1.0f);
}

// The multiplier the frame loop applies to dt. The editor F7 debug scale wins
// while it is not 1; otherwise the script's game scale times an active pulse.
inline float Effective(float debugScale, bool pulseActive, float pulseScale, float gameScale) {
	if (debugScale < 0.999f)
		return debugScale;
	const float pulse = pulseActive ? pulseScale : 1.0f;
	return pulse * ClampGameScale(gameScale);
}

} // namespace time_scale
