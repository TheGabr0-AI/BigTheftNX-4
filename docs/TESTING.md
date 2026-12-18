# Testing a build on the console

The steps below are how a build is compared with another one. Only sessions on a real Switch at stock clocks count.
A PC run, an emulator or an overclocked console never proves a gain or a regression. Overclocked results are reported
separately and never count towards the goal.

**Nothing in this file is a result.** The planned tests below have not been run yet. Their outcome is unknown until the
console logs exist. The builds and their hashes are in [BUILD-STATUS.md](BUILD-STATUS.md).

## Conditions for a comparable run

- **Stock clocks:** CPU 1020 MHz, GPU 460.8 MHz, memory 1331.2 MHz. No overclock profile for the title.
- **The same for every build:** the same save, the same route and the same start (place, time of day, weather if
  possible), the same mode (handheld or docked) and the same `gta4.toml`. Only the build or the one key under test
  changes. Write the route down so that each run repeats it.
- **A warm shader cache.** The first launch of a new NRO compiles shaders and stutters, so play the whole route once
  before measuring. A run that compiled shaders while playing is not comparable: the C8T reference session did,
  63 times.
- **At least two runs per build**, ideally in turns (A, B, A, B). Two launches of the same NRO differ by 1-3 %, so a
  smaller difference is not proven.
- **Check the build first:** `verifica_hash.ps1` (or `SHA256SUMS.txt`) in the package must match the hash in
  [BUILD-STATUS.md](BUILD-STATUS.md).

## What to record

| What | Where |
|---|---|
| Build hash and profile name | the package's `BUILD-ID.txt`; the toml you used |
| fps: mean, median and the worst 10 s | `logs/rex/rex_profile.log` (one block every 10 s) |
| Frame time and stutter: long frames, hitches, shader compiles | the logs, plus a note of when you saw a hitch |
| Audio: dropouts, crackle, missing sounds | a note with the time and the place |
| Pop-in: what appeared late, where, at what speed | a video, or the time and place |
| Stability: crashes, freezes, the game stopping at start | what you were doing; the logs of that launch |
| Clocks and mode | stock or not; handheld or docked |

## Test order

Each step starts only after the one before it. The profiles are described in [BUILD-STATUS.md](BUILD-STATUS.md).

1. **C8T LTO 0-REF against C8T PGO 0-REF.** Stock clocks, the same route. Does the TU8 profile make the build
   faster? The PGO build replaces the LTO beta only if it is faster and shows no new problem.
2. **FRANKENSTEIN v2 0-REF against C8T PGO 0-REF.** These two should perform the same: FRANKENSTEIN's additions are
   off in 0-REF. A difference beyond the 1-3 % noise is a finding to investigate first. This run also gives the first
   TU8 log of how the game makes room in its streaming memory ([POP-IN.md](POP-IN.md)).
3. **FRANKENSTEIN v2 3-NATV.** It runs the native verifier on the console. Look for `[gfx] DIFFERENCE` lines in the
   log. The profile is slow by design: it is a correctness check, never a performance run.
4. **One change at a time**, each against FRANKENSTEIN v2 0-REF:
   - 4-NAT (the 18 natives), only if 3-NATV showed no difference;
   - 2-P1 (the extra streaming dispatch);
   - 5-LZX (the 8-byte LZX copy).
5. **6-FULL (all combined)** only after each change in step 4 showed no regression on its own.

FRANKENSTEIN v1 is not tested: v2 replaces it.

## Reporting a result or a problem

After the session, close the game (HOME, then X) and send:
- the NRO folder's `logs/` and `sessioni/` and `deko3d.log`, zipped;
- the `gta4.toml` you used, and the build's hash or `BUILD-ID.txt`;
- the notes from the table above: route, clocks, mode, times of hitches and pop-in, a video if possible;
- for a regression: the two builds or profiles compared and how many runs of each.

Use this repository's GitHub issues, or the channel where you received the build. Never attach game files, your
shader cache or `switch_icons.t4d`: they contain data from the game.
