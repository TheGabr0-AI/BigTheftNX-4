// Theft4-NX (U52 DG5, docs/switch-port/31): the statistics of GTA IV's streaming loader sampled once a frame. Pure
// (no platform calls): tools/ultimate/test_stream_stats.cpp tests it on the host.
//
// The loader (sub_82643388 each frame: the completion pump sub_82643060, then the dispatch sub_82643168) keeps a ring of
// 8 slot pointers at +12564, the index of the last completed one at +12600 and the slots in flight at +12604. The pump
// completes in ring order only (it stops at the first slot not done), so a slow slot at the head holds the finished ones
// behind it; it also stops after 8 ms (the float at 0x820027C0). Each frame here: the count, the head index, the game's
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

}  // namespace theft4::stream_diag
