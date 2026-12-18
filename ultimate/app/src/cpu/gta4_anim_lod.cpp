// Theft4-NX (U47, docs/switch-port/25, AN1): GTA IV's distant characters animated at a lower rate (the same characters,
// the same animations; their poses advance in bigger steps).
//
// sub_82449550(director r3, entity r4, dt f1) is the one place where an entity's motion tree is prepared on the main
// thread (sub_82448C08, sub_82447248, sub_82445A10 with the frame's dt) and handed to RAGE's crmtScheduler
// (sub_82798998 -> sub_82798518: a job {tree, dt, pre-callback, post-callback} for the T4 AnimWkr threads, 0x82798BA0).
// The main thread waits for a tree only if its job exists (sub_82798398 scans the 256 slots: no job, no wait), so a
// call that is left out is a frame in which that entity's pose stays as it was. The next call that runs gets the dt
// of every frame left out added to its own, so the animation keeps its speed (it moves in a step of two or three
// frames instead of one).
//
// Who is left out (U48 AN2; U47's AN1 thinned characters in view and they hopped: at the 12 fps of the U47 session a
// pose every other frame is 6 Hz, and every entity skipped on the same frames): only what the player cannot see
// move. t4_anim_lod_m 1 = entities more than kBehindM metres behind the camera plane (not drawn; their shadows reach
// the view only with the sun under ~10 degrees), every other call, two in three beyond 40 m; N >= 20 = also in view
// beyond N metres, every other call. Each entity has its own phase (no frame where all of them skip). Nearer ones,
// and any entity whose position or the camera cannot be read, run every frame. Population, models and the
// animations themselves are untouched. The view axis is c14 of gViewInverse, the camera looking along -c14 (U49 AN3:
// fixed; U48 learnt the sign and got it wrong for seconds at a time, see g_axis_sign).
//
// The camera: the GTA IV render thread's draws into the G-buffer (z written, viewport 1280x720, a second render
// target bound) carry RAGE's gViewInverse in vertex constants c12-c15 (row-major: c15 = the camera's position); one
// draw in 32 is read (QueueDraw, backend/queued.cpp). A matrix whose rows are not unit vectors is not taken.
// The entity's position: the matrix pointer at +0x20 (its translation at +0x30), else the position at +0x10 (RAGE's
// CPlaceable). Self-check: the player is always near the camera, so if no entity of the last 512 calls lies within
// 40 m of it, the camera or the layout is not what this code believes and nothing is left out until one does.
//
// The hook: a mid-asm hook at the function's first instruction (config/renut_hooks.toml): true = return at once.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/ppc/context.h>
#include <rex/runtime.h>

REXCVAR_DEFINE_INT32(t4_anim_lod_m, 0, "Theft4/U47",
                     "U48 AN2: 1 = characters and objects more than 10 m behind the camera (not drawn) update their "
                     "animation every other frame (beyond 40 m one in three), the time of the frames left out added "
                     "to the next update; N >= 20 = also those in view beyond N metres, every other frame; 0 = every "
                     "entity every frame (the game). Live")
    .range(0, 300);
REXCVAR_DEFINE_BOOL(t4_anim_lod_log, true, "Theft4/U47",
                    "U47 AN1: a line every 10 s with the calls left out, and the first entities' positions once");

