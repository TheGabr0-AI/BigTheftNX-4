// Theft4-NX (U52f ST4, docs/switch-port/31 section 5): the streaming loader completes the finished slots first.
//
// sub_82679DB8, the loader's update (the completion pump, then the dispatch), runs each frame through the loader's
// vtable (0x820FF8A0): overriding its weak entry reaches the frame's calls without regenerating the code (the blocking
// loads' direct calls keep the game's order). Before the game's update: each in-flight slot's event (slot +12) is
// queried without consuming it (XEvent::Query), and the finished ones move ahead of the unfinished in the ring
// (gta4_stream_ooo_rule.h), so the pump's ring-order walk completes them this frame instead of waiting on a slow head.
// The pump's 8 ms budget and the dispatch are the game's. Checks the instruction words first; another executable leaves
// it off (logged). t4_stream_ooo, live; a [stream-ooo] line every 10 s.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <vector>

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

extern "C" void RexLzxStats(uint64_t* calls, uint64_t* ns, uint64_t* bytes, uint64_t* max_ns);  // C7T PT2: sdk/src/system/lzx.cpp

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
    {0x82679AC8, 0x3BFD3114},  // addi r31,r29,12564: the pump's ring
    {0x82679AF4, 0x806B000C},  // lwz r3,12(r11): the slot's event
    {0x82679DE4, 0x4BFFFCAD},  // bl sub_82679A90: the update calls the pump first
    {0x82120D90, 0x82679DB8},  // C6-TU8: EU slot 820FF8A0  // the loader's vtable entry of the update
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

// A2 ST5 (docs/A2_POPIN_AUDIO_PLAN.md §3): the dispatch passes over a request whose dependencies are not loaded yet.
//
// The game's dispatch (sub_82679B98, 1-2 calls a frame from the update) walks the request list and issues each request
// whose dependencies (sub_8250D328) are all loaded (state 1 or 3), but returns at the first one that is not: the whole
// list waits a frame for it. C3b-A1 on the console: with 9-44 requests queued the loader issues 2.0-2.2 a frame with
// ~2.1 of its 8 slots busy, whatever the queue; each level of a dependency chain costs a frame, and at our 14-17 fps
// that is half the Xbox 360's rate a second. With this key, after the game's own update, one more walk issues the
// requests after the blocked one whose dependencies are loaded, in the list's order; the blocked one stays queued and
// is issued when its dependencies arrive, as before. Same requests, same dependency rule, same room-making
// (sub_82679610 -> the callback): only the order across a blocked request changes. The extra walk stops when a room-
// making call went past t4_stream_skip_max_stage (2+ would cull population, 5+ entities on screen), after
// t4_stream_skip_max_skips blocked requests, and is not made while the oldest read has been in flight more than
// t4_stream_skip_slow_frames frames (the SD is slow, and the game's one read thread also reads the audio). Off by
// default; live; checks the code words first; a [stream-skip] line every 10 s.
REXCVAR_DEFINE_BOOL(t4_stream_skip_blocked, false, "Theft4/Streaming",
                    "A2 ST5: GTA IV's streaming dispatch issues the requests after one whose dependencies are not "
                    "loaded yet (the game's stops there until the next frame). Experimental: approval and a Switch A/B "
                    "first. Live");
REXCVAR_DEFINE_INT32(t4_stream_skip_max_stage, 1, "Theft4/Streaming",
                     "A2 ST5: the extra walk stops after a request whose room-making reached a later stage than this "
                     "(0-1: entities off screen; 2: also a ped or vehicle; 5: entities on screen)")
    .range(0, 7);
REXCVAR_DEFINE_INT32(t4_stream_skip_max_skips, 16, "Theft4/Streaming",
                     "A2 ST5: blocked requests the extra walk passes over at most, a frame")
    .range(1, 256);
REXCVAR_DEFINE_INT32(t4_stream_skip_slow_frames, 3, "Theft4/Streaming",
                     "A2 ST5: no extra walk while the loader's oldest read has been in flight more than this many frames")
    .range(1, 600);

