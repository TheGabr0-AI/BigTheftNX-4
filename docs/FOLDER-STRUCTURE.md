# Repository layout

```
BigTheftNX-4/
├── README.md, DISCLAIMER.md, NOTICE.md, LICENSE (GPL-3.0), THIRD_PARTY_NOTICES.md, CHANGELOG.md
├── ultimate/                     the port's sources (the "Ultimate Base")
│   ├── app/                      the game application
│   │   ├── src/                  the port's code: CPU hooks and natives (src/cpu), ReNut renderer (src/renut_engine),
│   │   │                         menus, presets, Switch glue
│   │   ├── config/               built-in settings (gta4.toml defaults)
│   │   ├── icon/                 switch_icon.jpg (our own drawing, the NRO's icon)
│   │   ├── thirdparty/           plume, uam, reblue-XenosRecomp, ImGui ... (THIRD_PARTY_NOTICES.md)
│   │   ├── generated/            NOT IN GIT: the C++ generated from YOUR default.xex
│   │   └── assets/               NOT IN GIT: YOUR game files, for the build
│   ├── sdk/                      the rexglue runtime (kernel, memory, audio, input, logging) with the Switch back end
│   ├── tools/                    code generator, PGO merge, shader package scripts, devkitA64 toolchain file
│   └── shaders/                  the shader translator (XenosRecomp)
├── tools/
│   ├── ultimate/                 build, packaging and analysis scripts (build_switch.bat, package_switch.py,
│   │   │                         nro_set_icon.py, raccogli_sessioni.ps1 ...)
│   │   ├── run_analysis/         console log readers (session_summary.py, drawlog_flicker.py, profile_fps.py ...)
│   │   └── run_packages/         one folder per test cycle: how each console package was made
│   └── regress/                  the regression suite (run_all.py) and the settings check (config_check.py)
├── docs/
│   ├── BUILDING.md, BENCHMARKS.md, OPTIMIZATION-LOG.md, FOLDER-STRUCTURE.md
│   └── switch-port/              the development notes, one per cycle (20 = base migration ... 27 = beta 1)
└── releases/
    └── beta1/                    release notes, test checklist and hashes of the beta (binaries go to GitHub Releases)
```

On the microSD:

```
sdmc:/switch/theft4-ultimate/
├── theft4-ultimate.nro, gta4.toml
├── game_root/                    your game files
├── deko3d_shaders.bin(.idx), pipeline_list.bin, deko3d_variants.txt   the shader cache (made on the console)
├── logs/                         the last launch's logs (rex/, renut_*.log, bench/)
├── sessioni/NNNN/                earlier launches' logs (from U48's NROs on)
└── pgo/                          training profiles (pgogen NROs only)
```
