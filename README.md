# BigTheftNX-4

A Nintendo Switch port of **Grand Theft Auto IV** (Xbox 360, European release) by static recompilation: the game's
PowerPC code is translated to C++ and built as a homebrew NRO, with a Direct3D-level renderer (ReNut) drawing through
deko3d, the Switch's native GPU API.

> **No game files are included, and none will ever be.** You need your own legally obtained copy of the game, dumped
> by you. This is an unofficial fan project, not affiliated with or endorsed by Rockstar Games, Take-Two Interactive
> or Nintendo. See [DISCLAIMER.md](DISCLAIMER.md).

**Status: beta 2 (private test build).** Playable at stock clocks with the original population and traffic; performance and
graphics work continues. Goal: 23-27 fps stable at **stock clocks** (CPU 1020 MHz, GPU 460.8 MHz, memory 1331.2 MHz),
with visuals and gameplay equivalent to the PS3 version. Overclocked results are always reported separately.

| | |
|---|---|
| Latest beta | [releases/beta2](releases/beta2/RELEASE-NOTES.md) (previous: [beta1](releases/beta1/RELEASE-NOTES.md)) |
| Build the NRO | [docs/BUILDING.md](docs/BUILDING.md) |
| Repository layout | [docs/FOLDER-STRUCTURE.md](docs/FOLDER-STRUCTURE.md) |
| Benchmarks (stock and OC) | [docs/BENCHMARKS.md](docs/BENCHMARKS.md) |
| Optimisation log | [docs/OPTIMIZATION-LOG.md](docs/OPTIMIZATION-LOG.md) |
| Development notes (per cycle) | [docs/switch-port/](docs/switch-port/) |
| Licence and attribution | [LICENSE](LICENSE) (GPL-3.0), [NOTICE.md](NOTICE.md), [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) |

## Requirements

- A Nintendo Switch able to run homebrew (Atmosphère), launched in title mode (hbmenu over a game, holding R) or
  through a forwarder: the game needs the full application memory.
- Your own dump of **GTA IV for Xbox 360, European release**: the code is generated from one exact `default.xex`
  (11,841,536 bytes, SHA-256 `74d480d29b513793938b602e0db0b0885a19b102194da71a70db443648b18c9a`), without the
  title update (`default.xexp`).
- About 7 GB free on the microSD for the game files (6.5 GB) and the shader cache (~60 MB).

## Install a release

1. Copy `switch/theft4-ultimate/theft4-ultimate.nro` and `gta4.toml` to `sdmc:/switch/theft4-ultimate/`.
2. Copy your extracted game (`default.xex`, `common.rpf`, `xbox360.rpf`, `audio.rpf`, `common/`, `xbox360/`) to
   `sdmc:/switch/theft4-ultimate/game_root/`.
3. Start it from hbmenu in title mode, or make a forwarder: the NRO carries its own 256x256 icon and title.

The first start compiles the shaders for this console and stutters for a few minutes; later starts use the cache
next to the NRO. Logs for bug reports are written to `sdmc:/switch/theft4-ultimate/logs/`.

## Support

If you want to support the development: **https://buymeacoffee.com/gabryboy12h**

## In italiano

Port per Nintendo Switch di GTA IV (versione europea Xbox 360) tramite ricompilazione statica. **Nessun file del gioco
è incluso**: serve la propria copia, estratta personalmente. Obiettivo: 23-27 fps stabili a clock standard, con
grafica e gameplay equivalenti alla versione PS3; i risultati in overclock sono sempre separati. Istruzioni di
installazione nella beta ([releases/beta2](releases/beta2/RELEASE-NOTES.md)), compilazione in
[docs/BUILDING.md](docs/BUILDING.md). Donazioni: https://buymeacoffee.com/gabryboy12h

## Credits

BigTheftNX-4 by TheGabr0-AI. It builds on the work of many projects and people, listed with their licences in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and [NOTICE.md](NOTICE.md). Thank you all.
