/*
 * joypad: tek sanal Xbox 360 kolu sunan UMDF2 surucusu.
 *
 * Besleme programi kontrol arayuzunu ("ctl") acinca kol XInput'a gorunur,
 * kapatinca kaybolur. Program IOCTL_JOYPAD_SET_REPORT ile durum gonderir;
 * xinput1_4 ve Windows.Gaming.Input kolu XUSB arayuzunden okur.
 *
 * GPL-3.0-or-later; bkz. LICENSE ve NOTICE.md.
 */

#define WIN32_NO_STATUS
#include <windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <wdf.h>

#include "joypad.h"

DRIVER_INITIALIZE DriverEntry;
EVT_WDF_DRIVER_DEVICE_ADD PadDeviceAdd;
EVT_WDF_DEVICE_FILE_CREATE PadFileCreate;
EVT_WDF_FILE_CLEANUP PadFileCleanup;
EVT_WDF_IO_QUEUE_IO_DEVICE_CONTROL PadIoControl;

/* XInput'un Xbox kolu aradigi arayuz. */
static const GUID XUSB_GUID =
    { 0xEC87F1E3, 0xC13B, 0x4100, { 0xB5, 0xF7, 0x8B, 0x84, 0xD5, 0x42, 0x60, 0xCB } };
/* Bos HID arayuzu: SDL/Steam yeni kolu ancak bir HID arayuzu gelince tarar. */
static const GUID HID_GUID =
    { 0x4D1E55B2, 0xF16F, 0x11CF, { 0x88, 0xCB, 0x00, 0x11, 0x11, 0x00, 0x00, 0x30 } };
static const GUID CONTROL_GUID = JOYPAD_CONTROL_GUID_INIT;

#define IOCTL_XUSB_GET_INFORMATION    0x80006000
#define IOCTL_XUSB_GET_CAPABILITIES   0x8000E004
#define IOCTL_XUSB_GET_LED_STATE      0x8000E008
#define IOCTL_XUSB_GET_STATE          0x8000E00C
#define IOCTL_XUSB_SET_STATE          0x8000A010
#define IOCTL_XUSB_WAIT_GUIDE         0x8000E014
#define IOCTL_XUSB_GET_BATTERY_INFO   0x8000E018
#define IOCTL_XUSB_GET_INFORMATION_EX 0x8000E3FC
#define IOCTL_XUSB_WAIT_FOR_INPUT     0x8000E3AC
#define IOCTL_XUSB_POWER_INFO         0x80006380
#define IOCTL_XUSB_HIDE               0x8000A390
#define IOCTL_XUSB_SHOW               0x8000A394

#define XUSB_VERSION    0x0103
#define XUSB_STATE_SIZE 29
#define PAD_VID         0x045E   /* Microsoft */
#define PAD_PID         0x028E   /* Xbox 360 kablolu kol */
#define NOTIFY_REFERENCE L"notify"

typedef struct {
    /* Sahiplik degisimini ve ardindaki arayuz acma/kapamayi siraya koyar. */
    WDFWAITLOCK OwnerLock;
    BOOLEAN InterfacesCreated;
    /* Asagidakileri korur. */
    WDFWAITLOCK Lock;
    WDFFILEOBJECT Owner;
    JOYPAD_REPORT Report;
    ULONG Packet;
    WDFQUEUE WaitQueue;
} PAD_CTX;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(PAD_CTX, GetPadCtx)

typedef struct {
    BOOLEAN Control;
    ULONG SeenPacket;
} FILE_CTX;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(FILE_CTX, GetFileCtx)

NTSTATUS DriverEntry(_In_ PDRIVER_OBJECT DriverObject, _In_ PUNICODE_STRING RegistryPath)
{
    WDF_DRIVER_CONFIG config;
    WDF_DRIVER_CONFIG_INIT(&config, PadDeviceAdd);
    return WdfDriverCreate(DriverObject, RegistryPath, WDF_NO_OBJECT_ATTRIBUTES, &config, WDF_NO_HANDLE);
}

