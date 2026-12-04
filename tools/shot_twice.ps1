param(
  [int]$ClickX = -1, [int]$ClickY = -1,
  [int]$Click2X = -1, [int]$Click2Y = -1,
  [string]$Key = "",
  [string]$Out = "shot.png",
  [int]$Delay = 260
)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms

Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class W {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint dx, uint dy, uint d, IntPtr e);
  [DllImport("user32.dll")] public static extern void keybd_event(byte k, byte s, uint f, IntPtr e);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
"@

$p = Get-Process XGUIGallery -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $p) { Write-Host "no process"; exit 1 }
$h = $p.MainWindowHandle
[W]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 220

$r = New-Object W+RECT
[W]::GetWindowRect($h, [ref]$r) | Out-Null
$ox = $r.L + 8
$oy = $r.T + 31

if ($Key) {
  # F1..F12 → VK_F1..VK_F12 (0x70..0x7B)
  $n = [int]($Key -replace '[^0-9]', '')
  $vk = 0x6F + $n
  [W]::keybd_event([byte]$vk, 0, 0, [IntPtr]::Zero)
  [W]::keybd_event([byte]$vk, 0, 2, [IntPtr]::Zero)
  Start-Sleep -Milliseconds 300
}

function Click($x, $y) {
  [W]::SetCursorPos($ox + $x, $oy + $y) | Out-Null
  Start-Sleep -Milliseconds 80
  [W]::mouse_event(0x0002, 0, 0, 0, [IntPtr]::Zero)
  Start-Sleep -Milliseconds 40
  [W]::mouse_event(0x0004, 0, 0, 0, [IntPtr]::Zero)
  Start-Sleep -Milliseconds $Delay
}

if ($ClickX -ge 0) { Click $ClickX $ClickY }
if ($Click2X -ge 0) { Click $Click2X $Click2Y }

$bmp = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size)
$path = Join-Path (Get-Location) $Out
$bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $bmp.Dispose()
Write-Host "saved $path"
