// Theft4-NX (U52f WS1, docs/switch-port/31 section 3): which water surface the water shader reads. Pure (no platform
// calls): tools/ultimate/test_water_surface_rule.cpp tests it on the host.
//
// The game's water ripples are a simulation in two 256x256 render targets (WATER_SURFACE0/1_COLOUR, the water phase's
// +2192 and +2208). Each main-thread frame the water phase's draw list locks one (CLockRenderTargetDC), draws the next
// step into it from the other (CDrawWaterSurfaceDC), then flips its flag (+2356). The scene phase, built after it in the
// same main-thread frame, then writes the surface just drawn into a plain global (0x82B560F0, sub_8231AD10) that a
// callback in the render thread's draw list (sub_821C9FD0) hands to the water shader. The render thread runs that
// callback a frame or more after the main thread wrote the global; when the main thread has already built the next
// frame, the global names the next frame's target, which in this frame is the source: the water shader reads the older
// step in some frames and the newer in others (U51 launch 1's captures: A B A B with 3000+ draws a frame, A A A B with
// 2100). The rule: in the render thread, the surface the water phase locked last is the one this frame drew.
#pragma once

#include <cstdint>

namespace theft4::water_surface {

struct Rule {
  uint32_t pair[2] = {0, 0};  // the two surfaces, learnt from a water step (its source and the target locked before it)
  uint32_t last_lock = 0;     // the colour target of the last CLockRenderTargetDC
  uint32_t written = 0;       // the water surface locked last: this frame's newer step

  // CLockRenderTargetDC::Execute, render thread: the colour target it locks.
  void OnLock(uint32_t colour) {
    last_lock = colour;
    if (colour && (colour == pair[0] || colour == pair[1])) written = colour;
  }
  // CDrawWaterSurfaceDC::Execute, render thread: the step's source; its target is the one locked just before.
  void OnWaterStep(uint32_t source) {
    if (!source || !last_lock || source == last_lock) return;
    pair[0] = source;
    pair[1] = last_lock;
    written = last_lock;
  }
  // The water callback, render thread: what the global should hold (the global itself when it names no water surface
  // or nothing is known yet).
  uint32_t Correct(uint32_t global) const {
    const bool water = global && (global == pair[0] || global == pair[1]);
    return water && written ? written : global;
  }
};

}  // namespace theft4::water_surface
