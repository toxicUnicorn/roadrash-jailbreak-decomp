# winshot.ps1 — saves a screenshot of the window of process $ProcId, copied from the screen (CopyFromScreen,
# DPI-aware); e.g. a DuckStation window, to compare it with the port
# winshot.ps1 — зберігає знімок вікна процесу $ProcId, скопійований з екрана (CopyFromScreen з урахуванням DPI);
# наприклад, вікна DuckStation, щоб порівняти його з портом
param([int]$ProcId, [string]$Out = "ds.png")
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices; using System.Collections.Generic;
public class RrjWin {
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr p);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
  public struct POINT { public int X,Y; }
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  public struct RECT { public int L,T,R,B; }
  public static IntPtr Find(uint pid) { IntPtr found = IntPtr.Zero;
    EnumWindows((h,p) => { uint q; GetWindowThreadProcessId(h, out q); if (q == pid && IsWindowVisible(h)) { found = h; return false; } return true; }, IntPtr.Zero);
    return found; }
}
"@
[RrjWin]::SetProcessDPIAware() | Out-Null
$h = [RrjWin]::Find([uint32]$ProcId)
if ($h -eq [IntPtr]::Zero) { "no window"; exit }
$r = New-Object RrjWin+RECT; [RrjWin]::GetClientRect($h, [ref]$r) | Out-Null
[RrjWin]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 0x43) | Out-Null
Start-Sleep -Milliseconds 300
$pt = New-Object RrjWin+POINT; [RrjWin]::ClientToScreen($h, [ref]$pt) | Out-Null
$bmp = New-Object System.Drawing.Bitmap $r.R, $r.B
$g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($pt.X, $pt.Y, 0, 0, $bmp.Size)
[RrjWin]::SetWindowPos($h, [IntPtr](-2), 0, 0, 0, 0, 0x43) | Out-Null
$bmp.Save($Out); "shot $Out ($($r.R)x$($r.B))"
