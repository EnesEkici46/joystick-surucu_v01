# XInput test: oyunlarin gordugu Xbox kolunu okur, degisince yazar (120 sn).
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class XT {
  [StructLayout(LayoutKind.Sequential)] public struct GP { public ushort Buttons; public byte LT, RT; public short LX, LY, RX, RY; }
  [StructLayout(LayoutKind.Sequential)] public struct ST { public uint Packet; public GP G; }
  [DllImport("xinput1_4.dll")] public static extern uint XInputGetState(uint i, out ST s);
}
'@
$names = @{ 0x1='Yukari'; 0x2='Asagi'; 0x4='Sol'; 0x8='Sag'; 0x10='Baslat'; 0x20='Geri'; 0x40='LS'; 0x80='RS'; 0x100='LB'; 0x200='RB'; 0x400='XBOX'; 0x1000='A'; 0x2000='B'; 0x4000='X'; 0x8000='Y' }
'Joypad uygulamasinda "Sanal kolu baslat"a bas, sonra koldaki tuslara bas. (120 sn)'
$last = ''; $sw = [Diagnostics.Stopwatch]::StartNew()
while ($sw.Elapsed.TotalSeconds -lt 120) {
    $s = New-Object XT+ST; $r = [XT]::XInputGetState(0, [ref]$s)
    if ($r -ne 0) { $line = 'Xbox kolu YOK (sanal kol kapali)' }
    else {
        $b = @($names.Keys | Sort-Object | Where-Object { $s.G.Buttons -band $_ } | ForEach-Object { $names[$_] }) -join ' '
        if ($s.G.LT) { $b += ' LT' }; if ($s.G.RT) { $b += ' RT' }
        $line = "Xbox kolu VAR | tuslar: $(if ($b) { $b } else { '-' }) | LX $([math]::Round($s.G.LX/327.67)) LY $([math]::Round($s.G.LY/327.67)) RX $([math]::Round($s.G.RX/327.67)) RY $([math]::Round($s.G.RY/327.67))"
    }
    if ($line -ne $last) { $line; $last = $line }
    Start-Sleep -Milliseconds 15
}
