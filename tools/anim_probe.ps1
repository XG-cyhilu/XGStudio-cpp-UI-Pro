# 悬停后按帧读像素，验证颜色过渡是否真的在跑（静态截图看不出中间态）。
param(
    [string]$Key = "F2",
    [int]$Cx = 391,          # 客户区坐标（要悬停的位置）
    [int]$Cy = 179,
    [int]$Frames = 12,
    [int]$GapMs = 12,
    [int]$ClickX = -1,
    [int]$ClickY = -1,
    [int]$ProbeX = -1,       # 读哪个像素（客户区）；默认就是悬停点
    [int]$ProbeY = -1,
    [int]$Width = 1100,
    [int]$Height = 800
)

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class AnimT {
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

[AnimT]::ShowWindow($h, 5) | Out-Null
[AnimT]::SetWindowPos($h, [IntPtr]-1, 40, 20, $Width, $Height, 0x0040) | Out-Null
Start-Sleep -Milliseconds 700

if ($Key -ne "none") {
    $vk = @{ "F1" = 0x70; "F2" = 0x71; "F3" = 0x72; "F4" = 0x73; "F5" = 0x74; "F6" = 0x75; "F7" = 0x76 }[$Key]
    [AnimT]::PostMessage($h, 0x0100, [IntPtr]$vk, [IntPtr]0) | Out-Null
    [AnimT]::PostMessage($h, 0x0101, [IntPtr]$vk, [IntPtr]0) | Out-Null
    Start-Sleep -Milliseconds 600
}

$r = New-Object AnimT+RECT
[AnimT]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L; $ht = $r.B - $r.T

if ($ClickX -ge 0) {
    $lp = [IntPtr](($ClickY -shl 16) -bor ($ClickX -band 0xFFFF))
    [AnimT]::PostMessage($h, 0x0200, [IntPtr]0, $lp) | Out-Null
    Start-Sleep -Milliseconds 120
    [AnimT]::PostMessage($h, 0x0201, [IntPtr]1, $lp) | Out-Null
    [AnimT]::PostMessage($h, 0x0202, [IntPtr]0, $lp) | Out-Null
} else {
    # 先把鼠标放到别处，保证初始是"没悬停"
    $lp0 = [IntPtr]((10 -shl 16) -bor 10)
    [AnimT]::PostMessage($h, 0x0200, [IntPtr]0, $lp0) | Out-Null
    Start-Sleep -Milliseconds 300

    $lp = [IntPtr](($Cy -shl 16) -bor ($Cx -band 0xFFFF))
    [AnimT]::PostMessage($h, 0x0200, [IntPtr]0, $lp) | Out-Null
}

if ($ProbeX -lt 0) { $ProbeX = $Cx }
if ($ProbeY -lt 0) { $ProbeY = $Cy }

$bmp = New-Object System.Drawing.Bitmap $w, $ht
$g = [System.Drawing.Graphics]::FromImage($bmp)
for ($i = 0; $i -lt $Frames; $i++) {
    $g.CopyFromScreen($r.L, $r.T, 0, 0, (New-Object System.Drawing.Size $w, $ht))
    $c = $bmp.GetPixel($ProbeX + 8, $ProbeY + 31)
    "f$i  {0},{1},{2}" -f $c.R, $c.G, $c.B
    Start-Sleep -Milliseconds $GapMs
}
$g.Dispose(); $bmp.Dispose()
$p.Kill()
