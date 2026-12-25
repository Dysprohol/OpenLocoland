# Where a running game spins (test_game.ps1 -HangProbe, before a game that did not close is killed): with Windows' own
# means only (kernel32, psapi, dbghelp). Into -Out: hang.txt - the threads' CPU times twice 2 s apart; for the three
# busiest threads 60 samples of EIP (the thread suspended for each), the frame-pointer chain and the words on the
# stack that point into code, every address as module+offset of the 32-bit modules; hang.dmp - a minidump with the
# threads' stacks. The game is left running (the caller kills it).
param([int]$Id, [string]$Out = ".")
$ErrorActionPreference = "Continue"
Add-Type @"
using System; using System.Runtime.InteropServices; using System.Text; using System.Collections.Generic;
public class HangProbe {
  [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenProcess(int a, bool i, int id);
  [DllImport("kernel32.dll", SetLastError = true)] static extern IntPtr OpenThread(int a, bool i, int id);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
  [DllImport("kernel32.dll")] static extern int SuspendThread(IntPtr h);
  [DllImport("kernel32.dll")] static extern int Wow64SuspendThread(IntPtr h);
  [DllImport("kernel32.dll")] static extern int ResumeThread(IntPtr h);
  [DllImport("kernel32.dll")] static extern bool GetThreadContext(IntPtr h, IntPtr c);
  [DllImport("kernel32.dll")] static extern bool Wow64GetThreadContext(IntPtr h, IntPtr c);
  [DllImport("kernel32.dll")] static extern bool ReadProcessMemory(IntPtr h, IntPtr a, byte[] b, int n, out int r);
  [DllImport("psapi.dll")] static extern bool EnumProcessModulesEx(IntPtr h, IntPtr[] m, int cb, out int need, int filter);
  [DllImport("psapi.dll")] static extern int GetModuleBaseName(IntPtr h, IntPtr m, StringBuilder s, int n);
  [DllImport("psapi.dll")] static extern bool GetModuleInformation(IntPtr h, IntPtr m, out MODINFO i, int cb);
  [DllImport("dbghelp.dll", SetLastError = true)] static extern bool MiniDumpWriteDump(IntPtr h, int id, Microsoft.Win32.SafeHandles.SafeFileHandle f, int type, IntPtr e, IntPtr u, IntPtr c);
  [StructLayout(LayoutKind.Sequential)] public struct MODINFO { public IntPtr Base; public int Size; public IntPtr Entry; }
  public class Mod { public string Name; public long Base, Size; }
  public static List<Mod> Mods = new List<Mod>();
  static IntPtr P;
  public static string Open(int id) {
    P = OpenProcess(0x0400 | 0x0010 | 0x0800 | 0x0040, false, id);   // query, read, suspend/resume, dup
    if (P == IntPtr.Zero) return "OpenProcess failed " + Marshal.GetLastWin32Error();
    IntPtr[] m = new IntPtr[1024]; int need;
    if (EnumProcessModulesEx(P, m, m.Length * IntPtr.Size, out need, 1))   // LIST_MODULES_32BIT
      for (int i = 0; i < need / IntPtr.Size && i < m.Length; i++) {
        StringBuilder s = new StringBuilder(260); GetModuleBaseName(P, m[i], s, 260); MODINFO mi;
        GetModuleInformation(P, m[i], out mi, Marshal.SizeOf(typeof(MODINFO)));
        Mods.Add(new Mod { Name = s.ToString(), Base = mi.Base.ToInt64(), Size = mi.Size });
      }
    return "process open, " + Mods.Count + " 32-bit modules";
  }
  public static string Where(long a) {
    foreach (Mod m in Mods) if (a >= m.Base && a < m.Base + m.Size) return string.Format("{0}+{1:X}", m.Name, a - m.Base);
    return string.Format("{0:X8}", a);
  }
  public static bool InCode(long a) { foreach (Mod m in Mods) if (a > m.Base + 0x1000 && a < m.Base + m.Size) return true; return false; }
  public static uint Rd(long a) { byte[] b = new byte[4]; int r; return ReadProcessMemory(P, new IntPtr(a), b, 4, out r) && r == 4 ? BitConverter.ToUInt32(b, 0) : 0; }
  // x86 CONTEXT / WOW64_CONTEXT: Ebp at 180, Eip 184, Esp 196 (716 bytes, CONTROL | INTEGER)
  public static uint[] Context(int tid) {
    IntPtr t = OpenThread(0x0002 | 0x0008 | 0x0040, false, tid);   // suspend/resume, get context, query
    if (t == IntPtr.Zero) return null;
    IntPtr c = Marshal.AllocHGlobal(1024);
    try {
      for (int i = 0; i < 1024; i += 4) Marshal.WriteInt32(c, i, 0);
      Marshal.WriteInt32(c, 0, 0x10003);
      bool wow = IntPtr.Size == 8;
      if ((wow ? Wow64SuspendThread(t) : SuspendThread(t)) < 0) return null;
      bool ok = wow ? Wow64GetThreadContext(t, c) : GetThreadContext(t, c);
      ResumeThread(t);
      if (!ok) return null;
      return new uint[] { (uint)Marshal.ReadInt32(c, 184), (uint)Marshal.ReadInt32(c, 180), (uint)Marshal.ReadInt32(c, 196) };
    } finally { Marshal.FreeHGlobal(c); CloseHandle(t); }
  }
  public static string Dump(int id, string file) {
    using (var f = System.IO.File.Create(file))
      return MiniDumpWriteDump(P, id, f.SafeFileHandle, 0x1000 | 0x4 | 0x100, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero)
        ? "minidump written" : "minidump failed " + Marshal.GetLastWin32Error();   // thread info, handle data, process thread data
  }
}
"@
$file = Join-Path $Out "hang.txt"
& {
  "hang probe of process $Id at $(Get-Date -Format 'HH:mm:ss.fff'); PowerShell $(if ([IntPtr]::Size -eq 8) { '64' } else { '32' })-bit"
  [HangProbe]::Open($Id)
  $p = Get-Process -Id $Id -ErrorAction SilentlyContinue
  if (-not $p) { "the process is gone"; return }
  $t1 = @{}; foreach ($t in $p.Threads) { try { $t1[$t.Id] = $t.TotalProcessorTime.TotalMilliseconds } catch { } }
  Start-Sleep -Seconds 2
  $p = Get-Process -Id $Id; $rows = @()
  foreach ($t in $p.Threads) {
    try { $now = $t.TotalProcessorTime.TotalMilliseconds } catch { continue }
    $rows += [pscustomobject]@{ Id = $t.Id; Cpu = $now; Delta = $now - $(if ($t1.ContainsKey($t.Id)) { $t1[$t.Id] } else { 0 }); State = "$($t.ThreadState)/$(try { $t.WaitReason } catch { '' })"; Start = [HangProbe]::Where($t.StartAddress.ToInt64()) }
  }
  "threads: $($rows.Count); CPU ms in the 2 s, total, state, start:"
  $rows | Sort-Object Delta -Descending | ForEach-Object { "  {0,6} {1,7:N0} {2,9:N0}  {3,-24} {4}" -f $_.Id, $_.Delta, $_.Cpu, $_.State, $_.Start }
  foreach ($r in ($rows | Sort-Object Delta -Descending | Select-Object -First 3)) {
    "thread $($r.Id) ($([int]$r.Delta) ms of CPU in 2 s): EIP in 60 samples 20 ms apart"
    $eips = @{}; $last = $null
    for ($i = 0; $i -lt 60; $i++) { $c = [HangProbe]::Context($r.Id); if ($c) { $w = [HangProbe]::Where($c[0]); $eips[$w] = 1 + $(if ($eips.ContainsKey($w)) { $eips[$w] } else { 0 }); $last = $c }; Start-Sleep -Milliseconds 20 }
    if (-not $last) { "  no context"; continue }
    $eips.GetEnumerator() | Sort-Object Value -Descending | Select-Object -First 15 | ForEach-Object { "  {0,3} x {1}" -f $_.Value, $_.Key }
    "  last: EIP $([HangProbe]::Where($last[0])) EBP {0:X8} ESP {1:X8}; the frame chain:" -f $last[1], $last[2]
    $ebp = [long]$last[1]
    for ($k = 0; $k -lt 40 -and $ebp -ge [long]$last[2] -and $ebp -lt [long]$last[2] + 0x100000; $k++) {
      $ret = [HangProbe]::Rd($ebp + 4); "    {0,2} {1}" -f $k, [HangProbe]::Where($ret)
      $next = [long][HangProbe]::Rd($ebp); if ($next -le $ebp) { break }; $ebp = $next
    }
    "  words on the stack into code (ESP up, 4096 words):"
    for ($k = 0; $k -lt 4096; $k++) { $v = [long][HangProbe]::Rd([long]$last[2] + 4 * $k); if ([HangProbe]::InCode($v)) { "    +{0:X4} {1}" -f (4 * $k), [HangProbe]::Where($v) } }
  }
  "modules:"; [HangProbe]::Mods | ForEach-Object { "  {0:X8} {1,8:X} {2}" -f $_.Base, $_.Size, $_.Name }
  [HangProbe]::Dump($Id, (Join-Path $Out "hang.dmp"))
} *>&1 | Out-String -Width 300 | Set-Content $file -Encoding utf8
"hang probe: $file"
