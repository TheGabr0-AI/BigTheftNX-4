// Theft4-NX (U46, doc 24 I6; GTA V NX and UnleashedRecomp do the same): GTA IV's streaming LZX decoder in native code.
//
// sub_829B0E80(decoder r3, frame size r4, input r5, input size r6, output r7, bytes-written r9) is the XDK's persistent
// LZX decoder (a 128 KiB window kept across calls; frames up to 32 KiB) that RAGE's pgStreamer::Worker threads call for
// each frame of a resource. Its body (app/generated, EU executable): stores input +11012, input end (input + size + 4)
// +11016, output +11020; MmQueryAddressProtect(output) -> byte +12260 = (protect & 0x600) != 0; sub_829B1838(decoder);
// r3 = sub_829B1568(decoder, frame size); +11972 (frames decoded) += 1; r3 < 0: *bytes = 0, returns 1; else *bytes =
// r3, +11024 (total) += r3, returns 0. sub_829B0E38 (the decoder's init and reset, from sub_829B0910) sets +11972 to 0.
// The same fields and offsets as gta4-recomp's gta4_lzx_hooks.cpp for the US executable (the same XDK code here).
//
// The native: rex::lzx::PersistentDecoder (libmspack, glue/rexglue-sdk-main's SDK), one per decoder address.
//  - verify: the native decodes each frame into a scratch buffer, then the game's own function runs (a re-entry flag
//    lets the hand native decline inside it) and writes the output: the two are compared. The game's result is always
//    the one used. A difference, or a native failure, turns the native off for good (logged): the game decodes alone.
//  - host: after gta4_hand_lzx_verify_frames frames verified with no difference (0: from the start), a decoder whose
//    every frame the native decoded (so its state is the game's) is decoded by the native alone: the bookkeeping above
//    in the same fields (and the import call), the output written once with its store cards (the renderer sees the
//    bytes change as with the game's stores), and sub_829B1838 / sub_829B1568 not run.
// A decoder first met with frames already decoded (its stream began before the native looked: never with the key
// latched at start) stays the game's until its next reset. A reset is seen by +11972 back at 0.
#include "renut_pch.h"

#include <atomic>
#include <cstring>
#include <memory>
#include <mutex>
#include <span>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/system/lzx.h>

#include "cpu/gta4_lzx_native.h"

extern "C" void sub_829B0E80(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__MmQueryAddressProtect(PPCContext& __restrict ctx, uint8_t* base);

REXCVAR_DEFINE_INT32(gta4_hand_lzx_verify_frames, 4096, "Theft4/Enhancements",
                     "U46, gta4_hand_lzx: how many frames the native LZX decoder decodes beside the game's own and "
                     "compares before it decodes alone (0: alone from the start; -1: always both, the game's used)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace theft4::lzx {
namespace {

constexpr uint32_t kWindowSizeOffset = 0x4;
constexpr uint32_t kInputBegin = 11012, kInputEnd = 11016, kOutput = 11020, kTotal = 11024;
constexpr uint32_t kFrames = 11972, kProtect = 12260;
constexpr uint32_t kWindow = 0x20000, kMaxFrame = 0x8000, kMaxInput = 0xFFFF, kPadding = 4;

enum class State : uint8_t { kNative, kGame, kFailed };

struct Entry {
  std::mutex mutex;
  std::unique_ptr<rex::lzx::PersistentDecoder> decoder;
  State state = State::kGame;
  bool alone = false;         // the native decodes it alone: the game's own state is stale until its next reset
  uint32_t frames_after = 0;  // +11972 after this entry's last frame: another value = the game reset it
  std::vector<uint8_t> input;  // the frame's input copied first (host)
};

std::mutex g_mutex;
std::unordered_map<uint32_t, std::unique_ptr<Entry>> g_entries;
std::atomic<bool> g_off{false};             // a difference or a failure: the game decodes alone from then on
std::atomic<uint64_t> g_verified{0}, g_native{0}, g_game{0};
thread_local bool t_inside = false;          // the game's own function is running (verify's reference)

uint32_t L32(const uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, base + a, 4);
  return __builtin_bswap32(v);
}
void S32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(base + a, &v, 4);
  rex::memory::MarkStoreCardsAt(base, a, 4);
}
void S8(uint8_t* base, uint32_t a, uint8_t v) {
  base[a] = v;
  rex::memory::MarkStoreCardsAt(base, a, 1);
}
bool Range(uint32_t a, uint64_t n) { return n == 0 || (a != 0 && uint64_t(a) + n <= (uint64_t(1) << 32)); }

struct Args {
  uint32_t decoder, frame, input, input_size, output, bytes;
};

bool Valid(const uint8_t* base, const Args& a) {
  return a.frame <= kMaxFrame && a.input_size <= kMaxInput && Range(a.decoder, kProtect + 1) &&
         Range(a.input, uint64_t(a.input_size) + kPadding) && Range(a.output, a.frame) && Range(a.bytes, 4) &&
         L32(base, a.decoder + kWindowSizeOffset) == kWindow;
}

bool Promoted() {
  const int32_t n = REXCVAR_GET(gta4_hand_lzx_verify_frames);
  return n >= 0 && g_verified.load(std::memory_order_relaxed) >= uint64_t(n);
}

void TurnOff(const Args& a, const char* why, uint32_t game_status, uint32_t game_size, size_t native_size) {
  if (!g_off.exchange(true))
    REXLOG_ERROR("[gta4-lzx] the native LZX decoder is OFF from now on ({}; decoder {:08X}, game status {} size {}, "
                 "native size {}; {} frames verified before): the game decodes alone",
                 why, a.decoder, game_status, game_size, native_size, g_verified.load());
}

void Report() {
  const uint64_t n = g_native.load(std::memory_order_relaxed) + g_verified.load(std::memory_order_relaxed);
  if (n && (n & (n - 1)) == 0 && n >= 64)
    REXLOG_INFO("[gta4-lzx] {} frames verified, {} decoded natively alone, {} left to the game{}",
                g_verified.load(), g_native.load(), g_game.load(), g_off.load() ? " (native OFF)" : "");
}

Entry* EntryFor(uint32_t decoder) {
  std::lock_guard lock(g_mutex);
  auto& e = g_entries[decoder];
  if (!e)
    e = std::make_unique<Entry>();
  return e.get();
}

}  // namespace

