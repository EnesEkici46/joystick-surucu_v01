/*
 * joypad: uygulama icinden surucu kurma/kaldirma, kisayollar, uygulama klasoru.
 *
 * Kurulum (yonetici, "Joypad.exe --kur"):
 *   1) Bu bilgisayarda yeni bir kod imzalama sertifikasi uretir (CNG anahtari),
 *      joypad.cat'in gecici kopyasini imzalar, OZEL ANAHTARI SILER.
 *   2) Sertifikanin yalniz acik kismini LocalMachine Root + TrustedPublisher'a ekler.
 *   3) SWD\JOYPAD_XUSB donanim kimlikli kok aygiti olusturur ve surucuyu kurar
 *      (devcon install ile ayni yol: DIF_REGISTERDEVICE + UpdateDriverForPlugAndPlayDevices).
 * Kaldirma ("--kaldir") bunlarin hepsini geri alir; eski surum sertifikasini da tanir.
 *
 * GPL-3.0-or-later; bkz. LICENSE ve NOTICE.md.
 */
#include <windows.h>
#include <setupapi.h>
#include <newdev.h>
#include <cfgmgr32.h>
#include <wincrypt.h>
#include <ncrypt.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <commctrl.h>
#include <objbase.h>
#include <stdio.h>
#include <stdarg.h>
#include <wchar.h>
#include "kurulum.h"

#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "newdev.lib")
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "ncrypt.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "comctl32.lib")

static const wchar_t *const SERTIFIKA_ADI = L"Joypad (yerel)";
static const wchar_t *const ESKI_SERTIFIKA_ADI = L"joystick-surucu (yerel)";  /* eski surum */
static const wchar_t *const PAKET_DOSYALARI[3] = { L"joypad.dll", L"joypad.inf", L"joypad.cat" };

/* ------------------------------------------------------------------ yardimcilar */

static void ExeYolu(wchar_t *out, size_t cap)
{
    DWORD n = GetModuleFileNameW(nullptr, out, (DWORD)cap);
    if (n == 0 || n >= cap) out[0] = 0;
}

static void ExeKlasoru(wchar_t *out, size_t cap)
{
    ExeYolu(out, cap);
    wchar_t *s = wcsrchr(out, L'\\');
    if (s) s[1] = 0;
}

static bool DosyaVar(const wchar_t *p)
{
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

/* Paket klasoru: exe'nin yani (dagitim) ya da exe\paket (build\). Sonunda \ ile. */
static bool PaketKlasoru(wchar_t *out, size_t cap)
{
    wchar_t dir[MAX_PATH];
    ExeKlasoru(dir, MAX_PATH);
    const wchar_t *aday[2] = { L"", L"paket\\" };
    for (int i = 0; i < 2; i++) {
        bool tamam = true;
        for (int f = 0; f < 3; f++) {
            wchar_t p[MAX_PATH];
            _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%s%s%s", dir, aday[i], PAKET_DOSYALARI[f]);
            if (!DosyaVar(p)) { tamam = false; break; }
        }
        if (tamam) {
            _snwprintf_s(out, cap, _TRUNCATE, L"%s%s", dir, aday[i]);
            return true;
        }
    }
    return false;
}

static bool BilinenKlasor(REFKNOWNFOLDERID id, wchar_t *out, size_t cap)
{
    PWSTR p = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, KF_FLAG_CREATE, nullptr, &p))) return false;
    wcsncpy_s(out, cap, p, _TRUNCATE);
    CoTaskMemFree(p);
    return true;
}

static bool YuklemeKlasoru(wchar_t *out, size_t cap)  /* %LOCALAPPDATA%\Programs\Joypad\ */
{
    wchar_t base[MAX_PATH];
    if (!BilinenKlasor(FOLDERID_UserProgramFiles, base, MAX_PATH)) return false;
    _snwprintf_s(out, cap, _TRUNCATE, L"%s\\Joypad\\", base);
    return true;
}

/* ------------------------------------------------------------------ gunluk */

static FILE *g_gunluk = nullptr;

static void GunlukYolu(wchar_t *out, size_t cap)
{
    wchar_t pd[MAX_PATH];
    if (!BilinenKlasor(FOLDERID_ProgramData, pd, MAX_PATH)) wcscpy_s(pd, L"C:\\ProgramData");
    _snwprintf_s(out, cap, _TRUNCATE, L"%s\\Joypad", pd);
    CreateDirectoryW(out, nullptr);
    wcscat_s(out, cap, L"\\kurulum.log");
}

static void Gunluk(const wchar_t *fmt, ...)
{
    if (!g_gunluk) return;
    va_list ap;
    va_start(ap, fmt);
    vfwprintf(g_gunluk, fmt, ap);
    va_end(ap);
    fputwc(L'\n', g_gunluk);
    fflush(g_gunluk);
}

void Kurulum_GunlukOku(wchar_t *out, size_t cap)
{
    out[0] = 0;
    wchar_t p[MAX_PATH];
    GunlukYolu(p, MAX_PATH);
    FILE *f = nullptr;
    if (_wfopen_s(&f, p, L"r, ccs=UTF-8") != 0 || !f) return;
    size_t n = fread(out, sizeof(wchar_t), cap - 1, f);
    out[n] = 0;
    fclose(f);
}

/* ------------------------------------------------------------------ aygitlar */

static bool BizimAygit(HDEVINFO set, SP_DEVINFO_DATA *d)
{
    wchar_t buf[1024];
    memset(buf, 0, sizeof(buf));
    if (!SetupDiGetDeviceRegistryPropertyW(set, d, SPDRP_HARDWAREID, nullptr,
            (BYTE *)buf, sizeof(buf) - 2 * sizeof(wchar_t), nullptr)) {
        return false;
    }
    for (wchar_t *p = buf; *p; p += wcslen(p) + 1) {
        if (_wcsicmp(p, JOYPAD_HWID) == 0) return true;
    }
    return false;
}

static int AygitSay(bool yalniz_mevcut, int *sorun)
{
    if (sorun) *sorun = 0;
    HDEVINFO set = SetupDiGetClassDevsW(nullptr, nullptr, nullptr,
        DIGCF_ALLCLASSES | (yalniz_mevcut ? DIGCF_PRESENT : 0));
    if (set == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    SP_DEVINFO_DATA d{ sizeof(d) };
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &d); i++) {
        if (!BizimAygit(set, &d)) continue;
        n++;
        ULONG st = 0, pr = 0;
        if (sorun && *sorun == 0 && CM_Get_DevNode_Status(&st, &pr, d.DevInst, 0) == CR_SUCCESS &&
            (st & DN_HAS_PROBLEM)) {
            *sorun = (int)pr;
        }
    }
    SetupDiDestroyDeviceInfoList(set);
    return n;
}

static int AygitlariKaldir(BOOL *yeniden_baslat)
{
    HDEVINFO set = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    SP_DEVINFO_DATA d{ sizeof(d) };
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &d); i++) {
        if (!BizimAygit(set, &d)) continue;
        wchar_t id[MAX_DEVICE_ID_LEN] = L"?";
        SetupDiGetDeviceInstanceIdW(set, &d, id, MAX_DEVICE_ID_LEN, nullptr);
        BOOL rb = FALSE;
        if (DiUninstallDevice(nullptr, set, &d, 0, &rb)) {
            Gunluk(L"   aygit kaldirildi: %s%s", id, rb ? L" (yeniden baslatma gerekli)" : L"");
            if (rb && yeniden_baslat) *yeniden_baslat = TRUE;
            n++;
        } else {
            Gunluk(L"   aygit kaldirilamadi: %s (hata %lu)", id, GetLastError());
        }
    }
    SetupDiDestroyDeviceInfoList(set);
    return n;
}