REX_EXTERN(__imp__sub_8284C2F8);  // the current thread's streaming context (r3 = 0)
REX_EXTERN(__imp__sub_82513F10);  // the manager's first request to dispatch (manager, context, 1)
REX_EXTERN(__imp__sub_826790D0);  // the request's slot index in the ring, or -1 (loader, request)
REX_EXTERN(__imp__sub_82513C88);  // takes a request off the list (manager, request, 0)
REX_EXTERN(__imp__sub_8250D328);  // a request's dependencies into a buffer, their count (0x82D515B8, request, buffer)
REX_EXTERN(__imp__sub_82679610);  // issues the slot's request: room, allocation, read (loader, slot)

namespace {

constexpr uint32_t kManager = 0x82A9AA7C /* C6-TU8: EU 0x82A2EEB4 */, kDeps = 0x82D515B8, kSpaceStage = 0x82B586B0 + 72;
constexpr uint32_t kSlots = 20, kSlotSize = 1568;
constexpr Word kSkipCode[] = {
    {0x82679BB8, 0x3B8BEEB4},  // addi r28,r11,-4428: the manager
    {0x82679BC4, 0x4BE9E7FD},  // bl sub_82513F10
    {0x82679BE0, 0x3B0B4260},  // addi r24,r11,16992: the dependency table
    {0x82679C18, 0x4BFFF4C9},  // bl sub_826790D0
    {0x82679C64, 0x4BE9E4D5},  // bl sub_82513C88
    {0x82679CA4, 0x4BE7E335},  // bl sub_8250D328
    {0x82679D2C, 0x38840620},  // addi r4,r4,1568: the slots
    {0x82679D9C, 0x4BFFF89D},  // bl sub_82679610
    {0x824E29D4, 0x3BDD0048},  // addi r30,r29,72: the room-making stage word
};

uint16_t Load16(uint32_t address) {
  const uint8_t* p = Guest(address);
  return p ? rex::memory::load_and_swap<uint16_t>(p) : 0xFFFF;
}

int g_skip_state = 0;  // 0 not checked, 1 ok, -1 another executable
uint64_t g_walks = 0, g_issued = 0, g_passed = 0, g_stage_stops = 0, g_slow_holds = 0, g_dep_overflow = 0;
std::chrono::steady_clock::time_point g_skip_since;
uint32_t g_oldest = 0, g_oldest_frames = 0;  // the loader's oldest in-flight slot, and the frames it has been so

bool SkipOn() {
  if (!REXCVAR_GET(t4_stream_skip_blocked)) return false;
  if (!g_skip_state) {
    g_skip_state = 1;
    for (const Word& w : kSkipCode)
      if (Load(w.address) != w.value) {
        REXLOG_WARN("[stream-skip] ST5: {:08X} holds {:08X}, not {:08X}: another executable, t4_stream_skip_blocked "
                    "stays off", w.address, Load(w.address), w.value);
        g_skip_state = -1;
        break;
      }
    if (g_skip_state > 0) REXLOG_INFO("[stream-skip] ST5 on: the dispatch passes over requests whose dependencies wait");
    g_skip_since = std::chrono::steady_clock::now();
  }
  return g_skip_state > 0;
}

// A guest call with its arguments in r3..r5 and its frame in the scratch area below the caller's stack.
uint32_t Call(PPCContext& ctx, uint8_t* base, PPCFunc* f, uint32_t frame, uint32_t r3, uint32_t r4 = 0, uint32_t r5 = 0) {
  ctx.r1.u64 = frame;
  ctx.r3.u64 = r3;
  ctx.r4.u64 = r4;
  ctx.r5.u64 = r5;
  f(ctx, base);
  return ctx.r3.u32;
}

// The game's dispatch walk (sub_82679B98, same calls in the same order), except that a request whose dependencies are not
// all loaded is passed over instead of ending the walk.
void SkipWalk(PPCContext& ctx, uint8_t* base, uint32_t loader) {
  const uint32_t r1 = ctx.r1.u32;
  const uint32_t frame = (r1 - 1024) & ~15u;  // the calls' frames below this; the dependency buffer above them
  const uint32_t deps = frame + 512;          // 128 words (the game's own buffer has room for 24)
  const uint32_t context = Call(ctx, base, __imp__sub_8284C2F8, frame, 0);
  uint32_t req = Call(ctx, base, __imp__sub_82513F10, frame, kManager, context, 1) & 0xFFFF;
  const int max_skips = REXCVAR_GET(t4_stream_skip_max_skips);
  const uint32_t max_stage = uint32_t(REXCVAR_GET(t4_stream_skip_max_stage));
  int skips = 0;
  ++g_walks;
  while (req != 0xFFFF) {
    const uint32_t entry = Load(kManager) + 24 * req;
    if ((Load(entry + 8) >> 30) != 2) break;     // not a queued request: the game's walk stops here too
    if (Load(loader + kInFlight) >= 8) break;    // every slot busy
    const int32_t in_ring = int32_t(Call(ctx, base, __imp__sub_826790D0, frame, loader, req));
    if (in_ring != -1) {  // already in a slot: what the game does (state 3 -> 1, off the list)
      const uint32_t slot = Load(loader + kRing + 4 * ((Load(loader + kHead) + uint32_t(in_ring) + 1) & 7));
      if (slot && Load(slot) == 3) {
        Call(ctx, base, __imp__sub_82513C88, frame, kManager, req, 0);
        Store(slot, 1);
      }
    } else {
      const uint32_t n = Call(ctx, base, __imp__sub_8250D328, frame, kDeps, req, deps);
      bool ready = true;
      if (n > 128) {  // more than the buffer holds: never seen; the game's walk is left alone
        ++g_dep_overflow;
        break;
      }
      const uint32_t entries = Load(kManager);
      for (uint32_t i = 0; i < n && ready; ++i) {
        const uint32_t dep_state = Load(entries + 24 * Load(deps + 4 * i) + 8) >> 30;
        ready = dep_state == 1 || dep_state == 3;
      }
      if (!ready) {
        if (++skips > max_skips) break;
        ++g_passed;
      } else {
        uint32_t slot = 0;
        for (uint32_t i = 0; i < 8 && !slot; ++i)
          if (!Load(loader + kSlots + kSlotSize * i)) slot = loader + kSlots + kSlotSize * i;
        if (!slot) break;
        if (uint8_t* p = Guest(slot + 8)) rex::memory::store_and_swap<uint16_t>(p, uint16_t(req));
        const uint32_t ok = Call(ctx, base, __imp__sub_82679610, frame, loader, slot) & 0xFF;
        if (!ok) break;  // no room even after the game's room-making: the game's walk returns here too
        ++g_issued;
        if (Load(kSpaceStage) > max_stage) {
          ++g_stage_stops;
          break;
        }
      }
    }
    const uint32_t entries = Load(kManager);
    const uint32_t next = Load16(entries + 24 * req + 20);
    if (next == 0xFFFF) break;
    if (Load(kManager + 64) && !((Load16(entries + 24 * next + 14) >> 4) & 1)) break;  // priority requests only
    req = next;
  }
  ctx.r1.u64 = r1;
}

// The frames the loader's oldest read has been in flight (the same slot at the ring's head + 1).
void TrackOldest(uint32_t loader) {
  const uint32_t in_flight = Load(loader + kInFlight);
  const uint32_t oldest = in_flight ? Load(loader + kRing + 4 * ((Load(loader + kHead) + 1) & 7)) : 0;
  g_oldest_frames = oldest && oldest == g_oldest ? g_oldest_frames + 1 : 0;
  g_oldest = oldest;
}

void SkipReport() {
  const auto now = std::chrono::steady_clock::now();
  const double s = std::chrono::duration<double>(now - g_skip_since).count();
  if (s < 10.0) return;
  REXLOG_INFO("[stream-skip] {:.1f} s: {} walks, {} requests issued past a blocked one, {} blocked passed over, {} walks "
              "stopped at a room-making stage above {}, {} frames without a walk (the oldest read slow), {} dependency "
              "lists too long",
              s, g_walks, g_issued, g_passed, g_stage_stops, REXCVAR_GET(t4_stream_skip_max_stage), g_slow_holds,
              g_dep_overflow);
  g_walks = g_issued = g_passed = g_stage_stops = g_slow_holds = g_dep_overflow = 0;
  g_skip_since = now;
}

}  // namespace

