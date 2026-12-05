# Theft4-NX U46: the PGO build after session 1's training (docs/switch-port/22 section 34). Run from the repository root:
#   powershell -ExecutionPolicy Bypass -File tools\ultimate\run_packages\u46\finish_u46_pgo.ps1
# 1. tools/ultimate/run_analysis/pgo_training_check.py on out\console-runs\u46\PGO_TRAINING\logs: stops unless OK (the U45
#    rule: a profile is merged only if the training played at stock clocks without long stalls). The U45 profile is
#    never used for U46 (another codegen: gcov-tool would drop most functions).
# 2. ultimate\pgo-inplace (U45's merged profile) RENAMED to ultimate\pgo-inplace-u45 (nothing deleted), the stream merged
#    into a new ultimate\pgo-inplace (ultimate/tools/pgo_merge.py, --gen-build the training ELF: no older stream), the
#    result copied to ultimate\pgo-u46-trn (THEFT4_PGO_DIR of the build).
# 3. build_switch.bat pgo (LTO + PGO), label u46, NRO "Theft4-NX U46 - PGO"; log out\u46\build-pgo.log.
# 4. package_switch.py into out\console-runs\u46pgo-base with the U46 DKSH cache.
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..\..")).Path
Set-Location $repo
$py = "D:\Python\python.exe"
$train = Join-Path $repo "out\console-runs\u46\PGO_TRAINING"
& $py tools\ultimate\run_analysis\pgo_training_check.py (Join-Path $train "logs")
if ($LASTEXITCODE -ne 0) { throw "pgo_training_check: the training is not usable; nothing merged (see section 34)" }
if (-not (Get-ChildItem (Join-Path $train "pgo") -Filter *.stream -ErrorAction SilentlyContinue)) { throw "no .stream in $train\pgo" }
$inplace = Join-Path $repo "ultimate\pgo-inplace"
$old = Join-Path $repo "ultimate\pgo-inplace-u45"
if (Test-Path $old) { throw "$old exists already: look before merging (nothing changed)" }
if (Test-Path (Join-Path $repo "ultimate\pgo-u46-trn")) { throw "ultimate\pgo-u46-trn exists already (nothing changed)" }
Rename-Item $inplace "pgo-inplace-u45"
New-Item -ItemType Directory $inplace | Out-Null
& $py ultimate\tools\pgo_merge.py (Join-Path $train "pgo") $inplace --gen-build (Join-Path $repo "out\console-runs\u46\elf-T\theft4-ultimate.elf")
if ($LASTEXITCODE -ne 0) { throw "pgo_merge failed" }
Copy-Item -Recurse $inplace (Join-Path $repo "ultimate\pgo-u46-trn")
$bat = Join-Path $env:TEMP "theft4_build46pgo.bat"
Set-Content -Encoding ascii $bat ("@echo off`r`nset `"THEFT4_VS_ROOT=D:\Microsoft Visual Studio`"`r`nset `"THEFT4_PYTHON=$py`"`r`n" +
  "set `"THEFT4_SWITCH_JOBS=1`"`r`nset `"THEFT4_BUILD_LABEL=u46`"`r`nset `"THEFT4_NRO_NAME=Theft4-NX U46 - PGO`"`r`n" +
  "set `"THEFT4_PGO_DIR=$repo\ultimate\pgo-u46-trn`"`r`n" +
  "call $repo\tools\ultimate\build_switch.bat pgo -- -k 0 > $repo\out\u46\build-pgo.log 2>&1`r`nexit /b %ERRORLEVEL%`r`n")
& cmd.exe /d /c $bat
if ($LASTEXITCODE -ne 0) { throw "the PGO build failed: out\u46\build-pgo.log" }
& $py tools\ultimate\package_switch.py --build ultimate\app\out\switch-pgo --out out\console-runs\u46pgo-base `
    --cache out\u46\dksh\deko3d_shaders.bin --dksh-manifest out\u46\dksh\manifest.json
if ($LASTEXITCODE -ne 0) { throw "package_switch failed (a commit after the build? then --allow-dirty with the reason)" }
"U46 PGO: out\console-runs\u46pgo-base"
