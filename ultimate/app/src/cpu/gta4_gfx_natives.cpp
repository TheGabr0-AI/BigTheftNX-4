// BigTheftNX-4 (C4, GFX-NATIVE20): the keys and the verify comparison of the render-thread natives
// (cpu/hot/gta4_gfx_natives.h; docs/C4_GFX_NATIVE20.md).
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ppc/context.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include "cpu/banjo_hot_common.h"
#include "cpu/hot/gta4_gfx_keys.h"

#define T4_GFX_KEY(ADDR, WHAT)                                                                                    \
  REXCVAR_DEFINE_BOOL(t4_gfx_##ADDR, false, "Theft4/GFX natives",                                               \
                      "GFX-NATIVE20: the hand-written native of sub_" #ADDR " (" WHAT "); false: the copy. "     \
                      "Read once (docs/C4_GFX_NATIVE20.md)")                                                    \
      .lifecycle(rex::cvar::Lifecycle::kInitOnly);

T4_GFX_LIST(T4_GFX_KEY)

REXCVAR_DEFINE_BOOL(t4_gfx_verify, false, "Theft4/GFX natives",
                    "GFX-NATIVE20 test key: every call of a GFX native that is on runs the original statements and the "
                    "native on the same state first (both logged, then rolled back) and compares memory, SP, the "
                    "argument registers where a real call stops them, the return register and the non-volatile "
                    "registers; a difference logs \"[gfx] DIFFERENCE\" and turns that native off. Slow: tests only")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace banjo::hand::gfx {

uint8_t g_on[kCount] = {};
thread_local uint32_t t_args = 0;

namespace {

struct Info {
  const char* addr;
  bool (*key)();
};
#define T4_GFX_INFO(ADDR) {#ADDR, [] { return bool(REXCVAR_GET(t4_gfx_##ADDR)); }}
#define T4_GFX_INFO_X(ADDR, WHAT) T4_GFX_INFO(ADDR),
const Info kInfo[kCount] = {T4_GFX_LIST(T4_GFX_INFO_X)};

struct Stats {
  std::atomic<uint64_t> compared{0}, partial{0}, declined{0};
};
Stats g_stats[kCount];
thread_local std::vector<uint8_t> t_final[2];

void Off(uint32_t id) {
  g_on[id] = 1;
}

}  // namespace

uint8_t InitOn(uint32_t id) {
  const uint8_t v = kInfo[id].key() ? 2 : 1;
  if (g_on[id] == 0)
    REXLOG_INFO("[gfx] GFX-NATIVE20 native of sub_{} (t4_gfx_{}): {}{}", kInfo[id].addr, kInfo[id].addr,
                v == 2 ? "ON" : "off", v == 2 && VerifyKey() ? ", verified on every call (t4_gfx_verify)" : "");
  g_on[id] = v;
  return v;
}

bool VerifyKey() {
  static const bool on = REXCVAR_GET(t4_gfx_verify);
  return on;
}

uint8_t* FinalBytes(const ::banjo::hot::WriteLog& log, int which) {
  auto& out = t_final[which];
  out.resize(size_t(log.count) * 16);
  for (uint32_t i = 0; i < log.count; ++i)
    std::memcpy(out.data() + size_t(i) * 16, ::banjo::hot::Raw(log.base, log.entries[i].addr), log.entries[i].len);
  return out.data();
}

namespace {

// addr -> the byte a run left there (the last entry wins: the bytes were read after the whole run).
std::vector<std::pair<uint32_t, uint8_t>> Bytes(const ::banjo::hot::WriteLog& log, const uint8_t* fin, uint32_t sp) {
  std::vector<std::pair<uint32_t, uint8_t>> v;
  for (uint32_t i = 0; i < log.count; ++i) {
    const auto& e = log.entries[i];
    for (uint32_t k = 0; k < e.len; ++k) {
      const uint32_t a = e.addr + k;
      if (a < sp && sp - a <= (1u << 20)) continue;  // the stack below the caller's SP: dead after the return
      v.emplace_back(a, fin[size_t(i) * 16 + k]);
    }
  }
  std::stable_sort(v.begin(), v.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
  // keep the last of equal addresses (all equal anyway: read after the run)
  std::vector<std::pair<uint32_t, uint8_t>> u;
  for (const auto& p : v) {
    if (!u.empty() && u.back().first == p.first) u.back() = p;
    else u.push_back(p);
  }
  return u;
}

void Report(uint32_t id, const char* what, uint64_t x, uint64_t a, uint64_t b) {
  REXLOG_WARN("[gfx] DIFFERENCE sub_{}: {} {:#x}: original {:#x}, native {:#x}; the native is off for this run",
              kInfo[id].addr, what, x, a, b);
  Off(id);
}

}  // namespace

void Compare(uint32_t id, const PPCContext& entry, const PPCContext& a, const ::banjo::hot::WriteLog& la,
             const uint8_t* fa, const PPCContext& b, const ::banjo::hot::WriteLog& lb, const uint8_t* fb, bool took,
             bool returns_r3) {
  Stats& st = g_stats[id];
  if (!took) {
    if (lb.count != 0) Report(id, "declined after storing, entry", 0, 0, lb.count);
    st.declined.fetch_add(1, std::memory_order_relaxed);
    return;
  }
  if (la.overflow || lb.overflow) return;
  if (la.stopped != lb.stopped) {
    Report(id, "stopped at a real call (1) or ran to the end (0)", 0, la.stopped, lb.stopped);
    return;
  }
  const uint32_t sp = entry.r1.u32;
  const auto ma = Bytes(la, fa, sp), mb = Bytes(lb, fb, sp);
  // Each side: its own byte where it stored, else the memory as it was (both runs were rolled back).
  size_t i = 0, j = 0;
  while (i < ma.size() || j < mb.size()) {
    uint32_t addr;
    uint8_t va, vb;
    if (j >= mb.size() || (i < ma.size() && ma[i].first < mb[j].first)) {
      addr = ma[i].first, va = ma[i].second, vb = *::banjo::hot::Raw(la.base, addr), ++i;
    } else if (i >= ma.size() || mb[j].first < ma[i].first) {
      addr = mb[j].first, vb = mb[j].second, va = *::banjo::hot::Raw(lb.base, addr), ++j;
    } else {
      addr = ma[i].first, va = ma[i].second, vb = mb[j].second, ++i, ++j;
    }
    if (va != vb) return Report(id, "memory byte at", addr, va, vb);
  }
  if (a.r1.u64 != b.r1.u64) return Report(id, "SP", 1, a.r1.u64, b.r1.u64);
  const PPCRegister* ga = &a.r0;
  const PPCRegister* gb = &b.r0;
  if (la.stopped) {
    for (uint32_t r = 3; r <= 10; ++r)
      if ((t_args >> r & 1) && ga[r].u64 != gb[r].u64) return Report(id, "argument register r", r, ga[r].u64, gb[r].u64);
    st.partial.fetch_add(1, std::memory_order_relaxed);
  } else {
    if (returns_r3 && a.r3.u64 != b.r3.u64) return Report(id, "return register r", 3, a.r3.u64, b.r3.u64);
    for (uint32_t r = 13; r <= 31; ++r)
      if (ga[r].u64 != gb[r].u64) return Report(id, "non-volatile register r", r, ga[r].u64, gb[r].u64);
  }
  const uint64_t n = st.compared.fetch_add(1, std::memory_order_relaxed) + 1;
  if ((n & (n - 1)) == 0 && n >= 16)
    REXLOG_INFO("[gfx] verify sub_{}: {} calls compared, equal ({} up to a real call, {} declined)", kInfo[id].addr, n,
                st.partial.load(std::memory_order_relaxed), st.declined.load(std::memory_order_relaxed));
}

}  // namespace banjo::hand::gfx
