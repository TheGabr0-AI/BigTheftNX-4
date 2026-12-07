# U53: measures a Switch build while it runs. Every 5 s: the PC's free memory and each compiler/linker process
# (cc1plus, cc1, lto1 with its phase: wpa = the whole-program analysis, ltrans = code generation of a partition, ld)
# with its private memory. Stops 60 s after the last ninja.exe is gone, then prints the time and memory peak of each
# phase. Usage (in a second window, before or right after starting the build):
#   powershell -ExecutionPolicy Bypass -File tools\ultimate\build_mem_log.ps1 -Out out\build-mem.csv
param([Parameter(Mandatory = $true)][string]$Out)
$names = (('cc1plus.exe', 'cc1.exe', 'lto1.exe', 'ld.exe', 'collect2.exe', 'lto-wrapper.exe', 'ninja.exe') |
    ForEach-Object { "Name='$_'" }) -join ' OR '  # WQL has no IN
"time,free_mb,process,phase,private_mb" | Out-File -FilePath $Out -Encoding ascii
$seen = $false; $gone = 0; $t0 = Get-Date
while ($true) {
    $now = [int]((Get-Date) - $t0).TotalSeconds
    $free = [int]((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1024)
    $ps = @(Get-CimInstance Win32_Process -Filter $names)
    $rows = @("$now,$free,-,-,0")
    foreach ($p in $ps) {
        $phase = '-'
        if ($p.Name -eq 'lto1.exe') { $phase = if ($p.CommandLine -match '-fwpa') { 'wpa' } elseif ($p.CommandLine -match '-fltrans') { 'ltrans' } else { 'lto1' } }
        $rows += "$now,$free,$($p.Name),$phase,$([int]($p.PrivatePageCount / 1MB))"
    }
    $rows | Out-File -FilePath $Out -Encoding ascii -Append
    if ($ps | Where-Object { $_.Name -eq 'ninja.exe' }) { $seen = $true; $gone = 0 } elseif ($seen) { $gone += 5 }
    if ($seen -and $gone -ge 60) { break }
    Start-Sleep -Seconds 5
}
$d = Import-Csv $Out
"lowest free memory: $(($d | Measure-Object -Property free_mb -Minimum).Minimum) MB"
$d | Where-Object { $_.process -ne '-' -and $_.process -ne 'ninja.exe' } | Group-Object process, phase | ForEach-Object {
    $t = $_.Group | ForEach-Object { [int]$_.time }
    "{0,-28} seen {1,6:N1} min (from {2,6:N1} to {3,6:N1}), peak {4,6} MB" -f $_.Name, ((($t | Sort-Object -Unique).Count * 5) / 60), (($t | Measure-Object -Minimum).Minimum / 60), (($t | Measure-Object -Maximum).Maximum / 60), (($_.Group | Measure-Object -Property private_mb -Maximum).Maximum)
}
