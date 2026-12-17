// BigTheftNX-4 (C4, GFX-NATIVE20, docs/C4_GFX_NATIVE20.md): hand-written natives of GTA IV's render-thread functions.
// Included at the end of banjo_hand_natives.h (outside its namespaces). hand.txt lists each as
// "<address> id=gfx_<address> calls=... verify"; tools/localize_native.py puts the native in front of the function's
// copy everywhere the copy runs, and (verify) gives the native's call struct C the original statements, C::Original.
//
// The rules of every native here (the audio natives' method, docs/GFX1_AUDIT.md section 1):
//   - the guest memory it leaves is the original's, byte for byte, outside the dead stack below the caller's SP;
//   - the guest calls it makes are the original's, in the same order, with the same argument registers, the same SP
//     (the callees' frames land where they would) and the same back-chain word at it;
//   - no floating-point operation is reordered, fused or replaced (the natives that compute in floats use the copies'
//     own REX_ operations in the original order);
//   - a case it does not cover is declined BEFORE any store or call (return false): the generated copy runs it.
// What a native gains (each says): the guest stack frame and its register saves, loads repeated where no store or call
// in between could change them (kept until the next store or call), a byte-swap per field, redundant stores of a word
// stored again before anything reads it, a trampoline call.
//
// Keys: t4_gfx_<address> (one per native, off by default; gta4_gfx_natives.cpp), read once. t4_gfx_verify (a test key,
// off): every call of a native that is on first runs the original statements and the native on the same state, both
// logged (their stores recorded, then rolled back), and compares: the memory they leave, SP, the argument registers of
// the call where both stop (a real call stops a logged run, as for the guard), the return register when the function
// returns one, and the non-volatile registers. A difference is logged ("[gfx] DIFFERENCE") and switches that native
// off for the rest of the run; the call then runs the copy.
#pragma once

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <type_traits>

#include "cpu/hot/gta4_gfx_keys.h"

namespace banjo::hand::gfx {


[[gnu::always_inline]] inline uint32_t L32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline uint64_t L64(uint8_t* base, uint32_t a) {
  uint64_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 8);
  return __builtin_bswap64(v);
}
[[gnu::always_inline]] inline uint32_t L16(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t L8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
// A store outside the stack: recorded in a logged run, its store card marked as the copies' REX_CARD does.
template <class S>
[[gnu::always_inline]] inline bool S32(S& s, uint8_t* base, uint32_t a, uint32_t v) {
  if (!s.Note(a, 4)) return false;
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
  ::banjo::hot::Card(base, a, 4);
  return true;
}
template <class S>
[[gnu::always_inline]] inline bool S64(S& s, uint8_t* base, uint32_t a, uint64_t v) {
  if (!s.Note(a, 8)) return false;
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
  ::banjo::hot::Card(base, a, 8);
  return true;
}
// A store to the stack (no card, as the copies' stack stores).
template <class S>
[[gnu::always_inline]] inline bool S32Stack(S& s, uint8_t* base, uint32_t a, uint32_t v) {
  if (!s.Note(a, 4)) return false;
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
  return true;
}
// The original's frame: SP moved down and the back-chain word (stwu) written, as before the first call it makes.
template <class S>
[[gnu::always_inline]] inline bool Frame(S& s, PPCContext& ctx, uint8_t* base, uint32_t sp, uint32_t size) {
  if (!S32Stack(s, base, sp - size, sp)) return false;
  ctx.r1.u64 = sp - size;
  return true;
}
// rlwimi's insert: the bits of v under mask m, the rest of r.
[[gnu::always_inline]] constexpr uint32_t Insert(uint32_t r, uint32_t v, uint32_t m) { return (v & m) | (r & ~m); }
[[gnu::always_inline]] constexpr uint32_t Rotl(uint32_t v, uint32_t n) { return n ? (v << n) | (v >> (32 - n)) : v; }

// The verify key's run: the original and the native, both logged on copies of the registers, each rolled back.
template <class C, class F>
[[gnu::noinline, gnu::cold]] void Verify(uint32_t id, PPCContext& ctx, uint8_t* base, bool returns_r3, F&& body) {
  static thread_local ::banjo::hot::WriteLog la, lb;
  PPCContext a = ctx;
  la.Reset(base);
  {
    ::banjo::hot::Logged sa{la};
    C::Original(a, base, sa);
  }
  const uint8_t* fa = FinalBytes(la, 0);
  la.RollBack();
  PPCContext b = ctx;
  lb.Reset(base);
  t_args = 0;
  bool took;
  {
    ::banjo::hot::Logged sb{lb};
    took = body(b, base, sb);
  }
  const uint8_t* fb = FinalBytes(lb, 1);
  lb.RollBack();
  Compare(id, ctx, a, la, fa, b, lb, fb, took, returns_r3);
}

// The usual entry: the running form only (the guard's logged forms and the counting form run the copy).
#define T4_GFX_ENTRY(ID, RETURNS_R3)                                                                     \
  template <class C, class S>                                                                          \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {          \
    if constexpr (!std::is_same_v<S, ::banjo::hot::Fast>) {                                            \
      return false;                                                                                    \
    } else {                                                                                           \
      if (!::banjo::hand::gfx::On(ID)) [[unlikely]]                                                    \
        return false;                                                                                  \
      if (::banjo::hand::gfx::VerifyKey()) [[unlikely]] {                                              \
        ::banjo::hand::gfx::Verify<C>(ID, ctx, base, RETURNS_R3,                                       \
                                      [](PPCContext& c, uint8_t* b, ::banjo::hot::Logged& l) {         \
                                        return Body<C>(c, b, l);                                       \
                                      });                                                              \
        if (!::banjo::hand::gfx::On(ID)) return false;                                                 \
      }                                                                                                \
      return Body<C>(ctx, base, s);                                                                    \
    }                                                                                                  \
  }

// A call of the native's struct (a copy, or a real call that stops a logged run); then the logged run's end.
#define T4_GFX_CALL(FN, ARGS)                  \
  do {                                         \
    ::banjo::hand::gfx::t_args = (ARGS);       \
    C::FN(ctx, base, s);                       \
    if (s.Stopped()) return true;              \
  } while (0)
// An indirect call (bctrl): a logged run stops before it, as the original's. Its site cache is a function-local static in
// the section rex_site_cache. Every Body is static (C8T, 2026-12-17; 828C8588's calls the macro itself): the static of a
// template with external linkage is COMDAT and, without LTO (the PGOGEN build), GCC refuses it next to a generated copy's
// plain one in the same section ("section type conflict", banjo_hot_guest.cpp: n_828E57B0.h). Same code and cache.
#define T4_GFX_CALL_INDIRECT(SITE_FN, SITE, TARGET, ARGS)                \
  do {                                                                 \
    ::banjo::hand::gfx::t_args = (ARGS);                               \
    if (s.Open()) return true;                                         \
    ctx.ctr.u64 = (TARGET);                                            \
    REX_CALL_INDIRECT_FUNC_AT(SITE_FN, SITE, (TARGET));                \
  } while (0)
#define T4_GFX_ARGS(...) ::banjo::hand::gfx::ArgMask({__VA_ARGS__})
constexpr uint32_t ArgMask(std::initializer_list<int> regs) {
  uint32_t m = 0;
  for (int r : regs) m |= 1u << r;
  return m;
}

}  // namespace banjo::hand::gfx

