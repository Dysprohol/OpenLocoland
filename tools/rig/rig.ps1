# The test rig: runs the game's tests inside Windows Sandbox, off the user's screen.
# See docs/dev/working.md "The test rig" for what it covers and what it cannot do.
#
# One sandbox (the "box") serves every session's jobs from one queue: the first job starts it, it
# stays up until -Stop or until it has been idle for -IdleMinutes (it shuts itself down then). Only
# one Windows Sandbox can run on the machine at a time. Inside, the agent runs several jobs at once
# (guest\agent.ps1 says which may share the box and which run alone): quiet game and mission runs side
# by side, each as a guest user of its own; an installer, a script, a visible run, a run with sound
# or -Exclusive alone. A job that needs a Windows no earlier job has touched (-Job setup, or -Fresh)
# waits until the box is empty, which is then restarted (the queue is kept). Every job runs under
# the display it asked for - one that names none under the default (the box's starting size, 100 %);
# the agent asks for a display only while no job runs, and the rig.ps1 of any waiting job makes it.
# The box never shows on the user's screen: it is started with no window
# (wsb start) and its client window lives on a Win32 desktop of the rig's own, which is never shown,
# so nothing flashes, takes the focus or gets a taskbar button.
#
#   .\tools\rig\rig.ps1 -Job missions -Game build\game [-TestArgs @{ Quick = $true }]
#   .\tools\rig\rig.ps1 -Job game -Game build\game -TestArgs @{ Map = "maps\l01\l01.map"; WaitFor = "test map: loaded"; ClickOk = 1; SetFull = 0 }
#   .\tools\rig\rig.ps1 -Job game -Game build\game -Resolution 1366x768 -Registry @{ FrameLimit = 0 } -TestArgs @{ ... }
#   .\tools\rig\rig.ps1 -Job setup -Setup build\setup\OpenLocoland-...-Setup.exe [-SetupArgs "--auto"]
#   .\tools\rig\rig.ps1 -Job probe [-Resolution 1920x1080] [-Scale 200]
#   .\tools\rig\rig.ps1 -Job game -Game build\game -Exclusive -TestArgs @{ ... }   # the box to itself
#   .\tools\rig\rig.ps1 -Status | -Monitors | -Look | -Peek [-Front] | -Hide | -Stop | -Kill   (tools\rig\peek.cmd = -Peek)
#   .\tools\rig\rig.ps1 -LinkBuild | -ShowWsb | -ShowGuestPath <path> [-Place <file>]
#
# Where the rig keeps its things. By default the rig's home (the queue, the locks, the box's io
# folder) is <host folder>\rig - the host folder is the one that holds the main checkout - and the box
# sees only the host folder. A file rig-place.json in the host folder (beside the main checkout; it
# is the machine's, never part of the repository) may put the test's writing on another disk:
#   { "home": "<folder>", "second": "<folder>", "games": "<folder>", "builds": "<folder>" }
#   home    the rig's home instead of <host folder>\rig. <host folder>\rig then becomes a link to it
#           (a directory junction this script makes), so a rig.ps1 older than the move, still in an
#           older worktree, finds the same queue and locks; this script refuses to run while
#           <host folder>\rig is a folder of its own (two homes would mean two queues)
#   second  a second host folder, mapped read-only as C:\host2: game folders, Setup, scripts and
#           tools under it are given to the box from there
#   games   mapped read-write as C:\rig\games: the guest's copies of game folders (and with them the
#           games' own writing: logs, Screens, saves) live there instead of on the guest's disk, which
#           Windows keeps on the system disk; they stay between boxes
#   builds  where -LinkBuild points a worktree's build folder (<builds>\<worktree>; under second)
# Every key is optional; a folder named there that is missing (its disk not connected) stops every
# command with a plain message - nothing falls back to the system disk on its own.
#
# -Game        the built game folder (build.py --target); read-only for the box, copied inside
# -Tools       the tools folder whose test_game.ps1 / test_missions.ps1 run (default: this repository's),
#              e.g. another worktree's, to test its build with its own scripts
# -CallerName  who queues, for the turns between callers (default: the worktree this script is in) - for a
#              session that queues through another worktree's rig.ps1 (give -Tools and -Out of its own too)
# -TestArgs    parameters of tools\test_game.ps1 (-Job game) or tools\test_missions.ps1 (-Job missions);
#              the box runs THIS repository's tools\ (a worktree's own scripts)
# -Registry    values set under the guest's HKCU\SOFTWARE\Gromada\Locoland (or -RegistryKey) before
#              the run, e.g. @{ FrameLimit = 0; FpsCounter = 1 }; the guest's key starts empty each job
# -Resolution  the guest's screen WxH for this job (the box window's size); without it the job runs
#              under the box's default size (its starting size, or -DefaultResolution)
# -Scale       the guest's display scale in % for this job (default 100): only the scale of a host
#              monitor (the box window is put on it) - said plainly when no host monitor has it; see
#              -Monitors. Jobs with another display than the running ones wait until the box is empty.
# -Shared      (-Job script) the script runs alongside other jobs instead of alone: only for a script
#              that drives its games through test_game.ps1 / window messages, never the real cursor,
#              and changes nothing the whole guest shares (the registry, the display, the scale)
# -Exclusive   the job runs alone in the box (nothing else runs while it runs; it waits for the
#              running jobs to end) - for a timing measurement or anything that touches the whole guest.
#              Installer, script, visible, -Sound jobs run alone anyway.
# -Out         where the job's results go (default build\rig\<job id> of this repository)
# -Timeout     minutes before the job is killed inside the box (default 30)
# -Fresh       run in a newly started box (always for -Job setup)
# -SetupArgs   Setup's options for -Job setup (default --silent; --auto = its window, installing by
#              itself); Setup is copied in and marked as downloaded (Zone.Identifier) unless -NoMotw;
#              the installed game then runs mission 1 unless -NoGame
# -Parallel    (-Job missions) how many missions run at once, each lane with its own copy of the game
#              (default 8; 1 = one after another, as on the host)
# -Sound       let this job's sound out (it plays on the host's speakers): the guest's playback is
#              muted from the box's start and before every job, never the host's mixer
# -Script      (-Job script) a .ps1 under the host folder run inside the box; -ScriptArgs its parameters
# -MemoryMB    the box's memory (default 24576, set when it starts): the guest uses 1.9 GB idle and about
#              0.25 GB more per game running (file cache besides); the host gives only what the guest touches
# -MaxJobs     at most this many jobs at once in the box (default 10; set when it starts)
# -MaxGames    at most this many games at once (default 12; a missions job counts its lanes; set when
#              it starts; a single job larger than that still runs, alone)
# -DefaultResolution  the display a job that names none runs under (default 1920x1080, so the jobs of a
#              busy round share one display; "" = the box's starting size, which follows the host's window)
# -GamesGB     the guest keeps copies of game folders for the next job of the same build up to this
#              many GB (default 96; set when it starts) - the guest's disk lives on the host's disk. It must
#              hold the copies of the builds in use: some twenty branches at once made 104 copies, about 72 GB
# -MaxWait     minutes a job may wait in the queue before this script withdraws it (default 120)
# -IdleMinutes the box shuts itself down after this long without a job (default 10; set when it starts)
# -DgVoodoo    values set in the guest's copy of dgVoodoo.conf, e.g. @{ OutputAPI = "d3d11warp" } - since v0.2.15 a
#              --dev build's draw\dgVoodoo\dgVoodoo.conf, and dgVoodoo2 draws only with -Registry @{ DrawLayer = "dgVoodoo" }
#              (GraphicsApi 0 is LocoFixDraw now; its own WARP: -Registry @{ DrawLayerWarp = 1 })
# -Warp        the same as -DgVoodoo @{ OutputAPI = "d3d11warp" }: Direct3D 11 in software (WARP). The box
#              itself always has the GPU: Windows Sandbox 0.8 ignores <VGpu>Disable</VGpu>
# -Status      the box, its agent, the running jobs and the queue with why each waits
# -Withdraw <id>  take a job that is still WAITING out of the queue (never a running one: that ends normally or with
#              its own -Timeout); its own waiting rig.ps1, if any, then stops saying so instead of queuing it again
# -Monitors    the host's monitors and their scales
# -Look        the guest's screen as a picture (taken every 5 s while a job runs), opened
# -Peek        a window onto the box on YOUR desktop, minimised to a taskbar button (-Front: shown at once).
#              It takes the session over: the job goes on, but the guest has that window's size and
#              scale while it is open. Closing it closes only the view; the rig connects its own hidden
#              client again (and puts back the size the last job asked for). -Hide closes it for you.
# -Stop        shut the box down (the running jobs finish first; queued ones wait for the next box);
#              -Kill stops it at once
# -Network     the box gets the network (Windows Sandbox's own, behind this computer's NAT): for a job that
#              must reach another machine (the two-machines network match test) and nothing else. A box has
#              no network by default; a job with -Network needs a box started with it, a job without needs one
#              started without - otherwise nothing is queued and the call says so (-Restart [-Network] when
#              the box is idle). -Restart without -Network gives the box back with no network.
# -Restart     once no job runs or waits, a new box with THIS rig.ps1's agent (after the rig changed;
#              -MaxJobs / -MaxGames / -MemoryMB take effect then)
# -LinkBuild   this worktree's build folder becomes a link to <builds>\<worktree> (rig-place.json): only
#              when it is missing or empty - a build folder with files is left as it is
# -ShowWsb     the box's configuration as Start-Box would give it to Windows Sandbox; nothing started,
#              nothing written
# -ShowGuestPath  how a host path is seen inside the box (or why it cannot be); nothing written
# -Place       (with -ShowWsb / -ShowGuestPath only) another place file to read instead of rig-place.json
param(
  [ValidateSet("", "probe", "game", "missions", "setup", "script")][string]$Job = "",
  [string]$Game = "", [string]$Tools = "", [hashtable]$TestArgs = @{}, [hashtable]$Registry = @{}, [string]$RegistryKey = "",
  [int]$Scale = 0, [string]$Resolution = "",
  [string]$Setup = "", [string]$SetupArgs = "--silent", [switch]$NoMotw, [switch]$NoGame,
  [string]$Script = "", [hashtable]$ScriptArgs = @{},
  [hashtable]$DgVoodoo = @{}, [switch]$Warp, [switch]$Sound, [int]$Parallel = 0, [int]$MemoryMB = 24576,
  [string]$Out = "", [double]$Timeout = 30, [switch]$Fresh, [int]$IdleMinutes = 10,
  [switch]$Exclusive, [switch]$Shared, [int]$MaxJobs = 10, [int]$MaxGames = 12, [double]$GamesGB = 96, [string]$DefaultResolution = "1920x1080", [double]$MaxWait = 120,
  [switch]$Status, [string]$Withdraw = "", [switch]$Monitors, [switch]$Look, [Alias("Show")][switch]$Peek, [switch]$Front, [switch]$Hide, [switch]$Stop, [switch]$Kill, [switch]$Restart,
  [switch]$LinkBuild, [switch]$Network, [switch]$ShowWsb, [string]$ShowGuestPath = "", [string]$Place = "", [string]$CallerName = ""
)
$ErrorActionPreference = "Stop"
$rigDir = $PSScriptRoot
$repo = Split-Path (Split-Path $rigDir)
# The host folder mapped read-only as C:\host: the folder that holds the main checkout (and with it
# every worktree kept inside it, every build folder, the test maps). A linked worktree is known by
# its .git, a file that points into the main checkout's .git\worktrees\<name>.
# $caller - who queues: the worktree this script is in (the agent takes turns between callers).
$main = $repo; $caller = "main"
$dotGit = Join-Path $repo ".git"
if ((Test-Path -LiteralPath $dotGit -PathType Leaf) -and
    ("$(Get-Content -LiteralPath $dotGit -TotalCount 1)" -match '^gitdir:\s*(.+?)[\\/]\.git[\\/]worktrees[\\/][^\\/]+\s*$')) {
  $main = [IO.Path]::GetFullPath($Matches[1]); $caller = Split-Path $repo -Leaf
}
if ($CallerName) { $caller = $CallerName }   # a session queuing through another worktree's rig.ps1 keeps its own turn
$hostRoot = Split-Path $main
$steam = "C:\Program Files (x86)\Steam\steamapps\common\Locoland"   # mapped read-only as C:\steam
$desktop = "OpenLocolandRig"

