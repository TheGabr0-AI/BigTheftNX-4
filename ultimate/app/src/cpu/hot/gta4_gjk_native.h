// Theft4-NX (U47, docs/switch-port/25, GJ1): the support loop of RAGE's GJK collision (sub_8296C540, inlined in the
// GJK sub_829BF170: the task workers' hottest function, 16 % of their samples in U41) four vertices a step.
//
// The loop (loc_8296C610 in the generated copy): for each of n vertices quantized to three big-endian int16 (6 bytes
// each), v = q * scale + offset (REX_VMADDFP), s = dot(dir, v) as rex_dp_ps_ (mask 0xEF: the products z, y, x, the
// sums (0 + z) + (y + x)), then the comparison of ((s & v0) | v6) with (v3 & v0) lane by lane, every lane greater: a
// new best (v3 = s in every lane, r25 = its index, the dequantized vertex stored at r3). One vertex a step, each with
// two 16-byte loads, an unpack, a conversion and a horizontal sum.
//
// Here four vertices a step: vld3 (x, y and z of four vertices), the same operations lane by lane (each vertex's x, y
// and z get the very same arithmetic, so each s is the same float), and the comparison for the four at once against
// the best so far, in vectors. A step where none is greater costs nothing more; one where some is goes through its
// four in order with the same comparison, so the best is the first of equals, as in the loop. The last vertices (n - 1
// mod 4, and always the last one) are left to the loop itself, which then ends with every register as it would.
// Exact: the same floats, the same choice, the same store (the winner's vector, its w lane from the next vertex's x as
// the loop's 16-byte load makes it). Key t4_gjk_native (live; off: the loop alone).
#pragma once

#include <cstdint>
#include <cstring>

#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#else
#define SIMDE_ENABLE_NATIVE_ALIASES
#include <simde/arm/neon.h>
// PC only: a hot shard that included simde earlier without the aliases (gta4_audio_nx_kernels.h) skips them above.
#ifndef vld1q_f32
#define float32x4_t simde_float32x4_t
#define int16x4_t simde_int16x4_t
#define uint16x4x3_t simde_uint16x4x3_t
#define uint32x4_t simde_uint32x4_t
#define vaddq_f32 simde_vaddq_f32
#define vandq_u32 simde_vandq_u32
#define vcgtq_f32 simde_vcgtq_f32
#define vcvtq_f32_s32 simde_vcvtq_f32_s32
#define vdupq_n_f32 simde_vdupq_n_f32
#define vdupq_n_u32 simde_vdupq_n_u32
#define vfmaq_f32 simde_vfmaq_f32
#define vld1q_f32 simde_vld1q_f32
#define vld3_u16 simde_vld3_u16
#define vmaxvq_u32 simde_vmaxvq_u32
#define vmovl_s16 simde_vmovl_s16
#define vmulq_f32 simde_vmulq_f32
#define vorrq_u32 simde_vorrq_u32
#define vreinterpret_s16_u8 simde_vreinterpret_s16_u8
#define vreinterpret_u8_u16 simde_vreinterpret_u8_u16
#define vreinterpretq_f32_u32 simde_vreinterpretq_f32_u32
#define vreinterpretq_u32_f32 simde_vreinterpretq_u32_f32
#define vrev16_u8 simde_vrev16_u8
#define vst1q_f32 simde_vst1q_f32
#define vst1q_u32 simde_vst1q_u32
#endif
#endif

