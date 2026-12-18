# FAQ

**Are the game files included?**
No, and they never will be. You need your own copy of GTA IV for Xbox 360 (European disc) and its title update 8,
dumped by you. See [DISCLAIMER.md](../DISCLAIMER.md).

**Which version of the game do I need?**
The European disc's files plus title update 8, whose `default.xex` must have SHA-256
`a6f50cae2c622b5ce2ec50256f30454a17ab9f37e47ae2d525c273bbd22585fc`. The code is generated from that exact file, so
another region or update does not work.

**Do I need the DLC (The Lost and Damned, The Ballad of Gay Tony)?**
No. They are optional: the loader skips an empty `dlc/` folder. This was read in the code; a session without DLC has
not been run on the console yet.

**How fast is it?**
The C8T beta averaged 19.2 fps (median 16.6) over an 11-minute session at stock clocks. That session also compiled
shaders while playing. Indoors and in busy scenes it drops below 20 fps. The goal is 23-27 fps stable at stock
clocks. Details in [BENCHMARKS.md](BENCHMARKS.md).

**Should I overclock?**
Test at stock clocks first: only stock results count for the project. Overclocked results are welcome, but say so
and keep them separate.

**Why does the first start stutter?**
The first launch of a new NRO compiles the shaders for your console. Later launches use the cache next to the NRO.

**What are LTO and PGO?**
Two ways to build the same code. LTO (link-time optimisation) optimises the whole program when it is linked; the C8T
beta is an LTO build. PGO (profile-guided optimisation) adds a profile, recorded by playing an instrumented build on
the console, so the compiler knows which code runs most. Whether PGO is faster on TU8 has not been measured yet: it is
test 1 in [TESTING.md](TESTING.md). See [BUILD-STATUS.md](BUILD-STATUS.md).

**Why are there objects that appear late (pop-in)?**
The game stops loading at its own streaming budget, then waits for memory to be freed. There is no fix yet, and draw
distance, density or quality will not be lowered to hide it. See [POP-IN.md](POP-IN.md).

**How do I get the Switch button icons?**
Make `switch_icons.t4d` from your own `xbox360.rpf` with `tools/ultimate/switch_icons.py` and put it next to the NRO.
Keep it for yourself: it is made from the game's data. See [CONFIGURATION.md](CONFIGURATION.md).

**How do I show the FPS counter?**
`banjo_show_fps = true` in `gta4.toml`, or the menu row "FPS counter" (L+R+Up), then restart.

**Where are the logs?**
In `logs/` next to the NRO (the last launch) and in `sessioni/` (earlier launches). How to report a problem:
[TESTING.md](TESTING.md).

**How can I support the project?**
https://buymeacoffee.com/gabryboy12h