// C6 PT1 (docs/C6_REPORT.md, pop-in): each streaming request followed from the queue to loaded, and why the dispatch
// stopped with requests left. Once a frame after the loader's update: the dispatch-order list (the ST5 walk's own
// calls, nothing issued, nothing written to the game) records when each request was first seen queued; the 8 slots
// when it was issued; its entry's state (1 or 3, the dependency rule's "loaded") when it was loaded. The first request
// the game's walk would stop at gives the reason. What is not here: decode/publish and the first frame it is drawn.
REXCVAR_DEFINE_BOOL(t4_stream_trace, false, "Theft4/Diagnostics",
                    "C6 PT1: GTA IV's streaming requests followed from queued to issued to loaded (ms), and why the "
                    "dispatch stopped each frame with requests left; a [stream-trace] line every 10 s. Diagnostic: a few "
                    "guest calls a frame (the ST5 walk's, nothing issued). Off in public builds. Live");

namespace {

int g_trace_state = 0;                          // 0 not checked, 1 ok, -1 another executable
std::vector<uint32_t> g_queued_ms, g_issued_ms;  // by request index: ms since the trace began + 1; 0 not seen
std::vector<uint16_t> g_flight;                 // requests issued and not loaded yet
std::chrono::steady_clock::time_point g_trace_t0, g_trace_since;
enum Stop { kNotQueued, kSlotsFull, kDepWait, kReadyLeft, kPriority, kStops };
uint64_t g_stops[kStops] = {}, g_trace_frames = 0, g_traced_issues = 0, g_loaded = 0, g_dropped = 0;
uint32_t g_list_max = 0;

// Milliseconds in doubling buckets: <=16, <=32, ... <=16384, more.
struct Hist {
  static constexpr int kBuckets = 12;
  uint32_t n[kBuckets] = {}, max = 0, count = 0;
  void Add(uint32_t ms) {
    int b = 0;
    while (b < kBuckets - 1 && ms > (16u << b)) ++b;
    ++n[b], ++count, max = std::max(max, ms);
  }
  uint32_t Upto(double p) const {  // the bucket bound under which a share p of the samples lie
    uint32_t seen = 0;
    for (int b = 0; b < kBuckets; ++b)
      if ((seen += n[b]) >= p * count) return b == kBuckets - 1 ? max : 16u << b;
    return max;
  }
};
Hist g_wait, g_read, g_finish, g_total;  // queued->issued, issued->slot event, event->completed, queued->completed
struct RingSeen {                         // C7T PT2: a request in the loader's in-flight ring at our last look
  uint16_t req;
  uint32_t issued, event;  // ms since the trace began + 1; event 0: not signalled yet
};
std::vector<RingSeen> g_ring_seen;
uint64_t g_event_unseen = 0;

bool TraceOn() {
  if (!REXCVAR_GET(t4_stream_trace)) return false;
  if (!g_trace_state) {
    g_trace_state = 1;
    for (const Word& w : kSkipCode)
      if (Load(w.address) != w.value) g_trace_state = -1;
    if (g_trace_state < 0) {
      REXLOG_WARN("[stream-trace] PT1: the dispatch's code words differ (another executable): t4_stream_trace stays off");
    } else {
      g_queued_ms.assign(65536, 0), g_issued_ms.assign(65536, 0), g_flight.reserve(64);
      g_trace_t0 = g_trace_since = std::chrono::steady_clock::now();
      REXLOG_INFO("[stream-trace] PT1 on: requests followed queued -> issued -> loaded");
    }
  }
  return g_trace_state > 0;
}

void Trace(PPCContext& ctx, uint8_t* base, uint32_t loader) {
  const auto t = std::chrono::steady_clock::now();
  const uint32_t now = uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(t - g_trace_t0).count()) + 1;
  const uint32_t entries = Load(kManager);
  ++g_trace_frames;
  (void)entries;
  // C7T PT2: PT1 counted a slot as issued only while its request's entry was still queued (state 2), which it never is
  // once in a slot: "issued 0, loaded 0" in every C6 log. Now the in-flight ring is read the way the game's own lookup
  // (sub_826790D0) reads it: k = 0 .. in-flight - 1, slot = ring[(head + 1 + k) & 7], in use when its word 0 is not 0,
  // its request at +8; its event at +12 (what the pump sub_82679A90 waits for). New in the ring: issued. Its event
  // signalled: the slot's work is done. Gone from the ring: the pump completed it. One look a frame, after the update.
  struct Cur {
    uint16_t req;
    bool done;
  } cur[8];
  uint32_t n = 0;
  const uint32_t in_flight = std::min<uint32_t>(Load(loader + kInFlight), 8u), head = Load(loader + kHead);
  for (uint32_t k = 0; k < in_flight; ++k) {
    const uint32_t slot = Load(loader + kRing + 4 * ((head + 1 + k) & 7u));
    if (!slot || !Load(slot)) continue;
    const uint16_t req = Load16(slot + 8);
    if (req != 0xFFFF) cur[n++] = {req, Signalled(Load(slot + 12))};
  }
  for (size_t i = 0; i < g_ring_seen.size();) {
    RingSeen& f = g_ring_seen[i];
    bool still = false;
    for (uint32_t j = 0; j < n; ++j) still |= cur[j].req == f.req;
    if (still) {
      ++i;
      continue;
    }
    if (f.event) g_read.Add(f.event - f.issued), g_finish.Add(now - f.event);
    else ++g_event_unseen;  // event and completion inside one frame of ours
    if (const uint32_t q = g_queued_ms[f.req]) g_total.Add(now - q);
    ++g_loaded;
    g_queued_ms[f.req] = g_issued_ms[f.req] = 0;
    f = g_ring_seen.back();
    g_ring_seen.pop_back();
  }
  for (uint32_t j = 0; j < n; ++j) {
    RingSeen* f = nullptr;
    for (RingSeen& s : g_ring_seen)
      if (s.req == cur[j].req) f = &s;
    if (!f) {
      if (!g_queued_ms[cur[j].req]) g_queued_ms[cur[j].req] = now;  // queued and issued between two of our looks
      g_wait.Add(now - g_queued_ms[cur[j].req]);
      g_issued_ms[cur[j].req] = now;
      ++g_traced_issues;
      g_ring_seen.push_back({cur[j].req, now, 0});
      f = &g_ring_seen.back();
    }
    if (cur[j].done && !f->event) f->event = now;
  }
  // The dispatch-order list: first sight of each request, and where the game's walk stopped.
  if (!Load(kManager + 0x38)) return;
  const uint32_t r1 = ctx.r1.u32, frame = (r1 - 1024) & ~15u, deps = frame + 512;
  const uint32_t context = Call(ctx, base, __imp__sub_8284C2F8, frame, 0);
  uint32_t req = Call(ctx, base, __imp__sub_82513F10, frame, kManager, context, 1) & 0xFFFF;
  int stop = -1;
  uint32_t walked = 0;
  for (; req != 0xFFFF && walked < 1024; ++walked) {
    const uint32_t entry = Load(kManager) + 24 * req;
    if (!g_queued_ms[req]) g_queued_ms[req] = now;
    if (stop < 0) {
      if ((Load(entry + 8) >> 30) != 2) {
        stop = kNotQueued;
      } else if (Load(loader + kInFlight) >= 8) {
        stop = kSlotsFull;
      } else if (int32_t(Call(ctx, base, __imp__sub_826790D0, frame, loader, req)) == -1) {
        const uint32_t n = Call(ctx, base, __imp__sub_8250D328, frame, kDeps, req, deps);
        bool ready = n <= 128;
        const uint32_t list = Load(kManager);
        for (uint32_t i = 0; i < n && ready; ++i) {
          const uint32_t dep_state = Load(list + 24 * Load(deps + 4 * i) + 8) >> 30;
          ready = dep_state == 1 || dep_state == 3;
        }
        stop = ready ? kReadyLeft : kDepWait;  // ready with a slot free: the game's issue refused it (no room)
      }
    }
    const uint32_t list = Load(kManager);
    const uint32_t next = Load16(list + 24 * req + 20);
    if (stop < 0 && next != 0xFFFF && Load(kManager + 64) && !((Load16(list + 24 * next + 14) >> 4) & 1))
      stop = kPriority;
    req = next;
  }
  ctx.r1.u64 = r1;
  g_list_max = std::max(g_list_max, walked);
  if (stop >= 0) ++g_stops[stop];
}

