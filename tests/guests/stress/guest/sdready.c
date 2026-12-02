#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SECONDS 120UL
#define PAIR_MS 2000UL
#define RETRY_MS 250UL
#define TARGET_CHARS 1024

typedef DWORD (WINAPI *WAIT_INSTALLS)(DWORD);

struct sample {
    char letter;
    char target[TARGET_CHARS];
};

struct probe {
    const char *device;
    const char *marker;
    char letter;
    DWORD started;
    DWORD budget;
    DWORD pnp_ms;
    DWORD error;
    const char *failure;
    const char *miss;
};

static DWORD mapping(char letter, char *target)
{
    char name[] = "X:";
    name[0] = letter;
    if (QueryDosDeviceA(name, target, TARGET_CHARS))
        return ERROR_SUCCESS;
    return GetLastError();
}

static int observe(const struct probe *probe, struct sample *sample)
{
    DWORD drives = GetLogicalDrives();
    char letter, after[TARGET_CHARS], path[MAX_PATH], expected[24], data[24];
    DWORD count, length;
    HANDLE file;
    BOOL read_ok;

    length = (DWORD)sprintf(expected, "%s\r\n", probe->device);
    sprintf(path, "X:\\%s", probe->marker);
    for (letter = 'D'; letter <= 'Z'; ++letter) {
        if (!(drives & (1UL << (letter - 'A'))) ||
            mapping(letter, sample->target) != ERROR_SUCCESS)
            continue;
        path[0] = letter;
        file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE |
                           FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (file == INVALID_HANDLE_VALUE)
            continue;
        read_ok = ReadFile(file, data, length + 1, &count, NULL);
        CloseHandle(file);
        if (read_ok && count == length && memcmp(data, expected, length) == 0 &&
            mapping(letter, after) == ERROR_SUCCESS && strcmp(sample->target, after) == 0) {
            sample->letter = letter;
            return 1;
        }
    }
    return 0;
}

static DWORD remaining(const struct probe *probe)
{
    DWORD elapsed = GetTickCount() - probe->started;
    return elapsed < probe->budget ? probe->budget - elapsed : 0;
}

static DWORD wait_for_installs(struct probe *probe, WAIT_INSTALLS wait, DWORD timeout)
{
    DWORD start = GetTickCount();
    DWORD result = wait(timeout);
    probe->error = result == WAIT_FAILED ? GetLastError() : result;
    probe->pnp_ms += GetTickCount() - start;
    return result;
}

static void ready(struct probe *probe, WAIT_INSTALLS wait)
{
    struct sample first, second;
    DWORD left, status, first_at, gap;

    /* ASK is relayed asynchronously, so an idle queue alone proves no arrival. */
    while ((left = remaining(probe)) != 0) {
        status = wait_for_installs(probe, wait, left);
        if (status != WAIT_OBJECT_0) {
            probe->failure = "pnp";
            return;
        }
        if (remaining(probe) > PAIR_MS && observe(probe, &first) && remaining(probe) > PAIR_MS) {
            first_at = GetTickCount();
            gap = 0;
            do {
                Sleep(PAIR_MS - gap);
                gap = GetTickCount() - first_at;
            } while (gap < PAIR_MS);
            if (!remaining(probe))
                break;
            status = wait_for_installs(probe, wait, 0);
            if (status == WAIT_OBJECT_0 && observe(probe, &second) &&
                first.letter == second.letter && strcmp(first.target, second.target) == 0) {
                /* A later stage of the volume install may have queued while we read. */
                status = wait_for_installs(probe, wait, 0);
                if (status == WAIT_OBJECT_0 && remaining(probe)) {
                    probe->letter = second.letter;
                    return;
                }
            }
            if (status == WAIT_FAILED) {
                probe->failure = "pnp";
                return;
            }
        }
        Sleep(RETRY_MS);
    }
    if (wait_for_installs(probe, wait, 0) != WAIT_OBJECT_0) {
        probe->failure = "pnp";
    } else {
        probe->miss = "stable";
        probe->error = WAIT_TIMEOUT;
    }
}

