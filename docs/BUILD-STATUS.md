# Build status

Last checked: 2026-12-18. Only a session on the console counts as a test. Every other check is named for what was
actually done.

| Status | Meaning |
|---|---|
| **Tested on Switch** | run on the console at stock clocks by the developer; the results come from its logs |
| **Checked on PC** | the build finished (its log ends with `exit 0`), the NRO's hash matches all its copies, and the link map was read. The NRO itself was never run |
| **Not tested on Switch** | no console session yet: nothing is known about its speed or stability |

No build below is called stable. None replaces the C8T LTO beta before the console tests in [TESTING.md](TESTING.md).

## Summary

| Build | NRO SHA-256 | Size (bytes) | Status |
|---|---|---|---|
| C8T LTO (the beta) | `e07942167940a34656f55fc082431bff6e6629d13c20124849dd9b22f0abf845` | 81,735,391 | Tested on Switch |
| C8T PGO | `a78939baac12ba004522667f7195ce4b917bf2fe8e91cda366001f9487e47140` | 81,800,927 | Checked on PC; not tested on Switch |
| C9-POP | `5c7fdc34064458637a8708edb65ecfe27132b924048c182a91787118da2bf66d` | 81,743,583 | Checked on PC; not tested on Switch |
| FRANKENSTEIN v1 | `33c4ba81e417bf034c061dfed87bf2a1beb6a185d81c3329896ffca6a4dca589` | 81,829,599 | Checked on PC; not tested on Switch; replaced by v2 |
| FRANKENSTEIN v2 | `9527ae1db41b2cab11e218b48a713ec359be484324547ad05a67758767ad7255` | 81,829,599 | Checked on PC; not tested on Switch; **the experimental build to test** |

On 2026-12-18 the hashes were computed again on every copy of each NRO: build folder, package and read-only backup.
All copies match.

Only the C8T LTO has a tester package. The other four builds have no public release. C9-POP and FRANKENSTEIN are built
from development branches that are not in this repository yet. Under the GPL-3.0, their source changes must be
published together with any binary that is shared.

## C8T LTO: the current beta

- **Code:** TU8 tree commit `34d952b`, in this repository as commit `34095fd`.
- **Options:** link-time optimisation (LTO), no profile. Built 2026-12-17.
- **Tested on Switch** on 2026-12-17, at stock clocks (CPU 1020 MHz, GPU 460.8 MHz, memory 1331.2 MHz):
  - reference profile 0-REF (the release `gta4.toml`), 650 s: **19.2 fps mean, 16.6 median**;
  - that session also compiled 63 shaders during play, 30 of them blocking (about 1 s each on average). The later
    sessions compiled none. A full-length session with a warm shader cache has not been measured yet;
  - four short diagnostic sessions (about 2 minutes each, one setting each), not comparable with the 650 s one.
- **Release notes:** [releases/c8t-final-beta](../releases/c8t-final-beta/RELEASE-NOTES.md).

## C8T PGO

- **Code:** TU8 `5b5e6f3`, in this repository as commit `b1f6a40`. This is the `ultimate/` folder of this branch. It
  differs from the LTO build's code in one file, `cpu/hot/gta4_gfx_natives.h`, where the native bodies are `static`.
- **Options:** LTO plus a TU8 profile (PGO). The profile was trained on the console with the instrumented build
  (`pgogen`) of the same code. Built 2026-12-18.
- **Checked on PC:**
  - the generated game code is the same as the training build's (1,228 files compared);
  - the profile was applied. The link map has 2,955 `.text.hot` sections (6.93 MiB), against 1,094 (2.43 MiB) in the
    LTO build. [BUILDING.md](BUILDING.md), section 7, explains why the build log alone proves nothing.
- **Not tested on Switch.** It replaces the LTO beta only if it wins test 1 of [TESTING.md](TESTING.md).

## C9-POP

- **Code:** TU8 development branch `c9-pop` (`1ed7b1d`, `be77c03`). Not in this repository yet.
- **What it adds to C8T:**
  - **Streaming tools on TU8.** Some code-word tables of the streaming trace and diagnostics still held words of the
    European executable. On C8T the trace therefore switched itself off. C9-POP has TU8's words, so the trace
    (`t4_stream_trace`), the request-order check (ST5) and the log line on how the game made room work on TU8.
  - **P1**, off by default: `t4_stream_extra_dispatch` (0-3) and `t4_stream_extra_dispatch_ms` (40).
    - In a frame longer than 40 ms, P1 runs the game's own read-start function again, at most N times.
    - It does so only when requests are queued and the game's last release of memory touched only objects off screen.
    - P1 is a measurement of how much the read cadence matters. It is not a pop-in fix: it frees no memory and does
      not change what the game removes.
