# Repository layout

```
BigTheftNX-4/
├── README.md, DISCLAIMER.md, NOTICE.md, LICENSE (GPL-3.0), THIRD_PARTY_NOTICES.md, CHANGELOG.md
├── ultimate/                     the port's sources (the "Ultimate Base")
│   ├── app/                      the game application
│   │   ├── src/                  the port's code: CPU hooks and natives (src/cpu), ReNut renderer (src/renut_engine),
│   │   │                         menus, presets, Switch glue
│   │   ├── config/               the code generator's function lists (gta4_tu8_gaps.toml ...) and hot-code lists
│   │   ├── gta4_switch_defaults.toml   the settings compiled into the NRO (gta4.toml on the SD card wins)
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
│   │   └── run_analysis/         console log readers (session_summary.py, drawlog_flicker.py, profile_fps.py ...)
│   └── regress/                  the regression suite (run_all.py) and the settings check (config_check.py)
├── docs/
│   ├── BUILD-STATUS.md, TESTING.md, CONFIGURATION.md, POP-IN.md, FAQ.md
│   ├── BUILDING.md, BENCHMARKS.md, OPTIMIZATION-LOG.md, FOLDER-STRUCTURE.md
│   └── switch-port/              the development notes, one per cycle (20 = base migration ... 32 = U53)
└── releases/
    ├── beta1/, beta2/            release notes (beta 1 also its test checklist)
    └── c8t-final-beta/           release notes of the C8T final beta (binaries are never in git)
```

On the microSD, for the C8T beta:

```
sdmc:/switch/theft4-c8t/
├── theft4-c8t.nro, gta4.toml
├── update/                       your title update 8 files (default.xex, update.img, data/, shaders/, text/)
├── dlc/                          your episode DLC packages (optional)
├── game_root/                    your disc files (or once in sdmc:/switch/theft4/game/)
├── switch_icons.t4d              optional: the Switch button icons, made from your own xbox360.rpf
├── the shader cache files        made on the console at the first start; keep them for yourself
├── deko3d.log, logs/             the last launch's logs (rex/, renut_*.log ...)
└── sessioni/NNNN/                earlier launches' logs
```

Beta 1 and beta 2 used `sdmc:/switch/theft4-ultimate/` and the European executable. A `pgogen` NRO also writes its
training profile (`pgo/`).
