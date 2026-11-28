# 截取正在运行的 BackroomsLab 窗口（含标题栏），用于证明标题栏显示 FPS 与相机坐标
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class Win32Cap {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr hWnd, System.Text.StringBuilder text, int count);
}
"@

$exe = 'D:\BackroomsLab\bin\Debug\BackroomsLab.exe'
$p = Start-Process -FilePath $exe -WorkingDirectory 'D:\BackroomsLab' -PassThru
Start-Sleep -Seconds 3
$p.Refresh()

$h = $p.MainWindowHandle
if ($h -eq [IntPtr]::Zero) { Write-Output "no window handle"; $p.Kill(); exit 1 }

[Win32Cap]::ShowWindow($h, 9) | Out-Null      # SW_RESTORE
[Win32Cap]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 1200

$sb = New-Object System.Text.StringBuilder 512
[Win32Cap]::GetWindowText($h, $sb, 512) | Out-Null
Write-Output ("TITLE: " + $sb.ToString())

$r = New-Object Win32Cap+RECT
[Win32Cap]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.Right - $r.Left
$ht = $r.Bottom - $r.Top
Write-Output "RECT: $($r.Left),$($r.Top) ${w}x${ht}"

$bmp = New-Object System.Drawing.Bitmap($w, $ht)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($r.Left, $r.Top, 0, 0, $bmp.Size)
$out = 'D:\BackroomsLab\screenshots\window_interactive.png'
$bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $bmp.Dispose()
Write-Output "SAVED: $out"

Start-Sleep -Milliseconds 300
$p.Kill()
$p.WaitForExit(5000)
Write-Output "killed"
