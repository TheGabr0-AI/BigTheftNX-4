# Theft4-NX U47: the PGO build after session 1's training (docs/switch-port/25). From the repository root:
#   powershell -ExecutionPolicy Bypass -File tools\ultimate\run_packages\u47\finish_u47_pgo.ps1 [-Logs <dir>] [-Pgo <dir>]
# (defaults: out\console-runs\u47\PGO_TRAINING\logs and ...\pgo; the U46 session showed the user may copy them as
# logs-U47-addestramento / pgo-U47: pass those).
# 1. pgo_training_check.py on the logs: stops unless OK. No older profile (U45, U46) is ever used for U47.
# 2. ultimate\pgo-inplace (U46's merged profile) RENAMED to ultimate\pgo-inplace-u46 (nothing deleted), the stream
#    merged into a new ultimate\pgo-inplace (--gen-build the training ELF), copied to ultimate\pgo-u47-trn.
# 3. build_switch.bat pgo, label u47, NRO "Theft4-NX U47 - PGO"; log out\u47\build-pgo.log.
# 4. package_switch.py into out\console-runs\u47pgo-base with the U46 DKSH cache (same shaders).
param([string]$Logs = "", [string]$Pgo = "")
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..\..")).Path
Set-Location $repo
$py = "D:\Python\python.exe"
$train = Join-Path $repo "out\console-runs\u47\PGO_TRAINING"
if (-not $Logs) { $Logs = Join-Path $train "logs" }
if (-not $Pgo) { $Pgo = Join-Path $train "pgo" }
& $py tools\ultimate\run_analysis\pgo_training_check.py $Logs
if ($LASTEXITCODE -ne 0) { throw "pgo_training_check: the training is not usable; nothing merged (doc 25)" }
if (-not (Get-ChildItem $Pgo -Filter *.stream -ErrorAction SilentlyContinue)) { throw "no .stream in $Pgo" }
$inplace = Join-Path $repo "ultimate\pgo-inplace"
$old = Join-Path $repo "ultimate\pgo-inplace-u46"
if (Test-Path $old) { throw "$old exists already: look before merging (nothing changed)" }
if (Test-Path (Join-Path $repo "ultimate\pgo-u47-trn")) { throw "ultimate\pgo-u47-trn exists already (nothing changed)" }
Rename-Item $inplace "pgo-inplace-u46"
New-Item -ItemType Directory $inplace | Out-Null
& $py ultimate\tools\pgo_merge.py $Pgo $inplace --gen-build (Join-Path $repo "out\console-runs\u47\elf-T\theft4-ultimate.elf")
if ($LASTEXITCODE -ne 0) { throw "pgo_merge failed" }
Copy-Item -Recurse $inplace (Join-Path $repo "ultimate\pgo-u47-trn")
$bat = Join-Path $env:TEMP "theft4_build47pgo.bat"
Set-Content -Encoding ascii $bat ("@echo off`r`nset `"THEFT4_VS_ROOT=D:\Microsoft Visual Studio`"`r`nset `"THEFT4_PYTHON=$py`"`r`n" +
  "set `"THEFT4_SWITCH_JOBS=1`"`r`nset `"THEFT4_BUILD_LABEL=u47`"`r`nset `"THEFT4_NRO_NAME=Theft4-NX U47 - PGO`"`r`n" +
  "set `"THEFT4_PGO_DIR=$repo\ultimate\pgo-u47-trn`"`r`n" +
  "call $repo\tools\ultimate\build_switch.bat pgo -- -k 0 > $repo\out\u47\build-pgo.log 2>&1`r`nexit /b %ERRORLEVEL%`r`n")
& cmd.exe /d /c $bat
if ($LASTEXITCODE -ne 0) { throw "the PGO build failed: out\u47\build-pgo.log" }
& $py tools\ultimate\package_switch.py --build ultimate\app\out\switch-pgo --out out\console-runs\u47pgo-base `
    --cache out\u46\dksh\deko3d_shaders.bin --dksh-manifest out\u46\dksh\manifest.json
if ($LASTEXITCODE -ne 0) { throw "package_switch failed (a commit after the build? then --allow-dirty with the reason)" }
"U47 PGO: out\console-runs\u47pgo-base"