namespace banjo::hand {

// ---------------------------------------------------------------------------------------------------------------
// sub_828CC1A0 (A4 PROF: 26 samples, 2.6 % of T4 Render). A model's draw of one bucket: SetWorldMatrix (828BD250, a
// member: its copy), then for each geometry group of the bucket (backwards), when the group's bit is set in the mask
// (r7, or no mask), each of its geometries (backwards) whose shader's draw bucket (byte 9 of the shader the geometry's
// index names) is r6 (or r6 == -1) is drawn by 828C42F0 (a real call).
// The native: the group array, the geometry index array and the shader table are loaded once and kept until the next
// call (the original reloads the three, plus the model's +8 -> +8 chain, for every geometry it only tests).
// Frame 176; no store of its own besides the back chain; r3 at return is not a result (void).
namespace n_gfx_828CC1A0 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32;
  const uint32_t obj = ctx.r3.u32, idx = ctx.r5.u32, mask_ptr = ctx.r7.u32;
  const int32_t filter = int32_t(ctx.r6.u32);
  if (!Frame(s, ctx, base, sp, 176)) return true;
  ctx.r3.u64 = L32(base, 0x831C2200u);
  T4_GFX_CALL(sub_828BD250, T4_GFX_ARGS(3, 4));
  const uint32_t bucket = L32(base, obj + ((idx + 16u) << 2));
  for (int32_t g = int32_t(L16(base, bucket + 4)) - 1; g >= 0; --g) {
    if (mask_ptr != 0) {
      const uint32_t words = L32(base, mask_ptr);
      const uint32_t word = L32(base, words + (uint32_t(g >> 5) << 2));
      if (!(word & (1u << (uint32_t(g) & 31u)))) continue;
    }
    const uint32_t group = L32(base, L32(base, bucket) + (uint32_t(g) << 2));
    int32_t k = int32_t(L16(base, group + 26)) - 1;
    while (k >= 0) {
      if (filter != -1) {
        // Kept until the next call: nothing between two tests stores.
        const uint32_t index_array = L32(base, group + 16);
        const uint32_t shaders = L32(base, L32(base, obj + 8) + 8);
        for (; k >= 0; --k) {
          const uint32_t sh = L32(base, shaders + (L16(base, index_array + (uint32_t(k) << 1)) << 2));
          if (int32_t(L8(base, sh + 9)) == filter) break;
        }
        if (k < 0) break;
      }
      ctx.r3.u64 = group;
      ctx.r4.u64 = uint32_t(k);
      T4_GFX_CALL(sub_828C42F0, T4_GFX_ARGS(3, 4));
      --k;
    }
  }
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828CC1A0, false)
}  // namespace n_gfx_828CC1A0

// ---------------------------------------------------------------------------------------------------------------
// sub_828D41A8 (A4 PROF: 35 samples, 3.5 %). A model's drawable list for one bucket (r7): SetWorldMatrix (r5), then
// every non-null drawable of the list whose bucket bit (r7) is set in the mask (r8, or no mask) is drawn by 828C4338.
// The bit test does not depend on the entry: the native reads the mask word once until the next call, and runs over
// the null entries without the test; with the bit clear and no call to make, the list is not walked at all (the
// original only loads from it). Frame 160.
namespace n_gfx_828D41A8 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32;
  const uint32_t a4 = ctx.r4.u32, a6 = ctx.r6.u32, idx = ctx.r7.u32, mask_ptr = ctx.r8.u32;
  const uint32_t list = L32(base, ctx.r3.u32 + ((idx + 12u) << 2));
  if (!Frame(s, ctx, base, sp, 160)) return true;
  ctx.r4.u64 = ctx.r5.u64;
  ctx.r3.u64 = L32(base, 0x831C2200u);
  T4_GFX_CALL(sub_828BD250, T4_GFX_ARGS(3, 4));
  uint32_t i = 0;
  for (;;) {
    // The count and the array are kept until the next call (the original reloads both for every entry).
    const uint32_t n = L16(base, list + 4), entries = L32(base, list);
    uint32_t d = 0;
    while (i < n && (d = L32(base, entries + (i << 2))) == 0) ++i;
    if (i >= n) break;
    if (mask_ptr != 0) {
      const uint32_t word = L32(base, L32(base, mask_ptr) + (uint32_t(int32_t(idx) >> 5) << 2));
      if (!(word & (1u << (idx & 31u)))) break;  // the same word for every later entry until a call: none is drawn
    }
    ctx.r3.u64 = d;
    ctx.r4.u64 = a4;
    ctx.r5.u64 = a6;
    ctx.r6.u64 = idx;
    T4_GFX_CALL(sub_828C4338, T4_GFX_ARGS(3, 4, 5, 6));
    ++i;
  }
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828D41A8, false)
}  // namespace n_gfx_828D41A8

// ---------------------------------------------------------------------------------------------------------------
// sub_828C8588 (A4 PROF: 15 samples): an effect variable's value stored in its slot (table 0x82B0D280), then the tail
// call 828E02E8, a trampoline that calls the device's setter for that variable (its vtable +64, the variable's offset
// from table 0x82B0D8F8). The native does both: the store and the indirect call, without the trampoline's call.
// r10 = r3 * 4 as the original leaves it for the callee; r3 = the device, r11 the setter, as the trampoline does.
namespace n_gfx_828C8588 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t var = ctx.r3.u32;
  if (!S32(s, base, 0x82B0D280u + (var << 2), ctx.r4.u32)) return true;
  if constexpr (!std::is_same_v<S, ::banjo::hot::Fast>) {
    // A logged run (verify) stops where the original's does: at its call of the trampoline (r3, r4 and r10 set).
    ctx.r10.u64 = var << 2;
    t_args = ArgMask({3, 4, 10});
    s.Open();
    return true;
  }
  // 828E02E8: r9 = r3 * 4; r11 = table[r3]; r10 = 0x83120000; r3 = device; r11 = r3 + r11; ctr = [r11 + 64]
  const uint32_t dev = L32(base, 0x831C22A4u);
  const uint32_t target = L32(base, dev + L32(base, 0x82B0D8F8u + (var << 2)) + 64);
  ctx.r9.u64 = var << 2;
  ctx.r10.u64 = 0x831C0000u;
  ctx.r11.u64 = target;
  ctx.r3.u64 = dev;
  ctx.ctr.u64 = target;
  t_args = ArgMask({3, 4});
  if (s.Open()) return true;
  REX_CALL_INDIRECT_FUNC_AT(0x828C8588, 100, target);
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828C8588, false)
}  // namespace n_gfx_828C8588