static void gone(struct probe *probe, WAIT_INSTALLS wait)
{
    char target[TARGET_CHARS];

    while (remaining(probe)) {
        probe->error = mapping(probe->letter, target);
        if (probe->error == ERROR_FILE_NOT_FOUND)
            return;
        if (probe->error != ERROR_SUCCESS) {
            probe->failure = "mapping";
            return;
        }
        Sleep(RETRY_MS);
    }
    if (wait_for_installs(probe, wait, 0) != WAIT_OBJECT_0)
        probe->failure = "pnp";
    else
        probe->miss = "unmap";
}

static DWORD WINAPI run_probe(void *arg)
{
    struct probe *probe = arg;
    HMODULE setup;
    WAIT_INSTALLS wait;

    setup = LoadLibraryA("setupapi.dll");
    wait = setup ? (WAIT_INSTALLS)GetProcAddress(setup, "CMP_WaitNoPendingInstallEvents") : NULL;
    if (wait) {
        if (probe->marker != NULL)
            ready(probe, wait);
        else
            gone(probe, wait);
    } else {
        probe->error = GetLastError();
        probe->failure = "setupapi";
    }
    if (setup)
        FreeLibrary(setup);
    return 0;
}

int main(int argc, char **argv)
{
    struct probe probe = {0};
    HANDLE worker;
    DWORD elapsed, status, seconds;

    if (argc != 5 || !*argv[4] || strspn(argv[4], "0123456789") != strlen(argv[4]) ||
        strlen(argv[4]) > 3)
        return 2;
    seconds = (DWORD)atoi(argv[4]);
    if (seconds == 0 || seconds > MAX_SECONDS)
        return 2;
    probe.budget = seconds * 1000;

    if (strcmp(argv[1], "ready") == 0 &&
        strspn(argv[3], "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.") == strlen(argv[3]) &&
        strlen(argv[3]) > 0 && strlen(argv[3]) <= 12) {
        probe.marker = argv[3];
    } else if (strcmp(argv[1], "gone") == 0 &&
               strlen(argv[3]) == 1 && argv[3][0] >= 'D' && argv[3][0] <= 'Z') {
        probe.letter = argv[3][0];
    } else {
        return 2;
    }
    probe.device = argv[2];
    if (!*probe.device || strlen(probe.device) > 16 ||
        strspn(probe.device, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != strlen(probe.device))
        return 2;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe.started = GetTickCount();
    /* Bound the command even if a volume stalls a synchronous file operation. */
    worker = CreateThread(NULL, 0, run_probe, &probe, 0, NULL);
    status = worker ? WaitForSingleObject(worker, probe.budget + 1000) : WAIT_FAILED;
    if (status != WAIT_OBJECT_0) {
        DWORD error = status == WAIT_FAILED ? GetLastError() : status;
        printf("RIG STORAGE %s watchdog elapsed=%lu error=%lu\n",
               probe.device, GetTickCount() - probe.started, error);
        fflush(stdout);
        ExitProcess(2);
    }
    CloseHandle(worker);
    elapsed = GetTickCount() - probe.started;
    if (probe.failure != NULL) {
        printf("RIG STORAGE %s %s pnp=%lu stable=%lu error=%lu\n",
               probe.device, probe.failure, probe.pnp_ms, elapsed - probe.pnp_ms, probe.error);
        return 2;
    }
    if (probe.miss != NULL) {
        printf("STORAGE MISS %s %s pnp=%lu stable=%lu error=%lu\n",
               probe.device, probe.miss, probe.pnp_ms, elapsed - probe.pnp_ms, probe.error);
        return 1;
    }
    if (probe.marker != NULL) {
        printf("READY %s pnp=%lu stable=%lu drive=%c\n",
               probe.device, probe.pnp_ms, elapsed - probe.pnp_ms, probe.letter);
    } else {
        printf("UNMAPPED %s drive=%c elapsed=%lu\n", probe.device, probe.letter, elapsed);
    }
    return 0;
}
