// Theft4-NX C7T: sdk/src/system/lzxd_fast.c against libmspack's lzxd.c on every streamed resource of a GTA IV Xbox 360
// copy, frame by frame, fed as rex::lzx::PersistentDecoder feeds them (sdk/src/system/lzx.cpp: one xcompress chunk a
// call, input = its bytes + the 4 that follow, the look-ahead dropped between frames, the 32 KiB split) and timed.
// The resources are found as tools/ultimate/test_lzx_streams.py finds them (RSC5 at a 2048-byte block of an .img or
// .rpf, xcompress magic 0x0FF512EF): no table of contents is read, nothing is written. Exit 0: every frame the same.
//   clang++ -O2 -std=c++20 -I<mspack> tools/tests/lzx_fast_test.cpp lzxd.o lzxd_fast.o -o lzx_fast_test
//   lzx_fast_test <file.img|.rpf>...
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <vector>
extern "C" {
#include <mspack.h>
#include <lzx.h>
lzxd_stream* lzxd_fast_init(mspack_system*, mspack_file*, mspack_file*, int, int, int, off_t, char);
void lzxd_fast_set_output_length(lzxd_stream*, off_t);
int lzxd_fast_decompress(lzxd_stream*, off_t);
void lzxd_fast_free(lzxd_stream*);
}

struct File {
  const uint8_t* in = nullptr;
  uint8_t* out = nullptr;
  size_t size = 0, off = 0, read = 0;
  bool eof = false;
};
static int Read(mspack_file* f, void* d, int n) {
  auto* m = reinterpret_cast<File*>(f);
  const size_t c = std::min(size_t(n), m->size - m->off);
  if (c) std::memcpy(d, m->in + m->off, c), m->off += c, m->read += c;
  else m->eof = true;
  return int(c);
}
static int Write(mspack_file* f, void* s, int n) {
  auto* m = reinterpret_cast<File*>(f);
  const size_t c = std::min(size_t(n), m->size - m->off);
  std::memcpy(m->out + m->off, s, c), m->off += c;
  return int(c);
}
static void* Alloc(mspack_system*, size_t n) { return std::calloc(n, 1); }
static void Free(void* p) { std::free(p); }
static void Copy(void* s, void* d, size_t n) { std::memcpy(d, s, n); }

struct Decoder {
  lzxd_stream* (*init)(mspack_system*, mspack_file*, mspack_file*, int, int, int, off_t, char);
  void (*set_output_length)(lzxd_stream*, off_t);
  int (*decompress)(lzxd_stream*, off_t);
  void (*free)(lzxd_stream*);
  mspack_system sys{};
  File in, out;
  lzxd_stream* s = nullptr;
  uint64_t total = 0;
  double seconds = 0;
  void Start() {
    if (s) free(s);
    sys.read = Read, sys.write = Write, sys.alloc = Alloc, sys.free = Free, sys.copy = Copy;
    s = init(&sys, reinterpret_cast<mspack_file*>(&in), reinterpret_cast<mspack_file*>(&out), 17, 0, 0x8000, 0, 0);
    s->xdk_no_uncompressed_pad = 1;
    total = 0;
  }
  // One frame as PersistentDecoder::DecodeFrame runs it; false on an error or a short frame.
  bool Frame(std::span<const uint8_t> src, std::span<uint8_t> dst, size_t* taken) {
    in = File{src.data(), nullptr, src.size()};
    out = File{nullptr, dst.data(), dst.size()};
    s->input = reinterpret_cast<mspack_file*>(&in), s->output = reinterpret_cast<mspack_file*>(&out);
    s->i_ptr = s->i_end = s->inbuf, s->bit_buffer = 0, s->bits_left = 0, s->input_end = 0;
    const uint64_t next = total + dst.size();
    const auto t0 = std::chrono::steady_clock::now();
    set_output_length(s, off_t(next));
    int r;
    if (next % 0x8000 == 0 && dst.size() > 1) {
      r = decompress(s, off_t(dst.size() - 1));
      if (r == MSPACK_ERR_OK) r = decompress(s, 1);
    } else {
      r = decompress(s, off_t(dst.size()));
    }
    seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const size_t unread = in.eof ? 0 : std::min(size_t(s->i_end - s->i_ptr), in.read);
    *taken = in.read - unread;
    total = next;
    return r == MSPACK_ERR_OK && out.off == dst.size();
  }
};

