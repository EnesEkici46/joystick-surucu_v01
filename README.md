# <img src="docs/simge.png" alt="" width="48" align="top"> Joypad

Ucuz, genel bir USB joystick'i Windows'a **Xbox 360 kolu** olarak tanıtan sürücü ve ayar uygulaması. Yalnız XInput kolu tanıyan oyunlarda eski kolunu kullanabilmek için.

## Neler var
- **Sanal Xbox 360 kolu:** kullanıcı modunda çalışan UMDF2 sürücüsü (`src/driver.c`). Çekirdek sürücüsü yazılmadı, Windows test modu gerekmez.
- **Gerçek kolu gizleme:** oyunlar iki kol görmesin diye bir filtre sürücüsü (`src/filtre.c`).
- **Tuş atama** ve kol önizlemesi.
- **Çubuk ayarları:** kalibrasyon, ölü bölge, titreme süzgeci.
- **Profiller:** oyuna göre ayrı ayar.
- **İkinci sanal kol** desteği.
- **Kısayol:** `Ctrl+Alt+J` ile sanal kolu aç ve kapat.

Program oyuna müdahale etmez; makro ya da otomatik basma içermez.

## Desteklenen kollar
`VID_0079 / PID_0006` (DragonRise, "Generic USB Joystick") ve `VID_0810 / PID_0001` ("USB Gamepad"). Gizleme filtresi yalnız bu iki kimliğe kurulur.

## Derleme
Hazır `.exe` yok. Windows 10/11 (64 bit) üzerinde:

**1. Araçlar.** [Git](https://git-scm.com/download/win) ve [Visual Studio Build Tools](https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio-2022) kur. Build Tools kurulumunda **Desktop development with C++** seçeneğini işaretle.

**2. Projeyi indir:**

```powershell
git clone https://github.com/EnesEkici46/joystick-surucu_v01.git
cd joystick-surucu_v01
```

**3. Windows SDK ve WDK paketlerini** `.wdk\` klasörüne al (yaklaşık 330 MB indirilir):

```powershell
$v = '10.0.28000.3231'
New-Item -ItemType Directory .wdk -Force | Out-Null
foreach ($p in 'microsoft.windows.sdk.cpp', 'microsoft.windows.sdk.cpp.x64', 'microsoft.windows.wdk.x64') {
    Invoke-WebRequest "https://api.nuget.org/v3-flatcontainer/$p/$v/$p.$v.nupkg" -OutFile ".wdk\$p.zip"
    Expand-Archive ".wdk\$p.zip" ".wdk\$p"
    Remove-Item ".wdk\$p.zip"
}
```

**4. Derle:**

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

Kurucu `dist\JoypadKurulum.exe` olarak çıkar.

## Kurulum ve kullanım
1. `JoypadKurulum.exe` dosyasını aç, **Kur**'a bas. Program imzasız olduğu için Windows uyarı gösterebilir.
2. Joypad açılınca **Uygulama** sekmesinde **Sürücüyü kur**'a bas ve yönetici iznini onayla.
3. Joystick'i tak, **Sanal kolu başlat**'a bas, sonra oyunu aç.

Ayrıntılı anlatım ve sorun giderme: [src/OKU.txt](src/OKU.txt).

## Güvenlik: kurulum neyi değiştirir
Sürücü kurulurken yönetici izniyle şunlar yapılır:
- Bilgisayarında yeni bir kod imzalama sertifikası üretilir, sürücü onunla imzalanır ve **özel anahtar hemen silinir**.
- Sertifikanın açık kısmı `LocalMachine` altındaki **Root** ve **TrustedPublisher** depolarına eklenir.
- Sanal kol aygıtı ve sürücüler kurulur.

**Sürücüyü kaldır** ya da Ayarlar → Uygulamalar → Joypad → Kaldır bunları geri alır. Ne yaptığını görmek için `src/kurulum.cpp` dosyasına bakabilirsin.

## Klasörler
| Klasör | İçerik |
|---|---|
| `src/` | Sürücüler, ayar uygulaması ve kurucu |
| `araclar/` | Simge üretme betiği |
| `denemeler/` | Kolu ve XInput çıktısını sınayan PowerShell betikleri |

## Durum
Sürücü kuruluyor ve Windows kolu XInput aygıtı olarak görüyor. Tuş eşlemesinin doğrulanması ve oyun içi denemeler sürüyor.

## İletişim
ekicitech404@gmail.com

## Lisans
[GPL-3.0-or-later](LICENSE). XUSB arayüzü ve INF yapısı [hidshim](https://github.com/janeblower/hidshim) projesinden uyarlandı; ayrıntı [NOTICE.md](NOTICE.md) dosyasında.
