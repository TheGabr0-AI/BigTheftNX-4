# Building the NRO

The build runs on Windows. It needs **your own dump of the game**: the C++ code is generated from your
`default.xex`, the audio natives and the shader package from your files. None of that is in this repository, and
none of it may be committed (`.gitignore` refuses the usual names).

## 1. Tools

| Tool | Used for |
|---|---|
| [devkitPro](https://devkitpro.org/wiki/Getting_Started) with devkitA64, libnx (deko3d) and the portlibs `switch-zstd`, `switch-zlib` | the Switch compiler and libraries (default path `C:/devkitPro`) |
| Visual Studio 2022 Build Tools (C++), with its CMake and Ninja | the PC tools (code generator, shader tools) |
| Python 3.12+ with Pillow | the build and packaging scripts |
| Git | the sources |

`tools/ultimate/env.bat` holds the paths (`THEFT4_VS_ROOT`, `THEFT4_PYTHON`, `THEFT4_DEVKITPRO`); edit it once for
your machine.

## 2. Your game files

Put your dump of the European Xbox 360 release in `ultimate/app/assets/` (`default.xex`, `common.rpf`,
`xbox360.rpf`, `audio.rpf`, `common/`, `xbox360/`). Check the executable first: the generated code matches one exact
file.

```
certutil -hashfile ultimate\app\assets\default.xex SHA256
74d480d29b513793938b602e0db0b0885a19b102194da71a70db443648b18c9a
```

## 3. Generate, then build

From the repository's root, in a plain `cmd` window (one build at a time: the generated files need a lot of memory,
16 GB of RAM is the tested minimum):

```bat
powershell -File tools\ultimate\fetch_sdk_thirdparty.ps1 :: the SDK's libraries (~350 MB, not in git) and DXC, from pinned commits
tools\ultimate\build_generator.bat            :: the PPC -> C++ code generator (a PC tool)
powershell -File tools\ultimate\regenerate.ps1 :: game code into ultimate\app\generated, audio natives (from YOUR xex)
tools\ultimate\build_deko3d_tools.bat          :: uam and SPIRV-Cross for the host shaders
ultimate\tools\build_glslang.bat
powershell -File ultimate\tools\switch_shaders.ps1 :: the shader package from YOUR game files
tools\ultimate\build_switch.bat lto            :: the NRO: ultimate\app\out\switch-lto\
```

Flavours of `build_switch.bat`:

| flavour | what it makes |
|---|---|
| `everyday` | a quick build without LTO |
| `lto` | the release options (LTO), the reference for measurements |
| `pgogen` | an instrumented NRO for profile training (slow: never a measurement) |
| `pgo` | `lto` plus the profile from `pgogen` (the release builds) |

Every build stamps the commit into its log (`-dirty` when tracked files have local changes), and the NRO carries the
project's own icon (`ultimate/app/icon/switch_icon.jpg`, drawn by `tools/ultimate/make_switch_icon.py`).

## 4. Profile-guided build (PGO)

1. `tools\ultimate\build_switch.bat pgogen`, then play the training route on the console (about 25 minutes: on foot,
   driving, combat, interiors, crowded streets; never the menu). The profile is written at exit, in
   `sdmc:/switch/theft4-ultimate/pgo/`.
2. Copy that folder to the PC, `ultimate\tools\pgo_merge.py <folder> ultimate\pgo-<name>`, and check it with
   `tools\ultimate\run_analysis\pgo_training_check.py` before using it.
3. `set THEFT4_PGO_DIR=ultimate\pgo-<name>` and `tools\ultimate\build_switch.bat pgo`.

A profile only fits the code it was trained on: after any change to the game code or the hooks, train again. Never
reuse an older profile. How to check that a build used its profile: section 7.

## 5. Package

`tools\ultimate\package_switch.py` collects the NRO, its ELF and map, and a `package.json` with the commit, the
options and the hashes. `tools\ultimate\nro_set_icon.py IN.nro icon.jpg OUT.nro [NAME VERSION]` changes the icon or the
title of an NRO already built without touching its code (a PGO build stays valid).

