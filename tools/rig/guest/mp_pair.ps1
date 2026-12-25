# INSIDE the box (rig -Job script -Shared): network matches of two games on one machine over
# 127.0.0.1, each side in a copy of its own (<game>-lane101 / -lane102, the names the box's agent leaves alone) and on
# a test key of its own, so no shared key is touched. Side B may be another build (-GameB): the large-address test
# (docs/dev/large-address.md) plays one game whose memory is all above 2 GB against one without the flag - the
# simulation must not depend on addresses, so the two must stay in step (mp.txt: no DESYNC).
#   -Runs "tag|seconds|argsA|argsB[|buildB]" separated by "~" ({P} = the run's port; buildB that run's second side); -GameB the second side's build (default
#   -Game); -Env "NAME=value;..." set for both games (e.g. LOCOFIX_MP_STRICT=1).
# Each run's logs land in <Dir>\<tag>-A and -B, two screenshots of each side and one at the end beside them, and
# mp_pair.txt says what was started and how it ended.
param([string]$Dir, [string]$Game, [string]$GameB = "", [string]$Runs, [string]$Env = "", [string]$Resolution = "800x600")
$ErrorActionPreference = "Continue"
if (-not $GameB) { $GameB = $Game }
function Log($s) { "$(Get-Date -Format 'HH:mm:ss.fff') $s" | Tee-Object -FilePath (Join-Path $Dir "mp_pair.txt") -Append }
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class MW {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr p);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
}
"@
$builds = @{ A = $Game; B = $GameB }
$sides = @{ A = "$Game-lane101"; B = "$Game-lane102" }
$keys = @{ A = "mp101"; B = "mp102" }
function Procs($side) { @(Get-Process Locoland -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$($sides[$side])\*" }) }
function Shot($side, $file) {
  $ids = @(Procs $side | ForEach-Object { $_.Id })
  $script:found = New-Object System.Collections.ArrayList
  $cb = [MW+EnumProc]{ param($h, $x) $id = 0; [void][MW]::GetWindowThreadProcessId($h, [ref]$id)
    if ($ids -contains [int]$id -and [MW]::IsWindowVisible($h)) { [void]$script:found.Add($h) }; $true }
  [void][MW]::EnumWindows($cb, [IntPtr]::Zero)
  $i = 0
  foreach ($h in $script:found) {
    $r = New-Object MW+RECT; [void][MW]::GetWindowRect($h, [ref]$r)
    if ($r.R - $r.L -lt 300) { continue }
    $bmp = New-Object Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
    $g = [Drawing.Graphics]::FromImage($bmp); $hdc = $g.GetHdc(); [void][MW]::PrintWindow($h, $hdc, 2); $g.ReleaseHdc($hdc); $g.Dispose()
    $bmp.Save("$file-$i.png", [Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose(); $i++
  }
}
function Set-Key($side) {
  $k = "HKCU:\SOFTWARE\Gromada\Locoland-test-$($keys[$side])"
  if (Test-Path $k) { Remove-Item $k -Recurse -Force }
  New-Item $k -Force | Out-Null
  $rw, $rh = $Resolution.Split("x")
  $d = [ordered]@{ ScreenX = [int]$rw; ScreenY = [int]$rh; BPP = 16; Device = 0; FullScreen = 0; Cheats = 0; UnlockMissions = 0
    FrameLimit = 60; FpsCounter = 0; UpdateCheckAtStart = 0 }
  foreach ($n in $d.Keys) { Set-ItemProperty $k -Name $n -Value $d[$n] -Type DWord }
  Set-ItemProperty $k -Name Language -Value "en" -Type String
  New-Item "$k\Players" -Force | Out-Null
  Set-ItemProperty "$k\Players" -Name p0 -Value "TESTER" -Type String
  Set-ItemProperty "$k\Players" -Name pd -Value "0" -Type String
}
function Start-Side($side, $a, $port) {
  if (-not $a.Trim()) { return }
  $set = @{ LOCOFIX_MP_NOBOX = "1"; LOCOFIX_MP_NOKEY = "1"; LOCOFIX_TEST_KEY = "1"; LOCOFIX_TEST_KEY_NAME = $keys[$side] }
  foreach ($e in ($Env -split ";" | Where-Object { $_ -match "=" })) { $n, $v = $e -split "=", 2; $set[$n] = $v }
  foreach ($n in $set.Keys) { Set-Item "Env:$n" $set[$n] }
  $a = "--no-launcher " + ($a -replace '\{P\}', $port)
  Log "start $side ($($builds[$side])): $a"
  Start-Process -FilePath "$($sides[$side])\Locoland.exe" -WorkingDirectory $sides[$side] -ArgumentList $a | Out-Null
  foreach ($n in $set.Keys) { Remove-Item "Env:$n" -ErrorAction SilentlyContinue }
}
$port = 7960
$failed = 0
foreach ($spec in ($Runs -split "~")) {
  if (-not $spec.Trim()) { continue }
  $p = $spec.Trim() -split "\|"; while ($p.Count -lt 5) { $p += "" }
  $builds.B = if ($p[4]) { $p[4] } else { $GameB }
  $tag = $p[0]; $sec = [int]$p[1]; $port++
  Log "== $tag, port $port"
  foreach ($s in "A", "B") {
    robocopy $builds[$s] $sides[$s] /MIR /NFL /NDL /NJH /NJS /NP /MT:16 /XD logs Screens | Out-Null
    New-Item -ItemType Directory -Force "$($sides[$s])\logs", "$($sides[$s])\Screens" | Out-Null
    Set-Key $s
  }
  $t0 = Get-Date
  Start-Side "A" $p[2] $port
  Start-Sleep 2
  Start-Side "B" $p[3] $port
  $shots = @([int]($sec / 3), [int](2 * $sec / 3))
  while (((Get-Date) - $t0).TotalSeconds -lt $sec) {
    Start-Sleep 1
    $el = [int]((Get-Date) - $t0).TotalSeconds
    if ($shots -contains $el) { $shots = $shots | Where-Object { $_ -ne $el }; foreach ($s in "A", "B") { Shot $s (Join-Path $Dir "$tag-$s-$el") } }
    if (-not (Procs "A").Count -and -not (Procs "B").Count -and $el -gt 15) { Log "both games ended at $el s"; break }
  }
  foreach ($s in "A", "B") { Shot $s (Join-Path $Dir "$tag-$s-end") }
  foreach ($s in "A", "B") { $n = (Procs $s).Count; Procs $s | Stop-Process -Force; Log "$s : $n process(es) left, killed" }
  Start-Sleep 2
  foreach ($s in "A", "B") {
    $out = Join-Path $Dir "$tag-$s"; New-Item -ItemType Directory -Force $out | Out-Null
    Copy-Item "$($sides[$s])\logs\*" $out -Recurse -Force -ErrorAction SilentlyContinue
  }
  foreach ($s in "A", "B") {   # the run's verdict: each side wrote its match log, compared hashes, and neither logged a DESYNC
    $mp = Join-Path (Join-Path $Dir "$tag-$s") "mp.txt"
    if (-not (Test-Path $mp)) { Log "FAIL $tag $s : no logs\mp.txt"; $failed++; continue }
    $d = @(Select-String -Path $mp -Pattern "^DESYNC").Count
    $end = (Select-String -Path $mp -Pattern "^END " | Select-Object -Last 1).Line
    $same = @(Select-String -Path $mp -Pattern "^T \d+ step \d+ hash \w+ same").Count
    if ($d) { Log "FAIL $tag $s : $d DESYNC line(s)"; $failed++ }
    elseif (-not $same) { Log "FAIL $tag $s : no hash compared - the match did not play$(if ($end) { "; $end" })"; $failed++ }
    else { Log "$tag $s : $same hashes compared, all the same, no DESYNC$(if ($end) { "; $end" })" }
  }
  Log "== $tag done"
}
foreach ($s in "A", "B") {
  Remove-Item $sides[$s] -Recurse -Force -ErrorAction SilentlyContinue
  Remove-Item "HKCU:\SOFTWARE\Gromada\Locoland-test-$($keys[$s])" -Recurse -Force -ErrorAction SilentlyContinue
}
Log "done - $failed failure(s)"
exit $(if ($failed) { 1 } else { 0 })
