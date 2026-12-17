/**
 * @file        runtime/lzx.h
 * @brief       LZX decompression interface for XEX loading
 *
 * @copyright   Copyright 2022 Ben Vanik. All rights reserved. (Xenia Project)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace rex {
struct xex2_delta_patch;
}  // namespace rex

int lzx_decompress(const void* lzx_data, size_t lzx_len, void* dest, size_t dest_len,
                   uint32_t window_size, void* window_data, size_t window_data_len);

// dest_size: the bytes at dest the entries may touch (port 584); 0: unchecked, as before.
int lzxdelta_apply_patch(rex::xex2_delta_patch* patch, size_t patch_len, uint32_t window_size,
                         void* dest, size_t dest_size = 0);

// Theft4-NX (U46): the persistent LZX decoder of the earlier gta4-recomp SDK (glue/rexglue-sdk-main, its
// src/system/lzx.cpp), for GTA IV's streaming decoder native (app/src/cpu/gta4_lzx_native.cpp). libmspack's LZX state
// stays hidden: one instance is one retail streaming decoder, its window, repeated offsets and Huffman tables kept
// across DecodeFrame calls.
#include <memory>
#include <span>

namespace rex::lzx {

enum class DecodeStatus : uint8_t {
  kSuccess,
  kInvalidArgument,
  kOutOfMemory,
  kDataError,
  kPoisoned,
};

struct DecodeFrameResult {
  DecodeStatus status = DecodeStatus::kInvalidArgument;
  size_t bytes_written = 0;
  size_t bytes_consumed = 0;

  explicit operator bool() const { return status == DecodeStatus::kSuccess; }
};

class PersistentDecoder {
 public:
  static std::unique_ptr<PersistentDecoder> Create(uint32_t window_size);

  ~PersistentDecoder();
  PersistentDecoder(PersistentDecoder&&) noexcept;
  PersistentDecoder& operator=(PersistentDecoder&&) noexcept;
  PersistentDecoder(const PersistentDecoder&) = delete;
  PersistentDecoder& operator=(const PersistentDecoder&) = delete;

  // input: the whole readable region of this frame (a caller with documented look-ahead bytes includes them).
  DecodeFrameResult DecodeFrame(std::span<const uint8_t> input, std::span<uint8_t> output);
  bool Reset();
  bool poisoned() const;
  uint64_t total_output_bytes() const;
  uint32_t window_size() const;

 private:
  struct Impl;
  explicit PersistentDecoder(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

}  // namespace rex::lzx