More detail: `docs/switch-port/20-ultimate-base-migration.md` (the base), `24-u46-preparazione.md` and
`25-u47-salto.md` (PGO cycle), `27-beta1.md` (beta).

## 6. Title update 8 (TU8): the C8T final beta

From the C8T final beta on, `ultimate/` is generated from the **title update 8** executable. Sections 1, 3 (tools),
4 and 5 apply as they are; what changes:

1. **The executable.** `ultimate\app\assets\default.xex` is your title update 8 `default.xex` with the update applied,
   not the disc's:

   ```
   certutil -hashfile ultimate\app\assets\default.xex SHA256
   a6f50cae2c622b5ce2ec50256f30454a17ab9f37e47ae2d525c273bbd22585fc
   ```

   The function lists in `ultimate/app/config/` (including `gta4_tu8_gaps.toml`) and every code-word check in
   `ultimate/app/src/cpu/` are for this file.
2. **The code generator.** `tools\ultimate\regenerate_tu8.ps1` runs `ultimate\codegen-pinned-1203\rexglue.exe`
   (with its `rexruntime.dll`). Build them with `tools\ultimate\build_generator.bat` and copy the two files from
   `ultimate\sdk\out\win-amd64\` there. A separate folder, so that a later PC build cannot replace the DLL under
   the generator.
3. **Generate and build:**

   ```bat
   powershell -ExecutionPolicy Bypass -File tools\ultimate\regenerate_tu8.ps1 -Manifest regen-tu8.txt
   set THEFT4_TU8_COMMIT=<the commit you build>
   tools\ultimate\build_switch_tu8.bat lto
   ```

   `build_switch_tu8.bat` takes the same flavours as `build_switch.bat` (`lto`, `pgogen`, `pgo`). Optional settings:
   - `THEFT4_BUILD_DIR`: a build folder of its own;
   - `THEFT4_PGO_DIR`: the profile folder, for `pgo`.

   The commit is stamped from `THEFT4_TU8_COMMIT`, because the TU8 tree was developed outside a git repository at
   the root.
4. **Shaders.** The C8T NRO's package (`ultimate\app\out\renut_switch`) holds 1429 shaders:
   - the 1370 of the European release, as beta 2's tools translated them;
   - title update 8's 59, translated by the same XenosRecomp from your TU8 files.

   A package regenerated entirely with today's XenosRecomp differs from beta 2's in some shader texts. The first
   start then compiles them on the console.
5. **PGO.** `pgogen` writes its profile to the `pgo-inplace` path compiled into the NRO. Merge the console's streams
   into `ultimate\pgo-inplace` (`ultimate\tools\pgo_merge.py`), copy it to `ultimate\pgo-<name>`, and build `pgo`
   with `THEFT4_PGO_DIR` on exactly the same `app\generated` (the same regeneration as the `pgogen` build).
6. **On the SD card**, next to the NRO:
   - `update/`: the title update's files, with `default.xex`;
   - `dlc/`: optional;
   - the disc's files in `game_root/` or in `sdmc:/switch/theft4/game/`.

## 7. Checking that a PGO build used its profile

A `pgo` build can finish without errors and still ignore the profile. The build passes `-Wno-coverage-mismatch` and
`-Wno-missing-profile`, so a log with no profile warnings proves nothing. Three rules:

1. **The same folder path** as the `pgogen` build. GCC finds each object's profile by the object's path: a tree in
   another folder finds no profile, and says nothing.
2. **The same generated code.** `ultimate\app\generated` must be byte for byte the one the `pgogen` build compiled.
   Do not regenerate in between; compare the files' hashes if in doubt.
3. **Check the link map** (`renut.map`, next to the build's `renut.nro`). Count the code sections the profile marked
   as hot:

   ```powershell
   (Select-String -Path renut.map -Pattern '^ \.text\.hot(\.\S*)?(\s|$)').Count
   ```

   | Build | `.text.hot` sections | Size |
   |---|---|---|
   | C8T LTO (no profile) | 1,094 | 2.43 MiB |
   | C8T PGO | 2,955 | 6.93 MiB |

   A PGO build with about as many hot sections as the LTO build did not use its profile.

Only a console A/B at stock clocks shows whether the profile makes the build faster ([TESTING.md](TESTING.md)).
