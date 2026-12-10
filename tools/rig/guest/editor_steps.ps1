# INSIDE the box (rig.ps1 -Job script -Shared -Script <this>): one editor run of test_game.ps1 with -Steps on the game's
# copy, then the map folders named in -Out copied out to the job's folder (with LocoFix.log). -In "hostpath>gamepath;..."
# is copied into the game first (a map, a mod). {DIR} in the steps is the job's folder (exports E{DIR}\x.zip land there).
# Used by tools\ground_fuzz.py; any editor run of steps can use it.
param([string]$Dir, [string]$Game, [string]$Steps = "w@3", [string]$Map = "maps\sandbox\sandbox.map", [string]$In = "",
      [string]$Out = "", [string]$Language = "en", [string]$Resolution = "1024x768")
$ErrorActionPreference = "Continue"
$Tools = Split-Path (Split-Path $PSScriptRoot)
foreach ($p in ($In -split ";" | Where-Object { $_ })) {
    $a, $b = $p -split ">"
    $t = Join-Path $Game $b
    New-Item -ItemType Directory -Force (Split-Path $t) | Out-Null
    Copy-Item $a $t -Recurse -Force
}
$Steps = $Steps.Replace("{DIR}", $Dir)
Remove-Item "$Game\logs\*" -Force -ErrorAction SilentlyContinue
$a = @{ Exe = "$Game\Locoland.exe"; SetFull = 0; Resolution = $Resolution; Language = $Language; ClickOk = 15; LogWait = 180; Wait = 90
        Editor = $true; Map = $Map; WaitFor = "test map: loaded"; Steps = $Steps; Shot = (Join-Path $Dir "s.png") }
& (Join-Path $Tools "test_game.ps1") @a *>&1 | Out-String -Width 400 | Set-Content (Join-Path $Dir "test_game.txt") -Encoding utf8
Get-Process Locoland -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Game\*" } | Stop-Process -Force -ErrorAction SilentlyContinue
foreach ($m in ($Out -split ";" | Where-Object { $_ })) {
    $s = Join-Path $Game $m
    if (Test-Path $s) { $t = Join-Path $Dir $m; New-Item -ItemType Directory -Force (Split-Path $t) | Out-Null; Copy-Item $s $t -Recurse -Force }
}
foreach ($f in "error.log", "LocoFix.log") { Copy-Item "$Game\logs\$f" (Join-Path $Dir $f) -ErrorAction SilentlyContinue }
"done"
