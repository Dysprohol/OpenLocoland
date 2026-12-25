# Starts the game and checks the window - for testing after changes.
#
#   .\tools\test_game.ps1 [-Exe <path>] [-Wait 3] [-ClickOk 10] [-SetFull 0] [-Shot file.png] [-Screen] [-Steps ...]
#
# -Wait     at most this many seconds for the launcher to appear
# -SetFull  0/1 - sets the full screen box before OK (0 = window)
# -ClickOk  clicks OK and waits the given number of seconds
# -Shot     screenshot of the game window to a file; with -Screen it is a screenshot of
#           the screen with the game window on top
# -Steps    steps for the game, each followed by a screenshot: a key code (13 = Enter) or
#           the mouse in the game area: m<x>:<y> move, k<x>:<y> left button, p<x>:<y> right
#           button (k<x>:<y>:<ms> / p<x>:<y>:<ms> hold it that long, 100 ms by default),
#           d<x>:<y>-<x>:<y> drag with the middle button, s<x>:<y>:<n> turn the mouse
#           wheel by n notches there (> 0 up), w - print the engine's mouse
#           state (position, buttons, camera, menu item under the cursor) and the state bar
#           (panel, objects, depot list icons, the depot's queue), the player's money, the cursor's type, the object
#           under the cursor and the flagman's goal and command, t - print the tooltip
#           under the cursor (to check that a hover hit the wanted menu item); after @ the
#           seconds to wait, e.g. "k371:489@5,13@20"; "@30?<regex>" waits up to 30 s until
#           the game's logs match the regex instead (e.g. a mission's map and script
#           loaded), and a step whose regex already matches is skipped - so a click can be
#           listed twice as a retry that only happens when the first one did not take;
#           with -Editor, S<file> saves the map and L<file> loads one (game paths, e.g.
#           "Smaps\rigtest\saved.map@3" - File > Save / Load without the dialog, sent as
#           WM_COPYDATA, src/LocoFix/editor.cpp); c<id> posts a menu command (WM_COMMAND),
#           e.g. c40010 for Options > Run the level - not one that opens a dialog;
#           Q<file> types the file into the game's open file dialog (File > Load / Save, the
#           editor's Menu panel) and presses OK, Q alone presses Cancel, Q#<id> the button of that id
#           of a question box (6 Yes, 7 No, 2 Cancel; the editor asks only with -Ask, LOCOFIX_TEST_ASK=1)
#           (a screenshot of the dialog comes first, <Shot>_<n>_dialog.png); O<text> / O the same with a box of
#           the editor's own (an Edit 1001 and OK / Cancel: Mission settings' long texts), which a quiet run can drive;
#           V<x>:<y> puts the top-left of the view at that map point and the test cursor in the
#           middle of the game area, so the edge scrolling leaves the view there (editor test mode);
#           P<nvid>[:<army>] picks that object of the palette to place (editor test mode);
#           D<x>:<y> writes the rail points near that map point to LocoFix.log (editor test mode);
#           Y<x>:<y>[:<r>] writes the GRID within r px (60) of that map point, where the ground's picture is not
#           at its cells' level, the picture's depth against the GRID's ground seen at each pixel there, and
#           each rail's level against the picture under it to LocoFix.log (editor test mode; the picture is
#           read first when no ground tool has read it yet);
#           B<tag> writes every factory's and repair point's lines and the posts near it to LocoFix.log (editor test mode);
#           W<tag> writes the waters' model - its layers, invariants, the time of a rebuild, the shadow check's counts - to
#           LocoFix.log, tagged (editor test mode; src/LocoFix/water_layers.h, tools\water_layers.py compare); W:<operation>
#           carries a plan out on a water instead: W:move <id> <dx> <dy>, W:level <id> <l>, W:erase <id>,
#           W:duplicate <id> <dx> <dy>, W:takeback <id> (the ids of the last W dump);
#           F<x>:<y> opens the panel of the factory at that map point (editor test mode);
#           H writes the open factory panel's texts and choices with their boxes to LocoFix.log, and
#           G<n>[:<ms>] clicks the middle of its n-th one (the numbers of H) as k does, T[<k>|]<text> the k-th
#           (1st) whose text begins with <text> (editor test mode); with no panel open T<text> clicks the button of
#           the tool's rows above the bar of those English words, T<label>><words> the first after that label
#           (TSIZE:>+, TEDGE:>HARD: src/LocoFix/editor_edit.cpp edit_option_middle), T#<nvid>[/<look>] the strip's
#           icon of that object (of the kind whose first look it is) - or, not on the page shown, the strip's >;
#           M<file> sets the mission settings from a file (editor test mode, src/LocoFix/editor_mission.cpp);
#           Z<w>:<h> resizes the map (editor test mode: File > Map size);
#           O<kind>:<numbers> puts damage into the ground picture's depth (editor test mode: Oblob:x:y:r:dz,
#           Ostreaks:x0:x1:n:dz, Opixels:n:seed:dz, Osquare:x:y:dz - REPAIR MAP's tests);
#           E<zip> exports the map, I<zip>|overwrite|rename|ask imports one (File > Export / Import map);
#           R<name> renames the map, X deletes it (editor test mode: Rename or delete without the dialog);
#           N<name>:<line>[:<w>:<h>[:<level>]] makes a new map (editor test mode: File > New, line = the dialog's ground,
#           level = its ground height, 70 by default);
#           u[new:<name>|]<colour>|<height>|<above|seen>[|<grey at 0>|<grey a level>] imports the ground from the two pictures
#           (editor test mode: GROUND PICTURES; new: as File > New's FROM PICTURES; "-" a value the picture's own or the
#           default), v<colour file>|<above|seen> exports it (the height picture next to it) - no , or @ in the paths;
#           j<x>:<y> / J<x>:<y> only press / only let go the left button there;
#           K<code> / U<code> only press / only let go a key (K16,l...,U16 drags with Shift held);
#           r<code>:<n> the key's auto-repeat: n more presses as Windows sends them while it is held (K16,r39:5,U16);
#           C<code> the character with that code (WM_CHAR: C77 = 'M', a developer key);
#           !<vk>[.<vk>...] real keys (keybd_event, as a player presses them, the game brought in front first):
#           pressed in that order, let go in the reverse, e.g. !18.49 Alt+1, !16.18.57 Alt+Shift+9, !165.65 AltGr+A
#           (165 the right Alt, an extended key); !L<layout> asks the game's window to take that keyboard layout
#           (!L00000415 Polish (programmers), whose right Alt is AltGr) - only the game's, the machine's is left;
#           A<seconds> Alt+Tab away from the game (real keys), a screenshot of its window
#           (<Shot>_<n>_away.png), and Alt+Tab back after that many seconds; a - Alt+Tab away only;
#           U<x>:<y> / H<x>:<y> the REAL cursor moved to a point of the game area / moved there and a real left
#           click (with -Env LOCOFIX_DET_HUMAN=1, so the game follows the real mouse; a, H and U run visible); a
#           point above the game area (y < 0) is the window's title bar (H960:-13);
#           ~0 / ~1 WM_ACTIVATEAPP FALSE / TRUE posted (FALSE reaches the game with -Env LOCOFIX_TEST_FOCUS=1);
#           ^<code> a key with Ctrl (^90 = Ctrl+Z), +<code> with Shift, l<x>:<y>-<x>:<y> a drag with the left
#           button (moving an object in the editor), b<x>:<y>-<x>:<y> the same with the right button,
#           g<x>:<y>-<x>:<y>:<ms>[:<period>[:<l|r|n>[:<every>]]] a fast drag back and forth between the two points for
#           <ms> ms (a brush waved over the map; n: only the mouse moved, no button; <every> 0: <ms> moves on a fixed
#           path, the same in every run), x<seconds> follows the game when it starts
#           again (LocoFix restart.cpp: StartEditorMode, File > Play the map / Back to the
#           menu) - the test goes on with the new process of the same exe
# -Editor   start the game in editor mode (LocoFix --editor; the File menu, decals as objects)
# -Menu    the m/k/p points are points of the menu, which the scripts lay out for a
#           1024x768 screen and which the game scales to fit and centres in the game area
#           (the 4:3 picture pillarboxed in a 16:9 window), so they are scaled and moved
# STEPS' LETTERS. A step goes to the FIRST branch of the steps' loop that reads it, in the loop's order, and a step no
#           branch reads refuses the whole run before the game starts (exit code 2). Two branches may read the same
#           step (P20:1 is both P<vid> and p<x>:<y>; the first wins) - so a new step's letter must be one none takes:
#           taken (case counts) - A a B b C c D d E F G g H I J j K k L l M m N O P p Q R r S s T t U u V v W w X x Y Z
#           # ! ^ + ~ and a number (a key); R is the editor's Rename (R<file>), so the real click is H<x>:<y>.
# -LastShotOnly  no screenshot after each step, only the final one
# -Language language pack code (pl, en...; default pl), the game's choice for the run
# -Resolution the start window's mode (default 1024x768); -SetFull 1 also saves full screen
# -Cheats, -UnlockMissions (0/1, default 0), -FrameLimit (default 60), -FpsCounter (0/1, default 0)
# -Reg      more settings, "Name=1,Other=s:text" (a number is a DWORD, s: a text), e.g. "EditorHints=0";
#           Sub\Name for a subkey of the test key, e.g. "Players\MinimapSize=s:3"
# -ResetTestKey  start from an empty test key (no Players, no window place, no editor settings)
# -TestScreen <w>x<h>  the game takes the screen as that size (LOCOFIX_TEST_SCREEN, test mode only:
#           LocoFix's mode list, the start window's test and the saved mode's check - not the engine's
#           window limit or dgVoodoo), e.g. a smaller screen than this one
# -TestDpi unaware|system  the process's DPI awareness fixed before LocoFix asks for its own
#           (LOCOFIX_TEST_DPI, test mode only), as an exe compatibility setting would
# -PickMode <text>  with -ClickOk, chooses that line of the start window's resolution list before OK
#           ("1280 x 720"), as a player would
#           All of these go to the test key HKCU\SOFTWARE\Gromada\Locoland-test, which LocoFix's test mode
#           uses instead of the player's HKCU\SOFTWARE\Gromada\Locoland (src/LocoFix/test_registry.cpp):
#           a test never reads or writes the player's own settings and puts nothing back.
# -WaitFor  before the steps, wait (up to 60 s) until the running game's log contains this
#           regex, e.g. "menu\.map" - the game loads at different speeds
# -Map      load this map straight away instead of the intro and the menu (LocoFix
#           --test-map, game paths such as "maps\l01\l01.map"); -Steps may be left out then
# -LogWait  how long -WaitFor may take (default 60 s)
# -Record   every this many seconds of game time a sample of every unit of the level (army, VID, place, health,
#           command and goal) and the level's events (win, loss, level change) to logs\record.txt
#           (LOCOFIX_RECORD, src/LocoFix/recorder.cpp); -Seed n gives the game's random numbers the seed n at
#           every level load instead of the time (LOCOFIX_RECORD_SEED)
# -CloseWait seconds to wait for the game to end after WM_CLOSE before it is killed (default 10)
# -HangProbe a script (a path under tools\ may be relative to it) run with -Id <the game's process> -Out <the shot's folder> when the game has not ended by then,
#           before the kill (where a game that does not close spins: tools\rig\guest\hang_probe.ps1)
# -Env      more environment for the game, "NAME=value,..." - e.g. "LOCOFIX_TEST_WORLD_FLAGS=400" (every unit's bars)
# -Visible  run on the user's desktop as before. Without it a run is quiet: the script starts itself
#           again on a Win32 desktop of its own (CreateDesktop), so neither the start window nor the
#           game's window comes up, takes the focus or gets a taskbar button on the user's screen, and
#           LOCOFIX_QUIET=1 makes LocoFix hold the game's sound and music at 0 (test.cpp); its output
#           and exit code come back here. The steps that need the user's desktop - A (Alt+Tab with
#           real keys), Q (typing into a file dialog) - full screen (-SetFull 1) and -Screen always
#           run visible. Screenshots there come from PrintWindow, or, when that is black (nothing
#           composes a desktop that is not shown), from the game's own screenshot (menu command
#           40023: the back buffer - the logical picture before its stretch, see screen_scaling.cpp).
# At the end it closes the game with WM_CLOSE, so error.log is complete.
# If the full screen box is disabled and the test should run in a window, the game is
# closed without clicking OK - so the display mode is not switched.
param([string]$Exe = (Join-Path (Split-Path (Split-Path $PSScriptRoot)) "Locoland\Locoland.exe"), [int]$Wait = 60, [string]$Shot = "", [int]$ClickOk = 0, [switch]$Screen, [int]$SetFull = -1, [string]$Steps = "", [string]$WaitFor = "", [int]$LogWait = 60, [string]$Language = "", [string]$Map = "", [switch]$LastShotOnly, [switch]$Menu, [switch]$Editor, [switch]$Visible,
      [string]$Resolution = "1024x768", [int]$Cheats = 0, [int]$UnlockMissions = 0, [int]$FrameLimit = 60, [int]$FpsCounter = 0, [string]$Reg = "", [switch]$ResetTestKey, [string]$TestScreen = "", [string]$PickMode = "", [string]$TestDpi = "", [switch]$Ask, [int]$Record = 0, [string]$Seed = "", [string]$Env = "", [int]$CloseWait = 10, [string]$HangProbe = "")