static bool AygitOlustur(const wchar_t *inf)
{
    GUID cls;
    wchar_t cls_adi[MAX_CLASS_NAME_LEN];
    if (!SetupDiGetINFClassW(inf, &cls, cls_adi, MAX_CLASS_NAME_LEN, nullptr)) {
        Gunluk(L"HATA: INF sinifi okunamadi (hata %lu)", GetLastError());
        return false;
    }
    HDEVINFO set = SetupDiCreateDeviceInfoList(&cls, nullptr);
    if (set == INVALID_HANDLE_VALUE) return false;
    bool ok = false;
    SP_DEVINFO_DATA d{ sizeof(d) };
    wchar_t hw[64] = {};
    wcscpy_s(hw, JOYPAD_HWID);  /* REG_MULTI_SZ: sonunda iki sifir */
    DWORD hw_bytes = (DWORD)((wcslen(hw) + 2) * sizeof(wchar_t));
    if (!SetupDiCreateDeviceInfoW(set, cls_adi, &cls, nullptr, nullptr, DICD_GENERATE_ID, &d)) {
        Gunluk(L"HATA: aygit bilgisi olusturulamadi (hata %lu)", GetLastError());
    } else if (!SetupDiSetDeviceRegistryPropertyW(set, &d, SPDRP_HARDWAREID, (const BYTE *)hw, hw_bytes)) {
        Gunluk(L"HATA: donanim kimligi yazilamadi (hata %lu)", GetLastError());
    } else if (!SetupDiCallClassInstaller(DIF_REGISTERDEVICE, set, &d)) {
        Gunluk(L"HATA: aygit kaydedilemedi (hata %lu)", GetLastError());
    } else {
        wchar_t id[MAX_DEVICE_ID_LEN] = L"?";
        SetupDiGetDeviceInstanceIdW(set, &d, id, MAX_DEVICE_ID_LEN, nullptr);
        Gunluk(L"   kok aygit olusturuldu: %s", id);
        ok = true;
    }
    SetupDiDestroyDeviceInfoList(set);
    return ok;
}

/* ------------------------------------------------------------------ surucu deposu */

static int SurucuPaketleriniSil()
{
    wchar_t win[MAX_PATH], desen[MAX_PATH];
    GetWindowsDirectoryW(win, MAX_PATH);
    _snwprintf_s(desen, MAX_PATH, _TRUNCATE, L"%s\\INF\\oem*.inf", win);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(desen, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        wchar_t yol[MAX_PATH];
        _snwprintf_s(yol, MAX_PATH, _TRUNCATE, L"%s\\INF\\%s", win, fd.cFileName);
        /* Saglayici "joystick-surucu" ve ozgun ad joypad.inf olmali. */
        HINF hinf = SetupOpenInfFileW(yol, nullptr, INF_STYLE_WIN4, nullptr);
        if (hinf == INVALID_HANDLE_VALUE) continue;
        wchar_t prov[128] = {};
        bool bizim = SetupGetLineTextW(nullptr, hinf, L"Version", L"Provider", prov, 128, nullptr) &&
                     _wcsicmp(prov, L"joystick-surucu") == 0;
        SetupCloseInfFile(hinf);
        if (!bizim) continue;
        DWORD need = 0;
        SetupGetInfInformationW(yol, INFINFO_INF_NAME_IS_ABSOLUTE, nullptr, 0, &need);
        if (need == 0) continue;
        PSP_INF_INFORMATION info = (PSP_INF_INFORMATION)calloc(1, need);
        if (!info) continue;
        SP_ORIGINAL_FILE_INFO_W ofi{ sizeof(ofi) };
        if (SetupGetInfInformationW(yol, INFINFO_INF_NAME_IS_ABSOLUTE, info, need, nullptr) &&
            SetupQueryInfOriginalFileInformationW(info, 0, nullptr, &ofi)) {
            const wchar_t *ad = wcsrchr(ofi.OriginalInfName, L'\\');
            ad = ad ? ad + 1 : ofi.OriginalInfName;
            if (_wcsicmp(ad, L"joypad.inf") == 0) {
                if (SetupUninstallOEMInfW(fd.cFileName, SUOI_FORCEDELETE, nullptr)) {
                    Gunluk(L"   surucu deposundan silindi: %s", fd.cFileName);
                    n++;
                } else {
                    Gunluk(L"   silinemedi: %s (hata %lu)", fd.cFileName, GetLastError());
                }
            }
        }
        free(info);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return n;
}

/* ------------------------------------------------------------------ sertifika */

static bool BizimSertifika(PCCERT_CONTEXT c)
{
    wchar_t ad[256] = {};
    CertGetNameStringW(c, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, ad, 256);
    if (_wcsicmp(ad, SERTIFIKA_ADI) != 0 && _wcsicmp(ad, ESKI_SERTIFIKA_ADI) != 0) return false;
    /* Yalniz kendi kendine imzali olanlar (ayni ada sahip baska bir sertifikaya dokunma). */
    return CertCompareCertificateName(X509_ASN_ENCODING, &c->pCertInfo->Subject, &c->pCertInfo->Issuer) != FALSE;
}

static int SertifikalariSil()
{
    const wchar_t *depolar[3] = { L"Root", L"TrustedPublisher", L"My" };
    int n = 0;
    for (int i = 0; i < 3; i++) {
        HCERTSTORE st = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0,
            CERT_SYSTEM_STORE_LOCAL_MACHINE, depolar[i]);
        if (!st) continue;
        PCCERT_CONTEXT c = nullptr;
        while ((c = CertEnumCertificatesInStore(st, c)) != nullptr) {
            if (!BizimSertifika(c)) continue;
            PCCERT_CONTEXT dup = CertDuplicateCertificateContext(c);
            if (CertDeleteCertificateFromStore(dup)) {
                Gunluk(L"   sertifika silindi: %s", depolar[i]);
                n++;
            } else {
                Gunluk(L"   sertifika silinemedi: %s (hata %lu)", depolar[i], GetLastError());
            }
        }
        CertCloseStore(st, 0);
    }
    return n;
}

static bool SertifikaVarMi()
{
    const wchar_t *depolar[2] = { L"Root", L"TrustedPublisher" };
    for (int i = 0; i < 2; i++) {
        HCERTSTORE st = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0,
            CERT_SYSTEM_STORE_LOCAL_MACHINE | CERT_STORE_READONLY_FLAG, depolar[i]);
        if (!st) continue;
        PCCERT_CONTEXT c = nullptr;
        bool var = false;
        while (!var && (c = CertEnumCertificatesInStore(st, c)) != nullptr) var = BizimSertifika(c);
        if (c) CertFreeCertificateContext(c);
        CertCloseStore(st, 0);
        if (var) return true;
    }
    return false;
}

static bool SertifikaEkle(PCCERT_CONTEXT c, const wchar_t *depo)
{
    HCERTSTORE st = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0, CERT_SYSTEM_STORE_LOCAL_MACHINE, depo);
    if (!st) return false;
    /* Yalniz kodlanmis sertifika (acik kisim); anahtar ozelligi tasinmaz. */
    BOOL ok = CertAddEncodedCertificateToStore(st, X509_ASN_ENCODING, c->pbCertEncoded, c->cbCertEncoded,
        CERT_STORE_ADD_REPLACE_EXISTING, nullptr);
    CertCloseStore(st, 0);
    return ok != FALSE;
}