// ---------------------------------------------------------------------------------------------------------------
// sub_82A44B78 (A4 PROF: 19 samples): the XDK's D3DDevice_SetTexture. With a texture, its fetch constant (six words
// at device + (stage + 48) * 24) takes the texture's base, mip, size, swizzle and filter fields and the dirty mask
// (device + 24, 64 bits) gets r6; the stage's slot (device + (stage + 3134) * 4) takes the texture; the previous one,
// if any, gets the device's fence (+10908) or, when its usage bits meet the device's (+10912), a 64-bit fence command
// in the command buffer (+13508; 82A46FB0, a real call, when the buffer is full). The native: each field read once
// and each word of the fetch constant stored once (the original stores +16 three times); every value as the
// original's rlwinm / rlwimi. Declines when the texture's fields overlap what it stores (the original's later reads
// would see the stores). Frame 176: the command's high bit is the stale stack word at 80(SP), as the original's.
namespace n_gfx_82A44B78 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32, frame = sp - 176;
  const uint32_t dev = ctx.r3.u32, stage = ctx.r4.u32, tex = ctx.r5.u32;
  const uint64_t dirty = ctx.r6.u64;
  const uint32_t slot = dev + ((stage + 3134u) << 2);
  const uint32_t prev = L32(base, slot);
  if (tex != 0) {
    const uint32_t f = dev + (stage + 48u) * 24u;
    // The original reads +44 of the texture again after storing the fetch constant and the dirty mask.
    if (uint64_t(tex) + 52 > f && tex + 28u < uint64_t(f) + 24) return false;
    if (uint64_t(tex) + 52 > dev + 24u && tex + 28u < uint64_t(dev) + 32) return false;
    const uint32_t w32 = L32(base, tex + 32), w48 = L32(base, tex + 48), w44 = L32(base, tex + 44);
    const uint32_t w28 = L32(base, tex + 28), w40 = L32(base, tex + 40), w36 = L32(base, tex + 36);
    const uint32_t max_mip = L8(base, dev + stage + 11942), min_level = L8(base, dev + stage + 11968);
    const uint32_t f0 = L32(base, f), f4 = L32(base, f + 4), f12 = L32(base, f + 12), f16 = L32(base, f + 16);
    const uint32_t f20 = L32(base, f + 20);
    const uint32_t hi32 = ((w32 >> 20) + 512u) & 0x1000u, hi48 = ((w48 >> 20) + 512u) & 0x1000u;
    const uint32_t v0 = Insert(w28, f0, 0x003FFC00u);
    const uint32_t v4 = Insert(hi32 + (w32 & 0x1FFFFFFFu), f4, 0x800u);
    const uint32_t v12 = Insert(w40, f12, 0x7FF80000u);
    const uint32_t v20 = Insert(hi48 + (w48 & 0x1FFFFE00u), f20, 0x1FFu);
    uint32_t v16 = Insert(w44, f16, 0xFFFFFC03u);
    const uint32_t lod = ((w44 >> 2) & 0xFu) > max_mip ? ((w44 >> 2) & 0xFu) : max_mip;
    v16 = Insert(v16, lod << 2, 0x3Cu);
    const uint32_t bias = (w44 >> 6) & 0xFu;
    v16 = Insert(v16, (bias < min_level ? bias : min_level) << 6, 0x3C0u);
    if (!S32(s, base, f + 8, w36) || !S32(s, base, f + 16, v16) || !S32(s, base, f, v0) || !S32(s, base, f + 4, v4) ||
        !S32(s, base, f + 12, v12) || !S32(s, base, f + 20, v20))
      return true;
    if (!S64(s, base, dev + 24, L64(base, dev + 24) | dirty)) return true;
  }
  if (!S32(s, base, slot, tex)) return true;
  if (prev == 0) return true;
  const uint32_t fence = L32(base, dev + 10908);
  if (fence != 0) {
    S32(s, base, prev + 8, fence);
    return true;
  }
  if (!(L32(base, dev + 10912) & L32(base, prev))) return true;
  uint32_t cmd = L32(base, dev + 13508);
  if (cmd >= L32(base, dev + 13512)) {
    if (!Frame(s, ctx, base, sp, 176)) return true;
    ctx.r3.u64 = dev;
    T4_GFX_CALL(sub_82A46FB0, T4_GFX_ARGS(3));
    ctx.r1.u64 = sp;
    cmd = ctx.r3.u32;
  }
  const uint32_t high = (L32(base, frame + 80) & 0x80000000u) | (prev >> 2);
  if (!S64(s, base, cmd, (uint64_t(high) << 32) | 0xFFFFFFFFull)) return true;
  S32(s, base, dev + 13508, cmd + 8);
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k82A44B78, false)
}  // namespace n_gfx_82A44B78

// ---------------------------------------------------------------------------------------------------------------
// sub_828E0048 (A4 PROF: 41 samples, 4.1 % of T4 Render). A texture stage's sampler: its texture through
// D3DDevice_SetTexture (82A44B78; the texture from the object's vtable +60 when there is an object), then its 12 sampler
// states: the 13 defaults of 0x82B0D24C copied to a stack array, the (index, value) pairs (r6, r5 of them) written over
// it, and each of the 12 states that differs from the stage's cached one (0x831C5890 + stage * 52) stored there and
// sent through the device's setter (device + table 0x82B0D8C0[k] + 468, an indirect call). The native keeps the array
// in host memory (no guest copy, no byte-swapped stack stores and reloads); a pair whose index is past the array writes
// the guest stack as the original's (its address is the original's, wrapping as stwx). Frame 208.
namespace n_gfx_828E0048 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32, frame = sp - 208;
  const uint32_t stage = ctx.r3.u32, obj = ctx.r4.u32, n = ctx.r5.u32, pairs = ctx.r6.u32;
  const uint32_t shift = (stage + 32u) & 0x7Fu;
  const uint64_t bit = shift & 0x40u ? 0 : (0x8000000000000000ull >> shift);
  if (!Frame(s, ctx, base, sp, 208)) return true;
  uint32_t tex = 0;
  const uint32_t dev = L32(base, 0x831C22A4u);
  if (obj != 0) {
    const uint32_t target = L32(base, L32(base, obj) + 60);
    ctx.r3.u64 = obj;
    ctx.r11.u64 = target;
    T4_GFX_CALL_INDIRECT(0x828E0048, 100, target, T4_GFX_ARGS(3));
    tex = ctx.r3.u32;
  }
  ctx.r3.u64 = dev;
  ctx.r4.u64 = stage;
  ctx.r5.u64 = tex;
  ctx.r6.u64 = bit;
  ctx.r9.u64 = stage + 32u;
  ctx.r10.u64 = 0x8000000000000000ull;
  T4_GFX_CALL(sub_82A44B78, T4_GFX_ARGS(3, 4, 5, 6));
  if (obj == 0) {
    ctx.r1.u64 = sp;
    return true;
  }
  uint32_t a[13];
  for (uint32_t k = 0; k < 13; ++k) a[k] = L32(base, 0x82B0D24Cu + 4 * k);
  for (uint32_t i = 0; i < n && int32_t(n) > 0; ++i) {
    const uint32_t idx = L32(base, pairs + 8 * i), val = L32(base, pairs + 8 * i + 4);
    const uint32_t w = idx << 2;  // rlwinm r9,r9,2,0,29: an index past 2^30 wraps onto the array as the original's
    if (w < 52) a[w >> 2] = val;
    else if (!S32(s, base, frame + 96 + w, val)) return true;  // past the array: anywhere (32-bit wrap), so carded
  }
  const uint32_t cache = 0x831C5890u + stage * 52u;
  for (uint32_t k = 0; k < 12; ++k) {
    const uint32_t want = a[k];
    if (L32(base, cache + 4 * k) == want) continue;
    const uint32_t d = L32(base, 0x831C22A4u);
    const uint32_t off = L32(base, 0x82B0D8C0u + 4 * k);
    if (!S32(s, base, cache + 4 * k, want)) return true;
    const uint32_t target = L32(base, d + off + 468);
    ctx.r3.u64 = d;
    ctx.r4.u64 = stage;
    ctx.r5.u64 = want;
    ctx.r11.u64 = target;
    T4_GFX_CALL_INDIRECT(0x828E0048, 101, target, T4_GFX_ARGS(3, 4, 5));
  }
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828E0048, false)
}  // namespace n_gfx_828E0048

