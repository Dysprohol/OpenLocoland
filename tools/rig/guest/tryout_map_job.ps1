# INSIDE the box (rig.ps1 -Job script -Shared -Script <this>): one run of the try-out map (tools/tryout_map.py,
# docs/dev/tryout-map.md "Proof") through test_game.ps1, its logs copied out, and the map's own lines picked from
# them to tryout.txt: the script's compile errors (LOGIC ...), the enemy's waking (TRYOUT), the scripted drive
# (DRIVE). -In "hostpath>gamepath;..." is copied into the game first (a script variant). The exit code: 0 when
# test_game.ps1 ended well, no compile error was logged and, with -Drive, the drive logged its end ("DRIVE done") and missed no point.
param([string]$Dir, [string]$Game, [string]$Steps = "w@3", [string]$Map = "maps\SANDBOX\SANDBOX.map", [string]$In = "",
      [string]$Out = "", [string]$Language = "en", [string]$Resolution = "1024x768", [int]$Editor = 1, [int]$Drive = 0, [int]$Menu = 0,
      [string]$WaitFor = "test map: loaded", [string]$Reg = "")
$ErrorActionPreference = "Continue"
$Tools = Split-Path (Split-Path $PSScriptRoot)
foreach ($p in ($In -split ";" | Where-Object { $_ })) {
    $a, $b = $p -split ">"
    if (-not [IO.Path]::IsPathRooted($a)) { $a = Join-Path $Game $a }   # a game path: a copy of the game's own file
    New-Item -ItemType Directory -Force (Split-Path (Join-Path $Game $b)) | Out-Null
    Copy-Item $a (Join-Path $Game $b) -Force
}
$Steps = $Steps.Replace("{DIR}", $Dir)
Remove-Item "$Game\logs\*" -Force -ErrorAction SilentlyContinue
$a = @{ Exe = "$Game\Locoland.exe"; SetFull = 0; Resolution = $Resolution; Language = $Language; ClickOk = 15; LogWait = 180
        Wait = 90; Map = $Map; WaitFor = $WaitFor; Steps = $Steps; Shot = (Join-Path $Dir "s.png") }
if (-not $Map -or $Map -eq "none") { $a.Remove("Map") }   # -Map none: the game from its menu (-WaitFor "menu\.map")
if ($Editor) { $a.Editor = $true }
if ($Menu) { $a.Menu = $true }
if ($Reg) { $a.Reg = $Reg }   # e.g. a player, so the menu does not stop at choosing one: "Players\p0=s:TEST,Players\d0=s:2,Players\pd=s:0,Players\l0=s:3"   # the m/k/p points are the menu's (1024x768, scaled into the window)
& (Join-Path $Tools "test_game.ps1") @a *>&1 | Out-String -Width 400 | Set-Content (Join-Path $Dir "test_game.txt") -Encoding utf8
$code = $LASTEXITCODE
Get-Process Locoland -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Game\*" } | Stop-Process -Force -ErrorAction SilentlyContinue
foreach ($m in ($Out -split ";" | Where-Object { $_ })) {
    $s = Join-Path $Game $m
    if (Test-Path $s) { $t = Join-Path $Dir $m; New-Item -ItemType Directory -Force (Split-Path $t) | Out-Null; Copy-Item $s $t -Recurse -Force }
}
New-Item -ItemType Directory -Force (Join-Path $Dir "logs") | Out-Null
Copy-Item "$Game\logs\*" (Join-Path $Dir "logs") -Force -ErrorAction SilentlyContinue
$lines = Get-ChildItem (Join-Path $Dir "logs") -File | Select-String -Pattern "LOGIC '|TRYOUT|DRIVE" | ForEach-Object { "$($_.Filename): $($_.Line)" }
$lines | Set-Content (Join-Path $Dir "tryout.txt") -Encoding utf8
$bad = @()
if ($code -ne 0) { $bad += "test_game.ps1 ended with $code" }
if ($lines -match "LOGIC '") { $bad += "the script did not compile" }
if ($Drive -and -not ($lines -match "DRIVE done")) { $bad += "the drive did not end" }
if ($Drive -and ($lines -match "DRIVE missed")) { $bad += "the drive missed a point" }
if ($bad) { "FAILED: " + ($bad -join "; "); exit 1 }
"done"
exit 0
