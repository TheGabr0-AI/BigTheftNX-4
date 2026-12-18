// Theft4-NX (U52 DG5, docs/switch-port/31): where GTA IV's streaming waits, sampled once a frame.
//
// Why. U50/U51 on the console: with the SD fast (U50 launch 2, 0.96 ms a read, the streamer idle ~75 % of the time) the
// pop-in stayed. Between the game's request and the screen the [io] lines see the reads only. This samples the loader
// that feeds pgStreamer (EU addresses, gta4_stream_stats.h): how many of its 8 slots are in flight, how often all 8 wait
// on the oldest (the completion pump goes in ring order), how many complete a second, the game's own time of each
// update against the pump's 8 ms, and the manager's request counters. Reads only (aligned words the game thread
// writes; a torn pair costs one sample). Off with t4_stream_diag = false; another executable leaves it off (logged).
#include "gta4_stream_diag.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdint>
#include <string>

#include <fmt/format.h>
#include <atomic>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>

#include "gta4_stream_heap.h"
#include "gta4_stream_stats.h"

REXCVAR_DEFINE_BOOL(t4_stream_diag, true, "Theft4/Diagnostics",
                    "U52 DG5: GTA IV's streaming loader sampled once a frame (slots in flight, completions, the oldest "
                    "slot's wait, the game's update time, request counters), a [stream] line every 10 s. Reads only. Live");
REXCVAR_DECLARE(bool, t4_c1_mem_diag);  // Cycle 1 S1 (sdk xboxkrnl_memory.cpp): the [c1mem] line below
// C3 (docs/C3_AUDIT.md §6, ST1): the streaming budget inside the game's own heap. The game sets the manager's physical
// limit (+0x2C) to min(stream.ini, heap) = 221.5 MiB; its buddy heap (0x82B29528, 272 MiB, ~22 MiB other users per
// ReLiberty's issue #32) is not grown, so no guest physical memory is added. ReLiberty measured 245 MB "nearly as good"
// as its +52 MB heap. The guard keeps 'reserve' MiB of the heap free for its other users: below it the limit stops at
// the streamer's use (it evicts, as the game does at its own limit). Off (0) = the game's limit, untouched.
REXCVAR_DEFINE_INT32(t4_stream_budget_mb, 0, "Theft4/Streaming",
                     "C3 ST1: the game's physical streaming limit in MiB, raised inside its own 272 MiB heap (no memory "
                     "added). 0: the game's own (221.5 MiB). Never below the game's. Experimental: Switch test first");
REXCVAR_DEFINE_INT32(t4_stream_budget_reserve_mb, 16, "Theft4/Streaming",
                     "C3 ST1: with t4_stream_budget_mb, the MiB of the game's streaming heap always left to its other "
                     "users; below it the limit holds at the streamer's current use");

