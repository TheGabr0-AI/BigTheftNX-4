// Theft4-NX (U47, docs/switch-port/25, GJ1): the key of the GJK support loop four vertices a step
// (cpu/hot/gta4_gjk_native.h, inserted in the generated copies by tools/ultimate/gen_gjk_native.py).
// U48: the calls that took the native path, counted, so the console log shows that it runs ([gjk] lines).
#include <atomic>
#include <chrono>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "cpu/hot/gta4_gjk_native.h"

REXCVAR_DEFINE_BOOL(t4_gjk_native, true, "Theft4/U47",
                    "U47 GJ1: RAGE's GJK support loop (sub_8296C540, the collision's hottest loop) four vertices a step "
                    "in NEON, exact (the same floats and the same vertex chosen; tools/ultimate/tests "
                    "gjk_support_test). False: the generated loop, one vertex a step. Live");

namespace theft4::gjk {
namespace {
std::atomic<uint64_t> g_native_calls{0};
std::atomic<int64_t> g_next_log_ns{0};

// Every 65,536 native calls of a thread (no shared write in the hot path): the total, and a line every 10 s at most.
[[gnu::noinline]] void Flush(uint32_t n) {
  const uint64_t total = g_native_calls.fetch_add(n, std::memory_order_relaxed) + n;
  const int64_t now = std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now().time_since_epoch()).count();
  int64_t next = g_next_log_ns.load(std::memory_order_relaxed);
  if (now >= next && g_next_log_ns.compare_exchange_strong(next, now + 10'000'000'000LL, std::memory_order_relaxed))
    REXLOG_INFO("[gjk] native support loop: {} calls so far (counted per 65,536 per thread)", total);
}
}  // namespace

bool On() {
  if (!REXCVAR_GET(t4_gjk_native))
    return false;
  thread_local uint32_t calls = 0;
  if (++calls == 65536) [[unlikely]] {
    Flush(calls);
    calls = 0;
  }
  return true;
}
}  // namespace theft4::gjk
