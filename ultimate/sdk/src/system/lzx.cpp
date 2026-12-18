/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2013 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#include <algorithm>
#include <climits>

#include <bit>
#include <limits>
#include <new>
#include <utility>
#include <span>
#include <cstring>
#include <vector>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/math.h>
#include <rex/memory.h>
#include <rex/system/kernel_exact_rules.h>
#include <rex/system/lzx.h>
#include <rex/system/util/xex2_info.h>
#include <rex/types.h>

#include <lzx.h>

#include <atomic>
#include <chrono>

// Theft4 C7T PT2 (pop-in): the time the streaming spends in LZX decompression, every lzxd_decompress call of this file
// timed (two clock reads a call of up to 32 KiB of output). Read and cleared by RexLzxStats, from the [stream-trace] line.
namespace {
std::atomic<uint64_t> g_lzx_calls{0}, g_lzx_ns{0}, g_lzx_bytes{0}, g_lzx_max_ns{0};
int TimedLzxd(lzxd_stream* s, off_t out_bytes, size_t counted_bytes, int (*decompress)(lzxd_stream*, off_t) = lzxd_decompress) {
  const auto t0 = std::chrono::steady_clock::now();
  const int r = decompress(s, out_bytes);
  const uint64_t ns = uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count());
  g_lzx_calls.fetch_add(1, std::memory_order_relaxed);
  g_lzx_ns.fetch_add(ns, std::memory_order_relaxed);
  g_lzx_bytes.fetch_add(counted_bytes, std::memory_order_relaxed);
  uint64_t m = g_lzx_max_ns.load(std::memory_order_relaxed);
  while (ns > m && !g_lzx_max_ns.compare_exchange_weak(m, ns, std::memory_order_relaxed)) {
  }
  return r;
}
}  // namespace

extern "C" void RexLzxStats(uint64_t* calls, uint64_t* ns, uint64_t* bytes, uint64_t* max_ns) {
  *calls = g_lzx_calls.exchange(0, std::memory_order_relaxed);
  *ns = g_lzx_ns.exchange(0, std::memory_order_relaxed);
  *bytes = g_lzx_bytes.exchange(0, std::memory_order_relaxed);
  *max_ns = g_lzx_max_ns.exchange(0, std::memory_order_relaxed);
}
#include <mspack.h>

typedef struct mspack_memory_file_t {
  mspack_system sys;
  void* buffer;
  off_t buffer_size;
  off_t offset;
} mspack_memory_file;

mspack_memory_file* mspack_memory_open(mspack_system* sys, void* buffer, const size_t buffer_size) {
  (void)sys;
  assert_true(buffer_size < INT_MAX);
  if (buffer_size >= INT_MAX) {
    return NULL;
  }
  auto memfile = (mspack_memory_file*)std::calloc(1, sizeof(mspack_memory_file));
  if (!memfile) {
    return NULL;
  }
  memfile->buffer = buffer;
  memfile->buffer_size = (off_t)buffer_size;
  memfile->offset = 0;
  return memfile;
}

void mspack_memory_close(mspack_memory_file* file) {
  auto memfile = (mspack_memory_file*)file;
  std::free(memfile);
}

int mspack_memory_read(mspack_file* file, void* buffer, int chars) {
  auto memfile = (mspack_memory_file*)file;
  const off_t remaining = memfile->buffer_size - memfile->offset;
  const off_t total = std::min(static_cast<off_t>(chars), remaining);
  std::memcpy(buffer, (uint8_t*)memfile->buffer + memfile->offset, total);
  memfile->offset += total;
  return (int)total;
}

int mspack_memory_write(mspack_file* file, void* buffer, int chars) {
  auto memfile = (mspack_memory_file*)file;
  const off_t remaining = memfile->buffer_size - memfile->offset;
  const off_t total = std::min(static_cast<off_t>(chars), remaining);
  std::memcpy((uint8_t*)memfile->buffer + memfile->offset, buffer, total);
  memfile->offset += total;
  return (int)total;
}

void* mspack_memory_alloc(mspack_system* sys, size_t chars) {
  return std::calloc(chars, 1);
}

void mspack_memory_free(void* ptr) {
  std::free(ptr);
}

void mspack_memory_copy(void* src, void* dest, size_t chars) {
  std::memcpy(dest, src, chars);
}