namespace theft4::stream_diag {
namespace {

constexpr uint32_t kManager = 0x82A9AA7C;  // C6-TU8: EU 0x82A2EEB4 (27 votes, maps/find_data.py)     // the streaming manager (sub_822D30B8 constructs it: sub_824E1468)
constexpr uint32_t kLoaderPtr = 0x82D4763C;   // the loader's pointer (sub_822D30B8 stores it)
constexpr uint32_t kBudget = 0x82004E0C;      // the completion pump's float budget, ms (lfs f31 in sub_82679A90)
constexpr uint32_t kHead = 12600, kInFlight = 12604, kUpdateMs = 16;  // the ring of 8 slot pointers is at +12564

struct Word {
  uint32_t address, value;
};
constexpr Word kExpected[] = {
    {0x82678F70, 0x8063313C},  // C6-TU8: EU 82642550 (the only such getter)  // lwz r3,12604(r3): the loader's in-flight count getter
    {0x82678F74, 0x4E800020},  // blr
    {0x825132A0, 0x3D600320},  // C6-TU8: EU 824E1468 (the only lis r11,800)  // lis r11,800: the manager's two 50 MiB limits
    {kBudget, 0x41000000},     // 8.0f
};

uint8_t* Guest(uint32_t address) {
  auto* runtime = rex::Runtime::instance();
  return runtime && runtime->memory() ? runtime->memory()->TranslateVirtual<uint8_t*>(address) : nullptr;
}

uint32_t Load(uint32_t address) {
  const uint8_t* p = Guest(address);
  return p ? rex::memory::load_and_swap<uint32_t>(p) : 0;
}

uint16_t Load16(uint32_t address) {
  const uint8_t* p = Guest(address);
  return p ? rex::memory::load_and_swap<uint16_t>(p) : 0xFFFF;
}

int g_state = 0;  // 0 not checked, 1 ok, -1 another executable
Stats g_stats;

// C3 M1, fixed in A1: the game's streaming buddy heap (built in sub_821B3770: 272 MiB, constructor count 34816, tree over
// 34815 units; layout in gta4_stream_stats.h, DecodeHeap). C3b expected 34816 units, so it never read the heap and the
// [stream] heap line never came. Loads only: the heap is never written.
constexpr uint32_t kHeap = 0x82B29528;
HeapWords g_heap_words;  // the last words read (the tags are logged from these)
// A3 HP1: the units the heap was built with (the game's 34815, plus those t4_stream_heap_extra_mb added).
uint32_t HeapUnitsBuilt() { return kHeapUnits + theft4::stream_heap::ExtraBytes() / kHeapUnit; }
bool ReadHeap(HeapNow& h) {
  HeapWords& w = g_heap_words;
  w.span = Load(kHeap + 12), w.unit = Load(kHeap + 16), w.units = Load(kHeap + 24), w.used = Load(kHeap + 28);
  if (w.unit != kHeapUnit || w.units != HeapUnitsBuilt()) return false;  // not built yet: no more loads
  for (int i = 0; i < 16; ++i) {
    w.by_tag[i] = Load(kHeap + 32 + 4 * i);
    w.live[i] = Load16(kHeap + 96 + 2 * i);
    w.free_blocks[i] = Load16(kHeap + 128 + 2 * i);
    w.head[i] = Load16(kHeap + 160 + 2 * i);
  }
  return DecodeHeap(w, h, HeapUnitsBuilt());
}
uint64_t g_heap_free_min = UINT64_MAX;  // this report's least free heap bytes
uint64_t g_heap_largest_min = UINT64_MAX;  // this report's smallest "largest free block"
uint32_t g_heap_reads = 0, g_heap_torn = 0;  // this report's heap samples, and those skipped as inconsistent
uint32_t g_mem_wait = 0;  // frames with requests queued, a slot free and the streaming use >= 98 % of its limit (inferred)
// A1: how far the game went to make room. The dispatch (sub_82679610) asks the callback at 0x82D47638 (sub_821CFF10 ->
// sub_824E2980 on the object 0x82B586B0) for room before each request; it evicts in stages while the limits +0x20/+0x2C
// would be passed, the stage word at +72 reset to 0 on each call: 0-4 entities not on screen (0: also beyond their draw
// radius), 2 and 6 also one ped or vehicle of the population (sub_824E1DA8), 5 entities on screen beyond their radius,
// 6-7 any entity; 7 with nothing left: the request waits. Read once a frame: the stage of the frame's last call.
constexpr uint32_t kSpaceStage = 0x82B586B0 + 72;
constexpr Word kSpaceCode[] = {
    {0x821CFF1C, 0x386A6960},  // addi r3,r10,26976: the callback's object 0x82B586B0
    {0x824E29D4, 0x3BDD0048},  // addi r30,r29,72: the stage word
};
int g_space_ok = 0;  // 0 not checked, 1 ok, -1 not this code
uint32_t g_space_frames[8] = {};  // frames with requests queued, by the last stage reached
// A2: every call through the callback (the dispatch's, not the game's two direct calls), its stage after it: the frame's
// deepest (kNoStage: no call this frame), and this report's calls.
constexpr uint32_t kNoStage = 0xFFFFFFFF;
std::atomic<uint32_t> g_frame_deepest{kNoStage};
std::atomic<uint32_t> g_space_calls{0};
uint32_t g_deep_frames[8] = {};  // frames with requests queued, by the deepest stage of the frame's calls
// A1: ST1 stays disconnected until the heap line has been read on the console (the brief: no budget change in this
// phase). With it false the ST233/ST245 profiles do what they did in C3b: nothing.
constexpr bool kBudgetEnabled = false;
uint32_t g_game_limit = 0, g_set_limit = 0;  // the game's own +0x2C, and the last value written there
uint32_t g_budget_writes = 0, g_budget_held = 0;  // this report's writes / frames the guard held the limit

// ST1, once a frame on the game thread: the limit as configured, or held at the streamer's use while the heap's free
// bytes are under the reserve. The game's own value is taken back whenever the game writes +0x2C itself.
void ApplyBudget(const HeapNow& h) {
  const int32_t mb = REXCVAR_GET(t4_stream_budget_mb);
  const uint32_t now = Load(kManager + 0x2C);
  if (now && now != g_set_limit) g_game_limit = now;  // the game wrote it (start, or a new level)
  if (!g_game_limit) return;
  uint64_t want = g_game_limit;
  if (mb > 0) {
    const uint64_t reserve = uint64_t(std::max(0, int(REXCVAR_GET(t4_stream_budget_reserve_mb)))) << 20;
    want = std::max<uint64_t>(g_game_limit, std::min<uint64_t>(uint64_t(mb) << 20, h.total > reserve ? h.total - reserve : 0));
    if (h.total - h.used < reserve) {  // the heap's other users would be short: no more growth
      want = std::max<uint64_t>(g_game_limit, std::min<uint64_t>(want, Load(kManager + 0x30)));
      ++g_budget_held;
    }
  }
  if (uint32_t(want) != now && (mb > 0 || g_set_limit)) {  // key off: only undo our own write
    if (uint8_t* p = Guest(kManager + 0x2C)) {
      rex::memory::store_and_swap<uint32_t>(p, uint32_t(want));
      g_set_limit = uint32_t(want);
      ++g_budget_writes;
    }
  }
}
// A3 HP1: with the heap made larger (gta4_stream_heap.cpp), the streaming limit +0x2C moves up by the bytes added, so
// the heap's other users keep the room the game gave them (272 MiB - 221.5 MiB). Only up: never under the game's own
// value, and not at all if the game's value already counts the added bytes. While the heap's free bytes are under the
// reserve (t4_stream_budget_reserve_mb) the limit holds at the streamer's use, as ST1's guard did. ST1's own key
// (t4_stream_budget_mb) stays disconnected.
constexpr uint32_t kGameLimit = 0x0DD84000;  // the game's +0x2C with its 272 MiB heap (every C3 session)
uint32_t g_heap_limit_writes = 0, g_heap_limit_held = 0;  // this report's writes / frames held by the reserve
void ApplyHeapLimit(const HeapNow& h) {
  const uint32_t extra = theft4::stream_heap::ExtraBytes();
  if (!extra) return;
  const uint32_t now = Load(kManager + 0x2C);
  if (now && now != g_set_limit) g_game_limit = now;  // the game wrote it (start, or a new level)
  if (!g_game_limit) return;
  const uint64_t reserve = uint64_t(std::max(0, int(REXCVAR_GET(t4_stream_budget_reserve_mb)))) << 20;
  uint64_t want = std::max<uint64_t>(g_game_limit, uint64_t(kGameLimit) + extra);
  want = std::min<uint64_t>(want, h.total > reserve ? h.total - reserve : g_game_limit);
  if (h.total - h.used < reserve) {  // the heap's other users would be short: no growth past the current use
    want = std::max<uint64_t>(g_game_limit, std::min<uint64_t>(want, Load(kManager + 0x30)));
    ++g_heap_limit_held;
  }
  if (uint32_t(want) != now) {
    if (uint8_t* p = Guest(kManager + 0x2C)) {
      rex::memory::store_and_swap<uint32_t>(p, uint32_t(want));
      g_set_limit = uint32_t(want);
      ++g_heap_limit_writes;
    }
  }
}
uint32_t g_phys_peak_pages = 0;  // Cycle 1 S1: the physical heap's most reserved pages in this report's window

// Cycle 1 S1: the 512 MiB guest physical heap (reserved pages: everything the game, the kernel and Renut hold there).
const rex::memory::VirtualHeap* PhysicalHeap() {
  auto* runtime = rex::Runtime::instance();
  return runtime && runtime->memory() ? runtime->memory()->GetPhysicalHeap() : nullptr;
}
std::chrono::steady_clock::time_point g_since;
float g_budget_ms = 8.0f;

bool Checked() {
  if (g_state) return g_state > 0;
  for (const Word& w : kExpected) {
    if (Load(w.address) != w.value) {
      REXLOG_WARN("[stream] DG5: {:08X} holds {:08X}, not {:08X}: another executable, t4_stream_diag stays off",
                  w.address, Load(w.address), w.value);
      g_state = -1;
      return false;
    }
  }
  g_budget_ms = std::bit_cast<float>(Load(kBudget));
  REXLOG_INFO("[stream] DG5: GTA IV's streaming loader (pointer at {:08X}, 8 slots), manager {:08X}; the completion pump "
              "completes in ring order and stops after {:.1f} ms (float at {:08X})",
              kLoaderPtr, kManager, g_budget_ms, kBudget);
  g_state = 1;
  return true;
}

void Report(double seconds) {
  const Stats& s = g_stats;
  const double f = double(s.frames ? s.frames : 1);
  REXLOG_INFO(
      "[stream] {:.1f} s, {} frames: slots in flight mean {:.2f} of 8 (all 8 {:.0f} % of frames, none {:.0f} %); all 8 "
      "waiting on the oldest with none done {:.0f} % of frames; done {} ({:.1f}/s, {:.2f} a frame); the oldest waited "
      "mean {:.1f} max {} frames; the game's update mean {:.2f} ms max {:.2f} ms, over the pump's {:.0f} ms in {} frames; "
      "requests (manager +0x38) mean {:.0f} max {}, (+0x3C) mean {:.0f} max {}, priority (+0x40) mean {:.1f} max {}",
      seconds, s.frames, double(s.in_flight_sum) / f, 100.0 * double(s.full) / f, 100.0 * double(s.empty) / f,
      100.0 * double(s.stalled) / f, s.done, double(s.done) / seconds, double(s.done) / f,
      s.head_waits ? double(s.head_age_sum) / double(s.head_waits) : 0.0, s.head_age_max, s.update_ms_sum / f,
      double(s.update_ms_max), double(g_budget_ms), s.over_budget, double(s.requests_sum[0]) / f, s.requests_max[0],
      double(s.requests_sum[1]) / f, s.requests_max[1], double(s.requests_sum[2]) / f, s.requests_max[2]);
  // The two memory classes' limits (+0x20, +0x2C; 50 MiB by default, stream.ini can change them) and the words next to
  // them, raw: if a class's use sits at its limit while the slots stay idle, the limiter is memory, not the SD.
  REXLOG_INFO("[stream] manager +0x20..+0x34: {:08X} {:08X} {:08X} {:08X} {:08X} {:08X}", Load(kManager + 0x20),
              Load(kManager + 0x24), Load(kManager + 0x28), Load(kManager + 0x2C), Load(kManager + 0x30),
              Load(kManager + 0x34));
  // Cycle 1 S1 (docs/POST_BETA2_TECHNICAL_AUDIT.md §23): is there room for reliberty's +52 MB streaming heap (R-3)?
  if (REXCVAR_GET(t4_c1_mem_diag)) {
    if (const auto* heap = PhysicalHeap()) {
      const double page_mib = double(heap->page_size()) / 1048576.0;
      const double total = double(heap->total_page_count()) * page_mib;
      const double used = double(heap->reserved_page_count()) * page_mib;
      const double peak = double(g_phys_peak_pages) * page_mib;
      const double limit = double(Load(kManager + 0x2C)) / 1048576.0, use = double(Load(kManager + 0x30)) / 1048576.0;
      REXLOG_INFO("[c1mem] guest physical: in use {:.1f} of {:.1f} MiB, free {:.1f} MiB (peak in use {:.1f}, least free "
                  "{:.1f}); streaming use {:.1f} of its limit {:.1f} MiB ({:.0f} %); +52 MB would leave {:.1f} MiB free",
                  used, total, total - used, peak, total - peak, use, limit, limit > 0 ? 100.0 * use / limit : 0.0,
                  total - peak - 52.0);
    }
    g_phys_peak_pages = 0;
  }
  // C3 M1 (A1): the game's streaming heap (what the limit lives in). Always one line: "not readable" is a result too.
  constexpr double kMiB = 1048576.0;
  HeapNow h;
  if (ReadHeap(h)) {
    const HeapWords& w = g_heap_words;
    std::string by_size, by_tag;  // free blocks by size (KiB x count), and the units in use by tag (MiB)
    for (int k = 15; k >= 0; --k)
      if (w.free_blocks[k]) by_size += fmt::format(" {}Kx{}", 8u << k, w.free_blocks[k]);
    for (int t = 0; t < 16; ++t)
      if (w.by_tag[t]) by_tag += fmt::format(" {}:{:.1f}", t, double(w.by_tag[t]) * kHeapUnit / kMiB);
    REXLOG_INFO("[stream] heap 82B29528: used {:.1f} of {:.1f} MiB, free {:.1f} (least this report {:.1f}), in the free "
                "lists {:.1f} in {} blocks, largest {:.2f} MiB (least this report {:.2f}), fragmentation {:.0f} %; "
                "samples {} ({} skipped as torn); frames waiting on memory (inferred: requests queued, a slot free, use "
                ">= 98 % of the limit) {}; limit +0x2C {:.1f} MiB, streaming use +0x30 {:.1f} MiB",
                double(h.used) / kMiB, double(h.total) / kMiB, double(h.free) / kMiB,
                g_heap_free_min == UINT64_MAX ? 0.0 : double(g_heap_free_min) / kMiB, double(h.listed) / kMiB, h.blocks,
                double(h.largest) / kMiB, g_heap_largest_min == UINT64_MAX ? 0.0 : double(g_heap_largest_min) / kMiB,
                100.0 * h.fragmentation(), g_heap_reads, g_heap_torn, g_mem_wait,
                double(Load(kManager + 0x2C)) / kMiB, double(Load(kManager + 0x30)) / kMiB);
    REXLOG_INFO("[stream] heap free blocks by size:{}; in use by tag (MiB):{}", by_size, by_tag);
  } else {
    REXLOG_INFO("[stream] heap 82B29528 not readable this report: unit {} units {} used {} span {} ({} samples, {} torn)",
                Load(kHeap + 16), Load(kHeap + 24), Load(kHeap + 28), Load(kHeap + 12), g_heap_reads, g_heap_torn);
  }
  if (g_space_ok > 0) {
    const uint32_t* f = g_space_frames;
    REXLOG_INFO("[stream] room-making stage of the frame's last call (frames with requests queued): 0:{} 1:{} 2:{} 3:{} "
                "4:{} 5:{} 6:{} 7:{} (5+: entities on screen can go; 2/6: population too)",
                f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7]);
    const uint32_t* d = g_deep_frames;
    REXLOG_INFO("[stream] room-making, the deepest stage of the frame's calls ({} calls; frames with requests queued): "
                "0:{} 1:{} 2:{} 3:{} 4:{} 5:{} 6:{} 7:{}",
                g_space_calls.exchange(0, std::memory_order_relaxed), d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);
  } else if (g_space_ok < 0) {
    REXLOG_INFO("[stream] room-making stage not read: the code words differ (another executable)");
  }
  std::fill(std::begin(g_space_frames), std::end(g_space_frames), 0u);
  std::fill(std::begin(g_deep_frames), std::end(g_deep_frames), 0u);
  if (const uint32_t extra = theft4::stream_heap::ExtraBytes())
    REXLOG_INFO("[stream] HP1: heap +{} MiB; the game's limit {:.1f} MiB, set {:.1f} MiB; {} writes, {} frames held by "
                "the reserve", extra >> 20, double(g_game_limit) / 1048576.0, double(g_set_limit) / 1048576.0,
                g_heap_limit_writes, g_heap_limit_held);
  g_heap_limit_writes = g_heap_limit_held = 0;
  if (REXCVAR_GET(t4_stream_budget_mb) > 0 && !kBudgetEnabled)
    REXLOG_INFO("[stream] t4_stream_budget_mb {} ignored: ST1 is disconnected in this build (A1)",
                REXCVAR_GET(t4_stream_budget_mb));
  g_heap_free_min = g_heap_largest_min = UINT64_MAX;
  g_heap_reads = g_heap_torn = g_mem_wait = 0;
  g_budget_writes = g_budget_held = 0;
}

}  // namespace