/* mssign32.dll: SignerSignEx2 (MSDN'de belgeli, SDK basligi yok). */
struct SIGNER_FILE_INFO_ { DWORD cbSize; LPCWSTR pwszFileName; HANDLE hFile; };
struct SIGNER_SUBJECT_INFO_ { DWORD cbSize; DWORD *pdwIndex; DWORD dwSubjectChoice; SIGNER_FILE_INFO_ *pSignerFileInfo; };
struct SIGNER_CERT_STORE_INFO_ { DWORD cbSize; PCCERT_CONTEXT pSigningCert; DWORD dwCertPolicy; HCERTSTORE hCertStore; };
struct SIGNER_CERT_ { DWORD cbSize; DWORD dwCertChoice; SIGNER_CERT_STORE_INFO_ *pCertStoreInfo; HWND hwnd; };
struct SIGNER_SIGNATURE_INFO_ { DWORD cbSize; ALG_ID algidHash; DWORD dwAttrChoice; void *pAttrAuthcode;
                                PCRYPT_ATTRIBUTES psAuthenticated; PCRYPT_ATTRIBUTES psUnauthenticated; };
struct SIGNER_CONTEXT_ { DWORD cbSize; DWORD cbBlob; BYTE *pbBlob; };
typedef HRESULT(WINAPI *PFN_SIGNERSIGNEX2)(DWORD, SIGNER_SUBJECT_INFO_ *, SIGNER_CERT_ *, SIGNER_SIGNATURE_INFO_ *,
    void *, DWORD, PCSTR, PCWSTR, PCRYPT_ATTRIBUTES, PVOID, SIGNER_CONTEXT_ **, PVOID, PVOID);
typedef HRESULT(WINAPI *PFN_SIGNERFREE)(SIGNER_CONTEXT_ *);

static HRESULT Imzala(const wchar_t *dosya, PCCERT_CONTEXT cert)
{
    HMODULE m = LoadLibraryExW(L"mssign32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!m) return HRESULT_FROM_WIN32(GetLastError());
    auto sign = (PFN_SIGNERSIGNEX2)GetProcAddress(m, "SignerSignEx2");
    auto fre = (PFN_SIGNERFREE)GetProcAddress(m, "SignerFreeSignerContext");
    if (!sign || !fre) { FreeLibrary(m); return E_NOTIMPL; }

    HCERTSTORE mem = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, nullptr);
    CertAddCertificateContextToStore(mem, cert, CERT_STORE_ADD_ALWAYS, nullptr);

    DWORD index = 0;
    SIGNER_FILE_INFO_ fi{ sizeof(fi), dosya, nullptr };
    SIGNER_SUBJECT_INFO_ si{ sizeof(si), &index, 1 /* SIGNER_SUBJECT_FILE */, &fi };
    SIGNER_CERT_STORE_INFO_ csi{ sizeof(csi), cert, 1 /* SIGNER_CERT_POLICY_STORE */, mem };
    SIGNER_CERT_ sc{ sizeof(sc), 2 /* SIGNER_CERT_STORE */, &csi, nullptr };
    SIGNER_SIGNATURE_INFO_ sgi{ sizeof(sgi), CALG_SHA_256, 0 /* SIGNER_NO_ATTR */, nullptr, nullptr, nullptr };
    SIGNER_CONTEXT_ *ctx = nullptr;
    HRESULT hr = sign(0, &si, &sc, &sgi, nullptr, 0, nullptr, nullptr, nullptr, nullptr, &ctx, nullptr, nullptr);
    if (ctx) fre(ctx);
    CertCloseStore(mem, 0);
    FreeLibrary(m);
    return hr;
}

static bool EkKodla(LPCSTR tip, const void *veri, CERT_EXTENSION *ext, LPCSTR oid)
{
    BYTE *pb = nullptr;
    DWORD cb = 0;
    if (!CryptEncodeObjectEx(X509_ASN_ENCODING, tip, veri, CRYPT_ENCODE_ALLOC_FLAG, nullptr, &pb, &cb)) return false;
    ext->pszObjId = (LPSTR)oid;
    ext->fCritical = FALSE;
    ext->Value.cbData = cb;
    ext->Value.pbData = pb;
    return true;
}

/* Sertifika uretir, dosyayi imzalar, ozel anahtari siler. Basarida acik sertifika doner. */
static PCCERT_CONTEXT SertifikaUretVeImzala(const wchar_t *cat)
{
    NCRYPT_PROV_HANDLE prov = 0;
    NCRYPT_KEY_HANDLE key = 0;
    PCCERT_CONTEXT cert = nullptr, acik = nullptr;
    wchar_t anahtar_adi[96];
    GUID gid;
    CoCreateGuid(&gid);
    wchar_t gs[64];
    StringFromGUID2(gid, gs, 64);
    _snwprintf_s(anahtar_adi, 96, _TRUNCATE, L"Joypad-imza-%s", gs);

    BYTE *name_pb = nullptr;
    DWORD name_cb = 0;
    CERT_EXTENSION ext[2] = {};
    bool anahtar_var = false;

    if (NCryptOpenStorageProvider(&prov, MS_KEY_STORAGE_PROVIDER, 0) != ERROR_SUCCESS) {
        Gunluk(L"HATA: anahtar saglayicisi acilamadi");
        goto son;
    }
    if (NCryptCreatePersistedKey(prov, &key, NCRYPT_RSA_ALGORITHM, anahtar_adi, 0, 0) != ERROR_SUCCESS) {
        Gunluk(L"HATA: anahtar olusturulamadi");
        goto son;
    }
    anahtar_var = true;
    {
        DWORD bits = 3072;
        NCryptSetProperty(key, NCRYPT_LENGTH_PROPERTY, (PBYTE)&bits, sizeof(bits), 0);
        if (NCryptFinalizeKey(key, 0) != ERROR_SUCCESS) {
            Gunluk(L"HATA: anahtar tamamlanamadi");
            goto son;
        }
    }
    {
        wchar_t x500[64];
        _snwprintf_s(x500, 64, _TRUNCATE, L"CN=\"%s\"", SERTIFIKA_ADI);
        if (!CertStrToNameW(X509_ASN_ENCODING, x500, CERT_X500_NAME_STR, nullptr, nullptr, &name_cb, nullptr) ||
            !(name_pb = (BYTE *)malloc(name_cb)) ||
            !CertStrToNameW(X509_ASN_ENCODING, x500, CERT_X500_NAME_STR, nullptr, name_pb, &name_cb, nullptr)) {
            Gunluk(L"HATA: sertifika adi kodlanamadi");
            goto son;
        }
        CERT_NAME_BLOB ad{ name_cb, name_pb };

        LPSTR eku_oid[1] = { (LPSTR)szOID_PKIX_KP_CODE_SIGNING };
        CERT_ENHKEY_USAGE eku{ 1, eku_oid };
        BYTE ku_bayt = CERT_DIGITAL_SIGNATURE_KEY_USAGE;
        CRYPT_BIT_BLOB ku{ 1, &ku_bayt, 0 };
        if (!EkKodla(X509_ENHANCED_KEY_USAGE, &eku, &ext[0], szOID_ENHANCED_KEY_USAGE) ||
            !EkKodla(X509_KEY_USAGE, &ku, &ext[1], szOID_KEY_USAGE)) {
            Gunluk(L"HATA: sertifika uzantilari kodlanamadi");
            goto son;
        }
        CERT_EXTENSIONS exts{ 2, ext };

        CRYPT_KEY_PROV_INFO kpi{};
        kpi.pwszContainerName = anahtar_adi;
        kpi.pwszProvName = (LPWSTR)MS_KEY_STORAGE_PROVIDER;
        kpi.dwProvType = 0;
        kpi.dwKeySpec = 0;

        CRYPT_ALGORITHM_IDENTIFIER alg{ (LPSTR)szOID_RSA_SHA256RSA, { 0, nullptr } };
        SYSTEMTIME bas, bit;
        FILETIME ft;
        GetSystemTimeAsFileTime(&ft);
        ULARGE_INTEGER u{ { ft.dwLowDateTime, ft.dwHighDateTime } };
        u.QuadPart -= 864000000000ULL;  /* bir gun once (saat farkina karsi) */
        ft.dwLowDateTime = u.LowPart;
        ft.dwHighDateTime = u.HighPart;
        FileTimeToSystemTime(&ft, &bas);
        bit = bas;
        bit.wYear += 10;
        if (bit.wMonth == 2 && bit.wDay == 29) bit.wDay = 28;

        cert = CertCreateSelfSignCertificate(key, &ad, 0, &kpi, &alg, &bas, &bit, &exts);
        if (!cert) {
            Gunluk(L"HATA: sertifika uretilemedi (hata %lu)", GetLastError());
            goto son;
        }
    }
    {
        HRESULT hr = Imzala(cat, cert);
        if (FAILED(hr)) {
            Gunluk(L"HATA: katalog imzalanamadi (0x%08lX)", (unsigned long)hr);
            goto son;
        }
        Gunluk(L"   joypad.cat imzalandi (SHA-256)");
    }
    /* Acik kisim: yalniz kodlanmis bayt, anahtar ozelligi olmadan. */
    acik = CertCreateCertificateContext(X509_ASN_ENCODING, cert->pbCertEncoded, cert->cbCertEncoded);

son:
    if (cert) CertFreeCertificateContext(cert);
    if (anahtar_var) {
        NCryptDeleteKey(key, 0);  /* anahtari diskten siler ve tutamagi birakir */
        key = 0;
        NCRYPT_KEY_HANDLE k2 = 0;
        bool hala = NCryptOpenKey(prov, &k2, anahtar_adi, 0, 0) == ERROR_SUCCESS;
        if (hala) {
            NCryptDeleteKey(k2, 0);
            Gunluk(L"   UYARI: ozel anahtar ilk denemede silinemedi, yeniden silindi");
        } else {
            Gunluk(L"   ozel anahtar silindi");
        }
    }
    if (key) NCryptFreeObject(key);
    if (prov) NCryptFreeObject(prov);
    for (auto &e : ext) if (e.Value.pbData) LocalFree(e.Value.pbData);
    free(name_pb);
    return acik;
}

