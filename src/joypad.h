/*
 * joypad: besleme programi ile surucu arasindaki kontrol protokolu.
 * Tek bir IOCTL var: kolun anlik durumunu (XINPUT_GAMEPAD ile ayni yerlesim) gonderir.
 * GPL-3.0-or-later; bkz. LICENSE ve NOTICE.md.
 */
#pragma once

/* {5B7A3E91-2C4D-4F86-A1B3-9E0D7C6F2A54} */
#define JOYPAD_CONTROL_GUID_INIT \
    { 0x5B7A3E91, 0x2C4D, 0x4F86, { 0xA1, 0xB3, 0x9E, 0x0D, 0x7C, 0x6F, 0x2A, 0x54 } }

/* Kontrol acilisini XInput acilisindan ayiran arayuz referansi. */
#define JOYPAD_CONTROL_REFERENCE L"ctl"

#define IOCTL_JOYPAD_SET_REPORT \
    CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_WRITE_ACCESS)

typedef struct {
    USHORT Buttons;
    UCHAR LeftTrigger;
    UCHAR RightTrigger;
    SHORT ThumbLX;
    SHORT ThumbLY;
    SHORT ThumbRX;
    SHORT ThumbRY;
} JOYPAD_REPORT;

C_ASSERT(sizeof(JOYPAD_REPORT) == 12);
