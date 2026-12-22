/*
 * JoypadKurulum.exe: Joypad dosyalarini icinde tasiyan kurucu.
 *   - Dosyalari %LOCALAPPDATA%\Programs\Joypad'a cikarir (yonetici izni gerekmez).
 *   - Masaustu + Baslat menusu kisayolu, Ayarlar > Uygulamalar girdisi (kaldirma icin).
 *   - Joypad'i acar; surucu, Joypad'in "Uygulama" sekmesinden kullanici onayiyla kurulur.
 *   - Windows acilisinda baslatma EKLEMEZ.
 * GPL-3.0-or-later; bkz. LICENSE ve NOTICE.md.
 */
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <objbase.h>
#include <stdio.h>
#include <wchar.h>
#include "kurucu.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "uuid.lib")

struct GomuluDosya { int id; const wchar_t *ad; };
static const GomuluDosya DOSYALAR[] = {
    { KUR_EXE, L"Joypad.exe" }, { KUR_DLL, L"joypad.dll" }, { KUR_INF, L"joypad.inf" },
    { KUR_CAT, L"joypad.cat" }, { KUR_LICENSE, L"LICENSE" }, { KUR_NOTICE, L"NOTICE.md" },
    { KUR_OKU, L"OKU.txt" }, { KUR_KAYNAK, L"kaynak.zip" },
};

static int Mesaj(PCWSTR baslik, PCWSTR icerik, PCWSTR ikon, TASKDIALOG_COMMON_BUTTON_FLAGS dugmeler = TDCBF_OK_BUTTON,
                 const TASKDIALOG_BUTTON *ozel = nullptr, UINT ozel_sayi = 0)
{
    TASKDIALOGCONFIG tc{};
    tc.cbSize = sizeof(tc);
    tc.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | (ozel ? TDF_USE_COMMAND_LINKS : 0);
    tc.dwCommonButtons = dugmeler;
    tc.pszWindowTitle = L"Joypad kurulumu";
    tc.pszMainIcon = ikon;
    tc.pszMainInstruction = baslik;
    tc.pszContent = icerik;
    tc.pButtons = ozel;
    tc.cButtons = ozel_sayi;
    int sec = 0;
    if (FAILED(TaskDialogIndirect(&tc, &sec, nullptr, nullptr))) return IDCANCEL;
    return sec;
}

static bool DosyaCikar(const GomuluDosya &g, const wchar_t *hedef_dir, wchar_t *hata, size_t cap)
{
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(g.id), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    HGLOBAL h = r ? LoadResource(nullptr, r) : nullptr;
    const void *veri = h ? LockResource(h) : nullptr;
    DWORD boy = r ? SizeofResource(nullptr, r) : 0;
    if (!veri || boy == 0) {
        _snwprintf_s(hata, cap, _TRUNCATE, L"%s kurucunun içinde yok.", g.ad);
        return false;
    }
    wchar_t yol[MAX_PATH];
    _snwprintf_s(yol, MAX_PATH, _TRUNCATE, L"%s%s", hedef_dir, g.ad);
    HANDLE f = CreateFileW(yol, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        _snwprintf_s(hata, cap, _TRUNCATE, L"%s yazılamadı (hata %lu).", g.ad, GetLastError());
        return false;
    }
    DWORD yazilan = 0;
    BOOL ok = WriteFile(f, veri, boy, &yazilan, nullptr) && yazilan == boy;
    CloseHandle(f);
    if (!ok) _snwprintf_s(hata, cap, _TRUNCATE, L"%s yazılamadı.", g.ad);
    return ok != FALSE;
}

static bool Kisayol(REFKNOWNFOLDERID klasor, const wchar_t *exe, const wchar_t *dir)
{
    PWSTR k = nullptr;
    if (FAILED(SHGetKnownFolderPath(klasor, KF_FLAG_CREATE, nullptr, &k))) return false;
    wchar_t lnk[MAX_PATH];
    _snwprintf_s(lnk, MAX_PATH, _TRUNCATE, L"%s\\Joypad.lnk", k);
    CoTaskMemFree(k);
    bool ok = false;
    IShellLinkW *sl = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&sl)))) {
        sl->SetPath(exe);
        sl->SetWorkingDirectory(dir);
        sl->SetDescription(L"Joypad: eski joystick'i Xbox kolu yapar");
        sl->SetIconLocation(exe, 0);
        IPersistFile *pf = nullptr;
        if (SUCCEEDED(sl->QueryInterface(IID_PPV_ARGS(&pf)))) {
            ok = SUCCEEDED(pf->Save(lnk, TRUE));
            pf->Release();
        }
        sl->Release();
    }
    return ok;
}

