/*
 * rdcu_n5_fe.h - Windows 98 First Edition selection (record 0267).
 *
 * Copyright (c) 2026 Retro Driver Consortium.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef RDCU_N5_FE_H
#define RDCU_N5_FE_H

/* Any IRQL, no lock. Pass LOWORD(dwBuildNumber) on 9x. Use a macro
 * without a function definition so an includer can leave it unused.
 * Supply side-effect-free version fields. */
#define RdcuPlatIs98Fe(major, minor, build, vmmVersion) \
    ((vmmVersion) == 0x040AUL && (major) == 4UL && (minor) == 10UL && \
     (build) != 0UL && (build) < 2222UL)

/* Any IRQL, no lock. An unread 4.10 build could be first edition. */
#define RdcuN5CopyReceives(serial, vmmVersion, build) \
    ((serial) || ((vmmVersion) == 0x040AUL && (build) == 0UL))

/* Any IRQL, no lock. Serialized registration has no attribute flags. */
#define RdcuN5Attributes(serial, defaults) ((serial) ? 0UL : (defaults))

typedef struct _RDCU_N5_VERSION {
    unsigned long Major;
    unsigned long Minor;
    unsigned long Build;
} RDCU_N5_VERSION;

/* Any IRQL with resident input and output, no lock. The registry string
 * and GetVersionEx both use a 16-bit build on 9x. */
static int RdcuN5ParseVersion(const char *text, RDCU_N5_VERSION *version)
{
    unsigned long parts[3];
    unsigned long value;
    unsigned int i;

    for (i = 0; i < 3; i++) {
        if (*text < '0' || *text > '9') {
            return 0;
        }
        value = 0;
        do {
            value = value * 10UL + (unsigned long)(*text++ - '0');
            if (value > 65535UL) {
                return 0;
            }
        } while (*text >= '0' && *text <= '9');
        parts[i] = value;
        if (i < 2 && *text++ != '.') {
            return 0;
        }
    }
    if (*text != '\0') {
        return 0;
    }
    version->Major = parts[0];
    version->Minor = parts[1];
    version->Build = parts[2];
    return 1;
}

#if defined(_M_IX86) && defined(RDCU_READ_9X_VERSION)
/* VMM dynalinks can change registers the compiler cannot see. Save the
 * general registers and capture each result we use before restoring. */
#if defined(RDCU_N5_READ_VMM_VERSION)
/* IRQL: PASSIVE_LEVEL from MiniportInitialize, no locks held. VMM.INC
 * service 0 returns the VMM version in AH.AL (record 0267). */
static ULONG RdcuN5VmmVersion(VOID)
{
    ULONG version;

    if (!RdcuPlatIsVmm()) {
        return 0;
    }
    __asm {
        pushad
        int 20h
        _emit 0x00
        _emit 0x00
        _emit 0x01
        _emit 0x00
        movzx eax, ax
        mov version, eax
        popad
    }
    return version;
}
#endif

/* IRQL: PASSIVE_LEVEL, no locks held. The two 98 editions report the
 * same WDM level. Read the OS-owned 9x version via VMM because the NTKERN
 * registry open and query routines would add imports. See record 0267,
 * the Windows 98 DDK VMM.INC service table and VMMREG.H prototypes. */
static VOID RdcuRead9xVersion(RDCU_N5_VERSION *version, ULONG vmmVersion)
{
    static const char path[] = "Software\\Microsoft\\Windows\\CurrentVersion";
    static const char valueName[] = "VersionNumber";
    char text[24];
    ULONG bytes = sizeof(text) - 1;
    ULONG valueType = 0;
    ULONG key;
    ULONG result;

    if (vmmVersion < 0x0400UL) {
        return;
    }
    __asm {
        pushad
        lea eax, key
        push eax
        push offset path
        push 80000002h
        int 20h
        _emit 0x48
        _emit 0x01
        _emit 0x01
        _emit 0x00
        add esp, 12
        mov result, eax
        popad
    }
    if (result != 0) {
        return;
    }
    __asm {
        pushad
        lea eax, bytes
        push eax
        lea eax, text
        push eax
        lea eax, valueType
        push eax
        push 0
        push offset valueName
        push key
        int 20h
        _emit 0x51
        _emit 0x01
        _emit 0x01
        _emit 0x00
        add esp, 24
        mov result, eax
        popad
    }
    __asm {
        pushad
        push key
        int 20h
        _emit 0x49
        _emit 0x01
        _emit 0x01
        _emit 0x00
        add esp, 4
        popad
    }
    if (result == 0 && valueType == REG_SZ && bytes < sizeof(text)) {
        text[bytes] = '\0';
        (VOID)RdcuN5ParseVersion(text, version);
    }
}
#endif

#endif