/* ------------------------------------------------------------------ yonetici komutlari */

static bool GeciciKlasor(wchar_t *out, size_t cap)
{
    wchar_t tmp[MAX_PATH];
    if (!GetTempPathW(MAX_PATH, tmp)) return false;
    _snwprintf_s(out, cap, _TRUNCATE, L"%sJoypad-kurulum-%lu\\", tmp, GetCurrentProcessId());
    return CreateDirectoryW(out, nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

static void KlasoruSil(const wchar_t *dir)
{
    for (int f = 0; f < 3; f++) {
        wchar_t p[MAX_PATH];
        _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%s%s", dir, PAKET_DOSYALARI[f]);
        DeleteFileW(p);
    }
    RemoveDirectoryW(dir);
}

static int GizlePaketleriniKaldir(BOOL *yeniden_baslat);

static int KaldirIs()
{
    BOOL rb = FALSE;
    /* Sertifikalar asagida toptan silinir; filtre onlara dayandigi icin once o kaldirilir. */
    Gunluk(L"0) Gercek kolu gizleme filtresi");
    if (GizlePaketleriniKaldir(&rb) == 0) Gunluk(L"   filtre yok");
    Gunluk(L"1) Sanal kol aygitlari");
    int a = AygitlariKaldir(&rb);
    if (a == 0) Gunluk(L"   aygit yok");
    Gunluk(L"2) Surucu paketi");
    if (SurucuPaketleriniSil() == 0) Gunluk(L"   depoda Joypad surucusu yok");
    Gunluk(L"3) Sertifika");
    if (SertifikalariSil() == 0) Gunluk(L"   Joypad sertifikasi yok");
    int kalan = AygitSay(false, nullptr);
    if (kalan > 0) {
        Gunluk(L"HATA: %d aygit kaldirilamadi", kalan);
        return 1;
    }
    Gunluk(rb ? L"Kaldirildi. Windows yeniden baslatmayi istiyor." : L"Kaldirildi.");
    return rb ? 3010 : 0;
}

static int KurIs()
{
    wchar_t paket[MAX_PATH], gecici[MAX_PATH], inf[MAX_PATH], cat[MAX_PATH];
    if (!PaketKlasoru(paket, MAX_PATH)) {
        Gunluk(L"HATA: joypad.dll, joypad.inf, joypad.cat exe'nin yaninda bulunamadi");
        return 2;
    }
    if (!GeciciKlasor(gecici, MAX_PATH)) {
        Gunluk(L"HATA: gecici klasor olusturulamadi");
        return 1;
    }
    for (int f = 0; f < 3; f++) {
        wchar_t s[MAX_PATH], d[MAX_PATH];
        _snwprintf_s(s, MAX_PATH, _TRUNCATE, L"%s%s", paket, PAKET_DOSYALARI[f]);
        _snwprintf_s(d, MAX_PATH, _TRUNCATE, L"%s%s", gecici, PAKET_DOSYALARI[f]);
        if (!CopyFileW(s, d, FALSE)) {
            Gunluk(L"HATA: %s kopyalanamadi (hata %lu)", PAKET_DOSYALARI[f], GetLastError());
            KlasoruSil(gecici);
            return 1;
        }
    }
    _snwprintf_s(inf, MAX_PATH, _TRUNCATE, L"%sjoypad.inf", gecici);
    _snwprintf_s(cat, MAX_PATH, _TRUNCATE, L"%sjoypad.cat", gecici);

    Gunluk(L"1) Sertifika ve imza");
    PCCERT_CONTEXT acik = SertifikaUretVeImzala(cat);
    if (!acik) {
        KlasoruSil(gecici);
        return 1;
    }

    Gunluk(L"2) Sertifikaya guvenme (yalniz acik kisim)");
    bool guven = SertifikaEkle(acik, L"Root") && SertifikaEkle(acik, L"TrustedPublisher");
    CertFreeCertificateContext(acik);
    if (!guven) {
        Gunluk(L"HATA: sertifika guvenilir listelere eklenemedi (hata %lu)", GetLastError());
        SertifikalariSil();
        KlasoruSil(gecici);
        return 1;
    }
    Gunluk(L"   Root ve TrustedPublisher'a eklendi");

    Gunluk(L"3) Sanal kol aygiti ve surucu");
    int onceki = AygitSay(false, nullptr);
    bool yeni_aygit = false;
    if (onceki == 0) {
        if (!AygitOlustur(inf)) {
            SertifikalariSil();
            KlasoruSil(gecici);
            return 1;
        }
        yeni_aygit = true;
    } else {
        Gunluk(L"   %d aygit zaten var, yalniz surucu guncellenecek", onceki);
    }
    BOOL rb = FALSE;
    if (!UpdateDriverForPlugAndPlayDevicesW(nullptr, JOYPAD_HWID, inf, INSTALLFLAG_FORCE, &rb)) {
        DWORD e = GetLastError();
        Gunluk(L"HATA: surucu kurulamadi (hata 0x%08lX); yapilanlar geri aliniyor", (unsigned long)e);
        if (yeni_aygit) AygitlariKaldir(nullptr);
        SurucuPaketleriniSil();
        SertifikalariSil();
        KlasoruSil(gecici);
        return 1;
    }
    KlasoruSil(gecici);
    int sorun = 0;
    int n = AygitSay(true, &sorun);
    Gunluk(L"   surucu kuruldu; %d aygit%s", n, sorun ? L" (sorunlu)" : L", calisiyor");
    if (sorun) Gunluk(L"   aygit sorun kodu: %d", sorun);
    Gunluk(rb ? L"Kuruldu. Windows yeniden baslatmayi istiyor." : L"Kuruldu.");
    return rb ? 3010 : 0;
}

/* Oyuncu 2 icin: surucu deposundaki Joypad surucusuyla yeni bir kok aygit (ikinci sanal kol). */
static int KolEkleIs()
{
    int once = AygitSay(false, nullptr);
    if (once == 0) {
        Gunluk(L"HATA: once surucu kurulmali (hic sanal kol yok)");
        return 2;
    }
    if (once >= 2) {
        Gunluk(L"   zaten %d sanal kol var", once);
        return 0;
    }
    GUID cls = { 0x4D36E97D, 0xE325, 0x11CE, { 0xBF, 0xC1, 0x08, 0x00, 0x2B, 0xE1, 0x03, 0x18 } }; /* System */
    HDEVINFO set = SetupDiCreateDeviceInfoList(&cls, nullptr);
    if (set == INVALID_HANDLE_VALUE) return 1;
    SP_DEVINFO_DATA d{ sizeof(d) };
    wchar_t hw[64] = {};
    wcscpy_s(hw, JOYPAD_HWID);
    DWORD hw_bytes = (DWORD)((wcslen(hw) + 2) * sizeof(wchar_t));
    int rc = 1;
    if (!SetupDiCreateDeviceInfoW(set, L"System", &cls, nullptr, nullptr, DICD_GENERATE_ID, &d) ||
        !SetupDiSetDeviceRegistryPropertyW(set, &d, SPDRP_HARDWAREID, (const BYTE *)hw, hw_bytes) ||
        !SetupDiCallClassInstaller(DIF_REGISTERDEVICE, set, &d)) {
        Gunluk(L"HATA: ikinci aygit olusturulamadi (hata %lu)", GetLastError());
    } else {
        wchar_t id[MAX_DEVICE_ID_LEN] = L"?";
        SetupDiGetDeviceInstanceIdW(set, &d, id, MAX_DEVICE_ID_LEN, nullptr);
        BOOL rb = FALSE;
        /* Surucu deposundaki en uygun surucu (zaten kurulu ve imzali Joypad paketi) bu aygita kurulur. */
        if (DiInstallDevice(nullptr, set, &d, nullptr, 0, &rb)) {
            int sorun = 0;
            int n = AygitSay(true, &sorun);
            Gunluk(L"   ikinci sanal kol eklendi: %s; toplam %d aygit%s", id, n, sorun ? L" (sorunlu)" : L"");
            rc = rb ? 3010 : 0;
        } else {
            Gunluk(L"HATA: ikinci aygita surucu kurulamadi (hata 0x%08lX); aygit geri aliniyor", (unsigned long)GetLastError());
            SetupDiCallClassInstaller(DIF_REMOVE, set, &d);
        }
    }
    SetupDiDestroyDeviceInfoList(set);
    return rc;
}

/* ------------------------------------------------------------------ gizleme filtresi */
/* Gercek kolun HID aygitina joypadgizle filtresi: kolu yalniz Joypad.exe acabilir,
 * oyunlar yalniz sanal Xbox kolunu gorur. Bkz. filtre.c ve joypadgizle.inf. */

static const wchar_t *const GIZLE_DOSYALARI[3] = { L"joypadgizle.dll", L"joypadgizle.inf", L"joypadgizle.cat" };
static const wchar_t *const GIZLE_HWID[2] = { L"HID\\VID_0079&PID_0006", L"HID\\VID_0810&PID_0001" };

/* multi-sz donanim kimlikleri arasinda (buyuk/kucuk harf duyarsiz) verilen kimlik var mi */
static bool KimlikIceriyor(const wchar_t *multi, const wchar_t *aranan)
{
    for (const wchar_t *p = multi; p && *p; p += wcslen(p) + 1)
        if (!_wcsicmp(p, aranan)) return true;
    return false;
}

/* Takili kollari sayar; gizli: filtre (WUDFRd) kurulu olanlar. */
static int GizleKollariSay(int *gizli)
{
    if (gizli) *gizli = 0;
    HDEVINFO set = SetupDiGetClassDevsW(nullptr, L"HID", nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    SP_DEVINFO_DATA d{ sizeof(d) };
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &d); i++) {
        wchar_t hw[1024] = {};
        if (!SetupDiGetDeviceRegistryPropertyW(set, &d, SPDRP_HARDWAREID, nullptr, (BYTE *)hw, sizeof(hw) - 4, nullptr))
            continue;
        bool bizim = false;
        for (int k = 0; k < 2; k++) if (KimlikIceriyor(hw, GIZLE_HWID[k])) bizim = true;
        if (!bizim) continue;
        n++;
        wchar_t svc[64] = {};
        if (gizli && SetupDiGetDeviceRegistryPropertyW(set, &d, SPDRP_SERVICE, nullptr, (BYTE *)svc, sizeof(svc) - 2, nullptr) &&
            !_wcsicmp(svc, L"WUDFRd"))
            (*gizli)++;
    }
    SetupDiDestroyDeviceInfoList(set);
    return n;
}

/* Yalniz bu kurulumda eklenen sertifikayi (parmak iziyle) siler; ana surucunun sertifikasina dokunmaz. */
static void SertifikayiSil(PCCERT_CONTEXT c)
{
    BYTE iz[20];
    DWORD izb = sizeof(iz);
    if (!CertGetCertificateContextProperty(c, CERT_SHA1_HASH_PROP_ID, iz, &izb)) return;
    CRYPT_HASH_BLOB blob{ izb, iz };
    const wchar_t *depolar[2] = { L"Root", L"TrustedPublisher" };
    for (int i = 0; i < 2; i++) {
        HCERTSTORE st = CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0, CERT_SYSTEM_STORE_LOCAL_MACHINE, depolar[i]);
        if (!st) continue;
        PCCERT_CONTEXT f = CertFindCertificateInStore(st, X509_ASN_ENCODING, 0, CERT_FIND_SHA1_HASH, &blob, nullptr);
        if (f && CertDeleteCertificateFromStore(f)) Gunluk(L"   filtre sertifikasi geri alindi: %s", depolar[i]);
        CertCloseStore(st, 0);
    }
}

