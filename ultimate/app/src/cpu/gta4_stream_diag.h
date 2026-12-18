#pragma once
// Theft4-NX (U52 DG5, docs/switch-port/31): GTA IV's streaming loader sampled once a frame (gta4_stream_stats.h), a
// "[stream]" line every 10 s (t4_stream_diag).
namespace theft4::stream_diag {

// Once a frame (t4_bench.cpp's OnGameFrame).
void OnGameFrame();

// A2: after each call of the room-making callback (the hook in gta4_stream_diag.cpp): the stage it reached.
void NoteSpaceStage();

}  // namespace theft4::stream_diag