mspack_system* mspack_memory_sys_create() {
  auto sys = (mspack_system*)std::calloc(1, sizeof(mspack_system));
  if (!sys) {
    return NULL;
  }
  sys->read = mspack_memory_read;
  sys->write = mspack_memory_write;
  sys->alloc = mspack_memory_alloc;
  sys->free = mspack_memory_free;
  sys->copy = mspack_memory_copy;
  return sys;
}

void mspack_memory_sys_destroy(struct mspack_system* sys) {
  free(sys);
}

// Theft4-NX (U46): rex::lzx::PersistentDecoder from the earlier gta4-recomp SDK (glue/rexglue-sdk-main,
// src/system/lzx.cpp), unchanged: GTA IV's streaming decoder native (app/src/cpu/gta4_lzx_native.cpp).
// Theft4-NX (A3 LZ3): the XDK's LZX rule for GTA IV's streamed resources (see Impl::Initialize). Read at each stream's start.
REXCVAR_DEFINE_BOOL(lzx_xdk_uncompressed_pad, true, "Kernel",
                    "A3 LZ3: the persistent LZX decoder (GTA IV's streamed resources, gta4_hand_lzx) reads an odd-length "
                    "uncompressed block without the CAB pad byte after it, as the XDK writes them; without it 6 of the "
                    "game's streams fail and the game freezes. false: libmspack's CAB rule, as before")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
// Theft4-NX C7T: libmspack's decoder with the eight-byte match copy (sdk/src/system/lzxd_fast.c), for the persistent
// decoder (GTA IV's streamed resources). The XEX and one-shot paths keep lzxd.c.
// C8T: off by default. Exact on the disc's streams on the PC but no faster there, and never measured on the console: a
// key for the A/B only, as the C7T plan said (C7T shipped it on by mistake).
REXCVAR_DEFINE_BOOL(lzx_fast_match_copy, false, "Kernel",
                    "C7T: the persistent LZX decoder copies a match eight bytes at a time where that writes the same "
                    "bytes (lzxd_fast.c; checked on every streamed resource of the disc). false: libmspack's byte loop. "
                    "Read at each stream's start");
REXCVAR_DEFINE_BOOL(lzx_fast_verify, false, "Kernel",
                    "C7T, TEST ONLY (twice the LZX time): every frame of the persistent decoder decoded by both decoders "
                    "and compared; a difference gives the game libmspack's bytes, switches that stream to it and is "
                    "logged. '[lzx-verify]' line every 8192 frames. Read at each stream's start");
extern "C" {
lzxd_stream* lzxd_fast_init(mspack_system*, mspack_file*, mspack_file*, int, int, int, off_t, char);
void lzxd_fast_set_output_length(lzxd_stream*, off_t);
int lzxd_fast_decompress(lzxd_stream*, off_t);
void lzxd_fast_free(lzxd_stream*);
}

namespace rex::lzx {
namespace {
struct LzxdFunctions {
  lzxd_stream* (*init)(mspack_system*, mspack_file*, mspack_file*, int, int, int, off_t, char);
  void (*set_output_length)(lzxd_stream*, off_t);
  int (*decompress)(lzxd_stream*, off_t);
  void (*free)(lzxd_stream*);
};
constexpr LzxdFunctions kLibmspack{lzxd_init, lzxd_set_output_length, lzxd_decompress, lzxd_free};
constexpr LzxdFunctions kFast{lzxd_fast_init, lzxd_fast_set_output_length, lzxd_fast_decompress, lzxd_fast_free};
std::atomic<uint64_t> g_verify_frames{0}, g_verify_bytes{0}, g_verify_different{0};

constexpr uint32_t kMinimumWindowBits = 15;
constexpr uint32_t kMaximumWindowBits = 21;
constexpr size_t kInputBufferSize = 0x8000;
constexpr uint64_t kFrameSize = 0x8000;

bool GetWindowBits(uint32_t window_size, uint32_t* window_bits) {
  if (!window_size || (window_size & (window_size - 1)) != 0) {
    return false;
  }
  const uint32_t bits = static_cast<uint32_t>(std::countr_zero(window_size));
  if (bits < kMinimumWindowBits || bits > kMaximumWindowBits) {
    return false;
  }
  *window_bits = bits;
  return true;
}

struct RebindableMemoryFile {
  const uint8_t* input = nullptr;
  uint8_t* output = nullptr;
  size_t size = 0;
  size_t offset = 0;
  size_t source_bytes_read = 0;
  bool reached_eof = false;
  bool writable = false;

  void BindInput(std::span<const uint8_t> bytes) {
    input = bytes.data();
    output = nullptr;
    size = bytes.size();
    offset = 0;
    source_bytes_read = 0;
    reached_eof = false;
    writable = false;
  }