namespace theft4::anim_lod {

std::atomic<bool> g_camera_wanted{false};

namespace {

std::atomic<uint32_t> g_cam_seq{0};
std::atomic<float> g_cam_x{0}, g_cam_y{0}, g_cam_z{0};
std::atomic<float> g_axis_x{0}, g_axis_y{0}, g_axis_z{0};  // gViewInverse row 2 (c14): the view axis
// U49 AN3: RAGE's camera looks along -c14 (gViewInverse's third row is the view's +z, behind the lens), so in front means
// against c14. U48 learnt the sign from the entity nearest the camera, taken for the player: the U48 control launch
// learnt it 45 times in 10 minutes, 22 of them the wrong way (a passer-by or a prop behind the lens, R3's camera), and
// for those seconds everything in view beyond 10 m was thinned (the hopping pedestrians). The sign is fixed now; the
// nearest entity only checks it: lying clearly behind, nothing is thinned for that window (fail-safe, never flipped).
constexpr float g_axis_sign = -1.0f;
constexpr float kBehindM = 10.0f;

// Behind: more than kBehindM behind the camera plane, the player's side being "in front"; unknown axis: never.
constexpr bool Behind(float axis_sign, float along) { return axis_sign != 0.0f && axis_sign * along < -kBehindM; }
// 1 = every call, 2 = every other, 3 = two in three. near_m: 1 = behind only, >= 20 = also in view beyond it.
constexpr uint8_t Period(bool behind, float d2, int32_t near_m) {
  if (behind)
    return d2 < 40.0f * 40.0f ? 2 : 3;
  return near_m >= 20 && d2 >= float(near_m) * float(near_m) ? 2 : 1;
}
static_assert(!Behind(1.0f, 5.0f) && !Behind(0.0f, -50.0f) && !Behind(1.0f, -9.0f), "front, axis unknown, too near");
static_assert(Behind(1.0f, -15.0f) && Behind(-1.0f, 15.0f) && !Behind(-1.0f, -15.0f), "the sign decides");
static_assert(Behind(g_axis_sign, 15.0f) && !Behind(g_axis_sign, -50.0f), "AN3: along c14 is behind, against in front");
// AN3's check of the fixed sign: the window's nearest entity (within 12 m, clearly on the axis) lying behind the lens.
constexpr bool NearestBehind(float nearest_m, float along) {
  return nearest_m < 12.0f && along * g_axis_sign < -0.5f * nearest_m;
}
static_assert(NearestBehind(4.0f, 3.5f) && !NearestBehind(4.0f, -3.5f) && !NearestBehind(4.0f, 1.0f) &&
                  !NearestBehind(20.0f, 15.0f),
              "behind and clearly on the axis only");
static_assert(Period(true, 15.0f * 15.0f, 1) == 2 && Period(true, 50.0f * 50.0f, 1) == 3, "behind: 2, beyond 40 m 3");
static_assert(Period(false, 100.0f * 100.0f, 1) == 1 && Period(false, 100.0f * 100.0f, 0) == 1, "in view: every frame");
static_assert(Period(false, 100.0f * 100.0f, 80) == 2 && Period(false, 60.0f * 60.0f, 80) == 1, "in view far: 2");

rex::memory::Memory* Mem() {
  static rex::memory::Memory* const m = [] {
    auto* rt = rex::Runtime::instance();
    return rt ? rt->memory() : nullptr;
  }();
  return m;
}

inline const uint8_t* Guest(uint32_t va) {
  rex::memory::Memory* m = Mem();
  return m ? m->TranslateVirtual<uint8_t*>(va) : nullptr;
}

inline bool PlausibleVa(uint32_t va) { return va >= 0x40000000u && va < 0xF0000000u && (va & 3u) == 0; }

inline float BeF(const uint8_t* p) {
  uint32_t w;
  std::memcpy(&w, p, 4);
  w = __builtin_bswap32(w);
  float f;
  std::memcpy(&f, &w, 4);
  return f;
}
inline uint32_t BeU(const uint8_t* p) {
  uint32_t w;
  std::memcpy(&w, p, 4);
  return __builtin_bswap32(w);
}

inline bool PlausiblePos(float x, float y, float z) {
  return std::isfinite(x) && std::isfinite(y) && std::isfinite(z) && std::fabs(x) < 12000.0f &&
         std::fabs(y) < 12000.0f && std::fabs(z) < 3000.0f;
}

// An entity's position, RAGE's CPlaceable: the matrix pointer at +0x20 (translation at +0x30), else +0x10.
bool EntityPos(uint32_t entity, float& x, float& y, float& z) {
  if (!PlausibleVa(entity))
    return false;
  const uint8_t* e = Guest(entity);
  if (!e)
    return false;
  const uint32_t m = BeU(e + 0x20);
  if (PlausibleVa(m)) {
    if (const uint8_t* p = Guest(m)) {
      x = BeF(p + 0x30), y = BeF(p + 0x34), z = BeF(p + 0x38);
      if (PlausiblePos(x, y, z))
        return true;
    }
  }
  x = BeF(e + 0x10), y = BeF(e + 0x14), z = BeF(e + 0x18);
  return PlausiblePos(x, y, z);
}

// The per-entity schedule: a small open-addressed table, one lock (the hook is the main thread's; a lock keeps it
// right should a worker call it too).
struct Entry {
  uint32_t entity;
  uint32_t stamp;
  float acc;
  uint8_t counter;
};
constexpr uint32_t kSlots = 4096;
Entry g_table[kSlots];
std::atomic_flag g_lock = ATOMIC_FLAG_INIT;
uint32_t g_calls = 0;

struct Stats {
  uint64_t calls, skipped, near_run, mid_run, far_run, unknown, no_camera, full, behind, in_view_far, in_view;
} g_stats{};
uint32_t g_window_calls = 0;
float g_window_nearest = 1e30f;
float g_window_along = 0.0f;  // the nearest entity's distance along c14
bool g_trusted = false;
uint32_t g_logged_entities = 0;

Entry* Find(uint32_t entity) {
  uint32_t h = (entity >> 4) * 2654435761u;
  for (uint32_t i = 0; i < 8; ++i) {
    Entry& e = g_table[(h + i) & (kSlots - 1)];
    if (e.entity == entity)
      return &e;
    if (e.entity == 0 || g_calls - e.stamp > 50000u) {
      e = Entry{entity, g_calls, 0.0f, uint8_t(h >> 29)};  // its own phase (0-7), so no frame has every skip
      return &e;
    }
  }
  return nullptr;
}

void LogEvery10s() {
  static auto next = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  const auto now = std::chrono::steady_clock::now();
  if (now < next || !REXCVAR_GET(t4_anim_lod_log))
    return;
  next = now + std::chrono::seconds(10);
  REXLOG_INFO("[anim-lod] 10 s: {} calls, {} left out ({:.1f} %); ran: {} every frame, {} every 2nd, {} every 3rd, {} "
              "without a position; calls behind the camera {}, in view far {}, in view {}; view axis {}; {} without a "
              "trusted camera (camera {}: {:.1f} {:.1f} {:.1f}, seq {}); t4_anim_lod_m {}",
              g_stats.calls, g_stats.skipped,
              g_stats.calls ? 100.0 * double(g_stats.skipped) / double(g_stats.calls) : 0.0, g_stats.near_run,
              g_stats.mid_run, g_stats.far_run, g_stats.unknown, g_stats.behind, g_stats.in_view_far, g_stats.in_view,
              "-c14 (fixed, AN3)", g_stats.no_camera,
              g_trusted ? "trusted" : "NOT trusted", g_cam_x.load(), g_cam_y.load(), g_cam_z.load(), g_cam_seq.load(),
              REXCVAR_GET(t4_anim_lod_m));
  g_stats = Stats{};
}

}  // namespace

// From QueueDraw (GTA IV's render thread), one draw in 32 while the key is on: the G-buffer's camera.
void SampleCamera(const uint8_t* device) {
  static uint32_t n = 0;
  if ((++n & 31u) != 0 || !device)
    return;
  const uint32_t depth_control = BeU(device + 0x2934);
  if ((depth_control & 0x6u) != 0x6u)  // Z_ENABLE and Z_WRITE_ENABLE
    return;
  const float vw = BeF(device + 0x3160 + 8), vh = BeF(device + 0x3160 + 12);
  if (std::fabs(vw - 1280.0f) > 0.5f || std::fabs(vh - 720.0f) > 0.5f)
    return;
  if (BeU(device + 0x3090 + 4) == 0)  // a second render target: the G-buffer
    return;
  const uint8_t* c = device + 0x480 + 0x300 + 12 * 16;  // VertexShaderF[12..15]
  float m[16];
  for (int i = 0; i < 16; ++i)
    m[i] = BeF(c + 4 * i);
  for (int r = 0; r < 3; ++r) {
    const float len2 = m[4 * r] * m[4 * r] + m[4 * r + 1] * m[4 * r + 1] + m[4 * r + 2] * m[4 * r + 2];
    if (!(std::fabs(len2 - 1.0f) < 0.02f))
      return;
  }
  if (!(std::fabs(m[15] - 1.0f) < 0.001f) || !PlausiblePos(m[12], m[13], m[14]))
    return;
  g_axis_x.store(m[8], std::memory_order_relaxed);
  g_axis_y.store(m[9], std::memory_order_relaxed);
  g_axis_z.store(m[10], std::memory_order_relaxed);
  g_cam_x.store(m[12], std::memory_order_relaxed);
  g_cam_y.store(m[13], std::memory_order_relaxed);
  g_cam_z.store(m[14], std::memory_order_relaxed);
  g_cam_seq.fetch_add(1, std::memory_order_release);
}

}  // namespace theft4::anim_lod

