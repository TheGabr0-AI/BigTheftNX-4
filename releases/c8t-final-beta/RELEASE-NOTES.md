# BigTheftNX-4 C8T final beta (TU8)

A private test build. Please read the [disclaimer](../../DISCLAIMER.md): no game files are included.

| | |
|---|---|
| NRO | `switch/theft4-c8t/theft4-c8t.nro`, title "BigTheftNX-4 C8T" |
| Code | the TU8 tree's commit in the package's `BUILD-ID.txt`. In this repository: TU8 `34d952b` (the LTO build) = commit `34095fd`; TU8 `5b5e6f3` (the PGO build) = commit `b1f6a40` |
| Build | LTO, devkitA64 GCC; profile-guided (PGO) only if the package's `BUILD-ID.txt` says so: a TU8 profile is used only after its own console check |
| Settings | `gta4.toml` (profile 0-REF): stock clocks, 720p with dynamic resolution 540-720p, preset U52b (audio and thread placement), flicker fix on, light-buffer bias (E0) on, +5 dB output, SMAA off, original population, traffic and draw distance; the memory predictor's rules, the fast LZX copy and the streaming heap growth off |
| Hashes | `SHA256SUMS.txt` in the package |
| Needs | your own European disc files and your own title update 8 `default.xex`, SHA-256 `a6f50cae2c622b5ce2ec50256f30454a17ab9f37e47ae2d525c273bbd22585fc` (19,939,328 bytes) |

## What changed since beta 2

- **Title update 8.** The code is generated from the TU8 executable: the update's data and shaders, and the episode
  DLC when you have it.
  - 1429 shaders: the 1370 of the European release unchanged, plus TU8's 59.
  - Without the 59, scene transitions went black and the image was too bright.
- **Physics.** In the TU8 builds before C8T, cars sank into the road and swayed, and the player could fall through
  the world. The physics job loop still used three addresses of the European executable. C8T uses TU8's own.
- **Flicker.** Glass, bus shelters, lamps and shadows: `banjo_renut_all_surface_headers`, found by Aibex-dre.
- **Brightness.** HDR brightness peaks: E0, the light buffer's bias.
- **Volume.** +5 dB, adjustable with `t4_audio_output_gain_db`.
- **Switch button icons.** Aibex-dre's icons, if you make `switch_icons.t4d` from their NoFlicker Plus patcher with
  `tools/ultimate/switch_icons.py`.
- **Performance.** Measured on the console at stock clocks: 19.2 fps mean (16.6 median) over an 11-minute session.
  That is below the European builds with a profile (about 21 fps). Beta 2's 30 fps were measured overclocked. The
  session also compiled 63 shaders while playing (30 of them blocking); a run with a warm shader cache has not been
  measured yet.

## Install

1. Check the package: `powershell -ExecutionPolicy Bypass -File .\verifica_hash.ps1` in the package folder must say "OK".
2. Copy `COPY_TO_SD/switch/theft4-c8t/` (the NRO and `gta4.toml`) to `sdmc:/switch/theft4-c8t/`.
3. In `sdmc:/switch/theft4-c8t/update/`: your title update 8 files (`default.xex` with the hash above, `update.img`,
   `data/`, `shaders/`, `text/`). Without them the NRO stops at start ("[tu8] no .../update/default.xex" in the log).
4. Optional: your episode DLC packages in `sdmc:/switch/theft4-c8t/dlc/`. Without them the NRO finds an empty
   folder and installs nothing; the base game needs no DLC. This is read from the code (`dlc_install.cpp`): a session
   without DLC has not been run on the console yet.
5. The disc's files:
   - in `sdmc:/switch/theft4-c8t/game_root/`;
   - or, if you have them there already, in `sdmc:/switch/theft4/game/`.
6. Start from hbmenu in title mode (hold R over a game) or make a forwarder.

Stock clocks: no overclock profile is needed. The first start builds the shader cache and stutters for a few minutes.

## Known issues

- **Pop-in** of buildings, vegetation, objects, reflections and shadows while driving. The game's streaming memory
  fills to its own limit (about 221.5 MiB on TU8) in about a minute; after that new requests wait until the game frees
  memory. The loader starts its reads once per frame, so at 15-20 fps it starts fewer reads a second than at 30.
  +16 MiB did not help. There is no fix yet: [docs/POP-IN.md](../../docs/POP-IN.md). Nothing that lowers the draw
  distance, the quality or the density will be used.
- **Audio dropouts** when the SD card is busy with streaming and the CPU is saturated (heavy scenes).
- **Indoors and in busy scenes**, below 20 fps at stock clocks.
- **The log** says "No config file at .../gta4.toml: defaults" even when the file is loaded. The line just before it,
  "Loaded config", is the one that counts.

## Reporting a problem

After a session with a problem, close the game (HOME, X) and send:

- the NRO folder's `logs/` (and `sessioni/` if present) and `deko3d.log`, zipped;
- the `gta4.toml` you used, if you changed it;
- a video, or the time the problem appeared, and what you were doing (on foot, driving, indoors, at night);
- whether the console was overclocked: please test at stock clocks first.

How to compare builds, and what to record: [docs/TESTING.md](../../docs/TESTING.md). Settings:
[docs/CONFIGURATION.md](../../docs/CONFIGURATION.md).

Support the development: https://buymeacoffee.com/gabryboy12h
