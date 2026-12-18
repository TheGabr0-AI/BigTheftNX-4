# Theft4-NX: one full generation of ultimate/app/generated from nothing (docs/switch-port/20, U3/U4):
# the folder is deleted first (no partial output reused), then the code generator, then tools/post_codegen.py in full,
# then tools/ultimate/generation_manifest.py. Each step's end is checked; the run stops at the first failure.
#
#   powershell -ExecutionPolicy Bypass -File tools/ultimate/regenerate.ps1 -Manifest <out.json> [-MinFreeGB 6]
#
# Needs THEFT4_PYTHON (a Windows python.exe with xxhash). The passes' switches are the ones tools/ultimate/env.bat sets.
param(
    [Parameter(Mandatory = $true)][string]$Manifest,
    [double]$MinFreeGB = 6
)
$ErrorActionPreference = "Stop"
$Repo = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$Ult = Join-Path $Repo "ultimate"
$Gen = Join-Path $Ult "app\generated"
$Logs = Join-Path $Ult "out\regen"
if (-not $env:THEFT4_PYTHON) { throw "set THEFT4_PYTHON" }

$os = Get-CimInstance Win32_OperatingSystem
$free = $os.FreePhysicalMemory / 1MB
if ($free -lt $MinFreeGB) { throw ("only {0:N1} GB of RAM free (less than {1} GB): not starting" -f $free, $MinFreeGB) }
Write-Host ("regenerate: {0:N1} GB RAM free" -f $free)

# The same switches as tools/ultimate/env.bat (GTA IV's calling-convention census).
$env:SASRT_REG_LIVENESS_EXIT_ABI = "0"
$env:REXSDK_DIR = Join-Path $Ult "sdk"
$env:REXGLUE_DUMP_IMAGE = Join-Path $Ult "out\renut_image.bin"

# C7T (2026-12-16): the previous regeneration's logs kept, renamed (they were deleted: the census's of 2026-12-15 23:08 were).
if (Test-Path $Logs) { Rename-Item $Logs ("regen-before-" + (Get-Date -Format "yyyyMMdd-HHmmss")) }
New-Item -ItemType Directory -Force $Logs | Out-Null
# The switches the passes read, for the manifest (generation_manifest.py reads this file, not its own environment).
Get-ChildItem env: | Where-Object { $_.Name -match '^(SASRT_|BANJO_|BLUR_|REX_)' } | Sort-Object Name |
    ForEach-Object { "$($_.Name)=$($_.Value)" } | Set-Content -Encoding ascii (Join-Path $Logs "environment.txt")
if (Test-Path $Gen) { Rename-Item $Gen ("generated-before-" + (Get-Date -Format "yyyyMMdd-HHmmss")) }  # C6-TU8: kept, not deleted
if (Test-Path $Gen) { throw "could not delete $Gen" }
Write-Host "regenerate: generated/ deleted"

$t0 = Get-Date
# C7T: the pinned generator (codegen-pinned-1203\README.txt): the PC builds write into sdk\out\win-amd64, rexglue.exe's DLL folder.
$Rexglue = Join-Path $Ult "codegen-pinned-1203\rexglue.exe"
if (-not (Test-Path $Rexglue)) { throw "no pinned code generator at $Rexglue" }
Write-Host "regenerate: code generator $Rexglue"
& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Ult "tools\codegen.ps1") -Rexglue $Rexglue -Log (Join-Path $Logs "codegen.log") | Out-Null
$code = $LASTEXITCODE
$summary = Select-String -Path (Join-Path $Logs "codegen.log") -Pattern "Codegen summary:" | Select-Object -Last 1
if ($code -ne 0 -or -not $summary) { throw "codegen failed (exit $code)" }
Write-Host ("regenerate: codegen done in {0:N0} s: {1}" -f ((Get-Date) - $t0).TotalSeconds, $summary.Line.Trim())

# C7T (the memory predictor, docs/memory-predictor.md step 2): THEFT4_KEEP_RAW = a new folder that gets the code generator's
# output before post_codegen (RAW; the census and the rule search need it next to the final GEN). Never an existing folder.
if ($env:THEFT4_KEEP_RAW) {
    if (Test-Path $env:THEFT4_KEEP_RAW) { throw "THEFT4_KEEP_RAW: $($env:THEFT4_KEEP_RAW) exists already" }
    Copy-Item -Path $Gen -Destination $env:THEFT4_KEEP_RAW -Recurse
    Write-Host "regenerate: the raw generated code kept in $($env:THEFT4_KEEP_RAW)"
}

$t1 = Get-Date
Push-Location $Ult
try {
    $ErrorActionPreference = "Continue"
    & $env:THEFT4_PYTHON tools/post_codegen.py *> (Join-Path $Logs "post_codegen.log")
    $code = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
} finally { Pop-Location }
if ($code -ne 0) { throw "post_codegen.py failed (exit $code)" }
if (-not (Select-String -Path (Join-Path $Logs "post_codegen.log") -Pattern "optimised codegen steps done" -Quiet)) {
    throw "post_codegen.py did not reach its last step"
}
Write-Host ("regenerate: post_codegen done in {0:N0} s" -f ((Get-Date) - $t1).TotalSeconds)

# Theft4-NX (U19, docs/switch-port/20 section 2.29): GTA IV's hand-written audio natives, written from the localized
# copies just generated (app/generated/hot/n_828C2D28.h, n_828C6740.h, n_828C5A58.h) into app/src/cpu/hot/*.inc, which
# banjo_hand_natives.h includes. Game code like generated/: never committed (.gitignore), made here from the game.
foreach ($native in "biquad", "reverb", "limiter") {
    & $env:THEFT4_PYTHON -I (Join-Path $PSScriptRoot "gen_${native}_native.py")
    if ($LASTEXITCODE -ne 0) { throw "gen_${native}_native.py failed" }
}
# Theft4-NX (U47 GJ1, docs/switch-port/25): the GJK support loop four vertices a step, written into the copies
# app/generated/hot/n_8290CEA8.h and n_8294E390.h just generated (cpu/hot/gta4_gjk_native.h).
& $env:THEFT4_PYTHON -I (Join-Path $PSScriptRoot "gen_gjk_native.py")
if ($LASTEXITCODE -ne 0) { throw "gen_gjk_native.py failed" }
# Theft4-NX (A3 HP1, docs/A3_PERF_PLAN.md): the streaming heap's three literals in sub_8218C088 through
# app/src/cpu/gta4_stream_heap.h (t4_stream_heap_extra_mb; 0 = the game's values).
& $env:THEFT4_PYTHON -I (Join-Path $PSScriptRoot "gen_stream_heap.py")
if ($LASTEXITCODE -ne 0) { throw "gen_stream_heap.py failed" }

# C6-TU8: no generation_manifest.py (it reads git; this tree is not a repository).
Set-Content -Encoding ascii $Manifest ("C6-TU8 regenerate " + (Get-Date -Format s))
Write-Host "regenerate: done"
