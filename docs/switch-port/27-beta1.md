# 27. U48 session launches 1-3 read, beta 1, icon, public repository (2026-12-05)

Data: `out/console-runs/u48/AVVIO-{1,2,3}-*/logs-U48-avvio{1,2,1}` (copied by hand after each launch, with the SD's
shader cache at that moment). Order on the console (log clock): U47 PGO 09:38, U46 PGO 09:48, U45 PGO 09:56. All
stock (1020 / 460.8 / 1331.2). Each launch ran 3 of the 6 bench segments (the walk ended earlier). Launches 4-5
(U48 training and check) not run yet. Summaries: `riepilogo.txt` next to each logs folder (session_summary.py).

## 27.1 Results

| launch | NRO | 10 s blocks of play, fps mean / worst 10 s | bench segments (fps, 1 % low, p99 ms) | stalls | audio underruns | CPU |
|---|---|---|---|---|---|---|
| 1 | U45 PGO `bed4956e` | 11.0 / 1.9 | 1.7 (0.0, 2135), 10.8 (0.3, 1368), 9.6 (0.7, 1069) | 54 dumps, up to 11.3 s | 49 | 253 % |
| 2 | U46 PGO `a4efeb3e` | 23.7 / 16.4 | 19.1 (9.9, 79), 19.9 (9.2, 81), 22.9 (14.5, 64) | 0 | 274 | 353 % |
| 3 | U47 PGO `c52e243d` | 27.6 / 17.9 | off 24.2 (8.7, 78), gjk 21.2 (10.2, 85), off 22.4 (4.8, 64) | 3 stalls (5 dumps), 4.7 / 1.6 / 4.3 s | 47 | 385 % |

Frame pacing over the whole launch (info log, 10 s blocks): median 1 % low U46 13.8 fps, U47 15.4 fps.

## 27.2 U45 "unplayable": the shader cache, not the code

The U45 NRO's shaders are older than U46's (port 518 sync, doc 24/25): with the SD's U46/U47 cache it compiled 340
variants while drawing (`deko3d.log`: `uam: BLOCKING (a draw waits)`, the "uam compile" thread at 60 % of a core) and
froze for up to 11 s. It also **rewrote `pipeline_list.bin`**: 2,970,854 bytes after launch 2, 901,838 after launch 3
(U45's own list). The U48 package's note "same shaders for U45-U48" was wrong for U45. The SD now holds U45's list:
before any U46+ launch, copy back the four cache files from `out/console-runs/u48/AVVIO-2-U46PGO/` (the SD's state
after U46, before U45). U45 can only be compared with its own cache (`out/console-runs/u45*`).

## 27.3 U46 vs U47

In play U47 PGO is faster (27.6 vs 23.7 fps over the 10 s blocks; its U47off segments 24.2 and 22.4 vs U46's 19.1 /
19.9 / 22.9; the walk is the same route but not the same seconds, so segment-by-segment differences of 1-2 fps are
noise), with equal or better pacing in play. Its instability has two causes, neither in play:

1. Three freezes (4.7, 1.6, 4.3 s) in the loading screen, at frames 3,496-3,595, 09:39:33-09:39:56, while the
   streamer read the map with `[io] SLOW` reads of 35-110 ms. The dumps show the render thread at 100 % of a core
   (1,057 ms of CPU in one dump) creating render targets and resolve textures (`BuildTarget` / `ResolveTarget` ->
   `createTexture` -> `makeBlock`). U46 crossed the same load without a stall dump. Not reproduced yet; not a
   gameplay hitch.
2. Segment 3's 1 % low of 4.8 fps: the hitches at frames 9,541-9,557 and 9,692 are the two flicker captures (DG1)
   taken during the walk (12.6 MB of log written by the render thread).

GJ1 (U47gjk, the NEON GJK support loop): 21.2 fps between two U47off segments of 24.2 and 22.4. No gain shown; it
stays off (U47off is the beta's preset).

## 27.4 Flicker captures (U47, DG1)

Two captures (frames 9,541-9,544 and 9,692-9,695). Besides the constants that change in every draw (camera), one
pattern repeats in both: a draw in pass 6 (1280x720, three targets: the G-buffer) and one in pass 9 (1280x720 fmt
10) read texture `A808052630EACB8F` in three frames and `B18C2BB77CDA8C6D` in one (A B A A), the same two textures
in both passes. A one-frame texture swap is a flicker; the DG1 line carries only a hash of the fetch constants, so
which texture it is (a streaming swap, the bindless slot reused after TX1's eviction, the game's own double buffer)
needs DG2's capture of the U48 NRO (launch 5) or a fetch-constant dump. Not fixed.

## 27.5 Forwarder icon

The NRO carried libnx's default icon (the console with "?"): the build took an icon only from THEFT4_SWITCH_ICON,
never set, because the game's cover art cannot be in the repository. `tools/ultimate/make_switch_icon.py` draws our
own (a night skyline and the name, 256x256 baseline JPEG, `ultimate/app/icon/switch_icon.jpg`), now the CMake
default. `tools/ultimate/nro_set_icon.py IN ICON OUT [NAME VERSION]` puts it (and a title) into an NRO already built:
the code and romfs stay the same bytes (checked), so a PGO NRO keeps its profile. Not checked yet with the user's
forwarder maker on the console.

## 27.6 Beta 1

`tools/ultimate/run_packages/beta1/assemble_beta1.py` -> `out/beta/BigTheftNX-4-beta1`: the U47 PGO NRO (code SHA-256
`89cb969d...`, measured in launch 3) with the icon and the title "BigTheftNX-4 Beta 1" (0.8.0-beta1), launch 3's
gta4.toml without the bench keys and with `log_level = "warn"` (config_check PASS), the cache after U46 in a folder for
private testers only (it holds shaders translated from the game), LEGGIMI-BETA1.txt, BUILD-ID.txt, SHA256SUMS.txt.
The beta's NRO itself has not been started on the console (only its code has).

## 27.7 Public repository

`tools/ultimate/export_public_repo.py` copies the tracked sources the NRO is built from (ultimate/, tools/ultimate/,
tools/regress/, docs/switch-port/) into the new repository's tree, refusing game files (by name and by XEX2/RPF magic)
and the base project's Katamari cover art; ultimate/app/generated* (the code generated from the game) is untracked here
and never copied. The new repository (C:\dev\BigTheftNX-4) has its own README, build guide, benchmark and
optimisation log, disclaimer, GPL-3.0 with attribution terms, and the beta's folder; local commits only.

## 27.8 Next

1. Restore the SD cache (27.2), then U48 launches 4-5 (training, check), then the U48 PGO from its fresh profile.
2. The flicker: DG2 capture on the A B A A texture (27.4).
3. The load freeze of 27.3 (1): render-target creation at the first load, with a stall dump at the next launch.