// ---------------------------------------------------------------------------------------------------------------
// sub_828C8DB0 / sub_828C8E80 (A4 PROF: 25 + 14 samples). An effect pass's texture bindings: the pass's effect made
// current (828DFF00 / 828DFF28, real calls), then for each of its n two-byte entries (variable, sampler): a variable
// without a value of its own (byte 0 of the per-variable flags at r5 +16) binds its texture through the trampoline
// 828E01B8 / 828E02B0 (its stage from the sampler table of r4 +4, + 16 for 828C8DB0), with the texture, its filter
// byte / 2 and its +24 word from the variable's 48-byte record (r6); a variable with one goes to 828E0348 / 828E0360.
// The natives fold the trampoline: they compute its registers (r3 the stage, r4-r6 moved down, r10 / r11 as it leaves
// them) and call the sampler setter 828E0048 directly (a logged run stops where the original's does: at the
// trampoline, its five registers set). Everything else as the original, reloads included (each entry makes a call).
// 828C8DB0 reads the count after its first call, 828C8E80 before it, as their originals. Frames 144.
namespace gfx_detail_tex {
template <bool kPlus16, class C, class S>
[[gnu::always_inline]] inline bool Fold(PPCContext& __restrict ctx, uint8_t* base, S& s, uint32_t obj, uint32_t b1,
                                       uint32_t r5, uint32_t r6, uint32_t r7) {
  using namespace ::banjo::hand::gfx;
  if constexpr (!std::is_same_v<S, ::banjo::hot::Fast>) {
    ctx.r3.u64 = obj, ctx.r4.u64 = b1, ctx.r5.u64 = r5, ctx.r6.u64 = r6, ctx.r7.u64 = r7;
    t_args = ArgMask({3, 4, 5, 6, 7});
    s.Open();
    return true;
  } else {
    const uint32_t table = L32(base, obj + 4);
    const uint32_t stage = L16(base, b1 * 8u + table + 2);
    ctx.r10.u64 = table;
    ctx.r11.u64 = stage;
    ctx.r3.u64 = kPlus16 ? stage + 16u : stage;
    ctx.r4.u64 = r5, ctx.r5.u64 = r6, ctx.r6.u64 = r7, ctx.r7.u64 = r7;
    C::sub_828E0048(ctx, base, s);
    return false;
  }
}
}  // namespace gfx_detail_tex

namespace n_gfx_828C8DB0 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32;
  const uint32_t list = ctx.r3.u32, obj = ctx.r4.u32, fx = ctx.r5.u32, recs = ctx.r6.u32;
  if (!Frame(s, ctx, base, sp, 144)) return true;
  ctx.r3.u64 = obj;
  T4_GFX_CALL(sub_828DFF00, T4_GFX_ARGS(3));
  const int32_t n = int32_t(L16(base, list + 8));
  for (int32_t i = 0; i < n; ++i) {
    const uint32_t e = L32(base, list + 4) + 2u * uint32_t(i);
    const uint32_t v = L8(base, e);
    const uint32_t flags = L32(base, fx + 16);
    if (L8(base, flags + v) == 0) {
      const uint32_t b1 = L8(base, e + 1);
      const uint32_t rec = L32(base, recs) + v * 48u;
      const uint32_t tex = L32(base, L32(base, fx) + v * 4u);
      ctx.r8.u64 = v * 4u, ctx.r9.u64 = L32(base, recs);
      if (gfx_detail_tex::Fold<true, C>(ctx, base, s, obj, b1, tex, L8(base, rec + 2) >> 1, L32(base, rec + 24)))
        return true;
    } else {
      const uint32_t e2 = L32(base, list + 4) + 2u * uint32_t(i);
      const uint32_t v2 = L8(base, e2);
      ctx.r4.u64 = L8(base, e2 + 1);
      ctx.r6.u64 = L8(base, v2 + flags);
      ctx.r5.u64 = L32(base, L32(base, fx) + v2 * 4u);
      ctx.r3.u64 = obj;
      T4_GFX_CALL(sub_828E0348, T4_GFX_ARGS(3, 4, 5, 6));
    }
    if (s.Stopped()) return true;
  }
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828C8DB0, false)
}  // namespace n_gfx_828C8DB0

namespace n_gfx_828C8E80 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32;
  const uint32_t list = ctx.r3.u32, obj = ctx.r4.u32, fx = ctx.r5.u32, recs = ctx.r6.u32;
  const int32_t n = int32_t(L16(base, list + 8));
  if (!Frame(s, ctx, base, sp, 144)) return true;
  ctx.r3.u64 = obj;
  T4_GFX_CALL(sub_828DFF28, T4_GFX_ARGS(3));
  for (int32_t i = 0; i < n; ++i) {
    const uint32_t e = L32(base, list + 4) + 2u * uint32_t(i);
    const uint32_t v = L8(base, e), b1 = L8(base, e + 1);
    const uint32_t flag = L8(base, L32(base, fx + 16) + v);
    if (flag == 0) {
      const uint32_t rec = L32(base, recs) + v * 48u;
      const uint32_t tex = L32(base, L32(base, fx) + v * 4u);
      ctx.r8.u64 = v * 4u, ctx.r9.u64 = L32(base, recs);
      if (gfx_detail_tex::Fold<false, C>(ctx, base, s, obj, b1, tex, L8(base, rec + 2) >> 1, L32(base, rec + 24)))
        return true;
    } else {
      ctx.r5.u64 = L32(base, L32(base, fx) + v * 4u);
      ctx.r3.u64 = obj, ctx.r4.u64 = b1, ctx.r6.u64 = flag;
      T4_GFX_CALL(sub_828E0360, T4_GFX_ARGS(3, 4, 5, 6));
    }
    if (s.Stopped()) return true;
  }
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828C8E80, false)
}  // namespace n_gfx_828C8E80

// ---------------------------------------------------------------------------------------------------------------
// sub_828E7000 (A4 PROF: 42 samples, 4.2 %). A geometry's draw: with an instance buffer (+68), the stream source 1 set
// (828BEA58), the draw (828BFC00) and the stream reset (828BEAA8); otherwise the draw alone with the vertex buffer of
// +4. The index buffer / count pair is chosen by the LOD flag (+72: the word at 0x831C6214). The original saves LR,
// r30 and r31 to the guest stack and reloads them; the native keeps them in host registers. Frame 112.
namespace n_gfx_828E7000 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32, geo = ctx.r3.u32;
  const uint32_t lod = L32(base, geo + 72) != 0 ? L32(base, 0x831C6214u) : 0u;
  const uint32_t inst = L32(base, geo + 68);
  if (!Frame(s, ctx, base, sp, 112)) return true;
  if (inst != 0) {
    ctx.r3.u64 = 1, ctx.r4.u64 = inst, ctx.r5.u64 = 0, ctx.r6.u64 = L32(base, inst + 12);
    T4_GFX_CALL(sub_828BEA58, T4_GFX_ARGS(3, 4, 5, 6));
  }
  const uint32_t o11 = (lod + 7u) << 2, o10 = (lod + 3u) << 2;
  ctx.r7.u64 = L32(base, geo + 44);
  ctx.r4.u64 = L32(base, geo + (inst != 0 ? 64u : 4u));
  ctx.r3.u64 = L16(base, geo + 54);
  ctx.r6.u64 = L32(base, o11 + geo);
  ctx.r5.u64 = L32(base, o10 + geo);
  ctx.r10.u64 = o10, ctx.r11.u64 = o11;
  T4_GFX_CALL(sub_828BFC00, T4_GFX_ARGS(3, 4, 5, 6, 7));
  if (inst != 0) {
    ctx.r3.u64 = 1;
    T4_GFX_CALL(sub_828BEAA8, T4_GFX_ARGS(3));
  }
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828E7000, false)
}  // namespace n_gfx_828E7000

