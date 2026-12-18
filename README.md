# BigTheftNX-4

A Nintendo Switch port of **Grand Theft Auto IV** (Xbox 360) by static recompilation: the game's PowerPC code is
translated to C++ and built as a homebrew NRO, with a Direct3D-level renderer (ReNut) drawing through deko3d, the
Switch's native GPU API. Since the C8T final beta the code is generated from the **title update 8** executable (TU8),
which also loads the episodes' downloadable content.

> **No game files are included, and none will ever be.** You need your own legally obtained copy of the game, dumped
> by you. This is an unofficial fan project, not affiliated with or endorsed by Rockstar Games, Take-Two Interactive
> or Nintendo. See [DISCLAIMER.md](DISCLAIMER.md).

**Status: C8T final beta (private test build, TU8).** Playable at stock clocks with the original population, traffic
and draw distance. Performance and pop-in work continues. Goal: 23-27 fps stable at **stock clocks** (CPU 1020 MHz,
GPU 460.8 MHz, memory 1331.2 MHz), with visuals and gameplay equivalent to the PS3 version. Overclocked results are
always reported separately.

| Build | Status |
|---|---|
| **C8T LTO**, the current beta | tested on Switch: 19.2 fps mean over an 11-minute session at stock clocks |
| C8T PGO | built and checked on PC; not tested on Switch |
| C9-POP, FRANKENSTEIN v1 and v2 | experimental, built and checked on PC; not tested on Switch; not released |

None of the newer builds is stable or replaces the beta before the console tests. Hashes and details:
[docs/BUILD-STATUS.md](docs/BUILD-STATUS.md).

| | |
|---|---|
| Latest beta | [releases/c8t-final-beta](releases/c8t-final-beta/RELEASE-NOTES.md) (previous: [beta2](releases/beta2/RELEASE-NOTES.md), [beta1](releases/beta1/RELEASE-NOTES.md)) |
| Build status and hashes | [docs/BUILD-STATUS.md](docs/BUILD-STATUS.md) |
| Settings and features | [docs/CONFIGURATION.md](docs/CONFIGURATION.md) |
| Testing and bug reports | [docs/TESTING.md](docs/TESTING.md) |
| Pop-in | [docs/POP-IN.md](docs/POP-IN.md) |
| Questions | [docs/FAQ.md](docs/FAQ.md) |
| Build the NRO | [docs/BUILDING.md](docs/BUILDING.md) (TU8: section 6) |
| Repository layout | [docs/FOLDER-STRUCTURE.md](docs/FOLDER-STRUCTURE.md) |
| Benchmarks (stock and OC) | [docs/BENCHMARKS.md](docs/BENCHMARKS.md) |
| Optimisation log | [docs/OPTIMIZATION-LOG.md](docs/OPTIMIZATION-LOG.md) |
| Development notes (per cycle) | [docs/switch-port/](docs/switch-port/) |
| Licence and attribution | [LICENSE](LICENSE) (GPL-3.0), [NOTICE.md](NOTICE.md), [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) |

## Requirements

- A Nintendo Switch able to run homebrew (Atmosphère), launched in title mode (hbmenu over a game, holding R) or
  through a forwarder: the game needs the full application memory.