bool Frame(PPCContext& __restrict ctx, uint8_t* base) {
  if (t_inside)
    return false;  // the game's own function, verify's reference
  const Args a{ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32, ctx.r9.u32};
  // shortcut: one entry per decoder address, never freed (RAGE keeps a few streaming decoders); a cap if that changes.
  Entry& e = *EntryFor(a.decoder);
  std::lock_guard lock(e.mutex);
  const uint32_t frames = Range(a.decoder, kProtect + 1) ? L32(base, a.decoder + kFrames) : 0xFFFFFFFFu;
  if (frames == 0) {  // a new stream or the game's reset: the game's state is its own again
    e.alone = false;
    e.state = State::kGame;
    if (!g_off.load(std::memory_order_relaxed)) {
      if (!e.decoder)
        e.decoder = rex::lzx::PersistentDecoder::Create(kWindow);
      else if (!e.decoder->Reset())
        e.decoder.reset();
      e.state = e.decoder ? State::kNative : State::kFailed;
    }
  } else if (!e.alone && e.state == State::kNative && frames != e.frames_after) {
    e.state = State::kGame;  // the game decoded a frame the native did not see: its state is not the game's
  }
  if (!e.alone && (g_off.load(std::memory_order_relaxed) || e.state != State::kNative || !Valid(base, a))) {
    if (e.state == State::kNative && !Valid(base, a))
      e.state = State::kGame;  // the game decodes this frame: the native's state falls behind
    g_game.fetch_add(1, std::memory_order_relaxed);
    return false;
  }
  if (e.alone && (e.state != State::kNative || !Valid(base, a))) {
    // The native owns this stream (the game's state is stale): a frame it cannot take is a failed frame, as the
    // game's decoder answers a bad frame (status 1, nothing written).
    e.state = State::kFailed;
    if (Range(a.bytes, 4))
      S32(base, a.bytes, 0);
    ctx.r3.u64 = 1;
    return true;
  }
  e.input.resize(size_t(a.input_size) + kPadding);
  std::memcpy(e.input.data(), base + a.input, e.input.size());

  if (!e.alone && !Promoted()) {
    // verify: the native into scratch, then the game's own function (its output is the one kept), then compare.
    static thread_local std::vector<uint8_t> scratch;
    scratch.resize(a.frame);
    const rex::lzx::DecodeFrameResult r = e.decoder->DecodeFrame(e.input, std::span<uint8_t>(scratch.data(), a.frame));
    t_inside = true;
    sub_829B0E80(ctx, base);
    t_inside = false;
    e.frames_after = L32(base, a.decoder + kFrames);
    const uint32_t status = ctx.r3.u32, size = L32(base, a.bytes);
    const bool same = r && status == 0 && size == r.bytes_written &&
                      std::memcmp(base + a.output, scratch.data(), size) == 0;
    if (!same) {
      e.state = State::kFailed;
      TurnOff(a, !r ? "native decode failed" : status ? "the game's decode failed" : "output differs", status, size,
              r.bytes_written);
    } else {
      g_verified.fetch_add(1, std::memory_order_relaxed);
      Report();
    }
    return true;
  }

  // host: the game's bookkeeping, the native's output. From here the stream is the native's until the game resets it.
  e.alone = true;
  S32(base, a.decoder + kInputBegin, a.input);
  S32(base, a.decoder + kInputEnd, a.input + a.input_size + kPadding);
  S32(base, a.decoder + kOutput, a.output);
  const uint64_t r3 = ctx.r3.u64;
  ctx.r3.u64 = a.output;
  __imp__MmQueryAddressProtect(ctx, base);
  S8(base, a.decoder + kProtect, (ctx.r3.u32 & 0x600u) != 0 ? 1 : 0);
  ctx.r3.u64 = r3;
  const rex::lzx::DecodeFrameResult r =
      e.decoder->DecodeFrame(e.input, std::span<uint8_t>(base + a.output, a.frame));
  if (a.frame)
    rex::memory::MarkStoreCardsAt(base, a.output, a.frame);
  S32(base, a.decoder + kFrames, frames + 1);
  e.frames_after = frames + 1;
  if (!r) {
    // The game's stream state was given up when the native took it alone: a failure is the game's failure status.
    e.state = State::kFailed;
    TurnOff(a, "native decode failed (alone)", 1, 0, r.bytes_written);
    S32(base, a.bytes, 0);
    ctx.r3.u64 = 1;
    return true;
  }
  S32(base, a.bytes, uint32_t(r.bytes_written));
  S32(base, a.decoder + kTotal, L32(base, a.decoder + kTotal) + uint32_t(r.bytes_written));
  ctx.r3.u64 = 0;
  g_native.fetch_add(1, std::memory_order_relaxed);
  Report();
  return true;
}

}  // namespace theft4::lzx
