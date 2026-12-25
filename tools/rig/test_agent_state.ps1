# A check of the box agent's bookkeeping, on fake data (no box, no game): the real functions are taken out of
# guest\agent.ps1 and run here. Exit 1 when one fails.
#   Beat: every waiting job is in the heartbeat's queue (state.json) - a started or starting one only as running
#     (2026-12-22: a filter called a method the ordered table of running jobs lacks, and every heartbeat listed
#     an empty queue while 33 jobs waited)
#   Caller-Gone: a job whose rig.ps1 was silent 200 s is kept while the agent is up 30 s, withdrawn at 130 s
#   .\tools\rig\test_agent_state.ps1 [-Agent <path of agent.ps1>]
param([string]$Agent = (Join-Path $PSScriptRoot "guest\agent.ps1"))
$ErrorActionPreference = "Stop"
$ast = [System.Management.Automation.Language.Parser]::ParseFile($Agent, [ref]$null, [ref]$null)
function Take([string]$name) {
  $f = $ast.FindAll({ $args[0] -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $args[0].Name -eq $name }, $true) | Select-Object -First 1
  if (-not $f) { throw "no function $name in $Agent" }
  return $f.Extent.Text
}
. ([scriptblock]::Create((Take "Beat"))); . ([scriptblock]::Create((Take "Caller-Gone")))
$fails = 0
function Check([string]$what, [bool]$ok) { if ($ok) { "ok    $what" } else { "FAIL  $what"; $script:fails++ } }

# Beat on fake data: the running jobs an ordered table, as in the agent
function WriteJson($file, $o) { $script:written = $o }
function Box-Fresh { $false }; function ScreenKey { "1920x1080@100" }; function Games-Running { 1 }
class GuestDisplay { static [string] Screen() { return "1920x1080" } }
# the agent's folder only names state.json (WriteJson above writes nothing): a folder never made, on a drive every
# machine has - Join-Path fails on a drive letter the machine lacks (GitHub's runner has no X:)
$agentDir = Join-Path ([IO.Path]::GetTempPath()) "agent-state-$PID-none"; $defaultKey = "1920x1080@100"; $config = @{ MaxJobs = 10; MaxGames = 12 }; $needFresh = $null; $want = $null
$done = 0; $boot = Get-Date; $Proto = 2; $waitWhy = @{ W2 = "waits its turn" }
$running = [ordered]@{}
$running["R"] = @{ Id = "R"; Cls = @{ Caller = "c" }; Slot = 1; Games = 1; Excl = ""; Display = "1920x1080@100"; Start = (Get-Date); Timeout = 15 }
$script:starting = "S"
$script:waitingNow = @(@{ Id = "R"; Cls = @{} }, @{ Id = "S"; Cls = @{} }, @{ Id = "W1"; Cls = @{ Caller = "a" } }, @{ Id = "W2"; Cls = @{ Caller = "b" } })
$script:written = $null
try { Beat "running" } catch { Check "Beat runs ($($_.Exception.Message))" $false }
$q = @($script:written.queue | ForEach-Object { $_.id }) -join ","
$r = @($script:written.running | ForEach-Object { $_.id }) -join ","
Check "Beat: queue lists the waiting jobs W1,W2 (got '$q')" ($q -eq "W1,W2")
Check "Beat: running lists R (got '$r')" ($r -eq "R")
Check "Beat: a waiting job keeps its reason" (@($script:written.queue | Where-Object { $_.id -eq "W2" })[0].why -eq "waits its turn")
$running.Clear(); $script:starting = $null; $script:waitingNow = @(@{ Id = "W1"; Cls = @{ Caller = "a" } })
Beat "idle"; Check "Beat: nothing running, one waiting: queue W1" ((@($script:written.queue | ForEach-Object { $_.id }) -join ",") -eq "W1")

# Caller-Gone on a fake .alive file, 200 s old
$tmp = Join-Path ([IO.Path]::GetTempPath()) "agent-state-$PID.alive"
New-Item -ItemType File -Force $tmp | Out-Null; (Get-Item $tmp).LastWriteTime = (Get-Date).AddSeconds(-200)
try {
  $script:agentUp = (Get-Date).AddSeconds(-30); Check "Caller-Gone: silent 200 s, agent up 30 s: kept" (-not (Caller-Gone $tmp))
  $script:agentUp = (Get-Date).AddSeconds(-130); Check "Caller-Gone: silent 200 s, agent up 130 s: withdrawn" (Caller-Gone $tmp)
  (Get-Item $tmp).LastWriteTime = (Get-Date).AddSeconds(-5); Check "Caller-Gone: touched 5 s ago, agent up 130 s: kept" (-not (Caller-Gone $tmp))
  Check "Caller-Gone: no .alive (an older rig.ps1): kept" (-not (Caller-Gone "$tmp.none"))
} finally { Remove-Item $tmp -ErrorAction SilentlyContinue }

if ($fails) { "$fails check(s) failed"; exit 1 }
"all passed"