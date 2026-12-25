# INSIDE the box (rig.ps1 -Job script -Shared -Script <this>): one run of test_game.ps1 (a start to the menu, or an
# editor run of -Steps) while the game's windows are sampled every 100 ms into <Dir>\samples.tsv: per visible top-level
# window of the game - its title, class, IsHungAppWindow, whether it answered WM_NULL within 100 ms - any window of the
# class Ghost (Windows' "(Not Responding)" stand-in) on the desktop, and the cursor shown (GetCursorInfo: the handle,
# named wait / arrow / appstarting / other, and whether it is showing), with the real cursor put on the game window's
# middle first. Ends with summary.txt: the stretches the window did not answer (start, length), whether it was hung,
# ghosted and what the cursor was through each. -Keys: messages posted to the game window -KeysAt ms after it
# ("key:<vk>" WM_KEYDOWN/UP, "click:<x>:<y>" WM_LBUTTONDOWN/UP in client pixels), to see what the game
# does with input that waited in its queue. -KeysAt: how many ms after the game's window first appears (1000). In -Keys also "close" (WM_CLOSE), "altf4" (WM_SYSKEYDOWN/UP F4 with Alt),
# "away:<ms>" (a window of the probe brought to the front, the game's again <ms> later), "deact:<ms>" (WM_NCACTIVATE/WM_ACTIVATE/WM_ACTIVATEAPP off sent, on again <ms> later), "flood:<n>" (n times WM_MOVE, WM_SIZE and WM_ACTIVATEAPP sent, not posted, with SendNotifyMessage), "sclose" (WM_CLOSE sent), "closebox" (WM_NCLBUTTONDOWN/UP on the close box and the SC_CLOSE it gives - a shared slot has no real mouse); "|" between
# the keys of each start. -Thread 1 also reads the thread's own cursor (AttachThreadInput: it joins the
# game's input state for a moment, which may itself change the game's cursor - off by default).
# -In "hostpath>gamepath;..." is copied into the game first (a folder's
# contents into that folder). -Starts n: n runs one after another (files _1, _2 ...), -Between "del:<game path>;
# <host folder>><game folder>;..." done before each run after the first (a mod taken out, another put in).
param([string]$Dir, [string]$Game, [string]$Steps = "", [string]$Map = "", [int]$Editor = 0, [int]$Full = 0,
      [string]$In = "", [string]$Keys = "", [int]$Wait = 40, [string]$WaitFor = "", [string]$Resolution = "1024x768",
      [string]$Language = "en", [int]$Starts = 1, [string]$Between = "", [int]$Thread = 0, [int]$KeysAt = 1000, [string]$Env = "")
