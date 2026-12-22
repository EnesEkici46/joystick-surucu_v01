/*
 * joypadgizle: gercek kolu Joypad disindaki programlardan gizleyen UMDF2 filtresi.
 *
 * Gercek kolun HID aygitina (input.inf'teki ham kurulumun yerine) kurulur. Aygiti
 * acmak isteyen her istekte istekte bulunan surecin exe adina bakar:
 *   - Joypad.exe ise acilis asagiya (HidClass) iletilir, kol normal calisir;
 *   - degilse STATUS_ACCESS_DENIED: oyun, GameInput servisi ve digerleri kolu
 *     acamaz, yalniz Joypad'in sanal Xbox kolunu gorur.
 * Cekirdek modu istemcileri (ornegin ham girdi / WM_INPUT) INF'te izin verilmedigi
 * icin yansitici tarafindan zaten reddedilir. Okuma ve IOCTL'ler kuyruk olmadan
 * oldugu gibi asagi gider (WdfFdoInitSetFilter).
 *
 * Gunluk: %ProgramData%\Joypad\gizle.log (yalniz surec adi ve karar).
 *
 * GPL-3.0-or-later; bkz. LICENSE ve NOTICE.md.
 */

#define WIN32_NO_STATUS
#include <windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <wdf.h>
#include <stdio.h>

DRIVER_INITIALIZE DriverEntry;
EVT_WDF_DRIVER_DEVICE_ADD GizleDeviceAdd;
EVT_WDF_DEVICE_FILE_CREATE GizleFileCreate;
EVT_WDF_REQUEST_IMPERSONATE GizleImpersonate;

static const wchar_t IZINLI_EXE[] = L"joypad.exe";
#define GUNLUK_SATIR_SINIRI 500
#define GUNLUK_BOYUT_SINIRI (256 * 1024)

typedef struct {
    ULONG Pid;
    BOOLEAN AdBulundu;
    wchar_t Yol[MAX_PATH];
} SUREC_BILGI;

static LONG g_gunluk_satir = 0;

static void Gunluk(const wchar_t *karar, ULONG pid, const wchar_t *yol)
{
    if (InterlockedIncrement(&g_gunluk_satir) > GUNLUK_SATIR_SINIRI) return;

    wchar_t pd[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) wcscpy_s(pd, MAX_PATH, L"C:\\ProgramData");
    wchar_t dosya[MAX_PATH];
    _snwprintf_s(dosya, MAX_PATH, _TRUNCATE, L"%s\\Joypad", pd);
    CreateDirectoryW(dosya, NULL);
    wcscat_s(dosya, MAX_PATH, L"\\gizle.log");

    HANDLE h = CreateFileW(dosya, FILE_APPEND_DATA | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER boy;
    if (GetFileSizeEx(h, &boy) && boy.QuadPart > GUNLUK_BOYUT_SINIRI) {
        CloseHandle(h);
        return;
    }
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t satir[MAX_PATH + 96];
    int len = _snwprintf_s(satir, _countof(satir), _TRUNCATE, L"%04u-%02u-%02u %02u:%02u:%02u  %-5s pid %-6lu %s\r\n",
                           t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, karar, pid,
                           (yol && yol[0]) ? yol : L"(ad okunamadi)");
    if (len > 0) {
        char utf8[(MAX_PATH + 96) * 3];
        int b = WideCharToMultiByte(CP_UTF8, 0, satir, len, utf8, (int)sizeof(utf8), NULL, NULL);
        DWORD yazilan;
        if (b > 0) WriteFile(h, utf8, (DWORD)b, &yazilan, NULL);
    }
    CloseHandle(h);
}

NTSTATUS DriverEntry(_In_ PDRIVER_OBJECT DriverObject, _In_ PUNICODE_STRING RegistryPath)
{
    WDF_DRIVER_CONFIG config;
    WDF_DRIVER_CONFIG_INIT(&config, GizleDeviceAdd);
    return WdfDriverCreate(DriverObject, RegistryPath, WDF_NO_OBJECT_ATTRIBUTES, &config, WDF_NO_HANDLE);
}

NTSTATUS GizleDeviceAdd(_In_ WDFDRIVER Driver, _Inout_ PWDFDEVICE_INIT DeviceInit)
{
    UNREFERENCED_PARAMETER(Driver);

    /* Islemedigimiz her istek (okuma, IOCTL, kapatma) asagiya aynen iletilir. */
    WdfFdoInitSetFilter(DeviceInit);

    WDF_FILEOBJECT_CONFIG fileConfig;
    WDF_FILEOBJECT_CONFIG_INIT(&fileConfig, GizleFileCreate, WDF_NO_EVENT_CALLBACK, WDF_NO_EVENT_CALLBACK);
    fileConfig.AutoForwardCleanupClose = WdfTrue;
    WdfDeviceInitSetFileObjectConfig(DeviceInit, &fileConfig, WDF_NO_OBJECT_ATTRIBUTES);

    WDFDEVICE device;
    NTSTATUS status = WdfDeviceCreate(&DeviceInit, WDF_NO_OBJECT_ATTRIBUTES, &device);
    if (NT_SUCCESS(status)) Gunluk(L"BASLA", GetCurrentProcessId(), L"filtre yuklendi");
    return status;
}

/* Istemcinin kimligine burunerek calisir: LOCAL SERVICE olarak baska kullanicinin
 * surecini acamayiz, istemcinin kendisi kendi surecini acabilir. */
VOID GizleImpersonate(_In_ WDFREQUEST Request, _In_opt_ PVOID Context)
{
    UNREFERENCED_PARAMETER(Request);
    SUREC_BILGI *s = (SUREC_BILGI *)Context;
    if (!s) return;
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, s->Pid);
    if (!p) return;
    DWORD boy = MAX_PATH;
    if (QueryFullProcessImageNameW(p, 0, s->Yol, &boy)) s->AdBulundu = TRUE;
    CloseHandle(p);
}

static BOOLEAN IzinliMi(const SUREC_BILGI *s)
{
    if (!s->AdBulundu) return FALSE;
    const wchar_t *ad = wcsrchr(s->Yol, L'\\');
    ad = ad ? ad + 1 : s->Yol;
    return _wcsicmp(ad, IZINLI_EXE) == 0;
}

VOID GizleFileCreate(_In_ WDFDEVICE Device, _In_ WDFREQUEST Request, _In_ WDFFILEOBJECT FileObject)
{
    UNREFERENCED_PARAMETER(FileObject);

    SUREC_BILGI s;
    ZeroMemory(&s, sizeof(s));
    s.Pid = WdfRequestGetRequestorProcessId(Request);
    if (s.Pid != 0) {
        /* Burunme basarisizsa ad bos kalir ve istek reddedilir (guvenli yon). */
        (void)WdfRequestImpersonate(Request, SecurityImpersonation, GizleImpersonate, &s);
    }

    if (!IzinliMi(&s)) {
        Gunluk(L"RET", s.Pid, s.Yol);
        WdfRequestComplete(Request, STATUS_ACCESS_DENIED);
        return;
    }

    Gunluk(L"IZIN", s.Pid, s.Yol);
    WDF_REQUEST_SEND_OPTIONS opts;
    WDF_REQUEST_SEND_OPTIONS_INIT(&opts, WDF_REQUEST_SEND_OPTION_SEND_AND_FORGET);
    WdfRequestFormatRequestUsingCurrentType(Request);
    if (!WdfRequestSend(Request, WdfDeviceGetIoTarget(Device), &opts)) {
        WdfRequestComplete(Request, WdfRequestGetStatus(Request));
    }
}
