# Benchmarks

Console: Nintendo Switch (Erista), handheld, 720p with dynamic resolution 540-720p, original population and traffic
(100 %), no graphics effect turned off. **Stock** = CPU 1020 MHz, GPU 460.8 MHz, memory 1331.2 MHz. Overclocked
results are a separate table and never count towards the goal.

Measures: "play" = mean of the 10 s blocks of normal play in `rex_profile.log`; "bench" = the automatic 45 s segments
on the same street walk (`logs/bench/seg_*.txt`). Two launches of the same NRO differ by 1-3 %; differences below that
are not proven.

## Stock clocks

| session | build | play fps (worst 10 s) | bench fps per segment | notes |
|---|---|---|---|---|
| U48 launch 3 | U47 PGO `c52e243d` (= beta 1) | 27.6 (17.9) | 24.2, 21.2*, 22.4 | *segment with GJ1 on; freezes only at the first load |
| U48 launch 2 | U46 PGO `a4efeb3e` | 23.7 (16.4) | 19.1, 19.9, 22.9 | no stall |
| U48 launch 1 | U45 PGO `bed4956e` | 11.0 (1.9) | 1.7, 10.8, 9.6 | INVALID: run with a newer shader cache (340 compiles while playing) |
| U45 session 2 | U45 PGO | 22.8 (18.8) | street 20.5 | its own cache |

## Overclocked (separate)

| session | build | clocks CPU / GPU / memory | play fps (worst 10 %) |
|---|---|---|---|
| U47 "GIOCARE-U46" | U46 PGO | 1785 / 768 / 1600 | 30.0 (26.5) |
| U47 "GIOCARE-U46" | U46 PGO | 1785 / 460.8 / 1331.2 (CPU only) | 25.4 (23.4) |

Sources: `docs/switch-port/26-u48.md` (26.1) and `27-beta1.md` (27.1); the raw logs stay on the developer's machine.

U48 launches 1-3 were played on 2026-12-05.