- **Options:** LTO, no profile, the same generated code as the PGO build. Built 2026-12-17.
- **Checked on PC:** build log and hashes. Each of the 10 new TU8 code words was decoded on the TU8 executable: the
  same calls and addresses as the C++ uses.
- **Not tested on Switch.**

## FRANKENSTEIN v1 and v2

- **Code:** TU8 development branch `frankenstein` (v1 `56be0a6`, v2 `4d60688`). Not in this repository yet.
- **What they are:** the C8T PGO code plus the following, built with the same TU8 profile:
  - C9-POP's streaming tools and P1 (off by default);
  - a fix of a misleading log line ("No config file" printed after the file was loaded);
  - in v2 only, the fix of the native verifier (below).
- **v2 also turns on a GCC link-layout option** (`-fipa-reorder-for-locality`). The link map shows that it changed
  nothing:
  - v1 and v2 have the same 502 link partitions and the same order of all 82,539 code sections;
  - the only function of a different size is the verifier's compare function, 12 bytes longer.
- **v1 is not a test candidate.** It still has the old verifier, so its native check reports false differences.
  Every console test uses v2 only.
- **Profile check (PC):** the generated code is the same as the training build's (1,228 files), and the map has 2,954
  `.text.hot` sections (6.93 MiB).
- **Not tested on Switch.**

### The eight test profiles

Each profile is the release `gta4.toml` (C8T 0-REF) with only the keys below changed. A script checks that nothing
else differs.

| Profile | Keys changed from 0-REF | Purpose |
|---|---|---|
| 0-REF | none; it writes `t4_stream_extra_dispatch = 0` and `t4_stream_trace = false` (their defaults) | the reference |
| 1-PT2 | `t4_stream_trace = true` | the streaming trace (diagnostic) |
| 2-P1 | `t4_stream_extra_dispatch = 2`, `t4_stream_extra_dispatch_ms = 40` | P1 alone |
| 3-NATV | all 22 `t4_gfx_*` natives and `t4_gfx_verify = true` | the native check on the console. Slow: never a performance run |
| 4-NAT | the 18 natives that passed both PC checks (below) | the natives alone |
| 5-LZX | `lzx_fast_match_copy = true` | the 8-byte LZX match copy alone |
| 6-FULL | 2-P1 + 4-NAT + 5-LZX (21 keys) | all combined. No memory predictor, no thread or scheduling change |
| 7-PF | `renut_prefetch_rules = true` (the 11 predictor rules of C8T) | the predictor alone; never part of 6-FULL |

## The render-thread natives (`t4_gfx_*`)

There are 22 hand-written native versions of game functions that run on the render thread. Each has a key named after
its address, and all are off by default and in 0-REF. `t4_gfx_verify = true` runs each native and the recompiled
original side by side and compares the results.

**PC check** (the TU8 PC build, verifier fixed, 2026-12-18):
- **19 natives compared, 0 differences.** Each one was compared on 65,536 to 4,194,304 calls: memory, stack pointer,
  argument registers, the return register and the saved registers.
- 3 natives were not compared. The PC build's own guard on native copies had switched them off first, because they
  leave a different link register: `828CC1A0`, `82A44B78`, `828CC298`.
- `828BD250` passed the verifier. The guard flagged one byte in a stack frame that had already been released.
- The 18 natives that pass both checks are the ones that 4-NAT and 6-FULL turn on:

  `828D41A8 828C8588 828E0048 828C8DB0 828C8E80 828E7000 828BFC00 828C6620 828C42F0 828D4268 828C4310 828E0348
  828E0360 828DFF00 828DFF28 828BEA58 828BEAA8 828E57B0`

**What this does not prove.**
- The PC result is not a result on the Switch. The Switch build compiles the natives for ARM, and the guard exists only
  in PC builds.
- The 3-NATV profile runs the verifier on the console. It has not been run yet.
- No speed gain from these natives has been measured; on the European builds none was measurable.

**Known issue in this repository's source.** The verifier in `ultimate/app/src/cpu/gta4_gfx_natives.cpp` reads the
guest registers from the wrong base. It never compares r3, and it reports false differences (seen on LR and r11).
- It only matters with `t4_gfx_verify = true`, which is off by default and in every release profile.
- The fix is in the FRANKENSTEIN v2 source, not in this branch: this branch must stay the exact source of the C8T
  builds.
