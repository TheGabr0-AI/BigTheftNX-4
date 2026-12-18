// BigTheftNX-4 (A4, G1): the gyro's stick arithmetic (gta4_gyro.cpp), apart so tools/ultimate/test_gyro_stick.cpp tests it.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace theft4::gyro {

// C5 (G4): steadiness, as MPayne2-nx's gyro.cpp Soft(): under `steady` deg/s the rate is scaled by rate/steady (a hand's
// tremor of a few tenths of a degree a second fades out), at and above it the rate is untouched: no lag, no inertia.
inline float Steady(float rate_dps, float steady) {
  const float r = std::fabs(rate_dps);
  return (steady > 0.0f && r < steady) ? rate_dps * (r / steady) : rate_dps;
}

// A rate (deg/s, after the bias) added to a stick value (-32767..32767). Past the deadzone the deflection starts at
// min_out (so the game's own stick dead zone does not eat slow turns) and reaches full at full_scale / sensitivity.
inline int16_t AddToStick(int16_t stick, float rate_dps, float sensitivity, float full_scale, float deadzone,
                          float min_out) {
  const float mag = std::fabs(rate_dps);
  if (!(mag > deadzone))  // also NaN
    return stick;
  float v = (mag - deadzone) * sensitivity / std::max(full_scale, 1.0f);
  v = std::min(1.0f, min_out + v * (1.0f - min_out));
  const float out = float(stick) + std::copysign(v * 32767.0f, rate_dps);
  return int16_t(std::clamp(out, -32767.0f, 32767.0f));
}

}  // namespace theft4::gyro