// The mid-asm hook at 0x82449550 (config/renut_hooks.toml): true leaves this call out.
bool T4AnimLodSchedule(PPCRegister& r3, PPCRegister& r4, PPCRegister& f1) {
  using namespace theft4::anim_lod;
  (void)r3;
  const int32_t near_m = REXCVAR_GET(t4_anim_lod_m);
  g_camera_wanted.store(near_m > 0, std::memory_order_relaxed);
  if (near_m <= 0)
    return false;
  while (g_lock.test_and_set(std::memory_order_acquire)) {
  }
  struct Unlock {
    ~Unlock() { g_lock.clear(std::memory_order_release); }
  } unlock;
  ++g_calls;
  ++g_stats.calls;
  LogEvery10s();
  const uint32_t entity = r4.u32;
  float x, y, z;
  if (!EntityPos(entity, x, y, z)) {
    ++g_stats.unknown;
    return false;
  }
  if (g_cam_seq.load(std::memory_order_acquire) == 0) {
    ++g_stats.no_camera;
    return false;
  }
  const float dx = x - g_cam_x.load(std::memory_order_relaxed), dy = y - g_cam_y.load(std::memory_order_relaxed),
              dz = z - g_cam_z.load(std::memory_order_relaxed);
  const float d2 = dx * dx + dy * dy + dz * dz;
  const float along = dx * g_axis_x.load(std::memory_order_relaxed) + dy * g_axis_y.load(std::memory_order_relaxed) +
                      dz * g_axis_z.load(std::memory_order_relaxed);  // signed distance along c14
  // The self-check: some entity (the player among them) within 40 m of the camera in each window of 512 calls, and
  // (AN3) the nearest one not lying clearly behind the lens (else the fixed sign, or the camera read, is not to be
  // trusted for this window: every entity every frame).
  if (d2 < g_window_nearest) {
    g_window_nearest = d2;
    g_window_along = along;
  }
  if (++g_window_calls >= 512) {
    const float dn = std::sqrt(g_window_nearest);
    const bool nearest_behind = NearestBehind(dn, g_window_along);
    const bool trusted = g_window_nearest < 40.0f * 40.0f && !nearest_behind;
    if (trusted != g_trusted)
      REXLOG_INFO("[anim-lod] camera and positions {} (the nearest entity of 512 calls at {:.1f} m, {:.1f} m along "
                  "c14{})",
                  trusted ? "trusted: distant animation thinned" : "NOT trusted: every entity every frame", dn,
                  g_window_along, nearest_behind ? ": behind the lens" : "");
    g_trusted = trusted;
    g_window_calls = 0;
    g_window_nearest = 1e30f;
  }
  if (g_logged_entities < 8 && REXCVAR_GET(t4_anim_lod_log)) {
    ++g_logged_entities;
    const uint8_t* e = Guest(entity);
    REXLOG_INFO("[anim-lod] entity {:08X} (vtable {:08X}, +0x20 {:08X}) at {:.2f} {:.2f} {:.2f}; camera {:.2f} {:.2f} "
                "{:.2f}: {:.1f} m; dt {:.4f}",
                entity, e ? BeU(e) : 0u, e ? BeU(e + 0x20) : 0u, x, y, z, g_cam_x.load(), g_cam_y.load(),
                g_cam_z.load(), std::sqrt(d2), f1.f64);
  }
  if (!g_trusted) {
    ++g_stats.no_camera;
    return false;
  }
  Entry* entry = Find(entity);
  if (!entry || !(f1.f64 > 0.0)) {
    ++g_stats.full;
    return false;
  }
  entry->stamp = g_calls;
  const bool behind = Behind(g_axis_sign, along);
  const uint8_t period = Period(behind, d2, near_m);
  ++(behind ? g_stats.behind : period > 1 ? g_stats.in_view_far : g_stats.in_view);
  entry->counter = uint8_t((entry->counter + 1) % period);
  if (period > 1 && entry->counter != 0 && entry->acc < 0.2f) {
    entry->acc += float(f1.f64);
    ++g_stats.skipped;
    return true;
  }
  ++(period == 1 ? g_stats.near_run : period == 2 ? g_stats.mid_run : g_stats.far_run);
  if (entry->acc > 0.0f) {
    f1.f64 = double(float(f1.f64) + entry->acc);  // the frames left out, added to this one's step
    entry->acc = 0.0f;
  }
  return false;
}
