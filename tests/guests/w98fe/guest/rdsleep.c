/* RDSLEEP.EXE seconds - waits that many seconds and exits. The first
 * edition's MS-DOS box cannot time CHOICE out (docs/testing/ntwdm-win98-reference.md),
 * and a Startup job has no other way to wait for the hardware wizards the
 * host answers. No C run time; one x86 image (built by build-rdsleep.cmd). */
#include <windows.h>

void mainCRTStartup(void)
{
    const char *p = GetCommandLineA();
    unsigned long n = 0;

    /* Skip the program's name, quoted or not, then read the digits. */
    if (*p == '"') {
        p++;
        while (*p != '\0' && *p != '"') {
            p++;
        }
        if (*p == '"') {
            p++;
        }
    } else {
        while (*p != '\0' && *p != ' ') {
            p++;
        }
    }
    while (*p == ' ') {
        p++;
    }
    while (*p >= '0' && *p <= '9') {
        n = n * 10UL + (unsigned long)(*p - '0');
        p++;
    }
    Sleep(n * 1000UL);
    ExitProcess(0);
}
