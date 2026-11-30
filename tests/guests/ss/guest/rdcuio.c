/* x86 NT guest probe for the SuperSpeed rig. See ../README.md. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define SECTOR 512
#define DATA_SIZE (1024 * 1024)
#define BLOCK (64 * 1024)

static const char *step;
static unsigned char expected[BLOCK];

static BOOL read_exact(HANDLE file, void *buf, DWORD size)
{
    DWORD done;
    return ReadFile(file, buf, size, &done, NULL) && done == size;
}

static BOOL seek_to(HANDLE file, LONG offset)
{
    return SetFilePointer(file, offset, NULL, FILE_BEGIN) == (DWORD)offset;
}

static BOOL read_compare(HANDLE file, HANDLE reference, void *buf, DWORD size)
{
    return read_exact(file, buf, size) && read_exact(reference, expected, size)
           && memcmp(buf, expected, size) == 0;
}

static BOOL volume(const char *root, DWORD *serial)
{
    return GetVolumeInformationA(root, NULL, 0, serial, NULL, NULL, NULL, 0);
}

static BOOL open_signal(HANDLE serial)
{
    DCB dcb;
    COMMTIMEOUTS timeouts;

    ZeroMemory(&dcb, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(serial, &dcb))
        return FALSE;
    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = dcb.fOutxDsrFlow = dcb.fOutX = dcb.fInX = FALSE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fAbortOnError = FALSE;
    ZeroMemory(&timeouts, sizeof(timeouts));
    timeouts.ReadTotalTimeoutConstant = 45000;
    return SetCommState(serial, &dcb) && SetCommTimeouts(serial, &timeouts);
}

static BOOL read_at(HANDLE file, void *buf, DWORD size, DWORD offset)
{
    OVERLAPPED io;
    DWORD done;
    BOOL ok;

    ZeroMemory(&io, sizeof(io));
    io.Offset = offset;
    io.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!io.hEvent)
        return FALSE;
    ok = ReadFile(file, buf, size, &done, &io);
    if (!ok && GetLastError() == ERROR_IO_PENDING)
        ok = GetOverlappedResult(file, &io, &done, TRUE);
    CloseHandle(io.hEvent);
    return ok && done == size;
}

static BOOL append(HANDLE file, void *buf)
{
    OVERLAPPED io;
    DWORD done;
    BOOL ok;

    ZeroMemory(&io, sizeof(io));
    io.Offset = DATA_SIZE;
    io.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!io.hEvent)
        return FALSE;
    ok = WriteFile(file, buf, SECTOR, &done, &io);
    if (!ok && GetLastError() == ERROR_IO_PENDING)
        ok = GetOverlappedResult(file, &io, &done, TRUE);
    CloseHandle(io.hEvent);
    return ok && done == SECTOR && FlushFileBuffers(file) &&
           GetFileSize(file, NULL) == DATA_SIZE + SECTOR;
}

static BOOL interrupted_read(HANDLE file, HANDLE serial, unsigned char *buf)
{
    OVERLAPPED first;
    DWORD done;
    char signal;
    BOOL pending = FALSE, ok = FALSE;

    ZeroMemory(&first, sizeof(first));
    first.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (!first.hEvent)
        return FALSE;
    step = "submit-read";
    if (ReadFile(file, buf, BLOCK, &done, &first) || GetLastError() != ERROR_IO_PENDING)
        goto out;
    pending = TRUE;
    step = "confirm-pending-read";
    if (!read_exact(serial, &signal, 1) || signal != 'C' ||
        WaitForSingleObject(first.hEvent, 0) != WAIT_TIMEOUT ||
        !WriteFile(serial, "P", 1, &done, NULL) || done != 1)
        goto out;
    step = "drop-signal";
    if (!read_exact(serial, &signal, 1) || signal != 'D')
        goto out;
    step = "read-at-drop";
    if (WaitForSingleObject(first.hEvent, 0) != WAIT_TIMEOUT)
        goto out;
    puts("R NOTE read pending at drop");
    fflush(stdout);

    /* A second request exercises the model's gate while the first request
     * still has a backend read parked across the fault. */
    step = "link-gated-read";
    if (!read_at(file, buf + BLOCK, BLOCK, BLOCK))
        goto out;
    step = "interrupted-read";
    ok = GetOverlappedResult(file, &first, &done, TRUE) && done == BLOCK;
    pending = FALSE;
out:
    if (pending) {
        CancelIo(file);
        GetOverlappedResult(file, &first, &done, TRUE);
    }
    CloseHandle(first.hEvent);
    return ok;
}

