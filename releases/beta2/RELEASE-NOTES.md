# BigTheftNX-4 Beta 2 (0.9.0-beta2)

A private test build. Please read the [disclaimer](../../DISCLAIMER.md): no game files are included.

| | |
|---|---|
| Package | `BigTheftNX-4-beta2.zip`, 37,245,532 bytes, SHA-256 `9b7ecf5dae0a099cb05a0fdeaf65f7144ebf275ee7b01677260ea44ed7d041c8` |
| NRO | `switch/theft4-ultimate/theft4-ultimate.nro`, title "BigTheftNX-4 Beta 2", 74,424,031 bytes |
| NRO SHA-256 | `eb603f45d78c3a293fdea6f1089ea1af249a06b9b2fc0f4c99a3ee82fba90dbb` |
| Code | development commit `93e389dc2d6a` (U53), profile-guided (U53 training, 12.8 min of play) LTO build, devkitA64 GCC 16.1.0; the project's icon and title set after the build (the code bytes are those built) |
| Settings | `gta4.toml`: stock clocks, 720p with dynamic resolution 540-720p, preset U52b (audio and thread placement), 192 MB read cache, water/stream experiments (WS1, ST4) off, original population, traffic and draw distance |
| Source (GPL-3.0) | `BigTheftNX-4-beta2-source-93e389d.zip` attached to the release (the exact tree the NRO was built from, without game files, with the PGO profile), SHA-256 `97b64ce13bff5d3bb692a32f7f0220e49a3fb62e7715df7c3153baae142cd039` |
| Needs | your own dump of the European Xbox 360 release, `default.xex` SHA-256 `74d480d29b513793938b602e0db0b0885a19b102194da71a70db443648b18c9a` |

## What changed since beta 1

- The sky / whole scene no longer turns white at the dynamic resolutions below 720p (LU1: the luminance views keep
  their sampling grid).
- Audio and thread placement preset U52b: in the U52 console benchmark it had the fewest frames over 100 ms, the best
  1 % lows and 99.96-100 % of the audio blocks served, against beta 1's preset.
- Faster SD reads while streaming (about 1 ms a read instead of 4-5 ms: the audio mixer no longer shares the SD's core),
  hopping pedestrians fixed (AN3) and texture binding checks (SC1), from the U49-U52 cycles
  ([docs/switch-port](../../docs/switch-port)).
- Not measured on the console as a whole before release: no fps figure is claimed for this build.

## Install

1. Check the package: `powershell -ExecutionPolicy Bypass -File .\verifica_hash.ps1` in the package folder must say
   "OK".
2. Copy `COPY_TO_SD/switch/theft4-ultimate/` (the NRO and `gta4.toml`) to `sdmc:/switch/theft4-ultimate/`. The
   `gta4.toml` is the beta's configuration: keep it next to the NRO (overwrite beta 1's).
3. Your game files in `sdmc:/switch/theft4-ultimate/game_root/`.
4. Start from hbmenu in title mode (hold R over a game) or make a forwarder (`icon-256.jpg` is the NRO's icon).
5. Stock clocks: no overclock profile is needed. The first start builds the shader cache and stutters for a few
   minutes; if a beta 1 cache keeps stuttering, rename its four files (`deko3d_shaders.bin`, `deko3d_shaders.bin.idx`,
   `deko3d_variants.txt`, `pipeline_list.bin`) and start again.

## Known issues

- Flicker and brightness changes on glass, cars, street lamps, power lines, windows, glass roofs and daylight.
- Pop-in of vegetation, buildings, objects and details while exploring and driving (the game's streaming memory is
  full; under investigation).
- Objects that collide before they are visible (a consequence of the pop-in).
- Occasional audio crackle under heavy load.
- Very busy scenes (for example the hot dog vendor's introduction) drop to about 15 fps.

## Reporting a problem

After a session with a problem, close the game (HOME, X) and send:

- `sdmc:/switch/theft4-ultimate/logs/` (and `sessioni/` if present) and `deko3d.log`, zipped;
- the `gta4.toml` you used, if you changed it;
- a video, or the time the problem appeared, and what you were doing (on foot, driving, indoors, at night...);
- your impressions of the performance (stutter, fps, audio), and whether the console was overclocked.

Support the development: https://buymeacoffee.com/gabryboy12h