namespace theft4::gjk {

bool On();  // t4_gjk_native (gta4_gjk_native.cpp)

struct Scan {
  uint32_t done;       // vertices looked at (a multiple of 4)
  int32_t best;        // the new best's index, -1 if none of them beat v3
  uint32_t dot_bits;   // its s
  float vertex[4];     // its dequantized vector, host lane order (lane 3 = x ... lane 0 = the next vertex's x)
};

// REX_VMADDFP: one rounding with REX_VMX_FUSED_MADD (app/CMakeLists.txt sets it), else a multiply and an add.
[[gnu::always_inline]] inline float Madd(float a, float b, float c) {
#if defined(REX_VMX_FUSED_MADD)
  return __builtin_fmaf(a, b, c);
#else
  volatile float p = a * b;  // two roundings, as simde_mm_add_ps(simde_mm_mul_ps(a, b), c)
  return p + c;
#endif
}
[[gnu::always_inline]] inline float32x4_t MaddV(float32x4_t a, float32x4_t b, float32x4_t c) {
#if defined(REX_VMX_FUSED_MADD) && (defined(__aarch64__) || defined(_M_ARM64))
  return vfmaq_f32(c, a, b);
#elif defined(REX_VMX_FUSED_MADD)
  float x[4], y[4], z[4];  // the PC test: exact fused lanes
  vst1q_f32(x, a), vst1q_f32(y, b), vst1q_f32(z, c);
  for (int i = 0; i < 4; ++i) x[i] = __builtin_fmaf(x[i], y[i], z[i]);
  return vld1q_f32(x);
#else
  return vaddq_f32(vmulq_f32(a, b), c);
#endif
}
[[gnu::always_inline]] inline int16_t Be16(const uint8_t* p) { return int16_t(uint16_t(p[0] << 8 | p[1])); }
[[gnu::always_inline]] inline uint32_t Bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
[[gnu::always_inline]] inline float Float(uint32_t u) {
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}

// The loop's test for one s against the best's lanes 'best' (v3), with v0 and v6 as the loop has them.
[[gnu::always_inline]] inline bool Greater(uint32_t s, const uint32_t best[4], const uint32_t v0[4], const uint32_t v6[4]) {
  bool all = true;
  for (int l = 0; l < 4; ++l)
    all &= Float((s & v0[l]) | v6[l]) > Float(best[l] & v0[l]);
  return all;
}

// s of one vertex at p (6 bytes, big-endian x y z), with the loop's arithmetic; 'v' gets x y z in lanes 3 2 1.
[[gnu::always_inline]] inline uint32_t DotOne(const uint8_t* p, const float sc[4], const float of[4], const float dir[4],
                                              float v[4]) {
  v[3] = Madd(float(Be16(p)), sc[3], of[3]);
  v[2] = Madd(float(Be16(p + 2)), sc[2], of[2]);
  v[1] = Madd(float(Be16(p + 4)), sc[1], of[1]);
  const float px = dir[3] * v[3], py = dir[2] * v[2], pz = dir[1] * v[1];
  return Bits((0.0f + pz) + (py + px));
}

// 'verts': the guest bytes of vertex 0; 'm': how many may be looked at (the loop keeps the last vertex for itself).
// sc/of/dir/v0/v6/v3: the loop's v11, v12, v22, v0, v6, v3 in host lane order.
inline Scan SupportScan(const uint8_t* verts, uint32_t m, const float sc[4], const float of[4], const float dir[4],
                        const uint32_t v0[4], const uint32_t v6[4], const uint32_t v3[4]) {
  Scan out{0, -1, 0, {0, 0, 0, 0}};
  const uint32_t blocks = m / 4;
  if (!blocks)
    return out;
  uint32_t best[4] = {v3[0], v3[1], v3[2], v3[3]};
  const float32x4_t sx = vdupq_n_f32(sc[3]), sy = vdupq_n_f32(sc[2]), sz = vdupq_n_f32(sc[1]);
  const float32x4_t ox = vdupq_n_f32(of[3]), oy = vdupq_n_f32(of[2]), oz = vdupq_n_f32(of[1]);
  const float32x4_t dx = vdupq_n_f32(dir[3]), dy = vdupq_n_f32(dir[2]), dz = vdupq_n_f32(dir[1]);
  const float32x4_t zero = vdupq_n_f32(0.0f);
  uint32x4_t a_and[4], a_or[4];
  for (int l = 0; l < 4; ++l) {
    a_and[l] = vdupq_n_u32(v0[l]);
    a_or[l] = vdupq_n_u32(v6[l]);
  }
  for (uint32_t b = 0; b < blocks; ++b) {
    const uint8_t* p = verts + 24u * b;
    uint16x4x3_t raw = vld3_u16(reinterpret_cast<const uint16_t*>(p));
    const int16x4_t qx = vreinterpret_s16_u8(vrev16_u8(vreinterpret_u8_u16(raw.val[0])));
    const int16x4_t qy = vreinterpret_s16_u8(vrev16_u8(vreinterpret_u8_u16(raw.val[1])));
    const int16x4_t qz = vreinterpret_s16_u8(vrev16_u8(vreinterpret_u8_u16(raw.val[2])));
    const float32x4_t x = MaddV(vcvtq_f32_s32(vmovl_s16(qx)), sx, ox);
    const float32x4_t y = MaddV(vcvtq_f32_s32(vmovl_s16(qy)), sy, oy);
    const float32x4_t z = MaddV(vcvtq_f32_s32(vmovl_s16(qz)), sz, oz);
    const float32x4_t s = vaddq_f32(vaddq_f32(zero, vmulq_f32(dz, z)), vaddq_f32(vmulq_f32(dy, y), vmulq_f32(dx, x)));
    const uint32x4_t sb = vreinterpretq_u32_f32(s);
    uint32x4_t all = vdupq_n_u32(~0u);
    for (int l = 0; l < 4; ++l) {
      const float32x4_t lhs = vreinterpretq_f32_u32(vorrq_u32(vandq_u32(sb, a_and[l]), a_or[l]));
      const float32x4_t rhs = vdupq_n_f32(Float(best[l] & v0[l]));
      all = vandq_u32(all, vcgtq_f32(lhs, rhs));
    }
    if (vmaxvq_u32(all) == 0)
      continue;
    uint32_t lanes[4];
    vst1q_u32(lanes, sb);
    for (uint32_t k = 0; k < 4; ++k) {
      if (Greater(lanes[k], best, v0, v6)) {
        for (int l = 0; l < 4; ++l)
          best[l] = lanes[k];
        out.best = int32_t(4u * b + k);
        out.dot_bits = lanes[k];
      }
    }
  }
  out.done = 4u * blocks;
  if (out.best >= 0) {
    const uint8_t* p = verts + 6u * uint32_t(out.best);
    float v[4];
    (void)DotOne(p, sc, of, dir, v);
    v[0] = Madd(float(Be16(p + 6)), sc[0], of[0]);  // the 16-byte load's fourth halfword: the next vertex's x
    std::memcpy(out.vertex, v, 16);
  }
  return out;
}

}  // namespace theft4::gjk
