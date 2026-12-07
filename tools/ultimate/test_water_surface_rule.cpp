// U52f WS1: host test of ultimate/app/src/cpu/gta4_water_surface_rule.h.
// clang++ -O2 -std=c++20 -Wall -I ultimate/app/src tools/ultimate/test_water_surface_rule.cpp -o out/u52f/host-tests/test_water_surface_rule
#include <cstdio>

#include "cpu/gta4_water_surface_rule.h"

using theft4::water_surface::Rule;

static int failures = 0;
#define CHECK(x)                                      \
  do {                                                \
    if (!(x)) {                                       \
      std::printf("FAIL line %d: %s\n", __LINE__, #x); \
      ++failures;                                     \
    }                                                 \
  } while (0)

int main() {
  constexpr uint32_t A = 0x10001000, B = 0x10002000, OTHER = 0x10009000, NONE = 0x83125590;
  Rule r;
  CHECK(r.Correct(A) == A);  // nothing learnt: the game's global

  // Frame 1: the water phase locks A, steps from B; the scene's global names A (this frame's): kept.
  r.OnLock(OTHER);
  r.OnLock(A);
  r.OnWaterStep(B);
  CHECK(r.written == A);
  r.OnLock(OTHER);  // the scene's own targets: not a water surface
  CHECK(r.written == A);
  CHECK(r.Correct(A) == A);
  // The main thread already built frame 2 (global = B, frame 2's target, this frame's source): given A.
  CHECK(r.Correct(B) == A);
  CHECK(r.Correct(NONE) == NONE);  // no water: untouched
  CHECK(r.Correct(0) == 0);

  // Frame 2: locks B, steps from A.
  r.OnLock(B);
  r.OnWaterStep(A);
  CHECK(r.Correct(A) == B && r.Correct(B) == B);

  // A reset frame (lock, no step): the lock alone says which surface was drawn.
  r.OnLock(A);
  CHECK(r.Correct(B) == A);

  // A step with no lock before it (or the same target): learns nothing.
  Rule q;
  q.OnWaterStep(A);
  CHECK(q.pair[0] == 0 && q.Correct(A) == A);
  q.OnLock(A);
  q.OnWaterStep(A);
  CHECK(q.pair[0] == 0);

  if (failures) {
    std::printf("test_water_surface_rule: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("test_water_surface_rule: all checks passed\n");
  return 0;
}