  void BindOutput(std::span<uint8_t> bytes) {
    input = nullptr;
    output = bytes.data();
    size = bytes.size();
    offset = 0;
    source_bytes_read = 0;
    reached_eof = false;
    writable = true;
  }
};

int PersistentRead(mspack_file* file, void* destination, int requested) {
  auto* memory = reinterpret_cast<RebindableMemoryFile*>(file);
  if (!memory || memory->writable || requested < 0 || (!destination && requested != 0)) {
    return -1;
  }
  if (requested == 0) {
    return 0;
  }

  auto* bytes = static_cast<uint8_t*>(destination);
  const size_t request_size = static_cast<size_t>(requested);
  const size_t source_remaining = memory->size - memory->offset;
  const size_t source_count = std::min(request_size, source_remaining);
  if (source_count != 0) {
    std::memcpy(bytes, memory->input + memory->offset, source_count);
    memory->offset += source_count;
    memory->source_bytes_read += source_count;
  } else {
    memory->reached_eof = true;
  }

  return static_cast<int>(source_count);
}

int PersistentWrite(mspack_file* file, void* source, int requested) {
  auto* memory = reinterpret_cast<RebindableMemoryFile*>(file);
  if (!memory || !memory->writable || requested < 0 || (!source && requested != 0)) {
    return -1;
  }
  const size_t request_size = static_cast<size_t>(requested);
  const size_t remaining = memory->size - memory->offset;
  const size_t count = std::min(request_size, remaining);
  if (count != 0) {
    std::memcpy(memory->output + memory->offset, source, count);
    memory->offset += count;
  }
  return static_cast<int>(count);
}

void* PersistentAlloc(mspack_system*, size_t size) {
  return std::calloc(size, 1);
}

void PersistentFree(void* pointer) {
  std::free(pointer);
}

void PersistentCopy(void* source, void* destination, size_t size) {
  std::memcpy(destination, source, size);
}

}  // namespace

struct PersistentDecoder::Impl {
  explicit Impl(uint32_t requested_window_size)
      : window_size(requested_window_size) {
    system.read = PersistentRead;
    system.write = PersistentWrite;
    system.alloc = PersistentAlloc;
    system.free = PersistentFree;
    system.copy = PersistentCopy;
  }

  ~Impl() { FreeStreams(); }

  void FreeStreams() {
    if (stream) {
      lzxd->free(stream);
      stream = nullptr;
    }
    if (shadow) {
      shadow_lzxd->free(shadow);
      shadow = nullptr;
    }
  }

  bool Initialize() {
    uint32_t window_bits = 0;
    if (!GetWindowBits(window_size, &window_bits)) {
      return false;
    }
    input.BindInput({});
    output.BindOutput({});
    // C7T: the decoder, and with lzx_fast_verify the other one beside it on the same input.
    lzxd = REXCVAR_GET(lzx_fast_match_copy) ? &kFast : &kLibmspack;
    shadow_lzxd = lzxd == &kFast ? &kLibmspack : &kFast;
    if (REXCVAR_GET(lzx_fast_verify)) {
      shadow = shadow_lzxd->init(&system, reinterpret_cast<mspack_file*>(&shadow_input),
                                 reinterpret_cast<mspack_file*>(&shadow_output), static_cast<int>(window_bits), 0,
                                 static_cast<int>(kInputBufferSize), 0, 0);
      if (shadow) shadow->xdk_no_uncompressed_pad = REXCVAR_GET(lzx_xdk_uncompressed_pad) ? 1 : 0;
    }
    stream = lzxd->init(&system, reinterpret_cast<mspack_file*>(&input),
                        reinterpret_cast<mspack_file*>(&output),
                        static_cast<int>(window_bits), 0,
                        static_cast<int>(kInputBufferSize), 0, 0);
    // Theft4-NX (A3 LZ3, docs/A3_PERF_PLAN.md section 8): GTA IV's streamed resources are XMemCompress chunks, whose
    // odd-length UNCOMPRESSED blocks are not followed by a pad byte. libmspack's CAB rule skipped one there: 6 of the
    // game's 31,606 streams (5 of them Alderney's map, nj_01 / nj_02.img) failed, which froze the game (Beta 2,
    // 2026-12-10). With the flag all of them decode (PC test over every IMG and xbox360.rpf of the EU disc).
    if (stream)
      stream->xdk_no_uncompressed_pad = REXCVAR_GET(lzx_xdk_uncompressed_pad) ? 1 : 0;
    poisoned = stream == nullptr;
    total_output = 0;
    return stream != nullptr;
  }

