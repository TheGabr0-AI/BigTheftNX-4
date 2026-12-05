// Theft4-NX (U46): GTA IV's streaming LZX decoder sub_829B0E80 in native code (gta4_lzx_native.cpp; key gta4_hand_lzx,
// hand.txt id=gta4_lzx). Frame() returns false to let the game's own statements run (the native off, a stream it does
// not own, or verify's reference inside it), true when it answered the call itself.
#pragma once

#include <cstdint>

#include <rex/ppc/context.h>

namespace theft4::lzx {
bool Frame(PPCContext& __restrict ctx, uint8_t* base);
}  // namespace theft4::lzx
