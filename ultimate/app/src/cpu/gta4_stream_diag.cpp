// Theft4-NX (U52 DG5, docs/switch-port/31): where GTA IV's streaming waits, sampled once a frame.
//
// Why. U50/U51 on the console: with the SD fast (U50 launch 2, 0.96 ms a read, the streamer idle ~75 % of the time) the
// pop-in stayed. Between the game's request and the screen the [io] lines see the reads only. This samples the loader
// that feeds pgStreamer (EU addresses, gta4_stream_stats.h): how many of its 8 slots are in flight, how often all 8 wait
// on the oldest (the completion pump goes in ring order), how many complete a second, the game's own time of each
// update against the pump's 8 ms, and the manager's request counters. Reads only (aligned words the game thread
// writes; a torn pair costs one sample). Off with t4_stream_diag = false; another executable leaves it off (logged).
#include "gta4_stream_diag.h"

#include <bit>
#include <chrono>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>

#include "gta4_stream_stats.h"

REXCVAR_DEFINE_BOOL(t4_stream_diag, true, "Theft4/Diagnostics",
                    "U52 DG5: GTA IV's streaming loader sampled once a frame (slots in flight, completions, the oldest "
                    "slot's wait, the game's update time, request counters), a [stream] line every 10 s. Reads only. Live");

namespace theft4::stream_diag {
namespace {

constexpr uint32_t kManager = 0x82A2EEB4;     // the streaming manager (sub_82300C28 constructs it: sub_824E1468)
constexpr uint32_t kLoaderPtr = 0x82CFA2E4;   // the loader's pointer (sub_82300C28 stores it)
constexpr uint32_t kBudget = 0x820027C0;      // the completion pump's float budget, ms (lfs f31 in sub_82643060)
constexpr uint32_t kHead = 12600, kInFlight = 12604, kUpdateMs = 16;  // the ring of 8 slot pointers is at +12564

struct Word {
  uint32_t address, value;
};
constexpr Word kExpected[] = {
    {0x82642550, 0x8063313C},  // lwz r3,12604(r3): the loader's in-flight count getter
    {0x82642554, 0x4E800020},  // blr
    {0x824E1468, 0x3D600320},  // lis r11,800: the manager's two 50 MiB limits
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

int g_state = 0;  // 0 not checked, 1 ok, -1 another executable
Stats g_stats;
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
}

}  // namespace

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