NTSTATUS PadDeviceAdd(_In_ WDFDRIVER Driver, _Inout_ PWDFDEVICE_INIT DeviceInit)
{
    NTSTATUS status;
    WDFDEVICE device;
    PAD_CTX *ctx;
    WDF_FILEOBJECT_CONFIG fileConfig;
    WDF_OBJECT_ATTRIBUTES fileAttrs;
    WDF_OBJECT_ATTRIBUTES attrs;
    WDF_IO_QUEUE_CONFIG queueConfig;
    UNICODE_STRING reference;
    UNREFERENCED_PARAMETER(Driver);

    WDF_FILEOBJECT_CONFIG_INIT(&fileConfig, PadFileCreate, WDF_NO_EVENT_CALLBACK, PadFileCleanup);
    WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&fileAttrs, FILE_CTX);
    WdfDeviceInitSetFileObjectConfig(DeviceInit, &fileConfig, &fileAttrs);

    WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&attrs, PAD_CTX);
    status = WdfDeviceCreate(&DeviceInit, &attrs, &device);
    if (!NT_SUCCESS(status)) return status;
    ctx = GetPadCtx(device);

    WDF_OBJECT_ATTRIBUTES_INIT(&attrs);
    attrs.ParentObject = device;
    status = WdfWaitLockCreate(&attrs, &ctx->OwnerLock);
    if (!NT_SUCCESS(status)) return status;
    status = WdfWaitLockCreate(&attrs, &ctx->Lock);
    if (!NT_SUCCESS(status)) return status;

    WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&queueConfig, WdfIoQueueDispatchParallel);
    queueConfig.EvtIoDeviceControl = PadIoControl;
    status = WdfIoQueueCreate(device, &queueConfig, WDF_NO_OBJECT_ATTRIBUTES, WDF_NO_HANDLE);
    if (!NT_SUCCESS(status)) return status;

    /* XInput'un "yeni veri gelince haber ver" istekleri burada bekler. */
    WDF_IO_QUEUE_CONFIG_INIT(&queueConfig, WdfIoQueueDispatchManual);
    status = WdfIoQueueCreate(device, &queueConfig, WDF_NO_OBJECT_ATTRIBUTES, &ctx->WaitQueue);
    if (!NT_SUCCESS(status)) return status;

    RtlInitUnicodeString(&reference, JOYPAD_CONTROL_REFERENCE);
    return WdfDeviceCreateDeviceInterface(device, &CONTROL_GUID, &reference);
}

/* Kol arayuzleri ilk sahiplenmede olusturulur: baslangicta olustursak kol
 * sahipsizken bir an gorunurdu. */
static NTSTATUS ShowPad(WDFDEVICE Device, PAD_CTX *ctx)
{
    UNICODE_STRING notify;
    RtlInitUnicodeString(&notify, NOTIFY_REFERENCE);
    if (!ctx->InterfacesCreated) {
        NTSTATUS status = WdfDeviceCreateDeviceInterface(Device, &XUSB_GUID, NULL);
        if (!NT_SUCCESS(status)) return status;
        status = WdfDeviceCreateDeviceInterface(Device, &HID_GUID, &notify);
        if (!NT_SUCCESS(status)) return status;
        ctx->InterfacesCreated = TRUE;
    }
    WdfDeviceSetDeviceInterfaceState(Device, &XUSB_GUID, NULL, TRUE);
    WdfDeviceSetDeviceInterfaceState(Device, &HID_GUID, &notify, TRUE);
    return STATUS_SUCCESS;
}

static VOID HidePad(WDFDEVICE Device)
{
    UNICODE_STRING notify;
    RtlInitUnicodeString(&notify, NOTIFY_REFERENCE);
    WdfDeviceSetDeviceInterfaceState(Device, &HID_GUID, &notify, FALSE);
    WdfDeviceSetDeviceInterfaceState(Device, &XUSB_GUID, NULL, FALSE);
}

static BOOLEAN IsControlOpen(WDFFILEOBJECT FileObject)
{
    PUNICODE_STRING name = WdfFileObjectGetFileName(FileObject);
    UNICODE_STRING reference;
    UNICODE_STRING tail;
    if (name == NULL || name->Length == 0) return FALSE;
    RtlInitUnicodeString(&reference, JOYPAD_CONTROL_REFERENCE);
    tail = *name;
    if (tail.Buffer[0] == L'\\') {
        tail.Buffer++;
        tail.Length -= sizeof(WCHAR);
    }
    return tail.Length == reference.Length
        && CompareStringOrdinal(tail.Buffer, tail.Length / sizeof(WCHAR),
                                reference.Buffer, reference.Length / sizeof(WCHAR), TRUE) == CSTR_EQUAL;
}