$ErrorActionPreference = "Continue"
Add-Type -AssemblyName System.Drawing
$Tools = Split-Path (Split-Path $PSScriptRoot)
Add-Type -ReferencedAssemblies System.Drawing @"
using System; using System.Runtime.InteropServices; using System.Text; using System.Collections.Generic; using System.Drawing;
public static class WP {
  [DllImport("user32.dll")] static extern bool DrawIconEx(IntPtr dc, int x, int y, IntPtr icon, int w, int h, int step, IntPtr brush, int flags);
  // the screen over the window, with the cursor Windows shows drawn where it is (a screen copy leaves it out)
  public static void Shot(IntPtr h, string path) {
    RECT r; GetWindowRect(h, out r); int w = r.R - r.L, ht = r.B - r.T; if (w <= 0 || ht <= 0) return;
    using (var b = new Bitmap(w, ht)) using (var g = Graphics.FromImage(b)) {
      g.CopyFromScreen(r.L, r.T, 0, 0, new Size(w, ht));
      CI c = new CI(); c.cb = Marshal.SizeOf(c);
      if (GetCursorInfo(ref c) && (c.flags & 1) != 0) { IntPtr dc = g.GetHdc(); DrawIconEx(dc, c.p.X - r.L, c.p.Y - r.T, c.h, 0, 0, 0, IntPtr.Zero, 3); g.ReleaseHdc(dc); }
      b.Save(path, System.Drawing.Imaging.ImageFormat.Png);
    }
  }
  [StructLayout(LayoutKind.Sequential)] public struct PT { public int X, Y; }
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct CI { public int cb, flags; public IntPtr h; public PT p; }
  [DllImport("user32.dll")] public static extern bool GetCursorInfo(ref CI c);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern IntPtr LoadCursor(IntPtr i, int id);
  [DllImport("user32.dll")] public static extern bool IsHungAppWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool SendNotifyMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
[DllImport("user32.dll")] public static extern IntPtr SendMessageTimeout(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint t, out IntPtr r);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr p);
  public static string Cls(IntPtr h) { var s = new StringBuilder(128); GetClassNameW(h, s, 128); return s.ToString(); }
  public static string Text(IntPtr h) { var s = new StringBuilder(256); GetWindowTextW(h, s, 256); return s.ToString(); }
  // the visible top-level windows of these processes, and whether a Ghost window is anywhere
  [DllImport("user32.dll")] public static extern IntPtr HungWindowFromGhostWindow(IntPtr g);
  [DllImport("user32.dll")] public static extern IntPtr GhostWindowFromHungWindow(IntPtr h);
  public static List<IntPtr> GhostFor = new List<IntPtr>();   // the hung window each Ghost window stands for (Windows' own answer)
  public static List<IntPtr> Of(HashSet<uint> pids, out bool ghost) {
    var l = new List<IntPtr>(); var g = new List<IntPtr>();
    EnumWindows((h, x) => { if (IsWindowVisible(h)) { uint id; GetWindowThreadProcessId(h, out id);
      if (pids.Contains(id)) l.Add(h); if (Cls(h) == "Ghost") g.Add(HungWindowFromGhostWindow(h)); } return true; }, IntPtr.Zero);
    GhostFor = g; ghost = g.Count > 0; return l;
  }
  // a Ghost window standing for this one - its own "(Not Responding)" stand-in, as Windows names it (not another game's)
  public static bool GhostOf(IntPtr h) { return GhostFor.Contains(h) || GhostWindowFromHungWindow(h) != IntPtr.Zero; }
  // the Ghost windows on the desktop standing for other windows (other games on the shared box)
  public static string GhostsElse(IntPtr h) { var s = new List<string>(); foreach (IntPtr x in GhostFor) if (x != h) s.Add(x.ToString()); return string.Join(" ", s); }
  [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool on);
  [DllImport("user32.dll")] public static extern IntPtr GetCursor();
  [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
  // the cursor the window's thread has set (its input queue's), read by joining that queue for a moment: a box
  // slot has no real cursor to look at
  public static IntPtr ThreadCursor(IntPtr h) {
    uint pid; uint t = GetWindowThreadProcessId(h, out pid); uint me = GetCurrentThreadId();
    if (!AttachThreadInput(me, t, true)) return new IntPtr(-1);
    IntPtr c = GetCursor(); AttachThreadInput(me, t, false); return c;
  }
  [DllImport("user32.dll")] public static extern bool BringWindowToTop(IntPtr h);
  // a window brought to the front as Alt+Tab does: the probe joins the foreground thread's input for the moment, so
  // Windows lets it change the foreground (a box slot has no keyboard to press Alt+Tab with)
  public static bool Front(IntPtr h) {
    uint pid; IntPtr f = GetForegroundWindow(); uint ft = GetWindowThreadProcessId(f, out pid); uint me = GetCurrentThreadId();
    bool j = ft != 0 && ft != me && AttachThreadInput(me, ft, true);
    BringWindowToTop(h); SetForegroundWindow(h);
    if (j) AttachThreadInput(me, ft, false);
    return GetForegroundWindow() == h;
  }
  public static bool Answers(IntPtr h) { IntPtr r; return SendMessageTimeout(h, 0, IntPtr.Zero, IntPtr.Zero, 2 /* SMTO_ABORTIFHUNG */, 100, out r) != IntPtr.Zero; }
}
"@
foreach ($p in ($In -split ";" | Where-Object { $_ })) {
    $a, $b = $p -split ">"
    $t = Join-Path $Game $b
    New-Item -ItemType Directory -Force (Split-Path $t) | Out-Null
    if (Test-Path $a -PathType Container) { New-Item -ItemType Directory -Force $t | Out-Null; Copy-Item "$a\*" $t -Recurse -Force }   # into a folder that may be there
    else { Copy-Item $a $t -Force }
}
Remove-Item "$Game\logs\*" -Force -ErrorAction SilentlyContinue
$wait = [WP]::LoadCursor([IntPtr]::Zero, 32514); $arrow = [WP]::LoadCursor([IntPtr]::Zero, 32512); $app = [WP]::LoadCursor([IntPtr]::Zero, 32650)
function CurName($h) { if ($h -eq $wait) { "wait" } elseif ($h -eq [IntPtr](-1)) { "unread" } elseif ($h -eq $arrow) { "arrow" } elseif ($h -eq $app) { "appstarting" } elseif ($h -eq [IntPtr]::Zero) { "none" } else { "other" } }

