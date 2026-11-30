/* Registry evidence is read before load and after controller removal. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static unsigned char Data[65536];
static DWORD Snapshots, Histories, Errors;

static void values(HKEY key, const char *path, unsigned depth)
{
    DWORD index, n, bytes, type, i;
    LONG status;
    char name[256], child[1024];
    HKEY sub;
    for (index = 0; ; ++index) {
        n = sizeof(name); bytes = sizeof(Data);
        status = RegEnumValueA(key, index, name, &n, NULL, &type, Data, &bytes);
        if (status == ERROR_NO_MORE_ITEMS) break;
        if (status != ERROR_SUCCESS) { ++Errors; break; }
        if (strcmp(name, "Snapshot") && strcmp(name, "History")) continue;
        if (type != REG_BINARY || !bytes) { ++Errors; continue; }
        if (!strcmp(name, "Snapshot")) ++Snapshots; else ++Histories;
        printf("pub=%s/%s type=%lu bytes=%lu data=", path, name, type, bytes);
        for (i = 0; i < bytes; ++i) printf("%02x", Data[i]);
        printf("\n");
    }
    if (depth >= 4) { ++Errors; return; }
    for (index = 0; ; ++index) {
        n = sizeof(name);
        status = RegEnumKeyExA(key, index, name, &n, NULL, NULL, NULL, NULL);
        if (status == ERROR_NO_MORE_ITEMS) break;
        if (status != ERROR_SUCCESS) { ++Errors; break; }
        if (strlen(path) + n + 2 >= sizeof(child)) { ++Errors; continue; }
        strcpy(child, path); strcat(child, "/"); strcat(child, name);
        status = RegOpenKeyExA(key, name, 0, KEY_READ, &sub);
        if (status != ERROR_SUCCESS) { ++Errors; continue; }
        values(sub, child, depth + 1);
        RegCloseKey(sub);
    }
}

int main(int argc, char **argv)
{
    HKEY key;
    LONG status;
    HANDLE file;
    char path[MAX_PATH];
    void *buffer;
    DWORD begin, elapsed, got, reads = 0, errors = 0;

    status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\msi4nt-state",
                           0, KEY_READ, &key);
    printf("state-open=%ld\n", status);
    if (status == ERROR_SUCCESS) {
        values(key, "msi4nt-state", 0);
        RegCloseKey(key);
    } else if (status != ERROR_FILE_NOT_FOUND) ++Errors;
    printf("snapshots=%lu histories=%lu errors=%lu\n", Snapshots, Histories, Errors);
    if (argc < 2 || strcmp(argv[1], "load")) return Errors ? 1 : 0;
    GetSystemDirectoryA(path, sizeof(path));
    lstrcatA(path, "\\ntoskrnl.exe");
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                       OPEN_EXISTING, FILE_FLAG_NO_BUFFERING, NULL);
    buffer = VirtualAlloc(NULL, 4096, MEM_COMMIT, PAGE_READWRITE);
    if (file == INVALID_HANDLE_VALUE || !buffer) {
        printf("load-open-error=%lu\n", GetLastError());
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        if (buffer) VirtualFree(buffer, 0, MEM_RELEASE);
        return 2;
    }
    begin = GetTickCount();
    do {
        SetFilePointer(file, 0, NULL, FILE_BEGIN);
        if (ReadFile(file, buffer, 4096, &got, NULL) && got == 4096)
            ++reads;
        else ++errors;
        elapsed = GetTickCount() - begin;
    } while (elapsed < 60000);
    printf("disk-reads=%lu clock-ms=%lu errors=%lu\n", reads, elapsed, errors);
    CloseHandle(file);
    VirtualFree(buffer, 0, MEM_RELEASE);
    return reads && !errors && !Errors ? 0 : 1;
}
