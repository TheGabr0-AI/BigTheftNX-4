# Changelog

## Not released (2026-12-18)

None of these is tested on the console. Hashes and details: [docs/BUILD-STATUS.md](docs/BUILD-STATUS.md).

- **C8T PGO:** the C8T code (this repository's `b1f6a40`) with a TU8 profile trained on the console. Checked on PC:
  the profile is applied. A candidate to replace the LTO beta, if it wins the console A/B
  ([docs/TESTING.md](docs/TESTING.md)).
- **C9-POP** (experimental):
  - the streaming trace and diagnostics read TU8's code words (in C8T some still had the European executable's);
  - P1, an extra read start in slow frames (`t4_stream_extra_dispatch`, off by default).
- **FRANKENSTEIN v1 and v2** (experimental): C8T PGO plus C9-POP's changes, built with the same profile. v2 also fixes
  the render-thread native verifier; only v2 is to be tested. The 18 natives that passed the PC check can be turned on
  by profile.
- The source of C9-POP and FRANKENSTEIN is on development branches, not in this repository yet.
- Documentation:
  - new pages [BUILD-STATUS](docs/BUILD-STATUS.md), [TESTING](docs/TESTING.md), [POP-IN](docs/POP-IN.md),
    [CONFIGURATION](docs/CONFIGURATION.md) and [FAQ](docs/FAQ.md);
  - the PGO checks in [BUILDING](docs/BUILDING.md) section 7.
- **Correction:** the C8T reference session (19.2 fps mean) compiled 63 shaders while playing, 30 of them blocking.
  A run with a warm shader cache has not been measured yet.

## C8T final beta (title update 8)

- The code is generated from the title update 8 executable: its data, its 59 extra shaders and the episodes' DLC.
- Physics fixed on TU8 (the job loop's addresses), flicker fix (Aibex-dre), E0 brightness, +5 dB output.
- Measured on the console at stock clocks: 19.2 fps mean (16.6 median) over an 11-minute session (LTO, no profile).
  That session compiled 63 shaders while playing.
- Details and known issues: [releases/c8t-final-beta](releases/c8t-final-beta/RELEASE-NOTES.md).

## 0.9.0-beta2 (beta 2)

- See [releases/beta2](releases/beta2/RELEASE-NOTES.md).

## 0.8.0-beta1 (beta 1)

- First public test build: the U47 PGO code (commit `c52e243d209c` of the development repository), measured on the
  console at stock clocks (27.6 fps over 10 s blocks of play, 22-24 fps in the street benchmark).
- The NRO has its own icon and title, so forwarders show a picture (before: libnx's default "?" icon).
- Settings: preset U47off (the GJK NEON path and the distant animation LOD off: no gain shown / visible hopping).

Earlier development cycles (U1-U48): [docs/OPTIMIZATION-LOG.md](docs/OPTIMIZATION-LOG.md) and `docs/switch-port/`.
