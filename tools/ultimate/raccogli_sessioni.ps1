# Theft4-NX U48 (LG1): everything a test session left on the microSD, copied into ONE new folder on the PC.
#   powershell -ExecutionPolicy Bypass -File tools\ultimate\raccogli_sessioni.ps1 -Sd E:\ [-WithCache]
# -Sd: the microSD's drive in the PC (the folder holding "switch"). Copies from <Sd>\switch\theft4-ultimate\:
#   logs\ (the last launch), sessioni\NNNN\ (every earlier launch of a U48+ NRO: each start renames the previous logs\
#   there), logs-*\ (folders renamed by hand, older NROs), pgo\ (training profiles), deko3d.log, gta4.toml;
#   with -WithCache also the shader cache (deko3d_shaders.bin, .idx, pipeline_list.bin, deko3d_variants.txt).
# Into out\raccolte\<date-time>\ (a new folder each time, never one that exists): per launch folder riepilogo.txt
# (session_summary.py: build, stock / OC clocks apart, fps, worst intervals, threads, audio underruns, stalls, bench
# segments with 1 % low / p95 / p99) and dg1_capture_N.log; SHA256SUMS.txt of everything copied.
# The microSD is only read: nothing on it is deleted, moved or written.
param([Parameter(Mandatory = $true)][string]$Sd, [switch]$WithCache, [string]$Dest = "")
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$py = if ($env:THEFT4_PYTHON) { $env:THEFT4_PYTHON } else { "python" }  # env.bat's variable, else the PATH's
$src = Join-Path $Sd "switch\theft4-ultimate"
if (-not (Test-Path $src)) { throw "$src not found: is the microSD in the PC, and is -Sd its drive (e.g. E:\)?" }
if (-not $Dest) { $Dest = Join-Path $repo "out\raccolte" }
$dst = Join-Path $Dest (Get-Date -Format "yyyyMMdd-HHmmss")
if (Test-Path $dst) { throw "$dst exists already (nothing copied)" }
New-Item -ItemType Directory -Path $dst | Out-Null

$folders = @(Get-ChildItem $src -Directory | Where-Object { $_.Name -in @("logs", "sessioni", "pgo") -or $_.Name -like "logs-*" })
foreach ($f in $folders) { Copy-Item -Recurse $f.FullName (Join-Path $dst $f.Name) }
$files = @("deko3d.log", "gta4.toml")
if ($WithCache) { $files += @("deko3d_shaders.bin", "deko3d_shaders.bin.idx", "pipeline_list.bin", "deko3d_variants.txt") }
foreach ($n in $files) { $p = Join-Path $src $n; if (Test-Path $p) { Copy-Item $p (Join-Path $dst $n) } }

# One summary per launch: a folder with renut_*.log or rex\ is a launch's logs.
$launches = @(Get-ChildItem $dst -Directory -Recurse | Where-Object {
    (Test-Path (Join-Path $_.FullName "rex")) -or (Get-ChildItem $_.FullName -Filter "renut_*.log" -File -ErrorAction SilentlyContinue) })
foreach ($l in $launches) {
  & $py -I (Join-Path $repo "tools\ultimate\run_analysis\session_summary.py") $l.FullName | Out-Null
  if ($LASTEXITCODE -ne 0) { Write-Warning "session_summary failed on $($l.FullName)" }
}

$sums = Get-ChildItem $dst -File -Recurse | ForEach-Object {
  "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.FullName.Substring($dst.Length + 1) }
[IO.File]::WriteAllLines((Join-Path $dst "SHA256SUMS.txt"), [string[]]$sums)
"Copied: $($folders.Count) folders, $($launches.Count) launches summed up (riepilogo.txt in each)."
"Folder: $dst"