Add-Type @"
using System; using System.Runtime.InteropServices; using System.Text;
public class W {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h, int i);
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr p);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, IntPtr extra);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr LoadKeyboardLayout(string id, uint flags);
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint flags, int dx, int dy, int data, IntPtr extra);
  [DllImport("kernel32.dll")] public static extern IntPtr OpenProcess(int a, bool i, int pid);
  [DllImport("kernel32.dll")] public static extern bool ReadProcessMemory(IntPtr h, IntPtr addr, byte[] buf, int n, out int r);
  public static int Rd(int pid, long addr) { IntPtr h = OpenProcess(0x10, false, pid); byte[] b = new byte[4]; int r; ReadProcessMemory(h, new IntPtr(addr), b, 4, out r); return BitConverter.ToInt32(b, 0); }
  public static string Str(int pid, long addr, int n) { IntPtr h = OpenProcess(0x10, false, pid); byte[] b = new byte[n]; int r; ReadProcessMemory(h, new IntPtr(addr), b, n, out r); int i = Array.IndexOf(b, (byte)0); if (i < 0) i = n; return Encoding.GetEncoding(1251).GetString(b, 0, i); }
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowEx(IntPtr p, IntPtr after, string cls, string title);
  [DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "SendMessageW")] public static extern IntPtr SendText(IntPtr h, uint m, IntPtr w, string l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "SendMessageW")] static extern IntPtr SendBuffer(IntPtr h, uint m, IntPtr w, StringBuilder l);
  [DllImport("user32.dll")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr c);
  // this script's window rectangles and screen captures in real pixels, also on a monitor at 125-200 %
  // (the game is per-monitor DPI-aware); Windows 10 1607 and later, otherwise left as it is
  public static void RealPixels() { try { SetThreadDpiAwarenessContext(new IntPtr(-4)); } catch (EntryPointNotFoundException) { } }
  // the lines of a combo box (the start window's resolution list)
  public static string ComboLines(IntPtr box) {
    int n = (int)SendMessage(box, 0x146, IntPtr.Zero, IntPtr.Zero); var all = new System.Collections.Generic.List<string>();
    for (int i = 0; i < n; i++) { var b = new StringBuilder(64); SendBuffer(box, 0x148, new IntPtr(i), b); all.Add(b.ToString()); }
    return n + ": " + string.Join(" | ", all); }
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, EnumProc f, IntPtr l);
  [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
  // the child window with a control id (the file name box of a file dialog is 1001, an Edit)
  public static IntPtr ChildById(IntPtr parent, int id, string cls) {
    IntPtr found = IntPtr.Zero;
    EnumChildWindows(parent, (h, x) => { StringBuilder c = new StringBuilder(64); GetClassName(h, c, 64);
      if (found == IntPtr.Zero && GetDlgCtrlID(h) == id && c.ToString() == cls) found = h; return true; }, IntPtr.Zero);
    return found; }
  [StructLayout(LayoutKind.Sequential)] public struct COPYDATA { public IntPtr Data; public int Size; public IntPtr Bytes; }
  [DllImport("user32.dll")] public static extern IntPtr SendMessageTimeout(IntPtr h, uint m, IntPtr w, ref COPYDATA d, uint flags, uint ms, out IntPtr result);
  // WM_COPYDATA with a command id and a text (editor test commands, src/LocoFix/editor.cpp)
  public static int Command(IntPtr h, int id, string text) {
    byte[] b = Encoding.GetEncoding(1250).GetBytes(text + "\0"); IntPtr p = Marshal.AllocHGlobal(b.Length); Marshal.Copy(b, 0, p, b.Length);
    COPYDATA d = new COPYDATA(); d.Data = new IntPtr(id); d.Size = b.Length; d.Bytes = p; IntPtr r;
    IntPtr ok = SendMessageTimeout(h, 0x4A, IntPtr.Zero, ref d, 0, 60000, out r); Marshal.FreeHGlobal(p);
    return ok == IntPtr.Zero ? -1 : r.ToInt32(); }
}
"@
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
[W]::RealPixels()
# Every step is checked before anything runs: a step that no branch of the steps' loop below reads (a letter that is
# not a step, a "@60" without its step) ends the run here with exit code 2 and the steps named - it would else be
# skipped and the run go on without it. The branches are read from this file (each "if / elseif ($vk -match ...)"
# line of the loop), so a new step needs no second list. A number is a key. Which branch takes a step that two read
# is not checked: the first one does (see "Steps" above).
if ($Steps) {
  $branches = foreach ($line in Get-Content -LiteralPath $PSCommandPath) {
    if ($line -match '^\s*(\} elseif|if) \(\$vk ') {
      foreach ($m in [regex]::Matches($line, "\`$vk -(c?match|ceq|eq) '([^']+)'")) { , @($m.Groups[1].Value, $m.Groups[2].Value) }
    }
  }
  $unread = @(foreach ($step in $Steps.Split(',')) {
    $v = $step.Split('@', 2)[0]
    if ($v.Trim() -match '^\d+$') { continue }
    $read = $false
    foreach ($b in $branches) {
      $read = switch ($b[0]) { 'cmatch' { $v -cmatch $b[1] } 'match' { $v -match $b[1] } 'ceq' { $v -ceq $b[1] } default { $v -eq $b[1] } }
      if ($read) { break }
    }
    if (-not $read) { "'$step'" }
  })
  if ($unread.Count) {
    "Steps refused before the game starts - no branch of this script reads them: $($unread -join ', ')"
    exit 2
  }
}
$quiet = -not $Visible -and -not $Screen -and $SetFull -ne 1 -and $Steps -notmatch '(^|,)\s*[AQ!]' -and $Steps -cnotmatch '(^|,)\s*[HU]-?\d'
if ($quiet -and $env:LOCOFIX_QUIET_INNER -ne "1") {
  # Start this script again on a desktop of its own with the same parameters, and pass its output on.
  Add-Type @"
using System; using System.Runtime.InteropServices;
public class QuietDesk {
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] public struct STARTUPINFO {
    public int cb; public string lpReserved; public string lpDesktop; public string lpTitle;
    public int dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
    public short wShowWindow, cbReserved2; public IntPtr lpReserved2, hStdInput, hStdOutput, hStdError; }
  [StructLayout(LayoutKind.Sequential)] public struct PROCESS_INFORMATION { public IntPtr hProcess, hThread; public int dwProcessId, dwThreadId; }
  [DllImport("user32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern IntPtr CreateDesktopW(string name, IntPtr dev, IntPtr mode, int flags, uint access, IntPtr sa);
  [DllImport("user32.dll")] public static extern bool CloseDesktop(IntPtr h);
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern bool CreateProcessW(string app, string cmd, IntPtr pa, IntPtr ta, bool inherit, uint flags, IntPtr env, string dir, ref STARTUPINFO si, out PROCESS_INFORMATION pi);
  [DllImport("kernel32.dll")] public static extern uint WaitForSingleObject(IntPtr h, uint ms);
  [DllImport("kernel32.dll")] public static extern bool GetExitCodeProcess(IntPtr h, out uint code);
  [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr h);
}
"@
  $name = "OpenLocolandTest$PID"
  $desk = [QuietDesk]::CreateDesktopW($name, [IntPtr]::Zero, [IntPtr]::Zero, 0, 0x10000000, [IntPtr]::Zero)   # GENERIC_ALL
  if ($desk -eq [IntPtr]::Zero) { "Quiet run: no desktop of its own (error $([Runtime.InteropServices.Marshal]::GetLastWin32Error())) - running visible" }
  else {
    $out = Join-Path ([IO.Path]::GetTempPath()) "openlocoland_test_$PID.txt"
    $args2 = foreach ($k in $PSBoundParameters.Keys) {
      $v = $PSBoundParameters[$k]
      if ($v -is [System.Management.Automation.SwitchParameter]) { if ($v) { "-$k" } } else { "-$k '" + ("$v" -replace "'", "''") + "'" }
    }
    $inner = "& '" + ($PSCommandPath -replace "'", "''") + "' " + ($args2 -join " ") + " *> '" + ($out -replace "'", "''") + "'; exit `$LASTEXITCODE"
    $cmd = "`"$PSHOME\powershell.exe`" -NoProfile -ExecutionPolicy Bypass -Command `"$($inner -replace '"', '\"')`""
    $si = New-Object QuietDesk+STARTUPINFO; $si.cb = [Runtime.InteropServices.Marshal]::SizeOf($si); $si.lpDesktop = "WinSta0\$name"
    $pinfo = New-Object QuietDesk+PROCESS_INFORMATION
    $env:LOCOFIX_QUIET_INNER = "1"
    $started = [QuietDesk]::CreateProcessW([NullString]::Value, $cmd, [IntPtr]::Zero, [IntPtr]::Zero, $false, 0x08000000, [IntPtr]::Zero, [NullString]::Value, [ref]$si, [ref]$pinfo)
    Remove-Item Env:LOCOFIX_QUIET_INNER
    if (-not $started) { [void][QuietDesk]::CloseDesktop($desk); "Quiet run: could not start on its desktop (error $([Runtime.InteropServices.Marshal]::GetLastWin32Error())) - running visible" }
    else {
      [void][QuietDesk]::WaitForSingleObject($pinfo.hProcess, [uint32]::MaxValue)
      $code = [uint32]0; [void][QuietDesk]::GetExitCodeProcess($pinfo.hProcess, [ref]$code)
      [void][QuietDesk]::CloseHandle($pinfo.hProcess); [void][QuietDesk]::CloseHandle($pinfo.hThread)
      [void][QuietDesk]::CloseDesktop($desk)
      if (Test-Path $out) { Get-Content $out; Remove-Item $out -ErrorAction SilentlyContinue }
      exit [int]$code
    }
  }
  $quiet = $false
}
if ($quiet) { "Quiet run: on a desktop of its own, sound and music at 0" }
$scr = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
"Screen: $($scr.Width)x$($scr.Height)"
$dir = Split-Path $Exe
$logs = Join-Path $dir "logs"   # the game's error logs and LocoFix.log (build.py, LocoFix make it)
# LOCOFIX_TEST=1: the game listens only to the mouse from the test (src/LocoFix/test.cpp),
# so clicks land where they should and the user's mouse is neither moved nor taken into account.
# The variables this script sets for the game are put back as they were when it ends (the finally at
# the bottom), so a game started later from the same PowerShell session is not in test mode - and so not on
# the test key, where its progress would look gone and what is played would be saved.
$envBefore = @{}
foreach ($n in "LOCOFIX_TEST", "LOCOFIX_QUIET", "LOCOFIX_TEST_KEY", "LOCOFIX_TEST_SCREEN", "LOCOFIX_TEST_DPI", "LOCOFIX_TEST_ASK", "LOCOFIX_RECORD", "LOCOFIX_RECORD_SEED") {
  $envBefore[$n] = [Environment]::GetEnvironmentVariable($n, "Process") }
try {
$env:LOCOFIX_TEST = "1"
if ($quiet) { $env:LOCOFIX_QUIET = "1" } else { Remove-Item Env:LOCOFIX_QUIET -ErrorAction SilentlyContinue }
if ($Ask) { $env:LOCOFIX_TEST_ASK = "1" } else { Remove-Item Env:LOCOFIX_TEST_ASK -ErrorAction SilentlyContinue }   # -Ask: the editor asks its questions
# The game's settings for the run, in the test key: in test mode LocoFix opens
# HKCU\SOFTWARE\Gromada\Locoland-test wherever the game or LocoFix opens HKCU\SOFTWARE\Gromada\Locoland
# (test_registry.cpp), so the player's own key on this computer is never read or written by a test and
# nothing has to be put back. Every run sets these; the rest of the test key (Players, the window's
# place, the editor's settings) stays from run to run, -ResetTestKey starts it empty.
$testKey = "HKCU:\SOFTWARE\Gromada\Locoland-test"
if ($ResetTestKey -and (Test-Path $testKey)) { Remove-Item -LiteralPath $testKey -Recurse }
if (-not (Test-Path $testKey)) { New-Item $testKey -Force | Out-Null }
$rw, $rh = $Resolution.ToLower().Split("x")
$dwords = [ordered]@{ ScreenX = [int]$rw; ScreenY = [int]$rh; BPP = 16; Device = 0; FullScreen = [int]($SetFull -eq 1)
  Cheats = $Cheats; UnlockMissions = $UnlockMissions; FrameLimit = $FrameLimit; FpsCounter = $FpsCounter; UpdateCheckAtStart = 0 }
foreach ($n in $dwords.Keys) { Set-ItemProperty $testKey -Name $n -Value $dwords[$n] -Type DWord }
Set-ItemProperty $testKey -Name Language -Value $(if ($Language) { $Language } else { "pl" }) -Type String
# -Reg "Name=1,Other=s:text,Players\MinimapSize=s:3": more values (a number is a DWORD, s: a text; a name
# with a backslash goes to that subkey of the test key)
foreach ($pair in ($Reg -split ",")) {
  if (-not $pair) { continue }
  $n, $v = $pair.Split("=", 2)
  $k = $testKey
  if ($n.Contains("\")) { $i = $n.LastIndexOf("\"); $k = Join-Path $testKey $n.Substring(0, $i); $n = $n.Substring($i + 1); if (-not (Test-Path $k)) { New-Item $k -Force | Out-Null } }
  if ($v.StartsWith("s:")) { Set-ItemProperty $k -Name $n -Value $v.Substring(2) -Type String }
  else { Set-ItemProperty $k -Name $n -Value ([int]$v) -Type DWord }
}
"Test key: $Resolution, full screen $($dwords.FullScreen), language $(if ($Language) { $Language } else { 'pl' })$(if ($Reg) { ', ' + $Reg })"
$start = @{ FilePath = $Exe; WorkingDirectory = $dir; PassThru = $true }
$arguments = @()
if ($Editor) { $arguments += "--editor" }
if ($Map) { $arguments += @("--test-map", "`"$Map`"") }
if ($arguments) { $start.ArgumentList = $arguments }
if ($TestScreen) { $env:LOCOFIX_TEST_SCREEN = $TestScreen }
if ($TestDpi) { $env:LOCOFIX_TEST_DPI = $TestDpi }
if ($Record -gt 0) { $env:LOCOFIX_RECORD = "$Record" } else { Remove-Item Env:LOCOFIX_RECORD -ErrorAction SilentlyContinue }
if ($Seed) { $env:LOCOFIX_RECORD_SEED = $Seed } else { Remove-Item Env:LOCOFIX_RECORD_SEED -ErrorAction SilentlyContinue }
# -Env: more environment of the game, "NAME=value,NAME=value" (LOCOFIX_TEST_... switches of test mode)
foreach ($pair in ($Env -split ',' | Where-Object { $_ -match '=' })) {
  $n, $v = $pair -split '=', 2
  if (-not $envBefore.ContainsKey($n)) { $envBefore[$n] = [Environment]::GetEnvironmentVariable($n, "Process") }
  [Environment]::SetEnvironmentVariable($n, $v, "Process") }
$p = Start-Process @start
Remove-Item Env:LOCOFIX_TEST_SCREEN, Env:LOCOFIX_TEST_DPI -ErrorAction SilentlyContinue   # the game has its copy
function Get-Wins { $script:wins = New-Object System.Collections.ArrayList
  $cb = [W+EnumProc]{ param($h, $x) $id = 0; [void][W]::GetWindowThreadProcessId($h, [ref]$id); if ($id -eq $p.Id -and [W]::IsWindowVisible($h)) { [void]$script:wins.Add($h) }; $true }
  [void][W]::EnumWindows($cb, [IntPtr]::Zero) }
# wait for the first window of the game (the launcher), at most $Wait seconds
$deadline = (Get-Date).AddSeconds($Wait)
do { Start-Sleep -Milliseconds 250; Get-Wins; $p.Refresh() } while ($wins.Count -eq 0 -and -not $p.HasExited -and (Get-Date) -lt $deadline)
Start-Sleep -Milliseconds 500
"Process alive: $(-not $p.HasExited)"

# The logs of the running game as one text: the game's own (logs\error<date>.log while it
# runs, renamed to error.log on exit) followed by LocoFix.log, where test mode also lists
# every file the game opens (e.g. "open maps\l01rief.txt"). The game keeps its log open
# for writing, so it is read shared.
function Read-Logs {
  $text = ""
  $files = @(Get-ChildItem (Join-Path $logs "error*.log") -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1) +
           @(Get-Item (Join-Path $logs "LocoFix.log") -ErrorAction SilentlyContinue)
  foreach ($log in $files) {
    if (-not $log) { continue }
    $f = [IO.File]::Open($log.FullName, 'Open', 'Read', 'ReadWrite')
    $text += (New-Object IO.StreamReader($f, [Text.Encoding]::GetEncoding(1251))).ReadToEnd() + "`n"
    $f.Dispose()
  }
  return $text
}

# The game's own window (class "Locoland"); null while only the launcher dialog is up.
function Find-GameWin {
  Get-Wins
  $wins | Where-Object { $k = New-Object Text.StringBuilder 64; [void][W]::GetClassName($_, $k, 64); $k.ToString() -eq 'Locoland' } | Select-Object -First 1
}
# The game opens that window a moment after OK, so it is waited for rather than used as
# soon as the launcher's process exists.
function Wait-GameWin([int]$max = 10) {
  $deadline = (Get-Date).AddSeconds($max)
  while ($true) {
    $w = Find-GameWin
    if ($w) { return $w }
    if ((Get-Date) -ge $deadline) { return $null }
    Start-Sleep -Milliseconds 250
  }
}
# In test mode LocoFix keeps the game active behind other windows (test.cpp: WM_ACTIVATEAPP
# FALSE is not passed to the game), so the test never brings the window forward: the user
# keeps the focus. Only the explicit Alt+Tab step (A) and typing into a file dialog (Q) touch it.
function Focus-Game { }

# Waits at most $max seconds until the logs match $pattern (".*" can span lines).
function Wait-Log($pattern, $max) {
  $deadline = (Get-Date).AddSeconds($max)
  do {
    Focus-Game
    if ([regex]::IsMatch((Read-Logs), $pattern, 'Singleline')) { return $true }
    Start-Sleep -Milliseconds 500
  } while ((Get-Date) -lt $deadline)
  return $false
}
if ($ClickOk -gt 0) {
  Get-Wins
  $gp = [W]::Rd($p.Id, 0x4a9a14); "at the dialog: P=0x{0:X8} flags=0x{1:X8}" -f $gp, [W]::Rd($p.Id, $gp)
  foreach ($h in $wins) { $fs = [W]::GetDlgItem($h, 1005); if ($fs -ne [IntPtr]::Zero) { "Box enabled: " + [W]::IsWindowEnabled($fs); if ($SetFull -eq 0 -and -not [W]::IsWindowEnabled($fs)) { "STOP: box disabled - not clicking OK"; Stop-Process -Id $p.Id -Force; return }; "Full screen ticked: " + [W]::SendMessage($fs, 0xF0, [IntPtr]::Zero, [IntPtr]::Zero); $cur = [int][W]::SendMessage($fs, 0xF0, [IntPtr]::Zero, [IntPtr]::Zero); if ($SetFull -ge 0 -and $cur -ne $SetFull) { [void][W]::SendMessage($fs, 0xF1, [IntPtr]$SetFull, [IntPtr]::Zero); "Setting the box -> " + [W]::SendMessage($fs, 0xF0, [IntPtr]::Zero, [IntPtr]::Zero) } }
    $list = [W]::GetDlgItem($h, 1001)
    if ($list -ne [IntPtr]::Zero) { $sel = [BitConverter]::ToInt32([BitConverter]::GetBytes([W]::SendMessage($list, 0x147, [IntPtr]::Zero, [IntPtr]::Zero).ToInt64()), 0); "Resolution list $([W]::ComboLines($list)); selected: line $sel" }
    if ($PickMode -and $list -ne [IntPtr]::Zero) { $i = [BitConverter]::ToInt32([BitConverter]::GetBytes([int64][W]::SendText($list, 0x14D, [IntPtr](-1), $PickMode)), 0); "Picking '$PickMode' -> line $i"; [void][W]::SendMessage($h, 0x0111, [IntPtr]((1 -shl 16) -bor 1001), $list) }
    $ok = [W]::GetDlgItem($h, 1); if ($ok -ne [IntPtr]::Zero) { "Clicking OK"; [void][W]::PostMessage($h, 0x0111, [IntPtr]1, $ok) } }
  Start-Sleep -Seconds $ClickOk
  $p.Refresh(); "Process alive after OK: $(-not $p.HasExited)"
}

# The game's own screenshot (menu command 40023: Screens\<time>.tga, the back buffer) as a PNG; false
# when none came within 5 s.
function Game-Shot($h, $file) {
  $screens = Join-Path $dir "Screens"
  if (-not (Test-Path $screens)) { New-Item -ItemType Directory $screens | Out-Null }
  $before = @(Get-ChildItem $screens -Filter *.tga -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName + $_.LastWriteTime.Ticks })
  [void][W]::PostMessage($h, 0x0111, [IntPtr]40023, [IntPtr]::Zero)
  $deadline = (Get-Date).AddSeconds(5); $tga = $null
  do { Start-Sleep -Milliseconds 200
    $tga = Get-ChildItem $screens -Filter *.tga -ErrorAction SilentlyContinue | Where-Object { $before -notcontains ($_.FullName + $_.LastWriteTime.Ticks) } | Select-Object -First 1
  } while (-not $tga -and (Get-Date) -lt $deadline)
  if (-not $tga) { return $false }
  # read once the game has let go of the file and it is whole: on a busy machine (the test rig runs
  # several games at once) writing it takes longer than the 300 ms that used to be waited
  $b = $null; $deadline = (Get-Date).AddSeconds(10)
  do { Start-Sleep -Milliseconds 300
    try { $b = [IO.File]::ReadAllBytes($tga.FullName) } catch { $b = $null }
    if ($b -and ($b.Length -lt 18 -or $b.Length -lt 18 + $b[0] + [BitConverter]::ToUInt16($b, 12) * [BitConverter]::ToUInt16($b, 14) * ($b[16] / 8))) { $b = $null }
  } while (-not $b -and (Get-Date) -lt $deadline)
  if (-not $b) { return $false }
  $w = [BitConverter]::ToUInt16($b, 12); $hh = [BitConverter]::ToUInt16($b, 14); $bpp = $b[16]; $top = ($b[17] -band 0x20) -ne 0
  $bytes = $bpp / 8; $off = 18 + $b[0]
  $fmt = if ($bytes -eq 4) { [Drawing.Imaging.PixelFormat]::Format32bppRgb } else { [Drawing.Imaging.PixelFormat]::Format24bppRgb }
  $bmp = New-Object Drawing.Bitmap $w, $hh, $fmt
  $data = $bmp.LockBits((New-Object Drawing.Rectangle 0, 0, $w, $hh), [Drawing.Imaging.ImageLockMode]::WriteOnly, $fmt)
  for ($y = 0; $y -lt $hh; $y++) {
    $src = $off + $(if ($top) { $y } else { $hh - 1 - $y }) * $w * $bytes
    [Runtime.InteropServices.Marshal]::Copy($b, $src, [IntPtr]($data.Scan0.ToInt64() + $y * $data.Stride), $w * $bytes)
  }
  $bmp.UnlockBits($data); $bmp.Save($file); $bmp.Dispose()
  Remove-Item $tga.FullName -ErrorAction SilentlyContinue
  return $true
}

function Save-Shot($h, $file) {
  $r = New-Object W+RECT; [void][W]::GetWindowRect($h, [ref]$r)
  $bmp = New-Object Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
  $g = [Drawing.Graphics]::FromImage($bmp)
  # PrintWindow draws just the game window, even when something covers it, without bringing
  # it forward; only when the result is black (some Direct3D modes) is the window brought
  # forward for a moment and the screen copied instead.
  $hdc = $g.GetHdc(); [void][W]::PrintWindow($h, $hdc, 2); $g.ReleaseHdc($hdc)
  $mid = $bmp.GetPixel([int]($bmp.Width / 2), [int]($bmp.Height / 2))
  if ($mid.R + $mid.G + $mid.B -eq 0 -and $quiet) {
    $g.Dispose(); $bmp.Dispose()
    if (Game-Shot $h $file) { "Screenshot: $file (the game's own)" } else { "Screenshot: none - PrintWindow black and no game screenshot" }
    return
  }
  if ($mid.R + $mid.G + $mid.B -eq 0) { [void][W]::SetForegroundWindow($h); Start-Sleep -Milliseconds 800; $g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size) }
  $bmp.Save($file); $g.Dispose(); $bmp.Dispose()
  "Screenshot: $file"
}

# The game started again (LocoFix restart.cpp: a new process of the same exe, the old one ends):
# the test goes on with the new one. False when none came within $max seconds.
function Follow-Restart([int]$max) {
  $old = $script:p; $deadline = (Get-Date).AddSeconds($max); $new = $null
  $path = (Resolve-Path $Exe).Path
  do {
    $new = Get-Process Locoland -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne $old.Id -and $_.Path -eq $path -and $_.StartTime -gt $old.StartTime } | Select-Object -First 1
    if (-not $new) { Start-Sleep -Milliseconds 300 }
  } while (-not $new -and (Get-Date) -lt $deadline)
  if (-not $new) { Write-Host "STOP: the game did not start again"; return $false }
  [void]$old.WaitForExit(30000)
  $script:p = $new; Write-Host "Restarted: pid $($new.Id) (the old game ended: $($old.HasExited))"
  $script:game = Wait-GameWin 30
  if (-not $script:game) { Write-Host "STOP: the window of the restarted game did not appear"; return $false }
  return $true
}

# Steps sent to the game window: "code@seconds,code@seconds" (virtual key code, e.g.
# 13 = Enter, or a mouse step), each followed by a screenshot <Shot>_<n>.png.
# The user's mouse is not moved.
if ($WaitFor) {
  $seen = Wait-Log $WaitFor $LogWait
  "WaitFor '$WaitFor': $seen"; Start-Sleep -Seconds 3   # the menu needs a moment after loading
}
if ($Steps) {
  $game = Wait-GameWin 10
  $p.Refresh()
  if (-not $game -and $p.HasExited -and (Follow-Restart 15)) { $game = $script:game }   # restarted already
  if (-not $game) {
    "STOP: the Locoland window did not appear within $Wait s - is the game still on the launcher dialog?"
    Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
    return
  }
  # -Menu: the scripts lay the menu out for a 1024x768 screen and the game fits that 4:3
  # picture into the game area (scaled to the height, centred - pillarboxes in a 16:9
  # window), so a menu point is scaled and moved to get the point of the game area.
  $ms = 1.0; $mox = 0.0; $moy = 0.0
  if ($Menu) {
    $c = New-Object W+RECT; [void][W]::GetClientRect($game, [ref]$c)
    $cw = $c.R - $c.L; $ch = $c.B - $c.T
    $ms = [Math]::Min($cw / 1024.0, $ch / 768.0)
    $mox = ($cw - 1024 * $ms) / 2; $moy = ($ch - 768 * $ms) / 2
    "Game area ${cw}x${ch}, menu scale $([Math]::Round($ms, 4)) offset $([Math]::Round($mox, 1)),$([Math]::Round($moy, 1))"
  }
  $n = 0
  foreach ($step in $Steps.Split(',')) {
    $vk, $sec = $step.Split('@', 2); $n++
    if ($sec -match '^(\d+)\?(.+)$' -and [regex]::IsMatch((Read-Logs), $Matches[2], 'Singleline')) {
      "Step ${n}: already done"; continue
    }
    if ($vk -match '^d(\d+):(\d+)-(\d+):(\d+)$') {
      # middle button drag (camera panning, src/LocoFix/mouse_pan.cpp): press at the first
      # point, move to the second in 10 steps over half a second, release
      $x0, $y0, $x1, $y1 = [int]$Matches[1], [int]$Matches[2], [int]$Matches[3], [int]$Matches[4]
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, [IntPtr](($y0 -shl 16) -bor $x0))
      Start-Sleep -Milliseconds 150
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0207, [IntPtr](($y0 -shl 16) -bor $x0))
      for ($i = 1; $i -le 10; $i++) {
        Start-Sleep -Milliseconds 50
        $x = $x0 + [int](($x1 - $x0) * $i / 10); $y = $y0 + [int](($y1 - $y0) * $i / 10)
        [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, [IntPtr](($y -shl 16) -bor $x))
      }
      Start-Sleep -Milliseconds 100
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0208, [IntPtr](($y1 -shl 16) -bor $x1))
    } elseif ($vk -ceq 'w') {
      # the engine's mouse state (World.mouse at World+0x230, struct Mouse in re/types.txt) and
      # the menu item under the cursor (World.menu.hover, World+0x260), to see where the game
      # thinks the cursor is
      $world = [long][W]::Rd($p.Id, 0x4a9d38)
      $f = { param($o) [BitConverter]::ToSingle([BitConverter]::GetBytes([W]::Rd($p.Id, $world + $o)), 0) }
      $hover = [long][W]::Rd($p.Id, $world + 0x260)
      $hoverVid = if ($hover -ne 0) { [W]::Rd($p.Id, [long][W]::Rd($p.Id, $hover + 0x1c) + 4) } else { 0 }
      "Mouse: buttons=0x{0:x} world={1},{2} screen={3},{4} camera={5},{6} hover vid={7}" -f ([W]::Rd($p.Id, $world + 0x230)), (& $f 0x238), (& $f 0x23c), (& $f 0x240), (& $f 0x244), (& $f 0x44), (& $f 0x48), $hoverVid
      # the human player's state bar (World.players[World.army], struct Player): panel, bar objects,
      # the screen position of bar objects 80 and 102 (the first icon of the depot list and of
      # its second row, LocoFix depot_rows.cpp), the flagman depot's queue and the entry of it picked (Player.queueEntry
      # +0x30, -1 none)
      $player = [long][W]::Rd($p.Id, $world + 0x220 + 4 * (([W]::Rd($p.Id, $world + 0x21c)) -band 3))   # the local player's: players[World.army]
      $count = [W]::Rd($p.Id, $player + 0x18); $items = [long][W]::Rd($p.Id, $player + 0x20)
      $g = { param($o, $k) [BitConverter]::ToSingle([BitConverter]::GetBytes([W]::Rd($p.Id, $o + $k)), 0) }
      $pos = { param($i) if ($i -lt $count) { $o = [long][W]::Rd($p.Id, $items + 4 * $i); "{0},{1}" -f [int](& $g $o 0x30), [int]((& $g $o 0x34) - (& $g $o 0x38)) } else { "-" } }
      $flagman = [long][W]::Rd($p.Id, $player + 0x10)
      $queue = if ($flagman -ne 0) { $qn = [W]::Rd($p.Id, $flagman + 0x494); $q = @(); for ($i = 0; $i -lt [Math]::Min($qn, 10); $i++) { $q += [W]::Rd($p.Id, $flagman + 0xa4 + 2 * $i) -band 0xffff }; "$qn [" + ($q -join " ") + "]" } else { "-" }
      $baseAt = "-"; for ($i = 0; $i -lt $count; $i++) { $o = [long][W]::Rd($p.Id, $items + 4 * $i); if ($o -ne 0 -and ([W]::Rd($p.Id, [long][W]::Rd($p.Id, $o + 0x1c) + 4)) -in 450, 1100, 1150) { $baseAt = "{0},{1},{2}" -f [int](& $g $o 0x30), [int](& $g $o 0x34), [int](& $g $o 0x38) } }
      "Bar base (VID 450, or 1100/1150 at twice/three times its size) x,y,z: $baseAt"
      # every bar object as index:VID@x,y (its position minus z: the screen position plus the camera), h when hidden
      # (the object's invisible flag 0x8000 or its VID's hidden flag 0x400)
      $some = foreach ($i in 0..($count - 1)) { if ($i -ge 0 -and $i -lt $count) { $o = [long][W]::Rd($p.Id, $items + 4 * $i); $v = [long][W]::Rd($p.Id, $o + 0x1c); $hid = if ((([W]::Rd($p.Id, $o + 0x28)) -band 0x8000) -or (([W]::Rd($p.Id, $v + 0x14)) -band 0x400)) { "h" } else { "" }; "${i}:" + [W]::Rd($p.Id, $v + 4) + "@" + (& $pos $i) + $hid } }
      "Bar objects: " + ($some -join " ")
      $fm = if ($flagman -ne 0) { "{0}@{1},{2}" -f [W]::Rd($p.Id, [long][W]::Rd($p.Id, $flagman + 0x1c) + 4), [int](& $g $flagman 0x30), [int](& $g $flagman 0x34) } else { "-" }
      "Bar: panel={0} objects={1} icon80={2} icon102={3} queue={4} flagman={5} entry={6}" -f (([W]::Rd($p.Id, $player + 0x2c)) -band 0xffef), $count, (& $pos 80), (& $pos 102), $queue, $fm, [int][W]::Rd($p.Id, $player + 0x30)
      "Money: {0}" -f [W]::Rd($p.Id, $player + 4)   # PlayerBase.money of the human player (script GetMoney(0))
      # the cursor's type (g_cursor 0x4a9d44, its animation +0x48: the type of Cursor_SetCursor, the names in
      # g_cursorNames), the object under the cursor (Player+0x24) as VID/army/hp, and the flagman's goal (+0x3c) and
      # command (flags bits 2-6)
      $obj = { param($o) if ($o -ne 0) { "{0}/{1}/{2}@{3},{4}" -f [W]::Rd($p.Id, [long][W]::Rd($p.Id, $o + 0x1c) + 4), ((([W]::Rd($p.Id, $o + 0x28)) -shr 10) -band 3), [W]::Rd($p.Id, $o + 0x54), [int](& $g $o 0x30), [int](& $g $o 0x34) } else { "-" } }
      $under = [long][W]::Rd($p.Id, $player + 0x24)
      $goal = if ($flagman -ne 0) { & $obj ([long][W]::Rd($p.Id, $flagman + 0x3c)) } else { "-" }
      $command = if ($flagman -ne 0) { (([W]::Rd($p.Id, $flagman + 0x28)) -shr 2) -band 0x1f } else { "-" }
      "Cursor: type={0} under={1} flagman goal={2} command={3}" -f [W]::Rd($p.Id, [long][W]::Rd($p.Id, 0x4a9d44) + 0x48), (& $obj $under), $goal, $command
      # the train of the flagman (else of the unit under the cursor), car by car from the first (Engine prevCar +0xa4,
      # nextCar +0xa8; a car's VID has spriteClass 0x15): VID/army behave hp ammo (Unit.behave +0x8c, hp +0x54, ammo +0x80 / 64)
      $car = if ($flagman -ne 0) { $flagman } else { $under }
      if ($car -ne 0 -and ([W]::Rd($p.Id, [long][W]::Rd($p.Id, $car + 0x1c) + 0x10)) -eq 0x15) {
        for ($i = 0; $i -lt 200 -and ([long][W]::Rd($p.Id, $car + 0xa4)) -ne 0; $i++) { $car = [long][W]::Rd($p.Id, $car + 0xa4) }
        $cars = @(); for ($i = 0; $i -lt 40 -and $car -ne 0; $i++) {
          $cars += "{0}/{1} beh={2} hp={3} ammo={4}" -f [W]::Rd($p.Id, [long][W]::Rd($p.Id, $car + 0x1c) + 4), ((([W]::Rd($p.Id, $car + 0x28)) -shr 10) -band 3), [W]::Rd($p.Id, $car + 0x8c), [W]::Rd($p.Id, $car + 0x54), [Math]::Floor([W]::Rd($p.Id, $car + 0x80) / 64)
          $car = [long][W]::Rd($p.Id, $car + 0xa8) }
        "Train: " + ($cars -join "; ")
      } else { "Train: -" }
    } elseif ($vk -eq 't') {
      # the tooltip under the virtual cursor: MouseTip_Update 0x4257f0 keeps the current
      # tip text in the String at 0x4a9d58, so a test can check that a hover hit the
      # wanted menu item before clicking it
      $tipAddr = [long][W]::Rd($p.Id, 0x4a9d58)
      $tip = if ($tipAddr -ne 0) { [W]::Str($p.Id, $tipAddr, 128) } else { "" }
      "Tooltip: '$tip'"
    } elseif ($vk -cmatch '^([SL])(.+)$') {
      # editor mode: File > Save / Load of that map without the dialog
      $id = if ($Matches[1] -eq 'S') { 40002 } else { 40001 }
      $what = if ($Matches[1] -eq 'S') { "Save" } else { "Load" }
      $r = [W]::Command($game, $id, $Matches[2])
      "${what} $($Matches[2]): " + $(if ($r -eq 1) { "ok" } elseif ($r -lt 0) { "no answer" } else { "failed" })
    } elseif ($vk -cmatch '^(?:Q|O(?![a-z]+:-?\d))(.*)$') {   # not O<kind>:<numbers>, the damage below
      # the game's file dialog (a #32770 window of the process): the name typed into its file
      # name box (the Edit with id 1001) and OK, or Cancel
      # - the enabled one when there are more (a question box over its dialog, which it disables)
      $file = $Matches[1]
      $dlg = $null
      $cb = [W+EnumProc]{ param($h, $x) $id = 0; [void][W]::GetWindowThreadProcessId($h, [ref]$id); $c = New-Object Text.StringBuilder 64; [void][W]::GetClassName($h, $c, 64); if ($id -eq $p.Id -and [W]::IsWindowVisible($h) -and $c.ToString() -eq '#32770' -and (-not $script:dlg -or [W]::IsWindowEnabled($h))) { $script:dlg = $h }; $true }
      [void][W]::EnumWindows($cb, [IntPtr]::Zero)
      if (-not $dlg) { "Dialog: none open" } else {
        $t = New-Object Text.StringBuilder 128; [void][W]::GetWindowText($dlg, $t, 128); "Dialog: '$($t.ToString())'"
        if ($Shot) { Save-Shot $dlg ($Shot -replace '\.png$', "_${n}_dialog.png") }
        if ($file -match '^#(\d+)$') {   # a question's button by its id: 6 Yes, 7 No, 2 Cancel
          [void][W]::PostMessage($dlg, 0x0111, [IntPtr][int]$Matches[1], [IntPtr]::Zero)
        } elseif ($file) {
          $edit = [W]::ChildById($dlg, 1001, "Edit")
          if ($edit -eq [IntPtr]::Zero) { $edit = [W]::ChildById($dlg, 1148, "Edit") }   # the Vista dialog's name box
          if ($edit -eq [IntPtr]::Zero) { $edit = [W]::GetDlgItem($dlg, 1152) }   # the old dialog
          [void][W]::SendText($edit, 0x000C, [IntPtr]::Zero, $file)
          # and typed over it as keys: the Vista dialog (IFileSaveDialog) takes no WM_SETTEXT's name - only its box's
          # own change notice, which typed characters send (the dialog otherwise keeps the name it proposed)
          [void][W]::SendMessage($edit, 0x00B1, [IntPtr]::Zero, [IntPtr](-1))   # EM_SETSEL: all
          foreach ($ch in $file.ToCharArray()) { [void][W]::SendMessage($edit, 0x0102, [IntPtr][int]$ch, [IntPtr]::Zero) }   # WM_CHAR
          [void][W]::PostMessage($dlg, 0x0111, [IntPtr]1, [IntPtr]::Zero)   # IDOK
        } else {
          [void][W]::PostMessage($dlg, 0x0111, [IntPtr]2, [IntPtr]::Zero)   # IDCANCEL
        }
      }
    } elseif ($vk -cmatch '^V(-?\d+):(-?\d+)$') {
      # editor test mode: the top-left of the view on the map
      "View $($Matches[1]),$($Matches[2]): " + [W]::Command($game, 40040, "$($Matches[1]) $($Matches[2])")
    } elseif ($vk -cmatch '^B(.*)$') {
      # editor test mode: every factory's and repair point's lines and posts into LocoFix.log, tagged
      "Posts $($Matches[1]): " + [W]::Command($game, 40053, $Matches[1])
    } elseif ($vk -cmatch '^F(-?\d+):(-?\d+)$') {
      # editor test mode: the panel of the factory at a map point (its plan, its build list)
      "Factory panel $($Matches[1]),$($Matches[2]): " + [W]::Command($game, 40047, "$($Matches[1]) $($Matches[2])")
    } elseif ($vk -ceq 'H') {
      # editor test mode: the factory panel's texts and choices of its last frame into LocoFix.log
      "Panel rows: " + [W]::Command($game, 40052, "")
    } elseif ($vk -cmatch '^G(\d+)(?::(\d+))?$' -or $vk -cmatch '^T(.+)$') {
      # editor test mode: the middle of the factory panel's n-th text or choice (G<n>), or of the one whose
      # text begins so (T[<k>|]<text>), clicked as k<x>:<y>
      $r = if ($vk[0] -ceq 'T') { [W]::Command($game, 40051, "=" + $Matches[1]) } else { [W]::Command($game, 40051, $Matches[1]) }
      $hold = if ($vk[0] -ceq 'G' -and $Matches[2]) { [int]$Matches[2] } else { 100 }
      if ($r -le 0) { "Panel row $($Matches[1]): none" } else {
        $l = [IntPtr]$r
        "Panel row $($Matches[1]) at $($r -band 0xffff),$($r -shr 16)"
        [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, $l)
        Start-Sleep -Milliseconds 150
        [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0201, $l)
        Start-Sleep -Milliseconds $hold
        [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0202, $l)
      }
    } elseif ($vk -cmatch '^P(\d+)(?::(-?\d+))?(?:/(\d+))?$') {
      # editor test mode: the palette's object of that VID picked to place (army -1 or none: as in the missions);
      # /<look>: the kind of a VID of two whose first look it is (P626/4: the white picket fence, editor_kinds.h)
      $army = if ($Matches[2]) { $Matches[2] } else { "-1" }
      $look = if ($Matches[3]) { $Matches[3] } else { "-1" }
      "Pick $($Matches[1]) army ${army} look ${look}: " + [W]::Command($game, 40050, "$($Matches[1]) $army $look")
    } elseif ($vk -cmatch '^D(-?\d+):(-?\d+)$') {
      # editor test mode: the rail points near a map point into LocoFix.log
      "Rail points $($Matches[1]),$($Matches[2]): " + [W]::Command($game, 40041, "$($Matches[1]) $($Matches[2])")
    } elseif ($vk -cmatch '^#(\w*)=([\d.]+)$') {
      # editor test mode: the objects of those VIDs (#tag=n.n.n) in the layer lists - entries, objects, taken away,
      # linked, left alone (linked to a host that is gone) - into LocoFix.log
      "Count $($Matches[1]): " + [W]::Command($game, 40091, "$($Matches[1])|$($Matches[2] -replace '\.', ',')")
    } elseif ($vk -cmatch '^Y(-?\d+):(-?\d+)(?::(\d+))?$') {
      # editor test mode: the ground's GRID, the picture's heights and the rails' levels near a map point into LocoFix.log
      $r = if ($Matches[3]) { $Matches[3] } else { "60" }
      "Heights $($Matches[1]),$($Matches[2]) r ${r}: " + [W]::Command($game, 40054, "$($Matches[1]) $($Matches[2]) $r")
    } elseif ($vk -cmatch '^W(.*)$') {
      # editor test mode: the waters' model (its layers, invariants, the time of a rebuild, the shadow check's counts) into
      # LocoFix.log, tagged (src/LocoFix/water_layers.h; tools\water_layers.py compare reads it)
      "Water $($Matches[1]): " + [W]::Command($game, 40055, $Matches[1])
    } elseif ($vk -cmatch '^([KU])(\d+)$') {
      # a key only pressed (K) or only let go (U), to hold Shift over a drag: K16,l..,U16
      $down = $Matches[1] -eq 'K'
      [void][W]::PostMessage($game, $(if ($down) { 0x0100 } else { 0x0101 }), [IntPtr][int]$Matches[2], [IntPtr]$(if ($down) { 1 } else { 0xC0000001 }))
      "Key $($Matches[2]) " + $(if ($down) { "down" } else { "up" })
    } elseif ($vk -cmatch '^r(\d+):(\d+)$') {
      # the auto-repeat of a held key: WM_KEYDOWN with bit 30 (the key was down before) set
      for ($i = 0; $i -lt [int]$Matches[2]; $i++) { [void][W]::PostMessage($game, 0x0100, [IntPtr][int]$Matches[1], [IntPtr]0x40000001); Start-Sleep -Milliseconds 40 }
      "Key $($Matches[1]) repeated $($Matches[2]) times"
    } elseif ($vk -cmatch '^O([a-z]+(?::-?[\d.]+)+)$') {
      # editor test mode: damage put into the ground picture's depth on purpose (REPAIR MAP's tests, tools\ground_fuzz.py),
      # O<kind>:<numbers> - Oblob:x:y:r:dz, Ostreaks:x0:x1:n:dz, Opixels:n:seed:dz, Osquare:x:y:dz (src/LocoFix/editor_ground.h)
      $r = [W]::Command($game, 40056, ($Matches[1] -replace ':', ' '))
      "Damage $($Matches[1]): " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -cmatch '^Z(\d+):(\d+)$') {
      # editor test mode: File > Map size without the dialogs
      $r = [W]::Command($game, 40044, "$($Matches[1]) $($Matches[2])")
      "Map size $($Matches[1]) x $($Matches[2]): " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -cmatch '^R(.+)$') {
      # editor test mode: the map renamed (Rename or delete without the dialog)
      $r = [W]::Command($game, 40048, $Matches[1])
      "Rename to $($Matches[1]): " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -ceq 'X') {
      # editor test mode: the map deleted (Rename or delete without the questions)
      $r = [W]::Command($game, 40049, "")
      "Delete: " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -cmatch '^E(.+)$') {
      # editor test mode: File > Export map into that .zip without the dialogs
      $r = [W]::Command($game, 40045, $Matches[1])
      "Export $($Matches[1]): " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -cmatch '^I(.+)$') {
      # editor test mode: File > Import map of that .zip, <zip>|overwrite|rename|ask (ask: the question is shown)
      $r = [W]::Command($game, 40046, $Matches[1])
      "Import $($Matches[1]): " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -cmatch '^N(.+)$') {
      # editor test mode: File > New without the dialog, <name>:<ground line>[:<width>:<height>]
      $r = [W]::Command($game, 40043, ($Matches[1] -replace ':', ' '))
      "New map $($Matches[1]): " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -cmatch '^u(.+)$') {
      # editor test mode: GROUND PICTURES' import without the dialog (src/LocoFix/editor_ground_io.h),
      # u[new:<name>|]<colour>|<height>|<above|seen>[|<grey at 0>|<grey a level>] ("-": the picture's own or the default)
      $r = [W]::Command($game, 40057, $Matches[1])
      "Import ground $($Matches[1]): " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -cmatch '^v(.+)$') {
      # editor test mode: GROUND PICTURES' export without the dialog, v<colour file>|<above|seen> (the height file next to it)
      $r = [W]::Command($game, 40058, $Matches[1])
      "Export ground $($Matches[1]): " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -cmatch '^M(.+)$') {
      # editor test mode: the mission settings of a file instead of File > Mission settings
      $r = [W]::Command($game, 40042, $Matches[1])
      "Mission settings $($Matches[1]): " + $(if ($r -eq 1) { "ok" } else { "failed" })
    } elseif ($vk -cmatch '^C(\d+)$') {
      # a character: the scripts' GetKey() reads WM_CHAR, and a posted key gives the lower case
      # one (the Shift of a posted key is not in the keyboard state) - C77 is the developer key M
      [void][W]::PostMessage($game, 0x0102, [IntPtr][int]$Matches[1], [IntPtr]1)
      "Character $($Matches[1])"
    } elseif ($vk -cmatch '^!L([0-9A-Fa-f]{8})$') {
      # the game window's keyboard layout (WM_INPUTLANGCHANGEREQUEST): a Polish one makes the right Alt AltGr there
      $hkl = [W]::LoadKeyboardLayout($Matches[1], 0)
      [void][W]::PostMessage($game, 0x0050, [IntPtr]::Zero, $hkl); Start-Sleep -Milliseconds 300
      "Keyboard layout $($Matches[1]) asked of the game's window (0x$($hkl.ToString('X')))"
    } elseif ($vk -cmatch '^!(\d+(?:\.\d+)*)$') {
      # real keys, as a player presses them: the game in front, each key down in order, then up in the reverse
      $keys = @($Matches[1].Split('.') | ForEach-Object { [int]$_ })
      # the game must be in front before a key goes down: else the keys go elsewhere and the step proves nothing - asked
      # up to five times, then the run stops here, nothing pressed, and says why
      $shown = $Matches[1]
      for ($try = 0; $try -lt 5 -and [W]::GetForegroundWindow() -ne $game; ++$try) {
        # Windows lets a program bring a window in front only when it had the last input: from the second try a key
        # nothing uses (F24) goes down and up first, which makes this script that program
        if ($try -gt 0) { [W]::keybd_event([byte]0x87, 0, 0, [IntPtr]::Zero); [W]::keybd_event([byte]0x87, 0, 2, [IntPtr]::Zero) }
        [void][W]::SetForegroundWindow($game); Start-Sleep -Milliseconds 300
      }
      if ([W]::GetForegroundWindow() -ne $game) {
        "Real keys $shown NOT pressed: the game is not in front (asked 5 times) - the run stops"
        throw "real keys $shown`: the game is not in front"
      }
      $ext = { param($k) if ($k -in 165, 163, 37, 38, 39, 40, 45, 46) { 1 } else { 0 } }   # the right Alt and Ctrl, the arrows: extended keys
      foreach ($k in $keys) { [W]::keybd_event([byte]$k, 0, (& $ext $k), [IntPtr]::Zero); Start-Sleep -Milliseconds 60 }
      [array]::Reverse($keys)
      foreach ($k in $keys) { [W]::keybd_event([byte]$k, 0, (2 -bor (& $ext $k)), [IntPtr]::Zero); Start-Sleep -Milliseconds 60 }
      "Real keys $shown (game in front = $([W]::GetForegroundWindow() -eq $game))"
    } elseif ($vk -cmatch '^A(\d+)$') {
      # Alt+Tab away from the game (real keys, as a player would press them), a screenshot of
      # the game window while another one is in front, and after that many seconds Alt+Tab back
      $alttab = { [W]::keybd_event(0x12, 0, 0, [IntPtr]::Zero); Start-Sleep -Milliseconds 100; [W]::keybd_event(0x09, 0, 0, [IntPtr]::Zero)
        Start-Sleep -Milliseconds 50; [W]::keybd_event(0x09, 0, 2, [IntPtr]::Zero); Start-Sleep -Milliseconds 300; [W]::keybd_event(0x12, 0, 2, [IntPtr]::Zero) }
      & $alttab; Start-Sleep -Seconds 2
      "Alt+Tab away: game in front = $([W]::GetForegroundWindow() -eq $game), minimised = $([W]::IsIconic($game))"
      if ($Shot) {
        $r = New-Object W+RECT; [void][W]::GetWindowRect($game, [ref]$r); $file = $Shot -replace '\.png$', "_${n}_away.png"
        if ($r.R -gt $r.L) { $bmp = New-Object Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T); $g = [Drawing.Graphics]::FromImage($bmp)
          $hdc = $g.GetHdc(); [void][W]::PrintWindow($game, $hdc, 2); $g.ReleaseHdc($hdc); $bmp.Save($file); $g.Dispose(); $bmp.Dispose(); "Screenshot: $file" }
      }
      Start-Sleep -Seconds ([Math]::Max(0, [int]$Matches[1] - 2)); & $alttab; Start-Sleep -Seconds 1
      "Alt+Tab back: game in front = $([W]::GetForegroundWindow() -eq $game), minimised = $([W]::IsIconic($game))"
    } elseif ($vk -ceq 'a') {
      # Alt+Tab away from the game only (real keys) - the game stays behind until a real click brings it back (H)
      [W]::keybd_event(0x12, 0, 0, [IntPtr]::Zero); Start-Sleep -Milliseconds 100; [W]::keybd_event(0x09, 0, 0, [IntPtr]::Zero)
      Start-Sleep -Milliseconds 50; [W]::keybd_event(0x09, 0, 2, [IntPtr]::Zero); Start-Sleep -Milliseconds 300; [W]::keybd_event(0x12, 0, 2, [IntPtr]::Zero)
      Start-Sleep -Seconds 1
      "Alt+Tab away: game in front = $([W]::GetForegroundWindow() -eq $game)"
    } elseif ($vk -cmatch '^([HU])(-?\d+):(-?\d+)$') {
      # the REAL cursor (594; with -Env LOCOFIX_DET_HUMAN=1 the game follows the real mouse): U<x>:<y> moved to that
      # point of the game's client area, H<x>:<y> moved there (R is the editor's Rename) and the left button pressed and let go (real input)
      $pt = New-Object W+POINT; $pt.X = [int]$Matches[2]; $pt.Y = [int]$Matches[3]; [void][W]::ClientToScreen($game, [ref]$pt)
      [void][W]::SetCursorPos($pt.X, $pt.Y); Start-Sleep -Milliseconds 300
      if ($Matches[1] -ceq 'H') {
        [W]::mouse_event(0x0002, 0, 0, 0, [IntPtr]::Zero); Start-Sleep -Milliseconds 100; [W]::mouse_event(0x0004, 0, 0, 0, [IntPtr]::Zero)
      }
      Start-Sleep -Milliseconds 300
      "Real cursor $(if ($Matches[1] -ceq 'H') { 'click' } else { 'move' }) at $($Matches[2]),$($Matches[3]) (screen $($pt.X),$($pt.Y)): game in front = $([W]::GetForegroundWindow() -eq $game)"
    } elseif ($vk -cmatch '^c(\d+)$') {
      [void][W]::PostMessage($game, 0x0111, [IntPtr][int]$Matches[1], [IntPtr]::Zero)
      "Command $($Matches[1])"
    } elseif ($vk -match '^([\^+])(\d+)$') {
      # a key with Ctrl (^) or Shift (+): the editor follows the modifier key's own messages
      # (posted keys do not change the keyboard state)
      $code = [int]$Matches[2]; $mod = if ($Matches[1] -eq '^') { 17 } else { 16 }
      [void][W]::PostMessage($game, 0x0100, [IntPtr]$mod, [IntPtr]1)
      [void][W]::PostMessage($game, 0x0100, [IntPtr]$code, [IntPtr]1)
      Start-Sleep -Milliseconds 100
      [void][W]::PostMessage($game, 0x0101, [IntPtr]$code, [IntPtr]0xC0000001)
      [void][W]::PostMessage($game, 0x0101, [IntPtr]$mod, [IntPtr]0xC0000001)
    } elseif ($vk -cmatch '^([jJ])(\d+):(\d+)$') {
      # the left button only pressed (j) or only let go (J) at a point: a stroke with other steps between
      $x, $y = [int]$Matches[2], [int]$Matches[3]
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, [IntPtr](($y -shl 16) -bor $x))
      Start-Sleep -Milliseconds 50
      [void][W]::PostMessage($game, 0x8001, [IntPtr]$(if ($Matches[1] -ceq 'j') { 0x0201 } else { 0x0202 }), [IntPtr](($y -shl 16) -bor $x))
      "Left button $(if ($Matches[1] -ceq 'j') { 'down' } else { 'up' }) at ${x},${y}"
    } elseif ($vk -cmatch '^g(\d+):(\d+)-(\d+):(\d+):(\d+)(?::(\d+))?(?::([lrn]))?(?::(\d+))?$') {
      # a fast drag back and forth (a brush waved over the map): g<x0>:<y0>-<x1>:<y1>:<ms>[:<period>[:<l|r|n>[:<every>]]] -
      # the button pressed at the first point (l left, the default; r right; n none: the mouse only moved), the cursor
      # going to the second point and back every <period> ms (800) for <ms> ms, a move every <every> ms (8: a 125 Hz
      # mouse; 0: a fixed path - <ms> moves, <period> moves there and back), the button let go where the cursor is then;
      # the moves sent and their rate are printed
      $x0, $y0, $x1, $y1 = [int]$Matches[1], [int]$Matches[2], [int]$Matches[3], [int]$Matches[4]
      $total = [int]$Matches[5]; $period = if ($Matches[6]) { [int]$Matches[6] } else { 800 }
      $button = if ($Matches[7]) { $Matches[7] } else { 'l' }; $every = if ($Matches[8]) { [int]$Matches[8] } else { 8 }
      $down, $up = if ($button -eq 'r') { 0x0204, 0x0205 } else { 0x0201, 0x0202 }
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, [IntPtr](($y0 -shl 16) -bor $x0))
      Start-Sleep -Milliseconds 150
      if ($button -ne 'n') { [void][W]::PostMessage($game, 0x8001, [IntPtr]$down, [IntPtr](($y0 -shl 16) -bor $x0)) }
      # <every> 0: the same places in every run - <ms> moves, <period> moves a way there and back, 1 ms apart
      $clock = [Diagnostics.Stopwatch]::StartNew(); $moves = 0; $x = $x0; $y = $y0
      while ($(if ($every -eq 0) { $moves -lt $total } else { $clock.ElapsedMilliseconds -lt $total })) {
        $phase = if ($every -eq 0) { ($moves % $period) / $period } else { ($clock.ElapsedMilliseconds % $period) / $period }
        $f = if ($phase -lt 0.5) { 2 * $phase } else { 2 - 2 * $phase }
        $x = $x0 + [int](($x1 - $x0) * $f); $y = $y0 + [int](($y1 - $y0) * $f)
        [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, [IntPtr](($y -shl 16) -bor $x)); $moves++
        [Threading.Thread]::Sleep([Math]::Max(1, $every))
      }
      $spent = $clock.ElapsedMilliseconds
      Start-Sleep -Milliseconds 50
      if ($button -ne 'n') { [void][W]::PostMessage($game, 0x8001, [IntPtr]$up, [IntPtr](($y -shl 16) -bor $x)) }
      "Wave ${x0},${y0} - ${x1},${y1} ($button): $moves moves in $spent ms ($([Math]::Round($moves * 1000.0 / [Math]::Max(1, $spent))) a second)"
    } elseif ($vk -match '^l(\d+):(\d+)-(\d+):(\d+)$') {
      # left button drag: press at the first point, move to the second in 10 steps, release
      $x0, $y0, $x1, $y1 = [int]$Matches[1], [int]$Matches[2], [int]$Matches[3], [int]$Matches[4]
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, [IntPtr](($y0 -shl 16) -bor $x0))
      Start-Sleep -Milliseconds 150
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0201, [IntPtr](($y0 -shl 16) -bor $x0))
      for ($i = 1; $i -le 10; $i++) {
        Start-Sleep -Milliseconds 50
        $x = $x0 + [int](($x1 - $x0) * $i / 10); $y = $y0 + [int](($y1 - $y0) * $i / 10)
        [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, [IntPtr](($y -shl 16) -bor $x))
      }
      Start-Sleep -Milliseconds 100
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0202, [IntPtr](($y1 -shl 16) -bor $x1))
    } elseif ($vk -cmatch '^b(\d+):(\d+)-(\d+):(\d+)$') {
      # right button drag (a stroke of the right button: the brushes' "away" or "original back"), as l;
      # not q: a step beginning with A or Q (either case) makes the run a visible one (here and in the rig's agent)
      $x0, $y0, $x1, $y1 = [int]$Matches[1], [int]$Matches[2], [int]$Matches[3], [int]$Matches[4]
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, [IntPtr](($y0 -shl 16) -bor $x0))
      Start-Sleep -Milliseconds 150
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0204, [IntPtr](($y0 -shl 16) -bor $x0))
      for ($i = 1; $i -le 10; $i++) {
        Start-Sleep -Milliseconds 50
        $x = $x0 + [int](($x1 - $x0) * $i / 10); $y = $y0 + [int](($y1 - $y0) * $i / 10)
        [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, [IntPtr](($y -shl 16) -bor $x))
      }
      Start-Sleep -Milliseconds 100
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0205, [IntPtr](($y1 -shl 16) -bor $x1))
    } elseif ($vk -match '^x(\d+)$') {
      # a restart the step before started; when that step's end already followed it, the
      # game stays and this only waits (the @ part)
      $until = (Get-Date).AddSeconds(5)
      while (-not $p.HasExited -and (Get-Date) -lt $until) { Start-Sleep -Milliseconds 300; $p.Refresh() }
      if ($p.HasExited -and -not (Follow-Restart ([int]$Matches[1]))) { return }
    } elseif ($vk -match '^~([01])$') {
      # ~0 / ~1: WM_ACTIVATEAPP FALSE / TRUE posted to the game - the game sent behind another window and back; FALSE
      # reaches it only with -Env LOCOFIX_TEST_FOCUS=1 (src/LocoFix/test.cpp), and then a k / p press while it is
      # inactive brings it back as a click into the window does (594)
      [void][W]::PostMessage($game, 0x001C, [IntPtr][int]$Matches[1], [IntPtr]::Zero)
    } elseif ($vk -match '^([kpm])(\d+):(\d+)(?::(\d+))?$') {
      # mouse at a point of the game area: m - move only, k - left button, p - right button.
      # WM_APP+1 with the mouse message in wParam - LocoFix test mode turns it into an
      # ordinary message and ignores the real mouse (src/LocoFix/test.cpp)
      $mx = [int][Math]::Round([int]$Matches[2] * $ms + $mox)
      $my = [int][Math]::Round([int]$Matches[3] * $ms + $moy)
      $l = [IntPtr](($my -shl 16) -bor $mx)
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, $l)
      if ($Matches[1] -ne 'm') {
        $down, $up = if ($Matches[1] -eq 'k') { 0x0201, 0x0202 } else { 0x0204, 0x0205 }
        Start-Sleep -Milliseconds 150
        [void][W]::PostMessage($game, 0x8001, [IntPtr]$down, $l)
        # the game sees a world click (select, order) only when a frame runs while the
        # button is down; :<ms> holds it longer (e.g. p676:330:600)
        $hold = if ($Matches[4]) { [int]$Matches[4] } else { 100 }
        Start-Sleep -Milliseconds $hold
        [void][W]::PostMessage($game, 0x8001, [IntPtr]$up, $l)
      }
    } elseif ($vk -match '^s(\d+):(\d+):(-?\d+)$') {
      # the mouse wheel at a point: s<x>:<y>:<notches>, > 0 away from the user (up); the
      # turn rides in the high word of WM_APP+1's wParam (src/LocoFix/test.cpp)
      $mx = [int][Math]::Round([int]$Matches[1] * $ms + $mox)
      $my = [int][Math]::Round([int]$Matches[2] * $ms + $moy)
      $l = [IntPtr](($my -shl 16) -bor $mx)
      [void][W]::PostMessage($game, 0x8001, [IntPtr]0x0200, $l)
      Start-Sleep -Milliseconds 100
      $turn = ([int]$Matches[3] * 120) -band 0xffff
      [void][W]::PostMessage($game, 0x8001, [IntPtr](($turn -shl 16) -bor 0x020A), $l)
    } elseif ($vk -notmatch '^\d+$') {
      # a step no branch above reads (a point off the screen - a negative number -, a typing error): said, and the steps
      # go on - until 2026-12-16 it fell through to the key below and the cast stopped the whole job, every seed of a
      # tools\ground_fuzz.py run with it
      "Step ${n}: not a step this script reads: $vk - skipped"
      continue
    } else {
      [void][W]::PostMessage($game, 0x0100, [IntPtr][int]$vk, [IntPtr]1)
      if ([int]$vk -eq 13 -or [int]$vk -eq 32 -or [int]$vk -eq 27) { [void][W]::PostMessage($game, 0x0102, [IntPtr][int]$vk, [IntPtr]1) }
      Start-Sleep -Milliseconds 100
      [void][W]::PostMessage($game, 0x0101, [IntPtr][int]$vk, [IntPtr]0xC0000001)
    }
    if ($sec -match '^(\d+)\?(.+)$') {
      $seen = Wait-Log $Matches[2] ([int]$Matches[1]); "Step ${n}: log matched = $seen"; Start-Sleep -Seconds 2
    } else {
      Start-Sleep -Seconds ([int]$sec)
    }
    $p.Refresh(); if ($p.HasExited -and -not (Follow-Restart 15)) { "Game exited after step $n"; return }
    if ($Shot -and -not $LastShotOnly) { Save-Shot $game ($Shot -replace '\.png$', "_$n.png") }
  }
}
$wins = New-Object System.Collections.ArrayList
$cb = [W+EnumProc]{ param($h, $x) $id = 0; [void][W]::GetWindowThreadProcessId($h, [ref]$id); if ($id -eq $p.Id -and [W]::IsWindowVisible($h)) { [void]$wins.Add($h) }; $true }
[void][W]::EnumWindows($cb, [IntPtr]::Zero)
foreach ($h in $wins) {
  $r = New-Object W+RECT; $c = New-Object W+RECT
  [void][W]::GetWindowRect($h, [ref]$r); [void][W]::GetClientRect($h, [ref]$c)
  $t = New-Object Text.StringBuilder 256; [void][W]::GetWindowText($h, $t, 256)
  $k = New-Object Text.StringBuilder 256; [void][W]::GetClassName($h, $k, 256)
  $style = [W]::GetWindowLong($h, -16)
  $caption = ($style -band 0x00C00000) -ne 0
  $menu = [W]::GetMenu($h) -ne [IntPtr]::Zero
  "Window '$t' class=$k rect=($($r.L),$($r.T))-($($r.R),$($r.B)) client=$($c.R)x$($c.B) style=0x{0:X8} frame/caption=$caption menu=$menu" -f $style
  if ($Shot -and $c.R -gt 0 -and $quiet) { Save-Shot $h $Shot }
  elseif ($Shot -and $c.R -gt 0) {
    [void][W]::SetForegroundWindow($h); Start-Sleep -Milliseconds 1500
    $bmp = New-Object Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
    $g = [Drawing.Graphics]::FromImage($bmp)
    if ($Screen) { $g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size) } else { $hdc = $g.GetHdc(); [void][W]::PrintWindow($h, $hdc, 2); $g.ReleaseHdc($hdc) }
    $bmp.Save($Shot); $g.Dispose(); $bmp.Dispose()
    "Screenshot: $Shot"
  }
}
$p.Refresh(); $run = ((Get-Date) - $p.StartTime).TotalSeconds
"CPU time: {0:N1} s of {1:N1} s running ({2:N0}% of one core)" -f $p.TotalProcessorTime.TotalSeconds, $run, (100 * $p.TotalProcessorTime.TotalSeconds / $run)
foreach ($h in $wins) { [void][W]::PostMessage($h, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) }
$deadline = (Get-Date).AddSeconds($CloseWait)
do { Start-Sleep -Milliseconds 250; $p.Refresh() } while (-not $p.HasExited -and (Get-Date) -lt $deadline)
if (-not $p.HasExited -and $HangProbe) { "Did not close in $CloseWait s - looking where it runs"; & $(if ([IO.Path]::IsPathRooted($HangProbe)) { $HangProbe } else { Join-Path $PSScriptRoot $HangProbe }) -Id $p.Id -Out $(if ($Shot) { Split-Path $Shot } else { $PWD.Path }) *>&1 | Out-String -Width 400 }
if (-not $p.HasExited) { "Did not close by itself - killing it"; Stop-Process -Id $p.Id -Force } else { "Closed normally" }
} finally {
  foreach ($n in $envBefore.Keys) { [Environment]::SetEnvironmentVariable($n, $envBefore[$n], "Process") }
}
