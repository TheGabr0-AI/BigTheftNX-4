// BigTheftNX-4 (C4, IC1, docs/A4_PLAN.md section 7): the Nintendo Switch button icons (Aibex-dre's, from NoFlicker Plus
// 1.1, GPL-3.0) put in place of the Xbox 360 ones while the game reads xbox360.rpf, through the SDK's read filter
// (rex/filesystem/read_filter.h, XFile::Read). The file on the SD card is never written.
//
// The game loads /switch/theft4/game/xbox360.rpf (the A4 logs). tools/ultimate/switch_icons.py --delta-out makes, from
// the patcher alone (no game data), switch_icons.t4d next to the NRO: "T4ICON01", the region's offset, length, CRC-32
// of the original and of the result, the rpf's size (u32 each, little endian), then the XOR bytes. At the first read of
// xbox360.rpf that reaches the region, the region is read once from the file and its CRC checked: only if it is the
// original the reads that overlap it get the XOR (any part of it, in any order); anything else (another release, a mod
// there already, no .t4d) leaves every byte as read. The buttons and the mapping ([input_p1]) are not touched: only the
// pictures. Not covered: the pause menu's pad picture (another dictionary). t4_switch_icons = false: no filter at all.
#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/entry.h>
#include <rex/filesystem/file.h>
#include <rex/filesystem/read_filter.h>
#include <rex/logging.h>
#include <rex/system/xtypes.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

REXCVAR_DEFINE_BOOL(t4_switch_icons, true, "Theft4/Input",
                    "IC1: the Switch button icons in place of the Xbox 360 ones, from switch_icons.t4d next to the NRO "
                    "(checked against the original bytes of xbox360.rpf; nothing without the file). The mapping is "
                    "unchanged. Read at start")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace theft4::switch_icons {
namespace {

uint32_t Crc32(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) {
    c ^= p[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

struct Delta {
  uint32_t offset = 0, crc_orig = 0, crc_new = 0, rpf_size = 0;
  std::vector<uint8_t> xr;
};
Delta g_delta;
std::once_flag g_checked;
bool g_apply = false;  // set once, under g_checked: the file's region is the original

bool Load() {
  // C6: next to the NRO, as gta4.toml (renut_app.h); the working folder is not guaranteed to be the NRO's.
  const std::string path = (rex::filesystem::GetExecutableFolder() / "switch_icons.t4d").string();
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) {
    REXLOG_INFO("[icons] IC1: no {}: the Xbox 360 icons", path);
    return false;
  }
  REXLOG_INFO("[icons] IC1: {} read", path);
  char magic[8];
  uint32_t h[5];
  bool ok = std::fread(magic, 1, 8, f) == 8 && std::memcmp(magic, "T4ICON01", 8) == 0 && std::fread(h, 4, 5, f) == 5 &&
            h[1] > 0 && h[1] <= (16u << 20) && uint64_t(h[0]) + h[1] <= h[4];
  if (ok) {
    g_delta.offset = h[0], g_delta.crc_orig = h[2], g_delta.crc_new = h[3], g_delta.rpf_size = h[4];
    g_delta.xr.resize(h[1]);
    ok = std::fread(g_delta.xr.data(), 1, h[1], f) == h[1];
  }
  std::fclose(f);
  if (!ok) {
    g_delta = {};
    REXLOG_WARN("[icons] IC1: switch_icons.t4d is not a T4ICON01 file: the Xbox 360 icons");
  }
  return ok;
}

// Once: the region as the file holds it, against the CRCs.
void Check(rex::filesystem::Entry& entry) {
  rex::filesystem::File* file = nullptr;
  if (XFAILED(entry.Open(rex::filesystem::FileAccess::kFileReadData, &file)) || !file) {
    REXLOG_WARN("[icons] IC1: {} could not be opened to check it: the Xbox 360 icons", entry.path());
    return;
  }
  std::vector<uint8_t> region(g_delta.xr.size());
  size_t read = 0;
  const auto status = file->ReadSync(std::span<uint8_t>(region), g_delta.offset, &read);
  file->Destroy();
  if (XFAILED(status) || read != region.size()) {
    REXLOG_WARN("[icons] IC1: {} region not readable: the Xbox 360 icons", entry.path());
    return;
  }
  const uint32_t crc = Crc32(region.data(), region.size());
  if (crc == g_delta.crc_new) {
    REXLOG_INFO("[icons] IC1: {} has the Switch icons already: left as it is", entry.path());
  } else if (crc != g_delta.crc_orig) {
    REXLOG_WARN("[icons] IC1: {} region is not the original (crc {:08X}, another release or mod): the icons it has",
                entry.path(), crc);
  } else {
    for (size_t i = 0; i < region.size(); ++i) region[i] ^= g_delta.xr[i];
    if (Crc32(region.data(), region.size()) != g_delta.crc_new) {
      REXLOG_WARN("[icons] IC1: the result's crc does not match: the Xbox 360 icons");
      return;
    }
    g_apply = true;
    REXLOG_INFO("[icons] IC1: {} checked: the Switch button icons ({} bytes at {:#x}, Aibex-dre's NoFlicker Plus)",
                entry.path(), region.size(), g_delta.offset);
  }
}

void Filter(rex::filesystem::Entry& entry, uint64_t offset, std::span<uint8_t> data) {
  if (entry.size() != g_delta.rpf_size || entry.name() != "xbox360.rpf") return;
  const uint64_t lo = std::max<uint64_t>(offset, g_delta.offset);
  const uint64_t hi = std::min<uint64_t>(offset + data.size(), uint64_t(g_delta.offset) + g_delta.xr.size());
  if (lo >= hi) return;
  std::call_once(g_checked, [&] { Check(entry); });
  if (!g_apply) return;
  for (uint64_t at = lo; at < hi; ++at) data[size_t(at - offset)] ^= g_delta.xr[size_t(at - g_delta.offset)];
}

struct Install {
  Install() {
    // Static construction runs before the cvars are parsed: the key and the file are read at the first read instead.
    rex::filesystem::SetReadFilter(&First);
  }
  static void First(rex::filesystem::Entry& entry, uint64_t offset, std::span<uint8_t> data) {
    static const bool on = REXCVAR_GET(t4_switch_icons) && Load();
    if (on) Filter(entry, offset, data);
  }
} g_install;

}  // namespace
}  // namespace theft4::switch_icons
