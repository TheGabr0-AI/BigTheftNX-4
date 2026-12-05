// Theft4-NX (U47, GJ1): theft4::gjk::SupportScan against the loop of sub_8290CEA8 written vertex by vertex (the
// generated statements' arithmetic with the ARM rex_dp_ps_ order and the fused REX_VMADDFP), on random polyhedra,
// random v0/v6 masks of the forms the loop can have, ties and NaN-free extremes. PASS = the same best, the same s,
// the same stored vector for every case. Built on the PC with SIMDe's NEON (REX_VMX_FUSED_MADD set, as the Switch).
#define REX_VMX_FUSED_MADD 1
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

#include "cpu/hot/gta4_gjk_native.h"

namespace theft4::gjk {
bool On() { return true; }
}  // namespace theft4::gjk

using namespace theft4::gjk;

// The loop, one vertex a step, as the generated copy computes it.
struct Ref {
  int best = -1;
  uint32_t best_bits[4];
  float stored[4];
  bool stored_set = false;
};
static Ref Loop(const std::vector<uint8_t>& mem, uint32_t n, const float sc[4], const float of[4], const float dir[4],
                const uint32_t v0[4], const uint32_t v6[4], const uint32_t v3[4]) {
  Ref r;
  for (int l = 0; l < 4; ++l) r.best_bits[l] = v3[l];
  for (uint32_t i = 0; i < n; ++i) {
    const uint8_t* p = mem.data() + 6 * i;
    float v[4];
    v[3] = std::fmaf(float(Be16(p)), sc[3], of[3]);
    v[2] = std::fmaf(float(Be16(p + 2)), sc[2], of[2]);
    v[1] = std::fmaf(float(Be16(p + 4)), sc[1], of[1]);
    v[0] = std::fmaf(float(Be16(p + 6)), sc[0], of[0]);
    // rex_dp_ps_(dir, v, 0xEF): products, lane 0 masked, (p0 + p1) + (p2 + p3)
    volatile float p0 = 0.0f, p1 = dir[1] * v[1], p2 = dir[2] * v[2], p3 = dir[3] * v[3];
    volatile float a = p0 + p1, b = p2 + p3;
    const float s = a + b;
    const uint32_t sb = Bits(s);
    if (Greater(sb, r.best_bits, v0, v6)) {
      for (int l = 0; l < 4; ++l) r.best_bits[l] = sb;
      r.best = int(i);
      std::memcpy(r.stored, v, 16);
      r.stored_set = true;
    }
  }
  return r;
}

int main() {
  std::mt19937 rng(4711);
  std::uniform_int_distribution<int> q(-32768, 32767), small(-3, 3), nd(1, 300);
  std::uniform_real_distribution<float> uf(-2.0f, 2.0f);
  int failures = 0, cases = 0, wins_native = 0;
  for (int c = 0; c < 200000; ++c) {
    const uint32_t n = uint32_t(nd(rng));
    std::vector<uint8_t> mem(6 * n + 16, 0);
    const bool ties = (c % 3) == 0;
    for (uint32_t i = 0; i < 3 * n + 1; ++i) {
      const int v = ties ? small(rng) : q(rng);
      mem[2 * i] = uint8_t(uint16_t(v) >> 8);
      mem[2 * i + 1] = uint8_t(v);
    }
    float sc[4], of[4], dir[4];
    for (int l = 0; l < 4; ++l) {
      sc[l] = (c % 5 == 0) ? 1.0f : uf(rng) * 0.01f;
      of[l] = (c % 7 == 0) ? 0.0f : uf(rng) * 10.0f;
      dir[l] = (c % 11 == 0) ? std::round(uf(rng)) : uf(rng);
    }
    // v0/v6 of the loop's forms: all-ones lanes x y z with w forced (the GJK's), all-ones everywhere, abs masks.
    uint32_t v0[4], v6[4], v3[4];
    const int form = c % 4;
    for (int l = 0; l < 4; ++l) {
      v0[l] = form == 0 ? (l == 0 ? 0u : ~0u) : form == 1 ? ~0u : form == 2 ? 0x7FFFFFFFu : (l == 0 ? 0u : ~0u);
      v6[l] = form == 0 ? (l == 0 ? Bits(1.0f) : 0u) : form == 3 ? (l == 0 ? Bits(1.0f) : 0u) : 0u;
      v3[l] = Bits(form == 3 ? uf(rng) * 100.0f : -3.4028235e38f);
    }
    if (form == 3) v3[1] = v3[2] = v3[3] = v3[0];
    const Ref ref = Loop(mem, n, sc, of, dir, v0, v6, v3);
    // The native for the first n - 1 vertices (rounded down to 4), then the loop for the rest.
    Ref got;
    for (int l = 0; l < 4; ++l) got.best_bits[l] = v3[l];
    const Scan s = SupportScan(mem.data(), n > 0 ? n - 1 : 0, sc, of, dir, v0, v6, v3);
    if (s.best >= 0) {
      for (int l = 0; l < 4; ++l) got.best_bits[l] = s.dot_bits;
      got.best = s.best;
      std::memcpy(got.stored, s.vertex, 16);
      got.stored_set = true;
      ++wins_native;
    }
    {
      // the rest through the loop's own statements
      std::vector<uint8_t> tail(mem.begin() + 6 * s.done, mem.end());
      Ref t = Loop(tail, n - s.done, sc, of, dir, v0, v6, got.best_bits);
      if (t.best >= 0) {
        got.best = int(s.done) + t.best;
        for (int l = 0; l < 4; ++l) got.best_bits[l] = t.best_bits[l];
        std::memcpy(got.stored, t.stored, 16);
        got.stored_set = true;
      }
    }
    ++cases;
    bool ok = got.best == ref.best && std::memcmp(got.best_bits, ref.best_bits, 16) == 0 &&
              got.stored_set == ref.stored_set && (!ref.stored_set || std::memcmp(got.stored, ref.stored, 16) == 0);
    if (!ok && failures++ < 10)
      std::printf("case %d (n %u form %d): best %d / %d, s %08X / %08X\n", c, n, form, got.best, ref.best,
                  got.best_bits[0], ref.best_bits[0]);
  }
  std::printf("gjk_support_test: %d cases, %d with a native best, %d differences: %s\n", cases, wins_native, failures,
              failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}

