// Theft4-NX (U46, doc 24 I6; GTA V NX and UnleashedRecomp do the same): GTA IV's streaming LZX decoder in native code.
//
// sub_82A21BF0(decoder r3, frame size r4, input r5, input size r6, output r7, bytes-written r9) is the XDK's persistent
// LZX decoder (a 128 KiB window kept across calls; frames up to 32 KiB) that RAGE's pgStreamer::Worker threads call for
// each frame of a resource. Its body (app/generated, EU executable): stores input +11012, input end (input + size + 4)
// +11016, output +11020; MmQueryAddressProtect(output) -> byte +12260 = (protect & 0x600) != 0; sub_82A225A8(decoder);
// r3 = sub_82A222D8(decoder, frame size); +11972 (frames decoded) += 1; r3 < 0: *bytes = 0, returns 1; else *bytes =
// r3, +11024 (total) += r3, returns 0. sub_82A21BA8 (the decoder's init and reset, from sub_82A21680) sets +11972 to 0.
// The same fields and offsets as gta4-recomp's gta4_lzx_hooks.cpp for the US executable (the same XDK code here).
//
// The native: rex::lzx::PersistentDecoder (libmspack, glue/rexglue-sdk-main's SDK), one per decoder address.
//  - verify: the native decodes each frame into a scratch buffer, then the game's own function runs (a re-entry flag
//    lets the hand native decline inside it) and writes the output: the two are compared. The game's result is always
//    the one used. A difference, or a native failure, turns the native off for good (logged): the game decodes alone.
//  - host: after gta4_hand_lzx_verify_frames frames verified with no difference (0: from the start), a decoder whose
//    every frame the native decoded (so its state is the game's) is decoded by the native alone: the bookkeeping above
//    in the same fields (and the import call), the output written once with its store cards (the renderer sees the
//    bytes change as with the game's stores), and sub_82A225A8 / sub_82A222D8 not run.
// A decoder first met with frames already decoded (its stream began before the native looked: never with the key
// latched at start) stays the game's until its next reset. A reset is seen by +11972 back at 0.
//
// A3 LZ2 (2026-12-13, docs/A3_PERF_PLAN.md section 8): a frame the native cannot decode alone froze the game. Beta 2 on
// the console (out/console-runs/user-reports/logs/logs, 2026-12-10 19:26:30, reading manhat05.img): "native decode
// failed (alone)" after 4096 verified frames, then no game frame, and the streamer's thread spinning on ~1.5 million
// zero-byte reads a second. Why: the decoder's only caller, the XDK's XMemDecompressStream (sub_82A21700), ignores its
// status: it takes the frame as consumed with 0 bytes out and returns success, and RAGE's loader asks for the rest
// forever. The game's own decoder was not there to take over: alone, its state is stale. Now (gta4_hand_lzx_recover)
// each alone stream keeps its frames' input since its reset (host memory, capped), and on a failure the game's decoder
// is reset (sub_82A21BA8, as XMemResetDecompressionContext's sub_82A21680 does) and given those frames again into guest
// scratch memory, then decodes the failed frame itself: its output is the one used, and the stream stays the game's.
// The native is then off for the session (as before: the game decodes alone). The first failed stream is written to
// logs/gta4_lzx_fail.bin (game data: the SD only, never the repository) for the PC test of the cause.
// The cause, found with that PC test (tools/ultimate/test_lzx_streams.py) and fixed in the SDK as LZ3: libmspack read an
// odd-length UNCOMPRESSED block with the CAB pad byte after it, which the XDK's chunks do not have; 6 of the game's
// 31,606 streams (5 in Alderney's nj_01 / nj_02.img) failed. LZ2 stays as the net for any other difference.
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

extern "C" void sub_82A21BF0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__MmQueryAddressProtect(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_82A21BA8(PPCContext& __restrict ctx, uint8_t* base);  // the decoder's LZX reset

#include <cstdio>

#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

REXCVAR_DEFINE_BOOL(gta4_hand_lzx_recover, true, "Theft4/Enhancements",
                    "A3 LZ2, gta4_hand_lzx: a frame the native LZX decoder cannot decode alone is given back to the "
                    "game's decoder (reset and brought up to date with the stream's earlier frames) instead of failing, "
                    "which froze the game. false: as before (the frame fails)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_INT32(gta4_hand_lzx_verify_frames, 4096, "Theft4/Enhancements",
                     "U46, gta4_hand_lzx: how many frames the native LZX decoder decodes beside the game's own and "
                     "compares before it decodes alone (0: alone from the start; -1: always both, the game's used)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(gta4_hand_lzx_test_fail, 0, "Theft4/Enhancements",
                     "A3 LZ2 test: the native's Nth frame decoded alone is treated as failed (its output discarded), "
                     "to see on the console that the game's decoder takes it over without a freeze. 0: off")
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
  // A3 LZ2: the alone stream's frames since its reset, each [frame u32][input size u32][input + 4 bytes] (host order).
  std::vector<uint8_t> history;
  uint32_t history_frames = 0;
  bool history_ok = true;  // false past kHistoryCap: that stream could not be given back
};
constexpr size_t kHistoryCap = size_t(16) << 20;  // the largest stream kept for a give-back (bytes of input)

