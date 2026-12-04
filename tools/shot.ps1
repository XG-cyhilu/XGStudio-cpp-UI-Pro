# 启动画廊/示例，切到指定页，截窗口图。
# 用法: powershell -File tools\shot.ps1 -Exe XGUIGallery.exe -Out docs\screenshots\x.png -Key F2
param(
    [string]$Exe = "XGUIGallery.exe",
    [string]$Out = "docs\screenshots\shot.png",
    [string]$Key = "F2",
    [int]$Width = 1100,
    [int]$Height = 800
)

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class ShotW {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x,int y,int cx,int cy,uint flags);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L,T,R,B; }
}
'@

$root = Split-Path -Parent $PSScriptRoot
$exeDir = Join-Path $root ".build"
# 必须把工作目录设到 exe 旁边：图标字体是相对路径 "icons.ttf" 加载的
$p = Start-Process (Join-Path $exeDir $Exe) -WorkingDirectory $exeDir -PassThru
Start-Sleep -Milliseconds 2000
$p.Refresh()
$h = $p.MainWindowHandle
if ($h -eq 0) { $p.Kill(); throw "窗口没起来" }

# 置顶，避免被其它窗口盖住导致 CopyFromScreen 抓到别人的内容
[ShotW]::ShowWindow($h, 5) | Out-Null
[ShotW]::SetWindowPos($h, [IntPtr]-1, 40, 20, $Width, $Height, 0x0040) | Out-Null
Start-Sleep -Milliseconds 600

if ($Key -ne "none") {
    $vk = @{ "F1" = 0x70; "F2" = 0x71; "F3" = 0x72; "F4" = 0x73; "F5" = 0x74; "F6" = 0x75; "F7" = 0x76 }[$Key]
    [ShotW]::PostMessage($h, 0x0100, [IntPtr]$vk, [IntPtr]0) | Out-Null
    [ShotW]::PostMessage($h, 0x0101, [IntPtr]$vk, [IntPtr]0) | Out-Null
    Start-Sleep -Milliseconds 900
}

$r = New-Object ShotW+RECT
[ShotW]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L; $ht = $r.B - $r.T
$bmp = New-Object System.Drawing.Bitmap $w, $ht
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($r.L, $r.T, 0, 0, (New-Object System.Drawing.Size $w, $ht))
$full = Join-Path $root $Out
$bmp.Save($full, [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $bmp.Dispose()
Start-Sleep -Milliseconds 200
$p.Kill()
"saved $full ($w x $ht)"
