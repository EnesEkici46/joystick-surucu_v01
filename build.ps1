# Surucuyu ve Joypad uygulamasini derler, surucu paketini (imzasiz katalog dahil) build\paket'e koyar.
# Kurulum, sertifika ya da imzalama YAPMAZ.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'C++ derleme araclari bulunamadi' }
$msvc = (Get-ChildItem "$vs\VC\Tools\MSVC" -Directory | Sort-Object { [version]$_.Name } | Select-Object -Last 1).FullName
$bin = "$msvc\bin\Hostx64\x64"
$sdk = "$root\.wdk\microsoft.windows.sdk.cpp\c\Include\10.0.28000.0"
$sdkLib = "$root\.wdk\microsoft.windows.sdk.cpp.x64\c"
$wdk = "$root\.wdk\microsoft.windows.wdk.x64\c"
$env:PATH = "$root\.wdk\microsoft.windows.sdk.cpp\c\bin\10.0.28000.0\x64;$env:PATH"  # rc.exe, mt.exe
$umdf = '2.15'
$out = "$root\build"
$paket = "$out\paket"
# Yalniz derleme ciktilari silinir; build\ icindeki joypad.ini ve profiller\ (kullanici ayarlari) KORUNUR.
foreach ($x in $paket, "$out\*.obj", "$out\*.exe", "$out\*.res", "$out\*.lib", "$out\*.exp", "$root\dist") {
    Remove-Item -Recurse -Force $x -ErrorAction SilentlyContinue
}
New-Item -ItemType Directory -Force $paket | Out-Null

function Run($exe, [string[]]$a, $what) {
    & $exe @a
    if ($LASTEXITCODE) { throw "$what hatasi" }
}

$common = '/nologo', '/W4', '/WX', '/wd4324', '/O2', '/GS', '/guard:cf', '/MT', '/DUNICODE', '/D_UNICODE', '/D_WIN64', '/D_AMD64_'
$env:LIB = "$msvc\lib\x64;$sdkLib\ucrt\x64;$sdkLib\um\x64;$wdk\Lib\wdf\umdf\x64\$umdf"

# Surucu
$env:INCLUDE = "$msvc\include;$sdk\ucrt;$sdk\um;$sdk\shared;$wdk\Include\wdf\umdf\$umdf"
Run "$bin\cl.exe" ($common + '/c', '/Gz', '/DUMDF_VERSION_MAJOR=2', "/DUMDF_VERSION_MINOR=$($umdf.Split('.')[1])", "/Fo$out\driver.obj", "$root\src\driver.c") 'surucu derleme'
Run "$bin\link.exe" ('/nologo', '/DLL', '/guard:cf', '/DYNAMICBASE', '/NXCOMPAT', '/MANIFEST:NO', '/INCLUDE:FxDriverEntryUm', '/EXPORT:FxDriverEntryUm', "/IMPLIB:$out\joypad.lib", "/OUT:$paket\joypad.dll", "$out\driver.obj", 'WdfDriverStubUm.lib', 'OneCoreUAP.lib', 'ntdll.lib') 'surucu baglama'
Copy-Item "$root\src\joypad.inf" $paket

# Gizleme filtresi (gercek kolu yalniz Joypad acabilir)
Run "$bin\cl.exe" ($common + '/c', '/Gz', '/DUMDF_VERSION_MAJOR=2', "/DUMDF_VERSION_MINOR=$($umdf.Split('.')[1])", "/Fo$out\filtre.obj", "$root\src\filtre.c") 'filtre derleme'
Run "$bin\link.exe" ('/nologo', '/DLL', '/guard:cf', '/DYNAMICBASE', '/NXCOMPAT', '/MANIFEST:NO', '/INCLUDE:FxDriverEntryUm', '/EXPORT:FxDriverEntryUm', "/IMPLIB:$out\joypadgizle.lib", "/OUT:$paket\joypadgizle.dll", "$out\filtre.obj", 'WdfDriverStubUm.lib', 'OneCoreUAP.lib', 'ntdll.lib') 'filtre baglama'
Copy-Item "$root\src\joypadgizle.inf" $paket

# Joypad uygulamasi (C++ / GDI+, pencereli) + simge/surum kaynagi
$env:INCLUDE = "$msvc\include;$sdk\ucrt;$sdk\um;$sdk\shared;$sdk\winrt;$root\src"
Run 'rc.exe' ('/nologo', '/I', "$root\src", "/fo$out\joypad.res", "$root\src\joypad.rc") 'kaynak'
Run "$bin\cl.exe" ($common + '/EHsc', '/std:c++17', '/utf-8', "/Fo$out\\", "/Fe$out\Joypad.exe", "$root\src\ayar.cpp", "$root\src\kurulum.cpp", '/link', "$out\joypad.res", '/SUBSYSTEM:WINDOWS', '/MANIFEST:EMBED', "/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'", 'user32.lib', 'gdi32.lib', 'gdiplus.lib', 'comctl32.lib', 'winmm.lib', 'cfgmgr32.lib', 'shell32.lib', 'dwmapi.lib', 'uxtheme.lib', 'msimg32.lib') 'Joypad'

# Imzasiz katalog (imzalamayi Joypad.exe kurulumda, onayla yapar)
Run "$wdk\bin\10.0.28000.0\x86\Inf2Cat.exe" ("/driver:$paket", '/os:10_X64', '/uselocaltime') 'katalog'

# Dagitim klasoru: tek basina calisir (derleme araci, devcon, signtool gerekmez)
$dist = "$root\dist\Joypad"
New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item "$out\Joypad.exe", "$paket\joypad.dll", "$paket\joypad.inf", "$paket\joypad.cat", "$paket\joypadgizle.dll", "$paket\joypadgizle.inf", "$paket\joypadgizle.cat","$root\NOTICE.md", "$root\LICENSE", "$root\src\OKU.txt" $dist
# GPL: kaynak kodu pakette (son commit; derleme araclari ve ayarlar haric)
& git -C $root archive --format=zip -o "$dist\kaynak.zip" HEAD
if ($LASTEXITCODE) { throw 'kaynak.zip hatasi' }
Compress-Archive -Path $dist -DestinationPath "$root\dist\Joypad.zip" -Force

# Tek dosyalik kurucu: dist\Joypad icindekileri gomulu tasir
$env:INCLUDE = "$msvc\include;$sdk\ucrt;$sdk\um;$sdk\shared;$sdk\winrt;$root\src"
Run 'rc.exe' ('/nologo', '/I', "$root\src", '/I', $dist, "/fo$out\kurucu.res", "$root\src\kurucu.rc") 'kurucu kaynak'
Run "$bin\cl.exe" ($common + '/EHsc', '/std:c++17', '/utf-8', "/Fo$out\\", "/Fe$root\dist\JoypadKurulum.exe", "$root\src\kurucu.cpp", '/link', "$out\kurucu.res", '/SUBSYSTEM:WINDOWS', '/MANIFEST:EMBED', "/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'") 'kurucu'
Get-Item "$root\dist\JoypadKurulum.exe" | Select-Object Name, Length | Format-Table -AutoSize
Get-ChildItem $dist | Select-Object Name, Length | Format-Table -AutoSize
