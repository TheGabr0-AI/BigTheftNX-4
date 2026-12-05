# BigTheftNX-4 Beta 1 (0.8.0-beta1)

A test build. Please read the [disclaimer](../../DISCLAIMER.md): no game files are included.

| | |
|---|---|
| NRO | `switch/theft4-ultimate/theft4-ultimate.nro`, title "BigTheftNX-4 Beta 1", 74,299,857 bytes |
| NRO SHA-256 | `61c024cca723cb36cf154986a5c5a168e6620f147da1f86090d5feade296f2b6` |
| Code | commit `c52e243d209c` ("U47 PGO"), profile-guided LTO build, devkitA64 GCC 16.1.0; the same code bytes as the NRO measured on the console (`89cb969d...`), with the project's icon and title |
| Settings | `gta4.toml`: stock clocks, 720p with dynamic resolution 540-720p, preset U47off, log level warn |
| Source (GPL-3.0) | `BigTheftNX-4-beta1-source-c52e243.zip` attached to the release (the exact tree the NRO was built from, without game files), SHA-256 `57cbe2c86cb4974a91d5d03eb4b79744521f91eba598e33aa9f88739da236b04` |
| Needs | your own dump of the European Xbox 360 release, `default.xex` SHA-256 `74d480d29b513793938b602e0db0b0885a19b102194da71a70db443648b18c9a` |

## Install

1. Copy `switch/theft4-ultimate/` (the NRO and `gta4.toml`) to `sdmc:/switch/theft4-ultimate/`.
2. Your game files in `sdmc:/switch/theft4-ultimate/game_root/`.
3. Start from hbmenu in title mode (hold R over a game) or make a forwarder (`icon-256.jpg` is the same picture as the
   NRO's icon, for forwarder makers that ask for one).
4. Stock clocks: no overclock profile is needed. The first start builds the shader cache and stutters for a few
   minutes.

## Measured (stock clocks, handheld, crowded street, 100 % population)

About 22-24 fps in the street benchmark, 27.6 fps over 10 s blocks of play (U48 session, launch 3). See
[BENCHMARKS.md](../../docs/BENCHMARKS.md).

## Known issues

- Brief flicker on glass, street lamps, shadows and signs; sometimes the whole scene or the sky turns white for a
  moment. Under investigation (a one-frame texture swap was found in the captures).
- Textures appearing late (pop-in) in newly streamed areas.
- Occasional audio crackle under heavy load.
- A freeze of a few seconds is possible during the first load of a session.
- A shader cache from another version of the NRO makes it compile again while playing (heavy stutter): delete the
  four cache files if you come from an older build.

## Reporting a problem

Send `sdmc:/switch/theft4-ultimate/logs/` (zipped), what you were doing, and the time. For performance reports, say
whether the console was overclocked.

Support the development: https://buymeacoffee.com/gabryboy12h