function Say($s) { "[rig $(Get-Date -Format 'HH:mm:ss')] $s" }
# whatever stops this script says why and where, also when its output goes to a file
trap { Say "rig.ps1 stopped: $($_.Exception.Message) $($_.InvocationInfo.PositionMessage -replace '\s+', ' ')"; break }

# A path with the links on its way (directory junctions, symbolic links) followed to where its
# files really are; the part that does not exist yet is kept as written.
function Real-Path([string]$full) {
  for ($hop = 0; $hop -lt 16; $hop++) {
    $p = $full; $next = $null
    while ($p -and -not $next) {
      $i = Get-Item -LiteralPath $p -Force -ErrorAction SilentlyContinue
      if ($i -and $i.LinkType -in "Junction", "SymbolicLink" -and @($i.Target).Count) {
        $t = [string]@($i.Target)[0] -replace '^\\\\\?\\', ''
        if (-not [IO.Path]::IsPathRooted($t)) { $t = Join-Path (Split-Path $p) $t }
        $next = [IO.Path]::GetFullPath($t.TrimEnd('\') + $full.Substring($p.Length))
      }
      $parent = Split-Path $p; if ($parent -eq $p) { break }; $p = $parent
    }
    if (-not $next) { return $full }
    $full = $next
  }
  return $full
}
function Under([string]$full, [string]$root) { return ($root -and $full.StartsWith($root.TrimEnd('\') + "\", [StringComparison]::OrdinalIgnoreCase)) }

# The rig's place (see the header): rig-place.json in the host folder, or today's defaults without it.
# The rig's home holds the box's io folder (mapped read-write as C:\rig\io), its state, the last
# start's desktop log. Not under %LOCALAPPDATA%: Windows Sandbox fails to start ("path not found",
# 0x80070003) with a .wsb or a mapped folder there. Inside the read-only C:\host it is fine (the
# nested read-write mapping wins).
$dry = [bool]($ShowWsb -or $ShowGuestPath)
if ($Place -and -not $dry) { throw "-Place is only for -ShowWsb / -ShowGuestPath: every job and command uses the one place file, so all callers share one home" }
$placeFile = if ($Place) { [IO.Path]::GetFullPath($Place) } else { Join-Path $hostRoot "rig-place.json" }
$oldHome = Join-Path $hostRoot "rig"
$home_ = $oldHome; $second = ""; $gamesDir = ""; $buildsDir = ""
if (Test-Path -LiteralPath $placeFile -PathType Leaf) {
  try { $pl = Get-Content -LiteralPath $placeFile -Raw | ConvertFrom-Json } catch { throw "the rig's place file $placeFile is not valid JSON: $($_.Exception.Message)" }
  foreach ($k in @($pl.PSObject.Properties)) {
    if ($k.Name -notin "home", "second", "games", "builds") { throw "the rig's place file $placeFile has '$($k.Name)', which is none of home, second, games, builds" }
    $v = [string]$k.Value
    if (-not $v) { continue }
    if (-not ($v -match '^[A-Za-z]:\\')) { throw "the rig's place file ${placeFile}: $($k.Name) '$v' is not a full path with a drive letter" }
    if ($v -match '["<>&]') { throw "the rig's place file ${placeFile}: $($k.Name) '$v' has a character the box's configuration cannot carry (a double quote, <, > or &)" }
    $v = [IO.Path]::GetFullPath($v).TrimEnd('\')
    if ($v -match '^[A-Za-z]:$') { throw "the rig's place file ${placeFile}: $($k.Name) is a whole disk ($v\) - give a folder of its own, so the box sees nothing else of that disk" }
    switch ($k.Name) { "home" { $home_ = $v } "second" { $second = $v } "games" { $gamesDir = $v } "builds" { $buildsDir = $v } }
  }
  if ($buildsDir -and -not (Under $buildsDir $second) -and -not (Under $buildsDir $hostRoot)) {
    throw "the rig's place file ${placeFile}: builds '$buildsDir' is under neither second nor $hostRoot - the box could not see the builds there" }
}
$moved = -not [string]::Equals($home_, $oldHome, [StringComparison]::OrdinalIgnoreCase)
$io = [IO.Path]::Combine($home_, "io")   # not Join-Path: it fails at once on a drive that is not there
$boxFile = [IO.Path]::Combine($home_, "box.json")
$roots = "$hostRoot$(if ($second) { " or $second" })"   # what the box sees of the host, for messages

# Before any command (not the dry ones): every folder of the place is there, and the old home is a
# link to the new one - or nothing runs.
function Check-Place {
  foreach ($d in @($home_, $second, $gamesDir, $buildsDir) | Where-Object { $_ }) {
    $root = [IO.Path]::GetPathRoot($d)
    if (-not (Test-Path -LiteralPath $root)) { throw "the rig's place file $placeFile names $d, but the disk $root is not there - nothing was started. Connect it, or take the place file away to use $oldHome on this disk" }
  }
  foreach ($d in @($home_, $second, $gamesDir, $buildsDir) | Where-Object { $_ }) { New-Item -ItemType Directory -Force $d | Out-Null }
  if (-not $moved) { return }
  $i = Get-Item -LiteralPath $oldHome -Force -ErrorAction SilentlyContinue
  if (-not $i) {
    New-Item -ItemType Junction -Path $oldHome -Target $home_ | Out-Null
    Say "$oldHome is now a link to the rig's home $home_ (rig-place.json), for the rig.ps1 of older worktrees"
    return
  }
  # the same folder whatever the spelling of its path: a mark of the home read back through the link
  $mark = [IO.Path]::Combine($home_, "home.id")
  if (-not (Test-Path -LiteralPath $mark)) { [guid]::NewGuid().ToString() | Set-Content -LiteralPath $mark -Encoding ascii }
  $same = $false
  if ($i.LinkType) { try { $same = (Get-Content -LiteralPath $mark -Raw) -eq (Get-Content -LiteralPath ([IO.Path]::Combine($oldHome, "home.id")) -Raw -ErrorAction Stop) } catch { } }
  if (-not $same) {
    throw "the rig's home is $home_ (rig-place.json), but $oldHome is $(if ($i.LinkType) { "a link to $(@($i.Target)[0])" } elseif ($i.PSIsContainer) { 'a folder of its own' } else { 'a file' }): a rig.ps1 older than the move would keep its queue and locks there and could start a box of its own. Rename it (nothing in it is needed by the new home) and run again - this script then puts a link to the new home in its place"
  }
}
if (-not $dry) {
  if (-not ($Kill -or $Monitors)) { Check-Place }   # -Kill works whatever the place (the box is not in a folder)
  if (-not ("RigHost" -as [type])) { Add-Type -TypeDefinition (Get-Content (Join-Path $rigDir "RigHost.cs") -Raw) -ReferencedAssemblies System.Drawing }
}

# A host path as the box sees it: under the host folder C:\host\..., under the second folder
# C:\host2\..., in the Steam original C:\steam\...; $null when the box cannot see it. The links on the
# way are followed first (a worktree's build folder may be a link onto the second disk), so the box is
# given the folder where the files really are.
function GuestPath([string]$p) {
  $full = [IO.Path]::GetFullPath($(if ([IO.Path]::IsPathRooted($p)) { $p } else { Join-Path (Get-Location) $p }))
  $real = Real-Path $full
  if ($second -and (Under $real (Real-Path $second))) { $r = (Real-Path $second).TrimEnd('\'); return "C:\host2\" + $real.Substring($r.Length + 1) }
  $hr = Real-Path $hostRoot
  if (Under $real $hr) { return "C:\host\" + $real.Substring($hr.TrimEnd('\').Length + 1) }
  if ($full.StartsWith($hostRoot + "\", [StringComparison]::OrdinalIgnoreCase)) { return "C:\host\" + $full.Substring($hostRoot.Length + 1) }
  if ($full.StartsWith($steam, [StringComparison]::OrdinalIgnoreCase)) { return "C:\steam" + $full.Substring($steam.Length) }
  return $null
}

# The box is started with wsb.exe, Windows Sandbox's command line (in the Sandbox app, 0.8.114 here;
# its "wsb" alias is not registered for the user, so it is found through the package's folder):
# `wsb start` makes the sandbox with no window at all, and `wsb connect`, started on the rig's own
# desktop, gives it the client the guest needs - the user logs on only once a client connects, and
# the game needs a connected session (DirectDraw fails in a disconnected one). A box started that way
# outlives its client: when the client is closed, or the user opens his own window to look (which
# takes the session over), the rig connects a new one on its desktop before the next job.
# Without wsb.exe the rig falls back to WindowsSandbox.exe <file>.wsb on its desktop; that box ends
# when its client is closed.
function WsbExe {
  $k = Get-ChildItem "HKCU:\Software\Classes\Local Settings\Software\Microsoft\Windows\CurrentVersion\AppModel\Repository\Packages" -ErrorAction SilentlyContinue |
    Where-Object { $_.PSChildName -like "MicrosoftWindows.WindowsSandbox_*_x64__*" } | Select-Object -Last 1
  if ($k) { $f = Join-Path (Get-ItemProperty $k.PSPath).PackageRootFolder "wsb.exe"; if (Test-Path $f) { return $f } }
  return $null
}
$wsbExe = WsbExe
function BoxIds { if ($wsbExe) { @(& $wsbExe list 2>$null | Where-Object { $_ -match '^[0-9a-f-]{36}$' }) } else { @() } }
$script:clientWait = 60   # seconds Attach-One waits for a client (300 after a restart this script asked for)
function Clients { @(Get-Process WindowsSandboxRemoteSession -ErrorAction SilentlyContinue) }
function BoxRunning { if ($wsbExe) { return [bool](BoxIds).Count } else { return [bool](Clients).Count } }
# box.json read again a moment later when another rig.ps1 is writing it (a read in the middle of a write
# is not valid JSON); null when there is no box file
function Read-Box {
  for ($i = 0; $i -lt 10; $i++) {
    if (-not (Test-Path $boxFile)) { return $null }
    try { return (Get-Content $boxFile -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop) } catch { }
    # a file two writers left with the object twice: the first whole object counts
    try { $raw = Get-Content $boxFile -Raw -ErrorAction Stop; $cut = $raw.IndexOf("}`n{"); if ($cut -lt 0) { $cut = $raw.IndexOf("}`r`n{") }
          if ($cut -gt 0) { return ($raw.Substring(0, $cut + 1) | ConvertFrom-Json -ErrorAction Stop) } } catch { }
    Start-Sleep -Milliseconds 200
  }
  throw "$boxFile could not be read as JSON (another rig.ps1 kept writing it)"
}
# box.json written whole: to a file of its own, then moved over the old one, so two rig.ps1 writing at
# once leave one whole object, never a mix
function Write-Box($obj) {
  $tmp = "$boxFile.$PID.tmp"
  ($obj | ConvertTo-Json) | Set-Content $tmp -Encoding utf8
  Move-Item $tmp $boxFile -Force
}
function AgentState {
  $f = Join-Path $io "agent\state.json"
  # read again a moment later when it is being swapped (the agent rewrites it every half second)
  $s = $null
  for ($i = 0; $i -lt 4 -and -not $s; $i++) {
    if ($i) { Start-Sleep -Milliseconds 150 }
    if (Test-Path $f) { try { $s = Get-Content $f -Raw -ErrorAction Stop | ConvertFrom-Json } catch { $s = $null } }
  }
  if (-not $s) { return $null }
  $s | Add-Member age ((Get-Date) - [datetime]$s.time).TotalSeconds -PassThru
}
function BoxUp { $s = AgentState; return ($s -and $s.age -lt 90 -and $s.state -ne "stopping" -and (BoxRunning)) }
function Queued { @(Get-ChildItem (Join-Path $io "queue") -Filter *.json -ErrorAction SilentlyContinue) }
# the box's client windows: the rig's, on its own desktop, and the user's own (-Peek)
function HiddenClient { [void][RigHost]::SandboxWindows($desktop); [RigHost]::ClientWindow($desktop) }
function UserClient { [RigHost]::ClientWindow($null) }
function ClientWidth($h) { if ($h -eq [IntPtr]::Zero) { return 0 }; $c = New-Object RigHost+RECT; [void][RigHost]::GetClientRect($h, [ref]$c); return $c.R }

# What is wrong with the box's client, "" when nothing: the user's own window holds the session, or
# exactly one client runs and its window on the rig's desktop is connected. Two clients or more take
# the session from each other: the guest follows one of them, the window sized may be another, and
# while the session is lost the guest has no sound device.
function Client-Problem {
  $n = (Clients).Count
  if ($n -eq 1 -and (ClientWidth (HiddenClient)) -gt 700) { return "" }
  if ((UserClient) -ne [IntPtr]::Zero) { return "" }
  if ($n -gt 1) { return "$n clients of the box run at once (they take the session from each other)" }
  return "the box has no connected client"
}
# Makes sure one client is connected on the rig's desktop (wsb boxes). One that lost its session (the
# "connection lost - reconnect?" box, 620x320), or several at once, are closed and one connected. The
# user's own window, when he has one open, is left alone: it holds the session. One rig.ps1 at a time
# connects (client.lock): the others wait and look again (-NoWait: they go on at once).
function Attach-Client([switch]$NoWait) {
  if (-not $wsbExe) { return }
  if ((UserClient) -ne [IntPtr]::Zero) { Say "your own window onto the box is open: the box shows there, and the guest has that window's size and scale"; return }
  if (-not (Client-Problem)) { return }
  $lock = $null; $until = (Get-Date).AddSeconds(150)
  try {
    while (-not ($lock = Try-Lock "client.lock")) {
      if ($NoWait -or -not (Client-Problem)) { return }   # another rig.ps1 connects it, or has
      if ((Get-Date) -gt $until) { throw "the rig's client lock stayed held for 150 s (another rig.ps1 connecting the box's client)" }
      Start-Sleep -Seconds 1
    }
    if ((UserClient) -ne [IntPtr]::Zero) { return }
    $why = Client-Problem; if (-not $why) { return }
    $id = (BoxIds) | Select-Object -First 1
    if (-not $id) { if ($NoWait) { return }; throw "no box" }   # a box being restarted has none for a while: the waiting caller looks again
    if ((Clients).Count -gt 1) { Say "$why - closing them and connecting one" }
    Attach-One $id
  } finally { if ($lock) { $lock.Dispose() } }
}
function Attach-One([string]$id) {
  Clients | Stop-Process -Force -ErrorAction SilentlyContinue   # none of them is the user's (checked above)
  Start-Sleep -Milliseconds 500
  $r = [RigHost]::Run($wsbExe, ('"' + $wsbExe + '" connect --id ' + $id), $desktop)
  if ($r -le 0) { throw "wsb connect did not start (error $(-$r))" }
  # 60 s for a box that runs; after a restart this script asked for, $script:clientWait (300 s: a new box's client
  # took 90-120 s on 2026-12-22, and a caller that gave up at 60 s left its job dead first in the queue), with a
  # line every 30 s, and once more from the start (a new connection, 120 s) before it gives up
  $wait = $script:clientWait
  foreach ($try in 1, 2) {
    $start = Get-Date; $deadline = $start.AddSeconds($wait); $next = 30
    do {
      Start-Sleep -Milliseconds 500; $h = HiddenClient
      $el = ((Get-Date) - $start).TotalSeconds
      if ($wait -gt 60 -and $el -ge $next) { Say "  the box's client is not connected yet ($([int]$el) of $wait s)"; $next += 30 }
    } while ((ClientWidth $h) -le 700 -and (Get-Date) -lt $deadline)
    if ((ClientWidth $h) -gt 700) { break }
    if ($h -ne [IntPtr]::Zero) { [void][RigHost]::Capture($h, (Join-Path $home_ "client-error.png")) }
    if ($try -eq 2) { throw "the box's client did not connect in $($script:clientWait) s, nor in 120 s more after connecting again (its window: $home_\client-error.png)" }
    Say "the box's client did not connect in $wait s - connecting it again"
    Clients | Stop-Process -Force -ErrorAction SilentlyContinue; Start-Sleep -Seconds 1
    $r = [RigHost]::Run($wsbExe, ('"' + $wsbExe + '" connect --id ' + $id), $desktop)
    if ($r -le 0) { throw "wsb connect did not start (error $(-$r))" }
    $wait = 120
  }
  # a new client has the default size: the display the last job asked for is made again
  $b = Read-Box
  if ($b -and $b.display) {
    $deadline = (Get-Date).AddSeconds(30); do { Start-Sleep -Milliseconds 500 } while (-not (AgentState).screen -and (Get-Date) -lt $deadline)
    Say "client connected again - $(Set-BoxDisplay $b.display.res $b.display.scale)"
  }
}
function Close-Clients([int]$grace = 10) {
  $deadline = (Get-Date).AddSeconds($grace)
  while ((Clients).Count -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }
  Clients | Stop-Process -Force -ErrorAction SilentlyContinue
  Get-Process WindowsSandbox -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
}
function Kill-Box {
  foreach ($id in BoxIds) { & $wsbExe stop --id $id 2>&1 | Out-Null }
  Close-Clients 2   # a box started without wsb.exe ends with its client
  $deadline = (Get-Date).AddSeconds(30)
  while ((Get-Process vmmemWindowsSandbox -ErrorAction SilentlyContinue) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }
}
function Stop-Box([int]$wait = 60) {
  if (-not (BoxRunning)) { Close-Clients 0; return "no box running" }
  New-Item -ItemType File -Force (Join-Path $io "stop") | Out-Null   # the agent finishes the running job first
  $deadline = (Get-Date).AddSeconds($wait)
  $s = AgentState; if ($s -and $s.state -eq "running") { $deadline = $deadline.AddMinutes(30) }
  while ((BoxRunning) -and (Get-Date) -lt $deadline) { Start-Sleep -Seconds 1 }
  $how = "shut down by its agent"
  if (BoxRunning) { Kill-Box; $how = "stopped from the host (the agent did not shut it down)" }
  Close-Clients
  Remove-Item (Join-Path $io "stop") -ErrorAction SilentlyContinue
  return $how
}

# The box's configuration for Windows Sandbox (also box.wsb): the host folder read-only as C:\host,
# the io folder read-write as C:\rig\io, the Steam original read-only as C:\steam, and with
# rig-place.json the second folder read-only as C:\host2 and the games folder read-write as C:\rig\games.
function Box-Config {
  $agent = GuestPath (Join-Path $rigDir "guest\agent.ps1")
  if (-not $agent) { throw "the rig must live under $roots (it is mapped into the box from there)" }
  if ($agent -match '[ "]') { throw "the agent's path in the box has a space or a quote: $agent" }
  $maps = @("<MappedFolder><HostFolder>$hostRoot</HostFolder><SandboxFolder>C:\host</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>",
            "<MappedFolder><HostFolder>$io</HostFolder><SandboxFolder>C:\rig\io</SandboxFolder><ReadOnly>false</ReadOnly></MappedFolder>")
  if (Test-Path $steam) { $maps += "<MappedFolder><HostFolder>$steam</HostFolder><SandboxFolder>C:\steam</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>" }
  if ($second) { $maps += "<MappedFolder><HostFolder>$second</HostFolder><SandboxFolder>C:\host2</SandboxFolder><ReadOnly>true</ReadOnly></MappedFolder>" }
  if ($gamesDir) { $maps += "<MappedFolder><HostFolder>$gamesDir</HostFolder><SandboxFolder>C:\rig\games</SandboxFolder><ReadOnly>false</ReadOnly></MappedFolder>" }
  $gpu = "Enable"   # Disable is ignored by Windows Sandbox 0.8.114 (the guest keeps the GPU) - -Warp instead
  # no double quotes anywhere: the text goes to wsb.exe on its command line
  return "<Configuration><VGpu>$gpu</VGpu><Networking>$(if ($Network) { 'Enable' } else { 'Disable' })</Networking><AudioInput>Disable</AudioInput><VideoInput>Disable</VideoInput>" +
         "<ClipboardRedirection>Disable</ClipboardRedirection><PrinterRedirection>Disable</PrinterRedirection><MemoryInMB>$MemoryMB</MemoryInMB>" +
         "<MappedFolders>$($maps -join '')</MappedFolders>" +
         "<LogonCommand><Command>powershell -NoProfile -ExecutionPolicy Bypass -WindowStyle Minimized -File $agent</Command></LogonCommand></Configuration>"
}

function Start-Box {
  if (BoxRunning) {
    # a busy box (many games at once) can be late with its heartbeat: wait for it up to 3 minutes
    $late = (Get-Date).AddMinutes(3)
    while (-not (BoxUp) -and (BoxRunning) -and (Get-Date) -lt $late) { Start-Sleep -Seconds 3 }
    if (BoxUp) { Attach-Client; return }
    if (-not (BoxRunning)) { return Start-Box }
    throw "a Windows Sandbox is running that is not the rig's, or its agent does not answer - only one can run at a time; close it, or rig.ps1 -Kill"
  }
  Close-Clients 0   # a client left from a box that shut itself down
  Remove-Item $boxFile -ErrorAction SilentlyContinue   # the old box's display request is not this one's
  # The io folder is kept: jobs other sessions queued wait for the new box, finished jobs wait for
  # their callers to fetch them. A job the old box was running when it went is marked as ended so.
  New-Item -ItemType Directory -Force (Join-Path $io "agent"), (Join-Path $io "queue"), (Join-Path $io "jobs") | Out-Null
  Get-ChildItem (Join-Path $io "agent") -File | Where-Object { $_.Name -ne "agent.log" } | Remove-Item -Force -ErrorAction SilentlyContinue
  if (Test-Path (Join-Path $io "agent\agent.log")) { Move-Item (Join-Path $io "agent\agent.log") (Join-Path $io "agent\agent-previous-box.log") -Force }
  Remove-Item (Join-Path $io "stop") -ErrorAction SilentlyContinue
  foreach ($d in @(Get-ChildItem (Join-Path $io "jobs") -Directory -ErrorAction SilentlyContinue)) {
    # results nobody fetched for a day (their caller was gone) are dropped
    if ((Test-Path (Join-Path $d.FullName "done.json")) -and $d.LastWriteTime -lt (Get-Date).AddDays(-1)) { Remove-Item $d.FullName -Recurse -Force -ErrorAction SilentlyContinue; continue }
    if (-not (Test-Path (Join-Path $d.FullName "done.json"))) {
      (@{ exit = 125; seconds = 0; killed = "the box stopped while the job ran" } | ConvertTo-Json -Compress) | Set-Content (Join-Path $d.FullName "done.json") -Encoding utf8 }
  }
  $q = @(Queued).Count; if ($q) { Say "$q job(s) of earlier calls wait in the queue for this box" }
  $cfg = [ordered]@{ IdleMinutes = $IdleMinutes; ScreenSeconds = 5; MaxJobs = $MaxJobs; MaxGames = $MaxGames; GamesGB = $GamesGB; BackfillSeconds = 180; DefaultResolution = $DefaultResolution }
  if ($gamesDir) { $cfg.GamesDir = "C:\rig\games" }   # the guest's copies of game folders on the mapped folder (agent.ps1)
  $cfg | ConvertTo-Json | Set-Content (Join-Path $io "agent\config.json") -Encoding utf8
  $gpu = "Enable"
  $config = Box-Config
  $wsbFile = Join-Path $home_ "box.wsb"
  Set-Content $wsbFile $config -Encoding utf8
  [RigHost]::Watch($true)   # logs the user's desktop during the start, minimises any sandbox window there
  $t = Get-Date
  # what the box sees of the host (a box started by an older rig.ps1 has neither: no C:\host2, game copies on its own
  # disk) - written before the start, not after it: a start whose client step failed while the box came up left no
  # box.json, and every display asked of that box then failed (2026-12-22)
  $b = @{ started = $t.ToString("o"); vgpu = $gpu; wsb = [bool]$wsbExe; network = [bool]$Network }
  if ($second) { $b.host2 = $second }
  if ($gamesDir) { $b.games = $gamesDir }
  Write-Box $b
  try {
    if ($wsbExe) {
      $out = (& $wsbExe start --config $config 2>&1) -join " "
      $id = ([regex]::Match($out, '[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}')).Value
      if (-not $id) { throw "wsb start: $out" }
      Say "box $id started with no window (vGPU $gpu); its client goes on the rig's own desktop '$desktop'"
      $script:clientWait = 300
      try { Attach-Client } finally { $script:clientWait = 60 }
    } else {
      $pid_ = [RigHost]::Start($wsbFile, $desktop)
      if ($pid_ -le 0) { throw "WindowsSandbox.exe did not start (error $(-$pid_))" }
      Say "box starting (no wsb.exe: WindowsSandbox.exe $pid_ on the rig's own desktop '$desktop', vGPU $gpu)"
    }
    $deadline = (Get-Date).AddSeconds(180)
    while (-not (AgentState) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }
  } finally {
    [RigHost]::StopWatch()
    $ev = [RigHost]::Events()
    $ev | Set-Content (Join-Path $home_ "start-desktop-events.txt") -Encoding utf8
    $shown = @($ev | Where-Object { $_ -match "SHOWN" })
    if ($shown.Count) { Say "a sandbox window came up on your desktop during the start: $($shown -join ' | ')" }
  }
  if (-not (AgentState)) {
    $h = HiddenClient; if ($h -ne [IntPtr]::Zero) { [void][RigHost]::Capture($h, (Join-Path $home_ "start-error.png")) }
    Kill-Box; throw "the box's agent did not come up in 180 s - box stopped (its window: $home_\start-error.png)"
  }
  Say "box up in $([int]((Get-Date) - $t).TotalSeconds) s"
}

# The guest's screen is the box window's client area (remote desktop with dynamic resolution) and its
# scale is the scale of the host monitor the window is on - nothing inside the guest can change either
# (guest\display.ps1 says why). So a resolution is made by sizing the window (it stays on the rig's
# desktop, invisible) and a scale by putting it on a host monitor of that scale. The agent's heartbeat
# says what the guest got; when that is not what was asked, the job is not run.
# -Idle (the agent's request): the window is sized only while no job runs - should a job start
# meanwhile, nothing more is changed and OperationCanceledException is thrown.
function Set-BoxDisplay([string]$res, [int]$scale, [switch]$Idle) {
  if ((UserClient) -ne [IntPtr]::Zero) { throw "your own window onto the box is open - the guest's display follows it; rig.ps1 -Hide first" }
  $nc = (Clients).Count
  if ($nc -gt 1) { throw "$nc clients of the box run at once: the guest follows only one of them and the window sized could be another - not sized (a waiting rig.ps1 closes them and connects one)" }
  $win = HiddenClient
  if ($win -eq [IntPtr]::Zero) { throw "the box's window was not found" }
  function Still-Idle { if (-not $Idle) { return }; $st = AgentState; if ($st -and @($st.running | Where-Object { $_ }).Count) { throw (New-Object OperationCanceledException "a job started in the box meanwhile") } }
  $mons = [RigHost]::Monitors()
  $list = ($mons | ForEach-Object { $_.ToString() }) -join "; "
  # the primary monitor when it has the scale, else the first that has it; no scale asked means 100 %: the
  # agent waits for 100 % then, so the window must go onto a monitor of 100 % whichever is the primary (with
  # the primary at 150 % and the other at 100 % the box was put on the primary, the guest stayed at 150 % and
  # every job waited for ever)
  $need = if ($scale) { $scale } else { 100 }
  $mon = $mons | Where-Object { $_.Scale -eq $need } | Sort-Object { -not $_.Primary } | Select-Object -First 1
  if (-not $mon) { throw "scale $need % cannot be produced: the guest takes the scale of the host monitor its window is on, and the host's monitors are: $list (give the job -Scale with one of those)" }
  $s = AgentState
  if ($s.screen -notmatch '^(\d+)x(\d+)@(\d+)$') { throw "no screen in the agent's heartbeat (an agent older than this rig - rig.ps1 -Stop and start again)" }
  if ($res) { if ($res -notmatch '^(\d+)x(\d+)$') { throw "-Resolution '$res' is not WxH" }; $w = [int]$Matches[1]; $h = [int]$Matches[2] }
  else { $null = $s.screen -match '^(\d+)x(\d+)@'; $w = [int]$Matches[1]; $h = [int]$Matches[2] }
  $want = "${w}x${h}@$($mon.Dpi)"
  Still-Idle
  $b = Read-Box
  if (-not $b) { $b = [pscustomobject]@{} }   # no box.json (a box whose start did not write it): the display is the first entry
  $b | Add-Member display ([pscustomobject]@{ res = "${w}x$h"; scale = $scale }) -Force
  Write-Box $b
  # A display counts only once the guest has kept it for 3 s: the client changes its own size a
  # moment after a move between monitors of different scales, and a job must not start on a passing one.
  function Held([string]$want) {
    $until = (Get-Date).AddSeconds(3)
    while ((Get-Date) -lt $until) { Start-Sleep -Milliseconds 500; if ((AgentState).screen -ne $want) { return $false } }
    return $true
  }
  if ($s.screen -eq $want -and (Held $want)) { return "guest display $w x $h at $($mon.Scale) % (as it was)" }
  # First onto the monitor: on one of another scale Windows resizes the window by the scales' ratio
  # (WM_DPICHANGED) right after the move, so the size is set only once that is over.
  $tl = [RigHost]::TopLeft($win)
  if ($tl[0] -lt $mon.X -or $tl[0] -ge $mon.X + $mon.W -or $tl[1] -lt $mon.Y -or $tl[1] -ge $mon.Y + $mon.H) {
    Still-Idle; [RigHost]::Move($win, $mon.X, $mon.Y); Start-Sleep -Milliseconds 1500 }
  # The client area holds the guest's screen and the window's own title strip; both sizes are
  # corrected from what the guest gets.
  $cw = $w; $ch = $h + [int](33 * $mon.Dpi / 96); $placed = ""
  for ($try = 1; $try -le 5; $try++) {
    Still-Idle
    $placed = [RigHost]::Place($win, $mon.X, $mon.Y, $cw, $ch)
    $deadline = (Get-Date).AddSeconds(10)
    do { Start-Sleep -Milliseconds 500; $s = AgentState } while ($s.screen -ne $want -and (Get-Date) -lt $deadline)
    if ($s.screen -eq $want -and (Held $want)) { return "guest display $w x $h at $($mon.Scale) % (window $placed on $($mon.Name)$(if ($try -gt 1) { ", try $try" }))" }
    $s = AgentState
    if ($s.screen -match '^(\d+)x(\d+)@(\d+)$' -and [int]$Matches[3] -eq $mon.Dpi) { $cw += $w - [int]$Matches[1]; $ch += $h - [int]$Matches[2] }
    elseif ($s.screen -notmatch '^(\d+)x(\d+)@(\d+)$') { break }
    if ($cw -le 200 -or $ch -le 200 -or $cw -gt $mon.W * 2 -or $ch -gt $mon.H * 2) { break }
  }
  throw "display $w x $h at $($mon.Scale) % cannot be produced: the guest shows $($s.screen) (window $placed on $($mon.Name)); the window cannot be larger than the host's screens allow - host monitors: $list"
}

# ---- what a waiting rig.ps1 does for the agent (protocol 2): any caller that waits serves it,
# whosever job it is, one at a time (a lock file of its own)
function Try-Lock([string]$name) { try { return [IO.File]::Open((Join-Path $home_ $name), 'OpenOrCreate', 'ReadWrite', 'None') } catch { return $null } }
function Read-Json([string]$f) { try { return Get-Content $f -Raw -ErrorAction Stop | ConvertFrom-Json } catch { return $null } }
# The agent asks for a display only while no job runs (agent\display-want.json); the answer goes to
# agent\display-done.json.
function Serve-Display {
  # nothing asked, or a question seen answered already (neither file written since): nothing is parsed
  $wi = Get-Item -LiteralPath (Join-Path $io "agent\display-want.json") -ErrorAction SilentlyContinue; if (-not $wi) { return }
  $di = Get-Item -LiteralPath (Join-Path $io "agent\display-done.json") -ErrorAction SilentlyContinue
  $key = "$($wi.LastWriteTimeUtc.Ticks)/$(if ($di) { $di.LastWriteTimeUtc.Ticks })"
  if ($key -eq $script:displaySeen) { return }
  $w = Read-Json (Join-Path $io "agent\display-want.json"); if (-not $w) { return }
  $d = Read-Json (Join-Path $io "agent\display-done.json"); if ($d -and [int]$d.n -eq [int]$w.n) { $script:displaySeen = $key; return }
  # while the user's own window onto the box is open the guest has that window's display: the job
  # waits (it is not failed) until the window is closed
  if ((UserClient) -ne [IntPtr]::Zero) { if (-not $script:saidPeek) { Say "job $($w.for) waits for its display: your own window onto the box is open (close it, or rig.ps1 -Hide)"; $script:saidPeek = $true }; return }
  $l = Try-Lock "display.lock"; if (-not $l) { return }
  try {
    $d = Read-Json (Join-Path $io "agent\display-done.json"); if ($d -and [int]$d.n -eq [int]$w.n) { return }
    # sized only with one connected client (else the window sized may not be the one the guest
    # follows); until then the request stays unanswered and is tried again on the next pass
    if (Client-Problem) { Attach-Client -NoWait; if (Client-Problem) { return } }
    $ok = $true
    try { $text = Set-BoxDisplay $w.res $(if ([int]$w.scale -eq 100) { 0 } else { [int]$w.scale }) -Idle }
    catch [OperationCanceledException] { Say "the display for job $($w.for) was left as it is: $($_.Exception.Message) (the agent asks again once the box is empty)"; return }
    catch {
      # an error of this script (not one of the reasons above) names where it came from, not only PowerShell's words
      $ok = $false; $text = $_.Exception.Message
      if ($_.InvocationInfo -and $_.InvocationInfo.ScriptName -eq $PSCommandPath -and $_.FullyQualifiedErrorId -notmatch '^(System\.Management\.Automation\.)?RuntimeException$') {
        $text = "the host's display step failed in rig.ps1 line $($_.InvocationInfo.ScriptLineNumber) ($($_.InvocationInfo.Line.Trim())): $text" }
    }
    $f = Join-Path $io "agent\display-done.json"
    ([ordered]@{ n = [int]$w.n; ok = $ok; text = "$text"; by = $caller } | ConvertTo-Json -Compress) | Set-Content "$f.tmp" -Encoding utf8; Move-Item "$f.tmp" $f -Force
    Say "the display for job $($w.for): $text"
    $script:served = $true
  } finally { $l.Dispose() }
}
# A job that needs a fresh Windows is next and the box is empty: the box is restarted (the queue
# is kept, so the job runs first in the new box).
function Serve-Fresh($s) {
  # $s: the agent's state the caller has just read (read again under the lock)
  if (-not $s -or -not $s.needFresh -or @($s.running).Count) { return }
  # a lock of its own: an older rig.ps1 holds the start lock while it waits for an empty queue, which
  # here would never come
  $l = Try-Lock "fresh.lock"; if (-not $l) { return }
  try {
    $s = AgentState; if (-not $s -or -not $s.needFresh -or @($s.running).Count) { return }
    Say "job $($s.needFresh) needs a fresh Windows and the box is empty - restarting the box (queued jobs wait for the new one): $(Stop-Box)"
    try { Start-Box }
    catch {
      # a box that came up without its client yet is not a reason to give the job up: the waiting goes on, and the
      # client watch below connects it; a box that did not come up ends this rig.ps1 (its job is withdrawn then)
      if (-not (BoxUp)) { throw }
      Say "the new box is up, but: $($_.Exception.Message) - waiting on; the client is connected again meanwhile"
    }
    $script:served = $true
  } finally { $l.Dispose() }
}
function Show-Status($s) {
  if ([int]$s.proto -lt 2) { return }
  Say "  display $($s.display) % (a job naming none gets $($s.default) %); $($s.games) of $($s.maxGames) games, $(@($s.running).Count) of $($s.maxJobs) jobs"
  foreach ($r in @($s.running)) { Say "  running: $($r.id) ($($r.caller)) $(if ($r.slot) { "slot $($r.slot)" } else { 'ALONE: ' + $r.alone }), $($r.games) game(s), $($r.seconds) s of its $($r.timeout) min" }
  foreach ($q in @($s.queue)) { Say "  waiting $($q.pos): $($q.id) ($($q.caller)) - $($q.why)" }
  if ($s.needFresh) { Say "  a fresh box is wanted for $($s.needFresh) (any waiting rig.ps1 restarts it once the box is empty)" }
}

# ---- commands
if ($ShowGuestPath) {
  $g = GuestPath $ShowGuestPath
  if ($g) { Say "$ShowGuestPath -> $g"; return }
  Say "$ShowGuestPath cannot be seen inside the box: it is under neither $roots (the folders mapped into the box)$(if (Test-Path -LiteralPath $placeFile -PathType Leaf) { " - place file $placeFile" })"
  exit 1
}
if ($ShowWsb) {
  Say "the box's configuration (place file: $(if (Test-Path -LiteralPath $placeFile -PathType Leaf) { $placeFile } else { "none - $placeFile is not there" }); home $home_; nothing started, nothing written):"
  Box-Config
  return
}
if ($LinkBuild) {
  $b = Join-Path $repo "build"
  if (-not $buildsDir) { Say "the rig's place names no folder for builds: $b stays where it is"; return }
  $i = Get-Item -LiteralPath $b -Force -ErrorAction SilentlyContinue
  if ($i -and $i.LinkType) { Say "$b is a link to $(@($i.Target)[0]) already"; return }
  if ($i -and @(Get-ChildItem -LiteralPath $b -Force | Select-Object -First 1).Count) { throw "$b holds files: it is left as it is (move its builds first, or keep them there) - not linked" }
  $target = Join-Path $buildsDir $caller
  New-Item -ItemType Directory -Force $target | Out-Null
  if ($i) { Remove-Item -LiteralPath $b -Force }   # an empty folder
  New-Item -ItemType Junction -Path $b -Target $target | Out-Null
  Say "$b is now a link to $target (builds and results of this worktree go there)"
  return
}
if ($Monitors) { [RigHost]::Monitors() | ForEach-Object { Say $_.ToString() }; Say "scales the box can have: $((([RigHost]::Monitors() | ForEach-Object { "$($_.Scale) %" }) | Sort-Object -Unique) -join ', ')"; return }
if ($Kill) { Kill-Box; Say "killed; sandboxes running: $((BoxIds).Count), clients: $((Clients).Count)"; return }
if ($Stop) { Say (Stop-Box); return }
if ($Restart) {
  # a new box with THIS rig's agent (e.g. after the rig changed), once the running one is idle: the
  # start lock is held meanwhile, so no rig.ps1 starts or replaces a box under it
  $lock = $null; $deadline = (Get-Date).AddMinutes($MaxWait)
  try {
    while (-not $lock) { $lock = Try-Lock "start.lock"; if (-not $lock) { if ((Get-Date) -gt $deadline) { throw "the start lock stayed held" }; Start-Sleep 1 } }
    while ((BoxRunning) -and (((AgentState).state -ne "idle") -or (Queued).Count)) {
      if ((Get-Date) -gt $deadline) { throw "the box did not become idle in $MaxWait min - not restarted" }
      Start-Sleep 2
    }
    if (BoxRunning) { Say "the box is idle and nothing waits - $(Stop-Box)" }
    Start-Box
    Say "box up with this rig's agent (protocol $((AgentState).proto))"
  } finally { if ($lock) { $lock.Dispose() } }
  return
}
if ($Withdraw) {
  # a waiting job out of the queue - by its id, so a session or control need not find the waiting rig.ps1's process
  $wq = Join-Path $io "queue\$Withdraw"
  if (Test-Path (Join-Path $io "jobs\$Withdraw")) { Say "job $Withdraw has started (or ended) - not withdrawn: a running job is never taken out (it ends normally or by its -Timeout)"; return }
  if (-not (Test-Path "$wq.json")) { Say "job $Withdraw is not in the queue - nothing withdrawn"; return }
  New-Item -ItemType File -Force "$wq.withdrawn" | Out-Null   # its own rig.ps1 sees this and stops instead of queuing it again
  Remove-Item "$wq.json", "$wq.alive" -ErrorAction SilentlyContinue
  Start-Sleep -Seconds 3
  if (Test-Path (Join-Path $io "jobs\$Withdraw")) { Say "job $Withdraw started in the moment it was withdrawn - it runs; let it end" }
  else { Say "job $Withdraw withdrawn from the queue" }
  return
}
if ($Status) {
  if (Test-Path -LiteralPath $placeFile -PathType Leaf) {
    $b = Read-Box
    Say "place ($placeFile): home $home_$(if ($second) { "; C:\host2 = $second" })$(if ($gamesDir) { "; game copies in $gamesDir" })$(if ($buildsDir) { "; builds in $buildsDir" })$(if ($b -and (BoxRunning)) { " - the running box: $(if ($b.host2) { "C:\host2 = $($b.host2)" } else { 'no C:\host2' }), game copies $(if ($b.games) { "in $($b.games)" } else { 'on its own disk' })" })"
  }
  if (-not (BoxRunning)) { Say "no box running$(if ((Clients).Count) { " ($((Clients).Count) client window(s) left - rig.ps1 -Stop closes them)" })"; return }
  $s = AgentState
  Say "box $((BoxIds) -join ','): $(if ($s) { "agent $($s.state)$(if ($s.job) { " ($($s.job))" }), $($s.done) job(s) done, fresh $($s.fresh), guest screen $($s.screen), up $($s.uptime) s, heartbeat $([int]$s.age) s ago" } else { 'no agent heartbeat' })"
  $yours = (UserClient) -ne [IntPtr]::Zero; $rigs = (Clients).Count - [int]$yours
  Say "clients: rig's $(if ($rigs -gt 1) { "$rigs AT ONCE - they take the session from each other, the guest follows only one of them and a display asked of the host fails; the next waiting rig.ps1 closes them and connects one" } elseif ((ClientWidth (HiddenClient)) -gt 700) { 'connected' } else { 'not connected' }), yours $(if ($yours) { 'OPEN' } else { 'none' })"
  if ($s -and [int]$s.proto -ge 2) { Say "agent protocol $($s.proto): several jobs at once"; Show-Status $s }
  else {
    if ($s) { Say "agent protocol 1 (started by an older rig.ps1): one job at a time, in the order queued" }
    Queued | ForEach-Object { Say "queued: $($_.BaseName)" }
  }
  return
}
if ($Look) {
  $png = Join-Path $io "agent\screen.png"
  if (Test-Path $png) { Say "the guest's screen at $((Get-Item $png).LastWriteTime.ToString('HH:mm:ss')) (taken every 5 s while a job runs): $png"; Invoke-Item $png } else { Say "no picture of the guest's screen yet" }
  return
}
if ($Peek) {
  if (-not $wsbExe -or -not (BoxRunning)) { Say "no box to look into$(if (-not $wsbExe) { ' (and no wsb.exe: the box''s window cannot be opened twice)' })"; return }
  if ((UserClient) -ne [IntPtr]::Zero) { Say "your window onto the box is already open"; return }
  $id = (BoxIds) | Select-Object -First 1
  if ($Front) { Start-Process $wsbExe -ArgumentList @("connect", "--id", $id) }
  else {
    # minimised without activation; the watcher minimises the window again whenever it shows itself
    # in the first 20 s (the client restores itself once while it connects)
    [RigHost]::Watch($true)
    [void][RigHost]::Run($wsbExe, ('"' + $wsbExe + '" connect --id ' + $id), $null)
    $deadline = (Get-Date).AddSeconds(20); while ((Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }
    [RigHost]::StopWatch()
  }
  Say "a window onto the box is $(if ($Front) { 'open' } else { 'on your taskbar (Windows Sandbox), minimised' }). While it is open the box shows there and the guest has its size and scale; a running job goes on. Its sound is muted inside the guest - the guest's own speaker icon (bottom right in that window) unmutes it until the next job starts. Closing the window closes only the view, not the box."
  return
}
if ($Hide) {
  $u = UserClient
  while ($u -ne [IntPtr]::Zero) { $procId = 0; [void][RigHost]::SandboxWindows($null); $p = Get-Process WindowsSandboxRemoteSession | Where-Object { $_.MainWindowHandle -eq $u }; if ($p) { $p | Stop-Process -Force } else { break }; Start-Sleep 1; $u = UserClient }
  if (BoxRunning) { Attach-Client; Say "the session is back with the rig's own (hidden) window" } else { Say "no box running" }
  return
}
if (-not $Job) { Get-Help $PSCommandPath; return }

# ---- one job
if ($Job -eq "setup") { $Fresh = $true }
if ($Resolution -and $Resolution -notmatch '^\d+x\d+$') { throw "-Resolution '$Resolution' is not WxH" }
if ($Scale -and -not ([RigHost]::Monitors() | Where-Object { $_.Scale -eq $Scale })) {
  throw "scale $Scale % cannot be produced: the guest takes the scale of the host monitor its window is on, and the host's monitors are: $(([RigHost]::Monitors() | ForEach-Object { $_.ToString() }) -join '; ')" }
# One session at a time starts, replaces or re-attaches a box (the start lock). A box that is up with
# its client connected needs none of that: the job is queued straight away.
function Ensure-Box {
  if ((BoxUp) -and -not (Client-Problem)) { return }
  $lock = $null
  try {
    $deadline = (Get-Date).AddMinutes(40)
    while (-not $lock) {
      $lock = Try-Lock "start.lock"
      if (-not $lock) {
        # someone else may be starting it meanwhile
        if ((BoxUp) -and -not (Client-Problem)) { return }
        if ((Get-Date) -gt $deadline) { throw "the rig's start lock was held for 40 min" }; Start-Sleep 1 }
    }
    Start-Box
  } finally { if ($lock) { $lock.Dispose() } }
}
# A job that runs alone (or in a fresh box) empties the box and holds every job queued after it. Where the rig is shared
# by many sessions, <home>\alone-gate names (first line) a list file of the callers let through, one per line; while the
# gate exists such a job of a caller not on the list is refused here, before a box is started or the job queued. No gate: no check.
$gate = Join-Path $home_ "alone-gate"
if (Test-Path -LiteralPath $gate) {
  $why = if ($Job -eq "setup") { "-Job setup (a fresh box)" } elseif ($Fresh) { "-Fresh" } elseif ($Job -eq "script" -and -not $Shared) { "a script job without -Shared" } elseif ($Sound) { "-Sound" } elseif ($Exclusive) { "-Exclusive" }
         elseif ($Job -eq "game" -and ($TestArgs.Visible -or $TestArgs.Screen -or "$($TestArgs.SetFull)" -eq "1" -or "$($TestArgs.Steps)" -match '(^|,)\s*[AQ]')) { "a visible game run" } else { "" }
  if ($why) {
    $list = (Get-Content -LiteralPath $gate -TotalCount 1 -ErrorAction SilentlyContinue | Out-String).Trim()
    $ok = $list -and @(Get-Content -LiteralPath $list -ErrorAction SilentlyContinue | ForEach-Object { $_.Trim() }) -contains $caller
    if (-not $ok) { throw "REFUSED: $why runs alone in the box and holds every job queued after it - it goes only when the rig's keeper has let '$caller' through (named in $(if ($list) { $list } else { 'the list the gate names' })). A script that drives its games by window messages only: add -Shared." }
  }
}
Ensure-Box
$agent = AgentState
$proto = if ($agent -and $agent.proto) { [int]$agent.proto } else { 1 }
if ($proto -lt 2) {
  # A box whose agent an older rig.ps1 supplied: one job at a time, the display made by the caller
  # while the box is idle - as that rig.ps1 does it.
  Say "the running box has an older agent (protocol 1, started by an older rig.ps1): jobs run one at a time there, as before"
  $lock = $null
  try {
    $deadline = (Get-Date).AddMinutes(40)
    while (-not $lock) { $lock = Try-Lock "start.lock"; if (-not $lock) { if ((Get-Date) -gt $deadline) { throw "the rig's start lock was held for 40 min" }; Start-Sleep 1 } }
    if ($Fresh -and (BoxRunning)) {
      $s = AgentState
      if (-not ($s -and $s.fresh -and -not (Queued).Count)) { Say "a fresh Windows is needed - closing the running box (after its running job): $(Stop-Box)" }
      Start-Box
    }
    if ([int](AgentState).proto -lt 2) {
      if ($Resolution -or $Scale) {
        $deadline = (Get-Date).AddMinutes($Timeout + 30)
        while (((AgentState).state -ne "idle" -or (Queued).Count) -and (Get-Date) -lt $deadline) { Start-Sleep 2 }
        Say (Set-BoxDisplay $Resolution $Scale)
      } else { Say "this job names no display: under that older agent it runs under whatever the guest has now ($((AgentState).screen) - width x height @ dpi)" }
    }
  } finally { if ($lock) { $lock.Dispose() } }
  $proto = if ((AgentState).proto) { [int](AgentState).proto } else { 1 }
}

$id = "{0:yyyyMMdd-HHmmss}-{1}-{2}" -f (Get-Date), $Job, (Get-Random -Maximum 9999)
$toolsDir = if ($Tools) { $Tools } else { Join-Path $repo "tools" }
$spec = [ordered]@{ Job = $Job; TimeoutMinutes = $Timeout; Runner = (GuestPath (Join-Path $rigDir "guest\runjob.ps1")); Tools = (GuestPath $toolsDir); Proto = 2; Caller = $caller }
if (-not $spec.Tools) { throw "-Tools must be under $roots" }
if ($Scale) { $spec.Scale = $Scale }
if ($Resolution) { $spec.Resolution = $Resolution }
if ($Exclusive) { $spec.Exclusive = $true }
if ($Shared) { $spec.Shared = $true }
if ($Fresh) { $spec.Fresh = $true }
if ($TestArgs.Count) { $spec.Args = $TestArgs }
if ($Registry.Count) { $spec.Registry = $Registry }
if ($RegistryKey) { $spec.RegistryKey = $RegistryKey }
if ($Warp) { $DgVoodoo["OutputAPI"] = "d3d11warp" }
if ($Sound) { $spec.Sound = $true }
if ($Job -eq "missions") { $spec.Parallel = if ($Parallel) { $Parallel } else { 8 } }
if ($DgVoodoo.Count) { $spec.DgVoodoo = $DgVoodoo }
if ($Game) {
  if (-not (Test-Path (Join-Path $Game "Locoland.exe"))) { throw "no Locoland.exe in $Game" }
  $g = GuestPath $Game
  if (-not $g) {
    # outside the mapped folder: copied into the io folder (removed with the box)
    $stage = Join-Path $io "stage\$id"; Say "the game is outside $roots - copying it into the rig's folder"
    robocopy (Resolve-Path $Game) $stage /E /NFL /NDL /NJH /NJS /NP /MT:16 | Out-Null
    $g = "C:\rig\io\stage\$id"
  }
  $spec.Game = $g
}
if ($Job -eq "setup") {
  $s = GuestPath $Setup; if (-not $s) { throw "-Setup must be under $roots" }
  $spec.Setup = $s; $spec.SetupArgs = $SetupArgs; $spec.Steam = "C:\steam"
  if ($NoMotw) { $spec.NoMotw = $true }
  if ($NoGame) { $spec.NoGame = $true }
}
if ($Job -eq "script") { $spec.Script = GuestPath $Script; if (-not $spec.Script) { throw "-Script must be under $roots" }; if ($ScriptArgs.Count) { $spec.ScriptArgs = $ScriptArgs } }
$specText = $spec | ConvertTo-Json -Depth 5
# a job with files on the second folder needs a box that has it mapped (one started with this place)
if (@($spec.Game, $spec.Tools, $spec.Runner, $spec.Setup, $spec.Script) | Where-Object { "$_" -like "C:\host2\*" }) {
  $b = Read-Box
  if ($b -and -not [string]::Equals("$($b.host2)", $second, [StringComparison]::OrdinalIgnoreCase)) {
    throw "the running box has $(if ($b.host2) { "$($b.host2) as C:\host2, not $second" } else { 'no second folder (C:\host2): it was started by a rig.ps1 older than rig-place.json, or before the place file named it' }) - and this job's files are there. Wait until the box is idle, then rig.ps1 -Restart starts one with this place (nothing was queued)" }
}
# a job runs only in a box of its own network setting (-Network): never another's job in a box with the network
$b = Read-Box
if ($b -and (BoxRunning) -and ([bool]$b.network -ne [bool]$Network)) {
  throw "the running box has $(if ($b.network) { 'the network' } else { 'no network' }) and this job $(if ($Network) { 'asks for it (-Network)' } else { 'must not have it' }) - nothing was queued. When the box is idle: rig.ps1 -Restart$(if ($Network) { ' -Network' })" }
$q = Join-Path $io "queue\$id"
# <id>.alive beside the job: touched while this script waits, so the agent can withdraw a job whose
# caller is gone (it would hold up the queue for nobody)
function Queue-Job { $specText | Set-Content "$q.tmp" -Encoding utf8; New-Item -ItemType File -Force "$q.alive" | Out-Null; Move-Item "$q.tmp" "$q.json" -Force }
Queue-Job
Say "job $id queued$(if ((Queued).Count -gt 1) { " ($((Queued).Count - 1) other(s) in the queue)" })"
$jobDir = Join-Path $io "jobs\$id"; $doneFile = Join-Path $jobDir "done.json"
$queuedAt = Get-Date; $deadline = $null; $n = 0; $said = ""; $requeued = 0
# A waiting rig.ps1 must cost next to nothing (twenty or thirty wait at once): the done file is looked
# at every second; the agent's state is parsed every 2 s and only when the agent wrote it since; the
# client every 2 s, the rig's desktop first (the user's has hundreds of windows); `wsb list` (20 s and
# more on a loaded host) only when the agent's heartbeat has stalled for 30 s.
# A waiting caller outlives a box that is down for a while - its own restart for a fresh-box job above all (the old
# box stopping, the new one not up, no client yet): what fails meanwhile (no box, no client, the display not set) is
# said and tried again on the next turns; only 300 s of failing in a row end it (2026-12-22: a -Fresh job's caller
# died on "no box" in the restart it had asked for, and its job ran with nobody to receive it).
$script:boxDown = $null; $script:boxDownSaid = 0
function Box-Try([scriptblock]$what, [string]$doing) {
  try { & $what; if ($script:boxDown) { Say "the box answers again ($doing)" }; $script:boxDown = $null; return $true }
  catch {
    if (-not $script:boxDown) { $script:boxDown = Get-Date; $script:boxDownSaid = -30 }
    $el = [int]((Get-Date) - $script:boxDown).TotalSeconds
    if ($el -gt 300) { throw "the box did not come back in 300 s ($doing): $($_.Exception.Message)" }
    if ($el - $script:boxDownSaid -ge 30) { Say "the box is not ready (${doing}: $($_.Exception.Message)) - waiting on, $el of 300 s"; $script:boxDownSaid = $el }
    return $false
  }
}
$stateFile = Join-Path $io "agent\state.json"; $stateSeen = [datetime]::MinValue; $s = $null; $script:watch = $null
try { while (-not (Test-Path $doneFile)) {
  Start-Sleep -Seconds 1; $n++
  if ($n % 5 -eq 0 -and (Test-Path "$q.json")) { try { (Get-Item "$q.alive" -ErrorAction Stop).LastWriteTime = Get-Date } catch { New-Item -ItemType File -Force "$q.alive" | Out-Null } }
  if ($n % 10 -eq 0) {
    $beat = (Get-Item -LiteralPath $stateFile -ErrorAction SilentlyContinue).LastWriteTime
    if ((-not $beat -or ((Get-Date) - $beat).TotalSeconds -gt 30) -and -not (BoxRunning)) {
      # the box went: while the job only waited, a new box takes it (the queue is kept); a job that ran is lost
      if ((Test-Path "$q.json") -and -not (Test-Path $jobDir)) {
        if (-not $script:boxDown) { Say "the box went away while job $id waited - starting a new one" }
        if (Box-Try { Ensure-Box } "starting a new box") { $stateSeen = [datetime]::MinValue }
        continue
      }
      throw "the box went away during job $id"
    }
  }
  # the client must stay connected (a game cannot start in a disconnected session): when a peek window
  # was closed, the client lost its session or several clients run, one is connected again at once.
  # One waiting rig.ps1 watches it (client-watch.lock, held while it waits); the others take the
  # watch over when that one is gone.
  if ($n % 10 -eq 2 -and -not $script:watch) { $script:watch = Try-Lock "client-watch.lock" }
  if ($n % 2 -eq 0 -and $script:watch) { $why = Client-Problem; if ($why -and (BoxRunning)) { if (-not $script:boxDown) { Say "$why - connecting the rig's own again" }; [void](Box-Try { Attach-Client -NoWait } "connecting the box's client") } }
  if ($n % 2 -eq 0) {
    $wt = (Get-Item -LiteralPath $stateFile -ErrorAction SilentlyContinue).LastWriteTime
    if ($wt -ne $stateSeen) { $stateSeen = $wt; $s = AgentState }
    if ($s -and [int]$s.proto -ge 2) {
      $script:served = $false
      [void](Box-Try { Serve-Display } "setting the box's display"); [void](Box-Try { Serve-Fresh $s } "restarting the box for a fresh-box job")
      if ($script:served) { $s = AgentState }
    }
  }
  # an older rig.ps1 that started a new box empties the io folder: the job is queued again
  if (-not (Test-Path "$q.json") -and -not (Test-Path $jobDir) -and (Test-Path "$q.withdrawn")) {
    Remove-Item "$q.withdrawn" -ErrorAction SilentlyContinue; throw "job $id was withdrawn from the queue (rig.ps1 -Withdraw) - not run"
  }
  if (-not (Test-Path "$q.json") -and -not (Test-Path $jobDir)) {
    if ($requeued -ge 3) { throw "job $id disappeared from the queue three times (an older rig.ps1 starting new boxes?) - giving up" }
    $requeued++; Say "job $id is no longer in the queue nor running (the io folder was emptied - an older rig.ps1 started a new box) - queued again"; Queue-Job; continue
  }
  # where the job is: running (and how), or waiting (and why)
  $line = ""
  if (Test-Path $jobDir) {
    $r = if ($s) { @($s.running) | Where-Object { $_.id -eq $id } } else { $null }
    if ($r) { $line = "job $id running $(if ($r.slot) { "in slot $($r.slot) beside $(@($s.running).Count - 1) other job(s)" } else { "alone in the box" }), display $($r.display) %" }
    elseif (-not $s -or [int]$s.proto -lt 2) { $line = "job $id running" }
    if (-not $deadline) { $deadline = (Get-Date).AddMinutes($Timeout + 5) }
  } elseif ($s -and [int]$s.proto -ge 2) {
    $w = @($s.queue) | Where-Object { $_.id -eq $id }
    if ($w) { $line = "job $id waiting ($($w.pos) of $(@($s.queue).Count)): $($w.why)" }
  }
  if ($line -and $line -ne $said) { Say $line; $said = $line }
  if (-not (Test-Path $jobDir) -and ((Get-Date) - $queuedAt).TotalMinutes -gt $MaxWait) {
    Remove-Item "$q.json", "$q.alive" -ErrorAction SilentlyContinue
    if (-not (Test-Path $jobDir)) { throw "job $id waited $MaxWait min without starting - withdrawn from the queue ($said)" }
  }
  if ($deadline -and (Get-Date) -gt $deadline) { New-Item -ItemType File -Force (Join-Path $jobDir "cancel") | Out-Null; Say "job ${id} over its time - cancel asked"; $deadline = (Get-Date).AddMinutes(2) }
} } finally {
  if ($script:watch) { $script:watch.Dispose(); $script:watch = $null }
  # stopped while its job still waited (Ctrl+C, the window closed, an error): the job goes out of the queue now, so
  # the box does not start it with nobody to receive it (a killed process does not get here: the agent's 20 s rule)
  if (-not (Test-Path $doneFile) -and -not (Test-Path $jobDir) -and (Test-Path "$q.json")) {
    Remove-Item "$q.json", "$q.alive" -ErrorAction SilentlyContinue
    if (-not (Test-Path $jobDir)) { Write-Host "[rig] job $id withdrawn from the queue: this rig.ps1 stopped before it started" }
  }
}
Start-Sleep -Milliseconds 500
Remove-Item "$q.alive" -ErrorAction SilentlyContinue
$done = Get-Content $doneFile -Raw | ConvertFrom-Json
if (-not $Out) { $Out = Join-Path $repo "build\rig\$id" }
New-Item -ItemType Directory -Force $Out | Out-Null
robocopy $jobDir $Out /E /NFL /NDL /NJH /NJS /NP | Out-Null
Remove-Item $jobDir -Recurse -Force -ErrorAction SilentlyContinue
Say "job ${id}: exit $($done.exit) in $($done.seconds) s$(if ($done.killed) { " ($($done.killed))" }) - results in $Out"
$run = Read-Json (Join-Path $Out "run.json")
if ($run) {
  Say "  ran $(if ($run.slot) { "in slot $($run.slot) (guest user $($run.user)) beside $(@($done.alongside).Count) other job(s), up to $($done.peakGames) game(s) at once" } else { "alone in the box ($($run.exclusive))" }), display $($run.display) %$(if ($done.displayChanged) { " - THE DISPLAY CHANGED DURING THE RUN: $($done.displayChanged)" }), waited $($run.waited) s$(if ($run.note) { "; note: $($run.note)" })"
}
if (Test-Path (Join-Path $Out "job.log")) { Get-Content (Join-Path $Out "job.log") | Where-Object { $_ -match "display:|failed|exit|installed|Setup exit|not run" } | ForEach-Object { "  $_" } }
if ($Job -eq "setup") {
  $s = AgentState
  if ($proto -lt 2 -or ($s -and -not @($s.running).Count -and -not (Queued).Count)) { Say "closing the box after the installer test: $(Stop-Box)" }
  else { Say "the box stays up after the installer test: other jobs run or wait in it" }
}
exit $done.exit
