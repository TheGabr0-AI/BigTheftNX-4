// U52 DG5: host test of ultimate/app/src/cpu/gta4_stream_stats.h.
// clang++ -O2 -std=c++20 -Wall -I ultimate/app/src tools/ultimate/test_stream_stats.cpp -o out/u52/host-tests/test_stream_stats
#include <cstdio>
#include <cstdlib>

#include "cpu/gta4_stream_stats.h"

using namespace theft4::stream_diag;

static int failures = 0;
#define CHECK(x)                                                \
  do {                                                          \
    if (!(x)) {                                                 \
      std::printf("FAIL line %d: %s\n", __LINE__, #x);           \
      ++failures;                                               \
    }                                                           \
  } while (0)

static Sample S(uint32_t in_flight, uint32_t head, float ms = 1.0f) {
  Sample s;
  s.in_flight = in_flight;
  s.head = head;
  s.update_ms = ms;
  return s;
}

int main() {
  // Completions: the head's move, bounded by what was in flight, at least the count's drop.
  CHECK(Completions(S(3, 0), S(1, 2)) == 2);
  CHECK(Completions(S(8, 5), S(8, 5)) == 0);   // nothing moved
  CHECK(Completions(S(8, 5), S(8, 7)) == 2);   // 2 done, 2 dispatched again
  CHECK(Completions(S(8, 6), S(8, 1)) == 3);   // wraps round the ring
  CHECK(Completions(S(8, 3), S(0, 3)) == 8);   // all 8 done: the head came round
  CHECK(Completions(S(2, 3), S(0, 1)) == 6);   // more than were in flight (two updates between samples): the head's move
  CHECK(Completions(S(0, 4), S(3, 4)) == 0);   // only dispatched

  Stats st;
  st.Add(S(8, 0, 2.0f));
  st.Add(S(8, 0, 9.0f));   // stalled: all 8, none done
  st.Add(S(8, 0, 3.0f));   // stalled again
  st.Add(S(7, 1, 1.0f));   // one done after 3 frames as the oldest
  st.Add(S(0, 0, 1.0f));   // 7 done
  CHECK(st.frames == 5);
  CHECK(st.full == 3 && st.empty == 1);
  CHECK(st.stalled == 2);
  CHECK(st.done == 8);
  CHECK(st.head_age_max == 2);
  CHECK(st.head_waits == 2 && st.head_age_sum == 2);
  CHECK(st.over_budget == 1);
  CHECK(st.update_ms_max == 9.0f);

  st.Restart();
  CHECK(st.frames == 0 && st.done == 0 && st.have_last);
  st.Add(S(2, 2));      // against the carried last sample (none in flight, head 0)
  CHECK(st.done == 2);  // dispatched and completed between two samples: the head's move counts

  // C3 A1: the heap as sub_82800880 leaves it: 34815 = 0x87FF units, free blocks of 2^15 and 2^10 .. 2^0 units.
  HeapWords w;
  w.span = kHeapUnit * kHeapUnits, w.unit = kHeapUnit, w.units = kHeapUnits, w.used = 0;
  for (int k = 0; k < 16; ++k) {
    const bool has = k == 15 || k <= 10;
    w.free_blocks[k] = has ? 1 : 0;
    w.head[k] = has ? uint16_t(k) : 0xFFFF;  // any node index below the unit count
  }
  HeapNow h;
  CHECK(DecodeHeap(w, h));
  CHECK(h.total == uint64_t(kHeapUnits) * kHeapUnit && h.free == h.total && h.listed == h.total);
  CHECK(h.largest == (uint64_t(1) << 15) * kHeapUnit && h.blocks == 12);
  CHECK(h.fragmentation() > 0.05 && h.fragmentation() < 0.07);  // 2047 of 34815 units outside the largest block

  HeapWords bad = w;
  bad.units = 34816;  // what C3b expected: not this heap
  CHECK(!DecodeHeap(bad, h));
  bad = w;
  bad.head[3] = 0xFFFF;  // a count without a list (torn read)
  CHECK(!DecodeHeap(bad, h));
  bad = w;
  bad.used = 2;  // more free units in the lists than the counter allows (torn read)
  CHECK(!DecodeHeap(bad, h));
  bad = w;
  bad.used = 1, bad.free_blocks[0] = 0, bad.head[0] = 0xFFFF;  // one unit taken
  CHECK(DecodeHeap(bad, h) && h.used == kHeapUnit && h.listed == h.free);

  // A3 HP1: the heap built 32 MiB larger (34815 + 4096 = 38911 = 0x97FF units: blocks of 2^15, 2^12, 2^10 .. 2^0).
  const uint32_t grown = kHeapUnits + (32u << 20) / kHeapUnit;
  HeapWords g = w;
  g.units = grown, g.span = kHeapUnit * grown;
  g.free_blocks[12] = 1, g.head[12] = 12;
  CHECK(!DecodeHeap(g, h));  // not the game's heap size
  CHECK(DecodeHeap(g, h, grown));
  CHECK(h.total == uint64_t(grown) * kHeapUnit && h.free == h.total && h.listed == h.total && h.blocks == 13);
  CHECK(!DecodeHeap(w, h, grown));  // the game's heap read as the grown one: refused

  if (failures) {
    std::printf("test_stream_stats: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("test_stream_stats: all checks passed\n");
  return 0;
}
