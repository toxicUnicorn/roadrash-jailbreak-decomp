# shot.ps1 — starts rrj.exe and after $Sec seconds saves a screenshot of its window to $Out. The window is copied
# from the screen (CopyFromScreen), because PrintWindow hangs when the game does not process messages
# shot.ps1 — запускає rrj.exe й через $Sec секунд зберігає знімок його вікна в $Out. Вікно копіюємо з екрана
# (CopyFromScreen), бо PrintWindow зависає, коли гра не обробляє повідомлень
param([int]$Sec = 8, [string]$Out = "shot.png", [int[]]$Times = @())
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
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$p = Start-Process -FilePath "$root\port\build-win32\rrj.exe" -WorkingDirectory $root -PassThru -RedirectStandardError "$root\port\build_scan\run_err.log" -RedirectStandardOutput "$root\port\build_scan\run_out.log"
if ($Times.Count -eq 0) { $Times = @($Sec) }
$t0 = 0; $i = 0
foreach ($t in $Times) {
  Start-Sleep -Seconds ($t - $t0); $t0 = $t
  $h = [RrjWin]::Find([uint32]$p.Id)
  if ($h -eq [IntPtr]::Zero) { "no window (alive: $(-not $p.HasExited))"; continue }
  $r = New-Object RrjWin+RECT; [RrjWin]::GetClientRect($h, [ref]$r) | Out-Null
  [RrjWin]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 0x43) | Out-Null  # topmost, no resize / поверх усіх, без зміни розміру
  Start-Sleep -Milliseconds 300
  $pt = New-Object RrjWin+POINT; [RrjWin]::ClientToScreen($h, [ref]$pt) | Out-Null
  $bmp = New-Object System.Drawing.Bitmap $r.R, $r.B
  $g = [System.Drawing.Graphics]::FromImage($bmp); $g.CopyFromScreen($pt.X, $pt.Y, 0, 0, $bmp.Size)
  $o = if ($Times.Count -gt 1) { $Out -replace '\.png$', "_$i.png" } else { $Out }
  $bmp.Save($o); "shot $o ($($r.R)x$($r.B)) at $t s"; $i++
}
Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
