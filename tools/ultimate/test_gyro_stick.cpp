// BigTheftNX-4 (A4, G1): host test of the gyro's stick arithmetic (ultimate/app/src/cpu/gta4_gyro.h).
//   g++ -std=c++20 -O1 -I ultimate/app/src/cpu tools/ultimate/test_gyro_stick.cpp -o test_gyro_stick && ./test_gyro_stick
#include <cassert>
#include <cmath>
#include <cstdio>

#include "gta4_gyro.h"

using theft4::gyro::AddToStick;

int main() {
  // Inside the deadzone, or NaN: the stick untouched.
  assert(AddToStick(1234, 1.0f, 1.0f, 180.0f, 1.5f, 0.18f) == 1234);
  assert(AddToStick(-50, -1.5f, 1.0f, 180.0f, 1.5f, 0.18f) == -50);
  assert(AddToStick(7, std::nanf(""), 1.0f, 180.0f, 1.5f, 0.18f) == 7);
  // Just past the deadzone: at least min_out of a full stick, the rate's sign.
  const int16_t a = AddToStick(0, 2.0f, 1.0f, 180.0f, 1.5f, 0.18f);
  assert(a >= int16_t(0.18f * 32767) && a < int16_t(0.19f * 32767));
  assert(AddToStick(0, -2.0f, 1.0f, 180.0f, 1.5f, 0.18f) == -a);
  // Full scale (past the deadzone by full_scale): a full stick; more is clamped.
  assert(AddToStick(0, 181.5f, 1.0f, 180.0f, 1.5f, 0.18f) == 32767);
  assert(AddToStick(0, 5000.0f, 1.0f, 180.0f, 1.5f, 0.18f) == 32767);
  assert(AddToStick(-32767, -5000.0f, 1.0f, 180.0f, 1.5f, 0.18f) == -32767);
  // Added to the stick's own deflection, clamped at the edge.
  assert(AddToStick(30000, 181.5f, 1.0f, 180.0f, 1.5f, 0.18f) == 32767);
  assert(AddToStick(10000, -181.5f, 1.0f, 180.0f, 1.5f, 0.18f) == 10000 - 32767);
  // Monotonic in the rate, and sensitivity scales it.
  int16_t prev = 0;
  for (float r = 2.0f; r < 180.0f; r += 1.0f) {
    const int16_t v = AddToStick(0, r, 1.0f, 180.0f, 1.5f, 0.18f);
    assert(v >= prev);
    prev = v;
  }
  assert(AddToStick(0, 50.0f, 2.0f, 180.0f, 1.5f, 0.0f) > AddToStick(0, 50.0f, 1.0f, 180.0f, 1.5f, 0.0f));
  // C5 Steady: continuous at the threshold, untouched above it, sign kept, faded below, off at 0.
  using theft4::gyro::Steady;
  assert(Steady(10.0f, 2.0f) == 10.0f && Steady(-10.0f, 2.0f) == -10.0f);
  assert(std::fabs(Steady(2.0f, 2.0f) - 2.0f) < 1e-6f && std::fabs(Steady(1.999f, 2.0f) - 1.998f) < 1e-3f);
  assert(Steady(1.0f, 2.0f) == 0.5f && Steady(-1.0f, 2.0f) == -0.5f);
  assert(Steady(0.3f, 0.0f) == 0.3f);
  std::puts("test_gyro_stick: PASS");
  return 0;
}