/* Depodaki joypadgizle paketlerini kaldirir; kollar Windows'un kendi surucusune (input.inf) doner. */
static int GizlePaketleriniKaldir(BOOL *yeniden_baslat)
{
    wchar_t win[MAX_PATH], desen[MAX_PATH];
    GetWindowsDirectoryW(win, MAX_PATH);
    _snwprintf_s(desen, MAX_PATH, _TRUNCATE, L"%s\\INF\\oem*.inf", win);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(desen, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        wchar_t yol[MAX_PATH];
        _snwprintf_s(yol, MAX_PATH, _TRUNCATE, L"%s\\INF\\%s", win, fd.cFileName);
        HINF hinf = SetupOpenInfFileW(yol, nullptr, INF_STYLE_WIN4, nullptr);
        if (hinf == INVALID_HANDLE_VALUE) continue;
        wchar_t prov[128] = {};
        bool bizim = SetupGetLineTextW(nullptr, hinf, L"Version", L"Provider", prov, 128, nullptr) &&
                     _wcsicmp(prov, L"joystick-surucu") == 0;
        SetupCloseInfFile(hinf);
        if (!bizim) continue;
        DWORD need = 0;
        SetupGetInfInformationW(yol, INFINFO_INF_NAME_IS_ABSOLUTE, nullptr, 0, &need);
        if (need == 0) continue;
        PSP_INF_INFORMATION info = (PSP_INF_INFORMATION)calloc(1, need);
        if (!info) continue;
        SP_ORIGINAL_FILE_INFO_W ofi{ sizeof(ofi) };
        if (SetupGetInfInformationW(yol, INFINFO_INF_NAME_IS_ABSOLUTE, info, need, nullptr) &&
            SetupQueryInfOriginalFileInformationW(info, 0, nullptr, &ofi)) {
            const wchar_t *ad = wcsrchr(ofi.OriginalInfName, L'\\');
            ad = ad ? ad + 1 : ofi.OriginalInfName;
            if (_wcsicmp(ad, L"joypadgizle.inf") == 0) {
                BOOL rb = FALSE;
                /* Paketi aygitlardan kaldirir, en uygun surucuyu (input.inf) kurar, depodan siler. */
                if (DiUninstallDriverW(nullptr, yol, 0, &rb)) {
                    Gunluk(L"   filtre kaldirildi: %s", fd.cFileName);
                    n++;
                } else if (SetupUninstallOEMInfW(fd.cFileName, SUOI_FORCEDELETE, nullptr)) {
                    Gunluk(L"   filtre depodan silindi (aygitlar yeniden takilinca Windows surucusune doner): %s", fd.cFileName);
                    rb = TRUE;
                    n++;
                } else {
                    Gunluk(L"   filtre kaldirilamadi: %s (hata %lu)", fd.cFileName, GetLastError());
                }
                if (rb && yeniden_baslat) *yeniden_baslat = TRUE;
            }
        }
        free(info);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return n;
}

static int GizleKaldirIs()
{
    BOOL rb = FALSE;
    Gunluk(L"1) Gizleme filtresi");
    if (GizlePaketleriniKaldir(&rb) == 0) Gunluk(L"   depoda filtre yok");
    int gizli = 0;
    int takili = GizleKollariSay(&gizli);
    Gunluk(L"   takili kol: %d, filtreli: %d", takili, gizli);
    if (gizli > 0) {
        Gunluk(L"HATA: %d kolda filtre hala kurulu", gizli);
        return 1;
    }
    Gunluk(rb ? L"Kaldirildi. Windows yeniden baslatmayi istiyor." : L"Kaldirildi.");
    return rb ? 3010 : 0;
}

static int GizleKurIs()
{
    int takili = GizleKollariSay(nullptr);
    if (takili == 0) {
        Gunluk(L"HATA: gercek kol takili degil (VID_0079 PID_0006 ya da VID_0810 PID_0001). Kolu takip yeniden deneyin.");
        return 4;
    }
    Gunluk(L"   takili kol: %d", takili);

    wchar_t paket[MAX_PATH], gecici[MAX_PATH], inf[MAX_PATH], cat[MAX_PATH];
    if (!PaketKlasoru(paket, MAX_PATH)) {
        Gunluk(L"HATA: surucu paketi exe'nin yaninda bulunamadi");
        return 2;
    }
    if (!GeciciKlasor(gecici, MAX_PATH)) {
        Gunluk(L"HATA: gecici klasor olusturulamadi");
        return 1;
    }
    auto temizle = [&]() {
        for (int f = 0; f < 3; f++) {
            wchar_t p[MAX_PATH];
            _snwprintf_s(p, MAX_PATH, _TRUNCATE, L"%s%s", gecici, GIZLE_DOSYALARI[f]);
            DeleteFileW(p);
        }
        RemoveDirectoryW(gecici);
    };
    for (int f = 0; f < 3; f++) {
        wchar_t s[MAX_PATH], d[MAX_PATH];
        _snwprintf_s(s, MAX_PATH, _TRUNCATE, L"%s%s", paket, GIZLE_DOSYALARI[f]);
        _snwprintf_s(d, MAX_PATH, _TRUNCATE, L"%s%s", gecici, GIZLE_DOSYALARI[f]);
        if (!CopyFileW(s, d, FALSE)) {
            Gunluk(L"HATA: %s kopyalanamadi (hata %lu)", GIZLE_DOSYALARI[f], GetLastError());
            temizle();
            return 2;
        }
    }
    _snwprintf_s(inf, MAX_PATH, _TRUNCATE, L"%sjoypadgizle.inf", gecici);
    _snwprintf_s(cat, MAX_PATH, _TRUNCATE, L"%sjoypadgizle.cat", gecici);

    Gunluk(L"2) Sertifika ve imza (filtre)");
    PCCERT_CONTEXT acik = SertifikaUretVeImzala(cat);
    if (!acik) {
        temizle();
        return 1;
    }
    Gunluk(L"3) Sertifikaya guvenme (yalniz acik kisim)");
    if (!SertifikaEkle(acik, L"Root") || !SertifikaEkle(acik, L"TrustedPublisher")) {
        Gunluk(L"HATA: sertifika eklenemedi (hata %lu)", GetLastError());
        SertifikayiSil(acik);
        CertFreeCertificateContext(acik);
        temizle();
        return 1;
    }

    Gunluk(L"4) Filtreyi takili kola kurma");
    int kurulan = 0;
    BOOL rb = FALSE;
    for (int k = 0; k < 2; k++) {
        BOOL r = FALSE;
        /* input.inf bizden ustun siralandigi icin zorla (INSTALLFLAG_FORCE). */
        if (UpdateDriverForPlugAndPlayDevicesW(nullptr, GIZLE_HWID[k], inf, INSTALLFLAG_FORCE, &r)) {
            Gunluk(L"   kuruldu: %s", GIZLE_HWID[k]);
            kurulan++;
            if (r) rb = TRUE;
        } else {
            DWORD e = GetLastError();
            if (e != ERROR_NO_SUCH_DEVINST) Gunluk(L"   %s: kurulamadi (hata 0x%08lX)", GIZLE_HWID[k], (unsigned long)e);
        }
    }
    temizle();
    if (kurulan == 0) {
        Gunluk(L"HATA: filtre hicbir kola kurulamadi; geri aliniyor");
        GizlePaketleriniKaldir(nullptr);
        SertifikayiSil(acik);
        CertFreeCertificateContext(acik);
        return 1;
    }
    CertFreeCertificateContext(acik);
    int gizli = 0;
    GizleKollariSay(&gizli);
    Gunluk(L"   takili kol: %d, filtreli: %d", GizleKollariSay(nullptr), gizli);
    Gunluk(rb ? L"Kuruldu. Windows yeniden baslatmayi istiyor." : L"Kuruldu. Kolu yalniz Joypad acabilir.");
    return rb ? 3010 : 0;
}

bool Kurulum_YoneticiKomutuMu(int argc, wchar_t **argv)
{
    for (int i = 1; i < argc; i++) {
        if (!_wcsicmp(argv[i], L"--kur") || !_wcsicmp(argv[i], L"--kaldir") || !_wcsicmp(argv[i], L"--imza-sina") ||
            !_wcsicmp(argv[i], L"--kol-ekle") || !_wcsicmp(argv[i], L"--gizle-kur") || !_wcsicmp(argv[i], L"--gizle-kaldir"))
            return true;
    }
    return false;
}

int Kurulum_YoneticiAna(int argc, wchar_t **argv)
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    int rc = 1;
    for (int i = 1; i < argc; i++) {
        if (!_wcsicmp(argv[i], L"--imza-sina") && i + 1 < argc) {
            /* Tani: verilen katalogu gecici sertifikayla imzalar, hicbir yere guven eklemez. */
            PCCERT_CONTEXT c = SertifikaUretVeImzala(argv[i + 1]);
            rc = c ? 0 : 1;
            if (c) CertFreeCertificateContext(c);
            break;
        }
        if (!_wcsicmp(argv[i], L"--kur") || !_wcsicmp(argv[i], L"--kaldir") || !_wcsicmp(argv[i], L"--kol-ekle") ||
            !_wcsicmp(argv[i], L"--gizle-kur") || !_wcsicmp(argv[i], L"--gizle-kaldir")) {
            wchar_t log[MAX_PATH];
            GunlukYolu(log, MAX_PATH);
            _wfopen_s(&g_gunluk, log, L"w, ccs=UTF-8");
            if (!_wcsicmp(argv[i], L"--gizle-kur")) {
                Gunluk(L"Gercek kolu gizleme filtresi kuruluyor");
                rc = GizleKurIs();
            } else if (!_wcsicmp(argv[i], L"--gizle-kaldir")) {
                Gunluk(L"Gercek kolu gizleme filtresi kaldiriliyor");
                rc = GizleKaldirIs();
            } else if (!_wcsicmp(argv[i], L"--kol-ekle")) {
                Gunluk(L"Ikinci sanal kol ekleniyor");
                rc = KolEkleIs();
            } else {
                bool kur = !_wcsicmp(argv[i], L"--kur");
                Gunluk(kur ? L"Joypad surucusu kuruluyor" : L"Joypad surucusu kaldiriliyor");
                rc = kur ? KurIs() : KaldirIs();
            }
            if (g_gunluk) { fclose(g_gunluk); g_gunluk = nullptr; }
            break;
        }
    }
    CoUninitialize();
    return rc;
}