/* XUSB_STATE: 2 bayt surum, durum, paket sayaci, sonra XINPUT_GAMEPAD. */
static VOID BuildState(const PAD_CTX *ctx, BOOLEAN waitReply, UCHAR state[XUSB_STATE_SIZE])
{
    RtlZeroMemory(state, XUSB_STATE_SIZE);
    *(UNALIGNED USHORT *)&state[0] = XUSB_VERSION;
    if (waitReply) {
        state[2] = 0x03;
        state[10] = 0x14;
    } else {
        state[2] = 0x01;
    }
    *(UNALIGNED ULONG *)&state[5] = ctx->Packet;
    RtlCopyMemory(&state[11], &ctx->Report, sizeof(ctx->Report));
}

static VOID CompleteWithData(WDFREQUEST Request, const VOID *data, size_t len, size_t minLen)
{
    PVOID out;
    size_t outLen;
    if (!NT_SUCCESS(WdfRequestRetrieveOutputBuffer(Request, minLen, &out, &outLen))) {
        WdfRequestComplete(Request, STATUS_BUFFER_TOO_SMALL);
        return;
    }
    if (len > outLen) len = outLen;
    RtlCopyMemory(out, data, len);
    WdfRequestCompleteWithInformation(Request, STATUS_SUCCESS, len);
}

/* Cagiran ctx->Lock'u tutar. */
static VOID CompleteWaitLocked(PAD_CTX *ctx, WDFREQUEST Request)
{
    UCHAR state[XUSB_STATE_SIZE];
    WDFFILEOBJECT file = WdfRequestGetFileObject(Request);
    if (file != NULL) GetFileCtx(file)->SeenPacket = ctx->Packet;
    BuildState(ctx, TRUE, state);
    CompleteWithData(Request, state, sizeof(state), sizeof(state));
}

/* Cagiran ctx->Lock'u tutar. */
static VOID PublishLocked(PAD_CTX *ctx, const JOYPAD_REPORT *report)
{
    WDFREQUEST waiting;
    if (RtlEqualMemory(&ctx->Report, report, sizeof(*report))) return;
    ctx->Report = *report;
    ctx->Packet++;
    while (NT_SUCCESS(WdfIoQueueRetrieveNextRequest(ctx->WaitQueue, &waiting))) {
        CompleteWaitLocked(ctx, waiting);
    }
}

/* Cagiran ctx->Lock'u tutar. */
static VOID FailWaitsLocked(PAD_CTX *ctx, NTSTATUS status)
{
    WDFREQUEST waiting;
    while (NT_SUCCESS(WdfIoQueueRetrieveNextRequest(ctx->WaitQueue, &waiting))) {
        WdfRequestComplete(waiting, status);
    }
}

VOID PadFileCreate(_In_ WDFDEVICE Device, _In_ WDFREQUEST Request, _In_ WDFFILEOBJECT FileObject)
{
    PAD_CTX *ctx = GetPadCtx(Device);
    FILE_CTX *file = GetFileCtx(FileObject);
    NTSTATUS status = STATUS_SUCCESS;

    file->Control = IsControlOpen(FileObject);
    if (!file->Control) {
        /* Yeni XInput tutamaci ilk beklemesinde guncel durumu alir. */
        WdfWaitLockAcquire(ctx->Lock, NULL);
        file->SeenPacket = ctx->Packet - 1;
        WdfWaitLockRelease(ctx->Lock);
        WdfRequestComplete(Request, STATUS_SUCCESS);
        return;
    }

    WdfWaitLockAcquire(ctx->OwnerLock, NULL);
    WdfWaitLockAcquire(ctx->Lock, NULL);
    if (ctx->Owner != NULL) {
        status = STATUS_DEVICE_BUSY;
    } else {
        ctx->Owner = FileObject;
        RtlZeroMemory(&ctx->Report, sizeof(ctx->Report));
        ctx->Packet++;
    }
    WdfWaitLockRelease(ctx->Lock);
    if (NT_SUCCESS(status)) {
        status = ShowPad(Device, ctx);
        if (!NT_SUCCESS(status)) {
            WdfWaitLockAcquire(ctx->Lock, NULL);
            ctx->Owner = NULL;
            FailWaitsLocked(ctx, STATUS_DEVICE_NOT_CONNECTED);
            WdfWaitLockRelease(ctx->Lock);
        }
    }
    WdfWaitLockRelease(ctx->OwnerLock);
    WdfRequestComplete(Request, status);
}

