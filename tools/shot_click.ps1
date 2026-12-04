# 启动画廊 -> 按键切页 -> 可选点击一下 -> 截图。
# 浮层这类要交互才出来的东西用这个，比 shot.ps1 多一个 -ClickX/-ClickY。
param(
    [string]$Out = "docs\screenshots\shot.png",
    [string]$Key = "F5",
    [int]$ClickX = -1,
    [int]$ClickY = -1,
    [int]$MoveX = -1,
    [int]$MoveY = -1,
    [int]$Width = 1100,
    [int]$Height = 800
)

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class ShotC {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x,int y,int cx,int cy,uint flags);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L,T,R,B; }
}
"@

$root = Split-Path -Parent $PSScriptRoot
$exeDir = Join-Path $root ".build"
$p = Start-Process (Join-Path $exeDir "XGUIGallery.exe") -WorkingDirectory $exeDir -PassThru
Start-Sleep -Milliseconds 2000
$p.Refresh()
$h = $p.MainWindowHandle
if ($h -eq 0) { $p.Kill(); throw "窗口没起来" }

[ShotC]::ShowWindow($h, 5) | Out-Null
[ShotC]::SetWindowPos($h, [IntPtr]-1, 40, 20, $Width, $Height, 0x0040) | Out-Null
Start-Sleep -Milliseconds 700

$vk = @{ "F1" = 0x70; "F2" = 0x71; "F3" = 0x72; "F4" = 0x73; "F5" = 0x74; "F6" = 0x75; "F7" = 0x76 }[$Key]
[ShotC]::PostMessage($h, 0x0100, [IntPtr]$vk, [IntPtr]0) | Out-Null
[ShotC]::PostMessage($h, 0x0101, [IntPtr]$vk, [IntPtr]0) | Out-Null
Start-Sleep -Milliseconds 600

if ($MoveX -ge 0) {
    $lp = [IntPtr](($MoveY -shl 16) -bor ($MoveX -band 0xFFFF))
    [ShotC]::PostMessage($h, 0x0200, [IntPtr]0, $lp) | Out-Null
    Start-Sleep -Milliseconds 1400   # 等悬停提示的 700ms 门槛
}

if ($ClickX -ge 0) {
    $lp = [IntPtr](($ClickY -shl 16) -bor ($ClickX -band 0xFFFF))
    [ShotC]::PostMessage($h, 0x0200, [IntPtr]0, $lp) | Out-Null
    [ShotC]::PostMessage($h, 0x0201, [IntPtr]1, $lp) | Out-Null
    [ShotC]::PostMessage($h, 0x0202, [IntPtr]0, $lp) | Out-Null
    Start-Sleep -Milliseconds 700
}

$r = New-Object ShotC+RECT
[ShotC]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L; $ht = $r.B - $r.T
$bmp = New-Object System.Drawing.Bitmap $w, $ht
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($r.L, $r.T, 0, 0, (New-Object System.Drawing.Size $w, $ht))
$full = Join-Path $root $Out
$bmp.Save($full, [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $bmp.Dispose()
$p.Kill()
"saved $full ($w x $ht)"