DWORD Kurulum_YoneticiCalistir(HWND hwnd, const wchar_t *arg, DWORD *cikis)
{
    wchar_t exe[MAX_PATH];
    ExeYolu(exe, MAX_PATH);
    SHELLEXECUTEINFOW sei{ sizeof(sei) };
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    sei.hwnd = hwnd;
    sei.lpVerb = L"runas";
    sei.lpFile = exe;
    sei.lpParameters = arg;
    sei.nShow = SW_HIDE;
    if (!ShellExecuteExW(&sei)) return GetLastError();
    if (!sei.hProcess) return ERROR_INVALID_HANDLE;
    for (;;) {
        DWORD w = MsgWaitForMultipleObjects(1, &sei.hProcess, FALSE, INFINITE, QS_ALLINPUT);
        if (w == WAIT_OBJECT_0) break;
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                PostQuitMessage((int)msg.wParam);
                WaitForSingleObject(sei.hProcess, INFINITE);
                goto bitti;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
bitti:
    GetExitCodeProcess(sei.hProcess, cikis);
    CloseHandle(sei.hProcess);
    return ERROR_SUCCESS;
}

/* ------------------------------------------------------------------ kisayollar, klasorler */

static bool KisayolYolu(int hangi, wchar_t *out, size_t cap)
{
    wchar_t dir[MAX_PATH];
    if (!BilinenKlasor(hangi == 0 ? FOLDERID_Desktop : FOLDERID_Programs, dir, MAX_PATH)) return false;
    _snwprintf_s(out, cap, _TRUNCATE, L"%s\\Joypad.lnk", dir);
    return true;
}

static bool KisayolYaz(const wchar_t *lnk, const wchar_t *hedef)
{
    HRESULT ci = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool ok = false;
    IShellLinkW *sl = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&sl)))) {
        wchar_t dir[MAX_PATH];
        wcscpy_s(dir, hedef);
        wchar_t *s = wcsrchr(dir, L'\\');
        if (s) *s = 0;
        sl->SetPath(hedef);
        sl->SetWorkingDirectory(dir);
        sl->SetDescription(L"Joypad: eski joystick'i Xbox kolu yapar");
        sl->SetIconLocation(hedef, 0);
        IPersistFile *pf = nullptr;
        if (SUCCEEDED(sl->QueryInterface(IID_PPV_ARGS(&pf)))) {
            ok = SUCCEEDED(pf->Save(lnk, TRUE));
            pf->Release();
        }
        sl->Release();
    }
    if (SUCCEEDED(ci)) CoUninitialize();
    return ok;
}