std::mutex g_mutex;
std::unordered_map<uint32_t, std::unique_ptr<Entry>> g_entries;
std::atomic<bool> g_off{false};             // a difference or a failure: the game decodes alone from then on
std::atomic<uint64_t> g_verified{0}, g_native{0}, g_game{0};
std::atomic<uint32_t> g_recovered{0}, g_unrecovered{0}, g_over_cap{0};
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
    REXLOG_INFO("[gta4-lzx] {} frames verified, {} decoded natively alone, {} left to the game{}; LZ2: {} given back, "
                "{} not, {} streams past the history cap",
                g_verified.load(), g_native.load(), g_game.load(), g_off.load() ? " (native OFF)" : "",
                g_recovered.load(), g_unrecovered.load(), g_over_cap.load());
}

void ClearHistory(Entry& e) {
  e.history.clear();
  if (e.history.capacity() > (size_t(4) << 20))
    e.history.shrink_to_fit();  // a big stream's buffer is not kept for the small ones
  e.history_frames = 0;
  e.history_ok = true;
}

void Record(Entry& e, const Args& a) {
  if (!e.history_ok)
    return;
  const size_t add = 8 + e.input.size();
  if (e.history.size() + add > kHistoryCap) {
    g_over_cap.fetch_add(1, std::memory_order_relaxed);
    ClearHistory(e);
    e.history_ok = false;
    return;
  }
  const size_t at = e.history.size();
  e.history.resize(at + add);
  std::memcpy(e.history.data() + at, &a.frame, 4);
  std::memcpy(e.history.data() + at + 4, &a.input_size, 4);
  std::memcpy(e.history.data() + at + 8, e.input.data(), e.input.size());
  ++e.history_frames;
}

// The first failed stream, for the PC test: "T4LZXF01", frames, then each recorded frame and the failed one as in the
// history, then the game's output of the failed frame (its size u32 and bytes).
void Dump(const Entry& e, const Args& a, const uint8_t* base, uint32_t game_size) {
  static std::atomic<bool> dumped{false};
  if (dumped.exchange(true))
    return;
  std::FILE* f = std::fopen("logs/gta4_lzx_fail.bin", "wb");
  if (!f)
    return;
  const uint32_t n = e.history_frames + 1;
  std::fwrite("T4LZXF01", 1, 8, f);
  std::fwrite(&n, 4, 1, f);
  std::fwrite(e.history.data(), 1, e.history.size(), f);
  const uint32_t in_size = uint32_t(e.input.size() - kPadding);  // e.input holds the input and its 4 padding bytes
  std::fwrite(&a.frame, 4, 1, f);
  std::fwrite(&in_size, 4, 1, f);
  std::fwrite(e.input.data(), 1, e.input.size(), f);
  std::fwrite(&game_size, 4, 1, f);
  std::fwrite(base + a.output, 1, std::min(game_size, a.frame), f);
  std::fclose(f);
}

// The game's decoder reset and given the stream's recorded frames again (outputs into guest scratch), so its state is
// the one it would have had decoding them itself. False (nothing the caller can use) if any of them fails.
bool CatchUp(PPCContext& __restrict ctx, uint8_t* base, const Entry& e, uint32_t decoder) {
  static std::mutex scratch_mutex;
  static uint32_t scratch = 0;  // input (kMaxInput + kPadding), output (kMaxFrame), bytes written (4)
  constexpr uint32_t kIn = 0, kOut = 0x10010, kBytes = kOut + kMaxFrame, kSize = kBytes + 16;
  std::lock_guard lock(scratch_mutex);
  if (!scratch)
    scratch = rex::system::kernel_state()->memory()->SystemHeapAlloc(kSize, 0x1000);
  if (!scratch)
    return false;
  ctx.r3.u64 = decoder;
  __imp__sub_82A21BA8(ctx, base);
  for (size_t at = 0; at < e.history.size();) {
    uint32_t frame, size;
    std::memcpy(&frame, e.history.data() + at, 4);
    std::memcpy(&size, e.history.data() + at + 4, 4);
    std::memcpy(base + scratch + kIn, e.history.data() + at + 8, size_t(size) + kPadding);
    at += 8 + size_t(size) + kPadding;
    S32(base, scratch + kBytes, 0);
    ctx.r3.u64 = decoder, ctx.r4.u64 = frame, ctx.r5.u64 = scratch + kIn, ctx.r6.u64 = size;
    ctx.r7.u64 = scratch + kOut, ctx.r9.u64 = scratch + kBytes;
    t_inside = true;
    sub_82A21BF0(ctx, base);
    t_inside = false;
    if (ctx.r3.u32 != 0 || L32(base, scratch + kBytes) != frame)
      return false;
  }
  return true;
}

