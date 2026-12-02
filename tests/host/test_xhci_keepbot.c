/* Record 0128: exercise hcdReadValues' Bulk-Only keep policy with host OS
 * fakes and the pinned core's policy implementation. */
#include <stdio.h>
#include "rdcu_nodialog.h"

#include "xhci_bot.h"

#define HCD_VALUE_RESUME_KEEP_BOT 1
#define NT_SUCCESS(status) ((status) >= 0)

typedef struct {
    ULONG ResumeKeepBot;
} TEST_CORE;

typedef struct {
    TEST_CORE *Core;
} TEST_CONTROLLER;

typedef struct {
    const char *Name;
    int Nt;
    int Wdm120;
    int Status;
    ULONG Value;
    ULONG Expected;
} TEST_CASE;

static const TEST_CASE *current;

static int RdcuPlatIsNt(void)
{
    return current->Nt;
}

static int IoIsWdmVersionAvailable(int major, int minor)
{
    return major == 1 && minor == 0x20 && current->Wdm120;
}

static int hcdReadDword(TEST_CONTROLLER *hc, int name, ULONG *value)
{
    if (hc == NULL || name != HCD_VALUE_RESUME_KEEP_BOT) {
        return -1;
    }
    *value = current->Value;
    return current->Status;
}

static ULONG read_keepbot(void)
{
    TEST_CORE core;
    TEST_CONTROLLER ctl;
    TEST_CONTROLLER *hc = &ctl;
    ULONG value;
    int status;

    ctl.Core = &core;
    core.ResumeKeepBot = ~0UL;
#include "xhci_keepbot_policy.h"
    return core.ResumeKeepBot;
}

int main(void)
{
    static const TEST_CASE cases[] = {
        { "Windows 95 with rdc-winwdm", 0, 0, -1, 0UL, 0UL },
        { "Windows 98 SE and ME",       0, 1, -1, 0UL, 0UL },
        { "NT 3.1 through 4.0",        1, 0, -1, 0UL, 1UL },
        { "Windows 2000",              1, 0, -1, 0UL, 1UL },
        { "Windows XP through 10",     1, 1, -1, 0UL, 2UL },
        { "non-DWORD on XP",           1, 1, -2, 0UL, 2UL },
        { "explicitly off on XP",      1, 1,  0, 0UL, 0UL },
        { "masked hibernation on XP",  1, 1,  0, 5UL, 1UL },
        { "masked standby on ME",      0, 1,  0, 6UL, 2UL }
    };
    unsigned int i;
    int failures = 0;

    RdcuHostNoDialogs();
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        ULONG actual;

        current = &cases[i];
        actual = read_keepbot();
        if (actual != current->Expected) {
            printf("FAIL %s: got %lu, expected %lu\n",
                   current->Name, actual, current->Expected);
            failures++;
        }
    }
    printf("test_xhci_keepbot: %u checks, %d failures\n", i, failures);
    return failures;
}
