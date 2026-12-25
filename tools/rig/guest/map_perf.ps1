# INSIDE the box or on the laptop (rig.ps1 / laptop.ps1 -Job script -Shared -Script <this>): plays each map of -Maps
# in turn for -Seconds with no frame limit, the view moved over the map by -Views (V steps, the editor's test mode is
# not needed: they are only waits when the game ignores them), and writes for each the game's memory every 5 s
# (working set and private bytes, MB) to perf.txt; LocoFix.log's measured frame rates are copied beside it.
#   -Maps "maps\SANDBOX\SANDBOX.map;maps\l17\l17.map" -Seconds 120
param([string]$Dir, [string]$Game, [string]$Maps = "maps\l17\l17.map", [int]$Seconds = 120,
      [string]$Resolution = "1920x1080", [string]$Language = "en")
$ErrorActionPreference = "Continue"
$Tools = Split-Path (Split-Path $PSScriptRoot)
$report = Join-Path $Dir "perf.txt"
foreach ($map in ($Maps -split ";" | Where-Object { $_ })) {
    $tag = [IO.Path]::GetFileNameWithoutExtension($map)
    Remove-Item "$Game\logs\*" -Force -ErrorAction SilentlyContinue
    $a = @{ Exe = "$Game\Locoland.exe"; SetFull = 0; Resolution = $Resolution; Language = $Language; ClickOk = 15
            LogWait = 180; Wait = 90; Map = $map; WaitFor = "test map: loaded"; FrameLimit = 0; FpsCounter = 1
            Steps = "w@$Seconds"; Shot = (Join-Path $Dir "$tag.png") }
    $job = Start-Job -ScriptBlock { param($t, $a) & $t @a *>&1 | Out-String -Width 400 } -ArgumentList (Join-Path $Tools "test_game.ps1"), $a
    $samples = @()
    while ($job.State -eq "Running") {
        $p = Get-Process Locoland -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Game\*" } | Select-Object -First 1
        if ($p) { $samples += "{0} {1:N0} {2:N0}" -f (Get-Date -Format HH:mm:ss), ($p.WorkingSet64 / 1MB), ($p.PrivateMemorySize64 / 1MB) }
        Wait-Job $job -Timeout 5 | Out-Null
    }
    Receive-Job $job | Set-Content (Join-Path $Dir "test_game-$tag.txt") -Encoding utf8
    Get-Process Locoland -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Game\*" } | Stop-Process -Force -ErrorAction SilentlyContinue
    $peak = ($samples | ForEach-Object { [double](($_ -split " ")[1] -replace ",", "") } | Measure-Object -Maximum).Maximum
    Add-Content $report "== $map ($Resolution, $Seconds s): peak working set $peak MB"
    Add-Content $report "   time working-set-MB private-MB"
    $samples | ForEach-Object { Add-Content $report "   $_" }
    foreach ($f in "error.log", "LocoFix.log") { Copy-Item "$Game\logs\$f" (Join-Path $Dir "$tag-$f") -ErrorAction SilentlyContinue }
}
$ok = (Get-Content $report | Select-String "peak working set \d").Count -eq ($Maps -split ";" | Where-Object { $_ }).Count
if (-not $ok) { "FAILED: a map gave no memory samples"; exit 1 }
"done"
exit 0