  mspack_system system = {};
  RebindableMemoryFile input;
  RebindableMemoryFile output;
  lzxd_stream* stream = nullptr;
  const LzxdFunctions* lzxd = &kLibmspack;
  // C7T lzx_fast_verify: the other decoder, fed the same frames; its output in shadow_buffer.
  RebindableMemoryFile shadow_input;
  RebindableMemoryFile shadow_output;
  lzxd_stream* shadow = nullptr;
  const LzxdFunctions* shadow_lzxd = &kFast;
  std::vector<uint8_t> shadow_buffer;
  uint64_t total_output = 0;
  uint32_t window_size = 0;
  bool poisoned = false;
};

std::unique_ptr<PersistentDecoder> PersistentDecoder::Create(uint32_t window_size) {
  uint32_t window_bits = 0;
  if (!GetWindowBits(window_size, &window_bits)) {
    return nullptr;
  }
  (void)window_bits;
  auto impl = std::unique_ptr<Impl>(new (std::nothrow) Impl(window_size));
  if (!impl || !impl->Initialize()) {
    return nullptr;
  }
  return std::unique_ptr<PersistentDecoder>(
      new (std::nothrow) PersistentDecoder(std::move(impl)));
}

PersistentDecoder::PersistentDecoder(std::unique_ptr<Impl> impl)
    : impl_(std::move(impl)) {}

PersistentDecoder::~PersistentDecoder() = default;
PersistentDecoder::PersistentDecoder(PersistentDecoder&&) noexcept = default;
PersistentDecoder& PersistentDecoder::operator=(PersistentDecoder&&) noexcept = default;

DecodeFrameResult PersistentDecoder::DecodeFrame(std::span<const uint8_t> input,
                                                 std::span<uint8_t> output) {
  if (!impl_ || impl_->poisoned || !impl_->stream) {
    return {DecodeStatus::kPoisoned, 0, 0};
  }
  if ((input.empty() && !output.empty()) || input.size() >= static_cast<size_t>(INT_MAX) ||
      output.size() >= static_cast<size_t>(INT_MAX) ||
      impl_->total_output > static_cast<uint64_t>(std::numeric_limits<off_t>::max()) ||
      output.size() > static_cast<uint64_t>(std::numeric_limits<off_t>::max()) -
                          impl_->total_output) {
    return {DecodeStatus::kInvalidArgument, 0, 0};
  }
  if (output.empty()) {
    return {DecodeStatus::kSuccess, 0, 0};
  }

  impl_->input.BindInput(input);
  impl_->output.BindOutput(output);

  // GTA's wrapper presents one complete compressed frame per call and starts
  // each frame on a new word boundary. Keep the algorithmic LZX state while
  // discarding libmspack's speculative input look-ahead from the prior frame.
  impl_->stream->input = reinterpret_cast<mspack_file*>(&impl_->input);
  impl_->stream->output = reinterpret_cast<mspack_file*>(&impl_->output);
  impl_->stream->i_ptr = impl_->stream->inbuf;
  impl_->stream->i_end = impl_->stream->inbuf;
  impl_->stream->bit_buffer = 0;
  impl_->stream->bits_left = 0;
  impl_->stream->input_end = 0;

  const uint64_t next_total = impl_->total_output + output.size();
  // One frame through one decoder: the same calls for the decoder and, under lzx_fast_verify, the other one.
  auto run = [&](lzxd_stream* s, const LzxdFunctions& f, bool timed) {
    auto call = [&](off_t n) {
      return timed ? TimedLzxd(s, n, size_t(n), f.decompress) : f.decompress(s, n);
    };
    f.set_output_length(s, static_cast<off_t>(next_total));
    int r = MSPACK_ERR_OK;
    if ((next_total % kFrameSize) == 0 && output.size() > 1) {
      // libmspack's end-frame calculation includes the frame containing the
      // requested end offset. At an exact 32 KiB boundary, a single request
      // therefore advances through a zero-sized phantom frame. Leave the final
      // byte buffered, then flush it separately so the cursor remains on the
      // retail stream's actual frame boundary.
      r = call(static_cast<off_t>(output.size() - 1));
      if (r == MSPACK_ERR_OK) {
        r = call(1);
      }
    } else {
      r = call(static_cast<off_t>(output.size()));
    }
    return r;
  };
  // The source bytes a decoder took: if the callback reached EOF, libmspack may have installed its own two
  // synthetic look-ahead bytes in inbuf. Those bytes are not part of the
  // caller's span and must not be subtracted from the actual-source count.
  auto taken = [](const lzxd_stream* s, const RebindableMemoryFile& in) {
    const size_t unread_buffered = static_cast<size_t>(s->i_end - s->i_ptr);
    const size_t unread_source = in.reached_eof ? 0 : std::min(unread_buffered, in.source_bytes_read);
    return in.source_bytes_read - unread_source;
  };
  int result = run(impl_->stream, *impl_->lzxd, true);
  size_t written = impl_->output.offset;
  size_t consumed = taken(impl_->stream, impl_->input);
  if (impl_->shadow) {
    Impl& m = *impl_;
    m.shadow_buffer.resize(output.size());
    m.shadow_input.BindInput(input);
    m.shadow_output.BindOutput(std::span<uint8_t>(m.shadow_buffer.data(), output.size()));
    m.shadow->input = reinterpret_cast<mspack_file*>(&m.shadow_input);
    m.shadow->output = reinterpret_cast<mspack_file*>(&m.shadow_output);
    m.shadow->i_ptr = m.shadow->inbuf;
    m.shadow->i_end = m.shadow->inbuf;
    m.shadow->bit_buffer = 0;
    m.shadow->bits_left = 0;
    m.shadow->input_end = 0;
    const int shadow_result = run(m.shadow, *m.shadow_lzxd, false);
    const size_t shadow_written = m.shadow_output.offset;
    const size_t shadow_consumed = taken(m.shadow, m.shadow_input);
    const bool same = shadow_result == result && shadow_written == written && shadow_consumed == consumed &&
                      std::memcmp(m.shadow_buffer.data(), output.data(), written) == 0;
    const uint64_t frames = g_verify_frames.fetch_add(1, std::memory_order_relaxed) + 1;
    g_verify_bytes.fetch_add(written, std::memory_order_relaxed);
    if (!same) {
      g_verify_different.fetch_add(1, std::memory_order_relaxed);
      REXLOG_ERROR("[lzx-verify] frame {} of a stream at output {} differs ({} {} bytes, result {}; {} {} bytes, "
                   "result {}): libmspack's bytes given, the stream goes on with libmspack", frames, impl_->total_output,
                   m.lzxd == &kFast ? "fast" : "libmspack", written, result,
                   m.shadow_lzxd == &kFast ? "fast" : "libmspack", shadow_written, shadow_result);
      if (m.lzxd == &kFast) {  // the reference is the shadow: its bytes to the game, its stream from now on
        std::memcpy(output.data(), m.shadow_buffer.data(), std::min(shadow_written, output.size()));
        std::swap(m.stream, m.shadow);
        std::swap(m.lzxd, m.shadow_lzxd);
        std::swap(m.input, m.shadow_input);
        result = shadow_result, written = shadow_written, consumed = shadow_consumed;
      }
      m.shadow_lzxd->free(m.shadow);  // the decoder that differed stops
      m.shadow = nullptr;
    }
    if (frames % 8192 == 0) {
      REXLOG_INFO("[lzx-verify] {} frames, {:.1f} MB compared, {} different", frames,
                  double(g_verify_bytes.load(std::memory_order_relaxed)) / 1048576.0,
                  g_verify_different.load(std::memory_order_relaxed));
    }
  }
  if (result != MSPACK_ERR_OK || written != output.size()) {
    impl_->poisoned = true;
    return {DecodeStatus::kDataError, written, consumed};
  }

  impl_->total_output = next_total;
  return {DecodeStatus::kSuccess, written, consumed};
}

bool PersistentDecoder::Reset() {
  if (!impl_) {
    return false;
  }
  impl_->FreeStreams();
  impl_->poisoned = false;
  return impl_->Initialize();
}

bool PersistentDecoder::poisoned() const {
  return !impl_ || impl_->poisoned;
}

uint64_t PersistentDecoder::total_output_bytes() const {
  return impl_ ? impl_->total_output : 0;
}

uint32_t PersistentDecoder::window_size() const {
  return impl_ ? impl_->window_size : 0;
}

}  // namespace rex::lzx