VOID PadFileCleanup(_In_ WDFFILEOBJECT FileObject)
{
    PAD_CTX *ctx = GetPadCtx(WdfFileObjectGetDevice(FileObject));
    JOYPAD_REPORT neutral;
    BOOLEAN released = FALSE;

    if (!GetFileCtx(FileObject)->Control) return;

    RtlZeroMemory(&neutral, sizeof(neutral));
    WdfWaitLockAcquire(ctx->OwnerLock, NULL);
    WdfWaitLockAcquire(ctx->Lock, NULL);
    if (ctx->Owner == FileObject) {
        /* Program kapanirsa kol tuslari basili kalmasin. */
        PublishLocked(ctx, &neutral);
        ctx->Owner = NULL;
        released = TRUE;
        FailWaitsLocked(ctx, STATUS_DEVICE_REMOVED);
    }
    WdfWaitLockRelease(ctx->Lock);
    if (released) HidePad(WdfFileObjectGetDevice(FileObject));
    WdfWaitLockRelease(ctx->OwnerLock);
}

static VOID HandleSetReport(PAD_CTX *ctx, WDFREQUEST Request)
{
    PVOID in;
    size_t inLen;
    NTSTATUS status = WdfRequestRetrieveInputBuffer(Request, sizeof(JOYPAD_REPORT), &in, &inLen);
    if (!NT_SUCCESS(status) || inLen != sizeof(JOYPAD_REPORT)) {
        WdfRequestComplete(Request, STATUS_INVALID_PARAMETER);
        return;
    }
    WdfWaitLockAcquire(ctx->Lock, NULL);
    if (ctx->Owner == NULL || ctx->Owner != WdfRequestGetFileObject(Request)) {
        status = STATUS_ACCESS_DENIED;
    } else {
        PublishLocked(ctx, (const JOYPAD_REPORT *)in);
    }
    WdfWaitLockRelease(ctx->Lock);
    WdfRequestComplete(Request, status);
}

static VOID HandleWaitForInput(PAD_CTX *ctx, WDFREQUEST Request)
{
    WDFFILEOBJECT file = WdfRequestGetFileObject(Request);
    NTSTATUS status;

    /* Kilit altinda bekletilir: arada gelen bir durum istegi askida birakmasin. */
    WdfWaitLockAcquire(ctx->Lock, NULL);
    if (ctx->Owner == NULL) {
        status = STATUS_DEVICE_NOT_CONNECTED;
    } else if (file != NULL && GetFileCtx(file)->SeenPacket != ctx->Packet) {
        CompleteWaitLocked(ctx, Request);
        WdfWaitLockRelease(ctx->Lock);
        return;
    } else {
        status = WdfRequestForwardToIoQueue(Request, ctx->WaitQueue);
        if (NT_SUCCESS(status)) {
            WdfWaitLockRelease(ctx->Lock);
            return;
        }
    }
    WdfWaitLockRelease(ctx->Lock);
    WdfRequestComplete(Request, status);
}

static VOID HandleGetCapabilities(WDFREQUEST Request)
{
    /* Gercek kablolu kolun xusb22 cevaplari (olcum): 24 bayt, ya da
     * WGI 36 bayt isterse 16 baytlik baslikli bicim. */
    static const UCHAR capsV1[24] = {
        0x03, 0x01, 0x00, 0x01, 0xFF, 0xF7, 0xFF, 0xFF,
        0xC0, 0xFF, 0xC0, 0xFF, 0xC0, 0xFF, 0xC0, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0xFF, 0xFF
    };
    static const UCHAR capsV2[36] = {
        0x03, 0x01, 0x01, 0x01, 0x0C, 0x00,
        PAD_VID & 0xFF, PAD_VID >> 8, PAD_PID & 0xFF, PAD_PID >> 8,
        0x10, 0x01, 0x00, 0xFA, 0x34, 0x22,
        0xFF, 0xF7, 0xFF, 0xFF,
        0xC0, 0xFF, 0xC0, 0xFF, 0xC0, 0xFF, 0xC0, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0xFF, 0xFF
    };
    PVOID out;
    size_t outLen;
    if (!NT_SUCCESS(WdfRequestRetrieveOutputBuffer(Request, sizeof(capsV1), &out, &outLen))) {
        WdfRequestComplete(Request, STATUS_BUFFER_TOO_SMALL);
    } else if (outLen >= sizeof(capsV2)) {
        CompleteWithData(Request, capsV2, sizeof(capsV2), sizeof(capsV2));
    } else {
        CompleteWithData(Request, capsV1, sizeof(capsV1), sizeof(capsV1));
    }
}