// ---------------------------------------------------------------------------------------------------------------
// sub_828BFC00 (A4 PROF: part of 828E7000's tree). The draw itself: the vertex declaration when it changed (the
// current one at 0x831C22A8; 82A42930 sets it), the vertex buffer's stream (82A3B7B0), the index buffer (82A3B690; the
// current geometry stored at 0x831C2414) and DrawIndexedPrimitive (82A3E348) with the primitive type of table
// 0x82B0B4F4 and the index count clamped to the buffer's. The device (0x831C22A4) is read again before each call, as
// the original does. Frame 144.
namespace n_gfx_828BFC00 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32;
  const uint32_t prim = ctx.r3.u32, decl = ctx.r4.u32, vb = ctx.r5.u32, ib = ctx.r6.u32;
  uint32_t count = ctx.r7.u32;
  if (count == 0 || int32_t(count) > int32_t(L32(base, ib + 4))) count = L32(base, ib + 4);
  if (!Frame(s, ctx, base, sp, 144)) return true;
  if (decl != 0 && decl != L32(base, 0x831C22A8u)) {
    ctx.r3.u64 = L32(base, 0x831C22A4u);
    ctx.r4.u64 = L32(base, decl);
    if (!S32(s, base, 0x831C22A8u, decl)) return true;
    T4_GFX_CALL(sub_82A42930, T4_GFX_ARGS(3, 4));
  }
  ctx.r3.u64 = L32(base, 0x831C22A4u);
  ctx.r4.u64 = L32(base, ib + 12);
  T4_GFX_CALL(sub_82A3B7B0, T4_GFX_ARGS(3, 4));
  ctx.r8.u64 = 1, ctx.r7.u64 = L32(base, vb + 12), ctx.r6.u64 = 0, ctx.r5.u64 = L32(base, vb + 28), ctx.r4.u64 = 0;
  ctx.r3.u64 = L32(base, 0x831C22A4u);
  if (!S32(s, base, 0x831C2414u, vb)) return true;
  T4_GFX_CALL(sub_82A3B690, T4_GFX_ARGS(3, 4, 5, 6, 7, 8));
  ctx.r10.u64 = prim << 2;
  ctx.r3.u64 = L32(base, 0x831C22A4u);
  ctx.r11.u64 = 0x82B0B4F4u;
  ctx.r7.u64 = count, ctx.r6.u64 = 0, ctx.r5.u64 = 0;
  ctx.r4.u64 = L32(base, 0x82B0B4F4u + (prim << 2));
  T4_GFX_CALL(sub_82A3E348, T4_GFX_ARGS(3, 4, 5, 6, 7));
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828BFC00, false)
}  // namespace n_gfx_828BFC00

// ---------------------------------------------------------------------------------------------------------------
// sub_828C6620 (A4 PROF: 29 samples, 2.9 %). A shader's passes: the pass count from 828C6568 (a member: its copy); for
// each pass its effect pass made current (0x831C3DDC; 828C8F38 binds it), the geometry drawn (828C42F0) and, with the
// "after" flag (0x831C3DD9), 827BAEE0; then the current pass and technique (0x831C3DE0) cleared. Frame 160.
namespace n_gfx_828C6620 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32;
  const uint32_t sh = ctx.r3.u32, a4 = ctx.r4.u32, a5 = ctx.r5.u32;
  if (!Frame(s, ctx, base, sp, 160)) return true;
  ctx.r5.u64 = ctx.r7.u64, ctx.r6.u64 = 0, ctx.r4.u64 = 0;
  T4_GFX_CALL(sub_828C6568, T4_GFX_ARGS(3, 4, 5, 6));
  const int32_t passes = int32_t(ctx.r3.u32);
  for (int32_t p = 0; p < passes; ++p) {
    const uint32_t g = L32(base, sh + 24);
    const uint32_t pass = L32(base, L32(base, 0x831C3DE0u) + 8) + uint32_t(p) * 32u;
    if (!S32(s, base, 0x831C3DDCu, pass)) return true;
    ctx.r3.u64 = pass, ctx.r4.u64 = g + 16, ctx.r5.u64 = g + 24, ctx.r6.u64 = sh + 20, ctx.r7.u64 = g + 8;
    ctx.r10.u64 = L32(base, L32(base, 0x831C3DE0u) + 8), ctx.r11.u64 = g;
    T4_GFX_CALL(sub_828C8F38, T4_GFX_ARGS(3, 4, 5, 6, 7));
    ctx.r3.u64 = a4, ctx.r4.u64 = a5;
    T4_GFX_CALL(sub_828C42F0, T4_GFX_ARGS(3, 4));
    if (L8(base, 0x831C3DD9u) != 0) {
      ctx.r3.u64 = L32(base, 0x831C3DDCu);
      T4_GFX_CALL(sub_827BAEE0, T4_GFX_ARGS(3));
    }
    if (!S32(s, base, 0x831C3DDCu, 0)) return true;
  }
  S32(s, base, 0x831C3DE0u, 0);
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828C6620, false)
}  // namespace n_gfx_828C6620

// ---------------------------------------------------------------------------------------------------------------
// Vector helpers of the matrix natives: lvx / stvx (the address's low 4 bits dropped), the register in the copies'
// host lane order (the 16 bytes reversed: PPC lane i is host lane 3 - i), the same simde operations and REX_VMADDFP as
// the copies, so every float result is the copies' bit for bit.
namespace gfx_vec {
using namespace ::banjo::hand::gfx;
[[gnu::always_inline]] inline simde__m128i LVX(uint8_t* base, uint32_t a) {
  return REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)::banjo::hot::Raw(base, a & ~15u)));
}
template <class S>
[[gnu::always_inline]] inline bool STVX(S& s, uint8_t* base, uint32_t a, simde__m128i v, bool card) {
  a &= ~15u;
  if (!s.Note(a, 16)) return false;
  simde_mm_store_si128((simde__m128i*)::banjo::hot::Raw(base, a), REX_BSWAP128(v));
  if (card) ::banjo::hot::Card(base, a, 16);
  return true;
}
// vspltw v, x, LANE (PPC lane): host lane 3 - LANE.
template <int LANE>
[[gnu::always_inline]] inline simde__m128 Splat(simde__m128i x) {
  constexpr int h = 3 - LANE;
  return simde_mm_castsi128_ps(simde_mm_shuffle_epi32(x, h | (h << 2) | (h << 4) | (h << 6)));
}
// A world matrix (4 rows at m) times the 4 rows at the stack's l (rows 0-2: x, y, z; row 3: the position), the rows
// written back to l, as 828CC298 / 828D4268 compute it (the same operation order: row 0's product, then the fused
// row 1 and row 2 terms; row 3 starts from the matrix's row 3).
// C6: VMX flushes denormals to zero, and the copy turns the host's flush mode on before its first vmulfp
// (ctx.fpscr.enableFlushMode()); without it a product that underflows gave 0x00000001 where the copy gives 0 (G1 and
// C5 G1b: "memory byte at 0xda1c8e0f: original 0x0, native 0x1", the w lane of a row 828BD250 copies to the device).
template <class S>
[[gnu::always_inline]] inline bool Compose(PPCContext& __restrict ctx, S& s, uint8_t* base, uint32_t m, uint32_t l) {
  ctx.fpscr.enableFlushMode();
  const simde__m128 r0 = simde_mm_castsi128_ps(LVX(base, m)), r1 = simde_mm_castsi128_ps(LVX(base, m + 16));
  const simde__m128 r2 = simde_mm_castsi128_ps(LVX(base, m + 32)), r3 = simde_mm_castsi128_ps(LVX(base, m + 48));
  const simde__m128i l0 = LVX(base, l), l1 = LVX(base, l + 16), l2 = LVX(base, l + 32), l3 = LVX(base, l + 48);
  simde__m128 o0 = simde_mm_mul_ps(r0, Splat<0>(l0));
  simde__m128 o1 = simde_mm_mul_ps(r0, Splat<0>(l1));
  simde__m128 o2 = simde_mm_mul_ps(r0, Splat<0>(l2));
  o0 = REX_VMADDFP(r1, Splat<1>(l0), o0);
  simde__m128 o3 = REX_VMADDFP(r0, Splat<0>(l3), r3);
  o1 = REX_VMADDFP(r1, Splat<1>(l1), o1);
  o2 = REX_VMADDFP(r1, Splat<1>(l2), o2);
  o3 = REX_VMADDFP(r1, Splat<1>(l3), o3);
  o0 = REX_VMADDFP(r2, Splat<2>(l0), o0);
  o1 = REX_VMADDFP(r2, Splat<2>(l1), o1);
  o2 = REX_VMADDFP(r2, Splat<2>(l2), o2);
  o3 = REX_VMADDFP(r2, Splat<2>(l3), o3);
  return STVX(s, base, l, simde_mm_castps_si128(o0), false) && STVX(s, base, l + 16, simde_mm_castps_si128(o1), false) &&
         STVX(s, base, l + 32, simde_mm_castps_si128(o2), false) && STVX(s, base, l + 48, simde_mm_castps_si128(o3), false);
}
// The draw's starting matrix at the stack's frame+80: the model's (m, 64 bytes) or, without one, the identity rows
// of the constants 0x82000D48 (1) and 0x82000A34 (0) with the position row of p+16. Words 92, 108 and 124 are not
// written (as the original's: they keep what the stack held).
template <class S>
[[gnu::always_inline]] inline bool StartMatrix(S& s, uint8_t* base, uint32_t frame, uint32_t m, uint32_t p) {
  if (m != 0) {
    const simde__m128i a = LVX(base, m), b = LVX(base, m + 32), c = LVX(base, m + 16), d = LVX(base, m + 48);
    return STVX(s, base, frame + 80, a, false) && STVX(s, base, frame + 96, c, false) &&
           STVX(s, base, frame + 112, b, false) && STVX(s, base, frame + 128, d, false);
  }
  const uint32_t one = L32(base, 0x82000D48u), zero = L32(base, 0x82000A34u);
  const simde__m128i pos = LVX(base, p + 16);
  return S32Stack(s, base, frame + 80, one) && S32Stack(s, base, frame + 100, one) &&
         S32Stack(s, base, frame + 84, zero) && S32Stack(s, base, frame + 88, zero) &&
         S32Stack(s, base, frame + 96, zero) && S32Stack(s, base, frame + 104, zero) &&
         S32Stack(s, base, frame + 112, zero) && STVX(s, base, frame + 128, pos, false) &&
         S32Stack(s, base, frame + 116, zero) && S32Stack(s, base, frame + 120, one);
}
}  // namespace gfx_vec