void NoteSpaceStage() {
  if (g_space_ok <= 0) return;  // the words not checked yet (the first frame does it), or another executable
  const uint32_t stage = Load(kSpaceStage);
  if (stage >= 8) return;
  g_space_calls.fetch_add(1, std::memory_order_relaxed);
  uint32_t was = g_frame_deepest.load(std::memory_order_relaxed);
  while ((was == kNoStage || stage > was) &&
         !g_frame_deepest.compare_exchange_weak(was, stage, std::memory_order_relaxed)) {
  }
}

void OnGameFrame() {
  if (!REXCVAR_GET(t4_stream_diag) || !Checked()) return;
  const uint32_t loader = Load(kLoaderPtr);
  if (!loader || !Guest(loader)) return;
  Sample s;
  s.in_flight = Load(loader + kInFlight);
  s.head = Load(loader + kHead) & 7u;
  s.update_ms = std::bit_cast<float>(Load(loader + kUpdateMs));
  if (!(s.update_ms >= 0.0f && s.update_ms < 10000.0f)) s.update_ms = 0.0f;  // not yet written (or NaN)
  for (int i = 0; i < 3; ++i) s.requests[i] = Load(kManager + 0x38 + 4 * i);
  if (REXCVAR_GET(t4_c1_mem_diag))  // Cycle 1 S1: one counter read a frame (a statistic; a stale value costs nothing)
    if (const auto* heap = PhysicalHeap()) g_phys_peak_pages = std::max(g_phys_peak_pages, heap->reserved_page_count());
  ++g_heap_reads;
  if (HeapNow h; ReadHeap(h)) {  // C3 M1 (A1): ~68 aligned loads a frame
    g_heap_free_min = std::min(g_heap_free_min, h.free);
    g_heap_largest_min = std::min(g_heap_largest_min, h.largest);
    if (kBudgetEnabled) ApplyBudget(h);
    ApplyHeapLimit(h);  // A3 HP1 (nothing without t4_stream_heap_extra_mb)
  } else if (g_heap_words.unit == kHeapUnit && g_heap_words.units == HeapUnitsBuilt()) {
    ++g_heap_torn;  // built, but the words disagreed: skipped
  }
  {
    const uint64_t limit = Load(kManager + 0x2C), use = Load(kManager + 0x30);
    if (s.requests[0] && s.in_flight < 8 && limit && use * 50 >= limit * 49) ++g_mem_wait;
  }
  if (!g_space_ok) {
    g_space_ok = 1;
    for (const Word& w : kSpaceCode)
      if (Load(w.address) != w.value) g_space_ok = -1;
  }
  if (g_space_ok > 0 && s.requests[0]) {
    const uint32_t stage = Load(kSpaceStage);
    if (stage < 8) ++g_space_frames[stage];
    const uint32_t deepest = g_frame_deepest.load(std::memory_order_relaxed);
    if (deepest < 8) ++g_deep_frames[deepest];
  }
  g_frame_deepest.store(kNoStage, std::memory_order_relaxed);
  const auto now = std::chrono::steady_clock::now();
  if (g_stats.frames == 0 && !g_stats.have_last) g_since = now;
  g_stats.Add(s, g_budget_ms);
  const double seconds = std::chrono::duration<double>(now - g_since).count();
  if (seconds >= 10.0) {
    Report(seconds);
    g_stats.Restart();
    g_since = now;
  }
}

}  // namespace theft4::stream_diag

// A2: the room-making callback (0x82D47638, reached through its pointer from the dispatch's sub_82679610): the game's
// call, then the stage it stopped at. sub_821CFF10 tail-calls sub_824E2980; r3 (its answer) is left as it returns.
REX_EXTERN(__imp__sub_821CFF10);
REX_HOOK_RAW(sub_821CFF10) {
  __imp__sub_821CFF10(ctx, base);
  if (REXCVAR_GET(t4_stream_diag)) theft4::stream_diag::NoteSpaceStage();
}
