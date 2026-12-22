# Bir exe'yi acar, YALNIZ kendi penceresinin goruntusunu alir (PrintWindow; ustte baska pencere olsa da):
#   pencere-goruntu.ps1 <exe> <png> [bekleme ms]
param([string]$Exe, [string]$Png, [int]$Bekle = 2500)
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class PG { [StructLayout(LayoutKind.Sequential)] public struct R { public int L,T,Rt,B; }
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
 [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
 [DllImport("user32.dll")] public static extern bool SetProcessDPIAware(); }
'@
[PG]::SetProcessDPIAware() | Out-Null
$p = Start-Process $Exe -WorkingDirectory (Split-Path $Exe) -PassThru
Start-Sleep -Milliseconds $Bekle; $p.Refresh()
if ($p.HasExited) { "KAPANDI cikis=$($p.ExitCode)"; return }
$r = New-Object PG+R; [PG]::GetWindowRect($p.MainWindowHandle, [ref]$r) | Out-Null
$bmp = New-Object Drawing.Bitmap ($r.Rt - $r.L), ($r.B - $r.T)
$g = [Drawing.Graphics]::FromImage($bmp); $hdc = $g.GetHdc()
$ok = [PG]::PrintWindow($p.MainWindowHandle, $hdc, 2)   # PW_RENDERFULLCONTENT
$g.ReleaseHdc($hdc); $bmp.Save($Png)
"calisiyor baslik=$($p.MainWindowTitle) boyut=$($bmp.Width)x$($bmp.Height) printwindow=$ok pid=$($p.Id)"
