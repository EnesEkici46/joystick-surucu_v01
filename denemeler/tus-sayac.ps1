# Tus sayaci: joystick'i 1 ms'de bir okur, her tusun basis sayisini ve basili kalma surelerini yazar.
param([int]$Saniye = 30)
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class TS {
  [StructLayout(LayoutKind.Sequential)] public struct JI { public uint size, flags, x, y, z, r, u, v, buttons, num, pov, r1, r2; }
  [DllImport("winmm.dll")] public static extern uint joyGetPosEx(uint id, ref JI i);
  [DllImport("winmm.dll")] public static extern uint timeBeginPeriod(uint p);
  public static uint Read() { JI j = new JI(); j.size = (uint)Marshal.SizeOf(typeof(JI)); j.flags = 0xFF; return joyGetPosEx(0, ref j) == 0 ? j.buttons : 0xFFFFFFFF; }
}
'@
[TS]::timeBeginPeriod(1) | Out-Null
"$Saniye saniye boyunca UCGENE (tus 1) 10 kez, normal hizinla bas. Baska tuslara da basabilirsin."
$sw = [Diagnostics.Stopwatch]::StartNew(); $prev = 0; $down = @{}; $count = @{}; $dur = @{}; $reads = 0
while ($sw.Elapsed.TotalSeconds -lt $Saniye) {
    $b = [TS]::Read(); $reads++
    if ($b -ne 0xFFFFFFFF) {
        for ($i = 0; $i -lt 12; $i++) {
            $m = 1 -shl $i; $now = ($b -band $m) -ne 0; $was = ($prev -band $m) -ne 0
            if ($now -and -not $was) { $down[$i] = $sw.Elapsed.TotalMilliseconds; $count[$i] = 1 + [int]$count[$i]; Write-Host -NoNewline " [$($i+1)]" }
            if (-not $now -and $was) { if (-not $dur[$i]) { $dur[$i] = @() }; $dur[$i] += [math]::Round($sw.Elapsed.TotalMilliseconds - $down[$i]) }
        }
        $prev = $b
    }
    [Threading.Thread]::Sleep(1)
}
""; "Okuma: $reads kez ($([math]::Round($reads / $Saniye)) Hz)"
foreach ($k in ($count.Keys | Sort-Object)) { "Tus $($k+1): $($count[$k]) basis, sureler ms: $(@($dur[$k]) -join ' ')" }
