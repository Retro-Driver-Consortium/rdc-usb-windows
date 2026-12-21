/*
 * test_mark.c - the mark service's pure half (xhcimark\mark_core.c) run on
 * the build host through its own self-test, mk_selftest: the answers'
 * parsers, the write's checks, the restart's wish, the reconciliation, the
 * records, the Stor98 fallback's rules and, since task 45.12, the bridge
 * inventory and the bridge marks' decisions (design record 33 section 4.3,
 * section 10.1's service vectors). The same cases XHCIMARK.EXE -selftest
 * runs in the gated build, here without running a project executable.
 */

#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "../wdm/rdcu_mark_core.h"
#include "test_harness.h"

#define REG_NONE INST_REG_NONE
#define REG_DWORD INST_REG_DWORD

typedef struct MK_NHI {
    char Driver[128];
} MK_NHI;

typedef struct REG_ENTRY {
    const char *Path;
    DWORD Type;
    DWORD Bytes;
    DWORD Value;
    int HasValue;
} REG_ENTRY;

#define DRIVER_ID "{4D36E97D-E325-11CE-BFC1-08002BE10318}\\0007"

static REG_ENTRY registry[] = {
    { "SYSTEM\\CurrentControlSet\\Services\\RdcUsb" },
    { "SYSTEM\\CurrentControlSet\\Control\\Class\\" DRIVER_ID,
      REG_DWORD, 4, 2, 1 },
    { "SYSTEM\\CurrentControlSet\\Services\\USB", REG_DWORD, 4, 0, 1 }
};
static int openKeys;

LONG WINAPI RegOpenKeyExA(HKEY root, LPCSTR path, DWORD options, REGSAM access,
                         PHKEY key)
{
    unsigned int i;

    CHECK(root == HKEY_LOCAL_MACHINE, "bridge requirement uses HKLM");
    CHECK_EQ(options, 0, "bridge requirement uses the normal key");
    CHECK_EQ(access, KEY_QUERY_VALUE, "bridge requirement needs query access");
    for (i = 0; i < sizeof(registry) / sizeof(registry[0]); i++) {
        if (inst_eq(path, registry[i].Path)) {
            *key = &registry[i];
            openKeys++;
            return ERROR_SUCCESS;
        }
    }
    return ERROR_FILE_NOT_FOUND;
}

LONG WINAPI RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD reserved,
                            LPDWORD type, LPBYTE data, LPDWORD bytes)
{
    const REG_ENTRY *entry = (const REG_ENTRY *)key;

    CHECK(reserved == NULL, "query leaves the reserved argument empty");
    CHECK(strcmp(name, "RdcUsbCmBridgeReq") == 0, "queries bridge setting");
    if (!entry->HasValue) {
        return ERROR_FILE_NOT_FOUND;
    }
    if (*bytes < entry->Bytes) {
        return ERROR_MORE_DATA;
    }
    *type = entry->Type;
    *bytes = entry->Bytes;
    memcpy(data, &entry->Value, entry->Bytes);
    return ERROR_SUCCESS;
}

LONG WINAPI RegCloseKey(HKEY key)
{
    CHECK(key != NULL && openKeys > 0, "closes an open registry key");
    openKeys--;
    return ERROR_SUCCESS;
}

#include "test_mark_bridge.inc"

static void bridge_registry(void)
{
    static const struct {
        DWORD Type;
        DWORD Bytes;
        DWORD Value;
        DWORD Expected;
        const char *Why;
    } cases[] = {
        { REG_DWORD, 4, 0, 0, "machine DWORD overrides the driver" },
        { REG_DWORD, 4, 1, 1, "machine DWORD enables the bridge rule" },
        { REG_BINARY, 4, 2, 2, "four-byte binary is accepted" },
        { REG_DWORD, 4, 0xFFFFFFFFUL, 1, "out-of-range DWORD holds default" },
        { REG_DWORD, 2, 0, 1, "short DWORD holds default" },
        { REG_SZ, 4, 0, 1, "wrong type holds default" },
        { REG_SZ, 0, 0, 1, "empty value of another type holds default" },
        { REG_BINARY, 16, 0, 1, "more data holds default" },
        { REG_NONE, 1, 0, 1, "nonempty REG_NONE holds default" },
        { REG_NONE, 0, 0, 2, "empty REG_NONE allows driver fallback" }
    };
    MK_NHI nhi = { DRIVER_ID };
    REG_ENTRY *machine = &registry[0];
    unsigned int i;

    CHECK_EQ(mk_bridge_req(&nhi), 2, "missing machine value falls back to driver");
    machine->HasValue = 1;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        machine->Type = cases[i].Type;
        machine->Bytes = cases[i].Bytes;
        machine->Value = cases[i].Value;
        CHECK_EQ(mk_bridge_req(&nhi), cases[i].Expected, cases[i].Why);
    }
    registry[1].HasValue = 0;
    CHECK_EQ(mk_bridge_req(&nhi), 1, "legacy USB value is ignored");
    machine->Path = "missing";
    registry[1].HasValue = 1;
    CHECK_EQ(mk_bridge_req(&nhi), 2, "missing machine key falls back to driver");
    nhi.Driver[0] = '\0';
    CHECK_EQ(mk_bridge_req(&nhi), 1, "missing driver path leaves default");
    CHECK_EQ(openKeys, 0, "all registry keys were closed");
}

static void report(int ok, const char *what)
{
    check_impl(ok != 0, what, __FILE__, __LINE__);
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    int fails;

    fails = mk_selftest(report);
    CHECK_EQ((unsigned long)fails, 0, "mk_selftest reports no failure");
    bridge_registry();
    printf("test_mark: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