for ($n = 1; $n -le $Starts; $n++) {
$sfx = if ($Starts -gt 1) { "_$n" } else { "" }
if ($n -gt 1) {
    foreach ($op in ($Between -split ";" | Where-Object { $_ })) {   # del:<game path> | <host path>><game path>
        if ($op -like "del:*") { Remove-Item (Join-Path $Game $op.Substring(4)) -Recurse -Force -ErrorAction SilentlyContinue }
        else { $x, $y = $op -split ">"; $t = Join-Path $Game $y; New-Item -ItemType Directory -Force $t | Out-Null; Copy-Item "$x\*" $t -Recurse -Force }
    }
    Remove-Item "$Game\logs\*" -Force -ErrorAction SilentlyContinue
}
$a = @{ Exe = "$Game\Locoland.exe"; SetFull = $Full; Resolution = $Resolution; Language = $Language; ClickOk = 15; LogWait = 180; Wait = $Wait
        LastShotOnly = $true; Shot = (Join-Path $Dir "s$sfx.png"); Visible = $true }   # visible: on this desktop, where the windows are sampled
if ($Editor) { $a.Editor = $true }
if ($Map) { $a.Map = $Map }
if ($WaitFor) { $a.WaitFor = $WaitFor }
if ($Steps) { $a.Steps = $Steps.Replace("{DIR}", $Dir) }
if ($Env) { $a.Env = $Env }
$argFile = Join-Path $Dir "test_game_args$sfx.xml"; $a | Export-Clixml $argFile
$runner = "`$a = Import-Clixml '$argFile'; & '$Tools\test_game.ps1' @a *>&1 | Out-String -Width 400 | Set-Content '$Dir\test_game$sfx.txt' -Encoding utf8"
$t0 = Get-Date
$tg = Start-Process powershell -ArgumentList "-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", $runner -PassThru -WindowStyle Hidden
$rows = New-Object System.Collections.Generic.List[string]
$rows.Add("ms`twindow`tclass`ttitle`thung`tanswers`tghost`tcursor`tshowing`tsetpos`tthread`tghosts_of_others")
$keysSent = $false; $silentFrom = -1; $shotAt = @{}; $keysNow = @($Keys -split "\|")[[Math]::Min($n, @($Keys -split "\|").Count) - 1]; $gameProc = $null; $exitAt = -1; $backAt = -1; $backTo = [IntPtr]::Zero; $form = $null
while (-not $tg.HasExited) {
    $ms = [int]((Get-Date) - $t0).TotalMilliseconds
    $pids = New-Object 'System.Collections.Generic.HashSet[uint32]'
    Get-Process Locoland -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Game\*" } | ForEach-Object { [void]$pids.Add([uint32]$_.Id); if (-not $gameProc) { $gameProc = $_; [void]$gameProc.Handle } }
    if ($gameProc -and $exitAt -lt 0 -and $gameProc.HasExited) { $exitAt = $ms; $rows.Add("$ms`tGAME ENDED`texit code $($gameProc.ExitCode)`t`t`t`t`t`t`t`t") }
    $ghost = $false
    $wins = if ($pids.Count) { [WP]::Of($pids, [ref]$ghost) } else { @() }
    if (-not $wins.Count) { $rows.Add("$ms`t-`t-`t-`t-`t-`t$ghost`t-`t-`t-`t-") }
    foreach ($h in $wins) {
        $r = New-Object WP+RECT; [void][WP]::GetWindowRect($h, [ref]$r)
        $set = [WP]::SetCursorPos([int](($r.L + $r.R) / 2), [int](($r.T + $r.B) / 2))
        $hung = [WP]::IsHungAppWindow($h); $ans = [WP]::Answers($h)
        $ci = New-Object WP+CI; $ci.cb = [Runtime.InteropServices.Marshal]::SizeOf($ci); [void][WP]::GetCursorInfo([ref]$ci)
        $rows.Add("$ms`t$h`t$([WP]::Cls($h))`t$([WP]::Text($h))`t$hung`t$ans`t$([WP]::GhostOf($h))`t$(CurName $ci.h)`t$($ci.flags -band 1)`t$set`t$(if ($Thread) { CurName ([WP]::ThreadCursor($h)) } else { "-" })`t$([WP]::GhostsElse($h))")
        if (-not $ans) { if (-not $shotAt.ContainsKey("$h") -or $ms - $shotAt["$h"] -ge 3000) { $shotAt["$h"] = $ms; try { [WP]::Shot($h, (Join-Path $Dir "stall$sfx`_$ms.png")) } catch { } } }
        if ($keysNow -and -not $keysSent -and [WP]::Cls($h) -notlike "#32770") {
            if ($silentFrom -lt 0) { $silentFrom = $ms }   # the game's window first seen
            if ($ms - $silentFrom -ge $KeysAt) {
                foreach ($k in $keysNow -split ",") {
                    $f = $k -split ":"
                    if ($f[0] -eq "key") { [void][WP]::PostMessage($h, 0x100, [IntPtr][int]$f[1], [IntPtr]1); [void][WP]::PostMessage($h, 0x101, [IntPtr][int]$f[1], [IntPtr]0xC0000001) }
                    elseif ($f[0] -eq "away") { if (-not $form) { $form = New-Object System.Windows.Forms.Form; $form.Text = "away"; $form.Show() }; $ok = [WP]::Front($form.Handle); $backAt = $ms + [int]$f[1]; $backTo = $h; $backKind = "front"; $rows.Add("$ms`tAWAY`tforeground $([WP]::GetForegroundWindow()) (the probe's $($form.Handle)): $ok`t`t`t`t`t`t`t`t") }
                    elseif ($f[0] -eq "deact") { [void][WP]::SendNotifyMessage($h, 0x86, [IntPtr]0, [IntPtr]0); [void][WP]::SendNotifyMessage($h, 0x6, [IntPtr]0, [IntPtr]0); [void][WP]::SendNotifyMessage($h, 0x1C, [IntPtr]0, [IntPtr]0); $backAt = $ms + [int]$f[1]; $backTo = $h; $backKind = "act"; $rows.Add("$ms`tDEACT`tWM_NCACTIVATE, WM_ACTIVATE, WM_ACTIVATEAPP off sent`t`t`t`t`t`t`t`t") }
                    elseif ($f[0] -eq "flood") { $wh = [IntPtr](($r.B - $r.T) * 65536 + ($r.R - $r.L)); for ($i = 0; $i -lt [int]$f[1]; $i++) { [void][WP]::SendNotifyMessage($h, 0x3, [IntPtr]0, [IntPtr]($i * 65537)); [void][WP]::SendNotifyMessage($h, 0x5, [IntPtr]0, $wh); [void][WP]::SendNotifyMessage($h, 0x1C, [IntPtr]1, [IntPtr]0) } }
                    elseif ($f[0] -eq "sclose") { [void][WP]::SendNotifyMessage($h, 0x10, [IntPtr]0, [IntPtr]0) }
                    elseif ($f[0] -eq "close") { [void][WP]::PostMessage($h, 0x10, [IntPtr]0, [IntPtr]0) }
                    elseif ($f[0] -eq "altf4") { [void][WP]::PostMessage($h, 0x104, [IntPtr]0x73, [IntPtr]0x203E0001); [void][WP]::PostMessage($h, 0x105, [IntPtr]0x73, [IntPtr]([int]0xE03E0001 -band 0xFFFFFFFF)) }
                    elseif ($f[0] -eq "closebox") { $cx = $r.R - 23; $cy = $r.T + 15; $lp = [IntPtr](($cy -shl 16) -bor ($cx -band 0xFFFF)); [void][WP]::PostMessage($h, 0xA1, [IntPtr]20, $lp); [void][WP]::PostMessage($h, 0xA2, [IntPtr]20, $lp); [void][WP]::PostMessage($h, 0x112, [IntPtr]0xF060, $lp) }
                    elseif ($f[0] -eq "click") { $lp = [IntPtr](([int]$f[2] -shl 16) -bor [int]$f[1]); [void][WP]::PostMessage($h, 0x201, [IntPtr]1, $lp); [void][WP]::PostMessage($h, 0x202, [IntPtr]0, $lp) }
                }
                $keysSent = $true
                $rows.Add("$ms`tKEYS SENT`t$keysNow`t`t`t`t`t`t`t")
            }
        }
    }
    if ($backAt -ge 0 -and $ms -ge $backAt) {
        if ($backKind -eq "act") { [void][WP]::SendNotifyMessage($backTo, 0x1C, [IntPtr]1, [IntPtr]0); [void][WP]::SendNotifyMessage($backTo, 0x86, [IntPtr]1, [IntPtr]0); [void][WP]::SendNotifyMessage($backTo, 0x6, [IntPtr]1, [IntPtr]0); $rows.Add("$ms`tBACK`tWM_ACTIVATEAPP, WM_NCACTIVATE, WM_ACTIVATE on sent`t`t`t`t`t`t`t`t") }
        else { $ok = [WP]::Front($backTo); $rows.Add("$ms`tBACK`tforeground $([WP]::GetForegroundWindow()) (the game's $backTo): $ok`t`t`t`t`t`t`t`t") }
        $backAt = -1
    }
    Start-Sleep -Milliseconds 100
}
$rows | Set-Content (Join-Path $Dir "samples$sfx.tsv") -Encoding utf8
# stretches: per window, the runs of samples where it did not answer
$s = Import-Csv (Join-Path $Dir "samples$sfx.tsv") -Delimiter "`t" | Where-Object { $_.window -ne "-" -and $_.window -ne "KEYS SENT" }
$out = New-Object System.Collections.Generic.List[string]
$byWin = $s | Group-Object window
foreach ($g in $byWin) {
    $run = $null
    foreach ($x in ($g.Group + @([pscustomobject]@{ ms = 1e9; answers = "True" }))) {
        if ($x.answers -eq "False") { if (-not $run) { $run = New-Object System.Collections.Generic.List[object] }; $run.Add($x) }
        elseif ($run) {
            $from = [int]$run[0].ms; $len = [int]$run[$run.Count - 1].ms - $from + 100
            $hung = @($run | Where-Object { $_.hung -eq "True" }).Count; $gh = @($run | Where-Object { $_.ghost -eq "True" }).Count
            $titles = ($run | ForEach-Object { $_.title } | Select-Object -Unique) -join " | "
            $curs = ($run | Group-Object cursor | ForEach-Object { "$($_.Name) $($_.Count)" }) -join ", "; $tcur = ($run | Group-Object thread | ForEach-Object { "$($_.Name) $($_.Count)" }) -join ", "
            if ($len -ge 500) { $out.Add("window $($g.Name) [$($run[0].class)]: no answer from $from ms for $len ms ($($run.Count) samples): hung in $hung, a Ghost window in $gh; cursor shown: $curs; the thread's cursor: $tcur; showing: $(@($run | Where-Object { $_.showing -eq '1' }).Count); titles: $titles") }
            $run = $null
        }
    }
}
$all = @($s); $out.Add("samples $($all.Count); hung in $(@($all | Where-Object { $_.hung -eq 'True' }).Count); a Ghost window over it in $(@($all | Where-Object { $_.ghost -eq 'True' }).Count); SetCursorPos worked in $(@($all | Where-Object { $_.setpos -eq 'True' }).Count)")
$oth = @($all | Where-Object { $_.ghosts_of_others }); $out.Add("a Ghost window standing for our window (Windows' HungWindowFromGhostWindow) in $(@($all | Where-Object { $_.ghost -eq 'True' }).Count) samples; Ghost windows of other programs' windows on the desktop in $($oth.Count) samples$(if ($oth.Count) { ", from $($oth[0].ms) to $($oth[-1].ms) ms, standing for $((@($oth | ForEach-Object { $_.ghosts_of_others -split ' ' }) | Sort-Object -Unique) -join ', ')" })")
$out | Set-Content (Join-Path $Dir "summary$sfx.txt") -Encoding utf8
Get-Process Locoland -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Game\*" } | Stop-Process -Force -ErrorAction SilentlyContinue
foreach ($f in "error.log", "LocoFix.log", "LocoFix-crash.log") { Copy-Item "$Game\logs\$f" (Join-Path $Dir ($f -replace "\.log$", "$sfx.log")) -ErrorAction SilentlyContinue }
if ($gameProc) { $out.Add("the game: $(if ($exitAt -ge 0) { "ended at $exitAt ms, exit code $($gameProc.ExitCode)" } else { "still running at the end (closed by test_game.ps1 or killed)" })") }
# after the stalls: the hourglass is not left on the game's window once it answers again
$late = @($s | Where-Object { $_.class -eq "Locoland" -and $_.answers -eq "True" })
$out.Add("answering samples of the game's window: $($late.Count), the hourglass shown in $(@($late | Where-Object { $_.cursor -eq 'wait' }).Count), the thread's hourglass in $(@($late | Where-Object { $_.thread -eq 'wait' }).Count)")
$out | Set-Content (Join-Path $Dir "summary$sfx.txt") -Encoding utf8
"== start $n"; $out
}

"done"