- Your own dump of **GTA IV for Xbox 360, European release** (the disc's files).
- Your own **title update 8** files, with its executable applied: `update/default.xex`, 19,939,328 bytes, SHA-256
  `a6f50cae2c622b5ce2ec50256f30454a17ab9f37e47ae2d525c273bbd22585fc`. The code is generated from this exact file.
- Optional: your own episode DLC packages. The base game needs none (the loader skips an empty `dlc/` folder; a
  session without DLC is still to be run on the console).
- About 7 GB free on the microSD for the game (more with the DLC), plus the shader cache (~60 MB).

Beta 1 and beta 2 were built from the European `default.xex` without the title update (SHA-256
`74d480d29b513793938b602e0db0b0885a19b102194da71a70db443648b18c9a`); their sources stay in this repository's history.

## Install a release

1. Copy the release's `switch/<folder>/` (the NRO and `gta4.toml`) to the SD card, as the release notes say.
2. Next to the NRO:
   - `update/`: your title update 8 files (`default.xex`, `update.img`, `data/`, `shaders/`, `text/`);
   - `dlc/`: your DLC packages (optional).
3. The disc's files (`default.xex`, `common.rpf`, `xbox360.rpf`, `audio.rpf`, `common/`, `xbox360/`):
   - in `game_root/` next to the NRO;
   - or once in `sdmc:/switch/theft4/game/`, shared by every NRO.
4. Start it from hbmenu in title mode, or make a forwarder: the NRO carries its own 256x256 icon and title.

The first start compiles the shaders for this console and stutters for a few minutes; later starts use the cache next
to the NRO. Logs for bug reports are written to `logs/` next to the NRO.

Settings live in `gta4.toml` next to the NRO; the in-game menu opens with L+R+Up. The main options, the flicker fix,
the volume, the FPS counter, gyro aiming and the Switch button icons are described in
[docs/CONFIGURATION.md](docs/CONFIGURATION.md).

## LTO and PGO builds

- **LTO** (link-time optimisation) optimises the whole program when it is linked. The C8T beta is an LTO build.
- **PGO** (profile-guided optimisation) adds a profile, recorded by playing an instrumented build on the console, so
  the compiler knows which code runs most. A profile fits only the exact code it was trained on.

Whether the TU8 PGO build is faster has not been measured yet: that is the first test in
[docs/TESTING.md](docs/TESTING.md).

## Known issues

- **Pop-in** while driving. The game stops at its own streaming budget (about 221.5 MiB on TU8), and there is no fix
  yet ([docs/POP-IN.md](docs/POP-IN.md)).
- **Indoors and in busy scenes**, below 20 fps at stock clocks.
- **Audio dropouts** when the SD card is busy with streaming and the CPU is saturated.
- More in the [release notes](releases/c8t-final-beta/RELEASE-NOTES.md#known-issues).

## Reporting a problem

Close the game (HOME, then X) and send the `logs/` and `sessioni/` folders and `deko3d.log` from next to the NRO, the
`gta4.toml` you used, the clocks (stock or not) and, if possible, a video. Comparing two builds needs the same save,
route and settings, a warm shader cache and at least two runs each: see [docs/TESTING.md](docs/TESTING.md). Never
attach game files or your shader cache.

## Support

If you want to support the development: **https://buymeacoffee.com/gabryboy12h**

## In italiano

Port per Nintendo Switch di GTA IV (Xbox 360) tramite ricompilazione statica; dalla C8T final beta il codice è
generato dall'eseguibile del **title update 8** (TU8). **Nessun file del gioco è incluso**: serve la propria copia,
estratta personalmente (disco europeo + title update 8, DLC facoltativi). Obiettivo: 23-27 fps stabili a clock
standard, con grafica e gameplay equivalenti alla versione PS3; i risultati in overclock sono sempre separati.

Stato delle build:
- **C8T LTO** (la beta attuale): provata su Switch, 19,2 fps di media in una sessione di 11 minuti a clock standard;
- **C8T PGO**: compilata e controllata sul PC, non ancora provata su Switch;
- **C9-POP, FRANKENSTEIN v1 e v2**: sperimentali, compilate e controllate sul PC, non provate su Switch, non
  pubblicate.

Nessuna delle nuove build è stabile o sostituisce la beta prima dei test sulla console. Hash e dettagli:
[docs/BUILD-STATUS.md](docs/BUILD-STATUS.md).

Problemi noti:
- pop-in in auto: il gioco si ferma al proprio limite di memoria di streaming, ~221,5 MiB su TU8. Non c'è ancora una
  soluzione ([docs/POP-IN.md](docs/POP-IN.md));
- sotto i 20 fps al chiuso e nelle scene affollate;
- audio che salta quando la SD è occupata.

Per segnalare un problema: cartelle `logs/` e `sessioni/`, `deko3d.log`, il `gta4.toml` usato, i clock e, se puoi, un
video ([docs/TESTING.md](docs/TESTING.md)). Non allegare mai file del gioco né la cache shader.

Installazione nella beta ([releases/c8t-final-beta](releases/c8t-final-beta/RELEASE-NOTES.md)), impostazioni in
[docs/CONFIGURATION.md](docs/CONFIGURATION.md), domande frequenti in [docs/FAQ.md](docs/FAQ.md), compilazione in
[docs/BUILDING.md](docs/BUILDING.md). Donazioni: https://buymeacoffee.com/gabryboy12h

## Credits

BigTheftNX-4 by TheGabr0-AI. It builds on the work of many projects and people, listed with their licences in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [NOTICE.md](NOTICE.md). Thank you all.

### Contributors

- **ChanseyIsTheBest**: [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base), the
  foundation of `ultimate/` (base commit and ports in [ultimate/UPSTREAM.md](ultimate/UPSTREAM.md)), and renut-nx /
  sa2-nx, through which reNut (masterspike52) is used with authorisation.
- **Aibex-dre** ([github.com/Aibex-dre](https://github.com/Aibex-dre)), NoFlicker / NoFlicker Plus (GPL-3.0):
  - found and tested the engine option that fixes the flicker of vehicle glass, bus shelters, lamps and shadows
    (`banjo_renut_all_surface_headers`, a port from rehatched-nx);
  - chose the +5 dB volume (here `t4_audio_output_gain_db`) and the audio cache size;
  - made the Nintendo Switch button icons (`switch_icons.t4d`, made by `tools/ultimate/switch_icons.py` from their
    patcher);
  - made the NoFlicker Plus shader package, which `t4_glsl_package` can load from the SD card (not in this repository).
- **StevensND** and contributors: [nfsmw-nx](https://github.com/StevensND/nfsmw-nx), the source of the SDK's Horizon
  (Switch) layer, the profiling and PGO method and the toolchain file, through the base
  ([ultimate/THIRD_PARTY_NOTICES.md](ultimate/THIRD_PARTY_NOTICES.md)); deko3d parts of the earlier tree
  ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- **DevZer0D4Y**: the October 2026 performance rounds of the earlier tree:
  - commits `4858a98` and `c2c3200` (2026-10-17), with the merge `cf6bfa7`;
  - CPU sync fast paths, audio and clock options, A/B schedules, `tools/switch-perf`;
  - they are in this project's development history (`docs/switch-port/06-game-boot-plan.md` section 28); the
    `ultimate/` tree that the current betas build from does not contain that code.
- The testers and the community who sent console logs, videos and reports for every beta.
