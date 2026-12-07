// Theft4-NX (U52f ST4, docs/switch-port/31 section 5): the streaming loader's completion ring with the finished slots
// first. Pure: tools/ultimate/test_stream_ooo_rule.cpp tests it on the host.
//
// The loader's pump (sub_82643060) completes ring[(head + 1) & 7] while its event is signalled, in ring order, and stops
// at the first slot still reading: a slow read at the head held every finished one behind it. Before the game's update
// (sub_82643388), the in-flight window ring[head + 1 .. head + in_flight] is reordered so the finished slots come first,
// each group in its old order. The set of slots, the head, the count and the dispatch's view (it finds a slot by
// scanning the ring) are unchanged; only the order of completion moves.
#pragma once

#include <cstdint>

namespace theft4::stream_ooo {

// ring: the 8 slot pointers; done[k]: whether the slot at window position k (ring[(head + 1 + k) & 7]) is finished.
// Returns the number of finished slots moved ahead of an unfinished one (0: nothing to do, the ring is untouched).
inline uint32_t FinishedFirst(uint32_t ring[8], uint32_t head, uint32_t in_flight, const bool done[8]) {
  if (in_flight > 8) in_flight = 8;
  uint32_t window[8], order[8];
  uint32_t n = 0, moved = 0;
  bool blocked = false;
  for (uint32_t k = 0; k < in_flight; ++k) {
    window[k] = ring[(head + 1 + k) & 7];
    if (done[k]) {
      order[n++] = window[k];
      moved += blocked ? 1 : 0;
    } else {
      blocked = true;
    }
  }
  if (!moved) return 0;
  for (uint32_t k = 0; k < in_flight; ++k)
    if (!done[k]) order[n++] = window[k];
  for (uint32_t k = 0; k < in_flight; ++k) ring[(head + 1 + k) & 7] = order[k];
  return moved;
}

}  // namespace theft4::stream_ooo