bool Kurulum_KisayolAyarla(int hangi, bool ac)
{
    wchar_t lnk[MAX_PATH];
    if (!KisayolYolu(hangi, lnk, MAX_PATH)) return false;
    if (!ac) return DeleteFileW(lnk) || GetLastError() == ERROR_FILE_NOT_FOUND;
    wchar_t exe[MAX_PATH];
    ExeYolu(exe, MAX_PATH);
    return KisayolYaz(lnk, exe);
}

bool Kurulum_UygulamayiYukle(wchar_t *yeni_exe, size_t cap, wchar_t *hata, size_t hata_cap)
{
    wchar_t hedef[MAX_PATH], exe[MAX_PATH], paket[MAX_PATH];
    hata[0] = 0;
    if (!YuklemeKlasoru(hedef, MAX_PATH)) { wcscpy_s(hata, hata_cap, L"Programlar klasörü bulunamadı"); return false; }
    if (!PaketKlasoru(paket, MAX_PATH)) { wcscpy_s(hata, hata_cap, L"Sürücü paketi exe'nin yanında yok"); return false; }
    SHCreateDirectoryExW(nullptr, hedef, nullptr);
    ExeYolu(exe, MAX_PATH);
    _snwprintf_s(yeni_exe, cap, _TRUNCATE, L"%sJoypad.exe", hedef);
    if (!CopyFileW(exe, yeni_exe, FALSE)) {
        _snwprintf_s(hata, hata_cap, _TRUNCATE, L"Joypad.exe kopyalanamadı (hata %lu). Yüklü kopya açıksa kapat.", GetLastError());
        return false;
    }
    for (int f = 0; f < 3; f++) {
        wchar_t s[MAX_PATH], d[MAX_PATH];
        _snwprintf_s(s, MAX_PATH, _TRUNCATE, L"%s%s", paket, PAKET_DOSYALARI[f]);
        _snwprintf_s(d, MAX_PATH, _TRUNCATE, L"%s%s", hedef, PAKET_DOSYALARI[f]);
        if (!CopyFileW(s, d, FALSE)) {
            _snwprintf_s(hata, hata_cap, _TRUNCATE, L"%s kopyalanamadı (hata %lu)", PAKET_DOSYALARI[f], GetLastError());
            return false;
        }
    }
    for (int h = 0; h < 2; h++) {
        wchar_t lnk[MAX_PATH];
        if (!KisayolYolu(h, lnk, MAX_PATH) || !KisayolYaz(lnk, yeni_exe)) {
            wcscpy_s(hata, hata_cap, L"Kısayol oluşturulamadı");
            return false;
        }
    }
    return true;
}

