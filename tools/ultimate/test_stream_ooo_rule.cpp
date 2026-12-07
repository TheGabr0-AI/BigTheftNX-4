// U52f ST4: host test of ultimate/app/src/cpu/gta4_stream_ooo_rule.h.
// clang++ -O2 -std=c++20 -Wall -I ultimate/app/src tools/ultimate/test_stream_ooo_rule.cpp -o out/u52f/host-tests/test_stream_ooo_rule
#include <cstdio>
#include <cstring>

#include "cpu/gta4_stream_ooo_rule.h"

using theft4::stream_ooo::FinishedFirst;

static int failures = 0;
#define CHECK(x)                                      \
  do {                                                \
    if (!(x)) {                                       \
      std::printf("FAIL line %d: %s\n", __LINE__, #x); \
      ++failures;                                     \
    }                                                 \
  } while (0)

int main() {
  {  // head 2: window ring[3..6] = 30 40 50 60; 40 and 60 finished behind a reading 30
    uint32_t ring[8] = {0, 10, 20, 30, 40, 50, 60, 70};
    const bool done[8] = {false, true, false, true};
    CHECK(FinishedFirst(ring, 2, 4, done) == 2);
    const uint32_t want[8] = {0, 10, 20, 40, 60, 30, 50, 70};
    CHECK(std::memcmp(ring, want, sizeof ring) == 0);
  }
  {  // already in order (finished at the head, then reading): untouched
    uint32_t ring[8] = {0, 10, 20, 30, 40, 50, 60, 70};
    const bool done[8] = {true, true, false, false};
    CHECK(FinishedFirst(ring, 2, 4, done) == 0);
    CHECK(ring[3] == 30 && ring[4] == 40 && ring[5] == 50 && ring[6] == 60);
  }
  {  // the window wraps round the ring: head 6, 4 in flight = ring[7], ring[0], ring[1], ring[2]
    uint32_t ring[8] = {100, 110, 120, 130, 140, 150, 160, 170};
    const bool done[8] = {false, false, true, false};
    CHECK(FinishedFirst(ring, 6, 4, done) == 1);
    CHECK(ring[7] == 110 && ring[0] == 170 && ring[1] == 100 && ring[2] == 120);
    CHECK(ring[3] == 130 && ring[6] == 160);  // outside the window: untouched
  }
  {  // none in flight, none finished, all finished: untouched
    uint32_t ring[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    const bool none[8] = {};
    const bool all[8] = {true, true, true, true, true, true, true, true};
    CHECK(FinishedFirst(ring, 0, 0, all) == 0);
    CHECK(FinishedFirst(ring, 0, 8, none) == 0);
    CHECK(FinishedFirst(ring, 0, 8, all) == 0);
    CHECK(ring[0] == 1 && ring[7] == 8);
  }
  if (failures) {
    std::printf("test_stream_ooo_rule: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("test_stream_ooo_rule: all checks passed\n");
  return 0;
}
