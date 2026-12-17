#pragma once
// Theft4-NX (A3 HP1, docs/A3_PERF_PLAN.md section 3): GTA IV's streaming heap made larger at its construction.
//
// sub_821B3770 builds the streaming buddy heap (0x82B29528) once, at start: 0x11000000 bytes (272 MiB) of physical memory
// (sub_828472F0), 34816 units of 8 KiB (sub_82847C08; the tree over 34815), a 0x33000-byte tree (6 bytes a unit,
// sub_828472D8). tools/ultimate/gen_stream_heap.py makes the three literals pass through these functions in the generated
// code. With t4_stream_heap_extra_mb = 0 (default) each returns the game's own value; a value it does not expect is
// returned unchanged too (another executable). The streaming limit follows in gta4_stream_diag.cpp (ApplyHeapLimit).
#include <cstdint>

namespace theft4::stream_heap {

uint32_t HeapBytes(uint32_t game);  // the physical allocation (game: 0x11000000)
uint32_t HeapUnits(uint32_t game);  // the units given to the heap (game: 34816)
uint32_t TreeBytes(uint32_t game);  // the tree's allocation (game: 0x33000)

// The bytes added to the heap (0 if none, before the heap was built, or after a fallback).
uint32_t ExtraBytes();

// HEAP32 (A4): the larger allocation returned 0 (sub_82A12E10: ERROR_NOT_ENOUGH_MEMORY). Drops the extra for good and
// returns the game's size, for the generated code to ask again (gen_stream_heap.py); HeapUnits then gives the game's.
uint32_t AfterFailedAlloc();

constexpr uint32_t kGameBytes = 0x11000000, kGameUnits = 34816, kGameTree = 0x33000, kUnit = 8192;

}  // namespace theft4::stream_heap
