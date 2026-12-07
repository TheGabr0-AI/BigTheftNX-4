// Theft4-NX (U52f ST4, docs/switch-port/31 section 5): the streaming loader completes the finished slots first.
//
// sub_82643388, the loader's update (the completion pump, then the dispatch), runs each frame through the loader's
// vtable (0x820FF8A0): overriding its weak entry reaches the frame's calls without regenerating the code (the blocking
// loads' direct calls keep the game's order). Before the game's update: each in-flight slot's event (slot +12) is
// queried without consuming it (XEvent::Query), and the finished ones move ahead of the unfinished in the ring
// (gta4_stream_ooo_rule.h), so the pump's ring-order walk completes them this frame instead of waiting on a slow head.
// The pump's 8 ms budget and the dispatch are the game's. Checks the instruction words first; another executable leaves
// it off (logged). t4_stream_ooo, live; a [stream-ooo] line every 10 s.
#include <chrono>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc.h>
#include <rex/runtime.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xevent.h>
#include <rex/system/xmemory.h>

#include "gta4_stream_ooo_rule.h"

REXCVAR_DEFINE_BOOL(t4_stream_ooo, false, "Theft4/Fixes",
                    "U52f ST4: GTA IV's streaming loader completes its finished slots first: the ring is reordered "
                    "before the game's update so a slow read at the head no longer holds the finished ones behind it "
                    "(pop-in). false: the game's ring order. Live");

namespace {

constexpr uint32_t kRing = 12564, kHead = 12600, kInFlight = 12604;

struct Word {
  uint32_t address, value;
};
constexpr Word kExpected[] = {
    {0x82643098, 0x3BFD3114},  // addi r31,r29,12564: the pump's ring
    {0x826430C4, 0x806B000C},  // lwz r3,12(r11): the slot's event
    {0x826433B4, 0x4BFFFCAD},  // bl sub_82643060: the update calls the pump first
    {0x820FF8A0, 0x82643388},  // the loader's vtable entry of the update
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

bool Signalled(uint32_t handle) {
  if (!handle) return false;
  auto ev = REX_KERNEL_OBJECTS()->LookupObject<rex::system::XEvent>(handle);
  if (!ev) return false;  // not an event: left to the game's own poll
  uint32_t state = 0;
  ev->Query(nullptr, &state);
  return state != 0;
}

int g_state = 0;  // 0 not checked, 1 ok, -1 another executable
uint64_t g_updates = 0, g_blocked = 0, g_moved = 0;
std::chrono::steady_clock::time_point g_since;

bool On() {
  if (!REXCVAR_GET(t4_stream_ooo)) return false;
  if (!g_state) {
    g_state = 1;
    for (const Word& w : kExpected)
      if (Load(w.address) != w.value) {
        REXLOG_WARN("[stream-ooo] ST4: {:08X} holds {:08X}, not {:08X}: another executable, t4_stream_ooo stays off",
                    w.address, Load(w.address), w.value);
        g_state = -1;
        break;
      }
    if (g_state > 0) REXLOG_INFO("[stream-ooo] ST4 on: the loader's finished slots complete before a slow head");
    g_since = std::chrono::steady_clock::now();
  }
  return g_state > 0;
}

void Reorder(uint32_t loader) {
  const uint32_t in_flight = Load(loader + kInFlight);
  if (in_flight < 2 || in_flight > 8) return;
  const uint32_t head = Load(loader + kHead) & 7u;
  uint32_t ring[8];
  for (uint32_t i = 0; i < 8; ++i) ring[i] = Load(loader + kRing + 4 * i);
  bool done[8] = {};
  for (uint32_t k = 0; k < in_flight; ++k) {
    const uint32_t slot = ring[(head + 1 + k) & 7];
    done[k] = slot && Signalled(Load(slot + 12));
  }
  if (done[0]) return;  // the head is finished: the game's walk takes it and what follows
  const uint32_t moved = theft4::stream_ooo::FinishedFirst(ring, head, in_flight, done);
  if (!moved) return;
  ++g_blocked;
  g_moved += moved;
  for (uint32_t k = 0; k < in_flight; ++k) {
    const uint32_t at = (head + 1 + k) & 7;
    Store(loader + kRing + 4 * at, ring[at]);
  }
}

}  // namespace

REX_EXTERN(__imp__sub_82643388);
REX_HOOK_RAW(sub_82643388) {
  if (On()) {
    Reorder(ctx.r3.u32);
    ++g_updates;
    const auto now = std::chrono::steady_clock::now();
    const double s = std::chrono::duration<double>(now - g_since).count();
    if (s >= 10.0) {
      REXLOG_INFO("[stream-ooo] {:.1f} s: {} updates, {} with finished slots behind a slow head, {} slots moved ahead",
                  s, g_updates, g_blocked, g_moved);
      g_updates = g_blocked = g_moved = 0;
      g_since = now;
    }
  }
  __imp__sub_82643388(ctx, base);
}