// ---------------------------------------------------------------------------------------------------------------
// sub_828BD250 (T4 Render: called before every draw group). SetWorldMatrix: the 4 rows of r4 copied to the device's
// matrix (r3), then rows 0-2 masked (and 0x831AB6F0) and row 3 masked and or-ed (0x831AB6D0) into r3 +128, then
// 828BD1D8. The copy: 12 vector loads and 8 stores, each through a byte reversal; the native moves the 16-byte rows as
// they are (and / or on the raw bytes give the same bytes in either order). Frame 96.
namespace n_gfx_828BD250 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32, d = ctx.r3.u32, m = ctx.r4.u32;
  const uint32_t mask = 0x831AB6F0u, bits = 0x831AB6D0u;
  const auto ld = [&](uint32_t a) { return simde_mm_load_si128((const simde__m128i*)::banjo::hot::Raw(base, a & ~15u)); };
  for (int i = 0; i < 4; ++i) {
    // One row at a time, load then store, as the original's (r3 may overlap r4).
    const simde__m128i row = ld(m + 16u * i);
    const uint32_t a = (d + 16u * i) & ~15u;
    if (!s.Note(a, 16)) return true;
    simde_mm_store_si128((simde__m128i*)::banjo::hot::Raw(base, a), row);
    ::banjo::hot::Card(base, a, 16);
  }
  for (int i = 0; i < 4; ++i) {
    // The mask and each row read again after the stores before it, as the original's.
    const uint32_t to = (d + 128u + 16u * i) & ~15u;
    simde__m128i v = simde_mm_and_si128(ld(d + 16u * i), ld(mask));
    if (i == 3) v = simde_mm_or_si128(ld(bits), v);
    if (!s.Note(to, 16)) return true;
    simde_mm_store_si128((simde__m128i*)::banjo::hot::Raw(base, to), v);
    ::banjo::hot::Card(base, to, 16);
  }
  if (!S32Stack(s, base, sp - 96, sp)) return true;
  ctx.r1.u64 = sp - 96;
  ctx.r5.u64 = 32, ctx.r6.u64 = 48, ctx.r7.u64 = d + 48, ctx.r8.u64 = d + 32, ctx.r9.u64 = d + 16;
  ctx.r10.u64 = bits, ctx.r11.u64 = d + 128;
  T4_GFX_CALL(sub_828BD1D8, T4_GFX_ARGS(3, 4));
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828BD250, false)
}  // namespace n_gfx_828BD250

// ---------------------------------------------------------------------------------------------------------------
// sub_828C42F0 (T4 Render: every geometry drawn). A group's geometry k by its vtable +8 (a tail call: no frame). The
// native: two loads fewer through ctx, the indirect call straight from the computed target; a logged run stops there
// as the copy's does.
namespace n_gfx_828C42F0 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t r10 = ctx.r4.u32 << 2;
  const uint32_t geo = L32(base, r10 + L32(base, ctx.r3.u32 + 4));
  const uint32_t target = L32(base, L32(base, geo) + 8);
  ctx.r10.u64 = r10, ctx.r3.u64 = geo, ctx.r11.u64 = target;
  T4_GFX_CALL_INDIRECT(0x828C42F0, 100, target, T4_GFX_ARGS(3));
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828C42F0, false)
}  // namespace n_gfx_828C42F0