// LZ2: the failed frame given to the game's decoder (true: answered, the game's result in r3 and *bytes).
// frames: +11972 at the call (the frames the game counts since the reset): the history must hold exactly those.
bool GiveBack(PPCContext& __restrict ctx, uint8_t* base, Entry& e, const Args& a, uint32_t frames, const char* why) {
  if (!REXCVAR_GET(gta4_hand_lzx_recover) || !e.history_ok || e.history_frames != frames) {
    g_unrecovered.fetch_add(1, std::memory_order_relaxed);
    REXLOG_ERROR("[gta4-lzx] LZ2: a frame of decoder {:08X} could not be given back to the game ({}; {}): it fails, "
                 "and the streamer may wait for it", a.decoder, why,
                 !REXCVAR_GET(gta4_hand_lzx_recover) ? "gta4_hand_lzx_recover off"
                 : !e.history_ok                     ? "the stream is past the history cap"
                                                     : "the history does not hold every frame since the reset");
    return false;
  }
  const PPCContext saved = ctx;
  const bool caught = CatchUp(ctx, base, e, a.decoder);
  ctx = saved;
  if (!caught) {
    g_unrecovered.fetch_add(1, std::memory_order_relaxed);
    REXLOG_ERROR("[gta4-lzx] LZ2: the game's decoder failed on the {} earlier frames of decoder {:08X} ({}): the frame "
                 "fails", e.history_frames, a.decoder, why);
    return false;
  }
  t_inside = true;
  sub_82A21BF0(ctx, base);  // the failed frame, by the game's decoder (state now its own)
  t_inside = false;
  const uint32_t status = ctx.r3.u32, size = Range(a.bytes, 4) ? L32(base, a.bytes) : 0;
  if (Range(a.output, a.frame))
    Dump(e, a, base, size);
  g_recovered.fetch_add(1, std::memory_order_relaxed);
  REXLOG_WARN("[gta4-lzx] LZ2: frame {} of decoder {:08X} given back to the game's decoder ({}; frame {} bytes, input "
              "{}, first bytes {:02X} {:02X} {:02X} {:02X}): game status {} size {}. {} earlier frames decoded again; "
              "{} given back this session",
              e.history_frames, a.decoder, why, a.frame, a.input_size, e.input[0], e.input[1], e.input[2], e.input[3],
              status, size, e.history_frames, g_recovered.load());
  e.alone = false;
  e.state = State::kGame;  // the rest of this stream is the game's (its state is current)
  e.frames_after = L32(base, a.decoder + kFrames);
  ClearHistory(e);
  return true;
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
    ClearHistory(e);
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
    // The native owns this stream (the game's state is stale): LZ2 gives the frame back to the game's decoder; if it
    // cannot, a failed frame, as the game's decoder answers a bad frame (status 1, nothing written).
    if (a.input_size <= kMaxInput && Range(a.input, uint64_t(a.input_size) + kPadding))
      e.input.assign(base + a.input, base + a.input + a.input_size + kPadding);
    else
      e.input.assign(kPadding, 0);  // no readable input: the log and the dump show zeros
    if (e.state == State::kNative && GiveBack(ctx, base, e, a, frames, "a frame the native cannot take"))
      return true;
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
    sub_82A21BF0(ctx, base);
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
      Record(e, a);  // LZ2: the history runs from the reset, verified frames included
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
  rex::lzx::DecodeFrameResult r = e.decoder->DecodeFrame(e.input, std::span<uint8_t>(base + a.output, a.frame));
  if (const int32_t n = REXCVAR_GET(gta4_hand_lzx_test_fail); n > 0 && r && g_native.load() + 1 == uint64_t(n))
    r.status = rex::lzx::DecodeStatus::kDataError, r.bytes_written = 0;  // the LZ2 test: as a native failure
  if (a.frame)
    rex::memory::MarkStoreCardsAt(base, a.output, a.frame);
  S32(base, a.decoder + kFrames, frames + 1);
  e.frames_after = frames + 1;
  if (!r) {
    // The game's stream state was given up when the native took it alone: LZ2 gives the frame back to the game (its
    // state rebuilt from the recorded frames); without it, a failure is the game's failure status, as before.
    TurnOff(a, "native decode failed (alone)", 1, 0, r.bytes_written);
    S32(base, a.decoder + kFrames, frames);  // the frame was not decoded
    if (GiveBack(ctx, base, e, a, frames, "native decode failed"))
      return true;
    S32(base, a.decoder + kFrames, frames + 1);  // as before LZ2
    e.state = State::kFailed;
    S32(base, a.bytes, 0);
    ctx.r3.u64 = 1;
    return true;
  }
  Record(e, a);  // LZ2: decoded, so a give-back later in the stream replays it
  S32(base, a.bytes, uint32_t(r.bytes_written));
  S32(base, a.decoder + kTotal, L32(base, a.decoder + kTotal) + uint32_t(r.bytes_written));
  ctx.r3.u64 = 0;
  g_native.fetch_add(1, std::memory_order_relaxed);
  Report();
  return true;
}

}  // namespace theft4::lzx
