// Theft4-NX (A3 HP1): GTA IV's streaming heap made larger at its construction (gta4_stream_heap.h).
//
// Why (C3b-A2 on the console, docs/A3_PERF_PLAN.md section 2): the streaming memory sits at its 221.5 MiB limit, and the
// deepest room-making stage of the frame reached 5 (entities on screen, beyond their radius, given up) in 19 % of the
// frames with requests queued and 2 (a ped or vehicle too) in 31 %; 45 % of the bytes read in the gameplay window had
// been read before. The limit lives in a 272 MiB heap: raising it alone (ST1) finds only ~8 MiB. C1 measured ~48 MiB of the 512 MiB guest
// physical memory free at the session's peak (+52 MB did not fit by 3.8 MiB). This adds 16 MiB steps to the heap at its
// construction; gta4_stream_diag.cpp moves the streaming limit up by the same amount, so the heap's other users keep the
// room they had. The buddy heap's unit index is 16 bits (0xFFFF ends a list, sub_82871228): at most 65534 units.
//
// A4 HEAP32 (docs/A4_PLAN.md): the larger heap only when it can be had, else the game's 272 MiB and no crash. Before the
// allocation, the guest physical heap's largest free run must hold it (HeapBytes); if the allocation still returns 0
// (another thread took the room in between), the generated code asks again for the game's size (AfterFailedAlloc).
// Either way ExtraBytes() is 0 and the streaming limit stays the game's.
#include "gta4_stream_heap.h"

#include <algorithm>
#include <atomic>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>

REXCVAR_DEFINE_INT32(t4_stream_heap_extra_mb, 0, "Theft4/Streaming",
                     "A3 HP1: MiB added to GTA IV's 272 MiB streaming heap when the game builds it (16 MiB steps; the "
                     "streaming limit moves up by the same amount). 0: the game's heap. Guest physical memory is 512 MiB: "
                     "measure the least free ([c1mem], t4_c1_mem_diag) before using it. Read at start")
    .range(0, 64)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace theft4::stream_heap {
namespace {

std::atomic<uint32_t> g_extra{0};      // the bytes added, once the heap was given them
std::atomic<bool> g_fell_back{false};  // HEAP32: the extra was refused or its allocation failed: the game's sizes

uint32_t WantedExtra() {
  if (g_fell_back.load(std::memory_order_relaxed)) return 0;
  const int32_t mb = std::clamp(int32_t(REXCVAR_GET(t4_stream_heap_extra_mb)), 0, 64) / 16 * 16;
  return uint32_t(mb) << 20;
}

// The guest physical heap now: its largest free run and its free bytes (false if it cannot be read).
bool PhysicalFree(uint32_t& largest, uint64_t& free_total) {
  auto* runtime = rex::Runtime::instance();
  auto* heap = runtime && runtime->memory() ? runtime->memory()->GetPhysicalHeap() : nullptr;
  if (!heap) return false;
  largest = 0, free_total = 0;
  const uint64_t end = uint64_t(heap->heap_base()) + heap->heap_size();
  for (uint64_t addr = heap->heap_base(), steps = 0; addr < end && steps < (1u << 20); ++steps) {
    rex::memory::HeapAllocationInfo info;
    if (!heap->QueryRegionInfo(uint32_t(addr), &info) || !info.region_size) return false;
    if (!info.state) largest = std::max(largest, info.region_size), free_total += info.region_size;
    addr += info.region_size;
  }
  return true;
}

}  // namespace

uint32_t HeapBytes(uint32_t game) {
  if (game != kGameBytes) return game;
  const uint32_t extra = WantedExtra();
  if (!extra) return game;
  uint32_t largest = 0;
  uint64_t free_total = 0;
  const bool read = PhysicalFree(largest, free_total);
  if (!read || largest < game + extra) {
    g_fell_back.store(true, std::memory_order_relaxed);
    if (read)
      REXLOG_WARN("[stream-heap] HEAP32: {} MiB asked, the largest free run of guest physical memory is {:.1f} MiB "
                  "({:.1f} MiB free): the game's 272 MiB heap", (game + extra) >> 20, largest / 1048576.0,
                  free_total / 1048576.0);
    else
      REXLOG_WARN("[stream-heap] HEAP32: {} MiB asked, guest physical memory not readable: the game's 272 MiB heap",
                  (game + extra) >> 20);
    return game;
  }
  g_extra.store(extra, std::memory_order_relaxed);
  REXLOG_INFO("[stream-heap] HP1: the streaming heap gets {} MiB instead of 272 ({} + {} MiB; t4_stream_heap_extra_mb); "
              "guest physical before it: largest free run {:.1f} MiB, {:.1f} MiB free",
              (game + extra) >> 20, game >> 20, extra >> 20, largest / 1048576.0, free_total / 1048576.0);
  return game + extra;
}

uint32_t AfterFailedAlloc() {
  const uint32_t extra = g_extra.exchange(0, std::memory_order_relaxed);
  g_fell_back.store(true, std::memory_order_relaxed);
  REXLOG_WARN("[stream-heap] HEAP32: the {} MiB allocation failed: asking for the game's 272 MiB again",
              (kGameBytes + extra) >> 20);
  return kGameBytes;
}

uint32_t HeapUnits(uint32_t game) {
  if (game != kGameUnits) return game;
  const uint32_t units = game + WantedExtra() / kUnit;
  return units <= 65534 ? units : game;
}

uint32_t TreeBytes(uint32_t game) {
  if (game != kGameTree) return game;
  const uint32_t units = HeapUnits(kGameUnits);
  const uint32_t bytes = (units * 6 + 0xFFFu) & ~0xFFFu;  // 6 bytes a unit (sub_82871228), the game's page rounding
  return std::max(game, bytes);  // a later fallback keeps this larger tree: the heap uses the units it is given
}

uint32_t ExtraBytes() { return g_extra.load(std::memory_order_relaxed); }

}  // namespace theft4::stream_heap
