# The rig's agent: runs INSIDE the sandbox, started by its logon command (tools\rig\rig.ps1 writes
# the .wsb). It serves the jobs of every session from one queue until told to stop or idle for too
# long, so a whole round of tests is one sandbox start and one close.
#
# Several jobs run at once (protocol 2). Quiet game runs and mission runs share the box: each runs
# as a guest user of its own (rigslot1, rigslot2, ...: its own HKCU, so its own test registry key,
# its own %TEMP%), in its own copy of the game folder, the game on a desktop of its own as
# test_game.ps1 runs quietly. Up to MaxJobs jobs and MaxGames games run at once. What the guest has
# only once runs alone (exclusive): the installer (it also needs a fresh box), a script job (it may
# move the real cursor or change the guest), a visible game run (the guest's own desktop, real keys,
# full screen), a job with its sound on (one sound device), a job that keeps an earlier job's
# registry, and any job queued with -Exclusive. The guest has ONE display, which only the host can
# change (rig.ps1 sizes the box's window): every job runs under the display it asked for - a job
# that names none under the default (the box's starting size at 100 %) - so a job that needs another
# display waits until no job runs, the agent asks the host for it (display-want.json; any waiting
# rig.ps1 makes it) and starts the job once the guest has it.
# Turns go round-robin between callers (the worktree a job came from), the oldest job of the caller
# served longest ago first; the job whose turn it is decides - while it waits (for the box to empty,
# for its display, for room), no later job overtakes it.
#
#   C:\rig\io\queue\<id>.json     a job waiting (rig.ps1 writes it as .tmp and renames it)
#   C:\rig\io\jobs\<id>\          the running / finished job: job.json, run.json (where and how it
#                                 runs), runner output, results, done.json at the end
#   C:\rig\io\jobs\<id>\cancel    rig.ps1 asks for the job to be killed (timeout, or by hand)
#   C:\rig\io\stop                rig.ps1 asks the agent to shut the sandbox down: no new job starts,
#                                 the running ones finish (each within its own timeout)
#   C:\rig\io\agent\state.json    heartbeat: running jobs, the queue with why each one waits, display
#   C:\rig\io\agent\display-want.json / display-done.json   the display asked of the host / its answer
#   C:\rig\io\agent\screen.png    the guest's screen, every few seconds while a job runs (to look in)
#   C:\rig\io\agent\agent.log
#   C:\rig\io\first.txt           callers served first, one name per line (written by hand on the host, read every turn)
# -NoShutdown: end the agent without shutting the guest down (a nested test agent)
param([string]$Io = "C:\rig\io", [switch]$NoShutdown)
$ErrorActionPreference = "Continue"
$Proto = 2
$agentDir = Join-Path $Io "agent"; $queue = Join-Path $Io "queue"; $jobs = Join-Path $Io "jobs"
New-Item -ItemType Directory -Force $agentDir, $queue, $jobs | Out-Null
$config = @{ IdleMinutes = 10; ScreenSeconds = 5; MaxGames = 6; MaxJobs = 4; DefaultResolution = ""; MinFreeGB = 6; GamesGB = 16; BackfillSeconds = 0; GamesDir = "C:\work\games" }
$cfgFile = Join-Path $agentDir "config.json"
if (Test-Path $cfgFile) { (Get-Content $cfgFile -Raw | ConvertFrom-Json).PSObject.Properties | ForEach-Object { $config[$_.Name] = $_.Value } }
# Where the copies of game folders live: the guest's own disk (C:\work\games), or a folder of the host
# mapped read-write (C:\rig\games, rig-place.json "games"), where they stay between boxes.
$gamesDir = [string]$config.GamesDir
$gamesOwnDisk = $gamesDir -eq "C:\work\games"
$logFile = Join-Path $agentDir "agent.log"
function Log($s) { Add-Content -Path $logFile -Value "$(Get-Date -Format 'HH:mm:ss.fff') $s" -Encoding utf8 }
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
. (Join-Path $PSScriptRoot "display.ps1")   # the heartbeat carries the guest's screen (rig.ps1 sizes the window by it)
. (Join-Path $PSScriptRoot "audio.ps1")     # the guest's sound is muted: it would come out of the host's speakers
$runner = Join-Path $PSScriptRoot "runjob.ps1"   # always the agent's own runner (a job's "Runner" is ignored)
function Save-Screen {
  try {
    $b = [System.Windows.Forms.SystemInformation]::VirtualScreen
    $bmp = New-Object Drawing.Bitmap $b.Width, $b.Height
    $g = [Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($b.Left, $b.Top, 0, 0, $bmp.Size); $g.Dispose()
    $tmp = Join-Path $agentDir "screen.tmp.png"; $bmp.Save($tmp, [Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
    Move-Item $tmp (Join-Path $agentDir "screen.png") -Force
  } catch { }
}
# Written whole and swapped in (ReplaceFile): a reader on the host never finds the file missing or half
# written (Move-Item -Force deletes first - an older rig.ps1 then read "no agent heartbeat").
function WriteJson($file, $obj) {
  $tmp = "$file.tmp"; ($obj | ConvertTo-Json -Depth 6 -Compress) | Set-Content $tmp -Encoding utf8
  for ($i = 0; $i -lt 5; $i++) {
    try { if (Test-Path $file) { [IO.File]::Replace($tmp, $file, [NullString]::Value) } else { Move-Item $tmp $file -Force }; return } catch { Start-Sleep -Milliseconds 50 }
  }
  Move-Item $tmp $file -Force -ErrorAction SilentlyContinue
}
# The display as "WxH@<scale %>" (the heartbeat's "screen" stays "WxH@<dpi>" for older rig.ps1)
function ScreenKey { $s = [GuestDisplay]::Screen(); $r, $d = $s.Split("@"); "$r@$([int]([int]$d * 100 / 96))" }
$boot = (Get-CimInstance Win32_OperatingSystem).LastBootUpTime
# The default display: the size the box had when it started (or the configured one), at 100 %.
$startScreen = ScreenKey
$defRes = if ($config.DefaultResolution) { $config.DefaultResolution } else { $startScreen.Split("@")[0] }
$defaultKey = "$defRes@100"
$lastKey = ScreenKey; $keySince = (Get-Date).AddSeconds(-10)   # the display and since when the guest has had it
# The slot users' game copies live under C:\work, which they may write to.
New-Item -ItemType Directory -Force "C:\work\games" | Out-Null
& icacls C:\work /grant "*S-1-5-32-545:(OI)(CI)M" /Q 2>&1 | Out-Null   # Users: modify
# (a mapped games folder is not under C:\work: the grant above would walk every copy kept there)
if (-not $gamesOwnDisk) { New-Item -ItemType Directory -Force $gamesDir | Out-Null }

$done = 0; $refused = 0; $lastWork = Get-Date   # refused: jobs ended "not run" (they leave the box fresh)
$running = [ordered]@{}        # id -> the running job
$slots = @{}                   # n -> @{ User; Cred; Job }
$lastServed = @{}              # caller -> when its last job started
$waitWhy = @{}                 # queued id -> why it waits
$parsed = @{}                  # queue file -> its parsed job (files are only ever renamed in whole)
$want = $null; $wantN = 0      # the display asked of the host
$needFresh = $null             # the job that waits for the host to restart the box
$notes = @{}                   # id -> a note for run.json (what was allowed and why)

function Slot-User([int]$n) {
  if ($slots[$n]) { return $slots[$n] }
  $u = "rigslot$n"
  # a throw-away guest account of this box only; its password lives in this process alone
  $pw = (-join ((65..90) + (97..122) + (48..57) | Get-Random -Count 24 | ForEach-Object { [char]$_ })) + "-a1"
  $o = (& net user $u $pw /add /y 2>&1) -join " "
  if ($LASTEXITCODE -ne 0) { $o = (& net user $u $pw 2>&1) -join " " }
  $cred = New-Object Management.Automation.PSCredential($u, (ConvertTo-SecureString $pw -AsPlainText -Force))
  $slots[$n] = @{ User = $u; Cred = $cred; Job = $null }
  Log "slot ${n}: guest user $u ready ($o)"
  return $slots[$n]
}
# Ends whatever a slot's user still runs (a lane, a game that started itself again): as that user,
# since the agent's own user cannot end another user's processes without elevation.
function Clear-Slot([int]$n) {
  $s = $slots[$n]; if (-not $s) { return }
  try {
    $p = Start-Process taskkill -Credential $s.Cred -ArgumentList @("/F", "/FI", "`"USERNAME eq $($s.User)`"") -WorkingDirectory C:\work -WindowStyle Hidden -PassThru `
           -RedirectStandardOutput "C:\work\kill-$n.txt" -RedirectStandardError "C:\work\kill-$n.err.txt"
    $null = $p.Handle; [void]$p.WaitForExit(20000)
  } catch { Log "slot ${n}: clearing its processes failed: $($_.Exception.Message)" }
}

function Caller-Of($spec) {
  if ($spec.Caller) { return [string]$spec.Caller }
  if ($spec.Tools -match '\\worktrees\\([^\\]+)\\') { return $Matches[1] }
  return "main"
}
function Classify($spec) {
  $a = $spec.Args
  $excl = ""
  switch ($spec.Job) {
    "setup" { $excl = "the installer (a fresh box of its own)" }
    "script" { if (-not $spec.Shared) { $excl = "a script job (it may use the real cursor or change the guest)" } }
  }
  if (-not $excl -and $spec.Job -eq "game" -and $a -and ($a.Visible -or $a.Screen -or "$($a.SetFull)" -eq "1" -or "$($a.Steps)" -match '(^|,)\s*[AQ]')) {
    $excl = "a visible game run (the guest's own desktop, real keys or full screen)" }
  if (-not $excl -and $spec.Sound) { $excl = "its sound is on (one sound device for the whole guest)" }
  if (-not $excl -and $spec.KeepRegistry) { $excl = "it keeps the registry an earlier job left" }
  if (-not $excl -and $spec.Exclusive) { $excl = "asked to run alone (-Exclusive)" }
  $games = 1
  if ($spec.Job -eq "probe") { $games = 0 }
  if ($spec.Job -eq "missions") {
    $n = if ($a -and $a.Missions) { @($a.Missions).Count } elseif ($a -and $a.Quick) { 3 } else { 20 }
    $lanes = if ($spec.Parallel) { [int]$spec.Parallel } else { 1 }
    $games = [Math]::Max(1, [Math]::Min($lanes, $n))
  }
  $res = if ($spec.Resolution) { [string]$spec.Resolution } else { $defRes }
  $scale = if ($spec.Scale) { [int]$spec.Scale } else { 100 }
  @{ Excl = $excl; Games = $games; Display = "$res@$scale"; Res = $res; Scale = $scale; Named = [bool]($spec.Resolution -or $spec.Scale)
     Fresh = ($spec.Job -eq "setup" -or [bool]$spec.Fresh); Caller = (Caller-Of $spec); Legacy = (-not $spec.Proto) }
}
function Read-Queue {
  $list = @()
  foreach ($f in @(Get-ChildItem $queue -Filter *.json -ErrorAction SilentlyContinue | Sort-Object Name)) {
    if (-not $parsed.ContainsKey($f.Name)) {
      try { $spec = Get-Content $f.FullName -Raw | ConvertFrom-Json } catch { continue }
      $parsed[$f.Name] = @{ Id = $f.BaseName; File = $f.FullName; Spec = $spec; Cls = (Classify $spec); Since = $f.LastWriteTime }   # queued then (also in an earlier box)
    }
    $list += $parsed[$f.Name]
  }
  foreach ($k in @($parsed.Keys)) { if (-not ($list | Where-Object { $_.File -like "*\$k" })) { $parsed.Remove($k) } }
  return , $list
}
# A box is fresh while no job has RUN in it: jobs refused before starting ("not run") do not count - a -Fresh job must not lose
# its fresh box to them (2026-12-22: four refused jobs made a new box "fresh False")
function Box-Fresh { return (($done - $refused) -le 0 -and $running.Count -eq 0) }
function Games-Running { $t = 0; foreach ($r in $running.Values) { $t += $r.Games }; $t }
# The oldest waiting job that needs a fresh box (none on a fresh box: it starts at once there).
function Fresh-Waiting($waiting) {
  if (Box-Fresh) { return $null }
  return @($waiting | Where-Object { $_.Cls.Fresh -and -not $_.Cls.Legacy } | Sort-Object { $_.Id }) | Select-Object -First 1
}
# The job whose turn it is: on a fresh box a job that needs one; otherwise the oldest job of the
# caller whose last job started longest ago (a caller never served comes first).
function Pick($waiting) {
  if (Box-Fresh) { $f = $waiting | Where-Object { $_.Cls.Fresh } | Select-Object -First 1; if ($f) { return $f } }
  # A job that waits for a fresh box closes the queue behind it: only the jobs queued before it are picked until it
  # has run - otherwise shared jobs sent after it kept starting and the box never emptied (a Setup job waited 30
  # minutes, 2026-12-22). The jobs before it still go first, as before; it is not held up by anything newer.
  $fw = Fresh-Waiting $waiting
  if ($fw) { $waiting = @($waiting | Where-Object { [string]::CompareOrdinal($_.Id, $fw.Id) -le 0 }) }
  # Callers named in <io>\first.txt (one per line) go before everyone else: their jobs are picked first, among
  # themselves in the usual turns. Read every turn: writing or deleting the file takes effect at once.
  $first = @(Get-Content (Join-Path $Io "first.txt") -ErrorAction SilentlyContinue | ForEach-Object { $_.Trim() } | Where-Object { $_ -and -not $_.StartsWith("#") })
  if ($first.Count) { $pri = @($waiting | Where-Object { $first -contains $_.Cls.Caller }); if ($pri.Count) { $waiting = $pri } }
  $best = $null; $bestKey = $null
  # A job that must run alone (or in a fresh box) holds the whole box: it goes after the jobs that can
  # share it, unless it has waited 20 minutes already (so it is not starved).
  $shareable = @($waiting | Where-Object { -not $_.Cls.Excl -and -not $_.Cls.Fresh })
  $overdue = @($waiting | Where-Object { ($_.Cls.Excl -or $_.Cls.Fresh) -and ((Get-Date) - $_.Since).TotalMinutes -ge 20 })
  if ($shareable.Count -and -not $overdue.Count) { $waiting = $shareable }
  foreach ($w in $waiting) {
    $served = if ($lastServed.ContainsKey($w.Cls.Caller)) { $lastServed[$w.Cls.Caller] } else { [datetime]::MinValue }
    $key = "{0:yyyyMMddHHmmssfff}|{1}" -f $served, $w.Id
    if (-not $best -or [string]::CompareOrdinal($key, $bestKey) -lt 0) { $best = $w; $bestKey = $key }
  }
  return $best
}
# Why the job cannot start now ("" = it can). May ask the host for a display or a fresh box.
function Blocked($c) {
  $cls = $c.Cls; $n = $running.Count
  $script:needFresh = $null
  if ($cls.Fresh -and -not (Box-Fresh)) {
    if ($n) { return "needs a fresh box: waits for $n running job(s) to end, then the box is restarted" }
    # an older rig.ps1 whose job waits takes a restart for "the box went away": those jobs go first
    # (they may start meanwhile, see the queue loop), for at most 10 minutes
    $legacy = @($script:waitingNow | Where-Object { $_.Cls.Legacy -and $_.Id -ne $c.Id })
    if ($legacy.Count -and ((Get-Date) - $c.Since).TotalMinutes -lt 10) { return "needs a fresh box: first the $($legacy.Count) job(s) an older rig.ps1 queued (a restart would cut their callers off)" }
    $script:needFresh = $c.Id
    if ($cls.Legacy -and ((Get-Date) - $c.Since).TotalSeconds -gt 90) {
      $notes[$c.Id] = "not a fresh box: an older rig.ps1 queued it and no host script restarted the box"; return "" }
    return "needs a fresh box: waiting for a host script (rig.ps1) to restart the box"
  }
  if ($cls.Excl) { if ($n) { return "runs alone - $($cls.Excl): waits for $n running job(s) to end" } }
  else {
    $held = $running.Values | Where-Object { $_.Excl } | Select-Object -First 1
    if ($held) { return "the box is held by $($held.Id) (runs alone)" }
    if ($n -ge $config.MaxJobs) { return "all $($config.MaxJobs) job slots are busy" }
    $g = Games-Running
    if ($n -and $g + $cls.Games -gt $config.MaxGames) { return "$g of $($config.MaxGames) games running, it needs $($cls.Games)" }
  }
  $now = ScreenKey
  $ans = $null; try { $ans = Get-Content (Join-Path $agentDir "display-done.json") -Raw -ErrorAction Stop | ConvertFrom-Json } catch { }
  $answered = [bool]($want -and $ans -and [int]$ans.n -eq $want.n)
  if ($now -ne $cls.Display) {
    if ($n) { return "needs the display $($cls.Display) % (now $now %): waits for $n running job(s) to end" }
    if ($answered -and -not $ans.ok) { return "FAIL:the display $($cls.Display) % cannot be produced: $($ans.text)" }
    # asked anew when nothing was asked for it yet, or the host said it was made and the guest drifted since
    if (-not $want -or $want.Display -ne $cls.Display -or $answered) {
      $script:wantN++
      $script:want = @{ n = $wantN; res = $cls.Res; scale = $cls.Scale; Display = $cls.Display; for = $c.Id; time = (Get-Date).ToString("o"); Since = Get-Date }
      WriteJson (Join-Path $agentDir "display-want.json") ([ordered]@{ n = $want.n; res = $want.res; scale = $want.scale; for = $want.for; time = $want.time })
      Log "display $($cls.Display) % asked of the host for $($c.Id) (now $now %)"
    }
    $age = ((Get-Date) - $want.Since).TotalSeconds
    if ($cls.Legacy -and -not $cls.Named -and $age -gt 15) {
      $notes[$c.Id] = "display left at $now % (an older rig.ps1 queued it, named no display, and no host script set the default)"; return "" }
    if ($cls.Legacy -and $cls.Named -and $age -gt 120) {
      return "FAIL:the display $($cls.Display) % was not made: an older rig.ps1 queued the job and no newer host script was waiting to set it - run it again" }
    return "waits for the host to set the display $($cls.Display) % (now $now %)"
  }
  # The display is right. When the host was asked for it, its answer counts (it answers once the guest
  # has kept the display for 3 s); otherwise the display must have stayed so for 2 s - a job never
  # starts on a size the client passes through.
  if (-not $n) {
    if ($want -and $want.Display -eq $cls.Display) {
      if (-not $answered) {
        if (-not ($cls.Legacy -and ((Get-Date) - $want.Since).TotalSeconds -gt 15)) { return "waits for the host to finish setting the display $($cls.Display) %" } }
      elseif (-not $ans.ok) { return "FAIL:the display $($cls.Display) % cannot be produced: $($ans.text)" }
    }
    if (((Get-Date) - $script:keySince).TotalSeconds -lt 2) { return "waits for the display $($cls.Display) % to stay put" }
  }
  return ""
}
# A shared job that may start right now beside the running ones, with no display change and no
# waiting for the box to empty (see the queue loop: jobs that start while an earlier turn waits).
function Fits($o) {
  if ($o.Cls.Excl -or $o.Cls.Fresh -or $o.Cls.Display -ne (ScreenKey)) { return $false }
  if ($running.Values | Where-Object { $_.Excl }) { return $false }
  if ($running.Count -ge $config.MaxJobs) { return $false }
  return ((Games-Running) + $o.Cls.Games -le $config.MaxGames)
}
function Fail-Queued($c, [string]$why) {
  $dir = Join-Path $jobs $c.Id; New-Item -ItemType Directory -Force $dir | Out-Null
  Move-Item $c.File (Join-Path $dir "job.json") -Force -ErrorAction SilentlyContinue
  "$(Get-Date -Format 'HH:mm:ss.fff') not run: $why" | Add-Content (Join-Path $dir "job.log") -Encoding utf8
  WriteJson (Join-Path $dir "done.json") ([ordered]@{ exit = 3; seconds = 0; killed = "not run: $why"; uptime = [int]((Get-Date) - $boot).TotalSeconds })
  Log "job $($c.Id) not run: $why"
  $script:done++; $script:refused++; $script:lastWork = Get-Date
}
# The copies of game folders (<GamesDir>\<build>-s<slot>[-lane<n>], about 0.55 GB each) stay for
# the next job of the same build in that slot (it then copies only what changed), up to GamesGB in
# all and - on the guest's own disk - as long as MinFreeGB stays free: beyond that the copies no
# running job uses go, least recently used first. (The guest's disk lives on the host's system disk
# while the box runs; a mapped GamesDir is a folder of the host, kept between boxes.)
$lastUse = @{}   # copy folder -> when a job last used it
$sizes = @{}     # copy folder -> its size in bytes (measured once)
function Copy-Name($spec, [int]$slot) {
  if (-not $spec.Game) { return $null }
  $h = [BitConverter]::ToString((New-Object Security.Cryptography.SHA1Managed).ComputeHash([Text.Encoding]::UTF8.GetBytes(([string]$spec.Game).ToLower()))).Replace("-", "").Substring(0, 10)
  return $h + $(if ($slot) { "-s$slot" } else { "" })   # as runjob.ps1 names it
}
# The job copy a folder belongs to: the copy itself, a missions lane (<copy>-lane<n>), or a folder a
# job's script made beside it (<copy>-A, <copy>-B for a match's sides) - all of them in use while that
# job runs. (Only "-lane<n>" was known before: a match's side folders were removed under running games.)
function Copy-Base([string]$name) { if ($name -match '^([0-9A-Fa-f]{10}(?:-s\d+)?)(?:-|$)') { return $Matches[1] }; return $name }
# Copies over the limit are removed where they hold no job up. On a mapped GamesDir (a folder of the host, with room)
# a job's start removes none - the loop removes one copy per turn, only on a turn in which no job started, with a
# heartbeat after it (a delete takes 3-4 s on a quiet box and 20-40 s with nine games running: removed inside the
# starts, a ten-job start took 2 minutes and the heartbeat stopped for 74 s, 2026-12-22). A start still removes one
# copy when the copies are more than $hardOverGB over the limit, so a long busy evening cannot fill the disk. On the
# guest's own disk a start removes as before (at most $seconds of removing; the rest on the next turns), as its free
# space must stay.
$trimLeft = $false; $startedNow = 0
$hardOverGB = 20
# The limit for game copies: <io>\games-gb.txt (one number, GB) when it holds one - so the rig's keeper can overrule the
# value the box's starter gave (-GamesGB) without a restart; absent or not a number: that value. Read at each call.
function Games-GB {
  $f = Join-Path $Io "games-gb.txt"; $v = 0.0
  $t = (Get-Content -LiteralPath $f -TotalCount 1 -ErrorAction SilentlyContinue | Out-String).Trim()
  if ($t -and [double]::TryParse($t, [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$v) -and $v -gt 0) { return $v }
  return [double]$config.GamesGB
}
# $max: at most so many copies removed (0: no count); $overGB: removed only while the copies are more than this over
# the limit; $seconds: no more removing after so long while there is room. $trimLeft says whether copies are left over.
function Free-Disk([string]$keep = "", [int]$max = 0, [double]$overGB = 0, [double]$seconds = 15) {
  $script:trimLeft = $false; $t0 = Get-Date; $removed = 0
  $all = @(Get-ChildItem $gamesDir -Directory -ErrorAction SilentlyContinue)
  foreach ($d in $all) { if (-not $sizes.ContainsKey($d.Name)) { $t = 0L; try { foreach ($f in $d.EnumerateFiles("*", [IO.SearchOption]::AllDirectories)) { $t += $f.Length } } catch { }; $sizes[$d.Name] = $t } }
  $total = 0; foreach ($d in $all) { $total += $sizes[$d.Name] }
  $gb = Games-GB; $budget = $gb * 1GB
  # the guest disk's free space counts only while the copies are on it
  function Room { return (-not $gamesOwnDisk -or (Get-PSDrive C).Free / 1GB -ge $config.MinFreeGB) }
  $script:trimLeft = $total -gt $budget
  if ($total -le $budget + $overGB * 1GB -and (Room)) { return }
  $busy = @(@($running.Values | ForEach-Object { Copy-Name $_.Spec $_.Slot }) + $keep | Where-Object { $_ })
  $old = $all | Sort-Object { $base = Copy-Base $_.Name; if ($lastUse.ContainsKey($base)) { $lastUse[$base] } else { $_.LastWriteTime } }
  foreach ($d in $old) {
    if ($total -le $budget + $overGB * 1GB -and (Room)) { break }
    if ((Room) -and (($max -and $removed -ge $max) -or ((Get-Date) - $t0).TotalSeconds -ge $seconds)) { break }
    if ($busy -contains (Copy-Base $d.Name)) { continue }
    Remove-Item $d.FullName -Recurse -Force -ErrorAction SilentlyContinue
    $total -= $sizes[$d.Name]; $sizes.Remove($d.Name); $removed++
    Log "disk: removed the game copy $($d.Name) (copies over $gb GB$(if ($overGB) { " by more than $overGB GB" }) or under $($config.MinFreeGB) GB free)"
  }
  $script:trimLeft = $total -gt $budget
}
function Start-Run($c) {
  $cls = $c.Cls; $id = $c.Id
  $muteLine = Set-GuestMute $true   # every job starts muted (also after someone unmuted by hand while looking in)
  $slot = 0; $user = $env:USERNAME
  if (-not $cls.Excl) {
    $slot = 1; while ($slots[$slot] -and $slots[$slot].Job) { $slot++ }
    $s = Slot-User $slot; $s.Job = $id; $user = $s.User
  }
  $cn = Copy-Name $c.Spec $slot; if ($cn) { $lastUse[$cn] = Get-Date }
  if ($gamesOwnDisk) { Free-Disk $cn } else { Free-Disk $cn -max 1 -overGB $hardOverGB }
  $script:startedNow++
  $dir = Join-Path $jobs $id; New-Item -ItemType Directory -Force $dir | Out-Null
  # The heartbeat says "running" BEFORE the job leaves the queue: an older rig.ps1 changes the display
  # when it sees the agent idle and the queue empty, and must never see both while a job starts.
  $script:starting = $id; Beat "running"; Start-Sleep -Milliseconds 300
  Move-Item $c.File (Join-Path $dir "job.json") -Force
  Remove-Item (Join-Path $queue "$id.alive") -ErrorAction SilentlyContinue
  "$(Get-Date -Format 'HH:mm:ss') before the job: $muteLine" | Add-Content (Join-Path $dir "audio.txt") -Encoding utf8
  $with = @($running.Keys)
  $info = [ordered]@{ slot = $slot; user = $user; caller = $cls.Caller; exclusive = $cls.Excl; display = (ScreenKey); asked = $cls.Display
    default = $defaultKey; games = $cls.Games; gamesRunning = (Games-Running); alongside = $with; limits = "$($config.MaxJobs) jobs, $($config.MaxGames) games"
    waited = [int]((Get-Date) - $c.Since).TotalSeconds; legacy = $cls.Legacy; note = $notes[$id]; started = (Get-Date).ToString("o") }
  WriteJson (Join-Path $dir "run.json") $info
  $timeout = if ($c.Spec.TimeoutMinutes) { [double]$c.Spec.TimeoutMinutes } else { 30 }
  $argList = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$runner`"", "-Dir", "`"$dir`"", "-Fresh", $(if (Box-Fresh) { "1" } else { "0" }), "-Slot", "$slot", "-Games", "`"$gamesDir`"")
  $out = Join-Path $dir "runner.txt"; $err = Join-Path $dir "runner.err.txt"
  try {
    if ($slot) { $p = Start-Process powershell -Credential $slots[$slot].Cred -LoadUserProfile -WorkingDirectory C:\work -ArgumentList $argList -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Hidden }
    else { $p = Start-Process powershell -ArgumentList $argList -RedirectStandardOutput $out -RedirectStandardError $err -PassThru -WindowStyle Minimized }
    $null = $p.Handle   # keeps the process handle, without it ExitCode stays empty after a redirected start
  } catch {
    Log "job $id could not start: $($_.Exception.Message)"
    if ($slot) { $slots[$slot].Job = $null }
    WriteJson (Join-Path $dir "done.json") ([ordered]@{ exit = 3; seconds = 0; killed = "could not start: $($_.Exception.Message)"; uptime = [int]((Get-Date) - $boot).TotalSeconds })
    $script:done++; return
  }
  foreach ($r in $running.Values) { $r.With += $id }
  $running[$id] = @{ Id = $id; Spec = $c.Spec; Cls = $cls; Proc = $p; Slot = $slot; User = $user; Games = $cls.Games; Excl = $cls.Excl; Dir = $dir
                     Start = Get-Date; Timeout = $timeout; Why = ""; With = $with; Peak = (Games-Running) + $cls.Games; Display = (ScreenKey); Changed = ""; LastSessions = "" }
  $lastServed[$cls.Caller] = Get-Date
  $script:lastWork = Get-Date
  Log "job $id ($($c.Spec.Job), $($cls.Caller)) started in slot $slot as $user, display $(ScreenKey) %, $($cls.Games) game(s), alongside $($with.Count) job(s)$(if ($cls.Excl) { ", alone: $($cls.Excl)" }), timeout $timeout min"
}
function Finish-Run($r) {
  $p = $r.Proc
  if ($r.Why) { try { $p.Kill() } catch { }; & taskkill /PID $p.Id /T /F 2>&1 | Out-Null }
  [void]$p.WaitForExit(10000)
  if ($r.Slot) { Clear-Slot $r.Slot; $slots[$r.Slot].Job = $null }
  elseif ($r.Why) { Get-Process Locoland, Setup -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue }   # it ran alone
  "$(Get-Date -Format 'HH:mm:ss') after the job: $(Set-GuestMute $true)" | Add-Content (Join-Path $r.Dir "audio.txt") -Encoding utf8
  $code = if ($r.Why) { 124 } else { $p.ExitCode }
  $secs = [int]((Get-Date) - $r.Start).TotalSeconds
  if (-not $running.Count -or $running.Count -eq 1) { Save-Screen }
  WriteJson (Join-Path $r.Dir "done.json") ([ordered]@{ exit = $code; seconds = $secs; killed = $r.Why; uptime = [int]((Get-Date) - $boot).TotalSeconds
    slot = $r.Slot; user = $r.User; display = $r.Display; displayChanged = $r.Changed; alongside = @($r.With | Select-Object -Unique); peakGames = $r.Peak })
  Log "job $($r.Id) ended: exit $code in $secs s $($r.Why)$(if ($r.Changed) { " - DISPLAY CHANGED: $($r.Changed)" })"
  $running.Remove($r.Id)
  $script:done++; $script:lastWork = Get-Date
}
function Beat($state) {
  $q = @(); $i = 0
  # a job started in this turn is in the list of the turn before until the turn ends: it is listed as running only
  foreach ($w in @($script:waitingNow | Where-Object { -not $running.Contains($_.Id) -and $_.Id -ne $script:starting })) { $i++; $q += [ordered]@{ id = $w.Id; caller = $w.Cls.Caller; pos = $i; games = $w.Cls.Games; display = $w.Cls.Display; alone = $w.Cls.Excl; why = $waitWhy[$w.Id] } }
  $rl = @(foreach ($r in $running.Values) { [ordered]@{ id = $r.Id; caller = $r.Cls.Caller; slot = $r.Slot; games = $r.Games; alone = $r.Excl; display = $r.Display; seconds = [int]((Get-Date) - $r.Start).TotalSeconds; timeout = $r.Timeout } })
  $first = if ($running.Count) { @($running.Keys)[0] } else { $null }
  $s = [ordered]@{ time = (Get-Date).ToString("o"); state = $state; job = $first; done = $done; fresh = (Box-Fresh)
                   uptime = [int]((Get-Date) - $boot).TotalSeconds; pid = $PID; screen = [GuestDisplay]::Screen()
                   proto = $Proto; display = (ScreenKey); default = $defaultKey; maxJobs = $config.MaxJobs; maxGames = $config.MaxGames
                   games = (Games-Running); running = $rl; queue = $q; needFresh = $needFresh; want = $(if ($want) { $want.n } else { 0 }) }
  WriteJson (Join-Path $agentDir "state.json") $s
}

Log "sound: $(Set-GuestMute $true)"
# The firewall's "allow access?" window (a game that listens, from a path the firewall has not seen - every slot's copy
# is one) came up over a job and took its click (2026-12-22): its notifications are off for the whole guest, all users
# and paths; nothing is let in by this (the prompt's answer would only have been asked, not given).
try { Set-NetFirewallProfile -All -NotifyOnListen False -ErrorAction Stop; Log "firewall: its notifications off (no 'allow access?' window over a job)" }
catch { Log "firewall: its notifications could not be turned off: $($_.Exception.Message)" }
Log "agent up (protocol $Proto); uptime $([int]((Get-Date) - $boot).TotalSeconds) s; idle limit $($config.IdleMinutes) min; at most $($config.MaxJobs) jobs and $($config.MaxGames) games at once; default display $defaultKey %; disk free $([int]((Get-PSDrive C).Free / 1GB)) GB; game copies in $gamesDir$(if (-not $gamesOwnDisk) { ' (a folder of the host)' })"
$script:waitingNow = @()
# A waiting job's rig.ps1 touches <id>.alive every few seconds - but not while it starts a box itself, or waits for
# another rig.ps1 to start one: a box's start took 3.5 min (2026-12-22 21:19-21:22) and the new agent withdrew two jobs
# whose callers were alive. No job is withdrawn for silence before this agent has been up 2 min (from the agent's
# start, not the guest's boot: the agent came up 220 s after it).
$agentUp = Get-Date
function Caller-Gone([string]$alive) {
  if (((Get-Date) - $script:agentUp).TotalSeconds -lt 120) { return $false }
  return (Test-Path $alive) -and ((Get-Date) - (Get-Item $alive).LastWriteTime).TotalSeconds -gt 120
}
Beat "idle"
$nextShot = Get-Date
while ($true) {
  $stop = Test-Path (Join-Path $Io "stop")
  # the running jobs: ended, cancelled, over their time
  foreach ($r in @($running.Values)) {
    if ($r.Proc.HasExited) { Finish-Run $r; continue }
    if (Test-Path (Join-Path $r.Dir "cancel")) { $r.Why = "cancelled" }
    elseif (((Get-Date) - $r.Start).TotalMinutes -ge $r.Timeout) { $r.Why = "timeout after $($r.Timeout) min" }
    if ($r.Why) { Log "job $($r.Id): $($r.Why) - killing its processes (slot $($r.Slot) only)"; Finish-Run $r }
  }
  # what the running jobs run under: the display (a peek window, or an older rig.ps1, can change it)
  $now = ScreenKey
  if ($now -ne $script:lastKey) { $script:lastKey = $now; $script:keySince = Get-Date }
  foreach ($r in $running.Values) { if ($now -ne $r.Display -and -not $r.Changed) { $r.Changed = "$(Get-Date -Format 'HH:mm:ss') the guest became $now %"; Log "job $($r.Id): the display changed under it ($($r.Display) -> $now)" } }
  if ($running.Count -and (Get-Date) -ge $nextShot) {
    $nextShot = (Get-Date).AddSeconds([Math]::Max(1, $config.ScreenSeconds))
    if ($config.ScreenSeconds -gt 0) { Save-Screen }
    # the guest's memory (for the box's memory size): in use, committed, the games' working sets
    $os = Get-CimInstance Win32_OperatingSystem
    $gs = @(Get-CimInstance Win32_Process -Filter "Name='Locoland.exe' or Name='Setup.exe'" | ForEach-Object { [int]($_.WorkingSetSize / 1MB) })
    $line = "$(Get-Date -Format 'HH:mm:ss') used $([int](($os.TotalVisibleMemorySize - $os.FreePhysicalMemory) / 1KB)) MB, committed $([int](($os.TotalVirtualMemorySize - $os.FreeVirtualMemory) / 1KB)) MB, games $($gs -join '+') MB, jobs $($running.Count)"
    # which processes have a sound stream open (the game's sound runs, only into a muted endpoint)
    $sess = Get-AudioSessions
    foreach ($r in $running.Values) {
      if ($gs.Count -gt $r.Peak) { $r.Peak = $gs.Count }
      $line | Add-Content (Join-Path $r.Dir "memory.txt") -Encoding utf8
      if ($sess -ne $r.LastSessions) { "$(Get-Date -Format 'HH:mm:ss') audio streams: $sess" | Add-Content (Join-Path $r.Dir "audio.txt") -Encoding utf8; $r.LastSessions = $sess }
    }
  }
  $script:startedNow = 0
  # the queue: start what may start, in turn
  $waiting = Read-Queue
  # A job whose rig.ps1 stopped waiting (killed, closed) is withdrawn: nobody would fetch its results,
  # and at the head of the queue it would hold everyone up. A waiting rig.ps1 touches <id>.alive every
  # few seconds; jobs of an older rig.ps1 have no such file and are kept.
  foreach ($w in @($waiting)) {
    $alive = Join-Path $queue "$($w.Id).alive"
    if (Caller-Gone $alive) {
      Fail-Queued $w "its rig.ps1 stopped waiting for it (no sign of life for 2 min)"; Remove-Item $alive -ErrorAction SilentlyContinue
      $waiting = @($waiting | Where-Object { $_.Id -ne $w.Id })
    }
  }
  $waitWhy.Clear()
  # ... and one whose rig.ps1 has shown no sign of life for 20 s is not STARTED meanwhile (its rig.ps1 touches
  # <id>.alive every 5 s or so): a caller stopped with its job still queued must not get it started with nobody to
  # receive it (2026-12-22: two jobs started a minute after their callers were stopped). It is listed, not picked.
  $silent = @()
  foreach ($w in @($waiting)) {
    $alive = Join-Path $queue "$($w.Id).alive"
    if (-not (Test-Path $alive)) { continue }
    $age = [int]((Get-Date) - (Get-Item $alive).LastWriteTime).TotalSeconds
    if ($age -gt 20) { $silent += $w; $waitWhy[$w.Id] = "its rig.ps1 shows no sign of life for $age s - not started (withdrawn at 120 s)" }
  }
  if ($silent.Count) { $waiting = @($waiting | Where-Object { $silent -notcontains $_ }) }
  if ($stop) { foreach ($w in $waiting) { $waitWhy[$w.Id] = "the box is stopping" } }
  else {
    while ($waiting.Count) {
      $c = Pick $waiting
      $why = Blocked $c
      if ($why.StartsWith("FAIL:")) { Fail-Queued $c $why.Substring(5) }
      elseif (-not $why) { Start-Run $c }
      else {
        $waitWhy[$c.Id] = $why
        # While the job whose turn it is waits for the box to empty (another display, to run alone, a
        # fresh box), the jobs queued BEFORE it that fit the display and the room start meanwhile:
        # jobs of one display go together, and the waiting job is held up by no job newer than itself.
        # (A job that waits for a fresh box also lets the jobs of older rig.ps1 scripts go first, see Blocked.)
        # For its first BackfillSeconds (rig.ps1's config) the jobs queued AFTER it that fit start too, so
        # one job that needs another display does not stop the whole queue; after that only older ones do,
        # so the waiting job is not starved.
        $freshWait = $c.Cls.Fresh -and -not (Box-Fresh) -and ((Get-Date) - $c.Since).TotalMinutes -lt 10
        $backfill = $config.BackfillSeconds -and ((Get-Date) - $c.Since).TotalSeconds -lt $config.BackfillSeconds
        # nothing queued after a job that waits for a fresh box starts meanwhile (no backfill past it)
        $fw = Fresh-Waiting $waiting
        if (($running.Count -and ($c.Cls.Excl -or $c.Cls.Fresh -or $now -ne $c.Cls.Display)) -or $freshWait) {
          foreach ($o in @($waiting | Where-Object { $_.Id -ne $c.Id -and ([string]::CompareOrdinal($_.Id, $c.Id) -lt 0 -or $backfill -or ($freshWait -and $_.Cls.Legacy)) -and
                                                     (-not $fw -or $_.Cls.Legacy -or [string]::CompareOrdinal($_.Id, $fw.Id) -lt 0) } | Sort-Object { $_.Id })) {
            if (Fits $o) { $notes[$o.Id] = "started while $($c.Id) (its turn first) waited for the box to empty: same display, $(if ([string]::CompareOrdinal($o.Id, $c.Id) -lt 0) { 'queued before it' } else { 'within its first ' + $config.BackfillSeconds + ' s' })"; Start-Run $o
                           $waiting = @($waiting | Where-Object { $_.Id -ne $o.Id }) }
          }
        }
        foreach ($w in $waiting) {
          if ($w.Id -eq $c.Id) { continue }
          $waitWhy[$w.Id] = if ($fw -and $w.Id -ne $fw.Id -and [string]::CompareOrdinal($w.Id, $fw.Id) -gt 0) {
            "held behind $($fw.Id), which needs a fresh box: nothing queued after it starts until it has run" }
            else { "waits its turn: $($c.Id) goes first" }
        }
        break
      }
      $waiting = @($waiting | Where-Object { $_.Id -ne $c.Id })
      if ($want -and $running.Count) { $want = $null; Remove-Item (Join-Path $agentDir "display-want.json") -ErrorAction SilentlyContinue }
    }
    if (-not $waiting.Count) { $needFresh = $null }
  }
  $script:waitingNow = @(@($waiting) + $silent | Sort-Object { $_.Id })   # the silent ones listed too, with their reason
  if ($running.Count -or $waiting.Count -or $silent.Count) { $lastWork = Get-Date }
  if ($stop -and -not $running.Count) { Log "stop asked"; break }
  if (((Get-Date) - $lastWork).TotalMinutes -ge $config.IdleMinutes) { Log "idle for $($config.IdleMinutes) min - shutting down"; break }
  Beat $(if ($running.Count) { "running" } else { "idle" })
  # copies over the limit: one per turn in which no job started, and a heartbeat after it
  if ($trimLeft -and -not $startedNow) { Free-Disk "" -max 1; Beat $(if ($running.Count) { "running" } else { "idle" }) }
  Start-Sleep -Milliseconds 500
}
Beat "stopping"
if ($NoShutdown) { Log "agent ends (-NoShutdown)"; foreach ($n in @($slots.Keys)) { Clear-Slot $n }; return }
Log "shutting down"
shutdown /s /t 1 /f