// ---------------------------------------------------------------------------------------------------------------
// sub_828CC298 (A4 PROF: 44 samples, 4.4 %: the top render copy). A model's draw of one bucket with a draw context
// (r5): the starting matrix (the model's, r4, or the identity with r5's position) set, then for each group (backwards)
// and each geometry (backwards) whose shader is in the bucket (r8, or -1): a skinned group (+25) through 828C4310 (flag
// bit 0, the starting matrix set again once), any other through 828C42F0 (flag bit 1) after its bone's matrix
// (828CAF58 for the group's bone +23, composed with the model's matrix) when the bone changes. The matrix product runs
// on host vectors (the copy: 8 vector loads, 4 stores, 12 splats and 12 multiplies through ctx); everything else as
// the original, every load after a call made again. Frame 352.
namespace n_gfx_828CC298 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32, frame = sp - 352;
  const uint32_t obj = ctx.r3.u32, m = ctx.r4.u32, dc = ctx.r5.u32, idx = ctx.r6.u32, flags = ctx.r7.u32;
  const int32_t filter = int32_t(ctx.r8.u32);
  if (!Frame(s, ctx, base, sp, 352)) return true;
  if (!gfx_vec::StartMatrix(s, base, frame, m, dc)) return true;
  ctx.r3.u64 = L32(base, 0x831C2200u), ctx.r4.u64 = frame + 80;
  T4_GFX_CALL(sub_828BD250, T4_GFX_ARGS(3, 4));
  int32_t last = -2;
  const uint32_t bucket = L32(base, obj + ((idx + 16u) << 2));
  for (int32_t g = int32_t(L16(base, bucket + 4)) - 1; g >= 0; --g) {
    const uint32_t group = L32(base, L32(base, bucket) + (uint32_t(g) << 2));
    const int32_t bone = int32_t(L8(base, group + 23));
    for (int32_t k = int32_t(L16(base, group + 26)) - 1; k >= 0; --k) {
      if (filter != -1) {
        const uint32_t sh =
            L32(base, L32(base, L32(base, obj + 8) + 8) + (L16(base, L32(base, group + 16) + (uint32_t(k) << 1)) << 2));
        if (int32_t(L8(base, sh + 9)) != filter) continue;
      }
      if (L8(base, group + 25) != 0) {
        if (!(flags & 1)) continue;
        if (last != -1) {
          ctx.r3.u64 = L32(base, 0x831C2200u), ctx.r4.u64 = frame + 80;
          T4_GFX_CALL(sub_828BD250, T4_GFX_ARGS(3, 4));
          last = -1;
        }
        ctx.r3.u64 = group, ctx.r4.u64 = uint32_t(k), ctx.r5.u64 = dc;
        T4_GFX_CALL(sub_828C4310, T4_GFX_ARGS(3, 4, 5));
        continue;
      }
      if (!(flags & 2)) continue;
      if (bone != last) {
        last = bone;
        ctx.r3.u64 = dc, ctx.r4.u64 = frame + 144, ctx.r5.u64 = uint32_t(bone);
        T4_GFX_CALL(sub_828CAF58, T4_GFX_ARGS(3, 4, 5));
        if (m != 0 && !gfx_vec::Compose(ctx, s, base, m, frame + 144)) return true;
        ctx.r3.u64 = L32(base, 0x831C2200u), ctx.r4.u64 = frame + 144;
        T4_GFX_CALL(sub_828BD250, T4_GFX_ARGS(3, 4));
      }
      ctx.r3.u64 = group, ctx.r4.u64 = uint32_t(k);
      T4_GFX_CALL(sub_828C42F0, T4_GFX_ARGS(3, 4));
    }
  }
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828CC298, false)
}  // namespace n_gfx_828CC298

// ---------------------------------------------------------------------------------------------------------------
// sub_828D4268 (A4 PROF: 29 samples, 2.9 %). A model's drawable list for one bucket (r8) with a draw context (r6): the
// starting matrix (r5's, or the identity) on the stack; each non-null drawable whose index bit is set in the mask (r9,
// or no mask): a skinned one (+25) through 828C4578 (the starting matrix set once), any other through 828C4338 after
// its bone's matrix (828CAF58 + the product with r5's matrix, as 828CC298) when the bone changes. Frame 352.
namespace n_gfx_828D4268 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32, frame = sp - 352;
  const uint32_t a4 = ctx.r4.u32, m = ctx.r5.u32, dc = ctx.r6.u32, a7 = ctx.r7.u32, idx = ctx.r8.u32,
                 mask_ptr = ctx.r9.u32;
  const uint32_t list = L32(base, ctx.r3.u32 + ((idx + 12u) << 2));
  if (!Frame(s, ctx, base, sp, 352)) return true;
  if (!gfx_vec::StartMatrix(s, base, frame, m, dc)) return true;
  int32_t last = -2;
  for (uint32_t i = 0; i < L16(base, list + 4); ++i) {
    const uint32_t e = L32(base, L32(base, list) + (i << 2));
    if (e == 0) continue;
    const int32_t bone = int32_t(L8(base, e + 23));
    if (mask_ptr != 0) {
      const uint32_t word = L32(base, L32(base, mask_ptr) + (uint32_t(int32_t(i) >> 5) << 2));
      if (!(word & (1u << (i & 31u)))) continue;
    }
    if (L8(base, e + 25) != 0) {
      if (last != -1) {
        ctx.r3.u64 = L32(base, 0x831C2200u), ctx.r4.u64 = frame + 80;
        T4_GFX_CALL(sub_828BD250, T4_GFX_ARGS(3, 4));
        last = -1;
      }
      ctx.r3.u64 = e, ctx.r4.u64 = a4, ctx.r5.u64 = dc, ctx.r6.u64 = a7, ctx.r7.u64 = idx;
      T4_GFX_CALL(sub_828C4578, T4_GFX_ARGS(3, 4, 5, 6, 7));
      continue;
    }
    if (bone != last) {
      last = bone;
      ctx.r3.u64 = dc, ctx.r4.u64 = frame + 144, ctx.r5.u64 = uint32_t(bone);
      T4_GFX_CALL(sub_828CAF58, T4_GFX_ARGS(3, 4, 5));
      if (m != 0 && !gfx_vec::Compose(ctx, s, base, m, frame + 144)) return true;
      ctx.r3.u64 = L32(base, 0x831C2200u), ctx.r4.u64 = frame + 144;
      T4_GFX_CALL(sub_828BD250, T4_GFX_ARGS(3, 4));
    }
    ctx.r3.u64 = e, ctx.r4.u64 = a4, ctx.r5.u64 = a7, ctx.r6.u64 = idx;
    T4_GFX_CALL(sub_828C4338, T4_GFX_ARGS(3, 4, 5, 6));
  }
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828D4268, false)
}  // namespace n_gfx_828D4268

// ---------------------------------------------------------------------------------------------------------------
// sub_828C4310: a group's skinned geometry k drawn by its vtable +12, with r5 moved to r4 (a tail call: no frame). As
// 828C42F0; reached from 828CC298 for every skinned geometry.
namespace n_gfx_828C4310 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t r10 = L32(base, ctx.r3.u32 + 4), r11 = ctx.r4.u32 << 2;
  const uint32_t geo = L32(base, r11 + r10);
  const uint32_t target = L32(base, L32(base, geo) + 12);
  ctx.r4.u64 = ctx.r5.u64;
  ctx.r10.u64 = r10, ctx.r3.u64 = geo, ctx.r11.u64 = target;
  T4_GFX_CALL_INDIRECT(0x828C4310, 100, target, T4_GFX_ARGS(3, 4));
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828C4310, false)
}  // namespace n_gfx_828C4310

// ---------------------------------------------------------------------------------------------------------------
// sub_828E0348 / sub_828E0360: an effect variable with a value of its own bound to its sampler: the sampler table
// entry (r3 +4, entry r4: byte 0 and the stage at +2) loaded, then the tail call 828DFF50 / 828E01E0. Reached from
// 828C8DB0 / 828C8E80 for every such variable.
namespace gfx_detail_sampler {
template <class C, class S, class Tail>
[[gnu::always_inline]] inline bool Entry(PPCContext& __restrict ctx, uint8_t* base, S& s, Tail tail) {
  const uint32_t r10 = ::banjo::hand::gfx::L32(base, ctx.r3.u32 + 4);
  const uint32_t e = (ctx.r4.u32 << 3) + r10;
  ctx.r10.u64 = r10, ctx.r11.u64 = e;
  ctx.r4.u64 = ::banjo::hand::gfx::L8(base, e);
  ctx.r3.u64 = ::banjo::hand::gfx::L16(base, e + 2);
  tail();
  return true;
}
}  // namespace gfx_detail_sampler

namespace n_gfx_828E0348 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  return gfx_detail_sampler::Entry<C>(ctx, base, s, [&] {
    t_args = ArgMask({3, 4, 5, 6});
    C::sub_828DFF50(ctx, base, s);
  });
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828E0348, false)
}  // namespace n_gfx_828E0348

namespace n_gfx_828E0360 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  return gfx_detail_sampler::Entry<C>(ctx, base, s, [&] {
    t_args = ArgMask({3, 4, 5, 6});
    C::sub_828E01E0(ctx, base, s);
  });
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828E0360, false)
}  // namespace n_gfx_828E0360

