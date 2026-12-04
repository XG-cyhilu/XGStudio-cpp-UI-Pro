# 点一下 Slider 轨道，立刻拍一张、缓一拍再拍一张，用来确认拇指是"滑过去"而不是瞬移。
param(
    [int]$Cx = 600, [int]$Cy = 452,
    [int]$ScanY = 483,
    [int]$Width = 1100, [int]$Height = 800
)

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class SP {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x,int y,int cx,int cy,uint f);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L,T,R,B; }
}
"@

$root = Split-Path -Parent $PSScriptRoot
$exeDir = Join-Path $root ".build"
$p = Start-Process (Join-Path $exeDir "XGUIGallery.exe") -WorkingDirectory $exeDir -PassThru
Start-Sleep -Milliseconds 2200
$p.Refresh(); $h = $p.MainWindowHandle
if ($h -eq 0) { $p.Kill(); throw "窗口没起来" }
[SP]::ShowWindow($h, 5) | Out-Null
[SP]::SetWindowPos($h, [IntPtr]-1, 40, 20, $Width, $Height, 0x0040) | Out-Null
Start-Sleep -Milliseconds 600

[SP]::PostMessage($h, 0x0100, [IntPtr]0x71, [IntPtr]0) | Out-Null
[SP]::PostMessage($h, 0x0101, [IntPtr]0x71, [IntPtr]0) | Out-Null
Start-Sleep -Milliseconds 700

$wr = New-Object SP+RECT; [SP]::GetWindowRect($h, [ref]$wr) | Out-Null
$w = $wr.R - $wr.L; $ht = $wr.B - $wr.T
$bmp = New-Object System.Drawing.Bitmap $w, $ht
$g = [System.Drawing.Graphics]::FromImage($bmp)

function Grab($name) {
    $g.CopyFromScreen($wr.L, $wr.T, 0, 0, (New-Object System.Drawing.Size $w, $ht))
    $path = Join-Path $root $name
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    return $path
}

function ThumbX($path) {
    $im = [System.Drawing.Image]::FromFile($path)
    $b = New-Object System.Drawing.Bitmap $im
    $best = -1; $run = 0; $sum = 0; $count = 0
    for ($x = 240; $x -lt 700; $x++) {
        $c = $b.GetPixel($x, $GLOBAL:ScanY)
        if ($c.R -gt 238 -and $c.G -gt 238 -and $c.B -gt 238) { $sum += $x; $count++ }
    }
    $b.Dispose(); $im.Dispose()
    if ($count -gt 0) { return [int]($sum / $count) } else { return -1 }
}

$lp = [IntPtr](($Cy -shl 16) -bor ($Cx -band 0xFFFF))
[SP]::PostMessage($h, 0x0201, [IntPtr]1, $lp) | Out-Null
[SP]::PostMessage($h, 0x0202, [IntPtr]0, $lp) | Out-Null

$f1 = Grab "docs\screenshots\_s1.png"
$f2 = Grab "docs\screenshots\_s2.png"
Start-Sleep -Milliseconds 500
$f3 = Grab "docs\screenshots\_s3.png"
$g.Dispose(); $bmp.Dispose(); $p.Kill()

"thumb x: s1=$(ThumbX $f1)  s2=$(ThumbX $f2)  s3=$(ThumbX $f3)"
