// Theft4-NX (U52f WS1, docs/switch-port/31 section 3): the water shader reads the water surface its own frame drew,
// not the one the main thread already named for the next frame (gta4_water_surface_rule.h says why).
//
// Three of the game's functions run through the function table (draw-list commands and a callback, called by pointer),
// so overriding their weak entries reaches every call without regenerating the code:
//   sub_821BC810  CLockRenderTargetDC::Execute (this+12: the colour target)
//   sub_821BC7C0  CDrawWaterSurfaceDC::Execute (this+8: the step's source)
//   sub_82293878  the scene's lighting callback that reads the globals sub_8235E1D0 wrote, 0x82CA9C50 the water surface
// The callback runs with the corrected global and the global is put back unless the main thread wrote it meanwhile.
// Checks the instruction words first; another executable leaves it off (logged). t4_water_surface_fix, live.
#include <atomic>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>

#include "gta4_water_surface_rule.h"

REXCVAR_DEFINE_BOOL(t4_water_surface_fix, false, "Theft4/Fixes",
                    "U52f WS1: the water shader reads the water ripple surface drawn in its own frame (the render "
                    "thread's last water step), not the main thread's global, which may already name the next frame's "
                    "(a race: the ripples flickered between two steps). false: the game's global as it is. Live");

namespace {

constexpr uint32_t kWaterGlobal = 0x82CA9C50;

struct Word {
  uint32_t address, value;
};
constexpr Word kExpected[] = {
    {0x821BC82C, 0x80AB000C},  // lwz r5,12(r11): the lock's colour target
    {0x821BC7C0, 0x80630008},  // lwz r3,8(r3): the water step's source
    {0x822938CC, 0x83AB9C50},  // lwz r29,24816(r11): the callback reads 0x82CA9C50
    {0x8235E264, 0x916A9C50},  // stw r11,24816(r10): sub_8235E1D0 writes it
};

uint8_t* Guest(uint32_t address) {
  auto* runtime = rex::Runtime::instance();
  return runtime && runtime->memory() ? runtime->memory()->TranslateVirtual<uint8_t*>(address) : nullptr;
}
uint32_t Load(uint32_t address) {
  const uint8_t* p = Guest(address);
  return p ? rex::memory::load_and_swap<uint32_t>(p) : 0;
}
void Store(uint32_t address, uint32_t value) {
  if (uint8_t* p = Guest(address)) rex::memory::store_and_swap<uint32_t>(p, value);
}

std::atomic<int> g_state{0};  // 0 not checked, 1 ok, -1 another executable
theft4::water_surface::Rule g_rule;  // render thread only
uint64_t g_calls = 0, g_fixed = 0;

bool On() {
  if (!REXCVAR_GET(t4_water_surface_fix)) return false;
  int s = g_state.load(std::memory_order_relaxed);
  if (!s) {
    s = 1;
    for (const Word& w : kExpected)
      if (Load(w.address) != w.value) {
        REXLOG_WARN("[water] WS1: {:08X} holds {:08X}, not {:08X}: another executable, t4_water_surface_fix stays off",
                    w.address, Load(w.address), w.value);
        s = -1;
        break;
      }
    if (s > 0) REXLOG_INFO("[water] WS1 on: the water shader reads the surface its own frame drew (global {:08X})",
                           kWaterGlobal);
    g_state.store(s, std::memory_order_relaxed);
  }
  return s > 0;
}

}  // namespace

REX_EXTERN(__imp__sub_821BC810);
REX_HOOK_RAW(sub_821BC810) {
  if (On()) g_rule.OnLock(Load(ctx.r3.u32 + 12));
  __imp__sub_821BC810(ctx, base);
}

REX_EXTERN(__imp__sub_821BC7C0);
REX_HOOK_RAW(sub_821BC7C0) {
  if (On()) g_rule.OnWaterStep(Load(ctx.r3.u32 + 8));
  __imp__sub_821BC7C0(ctx, base);
}

REX_EXTERN(__imp__sub_82293878);
REX_HOOK_RAW(sub_82293878) {
  if (!On()) {
    __imp__sub_82293878(ctx, base);
    return;
  }
  const uint32_t global = Load(kWaterGlobal);
  const uint32_t want = g_rule.Correct(global);
  ++g_calls;
  if (want != global) {
    ++g_fixed;
    Store(kWaterGlobal, want);
  }
  __imp__sub_82293878(ctx, base);
  // The main thread may have written the next frame's value meanwhile: put the old one back only over ours.
  if (want != global && Load(kWaterGlobal) == want) Store(kWaterGlobal, global);
  if (g_calls % 600 == 0)
    REXLOG_INFO("[water] WS1: {} of the last 600 water callbacks read the next frame's surface and were given this "
                "frame's (pair {:08X} {:08X})",
                g_fixed, g_rule.pair[0], g_rule.pair[1]);
  if (g_calls % 600 == 0) g_fixed = 0;
}
