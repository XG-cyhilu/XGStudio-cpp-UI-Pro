# 真实光标悬停 + 按帧读像素。PostMessage 的 WM_MOUSEMOVE 不会点亮 hover，
# 必须用 SetCursorPos 真的把指针挪过去（测完挪回原位）。
param(
    [string]$Key = "F2",
    [int]$Cx = 277, [int]$Cy = 148,
    [int]$ProbeX = 285, [int]$ProbeY = 178,
    [int]$Spots = 14,
    [int]$Width = 1100, [int]$Height = 800
)

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class HP {
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x,int y,int cx,int cy,uint f);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L,T,R,B; }
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X,Y; }
}
"@

$root = Split-Path -Parent $PSScriptRoot
$exeDir = Join-Path $root ".build"
$p = Start-Process (Join-Path $exeDir "XGUIGallery.exe") -WorkingDirectory $exeDir -PassThru
Start-Sleep -Milliseconds 2200
$p.Refresh(); $h = $p.MainWindowHandle
if ($h -eq 0) { $p.Kill(); throw "窗口没起来" }
[HP]::ShowWindow($h, 5) | Out-Null
[HP]::SetWindowPos($h, [IntPtr]-1, 40, 20, $Width, $Height, 0x0040) | Out-Null
Start-Sleep -Milliseconds 600

if ($Key -ne "none") {
    $vk = @{ "F1" = 0x70; "F2" = 0x71; "F3" = 0x72; "F4" = 0x73; "F5" = 0x74; "F6" = 0x75; "F7" = 0x76 }[$Key]
    [HP]::PostMessage($h, 0x0100, [IntPtr]$vk, [IntPtr]0) | Out-Null
    [HP]::PostMessage($h, 0x0101, [IntPtr]$vk, [IntPtr]0) | Out-Null
    Start-Sleep -Milliseconds 700
}

$wr = New-Object HP+RECT; [HP]::GetWindowRect($h, [ref]$wr) | Out-Null
$old = New-Object HP+POINT; [HP]::GetCursorPos([ref]$old) | Out-Null

# 先把指针移出去，确保从"无悬停"起步
[HP]::SetCursorPos($wr.L - 60, $wr.T - 60) | Out-Null
Start-Sleep -Milliseconds 250

[HP]::SetCursorPos($wr.L + 8 + $Cx, $wr.T + 31 + $Cy) | Out-Null

$bmp = New-Object System.Drawing.Bitmap 1, 1
$g = [System.Drawing.Graphics]::FromImage($bmp)
for ($i = 0; $i -lt $Spots; $i++) {
    $g.CopyFromScreen($wr.L + $ProbeX, $wr.T + $ProbeY, 0, 0, (New-Object System.Drawing.Size 1, 1))
    $c = $bmp.GetPixel(0, 0)
    "t$i  {0},{1},{2}" -f $c.R, $c.G, $c.B
}
$g.Dispose(); $bmp.Dispose()
[HP]::SetCursorPos($old.X, $old.Y) | Out-Null
$p.Kill()
