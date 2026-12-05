# Optimisation log

The full technical registry, one row per change with what is known about it, is
[switch-port/23-registro-ottimizzazioni.md](switch-port/23-registro-ottimizzazioni.md) (Italian); each cycle's report
is in `docs/switch-port/` (20-27). This page is the short version, newest first.

Rules every change follows: measured on the console at stock clocks before it counts; never fewer pedestrians, cars or
effects; a gain below the measuring precision (1-3 % between launches) stays a candidate, not a result; nothing
verified only on a PC is called verified on the Switch.

| cycle | change | result on the console |
|---|---|---|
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

Open work, in order: the flicker / whole-scene whitening (a one-frame texture swap found in the captures), texture
pop-in (a larger bindless table), the audio crackle under load, the render thread's cost per draw.
