/* Exercise the real bootstrap handoff with a serial driver that refuses flush. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef WIN32_LEAN_AND_MEAN
#include <stdio.h>
#include <string.h>

static unsigned step;
static int bad;
#define PORT ((HANDLE)1)
#define THREAD ((HANDLE)2)
#define PROCESS ((HANDLE)3)

static BOOL WINAPI fake_write(HANDLE port, LPCVOID data, DWORD size, LPDWORD written,
                              LPOVERLAPPED pending)
{
    (void)data;
    if (port != PORT || step > 1 || pending != NULL)
        bad = 1;
    *written = size;
    return TRUE;
}

static BOOL WINAPI refuse_flush(HANDLE port)
{
    if (port != PORT || step++ != 0)
        bad = 1;
    return FALSE;
}

static BOOL WINAPI fake_close(HANDLE handle)
{
    if ((handle != PORT || step != 1) && (handle != THREAD || step != 3) &&
            (handle != PROCESS || step != 4))
        bad = 1;
    ++step;
    return TRUE;
}

static BOOL WINAPI fake_launch(LPCSTR app, LPSTR command, LPSECURITY_ATTRIBUTES process,
                               LPSECURITY_ATTRIBUTES thread, BOOL inherit, DWORD flags,
                               LPVOID env, LPCSTR dir, LPSTARTUPINFOA startup,
                               LPPROCESS_INFORMATION child)
{
    (void)process;
    (void)thread;
    (void)flags;
    (void)env;
    if (step++ != 2 || inherit || startup->cb != sizeof(*startup) ||
            strcmp(app, "E:\\X98HB.EXE") ||
            strcmp(command, "\"E:\\X98HB.EXE\" --upgrade") || strcmp(dir, "E:\\"))
        bad = 1;
    child->hThread = THREAD;
    child->hProcess = PROCESS;
    return TRUE;
}

#define WriteFile fake_write
#define FlushFileBuffers refuse_flush
#define CloseHandle fake_close
#define CreateProcessA fake_launch
#define main probe_main
#include "probe.c"
#undef main

int main(void)
{
    serial = PORT;
    medium = 'E';
    if (launch_helper() || bad || step != 5) {
        fputs("Bootstrap handoff failed after COM1 refused flush\n", stderr);
        return 1;
    }
    puts("Bootstrap continued after COM1 refused flush and closed COM1 before launch");
    return 0;
}