void TraceReport() {
  const auto now = std::chrono::steady_clock::now();
  const double s = std::chrono::duration<double>(now - g_trace_since).count();
  if (s < 10.0) return;
  const double f = double(g_trace_frames ? g_trace_frames : 1);
  uint64_t lz_calls = 0, lz_ns = 0, lz_bytes = 0, lz_max_ns = 0;
  RexLzxStats(&lz_calls, &lz_ns, &lz_bytes, &lz_max_ns);  // C7T PT2: sdk/src/system/lzx.cpp, since the last report
  REXLOG_INFO("[stream-trace] {:.1f} s, {} frames: issued {} ({:.2f} a frame), completed {}, in flight {}; ms "
              "queued->issued p50<={} p90<={} max {}; issued->slot event p50<={} p90<={} max {}; event->completed "
              "p50<={} p90<={} max {} ({} inside one frame); queued->completed p50<={} p90<={} max {}; LZX {} calls, "
              "{:.1f} MB out, {:.0f} ms ({:.0f} % of a core), longest {:.1f} ms; frames the dispatch stopped with "
              "requests left: slots full {}, dependency not loaded {}, ready but not issued (no room) {}, "
              "priority-only {}, not queued {}; list max {}",
              s, g_trace_frames, g_traced_issues, double(g_traced_issues) / f, g_loaded, g_ring_seen.size(),
              g_wait.Upto(0.5), g_wait.Upto(0.9), g_wait.max, g_read.Upto(0.5), g_read.Upto(0.9), g_read.max,
              g_finish.Upto(0.5), g_finish.Upto(0.9), g_finish.max, g_event_unseen, g_total.Upto(0.5),
              g_total.Upto(0.9), g_total.max, lz_calls, double(lz_bytes) / 1048576.0, double(lz_ns) / 1e6,
              double(lz_ns) / 1e7 / s, double(lz_max_ns) / 1e6, g_stops[kSlotsFull], g_stops[kDepWait],
              g_stops[kReadyLeft], g_stops[kPriority], g_stops[kNotQueued], g_list_max);
  g_wait = g_read = g_finish = g_total = Hist{};
  std::fill(std::begin(g_stops), std::end(g_stops), 0);
  g_trace_frames = g_traced_issues = g_loaded = g_dropped = g_event_unseen = 0;
  g_list_max = 0;
  g_trace_since = now;
}

}  // namespace

REX_EXTERN(__imp__sub_82679DB8);
REX_HOOK_RAW(sub_82679DB8) {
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
  const uint32_t loader = ctx.r3.u32;
  __imp__sub_82679DB8(ctx, base);
  if (SkipOn()) {  // A2 ST5: after the game's own update (its pump and dispatch, its timing word)
    TrackOldest(loader);
    if (g_oldest_frames > uint32_t(REXCVAR_GET(t4_stream_skip_slow_frames))) {
      ++g_slow_holds;
    } else if (Load(kManager + 0x38)) {
      const uint64_t r3 = ctx.r3.u64, r4 = ctx.r4.u64, r5 = ctx.r5.u64;
      SkipWalk(ctx, base, loader);
      ctx.r3.u64 = r3, ctx.r4.u64 = r4, ctx.r5.u64 = r5;
    }
    SkipReport();
  }
  if (TraceOn()) {  // C6 PT1: after the game's update and ST5's walk
    const uint64_t r3 = ctx.r3.u64, r4 = ctx.r4.u64, r5 = ctx.r5.u64;
    Trace(ctx, base, loader);
    ctx.r3.u64 = r3, ctx.r4.u64 = r4, ctx.r5.u64 = r5;
    TraceReport();
  }
}