VOID PadIoControl(
    _In_ WDFQUEUE Queue,
    _In_ WDFREQUEST Request,
    _In_ size_t OutputBufferLength,
    _In_ size_t InputBufferLength,
    _In_ ULONG IoControlCode)
{
    PAD_CTX *ctx = GetPadCtx(WdfIoQueueGetDevice(Queue));
    UNREFERENCED_PARAMETER(OutputBufferLength);
    UNREFERENCED_PARAMETER(InputBufferLength);

    /* Sahip yokken bos bir xusb22 yuvasi gibi cevap ver. */
    switch (IoControlCode) {
    case IOCTL_XUSB_GET_CAPABILITIES:
    case IOCTL_XUSB_GET_STATE:
    case IOCTL_XUSB_GET_LED_STATE:
    case IOCTL_XUSB_GET_BATTERY_INFO:
    case IOCTL_XUSB_SET_STATE: {
        BOOLEAN connected;
        WdfWaitLockAcquire(ctx->Lock, NULL);
        connected = ctx->Owner != NULL;
        WdfWaitLockRelease(ctx->Lock);
        if (!connected) {
            WdfRequestComplete(Request, STATUS_DEVICE_NOT_CONNECTED);
            return;
        }
        break;
    }
    }

    switch (IoControlCode) {
    case IOCTL_JOYPAD_SET_REPORT:
        HandleSetReport(ctx, Request);
        break;

    case IOCTL_XUSB_GET_INFORMATION: {
        UCHAR info[12] = { 0 };
        *(UNALIGNED USHORT *)&info[0] = XUSB_VERSION;
        info[2] = 0x01;
        *(UNALIGNED USHORT *)&info[8] = PAD_VID;
        *(UNALIGNED USHORT *)&info[10] = PAD_PID;
        CompleteWithData(Request, info, sizeof(info), sizeof(info));
        break;
    }

    case IOCTL_XUSB_GET_INFORMATION_EX: {
        UCHAR info[64] = { 0 };
        *(UNALIGNED USHORT *)&info[0] = XUSB_VERSION;
        info[2] = 0x01;
        info[3] = 0x01;
        *(UNALIGNED USHORT *)&info[8] = PAD_VID;
        *(UNALIGNED USHORT *)&info[10] = PAD_PID;
        CompleteWithData(Request, info, sizeof(info), 1);
        break;
    }

    case IOCTL_XUSB_GET_CAPABILITIES:
        HandleGetCapabilities(Request);
        break;

    case IOCTL_XUSB_GET_STATE: {
        UCHAR state[XUSB_STATE_SIZE];
        WdfWaitLockAcquire(ctx->Lock, NULL);
        BuildState(ctx, FALSE, state);
        WdfWaitLockRelease(ctx->Lock);
        CompleteWithData(Request, state, sizeof(state), sizeof(state));
        break;
    }

    case IOCTL_XUSB_WAIT_FOR_INPUT:
        HandleWaitForInput(ctx, Request);
        break;

    /* Titresim, guc, gizle/goster: kabul et, bir sey yapma. */
    case IOCTL_XUSB_SET_STATE:
    case IOCTL_XUSB_POWER_INFO:
    case IOCTL_XUSB_HIDE:
    case IOCTL_XUSB_SHOW:
        WdfRequestCompleteWithInformation(Request, STATUS_SUCCESS, 0);
        break;

    case IOCTL_XUSB_GET_LED_STATE: {
        static const UCHAR led[3] = { 0, 0, 0x06 };
        CompleteWithData(Request, led, sizeof(led), sizeof(led));
        break;
    }

    case IOCTL_XUSB_GET_BATTERY_INFO: {
        static const UCHAR battery[4] = { 0, 0, 0x01, 0x03 };  /* kablolu, dolu */
        CompleteWithData(Request, battery, sizeof(battery), sizeof(battery));
        break;
    }

    case IOCTL_XUSB_WAIT_GUIDE:  /* xinput1_4 GET_STATE ile yoklamaya duser */
    default:
        WdfRequestComplete(Request, STATUS_INVALID_DEVICE_REQUEST);
        break;
    }
}
