# Changelog

## C8T final beta (title update 8)

- The code is generated from the title update 8 executable: its data, its 59 extra shaders and the episodes' DLC.
- Physics fixed on TU8 (the job loop's addresses), flicker fix (Aibex-dre), E0 brightness, +5 dB output.
- Measured on the console at stock clocks: about 19 fps on average over an 11-minute session (LTO, no profile yet).
- Details and known issues: [releases/c8t-final-beta](releases/c8t-final-beta/RELEASE-NOTES.md).

## 0.9.0-beta2 (beta 2)

- See [releases/beta2](releases/beta2/RELEASE-NOTES.md).

## 0.8.0-beta1 (beta 1)

- First public test build: the U47 PGO code (commit `c52e243d209c` of the development repository), measured on the
  console at stock clocks (27.6 fps over 10 s blocks of play, 22-24 fps in the street benchmark).
- The NRO has its own icon and title, so forwarders show a picture (before: libnx's default "?" icon).
- Settings: preset U47off (the GJK NEON path and the distant animation LOD off: no gain shown / visible hopping).

Earlier development cycles (U1-U48): [docs/OPTIMIZATION-LOG.md](docs/OPTIMIZATION-LOG.md) and `docs/switch-port/`.
