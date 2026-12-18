# Optimisation log

The full technical registry, one row per change with what is known about it, is
[switch-port/23-registro-ottimizzazioni.md](switch-port/23-registro-ottimizzazioni.md) (Italian); each cycle's report
is in `docs/switch-port/` (20-32, up to U53). This page is the short version, newest first; the cycles after U53
(C1 to FRANKENSTEIN) are summarised only here and in [BUILD-STATUS.md](BUILD-STATUS.md).

Rules every change follows: measured on the console at stock clocks before it counts; never fewer pedestrians, cars or
effects; a gain below the measuring precision (1-3 % between launches) stays a candidate, not a result; nothing
verified only on a PC is called verified on the Switch.

| cycle | change | result on the console |
|---|---|---|
| FRANKENSTEIN | C8T PGO plus C9-POP's changes; v2 fixes the native verifier; 18 natives can be turned on by profile | built, not run yet |
| C9-POP | Streaming trace and diagnostics on TU8's code words; P1, an extra read start in slow frames (off) | built, not run yet |
| C8T | TU8 profile-guided build (PGO) | built, not run yet: test 1 in [TESTING.md](TESTING.md) |
| C8T | Physics on TU8: the job loop still used three addresses of the European executable | fixed: cars and the player behave (developer's session) |
| C8T | TU8's 59 extra shaders in the package (1429) | without them, black scene transitions and a too-bright image |
| C8T | Memory predictor rules (`renut_prefetch_rules`) | no gain (PF session): off |
| C8T | +16 MiB of streaming budget (`t4_stream_heap_extra_mb`) | the waits stay (HP16 session): off ([POP-IN.md](POP-IN.md)) |
| C7T | 8-byte LZX match copy (`lzx_fast_match_copy`) | not measured on the console: off |
| C6 | Title update 8 as the base (the code generated from the TU8 executable) | base of the C8T beta: 19.2 fps mean at stock |
| C4-C8T | 22 render-thread natives (`t4_gfx_*`) | off: no gain measured on the European builds; 18 pass the PC check ([BUILD-STATUS.md](BUILD-STATUS.md)) |
| C4-C5 | Gyro aiming; Switch button icons from the user's own files | gyro scale 60 °/s chosen by the testers (C5); icons applied in the C8T sessions |
| A4 | DKSH cache with E0's shader variants; FPS counter off by default | A3's compile stalls gone |
| A3 | SMAA off; the renderer's fast draw path back on (`banjo_renut_chain_reuse`) | about 2 ms of GPU; render thread about -45 % per draw |
| C2-NF | Flicker fix `banjo_renut_all_surface_headers` (found by Aibex-dre) | on in every console build since |
| C2 | E0 light-buffer bias; output gain `t4_audio_output_gain_db` (+5 dB in the release) | image correct in the C8T session; fps cost not isolated; clipping not measured |
| U50-U52 | Audio mixer off core 3; presets U52a/b | slow SD reads fixed (U50) |
| beta 1 | Own NRO icon and title (forwarders showed libnx's "?") | not run yet |
| U48 | AN2: animation thinned only for characters >10 m behind the camera (AN1 made in-view pedestrians hop) | built, not run yet |
| U48 | LG1: every launch's logs kept in `sessioni/NNNN`; a PC script collects the whole card | built, not run yet |
| U48 | DG2: flicker captures with per-block shader-constant hashes | built, not run yet |
| U47 | U47 PGO: profile retrained on U47's code | **+16 % over U46 PGO in play** (27.6 vs 23.7 fps, stock) |
| U47 | GJ1: NEON support loop in the collision GJK | no gain shown (21.2 vs 23.3 fps around it): off |
| U47 | AN1: distant animation LOD | pedestrians hopped at 20/30/45 m: off, replaced by AN2 |
| U46 | Base synced to the upstream port (518); DKSH predictor cache for shader variants | U46 PGO stable, no stall |
| U45 | Thread placement fixes (audio path off core 3), training check gate for PGO profiles | street 20.5 fps stock |
| U43-U44 | Fresh PGO profile per code change (U43 lost 10 % to a stale profile) | rule kept since |
| U33 | PGO pipeline (instrumented NRO on the console -> profile -> LTO build) | the base of every release |
| U24-U32 | CPU work: native audio filters (reverb, biquad, limiter), thread priorities and cores, codegen options | see doc 22-23 |

Open work, in order:
1. the console A/B tests of the C8T PGO and FRANKENSTEIN v2 builds ([TESTING.md](TESTING.md));
2. pop-in: the game's streaming budget, with no fix yet ([POP-IN.md](POP-IN.md));
3. speed indoors and in busy scenes (below 20 fps at stock clocks);
4. audio dropouts when the SD card is busy with streaming.