// ---------------------------------------------------------------------------------------------------------------
// sub_828DFF00 / sub_828DFF28: an effect made current: its +8 compared with the current one (0x831C5DD8 /
// 0x82B0D8BC); the same: return; otherwise stored and the device's setter (82A42760 / 82A424A8) tail-called with the
// device (0x831C22A4). Called for every effect pass bound (828C8DB0 / 828C8E80), mostly with the current one.
namespace gfx_detail_effect {
template <uint32_t kCur, class S, class Tail>
[[gnu::always_inline]] inline bool Make(PPCContext& __restrict ctx, uint8_t* base, S& s, Tail tail) {
  using namespace ::banjo::hand::gfx;
  const uint32_t want = L32(base, ctx.r3.u32 + 8);
  const uint32_t cur = L32(base, kCur);
  ctx.r4.u64 = want, ctx.r10.u64 = cur;
  if (cur == want) return true;
  if (!S32(s, base, kCur, want)) return true;
  ctx.r3.u64 = L32(base, 0x831C22A4u);
  tail();
  return true;
}
}  // namespace gfx_detail_effect

namespace n_gfx_828DFF00 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  return gfx_detail_effect::Make<0x831C5DD8u>(ctx, base, s, [&] {
    t_args = ArgMask({3, 4});
    C::sub_82A42760(ctx, base, s);
  });
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828DFF00, false)
}  // namespace n_gfx_828DFF00

namespace n_gfx_828DFF28 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  return gfx_detail_effect::Make<0x82B0D8BCu>(ctx, base, s, [&] {
    t_args = ArgMask({3, 4});
    C::sub_82A424A8(ctx, base, s);
  });
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828DFF28, false)
}  // namespace n_gfx_828DFF28

// ---------------------------------------------------------------------------------------------------------------
// sub_828BEA58 / sub_828BEAA8: a vertex stream set / reset (stream r3): the stream's fetch-constant bit
// (0x8000000000000000 >> (((95 - r3) * 21846 >> 16 & 0xFFFF) + 32), as the original's subfic / mulli / rlwinm / srd),
// the current buffer stored at 0x831C2414 (r4 / 0) and the tail call 82A3B690 with the device (0x831C22A4). Called for
// every instanced geometry (828E7000), twice.
namespace gfx_detail_stream {
[[gnu::always_inline]] inline uint64_t Bit(uint32_t stream, uint32_t& shift) {
  const uint64_t prod = uint64_t(95 - int64_t(int32_t(stream))) * 21846u;  // subfic + mulli (64-bit; low word used)
  shift = ((uint32_t(prod) >> 16) & 0xFFFFu) + 32u;
  const uint32_t n = shift & 0x7Fu;
  return n & 0x40u ? 0 : 0x8000000000000000ull >> n;
}
}  // namespace gfx_detail_stream

namespace n_gfx_828BEA58 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t stream = ctx.r3.u32, buf = ctx.r4.u32, a5 = ctx.r5.u32, a6 = ctx.r6.u32;
  uint32_t shift;
  const uint64_t bit = gfx_detail_stream::Bit(stream, shift);
  ctx.r7.u64 = a6, ctx.r6.u64 = a5, ctx.r11.u64 = buf, ctx.r4.u64 = stream;
  ctx.r3.u64 = L32(base, 0x831C22A4u);
  ctx.r10.u64 = 0x831C0000u;
  ctx.r5.u64 = L32(base, buf + 28);
  if (!S32(s, base, 0x831C2414u, buf)) return true;
  ctx.r9.u64 = shift, ctx.r8.u64 = bit;
  T4_GFX_CALL(sub_82A3B690, T4_GFX_ARGS(3, 4, 5, 6, 7, 8));
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828BEA58, false)
}  // namespace n_gfx_828BEA58

namespace n_gfx_828BEAA8 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t stream = ctx.r3.u32;
  uint32_t shift;
  const uint64_t bit = gfx_detail_stream::Bit(stream, shift);
  ctx.r4.u64 = stream, ctx.r10.u64 = 0x831C0000u, ctx.r7.u64 = 0, ctx.r6.u64 = 0, ctx.r5.u64 = 0;
  ctx.r9.u64 = 0x8000000000000000ull;
  ctx.r3.u64 = L32(base, 0x831C22A4u);
  ctx.r11.u64 = 0;
  if (!S32(s, base, 0x831C2414u, 0)) return true;
  ctx.r8.u64 = bit;
  T4_GFX_CALL(sub_82A3B690, T4_GFX_ARGS(3, 4, 5, 6, 7, 8));
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828BEAA8, false)
}  // namespace n_gfx_828BEAA8

// ---------------------------------------------------------------------------------------------------------------
// sub_828E57B0 (A4 PROF: 9 samples). A skinned model's bone palette: a stack buffer of n (+62) 48-byte matrices (the
// frame grown by n * 48, back chain written as the original's stwux), each bone's matrix (index from +56) copied in by
// the guest memcpy 82A00DC0 (a call per bone), then 828BFE48 (vertex shader constants 64.., 3n registers) and the
// model's vtable +8. The native copies the 48-byte rows directly (memcpy's bytes; no call per bone) and skips the stack
// probe 82A020D4 (it only loads, one word per 4 KiB page). Frame 144 + 48n.
namespace n_gfx_828E57B0 {
template <class C, class S>
[[gnu::always_inline]] static inline bool Body(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::gfx;
  const uint32_t sp = ctx.r1.u32, obj = ctx.r3.u32, src = ctx.r4.u32 + 32u;
  const uint32_t n0 = L16(base, obj + 62);
  if (!Frame(s, ctx, base, sp, 144)) return true;
  const uint32_t nsp = (sp - 144u) + (uint32_t(-int32_t(n0 * 48u)) & 0xFFFFFFF0u);
  if (!S32Stack(s, base, nsp, L32(base, sp - 144u))) return true;
  ctx.r1.u64 = nsp;
  const uint32_t buf = nsp + 80u;
  if (int32_t(n0) > 0) {
    uint32_t i = 0;
    do {
      const uint32_t from = (uint32_t(L16(base, L32(base, obj + 56) + 2u * i)) * 48u) + src;
      const uint32_t to = buf + 48u * i;
      uint8_t row[48];
      std::memcpy(row, ::banjo::hot::Raw(base, from), 48);
      for (uint32_t k = 0; k < 48; k += 16) {
        if (!s.Note(to + k, 16)) return true;
        std::memcpy(::banjo::hot::Raw(base, to + k), row + k, 16);
      }
      ::banjo::hot::Card(base, to, 48);
      ++i;
    } while (int32_t(i) < int32_t(L16(base, obj + 62)));
  }
  const uint32_t n = L16(base, obj + 62);
  ctx.r3.u64 = 64, ctx.r4.u64 = buf, ctx.r5.u64 = n * 3u, ctx.r10.u64 = n * 2u, ctx.r11.u64 = n;
  T4_GFX_CALL(sub_828BFE48, T4_GFX_ARGS(3, 4, 5));
  const uint32_t target = L32(base, L32(base, obj) + 8);
  ctx.r3.u64 = obj, ctx.r11.u64 = target;
  T4_GFX_CALL_INDIRECT(0x828E57B0, 100, target, T4_GFX_ARGS(3));
  ctx.r1.u64 = sp;
  return true;
}
T4_GFX_ENTRY(::banjo::hand::gfx::k828E57B0, false)
}  // namespace n_gfx_828E57B0

}  // namespace banjo::hand
