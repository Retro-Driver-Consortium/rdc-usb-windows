#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MIB (1024UL * 1024UL)
#define MARKER "C:\\E0\\SDM.TXT"

static FILE *logfile;
static const char *mode;
static unsigned long errors, mismatches, write_bytes, read_bytes, write_ms, read_ms;
static DWORD started;
static unsigned long ordinal;
static unsigned char *buffer;

static void record(const char *line, int marker)
{
    HANDLE stream;
    DWORD error, count, written;
    char row[MAX_PATH * 5 + 180];
    fputs(line, logfile);
    fflush(logfile);
    if (!marker)
        return;
    count = (DWORD)sprintf(row, "E0 SD %s", line);
    for (;;) {
        stream = CreateFileA(MARKER, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                             OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (stream != INVALID_HANDLE_VALUE)
            break;
        error = GetLastError();
        if (error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION) {
            fprintf(logfile, "marker open failed: %lu\n", (unsigned long)error);
            exit(2);
        }
        Sleep(25);
    }
    if (SetFilePointer(stream, 0, NULL, FILE_END) == INVALID_SET_FILE_POINTER ||
        !WriteFile(stream, row, count, &written, NULL) || written != count) {
        fprintf(logfile, "marker write failed: %lu\n", (unsigned long)GetLastError());
        CloseHandle(stream);
        exit(2);
    }
    CloseHandle(stream);
}

#include "xp_capture.h"

static void event(const char *type, const char *op, DWORD off, DWORD bytes, DWORD err)
{
    char line[192];
    sprintf(line, "UASLOAD %s %s id=%lu op=%s off=%lu bytes=%lu error=%lu elapsed=%lu\n",
            type, mode, ordinal, op, off, bytes, err, GetTickCount() - started);
    record(line, 1);
}

static void failure(const char *op, DWORD off, DWORD bytes, DWORD err)
{
    ++errors;
    event("FAIL", op, off, bytes, err);
}

static int contents(DWORD off, DWORD bytes, unsigned int pass, int writing)
{
    DWORD i, value;
    DWORD *words = (DWORD *)buffer;
    for (i = 0; i < bytes / 4; ++i) {
        value = ((off / 4 + i) ^ (0x9e3779b9UL * pass)) * 0x85ebca6bUL;
        value ^= value >> 13;
        if (writing) {
            words[i] = value;
        } else if (words[i] != value) {
            return 0;
        }
    }
    return 1;
}

static void io(HANDLE file, const char *op, DWORD off, DWORD bytes, unsigned int pass, int writing)
{
    DWORD done = 0, before, elapsed, err;
    BOOL ok;

    if (writing) {
        contents(off, bytes, pass, 1);
    }
    ++ordinal;
    event("OP", op, off, bytes, 0);
    if (SetFilePointer(file, (LONG)off, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER) {
        failure(op, off, bytes, GetLastError());
        return;
    }
    before = GetTickCount();
    if (writing) {
        ok = WriteFile(file, buffer, bytes, &done, NULL);
    } else {
        ok = ReadFile(file, buffer, bytes, &done, NULL);
    }
    err = ok ? ERROR_HANDLE_EOF : GetLastError();
    elapsed = GetTickCount() - before;
    if (writing) {
        write_bytes += done;
        write_ms += elapsed;
    } else {
        read_bytes += done;
        read_ms += elapsed;
    }
    if (!ok || done != bytes) {
        failure(op, off, bytes, err);
    }
    if (!writing && !contents(off, done, pass, 0)) {
        ++mismatches;
        event("VERIFY", op, off, done, 0);
    }
}

static void flush(HANDLE file)
{
    ++ordinal;
    event("OP", "flush", 0, 0, 0);
    if (!FlushFileBuffers(file)) {
        failure("flush", 0, 0, GetLastError());
    }
}

static void random_io(HANDLE file, DWORD size, DWORD bytes, unsigned int count, unsigned int pass,
                      const char *write_op, const char *read_op)
{
    unsigned int i;
    DWORD seed = 0x18f41a17UL ^ pass;
    DWORD offsets[512];

    for (i = 0; i < count; ++i) {
        seed = seed * 1664525UL + 1013904223UL;
        offsets[i] = ((seed >> 7) % (size / bytes)) * bytes;
        io(file, write_op, offsets[i], bytes, pass, 1);
    }
    flush(file);
    for (i = 0; i < count; ++i) {
        io(file, read_op, offsets[i], bytes, pass, 0);
    }
}

static int run(const char *path, DWORD size, const char *name)
{
    HANDLE file;
    DWORD off, flags = FILE_ATTRIBUTE_NORMAL;
    char line[192];

    mode = name;
    started = GetTickCount();
    errors = mismatches = write_bytes = read_bytes = write_ms = read_ms = 0;
    sprintf(line, "UASLOAD BEGIN %s\n", mode);
    record(line, 1);
    if (strcmp(mode, "nb") == 0) {
        flags |= FILE_FLAG_NO_BUFFERING;
    }
    event("OP", "create", 0, 0, 0);
    file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW, flags, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();
        DWORD tick = GetTickCount();
        failure("create", 0, 0, error);
        if (xp_media != NULL) {
            xp_create_failed(path[0], name, tick);
        }
    } else {
        for (off = 0; off < size; off += MIB) {
            io(file, "seq-write", off, MIB, 1, 1);
        }
        flush(file);
        for (off = 0; off < size; off += MIB) {
            io(file, "seq-read", off, MIB, 1, 0);
        }
        random_io(file, size, 512UL * 1024UL, 64, 2, "r512-write", "r512-read");
        random_io(file, size, 4096, 512, 3, "r4-write", "r4-read");
        ++ordinal;
        event("OP", "close", 0, 0, 0);
        if (!CloseHandle(file)) {
            failure("close", 0, 0, GetLastError());
        }
        ++ordinal;
        event("OP", "delete", 0, 0, 0);
        if (!DeleteFileA(path)) {
            failure("delete", 0, 0, GetLastError());
        }
    }
    sprintf(line, "UASLOAD END %s errors=%lu verify=%lu MBps_w=%.2f MBps_r=%.2f\n", mode,
            errors, mismatches, (double)write_bytes * 1000.0 / MIB / (write_ms ? write_ms : 1),
            (double)read_bytes * 1000.0 / MIB / (read_ms ? read_ms : 1));
    record(line, 1);
    fputs(line, stdout);
    ++ordinal;  /* Continue with the next operation ID in the following mode. */
    return errors != 0 || mismatches != 0;
}

int main(int argc, char **argv)
{
    unsigned long mb;
    char path[] = "X:\\UASLD000.TMP";
    char *end;
    int result = 0;

    if (argc == 8 && strcmp(argv[1], "--xp-retry") == 0) {
        return xp_capture_main(argv);
    }
    if (argc != 5 && (argc != 7 || strcmp(argv[5], "--xp-capture") != 0 ||
                      strlen(argv[6]) != 2 || argv[6][1] != ':')) {
        fprintf(stderr, "UASLOAD <drive letter> <MB> <buf|nb|both> <logfile> [--xp-capture <media drive:>]\n");
        return 2;
    }
    mb = strtoul(argv[2], &end, 10);
    if (strlen(argv[1]) != 1 || !((argv[1][0] >= 'A' && argv[1][0] <= 'Z') ||
        (argv[1][0] >= 'a' && argv[1][0] <= 'z')) || *end || mb < 1 || mb > 1900 ||
        (strcmp(argv[3], "buf") && strcmp(argv[3], "nb") && strcmp(argv[3], "both"))) {
        fprintf(stderr, "Invalid drive, size (1-1900 MB) or mode\n");
        return 2;
    }
    path[0] = argv[1][0];
    logfile = fopen(argv[4], "a");
    if (logfile == NULL) {
        perror(argv[4]);
        return 2;
    }
    mode = argv[3];
    started = GetTickCount();
    buffer = (unsigned char *)VirtualAlloc(NULL, MIB, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (buffer == NULL) {
        failure("VirtualAlloc", 0, MIB, GetLastError());
        fclose(logfile);
        return 2;
    }
    if (argc == 7) {
        xp_media = argv[6];
        xp_start(path[0]);
    }
    if (strcmp(argv[3], "nb") != 0) {
        result |= run(path, mb * MIB, "buf");
    }
    if (strcmp(argv[3], "buf") != 0) {
        if (xp_drive) {
            xp_unbuffered_start();
        }
        result |= run(path, mb * MIB, "nb");
    }
    if (xp_media != NULL) {
        xp_finish(path[0]);
    }
    if (!VirtualFree(buffer, 0, MEM_RELEASE)) {
        failure("VirtualFree", 0, MIB, GetLastError());
        result = 1;
    }
    fclose(logfile);
    return result;
}
