# Played missions: each mission played with no input for a fixed stretch of GAME time, its units recorded, so two
# builds (main and a change) can be compared with tools\compare_played.py - where a change makes the computer's
# armies, the scripts or the fights go another way, and from which moment.
#
#   .\tools\played_missions.ps1 -Game <build> -Dir <results> [-Minutes 5] [-Seed 1] [-Missions 1,2,3] [-Sample 1] [-FrameLimit 0]
#   python tools\compare_played.py <results of main> <results of the change>
#
# Every run is a test-map start of the mission (as test_missions.ps1) with:
#   -Seed (LOCOFIX_RECORD_SEED)  the same random numbers at the level's load;
#   LOCOFIX_TEST_FREEZE=<frames> the game's step exactly 16 ms a frame for Minutes of game time, then held
#                                (test.cpp logs "test: the clock held", which ends the run: test_game.ps1's step
#                                "w@<s>?<regex>" - w only reads the game's state, nothing is sent to it) - so the game time does not
#                                depend on the frame rate, and every run stops at the very same moment;
#   -Record (LOCOFIX_RECORD)     every Sample seconds of game time every unit: logs\record.txt (recorder.cpp);
#   LOCOFIX_RECORD_TICKS         one line a frame: the game's logic's state (hashes of the objects and of the script's
#                                variables, the random state) - logs\ticks.txt.
# -Dump 13556+13557 writes every object and script slot of those frames of the level to LocoFix.log (LOCOFIX_RECORD_DUMP),
# to see what parts two runs at the first frame compare_played.py names.
# -ExtraEnv "NAME=value,..." more test switches for the game, e.g. a change's switch back to the old way (LOCOFIX_TEST_POINT_OLD=1),
# to see whether a mission's difference comes from that change alone.
# -FrameLimit 0 (no limit) makes a run as fast as the machine draws; the record does not depend on it (each frame is
# 16 ms of game time whatever its real length). -FrameLimit 60 makes 5 minutes take about 5 minutes.
# Results: <Dir>\played\lNN\ with record.txt, ticks.txt, error.log, LocoFix.log, test_game.txt, end.png, and
# <Dir>\played\runs.txt (a line a mission: reached the end of the stretch, real seconds). -Dir and -Game are what the
# rig's -Job script passes, so this runs as such a job too.
param([string]$Game = (Join-Path (Split-Path (Split-Path $PSScriptRoot)) "Locoland"), [string]$Dir = "", [double]$Minutes = 5,
      [string]$Seed = "1", [int[]]$Missions = 1..20, [int]$Sample = 1, [int]$FrameLimit = 0, [string]$Dump = "", [string]$ExtraEnv = "")

if (-not $Dir) { $Dir = Join-Path (Split-Path $PSScriptRoot) "build\played" }
$out = Join-Path $Dir "played"
New-Item -ItemType Directory -Force $out | Out-Null
$logs = Join-Path $Game "logs"
New-Item -ItemType Directory -Force $logs | Out-Null
$frames = [int][Math]::Round($Minutes * 60000 / 16)
# the longest a run may take: the stretch at 30 frames a second (a slow machine), plus the load
$limit = [int]($frames / 30) + 120
$runs = @("minutes $Minutes ($frames frames of 16 ms), seed $Seed, sample every $Sample s, frame limit $FrameLimit, game $Game")
$failed = 0
foreach ($m in $Missions) {
  $nr = '{0:D2}' -f $m
  $md = Join-Path $out "l$nr"
  New-Item -ItemType Directory -Force $md | Out-Null
  $ticks = Join-Path $logs "ticks.txt"
  foreach ($f in "record.txt", "ticks.txt", "LocoFix.log") { Remove-Item (Join-Path $logs $f) -Force -ErrorAction SilentlyContinue }
  $started = Get-Date
  $text = & (Join-Path $PSScriptRoot "test_game.ps1") -Wait 60 -Exe (Join-Path $Game "Locoland.exe") -ClickOk 1 -SetFull 0 `
    -Map "maps\l$nr\l$nr.map" -WaitFor "maps\\l$nr\\l$nr\.map.*LoadScript::ByteCode" -LogWait 90 `
    -Steps "w@${limit}?test: the clock held" -LastShotOnly -Shot (Join-Path $md "end.png") `
    -Record $Sample -Seed $Seed -FrameLimit $FrameLimit -Env ("LOCOFIX_TEST_FREEZE=$frames,LOCOFIX_RECORD_TICKS=$ticks" + $(if ($Dump) { ",LOCOFIX_RECORD_DUMP=$Dump" } else { "" }) + $(if ($ExtraEnv) { ",$ExtraEnv" } else { "" })) *>&1 | Out-String -Width 400
  $took = [int]((Get-Date) - $started).TotalSeconds
  $text | Set-Content (Join-Path $md "test_game.txt") -Encoding utf8
  $logFile = Get-ChildItem (Join-Path $logs "error*.log") -ErrorAction SilentlyContinue |
    Where-Object { $_.LastWriteTime -ge $started.AddSeconds(-2) } | Sort-Object LastWriteTime | Select-Object -Last 1
  if ($logFile) { Copy-Item $logFile.FullName (Join-Path $md "error.log") -Force }
  foreach ($f in "record.txt", "ticks.txt", "LocoFix.log") {
    if (Test-Path (Join-Path $logs $f)) { Copy-Item (Join-Path $logs $f) (Join-Path $md $f) -Force }
  }
  $held = [bool](Select-String -Path (Join-Path $md "LocoFix.log") -Pattern "test: the clock held" -SimpleMatch -Quiet -ErrorAction SilentlyContinue)
  $closed = $text -match "Closed normally"
  if (-not ($held -and $closed)) { $failed++ }
  $line = "l${nr}: end reached=$held closed=$closed real=${took}s"
  $runs += $line
  $line
}
$runs | Set-Content (Join-Path $out "runs.txt") -Encoding utf8
if ($failed) { "$failed mission(s) did not reach the end of the stretch or did not close normally"; exit 1 }
"all $($Missions.Count) mission(s) played to the end of the stretch"