int lzx_decompress(const void* lzx_data, size_t lzx_len, void* dest, size_t dest_len,
                   uint32_t window_size, void* window_data, size_t window_data_len) {
  int result_code = 1;

  uint32_t window_bits;
  if (!rex::bit_scan_forward(window_size, &window_bits)) {
    return result_code;
  }

  mspack_system* sys = mspack_memory_sys_create();
  mspack_memory_file* lzxsrc = mspack_memory_open(sys, (void*)lzx_data, lzx_len);
  mspack_memory_file* lzxdst = mspack_memory_open(sys, dest, dest_len);
  lzxd_stream* lzxd = lzxd_init(sys, (mspack_file*)lzxsrc, (mspack_file*)lzxdst, window_bits, 0,
                                0x8000, (off_t)dest_len, 0);

  if (lzxd) {
    if (window_data) {
      // zero the window and then copy window_data to the end of it
      auto padding_len = window_size - window_data_len;
      std::memset(&lzxd->window[0], 0, padding_len);
      std::memcpy(&lzxd->window[padding_len], window_data, window_data_len);
      // TODO(gibbed): should this be set regardless if source window data is
      // available or not?
      lzxd->ref_data_size = window_size;
    }

    result_code = TimedLzxd(lzxd, (off_t)dest_len, dest_len);

    lzxd_free(lzxd);
    lzxd = NULL;
  }

  if (lzxsrc) {
    mspack_memory_close(lzxsrc);
    lzxsrc = NULL;
  }

  if (lzxdst) {
    mspack_memory_close(lzxdst);
    lzxdst = NULL;
  }

  if (sys) {
    mspack_memory_sys_destroy(sys);
    sys = NULL;
  }

  return result_code;
}

