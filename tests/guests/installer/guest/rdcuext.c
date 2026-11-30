/* Direct application attempts for record 0083. The gateway numbers and
 * request layout are rdc-winwdm's public wk_gate.h interface. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef unsigned long (WINAPI *FTOPEN)(int, void **);
typedef unsigned long (WINAPI *FTWRITE)(void *, void *, unsigned long, unsigned long *);
typedef unsigned long (WINAPI *FTCLOSE)(void *);

int main(int argc, char **argv)
{
    HANDLE h;
    DWORD error = 0, got;
    int i;
    char name[40];
    struct { DWORD Access; char Name[40]; } request;
    if (argc != 2) return 2;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
#ifdef EXT_NT_DIRECT
    if (strcmp(argv[1], "ftdiraw") == 0) {
        OVERLAPPED ov;
        DWORD moved = 0;
        DWORD status;
        int ok;
        memset(&ov, 0, sizeof(ov));
        ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
        if (ov.hEvent == NULL) return 1;
        /* The vendor interface and this link were read in the first NT leg. */
        h = CreateFileA("\\\\.\\WDMIF2", GENERIC_READ | GENERIC_WRITE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                        FILE_FLAG_OVERLAPPED, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            printf("FTDI direct open error %lu\n", GetLastError());
            CloseHandle(ov.hEvent);
            return 1;
        }
        printf("FTDI direct open WDMIF2\n");
        ok = WriteFile(h, "RDCU", 4, &moved, &ov);
        status = ok ? 0 : GetLastError();
        if (!ok && status == ERROR_IO_PENDING) {
            if (WaitForSingleObject(ov.hEvent, 10000) == WAIT_OBJECT_0) {
                ok = GetOverlappedResult(h, &ov, &moved, FALSE);
                status = ok ? 0 : GetLastError();
            } else {
                CancelIo(h);
                status = ERROR_TIMEOUT;
            }
        }
        printf("FTDI direct write %d error %lu bytes %lu\n", ok, status, moved);
        CloseHandle(h);
        CloseHandle(ov.hEvent);
        return !ok || moved != 4;
    }
#endif
    if (strcmp(argv[1], "ftdi95") == 0) {
        DWORD moved = 0;
        h = CreateFileA("\\\\.\\COM3", GENERIC_READ | GENERIC_WRITE, 0, NULL,
                        OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) {
            printf("COM3 open error %lu\n", GetLastError());
            return 1;
        }
        i = WriteFile(h, "RDCU", 4, &moved, NULL) && moved == 4;
        printf("COM3 write %d bytes %lu; verify USB serial sink separately\n", i, moved);
        CloseHandle(h);
        return !i;
    }
    if (strcmp(argv[1], "ftdi") != 0 && strcmp(argv[1], "libusb") != 0 &&
        strcmp(argv[1], "gateway") != 0) return 2;
    if (strcmp(argv[1], "ftdi") == 0) {
        HMODULE dll = LoadLibraryA("A:\\FTD2XX.DLL");
        FTOPEN op;
        FTWRITE wr;
        FTCLOSE cl;
        void *device = NULL;
        unsigned long result, moved = 0;
        if (dll == NULL) { printf("FTD2XX load error %lu\n", GetLastError()); return 1; }
        op = (FTOPEN)GetProcAddress(dll, "FT_Open");
        wr = (FTWRITE)GetProcAddress(dll, "FT_Write");
        cl = (FTCLOSE)GetProcAddress(dll, "FT_Close");
        if (!op || !wr || !cl) { FreeLibrary(dll); return 1; }
        result = op(0, &device);
        printf("FT_Open status %lu\n", result);
        if (result == 0) {
            result = wr(device, "RDCU", 4, &moved);
            printf("FT_Write status %lu bytes %lu\n", result, moved);
            cl(device);
        }
        FreeLibrary(dll);
        return result != 0 || moved != 4;
    }
    for (i = 1; i < 256; i++) {
        sprintf(name, "\\\\.\\libusb0-%04d", i);
        if (strcmp(argv[1], "gateway") != 0) {
            h = CreateFileA(name, GENERIC_READ | GENERIC_WRITE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                            OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
            if (h != INVALID_HANDLE_VALUE) {
                printf("LIBUSB OPEN %s\n", name);
                CloseHandle(h);
                return 0;
            }
            error = GetLastError();
        } else {
            h = CreateFileA("\\\\.\\WDMKIT", 0, 0, NULL, OPEN_EXISTING, 0, NULL);
            if (h == INVALID_HANDLE_VALUE) { error = GetLastError(); break; }
            request.Access = GENERIC_READ | GENERIC_WRITE;
            strcpy(request.Name, name + 4);
            if (DeviceIoControl(h, 0x83372804UL, &request,
                sizeof(DWORD) + (DWORD)strlen(request.Name) + 1,
                NULL, 0, &got, NULL)) {
                printf("LIBUSB GATEWAY OPEN %s\n", request.Name);
                DeviceIoControl(h, 0x83372808UL, NULL, 0, NULL, 0, &got, NULL);
                CloseHandle(h);
                return 0;
            }
            error = GetLastError();
            CloseHandle(h);
        }
    }
    printf("LIBUSB OPEN failed, last error %lu\n", error);
    return 1;
}