int main(int argc, char** argv) {
  Decoder ref{lzxd_init, lzxd_set_output_length, lzxd_decompress, lzxd_free};
  Decoder fast{lzxd_fast_init, lzxd_fast_set_output_length, lzxd_fast_decompress, lzxd_fast_free};
  unsigned long streams = 0, frames = 0, failed = 0, different = 0;
  double mb = 0;
  std::vector<uint8_t> a(0x8000), b(0x8000);
  for (int f = 1; f < argc; ++f) {
    std::FILE* fp = std::fopen(argv[f], "rb");
    if (!fp) { std::printf("cannot open %s\n", argv[f]); return 2; }
    std::fseek(fp, 0, SEEK_END);
    std::vector<uint8_t> d(size_t(std::ftell(fp)));
    std::fseek(fp, 0, SEEK_SET);
    if (std::fread(d.data(), 1, d.size(), fp) != d.size()) return 2;
    std::fclose(fp);
    for (size_t o = 0; o + 20 <= d.size(); o += 2048) {
      if (std::memcmp(d.data() + o, "\x05\x43\x53\x52", 4) != 0 && std::memcmp(d.data() + o, "RSC\x05", 4) != 0) continue;
      if (std::memcmp(d.data() + o + 12, "\x0f\xf5\x12\xef", 4) != 0) continue;
      const size_t begin = o + 20, end = begin + ((size_t(d[o + 16]) << 24) | (d[o + 17] << 16) | (d[o + 18] << 8) | d[o + 19]);
      if (end + 4 > d.size()) continue;
      ++streams;
      ref.Start(), fast.Start();
      for (size_t p = begin, n = 0; p < end; ++n) {
        uint32_t csize, usize, hdr;
        if (p + 5 > d.size()) { ++failed; break; }
        if (d[p] == 0xFF) usize = (d[p + 1] << 8) | d[p + 2], csize = (d[p + 3] << 8) | d[p + 4], hdr = 5;
        else csize = (d[p] << 8) | d[p + 1], usize = 0x8000, hdr = 2;
        const size_t data = p + hdr;
        if (csize < 1 || usize < 1 || usize > 0x8000 || data + csize > end) { ++failed; break; }
        const std::span<const uint8_t> src(d.data() + data, csize + 4);
        size_t ta = 0, tb = 0;
        const bool oka = ref.Frame(src, std::span<uint8_t>(a.data(), usize), &ta);
        const bool okb = fast.Frame(src, std::span<uint8_t>(b.data(), usize), &tb);
        ++frames;
        if (oka != okb || ta != tb || std::memcmp(a.data(), b.data(), usize) != 0) {
          if (different++ < 10) std::printf("DIFFERENT %s: resource at %zu, frame %zu\n", argv[f], o, n);
          break;
        }
        if (!oka) { ++failed; std::printf("FAIL (both) %s: resource at %zu, frame %zu\n", argv[f], o, n); break; }
        mb += usize / 1048576.0, p = data + csize;
      }
    }
  }
  std::printf("%lu streams (%lu failed in both), %lu frames, %.1f MB out, %lu different; libmspack %.2f s, fast %.2f s "
              "(%.1f %% less)\n", streams, failed, frames, mb, different, ref.seconds, fast.seconds,
              100.0 * (ref.seconds - fast.seconds) / ref.seconds);
  return different || failed ? 1 : 0;
}
