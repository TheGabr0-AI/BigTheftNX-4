// Theft4-NX (U41, docs/switch-port/22 section 27): GTA IV's population density multipliers scaled by live keys.
//
// Why. U40's console run: at 540 lines the GPU (43 ms) idles ~12 ms of a 55 ms frame; the four cores are 83-97 % busy
// and the frame is the CPU's (the main thread and its job workers, the render threads, the audio). Every car and
// pedestrian costs work on every one of them: its AI, animation, physics, visibility, draws on the game's render
// thread, on Renut's and on the GPU. The other GTA IV recompilations scale these multipliers the same way
// (LibertyRecomp's gta4_*_density_scale, 0.4-0.45 by default on phones and on the Switch).
//
// Where. The script natives that set them, found in this executable by the shape the other port documents for its own
// (one argument stored to both vehicle globals, then each alone, 0x20 and 0x18 bytes apart; the pedestrian setter and
// the scenario current/next setter 0x10 apart), and the population code reading them:
//   sub_82598EB0 / sub_82598ED0 / sub_82598EE8: random cars 0x82A2FC30, parked cars 0x82A2FC34 (read by
//   sub_823A6AD0, sub_823A6CF0, sub_823A8F70 / sub_822A3AA0; reset at start by sub_823A5330);
//   sub_8238AC90: ambient peds 0x82A30E74 (read by sub_822A48B8); sub_8238ACA0: scenario peds current 0x82A30E78 and
//   next 0x82A30E7C (read by sub_823F2E70); all three reset by sub_8238C9B8.
// The setters are inlined into other functions too, so the values are taken where they land: once a frame, a value
// that is not the one written here last is the game's new request, and the global becomes request x key. 1.0 writes the
// request back unchanged. Before the first write the setters' instruction words are checked in guest memory; another
// executable leaves the feature off (logged).
#include "gta4_population.h"

#include <bit>
#include <cstdint>

#include <fmt/format.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/runtime.h>
#include <rex/system/xmemory.h>

REXCVAR_DEFINE_DOUBLE(t4_density_traffic, 1.0, "Theft4/Population",
                      "GTA IV's moving traffic: the game's requested multiplier times this (1 = the console's). Live")
    .range(0.0, 1.5);
REXCVAR_DEFINE_DOUBLE(t4_density_parked, 1.0, "Theft4/Population",
                      "GTA IV's parked cars: the game's requested multiplier times this (1 = the console's). Live")
    .range(0.0, 1.5);
REXCVAR_DEFINE_DOUBLE(t4_density_peds, 1.0, "Theft4/Population",
                      "GTA IV's ambient pedestrians: the game's requested multiplier times this (1 = the console's). "
                      "Live")
    .range(0.0, 1.5);
REXCVAR_DEFINE_DOUBLE(t4_density_scenario, 1.0, "Theft4/Population",
                      "GTA IV's scenario pedestrians (sitting, working): the game's requested multipliers times this "
                      "(1 = the console's). Live")
    .range(0.0, 1.5);

namespace theft4::population {
namespace {

enum Which { kTraffic, kParked, kPeds, kScenario };

struct Channel {
  uint32_t address;
  Which which;
  float requested = 1.0f;
  uint32_t written = 0;  // the bits stored here last
  bool seen = false;
};
Channel g_channels[] = {{0x82AA1888, kTraffic}, {0x82AA188C, kParked}, {0x82AA2940, kPeds},  // C6-TU8 (EU 82A2FC30.., maps/find_data.py)
                        {0x82AA2944, kScenario}, {0x82AA2948, kScenario}};

double ScaleOf(Which w) {
  switch (w) {
    case kTraffic: return REXCVAR_GET(t4_density_traffic);
    case kParked: return REXCVAR_GET(t4_density_parked);
    case kPeds: return REXCVAR_GET(t4_density_peds);
    default: return REXCVAR_GET(t4_density_scenario);
  }
}

// The setters' words in this executable (PPC, big-endian in guest memory).
struct Word {
  uint32_t address, value;
};
constexpr Word kExpected[] = {
    {0x82598ED0, 0x81430008},  // lwz r10,8(r3)
    {0x82598ED4, 0x3D6082AA},  // lis r11,-32093
    {0x82598ED8, 0xC00A0000},  // lfs f0,0(r10)
    {0x82598EDC, 0xD00B1888},  // stfs f0,-976(r11)
    {0x82598EEC, 0x3D6082AA},  // lis r11,-32093  (sub_82598EE8)
    {0x82598EF4, 0xD00B188C},  // stfs f0,-972(r11)
    {0x823F2AB0, 0x3D6082AA},  // lis r11,-32086 (C6-TU8: EU 8238AC90, found by its words)
    {0x823F2AB4, 0xD02B2940},  // stfs f1,10560(r11)
    {0x823F2AC4, 0xD02B2944},  // stfs f1,10564(r11)
    {0x823F2ACC, 0xD04B2948},  // stfs f2,10568(r11)
};

uint8_t* Guest(uint32_t address) {
  auto* runtime = rex::Runtime::instance();
  return runtime && runtime->memory() ? runtime->memory()->TranslateVirtual<uint8_t*>(address) : nullptr;
}

int g_state = 0;  // 0 not checked, 1 ok, -1 another executable

bool Checked() {
  int& state = g_state;
  if (state != 0) return state > 0;
  for (const Word& w : kExpected) {
    const uint8_t* p = Guest(w.address);
    const uint32_t got = p ? rex::memory::load_and_swap<uint32_t>(p) : 0;
    if (got != w.value) {
      REXLOG_WARN("[population] {:08X} holds {:08X}, not {:08X}: another executable, t4_density_* stay off",
                  w.address, got, w.value);
      state = -1;
      return false;
    }
  }
  REXLOG_INFO("[population] the density setters found (sub_82598EB0-E278, sub_823F2AB0-2AC0): t4_density_* active");
  state = 1;
  return true;
}

}  // namespace

void OnGameFrame() {
  if (!Checked()) return;
  for (Channel& c : g_channels) {
    uint8_t* p = Guest(c.address);
    if (!p) continue;
    const uint32_t bits = rex::memory::load_and_swap<uint32_t>(p);
    // shortcut: a request equal to the value written here last is taken for ours (the old request stays); scripts set
    // round values (0, 0.5, 1) and the keys give others in practice. Upgrade: wrap the setters and their inlined copies.
    if (!c.seen || bits != c.written) {
      c.requested = std::bit_cast<float>(bits);
      c.seen = true;
    }
    const double scale = ScaleOf(c.which);
    const float want = scale == 1.0 ? c.requested : float(double(c.requested) * (scale < 0.0 ? 0.0 : scale));
    const uint32_t out = std::bit_cast<uint32_t>(want);
    if (out != bits) rex::memory::store_and_swap<uint32_t>(p, out);
    c.written = out;
  }
}

std::string Describe() {
  if (g_state <= 0) return g_state < 0 ? "off (another executable)" : "not seen yet";
  static const char* const kNames[] = {"traffic", "parked", "peds", "scenario", "scenario next"};
  std::string s;
  for (size_t i = 0; i < sizeof(g_channels) / sizeof(g_channels[0]); ++i)
    s += fmt::format("{}{} {:.2f} -> {:.2f}", i ? ", " : "", kNames[i], g_channels[i].requested,
                     std::bit_cast<float>(g_channels[i].written));
  return s;
}

}  // namespace theft4::population