static BOOL recover(HANDLE file, HANDLE reference, unsigned char *buf, const char *root)
{
    HANDLE serial;
    DWORD before, after, offset;
    char signal;
    BOOL ok;

    step = "volume-before";
    if (!volume(root, &before))
        return FALSE;
    step = "baseline-read";
    if (!read_at(file, buf, SECTOR, 0) || !read_exact(reference, expected, SECTOR) ||
        memcmp(buf, expected, SECTOR) || !seek_to(reference, 0))
        return FALSE;
    step = "open-COM2";
    serial = CreateFileA("COM2", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (serial == INVALID_HANDLE_VALUE)
        return FALSE;
    ok = open_signal(serial);
    if (ok) {
        printf("R WANT recover %.2s %08lX\n", root, before);
        fflush(stdout);
        step = "host-signal";
        ok = read_exact(serial, &signal, 1) && signal == 'G';
        if (ok)
            ok = interrupted_read(file, serial, buf);
    }
    CloseHandle(serial);
    if (!ok)
        return FALSE;

    step = "same-handle-read";
    for (offset = 0; offset < DATA_SIZE; offset += BLOCK) {
        unsigned char *block = buf + (offset == BLOCK ? BLOCK : 0);
        if ((offset >= 2 * BLOCK && !read_at(file, block, BLOCK, offset)) ||
            !read_exact(reference, expected, BLOCK) || memcmp(block, expected, BLOCK))
            return FALSE;
    }
    memset(buf, 0xA5, SECTOR);
    step = "same-handle-append-flush";
    if (!append(file, buf))
        return FALSE;
    step = "same-handle-compare";
    if (!read_at(file, buf, SECTOR, DATA_SIZE))
        return FALSE;
    for (offset = 0; offset < SECTOR; offset++)
        if (buf[offset] != 0xA5)
            return FALSE;
    step = "volume-after";
    if (!volume(root, &after) || before != after)
        return FALSE;
    printf("R NOTE recovered %.2s %08lX\n", root, after);
    return TRUE;
}

static BOOL td_read(HANDLE file, HANDLE reference, unsigned char *buf)
{
    static const DWORD sizes[] = {8192, 12288, 20480, 24576, 28672};
    DWORD i, offset;

    /* Sweep buffer page offsets so a request has to cross a DMA boundary
     * even if the Windows pages happen to be physically contiguous. */
    step = "multi-TRB-read";
    for (i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        for (offset = 0; offset < 2 * BLOCK; offset += 4096) {
            if (!seek_to(file, offset) || !seek_to(reference, offset) ||
                !read_compare(file, reference, buf + offset, sizes[i]))
                return FALSE;
        }
    }
    return TRUE;
}

int main(int argc, char **argv)
{
    HANDLE file = INVALID_HANDLE_VALUE, reference = INVALID_HANDLE_VALUE;
    unsigned char *buf = NULL;
    char root[] = "X:\\";
    BOOL ok = FALSE, is_recover;
    const char *name;
    DWORD error;

    if (argc != 4 || (strcmp(argv[1], "recover") && strcmp(argv[1], "td")) ||
        argv[2][0] < 'D' || argv[2][0] > 'Z' || argv[2][1] != ':' || argv[2][2] != '\\')
        return 2;
    is_recover = strcmp(argv[1], "recover") == 0;
    name = is_recover ? "handle" : "td-io";
    root[0] = argv[2][0];
    step = "open-file";
    file = CreateFileA(argv[2], GENERIC_READ | (is_recover ? GENERIC_WRITE : 0),
                       FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_FLAG_NO_BUFFERING | FILE_FLAG_WRITE_THROUGH |
                       (is_recover ? FILE_FLAG_OVERLAPPED : 0), NULL);
    if (file == INVALID_HANDLE_VALUE)
        goto out;
    step = "open-reference";
    reference = CreateFileA(argv[3], GENERIC_READ, FILE_SHARE_READ, NULL,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (reference == INVALID_HANDLE_VALUE)
        goto out;
    step = "allocate";
    buf = VirtualAlloc(NULL, 3 * BLOCK, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (buf)
        ok = is_recover ? recover(file, reference, buf, root) : td_read(file, reference, buf);
out:
    error = GetLastError();
    if (buf)
        VirtualFree(buf, 0, MEM_RELEASE);
    if (reference != INVALID_HANDLE_VALUE)
        CloseHandle(reference);
    if (file != INVALID_HANDLE_VALUE)
        CloseHandle(file);
    if (ok)
        printf("R CHECK %s PASS\n", name);
    else
        printf("R CHECK %s FAIL %s (last error %lu)\n", name, step, error);
    return ok ? 0 : 1;
}