// Port 584 (upstream ReXGlue SDK v0.13.0 1ee4530, github.com/rexglue/rexglue-sdk, BSD-3-Clause): dest_size non-zero
// (the XEX loader's xex_delta_patch_bounds, on by default): each entry is checked to lie in its patch, and its target
// and source in dest_size bytes, before it is applied; one that doesn't fails the patch (1, upstream's code) where the
// base wrote past the header or image. The list also ends where fewer than an entry header's 12 bytes are left.
// 0: as before (unchecked).
int lzxdelta_apply_patch(rex::xex2_delta_patch* patch, size_t patch_len, uint32_t window_size,
                         void* dest, size_t dest_size) {
  void* patch_end = (char*)patch + patch_len;
  auto* cur_patch = patch;

  while (patch_end > cur_patch) {
    const size_t entry_offset = size_t((char*)cur_patch - (char*)patch);
    if (dest_size && patch_len - entry_offset < 12)
      break;
    int patch_sz = -4;  // 0 byte patches need us to remove 4 byte from next
                        // patch addr because of patch_data field
    if (cur_patch->compressed_len == 0 && cur_patch->uncompressed_len == 0 &&
        cur_patch->new_addr == 0 && cur_patch->old_addr == 0)
      break;
    if (dest_size &&
        !rex::kernel_exact::DeltaEntryFits(entry_offset, patch_len, cur_patch->old_addr, cur_patch->new_addr,
                                           cur_patch->uncompressed_len, cur_patch->compressed_len, dest_size)) {
      REXLOG_ERROR(
          "XEX delta entry at {:#x} of {:#x} is out of range (old {:08X} new {:08X} length {:#x} compressed {:#x}, "
          "buffer {:#x}); the patch is not applied (xex_delta_patch_bounds)",
          entry_offset, patch_len, uint32_t(cur_patch->old_addr), uint32_t(cur_patch->new_addr),
          uint32_t(cur_patch->uncompressed_len), uint32_t(cur_patch->compressed_len), dest_size);
      return 1;
    }
    switch (cur_patch->compressed_len) {
      case 0:  // fill with 0
        std::memset((char*)dest + cur_patch->new_addr, 0, cur_patch->uncompressed_len);
        break;
      case 1:  // copy from old -> new
        std::memmove((char*)dest + cur_patch->new_addr, (char*)dest + cur_patch->old_addr,
                     cur_patch->uncompressed_len);
        break;
      default:                                     // delta patch
        patch_sz = cur_patch->compressed_len - 4;  // -4 because of patch_data field

        int result = lzx_decompress(cur_patch->patch_data, cur_patch->compressed_len,
                                    (char*)dest + cur_patch->new_addr, cur_patch->uncompressed_len,
                                    window_size, (char*)dest + cur_patch->old_addr,
                                    cur_patch->uncompressed_len);

        if (result) {
          return result;
        }
        break;
    }

    cur_patch++;
    cur_patch = (rex::xex2_delta_patch*)((char*)cur_patch + patch_sz);  // TODO: make this less ugly
  }

  return 0;
}
