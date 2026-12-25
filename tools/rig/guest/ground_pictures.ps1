# INSIDE the box (rig.ps1 -Job script -Shared -Script <this>): one editor run of GROUND PICTURES' steps (editor_steps.ps1
# with the same arguments), then judged: every regex of -Expect (";" between them) must be in LocoFix.log or test_game.txt,
# none of -Refuse in them, and the game must not have crashed (LocoFix-crash.log, an error.log with "Exception"). Exit 0
# when all of that holds, 1 when not (each failed check named), 3 when the run left no log. -Env "NAME=value;..." is set
# for the game first (LOCOFIX_FAIL=begin:1: the allocation there made to fail).
param([string]$Dir, [string]$Game, [string]$Steps = "w@3", [string]$Map = "maps\rigtest\rigtest.map", [string]$In = "",
      [string]$Out = "", [string]$Language = "en", [string]$Resolution = "1024x768", [string]$Expect = "", [string]$Refuse = "",
      [string]$Env = "")
$ErrorActionPreference = "Continue"
foreach ($e in ($Env -split ";" | Where-Object { $_ })) { $k, $v = $e -split "=", 2; [Environment]::SetEnvironmentVariable($k, $v, "Process") }
& (Join-Path $PSScriptRoot "editor_steps.ps1") -Dir $Dir -Game $Game -Steps $Steps -Map $Map -In $In -Out $Out -Language $Language `
  -Resolution $Resolution | Out-Null
$log = Join-Path $Dir "LocoFix.log"
if (-not (Test-Path $log)) { "no LocoFix.log"; exit 3 }
$text = (Get-Content $log -Raw) + "`n" + (Get-Content (Join-Path $Dir "test_game.txt") -Raw -ErrorAction SilentlyContinue)
$bad = 0
foreach ($e in ($Expect -split ";" | Where-Object { $_ })) {
    if ($text -match $e) { "ok   $e" } else { "FAIL missing: $e"; $bad++ }
}
foreach ($e in ($Refuse -split ";" | Where-Object { $_ })) {
    if ($text -match $e) { "FAIL found: $e"; $bad++ } else { "ok   not there: $e" }
}
Copy-Item "$Game\logs\LocoFix-crash.log" (Join-Path $Dir "LocoFix-crash.log") -ErrorAction SilentlyContinue
if (Test-Path (Join-Path $Dir "LocoFix-crash.log")) { "FAIL the game crashed (LocoFix-crash.log)"; $bad++ }
$err = Join-Path $Dir "error.log"
if ((Test-Path $err) -and (Select-String -Path $err -Pattern "Exception" -Quiet)) { "FAIL error.log has an exception"; $bad++ }
if ($bad) { "FAILED: $bad"; exit 1 }
"all passed"
exit 0
