// Theft4-NX (U52 DG5, docs/switch-port/31): the statistics of GTA IV's streaming loader sampled once a frame. Pure
// (no platform calls): tools/ultimate/test_stream_stats.cpp tests it on the host.
//
// The loader (sub_82679DB8 each frame: the completion pump sub_82679A90, then the dispatch sub_82679B98) keeps a ring of
// 8 slot pointers at +12564, the index of the last completed one at +12600 and the slots in flight at +12604. The pump
// completes in ring order only (it stops at the first slot not done), so a slow slot at the head holds the finished ones
// behind it; it also stops after 8 ms (the float at 0x82004E0C). Each frame here: the count, the head index, the game's
// own time of the update (+16, ms) and the manager's request counters.
#pragma once

#include <algorithm>
#include <cstdint>

namespace theft4::stream_diag {

struct Sample {
  uint32_t in_flight = 0;  // loader +12604, 0-8
  uint32_t head = 0;       // loader +12600, 0-7
  float update_ms = 0.0f;  // loader +16, the game's own time of its last update
  uint32_t requests[3] = {};  // manager +0x38, +0x3C, +0x40 (+0x40: the priority requests the dispatch serves first)
};

// Slots completed between two samples: the head moved by d (mod 8), at most `before` of them, and at least the drop of the
// count (the dispatch only adds). The smallest such number (8 when every slot was done and the head came round).
inline uint32_t Completions(const Sample& before, const Sample& now) {
  const uint32_t d = (now.head - before.head) & 7u;
  const uint32_t floor = before.in_flight > now.in_flight ? before.in_flight - now.in_flight : 0u;
  for (uint32_t c = d; c <= before.in_flight; c += 8)
    if (c >= floor) return c;
  return d;  // more than were in flight: two loader updates between the samples (or a torn read): the head's move
}

struct Stats {
  uint64_t frames = 0;
  uint64_t in_flight_sum = 0;
  uint64_t full = 0;     // frames with all 8 slots in flight
  uint64_t empty = 0;    // frames with none
  uint64_t stalled = 0;  // all 8 in flight and none completed since the last frame: the ring waits on its head
  uint64_t done = 0;     // slots completed
  uint32_t head_age = 0;        // frames the current head slot has been the oldest one in flight
  uint32_t head_age_max = 0;
  uint64_t head_waits = 0, head_age_sum = 0;  // completed heads, and the frames each was the oldest
  double update_ms_sum = 0.0;
  float update_ms_max = 0.0f;
  uint64_t over_budget = 0;  // frames whose update took more than the pump's 8 ms
  uint64_t requests_sum[3] = {};
  uint32_t requests_max[3] = {};
  bool have_last = false;
  Sample last{};

  void Add(const Sample& s, float budget_ms = 8.0f) {
    const uint32_t in_flight = std::min<uint32_t>(s.in_flight, 8u);
    ++frames;
    in_flight_sum += in_flight;
    full += in_flight == 8 ? 1 : 0;
    empty += in_flight == 0 ? 1 : 0;
    if (have_last) {
      const uint32_t c = Completions(last, s);
      done += c;
      if (c) {
        ++head_waits;
        head_age_sum += head_age;
        head_age = 0;
      } else if (in_flight) {
        ++head_age;
        head_age_max = std::max(head_age_max, head_age);
      }
      stalled += in_flight == 8 && last.in_flight == 8 && c == 0 ? 1 : 0;
    }
    update_ms_sum += s.update_ms;
    update_ms_max = std::max(update_ms_max, s.update_ms);
    over_budget += s.update_ms > budget_ms ? 1 : 0;
    for (int i = 0; i < 3; ++i) {
      requests_sum[i] += s.requests[i];
      requests_max[i] = std::max(requests_max[i], s.requests[i]);
    }
    last = s;
    have_last = true;
  }

  // A new interval: the sums start again, the last sample and the current head's age carry on.
  void Restart() {
    const Sample keep = last;
    const bool had = have_last;
    const uint32_t age = head_age;
    *this = Stats{};
    last = keep;
    have_last = had;
    head_age = age;
  }
};

// C3 A1: GTA IV's streaming buddy heap (EU 0x82B29528, 272 MiB in 8 KiB units), as the game's code keeps it.
// sub_82847C08 stores +12 = unit * (count - 1) and +16 = unit, then sub_82871228 builds the tree at +20 over count - 1 =
// 34815 units (not 34816): +24 units, +28 used units, +32 + 4t units in use by tag t (the allocating thread's word at
// r13+1696), +96 + 2k live allocations of 2^k units, +128 + 2k free blocks of 2^k units, +160 + 2k their list heads
// (0xFFFF: none). An allocation rounds up to 2^k units, k <= 15 (sub_82870E80); a free merges buddies (sub_82870F88).
// The game's own getters: free = (units - used) * unit (sub_82847E20), largest = the highest non-empty list (sub_82847E58).
constexpr uint32_t kHeapUnit = 8192, kHeapUnits = 34815;
struct HeapWords {
  uint32_t span = 0, unit = 0, units = 0, used = 0;  // +12, +16, +24, +28
  uint32_t by_tag[16] = {};
  uint16_t live[16] = {}, free_blocks[16] = {}, head[16] = {};
};
struct HeapNow {
  uint64_t total = 0, used = 0, free = 0, listed = 0, largest = 0;  // bytes; listed: in the free lists (<= free)
  uint32_t blocks = 0;                                                // free blocks in the lists
  double fragmentation() const { return listed ? 1.0 - double(largest) / double(listed) : 0.0; }
};
// False when the words are not the built heap (not yet built, another executable) or do not agree with each other (an
// allocation on another thread between two loads): that sample is skipped, never guessed. A3 HP1: 'units' is the heap's
// unit count as built (34815 + the units t4_stream_heap_extra_mb added).
inline bool DecodeHeap(const HeapWords& w, HeapNow& h, uint32_t units = kHeapUnits) {
  if (w.unit != kHeapUnit || w.units != units || w.span != kHeapUnit * units || w.used > w.units) return false;
  HeapNow out;
  for (int k = 0; k < 16; ++k) {
    if ((w.free_blocks[k] == 0) != (w.head[k] == 0xFFFF) || (w.head[k] != 0xFFFF && w.head[k] >= w.units)) return false;
    out.listed += uint64_t(w.free_blocks[k]) << k;
    out.blocks += w.free_blocks[k];
    if (w.free_blocks[k]) out.largest = uint64_t(1) << k;
  }
  if (out.listed > w.units - w.used) return false;
  out.total = uint64_t(w.units) * w.unit;
  out.used = uint64_t(w.used) * w.unit;
  out.free = out.total - out.used;
  out.listed *= w.unit;
  out.largest *= w.unit;
  h = out;
  return true;
}

}  // namespace theft4::stream_diag
