// BigTheftNX-4 (C4, GFX-NATIVE20): the render-thread natives' ids, keys and verify comparison (gta4_gfx_natives.cpp),
// shared by cpu/hot/gta4_gfx_natives.h (the natives) and the .cpp.
#pragma once

#include <cstdint>

#include <rex/ppc/context.h>

#include "cpu/banjo_hot_common.h"

namespace banjo::hand::gfx {

// The GFX-NATIVE20 natives, in one list: the enum, the keys (t4_gfx_<ADDR>) and the log table come from it.
#define T4_GFX_LIST(X)                                                                  \
  X(828CC1A0, "a model's draw of one bucket")                                           \
  X(828D41A8, "a model's drawable list for one bucket")                                 \
  X(828C8588, "an effect variable's value and its device setter")                       \
  X(82A44B78, "D3DDevice_SetTexture")                                                   \
  X(828E0048, "a texture stage's sampler: texture and 12 sampler states")               \
  X(828C8DB0, "an effect pass's texture bindings")                                      \
  X(828C8E80, "an effect pass's texture bindings, second form")                         \
  X(828E7000, "a geometry's draw")                                                      \
  X(828BFC00, "the draw: declaration, streams, indices, DrawIndexedPrimitive")          \
  X(828C6620, "a shader's passes")                                                     \
  X(828BD250, "SetWorldMatrix")                                                         \
  X(828C42F0, "a group's geometry draw by its vtable")                                  \
  X(828CC298, "a model's draw of one bucket with its bone matrices")                    \
  X(828D4268, "a model's drawable list with its bone matrices")                        \
  X(828C4310, "a group's skinned geometry draw by its vtable")                          \
  X(828E0348, "an effect variable's own value bound to its sampler")                    \
  X(828E0360, "an effect variable's own value bound to its sampler, second form")       \
  X(828DFF00, "an effect made current")                                                 \
  X(828DFF28, "an effect made current, second form")                                    \
  X(828BEA58, "a vertex stream set")                                                    \
  X(828BEAA8, "a vertex stream reset")                                                  \
  X(828E57B0, "a skinned model's bone palette")

#define T4_GFX_ENUM(ADDR, WHAT) k##ADDR,
enum : uint32_t { T4_GFX_LIST(T4_GFX_ENUM) kCount };
#undef T4_GFX_ENUM

extern uint8_t g_on[kCount];
uint8_t InitOn(uint32_t id);  // gta4_gfx_natives.cpp: the key, read once (0 unread, 1 off, 2 on)
bool VerifyKey();
[[gnu::always_inline]] inline bool On(uint32_t id) {
  const uint8_t v = g_on[id];
  if (v == 2) [[likely]] return true;
  return v == 0 && InitOn(id) == 2;
}

// The argument registers (bit n: rn) of the real call a native's logged run stopped at, for the comparison.
extern thread_local uint32_t t_args;
// Compares the two logged runs (gta4_gfx_natives.cpp); fa / fb: each log entry's bytes after its run.
void Compare(uint32_t id, const PPCContext& entry, const PPCContext& a, const ::banjo::hot::WriteLog& la,
             const uint8_t* fa, const PPCContext& b, const ::banjo::hot::WriteLog& lb, const uint8_t* fb, bool took,
             bool returns_r3);
uint8_t* FinalBytes(const ::banjo::hot::WriteLog& log, int which);  // the entries' bytes now (which: 0 or 1)

}  // namespace banjo::hand::gfx