bool Kurulum_UygulamaKaldirmaMi(int argc, wchar_t **argv)
{
    for (int i = 1; i < argc; i++) {
        if (!_wcsicmp(argv[i], L"--uygulamayi-kaldir")) return true;
    }
    return false;
}

static void KlasoruTamamenSil(const wchar_t *dir)  /* dir sonunda \ olabilir */
{
    wchar_t cift[MAX_PATH + 2] = {};
    wcsncpy_s(cift, MAX_PATH, dir, _TRUNCATE);
    size_t n = wcslen(cift);
    if (n && cift[n - 1] == L'\\') cift[n - 1] = 0;   /* SHFileOperation: \ ile bitmemeli, cift sifirla bitmeli */
    SHFILEOPSTRUCTW op{};
    op.wFunc = FO_DELETE;
    op.pFrom = cift;
    op.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
    SHFileOperationW(&op);
}

int Kurulum_UygulamayiKaldirAna()
{
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\JoypadUygulamasi");
    if (m) {
        CloseHandle(m);
        MessageBoxW(nullptr, L"Önce Joypad'ı kapat, sonra yeniden kaldırmayı dene.", L"Joypad", MB_ICONWARNING);
        return 1;
    }

    TASKDIALOG_BUTTON btn{ 100, L"Kaldır\nSürücü de kaldırılır (yönetici izni istenir)" };
    TASKDIALOGCONFIG tc{};
    tc.cbSize = sizeof(tc);
    tc.dwFlags = TDF_USE_COMMAND_LINKS | TDF_ALLOW_DIALOG_CANCELLATION;
    tc.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    tc.pszWindowTitle = L"Joypad";
    tc.pszMainIcon = TD_WARNING_ICON;
    tc.pszMainInstruction = L"Joypad kaldırılsın mı?";
    tc.pszContent = L"Silinecekler: sanal kol sürücüsü ve aygıtı, Joypad sertifikası, kısayollar, "
                    L"Uygulamalar listesindeki girdi ve Joypad klasörü.";
    tc.pszVerificationText = L"Ayarlarımı ve profillerimi de sil";
    tc.pButtons = &btn;
    tc.cButtons = 1;
    tc.nDefaultButton = IDCANCEL;
    int sec = 0;
    BOOL ayarlari_sil = FALSE;
    if (FAILED(TaskDialogIndirect(&tc, &sec, nullptr, &ayarlari_sil)) || sec != 100) return 0;

    /* 1) Sürücü (aygıt, paket ya da sertifika kaldıysa) */
    if (AygitSay(false, nullptr) > 0 || SertifikaVarMi()) {
        DWORD kod = 1;
        DWORD err = Kurulum_YoneticiCalistir(nullptr, L"--kaldir", &kod);
        if (err == ERROR_CANCELLED || (err == ERROR_SUCCESS && kod != 0 && kod != 3010)) {
            MessageBoxW(nullptr, err == ERROR_CANCELLED
                ? L"Yönetici izni verilmedi; hiçbir şey silinmedi."
                : L"Sürücü kaldırılamadı; hiçbir şey silinmedi. Ayrıntı: C:\\ProgramData\\Joypad\\kurulum.log",
                L"Joypad", MB_ICONWARNING);
            return 1;
        }
    }
    /* 2) Kısayollar, Uygulamalar girdisi, ayarlar */
    Kurulum_KisayolAyarla(0, false);
    Kurulum_KisayolAyarla(1, false);
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Joypad");
    if (ayarlari_sil) {
        wchar_t vd[MAX_PATH];
        if (Kurulum_VeriKlasoru(vd, MAX_PATH)) KlasoruTamamenSil(vd);
    }
    /* 3) Uygulama klasörü: yalnız yüklü konumdan çalışıyorsak, bu süreç kapandıktan sonra silinir. */
    wchar_t yd[MAX_PATH], ed[MAX_PATH], tmp[MAX_PATH];
    if (YuklemeKlasoru(yd, MAX_PATH)) {
        ExeKlasoru(ed, MAX_PATH);
        if (_wcsicmp(yd, ed) == 0) {
            size_t n = wcslen(yd);
            if (n && yd[n - 1] == L'\\') yd[n - 1] = 0;
            wchar_t cmd[MAX_PATH * 2];
            _snwprintf_s(cmd, MAX_PATH * 2, _TRUNCATE,
                L"cmd.exe /d /c ping -n 3 127.0.0.1 >nul & rmdir /s /q \"%s\"", yd);
            GetTempPathW(MAX_PATH, tmp);
            SetCurrentDirectoryW(tmp);
            STARTUPINFOW si{ sizeof(si) };
            PROCESS_INFORMATION pi{};
            if (CreateProcessW(nullptr, cmd, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, tmp, &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
            }
        }
    }
    MessageBoxW(nullptr, ayarlari_sil ? L"Joypad ve ayarların kaldırıldı."
                                      : L"Joypad kaldırıldı. Ayarların %APPDATA%\\Joypad klasöründe duruyor.",
                L"Joypad", MB_ICONINFORMATION);
    CoUninitialize();
    return 0;
}

bool Kurulum_VeriKlasoru(wchar_t *out, size_t cap)
{
    wchar_t base[MAX_PATH];
    if (!BilinenKlasor(FOLDERID_RoamingAppData, base, MAX_PATH)) return false;
    _snwprintf_s(out, cap, _TRUNCATE, L"%s\\Joypad\\", base);
    CreateDirectoryW(out, nullptr);
    return true;
}

void Kurulum_EskiAyarlariTasi(const wchar_t *exe_dir, const wchar_t *veri_dir)
{
    wchar_t eski[MAX_PATH], yeni[MAX_PATH];
    _snwprintf_s(eski, MAX_PATH, _TRUNCATE, L"%sjoypad.ini", exe_dir);
    _snwprintf_s(yeni, MAX_PATH, _TRUNCATE, L"%sjoypad.ini", veri_dir);
    if (!DosyaVar(eski) || DosyaVar(yeni)) return;
    CopyFileW(eski, yeni, TRUE);
    wchar_t desen[MAX_PATH], yeni_prof[MAX_PATH];
    _snwprintf_s(desen, MAX_PATH, _TRUNCATE, L"%sprofiller\\*", exe_dir);
    _snwprintf_s(yeni_prof, MAX_PATH, _TRUNCATE, L"%sprofiller", veri_dir);
    CreateDirectoryW(yeni_prof, nullptr);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(desen, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        wchar_t s[MAX_PATH], d[MAX_PATH];
        _snwprintf_s(s, MAX_PATH, _TRUNCATE, L"%sprofiller\\%s", exe_dir, fd.cFileName);
        _snwprintf_s(d, MAX_PATH, _TRUNCATE, L"%s\\%s", yeni_prof, fd.cFileName);
        CopyFileW(s, d, TRUE);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

void Kurulum_DurumOku(KurulumDurum *d)
{
    memset(d, 0, sizeof(*d));
    d->aygit_sayisi = AygitSay(true, &d->sorun_kodu);
    wchar_t tmp[MAX_PATH];
    d->paket_var = PaketKlasoru(tmp, MAX_PATH);
    for (int h = 0; h < 2; h++) {
        wchar_t lnk[MAX_PATH];
        d->kisayol[h] = KisayolYolu(h, lnk, MAX_PATH) && DosyaVar(lnk);
    }
    wchar_t yd[MAX_PATH], ed[MAX_PATH];
    if (YuklemeKlasoru(yd, MAX_PATH)) {
        ExeKlasoru(ed, MAX_PATH);
        d->yuklu_konumda = _wcsicmp(yd, ed) == 0;
    }
}