static void KaldirmaGirdisi(const wchar_t *exe, const wchar_t *dir, DWORD kb)
{
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Joypad",
            0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) {
        return;
    }
    wchar_t kaldir[MAX_PATH + 32];
    _snwprintf_s(kaldir, MAX_PATH + 32, _TRUNCATE, L"\"%s\" --uygulamayi-kaldir", exe);
    auto sz = [&](const wchar_t *ad, const wchar_t *deger) {
        RegSetValueExW(k, ad, 0, REG_SZ, (const BYTE *)deger, (DWORD)((wcslen(deger) + 1) * sizeof(wchar_t)));
    };
    auto dw = [&](const wchar_t *ad, DWORD deger) { RegSetValueExW(k, ad, 0, REG_DWORD, (const BYTE *)&deger, sizeof(deger)); };
    sz(L"DisplayName", L"Joypad");
    sz(L"DisplayVersion", L"1.1.0");
    sz(L"Publisher", L"joystick-surucu");
    sz(L"DisplayIcon", exe);
    sz(L"InstallLocation", dir);
    sz(L"UninstallString", kaldir);
    dw(L"NoModify", 1);
    dw(L"NoRepair", 1);
    dw(L"EstimatedSize", kb);
    RegCloseKey(k);
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    wchar_t dir[MAX_PATH];
    {
        PWSTR p = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_UserProgramFiles, KF_FLAG_CREATE, nullptr, &p))) {
            Mesaj(L"Kurulum yapılamadı", L"Programlar klasörü bulunamadı.", TD_ERROR_ICON);
            return 1;
        }
        _snwprintf_s(dir, MAX_PATH, _TRUNCATE, L"%s\\Joypad\\", p);
        CoTaskMemFree(p);
    }

    wchar_t icerik[1024];
    _snwprintf_s(icerik, 1024, _TRUNCATE,
        L"Joypad şuraya kurulacak:\n%s\n\n"
        L"• Masaüstüne ve Başlat menüsüne kısayol eklenir.\n"
        L"• Ayarlar → Uygulamalar listesinde görünür, oradan kaldırılabilir.\n"
        L"• Windows açılınca kendiliğinden başlamaz.\n\n"
        L"Bu adım yönetici izni istemez. Sürücü ayrıca, Joypad açılınca “Uygulama” "
        L"sekmesinden senin onayınla kurulur.", dir);
    TASKDIALOG_BUTTON kur{ 100, L"Kur" };
    if (Mesaj(L"Joypad kurulsun mu?", icerik, TD_INFORMATION_ICON, TDCBF_CANCEL_BUTTON, &kur, 1) != 100) return 0;

    // Joypad açıksa dosyaları değiştiremeyiz.
    for (;;) {
        HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\JoypadUygulamasi");
        if (!m) break;
        CloseHandle(m);
        TASKDIALOG_BUTTON tekrar{ 101, L"Kapattım, devam et" };
        if (Mesaj(L"Joypad açık", L"Kurulumdan önce Joypad'ı kapat (pencerenin sağ üstündeki ×).",
                  TD_WARNING_ICON, TDCBF_CANCEL_BUTTON, &tekrar, 1) != 101) {
            return 0;
        }
    }

    SHCreateDirectoryExW(nullptr, dir, nullptr);
    wchar_t hata[256] = L"";
    DWORD toplam = 0;
    for (const auto &g : DOSYALAR) {
        if (!DosyaCikar(g, dir, hata, 256)) {
            Mesaj(L"Kurulum yarım kaldı", hata, TD_ERROR_ICON);
            return 1;
        }
        HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(g.id), MAKEINTRESOURCEW(10));
        toplam += r ? SizeofResource(nullptr, r) : 0;
    }

    wchar_t exe[MAX_PATH];
    _snwprintf_s(exe, MAX_PATH, _TRUNCATE, L"%sJoypad.exe", dir);
    bool k1 = Kisayol(FOLDERID_Desktop, exe, dir);
    bool k2 = Kisayol(FOLDERID_Programs, exe, dir);
    KaldirmaGirdisi(exe, dir, toplam / 1024);

    Mesaj(L"Joypad kuruldu",
        (k1 && k2)
            ? L"Şimdi Joypad açılacak. İlk açılışta “Uygulama” sekmesindeki “Sürücüyü kur”a bas.\n"
              L"Bundan sonra Joypad'ı masaüstündeki kısayoldan açabilirsin."
            : L"Dosyalar kuruldu ama bir kısayol oluşturulamadı. Joypad şimdi açılacak.",
        TD_INFORMATION_ICON);
    ShellExecuteW(nullptr, L"open", exe, nullptr, dir, SW_SHOWNORMAL);
    CoUninitialize();
    return 0;
}
