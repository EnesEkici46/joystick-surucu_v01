/*
 * joypad: uygulama icinden surucu kurma/kaldirma, kisayollar, uygulama klasoru.
 * GPL-3.0-or-later; bkz. LICENSE ve NOTICE.md.
 */
#pragma once
#include <windows.h>

#define JOYPAD_HWID L"SWD\\JOYPAD_XUSB"

/* Kurulum ozeti (UI her karede cagirmasin; olaylarda yenilensin). */
struct KurulumDurum {
    int aygit_sayisi;       /* SWD\JOYPAD_XUSB aygit sayisi (mevcut) */
    int sorun_kodu;         /* ilk sorunlu aygitin CM_PROB kodu, yoksa 0 */
    bool paket_var;         /* joypad.dll/.inf/.cat exe'nin yaninda (ya da paket\ altinda) */
    bool kisayol[2];        /* 0: masaustu, 1: Baslat menusu */
    bool yuklu_konumda;     /* exe %LOCALAPPDATA%\Programs\Joypad icinden calisiyor */
};

void Kurulum_DurumOku(KurulumDurum *d);

/* Yonetici sureci: "--kur" / "--kaldir" / "--imza-sina <cat>". Donus: cikis kodu. */
bool Kurulum_YoneticiKomutuMu(int argc, wchar_t **argv);
int Kurulum_YoneticiAna(int argc, wchar_t **argv);

/* Kendini yonetici olarak "arg" ile calistirir, bitene kadar mesaj pompalar.
 * Donus: Win32 hata kodu (ERROR_CANCELLED: UAC reddedildi), cikis kodu *cikis'a. */
DWORD Kurulum_YoneticiCalistir(HWND hwnd, const wchar_t *arg, DWORD *cikis);

/* Son yonetici calismasinin gunlugu (%ProgramData%\Joypad\kurulum.log). */
void Kurulum_GunlukOku(wchar_t *out, size_t cap);

/* 0: masaustu, 1: Baslat menusu. Kisayol su anki exe'yi gosterir. */
bool Kurulum_KisayolAyarla(int hangi, bool ac);

/* exe + surucu paketini %LOCALAPPDATA%\Programs\Joypad'a kopyalar, iki kisayolu oraya kurar.
 * Basarida yeni exe yolu yeni_exe'ye yazilir. */
bool Kurulum_UygulamayiYukle(wchar_t *yeni_exe, size_t cap, wchar_t *hata, size_t hata_cap);

/* "--uygulamayi-kaldir" (Ayarlar > Uygulamalar > Kaldir): surucu (UAC ile), kisayollar,
 * Uygulamalar girdisi, istege bagli ayarlar ve uygulama klasoru silinir. */
bool Kurulum_UygulamaKaldirmaMi(int argc, wchar_t **argv);
int Kurulum_UygulamayiKaldirAna();

/* %APPDATA%\Joypad\ (sonunda \ ile). Yoksa olusturur. */
bool Kurulum_VeriKlasoru(wchar_t *out, size_t cap);
/* Eski surumdeki exe-yani joypad.ini ve profiller\ varsa ve yeni yerde yoksa kopyalar. */
void Kurulum_EskiAyarlariTasi(const wchar_t *exe_dir, const wchar_t *veri_dir);
