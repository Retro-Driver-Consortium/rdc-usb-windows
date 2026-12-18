/*
 * test_n5_vmm.c - exercise the x86 version probe with simulated VMM calls.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <windows.h>
#include <string.h>

#include "test_harness.h"

#define RDCU_READ_9X_VERSION
#define RDCU_N5_READ_VMM_VERSION
#define RdcuPlatIsVmm() 1
#include "../../src/wdm/net/ndis5/rdcu_n5_fe.h"

enum { TEST_KEY = 37 };
static const char versionText[] = "4.10.1998";
static ULONG openStatus, queryStatus;
static ULONG opened, queried, closed;

static LONG vmmCall(EXCEPTION_POINTERS *exception)
{
    CONTEXT *regs = exception->ContextRecord;
    const BYTE *code = (const BYTE *)regs->Eip;
    const ULONG *args = (const ULONG *)regs->Esp;
    ULONG service;

    if (code[0] != 0xCD || code[1] != 0x20) {
        return EXCEPTION_CONTINUE_SEARCH;
    }
    memcpy(&service, code + 2, sizeof(service));
    switch (service) {
    case 0x00010000UL: /* Get_VMM_Version */
        regs->Eax = 0xABCD040AUL;
        break;
    case 0x00010148UL: /* _RegOpenKey */
        CHECK_EQ(args[0], 0x80000002UL, "open HKLM");
        CHECK(!strcmp((const char *)args[1],
                      "Software\\Microsoft\\Windows\\CurrentVersion"),
              "open the version key");
        if (!openStatus) {
            *(ULONG *)args[2] = TEST_KEY;
            ++opened;
        }
        regs->Eax = openStatus;
        break;
    case 0x00010151UL: /* _RegQueryValueEx */
        CHECK_EQ(args[0], TEST_KEY, "query the opened key");
        CHECK(!strcmp((const char *)args[1], "VersionNumber"),
              "query the version value");
        CHECK_EQ(args[2], 0, "reserved query argument");
        if (!queryStatus) {
            *(ULONG *)args[3] = REG_SZ;
            memcpy((char *)args[4], versionText, sizeof(versionText));
            *(ULONG *)args[5] = sizeof(versionText);
        }
        ++queried;
        regs->Eax = queryStatus;
        break;
    case 0x00010149UL: /* _RegCloseKey */
        CHECK_EQ(args[0], TEST_KEY, "close the opened key");
        ++closed;
        regs->Eax = ERROR_SUCCESS;
        break;
    default:
        return EXCEPTION_CONTINUE_SEARCH;
    }
    regs->Ecx = 0x11223344UL;
    regs->Edx = 0x55667788UL;
    regs->Eip += 6;
    return EXCEPTION_CONTINUE_EXECUTION;
}

static void testRead(ULONG openResult, ULONG queryResult)
{
    RDCU_N5_VERSION version = { 0, 0, 0 };
    ULONG vmmVersion = 0;
    int success = !openResult && !queryResult;

    openStatus = openResult;
    queryStatus = queryResult;
    opened = queried = closed = 0;
    __try {
        vmmVersion = RdcuN5VmmVersion();
        RdcuRead9xVersion(&version, vmmVersion);
    } __except (vmmCall(GetExceptionInformation())) {
        CHECK(0, "unexpected exception handler entry");
    }
    CHECK_EQ(vmmVersion, 0x040AUL, "VMM version from AH.AL");
    CHECK_EQ(version.Major, success ? 4UL : 0UL, "registry major version");
    CHECK_EQ(version.Minor, success ? 10UL : 0UL, "registry minor version");
    CHECK_EQ(version.Build, success ? 1998UL : 0UL, "registry build");
    CHECK_EQ(opened, openResult ? 0UL : 1UL, "successful opens");
    CHECK_EQ(queried, opened, "query each opened key once");
    CHECK_EQ(closed, opened, "close each opened key once");
}

int main(void)
{
    RdcuHostNoDialogs();
    testRead(ERROR_SUCCESS, ERROR_SUCCESS);
    testRead(ERROR_FILE_NOT_FOUND, ERROR_SUCCESS);
    testRead(ERROR_SUCCESS, ERROR_ACCESS_DENIED);
    printf("test_n5_vmm: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
