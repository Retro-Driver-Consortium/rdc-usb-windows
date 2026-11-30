/* Installer boot operations, design record 0002 section 9.8.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <winioctl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rdcu_inst_btm.h"
#include "../bootconv/rdcubio.h"

#define FLOPPY_BYTES 1474560UL
#define REPARSE 0x400u

static const struct {
    unsigned Family;
    const char *Image;
    const char *NtFolder;
} targets[] = {
    { RDCUB_NT31, "RDCUNT31.IMG", "NT31" }, { RDCUB_NT35, "RDCUNT35.IMG", "NT35" },
    { RDCUB_NT35, "RDCUNT35.IMG", "NT35" }, { RDCUB_NT4, "RDCUNT4.IMG", "NT4" },
    { RDCUB_NTX86, "RDCU2K.IMG", NULL }, { RDCUB_NTX86, "RDCUXP.IMG", NULL },
    { RDCUB_NTX86, "RDCU2003.IMG", NULL }, { RDCUB_NTX64, "RDCUX64.IMG", NULL },
    { RDCUB_NTX64, "RDCUX64.IMG", NULL },
    { RDCUB_NT31, "RDCUN31X.IMG", "NT31X" }, { RDCUB_NT35, "RDCUN35X.IMG", "NT35X" },
    { RDCUB_NT35, "RDCUN35X.IMG", "NT35X" }, { RDCUB_NT4, "RDCUNT4X.IMG", "NT4X" }
};

static int setup_path(unsigned target, unsigned role, char path[RDCUB_PATH])
{
    char source[RDCUB_PATH];

    if (!RdcubSourcePath(targets[target].Family, role, source)) return 0;
    if (targets[target].NtFolder) {
        strcpy(path, "BOOT/SETUP-NT/");
        strcat(path, targets[target].NtFolder);
        strcat(path, strrchr(source, '/'));
    } else {
        strcpy(path, source);
    }
    return 1;
}

typedef struct {
    RDCUB_SOURCE Source;
    RDCUB_VIEW Files[RDCUB_MAX_INPUTS];
    RDCUB_VIEW Image;
} BOOT_MEDIA;

static int path_join(char out[MAX_PATH], const char *root, const char *rel)
{
    char *p;
    size_t n = strlen(root);

    if (n < 2 || n + strlen(rel) + 2 > MAX_PATH) return 0;
    strcpy(out, root);
    if (out[n - 1] != '\\') out[n++] = '\\';
    strcpy(out + n, rel);
    for (p = out + n; *p; p++) if (*p == '/') *p = '\\';
    return 1;
}

/* Reject short-name aliases, traversal and redirections in every component. */
static int path_exact(const char *path, int file)
{
    char prefix[MAX_PATH];
    const char *p, *name;
    WIN32_FIND_DATAA data;
    HANDLE find;

    if (strlen(path) < 3 || strlen(path) >= MAX_PATH ||
        path[1] != ':' || path[2] != '\\') return 0;
    if (!path[3]) return !file;
    strcpy(prefix, path);
    for (p = name = path + 3; ; p++) {
        if (*p && *p != '\\') {
            if ((unsigned char)*p < 32 || (unsigned char)*p > 126 ||
                strchr(":/*?\"<>|~", *p)) return 0;
            continue;
        }
        if (p == name || p[-1] == '.' || p[-1] == ' ') return 0;
        prefix[p - path] = '\0';
        find = FindFirstFileA(prefix, &data);
        if (find == INVALID_HANDLE_VALUE) return 0;
        FindClose(find);
        if (strlen(data.cFileName) != (size_t)(p - name) ||
            !inst_eqn(data.cFileName, name, p - name) ||
            (data.dwFileAttributes & REPARSE) ||
            (!!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) !=
             (!!*p || !file))) return 0;
        if (!*p || (!file && !p[1])) return 1;
        prefix[p - path] = '\\';
        name = p + 1;
    }
}

static HANDLE open_file(const char *path)
{
    BY_HANDLE_FILE_INFORMATION info;
    HANDLE h;

    if (!path_exact(path, 1)) return INVALID_HANDLE_VALUE;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE &&
        (!GetFileInformationByHandle(h, &info) || info.nNumberOfLinks != 1 ||
         (info.dwFileAttributes & (REPARSE | FILE_ATTRIBUTE_DIRECTORY)))) {
        CloseHandle(h);
        h = INVALID_HANDLE_VALUE;
    }
    return h;
}

static int read_handle(HANDLE h, DWORD limit, RDCUB_VIEW *view)
{
    DWORD high, size, got;
    unsigned char *data;

    size = GetFileSize(h, &high);
    if (high || !size || size > limit) return 0;
    data = (unsigned char *)malloc(size);
    if (!data) return 0;
    if (!ReadFile(h, data, size, &got, NULL) || got != size) {
        free(data);
        return 0;
    }
    view->Size = size;
    view->Data = data;
    return 1;
}

static int read_path(const char *path, DWORD limit, RDCUB_VIEW *view)
{
    int ok;
    HANDLE h = open_file(path);
    if (h == INVALID_HANDLE_VALUE) return 0;
    ok = read_handle(h, limit, view);
    CloseHandle(h);
    return ok;
}

static int read_rel(const char *root, const char *rel, DWORD limit, RDCUB_VIEW *view)
{
    char path[MAX_PATH];
    return path_join(path, root, rel) && read_path(path, limit, view);
}

/* The sums use a single path spelling (slash separators) and two spaces. */
static int sum_matches(RDCUB_VIEW sums, const char *relative, RDCUB_VIEW file)
{
    char line[MAX_PATH + 67], hex[65], expected[65], rel[MAX_PATH];
    const unsigned char *p;
    size_t n;
    int found = 0;

    inst_sha256(file.Data, file.Size, expected);
    while (sums.Size) {
        p = (const unsigned char *)memchr(sums.Data, '\n', sums.Size);
        n = p ? (size_t)(p - sums.Data) : sums.Size;
        if (!n || n >= sizeof(line) || memchr(sums.Data, 0, n)) return 0;
        memcpy(line, sums.Data, n);
        sums.Data += n + !!p;
        sums.Size -= n + !!p;
        if (line[n - 1] == '\r') n--;
        line[n] = '\0';
        if (inst_sums_parse(line, hex, rel, sizeof(rel)) != 1) return 0;
        if (inst_eq(rel, relative)) {
            if (found || !inst_eq(hex, expected)) return 0;
            found = 1;
        }
    }
    return found;
}

static const char *leaf(const char *path)
{
    return strrchr(path, '/') + 1;
}

static int carried(const char *root, const char *rel)
{
    char path[MAX_PATH];
    return path_join(path, root, rel) && path_exact(path, 1);
}

/* The offer describes the inventory only. Execution verifies sums, catalog
 * membership and the image before opening a destination. */
typedef int (*BOOT_PRESENT)(const char *, const char *);

static unsigned media_targets(const char *root, int medium, int nt, BOOT_PRESENT present)
{
    char rel[RDCUB_PATH];
    unsigned i, role, bits = 0;

    if (!present(root, "SHA256.TXT") || (medium == INST_BOOT_FLOPPY && !nt))
        return 0;
    for (i = 0; i < sizeof(targets) / sizeof(targets[0]); i++) {
        if (!inst_boot_system_allowed(i + 1)) continue;
        for (role = RDCUB_PROVIDER; role <= RDCUB_INF; role++) {
            if (setup_path(i, role, rel) &&
                !present(root, rel)) break;
        }
        if (role <= RDCUB_INF) continue;
        if (medium == INST_BOOT_FLOPPY) {
            strcpy(rel, "BOOT/IMAGES/");
            strcat(rel, targets[i].Image);
            if (!present(root, rel)) continue;
        }
        bits |= 1u << i;
    }
    return bits;
}

unsigned inst_btm_targets(const char *root, int medium, int nt)
{
    return media_targets(root, medium, nt, carried);
}

int inst_btm_offers(const char *root, unsigned family, int nt)
{
    char rel[RDCUB_PATH];
    int offer = 0;

    if (!carried(root, "SHA256.TXT")) return 0;
    if (RdcubSourcePath(family, family <= RDCUB_NT4 ? RDCUB_WORKER : RDCUB_FRONT,
                        rel) && carried(root, rel) &&
        carried(root, "BOOT/CONVERT/SOURCES.TXT")) offer |= 1;
    if (inst_btm_targets(root, INST_BOOT_FOLDER, nt)) offer |= 2;
    return offer;
}

static void hash_line(const INST_BOOT_FRONT *front, const char *path, RDCUB_VIEW data)
{
    char line[MAX_PATH + 70], hex[65];

    inst_sha256(data.Data, data.Size, hex);
    sprintf(line, "  %s  %s\n", hex, path);
    front->Line(line);
}

static int launch(const char *path, char *command, const char *root,
                  int window, int capture, const INST_BOOT_FRONT *front)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    SECURITY_ATTRIBUTES sa;
    HANDLE input = NULL, writeEnd = NULL, readEnd = NULL;
    char text[1024];
    DWORD got, flags = window ? CREATE_NEW_CONSOLE : 0, result = RDCUB_REFUSED;
    BOOL started = FALSE;

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    if (capture) {
        memset(&sa, 0, sizeof(sa));
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;
        if (!CreatePipe(&readEnd, &writeEnd, &sa, 0)) goto done;
        input = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (input == INVALID_HANDLE_VALUE) goto done;
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        si.hStdInput = input;
        si.hStdOutput = si.hStdError = writeEnd;
        flags = 0;
    }
    started = CreateProcessA(path, command, NULL, NULL, capture, flags, NULL,
                             root, &si, &pi);
done:
    if (input && input != INVALID_HANDLE_VALUE) CloseHandle(input);
    if (writeEnd) CloseHandle(writeEnd);
    if (started) {
        CloseHandle(pi.hThread);
        if (readEnd) {
            while (ReadFile(readEnd, text, sizeof(text) - 1, &got, NULL) && got) {
                text[got] = '\0';
                front->Line(text);
            }
        }
        if (WaitForSingleObject(pi.hProcess, INFINITE) == WAIT_OBJECT_0)
            GetExitCodeProcess(pi.hProcess, &result);
        CloseHandle(pi.hProcess);
    } else front->Line("Cannot start the boot converter.\n");
    if (readEnd) CloseHandle(readEnd);
    return (int)result;
}

typedef int (*BOOT_LAUNCH)(const char *, char *, const char *, int, int,
                           const INST_BOOT_FRONT *);

static int converter_start(const char *path, const char *root, unsigned family,
                           const INST_OPTS *o, int window,
                           const INST_BOOT_FRONT *front, BOOT_LAUNCH start)
{
    char command[2 * MAX_PATH + 100];

    /* path_exact rejects quotes; the converter reads the raw command line. */
    sprintf(command, "\"%s\"%s /convert%s%s%s%s /source:\"%s\"", path,
            family == RDCUB_W9X ? " /w9x" : "", o->List ? " /list" : "",
            o->Yes ? " /yes" : "", o->Boot.Controller[0] ? " /controller:" : "",
            o->Boot.Controller, root);
    return start(path, command, root, window, o->List || o->Yes, front);
}

int inst_btm_convert(const char *root, unsigned family, const INST_OPTS *o,
                     int window, const INST_BOOT_FRONT *front)
{
    char relative[RDCUB_PATH], path[MAX_PATH];
    RDCUB_VIEW sums = {0}, file = {0};
    unsigned role = family <= RDCUB_NT4 ? RDCUB_WORKER : RDCUB_FRONT;
    HANDLE h = INVALID_HANDLE_VALUE;
    int result = RDCUB_REFUSED;

    if (!RdcubSourcePath(family, role, relative) ||
        !path_join(path, root, relative) ||
        !read_rel(root, "SHA256.TXT", RDCUB_MAX_IMAGE, &sums) ||
        (h = open_file(path)) == INVALID_HANDLE_VALUE ||
        !read_handle(h, RDCUB_MAX_IMAGE, &file) ||
        !sum_matches(sums, relative, file) ||
        RdcubSourceMachine(NULL, role, file) != RDCUB_X86) {
        front->Line("Cannot verify a boot converter for this Windows.\n");
        goto done;
    }
    hash_line(front, relative, file);
    result = converter_start(path, root, family, o, window, front, launch);
done:
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    free((void *)sums.Data);
    free((void *)file.Data);
    return result;
}

typedef BOOL (WINAPI *BOOT_SIP_HASH)(HANDLE, LPDWORD, BYTE *, DWORD);

typedef struct {
    const char *Root;
    BOOT_SIP_HASH Hash;
} BOOT_SIP;

static HMODULE system_dll(const char *name);

static int sip_member(void *context, const RDCUB_INPUT *input, RDCUB_VIEW tag)
{
    static const char hex[] = "0123456789ABCDEF";
    const BOOT_SIP *sip = (const BOOT_SIP *)context;
    char path[MAX_PATH];
    BYTE digest[20];
    DWORD size = sizeof(digest);
    HANDLE h;
    unsigned i;
    int ok;
    RDCUB_VIEW found = {0};
    RDCUB_HASH hash;

    if (tag.Size != 82 || tag.Data[80] || tag.Data[81] ||
        !path_join(path, sip->Root, input->Path)) return 0;
    h = open_file(path);
    if (h == INVALID_HANDLE_VALUE) return 0;
    ok = sip->Hash(h, &size, digest, 0) && size == sizeof(digest) &&
         SetFilePointer(h, 0, NULL, FILE_BEGIN) == 0 &&
         read_handle(h, input->Size, &found) && found.Size == input->Size;
    if (ok) {
        RdcubSha256(found.Data, found.Size, hash);
        ok = !memcmp(hash, input->Actual, sizeof(hash));
    }
    free((void *)found.Data);
    for (i = 0; ok && i < size; i++) {
        ok = !tag.Data[i * 4 + 1] && !tag.Data[i * 4 + 3] &&
             ((tag.Data[i * 4] & 0xdf) == (hex[digest[i] >> 4] & 0xdf)) &&
             ((tag.Data[i * 4 + 2] & 0xdf) == (hex[digest[i] & 15] & 0xdf));
    }
    CloseHandle(h);
    return ok;
}

static int media_catalog(const char *root, RDCUB_VIEW cat, const RDCUB_SOURCE *source)
{
    HMODULE dll;
    BOOT_SIP sip;
    int ok;

    if (RdcubCatalogDigests(cat, source)) return 1;
    if (source->Family != RDCUB_NTX64) return 0;
    dll = system_dll("wintrust.dll");
    if (!dll) return 0;
    sip.Root = root;
    sip.Hash = (BOOT_SIP_HASH)GetProcAddress(dll, "CryptCATAdminCalcHashFromFileHandle");
    ok = sip.Hash && RdcubCatalogMembers(cat, source, sip_member, &sip);
    FreeLibrary(dll);
    return ok;
}

static int read_media(const char *root, const INST_BOOT *b, BOOT_MEDIA *media)
{
    unsigned family = targets[b->System - 1].Family;
    RDCUB_VIEW sums = {0}, cat = {0};
    char path[RDCUB_PATH];
    unsigned i, role;
    int ok = 0;

    if (!read_rel(root, "SHA256.TXT", RDCUB_MAX_IMAGE, &sums)) return 0;
    media->Source.Family = family;
    for (role = RDCUB_PROVIDER; role <= RDCUB_INF; role++) {
        RDCUB_INPUT *input;
        RDCUB_VIEW *view;
        int width;

        if (!setup_path(b->System - 1, role, path)) continue;
        i = media->Source.Count++;
        input = &media->Source.Input[i];
        view = &media->Files[i];
        input->Role = role;
        strcpy(input->Path, path);
        if (!read_rel(root, path, FLOPPY_BYTES, view) ||
            !sum_matches(sums, path, *view)) goto done;
        input->Size = (RDCUB_U32)view->Size;
        RdcubSha256(view->Data, view->Size, input->Actual);
        width = RdcubSourceMachine(NULL, role, *view);
        if (width < 0 || (width && width !=
            (family == RDCUB_NTX64 ? RDCUB_AMD64 : RDCUB_X86))) goto done;
        input->Machine = (unsigned)width;
        if (role == RDCUB_CAT) cat = *view;
        if ((role == RDCUB_INF || role == RDCUB_OEM) &&
            !RdcubCatalogReference(*view, family, role)) goto done;
    }
    if (!media_catalog(root, cat, &media->Source)) goto done;
    if (b->Medium == INST_BOOT_FLOPPY) {
        strcpy(path, "BOOT/IMAGES/");
        strcat(path, targets[b->System - 1].Image);
        if (!read_rel(root, path, FLOPPY_BYTES, &media->Image) ||
            media->Image.Size != FLOPPY_BYTES ||
            !sum_matches(sums, path, media->Image)) goto done;
    }
    ok = 1;
done:
    free((void *)sums.Data);
    return ok;
}

static int below(const char *a, const char *b)
{
    size_t n = strlen(b);
    if (n && b[n - 1] == '\\') n--;
    return n && strlen(a) >= n && inst_eqn(a, b, n) &&
           (!a[n] || a[n] == '\\');
}

static int destination_root(const char *dst, char drive[4])
{
    char windows[MAX_PATH];
    UINT n = GetWindowsDirectoryA(windows, sizeof(windows));

    if (!n || n >= sizeof(windows) || strlen(dst) < 3 ||
        inst_eqn(dst, windows, 2)) return 0;
    memcpy(drive, dst, 3);
    drive[3] = '\0';
    return GetDriveTypeA(drive) == DRIVE_REMOVABLE;
}

static int empty_folder(const char *dst)
{
    char path[MAX_PATH];
    WIN32_FIND_DATAA data;
    HANDLE h;
    int empty = 0;

    if (!path_exact(dst, 0) || !path_join(path, dst, "*")) return 0;
    h = FindFirstFileA(path, &data);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
    do {
        if (strcmp(data.cFileName, ".") && strcmp(data.cFileName, "..")) break;
    } while (FindNextFileA(h, &data));
    if ((!strcmp(data.cFileName, ".") || !strcmp(data.cFileName, "..")) &&
        GetLastError() == ERROR_NO_MORE_FILES) empty = 1;
    FindClose(h);
    return empty;
}

typedef struct {
    DWORD Serial, MaxName, Flags;
    char Label[MAX_PATH], Fs[MAX_PATH];
} VOLUME_ID;

static int folder_volume(const char *dst, VOLUME_ID *id)
{
    char drive[4];

    memset(id, 0, sizeof(*id));
    return destination_root(dst, drive) &&
           GetVolumeInformationA(drive, id->Label, sizeof(id->Label), &id->Serial,
                                 &id->MaxName, &id->Flags, id->Fs, sizeof(id->Fs));
}

static int folder_id(const char *root, const char *dst, VOLUME_ID *id, DWORD needed)
{
    char drive[4];
    DWORD sectors, bytes, freeClusters, clusters;

    return destination_root(dst, drive) && !below(root, dst) && !below(dst, root) &&
           empty_folder(dst) && folder_volume(dst, id) &&
           GetDiskFreeSpaceA(drive, &sectors, &bytes, &freeClusters, &clusters) &&
           sectors && bytes && needed / bytes / sectors < freeClusters;
}

static int write_new(const char *path, RDCUB_VIEW data, int *created)
{
    DWORD wrote;
    int ok;
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    *created = 1;
    ok = WriteFile(h, data.Data, (DWORD)data.Size, &wrote, NULL) &&
         wrote == data.Size && FlushFileBuffers(h);
    if (!CloseHandle(h)) ok = 0;
    return ok;
}

static int file_matches(const char *path, RDCUB_VIEW want)
{
    RDCUB_VIEW found = {0};
    int ok = read_path(path, (DWORD)want.Size, &found) &&
             found.Size == want.Size && !memcmp(found.Data, want.Data, want.Size);
    free((void *)found.Data);
    return ok;
}

typedef struct {
    const char *Path;
    VOLUME_ID Id;
} FOLDER_TARGET;

typedef int (*FOLDER_MEMBER)(const FOLDER_TARGET *, const char *, RDCUB_VIEW, int *);

static int folder_put(const FOLDER_TARGET *dst, const char *name, RDCUB_VIEW file, int *made)
{
    VOLUME_ID after;
    char path[MAX_PATH];

    return folder_volume(dst->Path, &after) && !memcmp(&dst->Id, &after, sizeof(after)) &&
           path_exact(dst->Path, 0) && path_join(path, dst->Path, name) &&
           write_new(path, file, made) && file_matches(path, file);
}

static int folder_remove(const FOLDER_TARGET *dst, const char *name, RDCUB_VIEW file, int *made)
{
    VOLUME_ID after;
    char path[MAX_PATH];
    (void)made;

    return folder_volume(dst->Path, &after) && !memcmp(&dst->Id, &after, sizeof(after)) &&
           path_join(path, dst->Path, name) && file_matches(path, file) && DeleteFileA(path);
}

static int folder_members(const FOLDER_TARGET *dst, const BOOT_MEDIA *m,
                          FOLDER_MEMBER copy, FOLDER_MEMBER undo)
{
    unsigned i, created = 0;
    int made, leftover = 0;

    for (i = 0; i < m->Source.Count; i++) {
        made = 0;
        if (!copy(dst, leaf(m->Source.Input[i].Path), m->Files[i], &made)) {
            if (made) created = i + 1;
            break;
        }
        created = i + 1;
    }
    if (i == m->Source.Count) return RDCUB_OK;
    while (created) {
        i = --created;
        if (!undo(dst, leaf(m->Source.Input[i].Path), m->Files[i], NULL)) leftover = 1;
    }
    return leftover ? RDCUB_RECOVERY : RDCUB_ROLLED_BACK;
}

static int folder_copy(const char *root, const INST_OPTS *o, const BOOT_MEDIA *m,
                       const INST_BOOT_FRONT *front)
{
    const char *dst = o->Boot.Destination;
    char line[MAX_PATH + 180];
    FOLDER_TARGET target;
    VOLUME_ID after;
    DWORD needed = 0;
    unsigned i;
    int result;

    target.Path = dst;

    for (i = 0; i < m->Source.Count; i++) needed += (DWORD)m->Files[i].Size + 32768;
    if (!folder_id(root, dst, &target.Id, needed)) {
        front->Line("Choose an existing, empty folder on a removable stick with enough space.\n");
        return RDCUB_REFUSED;
    }
    sprintf(line, "Copy Setup files to %s (volume %08lX, %s).\n", dst,
            (unsigned long)target.Id.Serial, target.Id.Label);
    front->Line(line);
    front->Line("TXTSETUP.OEM must be at the root of the medium Setup reads. "
                "This copy may require a physical or virtual floppy for Setup.\n");
    if (o->List) return RDCUB_OK;
    strcat(line, "Copy these Setup files? [y/N]");
    if (!o->Yes && !front->Confirm(line)) return RDCUB_DECLINED;
    if (!folder_id(root, dst, &after, needed) || memcmp(&target.Id, &after, sizeof(after))) {
        front->Line("The destination changed before copying.\n");
        return RDCUB_REFUSED;
    }
    result = folder_members(&target, m, folder_put, folder_remove);
    front->Line(result == RDCUB_OK ? "Setup files copied and read back successfully.\n" :
                result == RDCUB_RECOVERY ? "Copy failed. Some output may remain on the stick.\n"
                                         : "Copy failed. Verified output from this run was removed.\n");
    return result;
}

#ifndef IOCTL_DISK_CHECK_VERIFY
#define IOCTL_DISK_CHECK_VERIFY CTL_CODE(IOCTL_DISK_BASE, 0x0200, METHOD_BUFFERED, FILE_READ_ACCESS)
#endif

static int floppy_id(HANDLE h, DWORD *change)
{
    DISK_GEOMETRY g;
    DWORD n;

    return DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_GEOMETRY, NULL, 0,
                           &g, sizeof(g), &n, NULL) && n == sizeof(g) &&
           g.MediaType == F3_1Pt44_512 && g.Cylinders.HighPart == 0 &&
           g.Cylinders.LowPart == 80 && g.TracksPerCylinder == 2 &&
           g.SectorsPerTrack == 18 && g.BytesPerSector == 512 &&
           DeviceIoControl(h, IOCTL_DISK_CHECK_VERIFY, NULL, 0, change,
                           sizeof(*change), &n, NULL) && n == sizeof(*change);
}

static int floppy_read(HANDLE h, unsigned char *bytes)
{
    DWORD got;
    return SetFilePointer(h, 0, NULL, FILE_BEGIN) == 0 &&
           ReadFile(h, bytes, FLOPPY_BYTES, &got, NULL) && got == FLOPPY_BYTES;
}

static int floppy_write(const INST_OPTS *o, RDCUB_VIEW image, int nt,
                        const INST_BOOT_FRONT *front)
{
    const char *dst = o->Boot.Destination;
    char drive[4], device[] = "\\\\.\\A:", line[200];
    HANDLE h = INVALID_HANDLE_VALUE;
    DWORD change, after, n;
    RDCUB_HASH beforeHash, afterHash;
    unsigned char *bytes = NULL;
    int result = RDCUB_REFUSED;

    if (!nt || strlen(dst) != 3 || !destination_root(dst, drive)) goto done;
    device[4] = drive[0];
    h = CreateFileA(device, GENERIC_READ | (o->List ? 0 : GENERIC_WRITE),
                    FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    bytes = (unsigned char *)malloc(FLOPPY_BYTES);
    if (h == INVALID_HANDLE_VALUE || !bytes || !floppy_id(h, &change) ||
        !floppy_read(h, bytes)) goto done;
    RdcubSha256(bytes, FLOPPY_BYTES, beforeHash);
    sprintf(line, "%s is a 1.44 MB floppy (media change count %lu). "
            "Writing the image overwrites the entire floppy.\n", drive,
            (unsigned long)change);
    front->Line(line);
    if (o->List) {
        result = RDCUB_OK;
        goto done;
    }
    if (!DeviceIoControl(h, IOCTL_DISK_IS_WRITABLE, NULL, 0, NULL, 0, &n, NULL))
        goto done;
    strcat(line, "Overwrite this floppy? [y/N]");
    if (!o->Yes && !front->Confirm(line)) {
        result = RDCUB_DECLINED;
        goto done;
    }
    if (!DeviceIoControl(h, FSCTL_LOCK_VOLUME, NULL, 0, NULL, 0, &n, NULL) ||
        !DeviceIoControl(h, FSCTL_DISMOUNT_VOLUME, NULL, 0, NULL, 0, &n, NULL) ||
        !floppy_id(h, &after) || after != change || !floppy_read(h, bytes)) goto done;
    RdcubSha256(bytes, FLOPPY_BYTES, afterHash);
    if (memcmp(beforeHash, afterHash, sizeof(beforeHash)) ||
        SetFilePointer(h, 0, NULL, FILE_BEGIN) != 0) goto done;
    result = RDCUB_RECOVERY;
    if (!WriteFile(h, image.Data, FLOPPY_BYTES, &n, NULL) || n != FLOPPY_BYTES ||
        !FlushFileBuffers(h) || !floppy_read(h, bytes) ||
        memcmp(bytes, image.Data, FLOPPY_BYTES) ||
        !floppy_id(h, &after) || after != change) goto done;
    result = RDCUB_OK;
    front->Line("The floppy was written and read back successfully.\n");
done:
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    free(bytes);
    if (result == RDCUB_REFUSED) front->Line("Cannot verify or lock an unchanged 1.44 MB floppy.\n");
    if (result == RDCUB_RECOVERY) front->Line("Floppy write failed. The disk may be incomplete.\n");
    return result;
}

/* The ready image supplies the BPB and the non-bootable sector. Use
 * the same FAT12 layout as the package builder (2880 sectors of 512). */
#define FAT_BYTES (9 * 512)
#define FAT_ROOT (19 * 512)
#define FAT_DATA (33 * 512)

static unsigned get16(const unsigned char *p)
{
    return p[0] | (p[1] << 8);
}

static void put16(unsigned char *p, unsigned value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
}

static unsigned get_fat(const unsigned char *fat, unsigned cluster)
{
    unsigned word = get16(fat + cluster + cluster / 2);
    return cluster & 1 ? word >> 4 : word & 0xfff;
}

static void put_fat(unsigned char *fat, unsigned cluster, unsigned next)
{
    unsigned char *at = fat + cluster + cluster / 2;
    unsigned word = get16(at);

    put16(at, cluster & 1 ? (word & 0xf) | (next << 4) : (word & 0xf000) | next);
}

static void fat_name(unsigned char out[11], const char *name)
{
    const char *dot = strchr(name, '.');
    size_t n = dot - name;

    memset(out, ' ', 11);
    memcpy(out, name, n);
    memcpy(out + 8, dot + 1, strlen(dot + 1));
}

static int floppy_check(const BOOT_MEDIA *m)
{
    const unsigned char *image = m->Image.Data;
    const unsigned char *fat, *entry;
    unsigned char name[11], used[2849];
    unsigned i, j, cluster, next, bits = 0;
    size_t left, n;
    int label = 0;

    if (!image || m->Image.Size != FLOPPY_BYTES || get16(image + 11) != 512 ||
        image[13] != 1 || get16(image + 14) != 1 || image[16] != 2 ||
        get16(image + 17) != 224 || get16(image + 19) != 2880 ||
        image[21] != 0xf0 || get16(image + 22) != 9 ||
        get16(image + 24) != 18 || get16(image + 26) != 2 ||
        get16(image + 510) != 0xaa55) return 0;
    fat = image + 512;
    if (memcmp(fat, fat + FAT_BYTES, FAT_BYTES) ||
        get_fat(fat, 0) != 0xff0 || get_fat(fat, 1) != 0xfff) return 0;
    memset(used, 0, sizeof(used));
    for (i = 0; i < 224; i++) {
        entry = image + FAT_ROOT + 32 * i;
        if (!entry[0]) break;
        if (entry[11] == 8 && !label++) continue;
        if (entry[11] != 0x20) return 0;
        for (j = 0; j < m->Source.Count; j++) {
            fat_name(name, leaf(m->Source.Input[j].Path));
            if (!memcmp(name, entry, sizeof(name))) break;
        }
        if (j == m->Source.Count || (bits & (1u << j))) return 0;
        bits |= 1u << j;
        left = m->Files[j].Size;
        if (left != get16(entry + 28) + (get16(entry + 30) * 65536UL)) return 0;
        cluster = get16(entry + 26);
        while (left) {
            if (cluster < 2 || cluster >= sizeof(used) || used[cluster]) return 0;
            used[cluster] = 1;
            n = left < 512 ? left : 512;
            if (memcmp(image + FAT_DATA + (cluster - 2) * 512UL,
                       m->Files[j].Data + m->Files[j].Size - left, n)) return 0;
            left -= n;
            next = get_fat(fat, cluster);
            if (!left && next < 0xff8) return 0;
            cluster = next;
        }
    }
    for (i = 2; i < sizeof(used); i++)
        if (!!used[i] != !!get_fat(fat, i)) return 0;
    return bits == (1u << m->Source.Count) - 1;
}

static int floppy_assemble(BOOT_MEDIA *m)
{
    unsigned char *image = (unsigned char *)calloc(1, FLOPPY_BYTES);
    unsigned cluster = 2, i, n, k;
    unsigned char *entry;
    RDCUB_VIEW previous = m->Image;

    if (!image) return 0;
    memcpy(image, previous.Data, 512);
    put_fat(image + 512, 0, 0xff0);
    put_fat(image + 512, 1, 0xfff);
    for (i = 0; i < m->Source.Count; i++) {
        n = (unsigned)((m->Files[i].Size + 511) / 512);
        if (!n || cluster + n > 2849) {
            free(image);
            return 0;
        }
        entry = image + FAT_ROOT + i * 32;
        fat_name(entry, leaf(m->Source.Input[i].Path));
        entry[11] = 0x20;
        put16(entry + 24, 0x21);
        put16(entry + 26, cluster);
        put16(entry + 28, (unsigned)m->Files[i].Size);
        put16(entry + 30, (unsigned)(m->Files[i].Size >> 16));
        memcpy(image + FAT_DATA + (cluster - 2) * 512UL,
               m->Files[i].Data, m->Files[i].Size);
        for (k = 0; k < n; k++, cluster++)
            put_fat(image + 512, cluster, k + 1 == n ? 0xfff : cluster + 1);
    }
    memcpy(image + 512 + FAT_BYTES, image + 512, FAT_BYTES);
    m->Image.Data = image;
    if (floppy_check(m)) {
        free((void *)previous.Data);
        return 1;
    }
    free(image);
    m->Image = previous;
    return 0;
}

typedef DWORD (WINAPI *BOOT_EXPAND)(LPCSTR, LPCSTR, PUINT);
typedef DWORD (WINAPI *BOOT_VERSION_SIZE)(LPCSTR, LPDWORD);
typedef BOOL (WINAPI *BOOT_VERSION)(LPCSTR, DWORD, DWORD, LPVOID);
typedef BOOL (WINAPI *BOOT_VERSION_QUERY)(const void *, LPCSTR, LPVOID *, PUINT);

static HMODULE system_dll(const char *name)
{
    char system[MAX_PATH], path[MAX_PATH];
    UINT n = GetSystemDirectoryA(system, sizeof(system));

    if (!n || n >= sizeof(system) || !path_join(path, system, name)) return NULL;
    return LoadLibraryA(path);
}

static int cd_version(HMODULE dll, const char *path, int target)
{
    BOOT_VERSION_SIZE size = (BOOT_VERSION_SIZE)GetProcAddress(dll, "GetFileVersionInfoSizeA");
    BOOT_VERSION version = (BOOT_VERSION)GetProcAddress(dll, "GetFileVersionInfoA");
    BOOT_VERSION_QUERY query = (BOOT_VERSION_QUERY)GetProcAddress(dll, "VerQueryValueA");
    DWORD n, unused;
    void *buffer;
    VS_FIXEDFILEINFO *found;
    UINT bytes;
    int ok;

    if (!size || !version || !query) return 0;
    n = size(path, &unused);
    if (!n || n > 65536) return 0;
    buffer = malloc(n);
    if (!buffer) return 0;
    ok = version(path, 0, n, buffer) &&
         query(buffer, "\\", (void **)&found, &bytes) &&
         bytes >= sizeof(*found) && found->dwSignature == 0xfeef04bdUL &&
         found->dwFileVersionMS == (0x50000UL | (unsigned)(target - 5));
    free(buffer);
    return ok;
}

/* The embedded template is immutable. Insert exactly one catalog row
 * after the known INF line of each option, in newly allocated bytes. */
static RDCUB_VIEW oem_resource(void)
{
    HRSRC res = FindResourceA(NULL, MAKEINTRESOURCEA(IDR_BOOT_OEM), RT_RCDATA);
    HGLOBAL loaded;
    RDCUB_VIEW view = {0};

    if (res && (loaded = LoadResource(NULL, res)) != NULL) {
        view.Data = (const unsigned char *)LockResource(loaded);
        view.Size = SizeofResource(NULL, res);
    }
    return view;
}

static int full_oem(RDCUB_VIEW resource, RDCUB_VIEW *out)
{
    static const char inf[] = "inf    = d1, rdcuxhci.inf\r\n";
    static const char catalog[] = "catalog = d1, rdcuxhci.cat\r\n";
    const char *head, *tail;
    char *text, *next;
    size_t size = resource.Size;
    unsigned count = 0;

    if (!resource.Data || !size || size > 32768 ||
        memchr(resource.Data, '\0', size)) return 0;
    text = (char *)malloc(size + 2 * sizeof(catalog) + 1);
    if (!text) return 0;
    memcpy(text, resource.Data, size);
    text[size] = '\0';
    if (!strstr(text, "[Defaults]\r\nscsi = RDCUXW2K\r\n") ||
        !strstr(text, "\r\nd2 = ") ||
        !strstr(text, "[Files.scsi.RDCUXHCI]\r\n") ||
        !strstr(text, "[Files.scsi.RDCUXW2K]\r\n") ||
        strstr(text, "\r\ncatalog")) goto bad;
    head = text;
    while ((tail = strstr(head, inf)) != NULL) {
        if (++count > 2 || tail == text || tail[-1] != '\n') goto bad;
        next = (char *)tail + sizeof(inf) - 1;
        memmove(next + sizeof(catalog) - 1, next, strlen(next) + 1);
        memcpy(next, catalog, sizeof(catalog) - 1);
        head = next + sizeof(catalog) - 1;
    }
    if (count != 2) goto bad;
    out->Data = (unsigned char *)text;
    out->Size = strlen(text);
    return 1;
bad:
    free(text);
    return 0;
}

/* CDF entry points are optional. The output is unsigned and checked
 * against the same whole-file bindings used by the ready catalogs. */
typedef void *(WINAPI *BOOT_CAT_OPEN)(LPWSTR, FARPROC);
typedef BOOL (WINAPI *BOOT_CAT_CLOSE)(void *);
typedef LPWSTR (WINAPI *BOOT_CAT_NEXT)(void *, LPWSTR, FARPROC, void **, BOOL, void *);
typedef void *(WINAPI *BOOT_CAT_ATTR)(void *, LPWSTR, void *, void *, FARPROC);

static int catalog_exports(HMODULE dll)
{
    return dll && GetProcAddress(dll, "CryptCATCDFOpen") &&
           GetProcAddress(dll, "CryptCATCDFClose") &&
           GetProcAddress(dll, "CryptCATCDFEnumMembersByCDFTagEx") &&
           GetProcAddress(dll, "CryptCATCDFEnumAttributesWithCDFTag");
}

int inst_btm_full_available(void)
{
    HMODULE crypt = system_dll("wintrust.dll");
    HMODULE setup = system_dll("setupapi.dll");
    HMODULE version = system_dll("version.dll");
    int ok = catalog_exports(crypt) && setup && version &&
             GetProcAddress(setup, "SetupDecompressOrCopyFileA") &&
             GetProcAddress(version, "GetFileVersionInfoSizeA") &&
             GetProcAddress(version, "GetFileVersionInfoA") &&
             GetProcAddress(version, "VerQueryValueA");

    if (version) FreeLibrary(version);
    if (setup) FreeLibrary(setup);
    if (crypt) FreeLibrary(crypt);
    return ok;
}

static int local_catalog(const char *stage, BOOT_MEDIA *m, unsigned cat)
{
    char cdf[4096], path[MAX_PATH], output[MAX_PATH], hex[65];
    WCHAR wide[MAX_PATH];
    unsigned i, used, count = 0;
    int made = 0, ok = 0;
    HMODULE dll = system_dll("wintrust.dll");
    BOOT_CAT_OPEN open;
    BOOT_CAT_CLOSE close;
    BOOT_CAT_NEXT next;
    BOOT_CAT_ATTR attr;
    RDCUB_VIEW view, catalog = {0};
    void *handle, *member = NULL;
    LPWSTR tag = NULL;

    if (!dll) return 0;
    open = (BOOT_CAT_OPEN)GetProcAddress(dll, "CryptCATCDFOpen");
    close = (BOOT_CAT_CLOSE)GetProcAddress(dll, "CryptCATCDFClose");
    next = (BOOT_CAT_NEXT)GetProcAddress(dll, "CryptCATCDFEnumMembersByCDFTagEx");
    attr = (BOOT_CAT_ATTR)GetProcAddress(dll, "CryptCATCDFEnumAttributesWithCDFTag");
    if (!open || !close || !next || !attr ||
        !path_join(output, stage, "RDCUXHCI.CAT")) goto done;
    used = sprintf(cdf, "[CatalogHeader]\r\nName=%s\r\n"
                   "PublicVersion=0x00000001\r\nEncodingType=0x00010001\r\n"
                   "[CatalogFiles]\r\n", output);
    for (i = 0; i < m->Source.Count; i++) {
        const char *name;
        if (i == cat) continue;
        name = leaf(m->Source.Input[i].Path);
        if (!path_join(path, stage, name) || sizeof(cdf) - used < MAX_PATH + 160)
            goto done;
        inst_sha256(m->Files[i].Data, m->Files[i].Size, hex);
        used += sprintf(cdf + used, "<HASH>%s=%s\r\n"
                        "<HASH>%sATTR1=0x10010001:RdcSha256:%s:%s\r\n",
                        name, path, name, name, hex);
    }
    view.Data = (const unsigned char *)cdf;
    view.Size = used;
    if (!path_join(path, stage, "RDCU.CDF") || !write_new(path, view, &made)) goto done;
    for (i = 0; i <= strlen(path); i++) wide[i] = (unsigned char)path[i];
    handle = open(wide, NULL);
    if (!handle) goto done;
    while (count < m->Source.Count && (tag = next(handle, tag, NULL, &member, FALSE, NULL))) {
        void *field = attr(handle, tag, member, NULL, NULL);
        if (!field || attr(handle, tag, member, field, NULL)) break;
        count++;
    }
    if (close(handle) && count == m->Source.Count - 1 &&
        read_path(output, FLOPPY_BYTES, &catalog) &&
        RdcubCatalogDigests(catalog, &m->Source)) {
        free((void *)m->Files[cat].Data);
        m->Files[cat] = catalog;
        m->Source.Input[cat].Size = (RDCUB_U32)catalog.Size;
        RdcubSha256(catalog.Data, catalog.Size, m->Source.Input[cat].Actual);
        ok = 1;
    } else {
        free((void *)catalog.Data);
    }
done:
    FreeLibrary(dll);
    return ok;
}

static const char *const cdFiles[] = {
    "USBD.SY_", "HIDCLASS.SY_", "HIDPARSE.SY_", "USBSTOR.SY_"
};
static const char *const sysFiles[] = {
    "USBD.SYS", "HIDCLASS.SYS", "HIDPARSE.SYS", "USBSTOR.SYS"
};

typedef struct {
    char Stage[MAX_PATH];
    HMODULE Version;
    BOOT_EXPAND Expand;
} BOOT_STAGE;

typedef int (*BOOT_CD_READ)(void *, const INST_BOOT *, unsigned, RDCUB_VIEW *);
typedef int (*BOOT_CATALOG)(void *, BOOT_MEDIA *, unsigned);

/* Assembly owns the resulting bytes. It cannot open the destination. */
static int full_assemble(const INST_BOOT *boot, BOOT_MEDIA *m, RDCUB_VIEW resource,
                         BOOT_CD_READ readCd, BOOT_CATALOG catalog, void *ctx)
{
    unsigned i, cat = m->Source.Count;
    RDCUB_VIEW oem = {0};

    if (!full_oem(resource, &oem)) return 0;
    for (i = 0; i < m->Source.Count; i++) {
        RDCUB_INPUT *input = &m->Source.Input[i];
        if (input->Role == RDCUB_CAT) cat = i;
        if (input->Role == RDCUB_OEM) {
            free((void *)m->Files[i].Data);
            m->Files[i] = oem;
            oem.Data = NULL;
            input->Size = (RDCUB_U32)m->Files[i].Size;
            RdcubSha256(m->Files[i].Data, m->Files[i].Size, input->Actual);
        }
    }
    if (oem.Data || cat == m->Source.Count ||
        m->Source.Count + sizeof(cdFiles) / sizeof(cdFiles[0]) > RDCUB_MAX_INPUTS) {
        free((void *)oem.Data);
        return 0;
    }
    for (i = 0; i < sizeof(cdFiles) / sizeof(cdFiles[0]); i++) {
        unsigned index = m->Source.Count++;
        RDCUB_INPUT *input = &m->Source.Input[index];
        RDCUB_VIEW *file = &m->Files[index];

        input->Role = RDCUB_TAG;
        strcpy(input->Path, "CD/");
        strcat(input->Path, cdFiles[i]);
        if (!readCd(ctx, boot, i, file)) return 0;
        input->Size = (RDCUB_U32)file->Size;
        input->Machine = RDCUB_X86;
        RdcubSha256(file->Data, file->Size, input->Actual);
    }
    return catalog(ctx, m, cat) &&
           (boot->Medium != INST_BOOT_FLOPPY || floppy_assemble(m));
}

static int stage_cd(void *ctx, const INST_BOOT *boot, unsigned i, RDCUB_VIEW *file)
{
    BOOT_STAGE *stage = (BOOT_STAGE *)ctx;
    char path[MAX_PATH], unpacked[MAX_PATH];
    RDCUB_VIEW expanded = {0};
    int made, ok;

    ok = read_rel(boot->Cd, cdFiles[i], FLOPPY_BYTES, file) &&
         path_join(path, stage->Stage, cdFiles[i]) && write_new(path, *file, &made) &&
         path_join(unpacked, stage->Stage, sysFiles[i]) &&
         stage->Expand(path, unpacked, NULL) == ERROR_SUCCESS &&
         read_path(unpacked, RDCUB_MAX_IMAGE, &expanded) &&
         RdcubSourceMachine(NULL, RDCUB_XHC, expanded) == RDCUB_X86 &&
         cd_version(stage->Version, unpacked, boot->System);
    free((void *)expanded.Data);
    return ok;
}

static int stage_catalog(void *ctx, BOOT_MEDIA *m, unsigned cat)
{
    BOOT_STAGE *stage = (BOOT_STAGE *)ctx;
    char path[MAX_PATH];
    unsigned i;
    int made;

    for (i = 0; i < m->Source.Count; i++) {
        const RDCUB_INPUT *input = &m->Source.Input[i];
        if (i == cat || inst_starts(input->Path, "CD/")) continue;
        if (!path_join(path, stage->Stage, leaf(input->Path)) ||
            !write_new(path, m->Files[i], &made)) return 0;
    }
    return local_catalog(stage->Stage, m, cat);
}

static int full_media(const INST_BOOT *boot, BOOT_MEDIA *m)
{
    char temp[MAX_PATH], dir[9], path[MAX_PATH];
    HMODULE setup;
    BOOT_STAGE stage;
    unsigned i;
    int ok;
    DWORD n;

    n = GetTempPathA(sizeof(temp), temp);
    if (!n || n >= sizeof(temp) || temp[n - 1] != '\\') return 0;
    sprintf(dir, "%08lX", (unsigned long)(GetTickCount() ^ GetCurrentProcessId()));
    if (!path_exact(temp, 0) || strpbrk(temp, ";[]=") ||
        !path_join(stage.Stage, temp, dir) || below(stage.Stage, boot->Destination) ||
        !CreateDirectoryA(stage.Stage, NULL)) return 0;
    setup = system_dll("setupapi.dll");
    stage.Version = system_dll("version.dll");
    stage.Expand = setup ? (BOOT_EXPAND)GetProcAddress(setup, "SetupDecompressOrCopyFileA") : NULL;
    ok = stage.Expand && stage.Version &&
         full_assemble(boot, m, oem_resource(), stage_cd, stage_catalog, &stage);
    for (i = 0; i < m->Source.Count; i++)
        if (path_join(path, stage.Stage, leaf(m->Source.Input[i].Path))) DeleteFileA(path);
    for (i = 0; i < sizeof(sysFiles) / sizeof(sysFiles[0]); i++)
        if (path_join(path, stage.Stage, sysFiles[i])) DeleteFileA(path);
    if (path_join(path, stage.Stage, "RDCU.CDF")) DeleteFileA(path);
    RemoveDirectoryA(stage.Stage);
    if (setup) FreeLibrary(setup);
    if (stage.Version) FreeLibrary(stage.Version);
    return ok;
}

int inst_btm_disk(const char *root, const INST_OPTS *o, int nt,
                  const INST_BOOT_FRONT *front)
{
    BOOT_MEDIA m;
    unsigned i;
    int result = RDCUB_REFUSED;

    memset(&m, 0, sizeof(m));
    if (o->Boot.System < 1 || o->Boot.System > (int)(sizeof(targets) / sizeof(targets[0])) ||
        (o->Boot.Medium != INST_BOOT_FOLDER && o->Boot.Medium != INST_BOOT_FLOPPY) ||
        inst_boot_inputs(&o->Boot) != NULL) return RDCUB_SYNTAX;
    if (o->Boot.Medium == INST_BOOT_FLOPPY && !nt) {
        front->Line("Floppy writing requires Windows NT. Choose a folder on a stick.\n");
        return RDCUB_REFUSED;
    }
    if (o->Boot.Cd[0] && !inst_btm_full_available()) {
        front->Line("Full x86 media require the Windows catalog, Setup and version APIs.\n");
        return RDCUB_REFUSED;
    }
    if (!read_media(root, &o->Boot, &m) ||
        (m.Image.Data && !floppy_check(&m))) {
        front->Line("Cannot verify the selected Setup files, catalog or image.\n");
    } else if (o->Boot.Cd[0] && !full_media(&o->Boot, &m)) {
        front->Line("Cannot assemble full x86 media. Check the OEM resource, matching CD files, "
                    "catalog routines and floppy capacity.\n");
    } else {
        front->Line("Create a Setup driver disk for ");
        front->Line(inst_boot_systems[o->Boot.System - 1]);
        front->Line(".\n");
        if (m.Source.Family == RDCUB_NTX86 && !o->Boot.Cd[0]) front->Line("This ready disk supplies the controller only.\n");
        if (m.Source.Family <= RDCUB_NT4) front->Line("For Setup onto USB, add the matching NT CD's "
                                                     "DISK.SYS as RDCUDISK.SYS to a local copy.\n");
        for (i = 0; i < m.Source.Count; i++)
            hash_line(front, m.Source.Input[i].Path, m.Files[i]);
        if (m.Image.Data) hash_line(front, targets[o->Boot.System - 1].Image, m.Image);
        front->Line("Catalog membership checked. Signature trust and Setup acceptance are separate.\n");
        result = o->Boot.Medium == INST_BOOT_FOLDER ? folder_copy(root, o, &m, front) :
                                                     floppy_write(o, m.Image, nt, front);
    }
    for (i = 0; i < m.Source.Count; i++) free((void *)m.Files[i].Data);
    free((void *)m.Image.Data);
    return result;
}

int inst_btm_owned(void)
{
    char windows[MAX_PATH], path[MAX_PATH];
    RDCUB_VIEW view = {0};
    RDCUB_JOURNAL *journal;
    HKEY key;
    LONG status;
    DWORD a;
    UINT n;
    int owned;

    status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, RDCUB_MIRROR_KEY, 0, KEY_READ, &key);
    if (status == ERROR_SUCCESS) RegCloseKey(key);
    if (status != ERROR_FILE_NOT_FOUND && status != ERROR_PATH_NOT_FOUND) return 1;
    n = GetWindowsDirectoryA(windows, sizeof(windows));
    if (!n || n >= sizeof(windows) || !path_join(path, windows, RDCUB_RESTORE_PATH))
        return 1;
    a = GetFileAttributesA(path);
    if (a == 0xffffffffUL)
        return GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND;
    if (!read_path(path, RDCUB_MAX_WIRE, &view)) return 1;
    journal = (RDCUB_JOURNAL *)malloc(sizeof(*journal));
    owned = !journal || !RdcubJournalUnpack(view.Data, view.Size, journal) ||
            journal->Progress.Phase != RDCUB_CLOSED;
    free(journal);
    free((void *)view.Data);
    return owned;
}

/* Host fixtures stop at the converter launch and destination write boundary. */
typedef struct {
    unsigned Reads;
    unsigned Missing;
    unsigned Catalogs;
} BOOT_TEST_ASSEMBLY;

static int test_cd(void *ctx, const INST_BOOT *boot, unsigned i, RDCUB_VIEW *view)
{
    BOOT_TEST_ASSEMBLY *t = (BOOT_TEST_ASSEMBLY *)ctx;
    unsigned char *data;

    t->Reads++;
    if (boot->System != 6 || i == t->Missing) return 0;
    data = (unsigned char *)malloc(1);
    if (!data) return 0;
    data[0] = (unsigned char)i;
    view->Data = data;
    view->Size = 1;
    return 1;
}

static int test_catalog(void *ctx, BOOT_MEDIA *m, unsigned cat)
{
    BOOT_TEST_ASSEMBLY *t = (BOOT_TEST_ASSEMBLY *)ctx;
    t->Catalogs++;
    return cat == 1 && m->Source.Count == 6;
}

static void test_full(void (*check)(int, const char *), int medium,
                      unsigned missing, int resourceKind)
{
    static const unsigned char invalid[] = "invalid OEM";
    BOOT_TEST_ASSEMBLY t = {0};
    BOOT_MEDIA m = {0};
    INST_BOOT b = {0};
    RDCUB_VIEW resource = {0};
    unsigned char *image = NULL, *catalog;
    unsigned i;
    int ok;

    b.System = 6;
    b.Medium = medium;
    t.Missing = missing;
    m.Source.Count = 2;
    m.Source.Input[0].Role = RDCUB_OEM;
    strcpy(m.Source.Input[0].Path, "X86/TXTSETUP.OEM");
    m.Source.Input[1].Role = RDCUB_CAT;
    strcpy(m.Source.Input[1].Path, "X86/RDCUXHCI.CAT");
    catalog = (unsigned char *)malloc(1);
    if (medium == INST_BOOT_FLOPPY)
        image = (unsigned char *)calloc(1, FLOPPY_BYTES);
    if (!catalog || (medium == INST_BOOT_FLOPPY && !image)) {
        free(catalog);
        free(image);
        check(0, "boot media fixture allocations");
        return;
    }
    *catalog = 0;
    m.Files[1].Data = catalog;
    m.Files[1].Size = 1;
    if (image) {
        put16(image + 11, 512);
        image[13] = 1;
        put16(image + 14, 1);
        image[16] = 2;
        put16(image + 17, 224);
        put16(image + 19, 2880);
        image[21] = 0xf0;
        put16(image + 22, 9);
        put16(image + 24, 18);
        put16(image + 26, 2);
        put16(image + 510, 0xaa55);
        m.Image.Data = image;
        m.Image.Size = FLOPPY_BYTES;
    }
    if (resourceKind == 1) resource = oem_resource();
    if (resourceKind == 2) {
        resource.Data = invalid;
        resource.Size = sizeof(invalid) - 1;
    }
    ok = full_assemble(&b, &m, resource, test_cd, test_catalog, &t);
    if (resourceKind != 1) {
        check(!ok && !t.Reads && !t.Catalogs,
              "missing or invalid OEM refuses before reading CD or making catalog");
    } else if (missing < 4) {
        check(!ok && t.Reads == missing + 1 && !t.Catalogs,
              "incomplete CD inputs refuse before making catalog");
    } else {
        const char *oem = (const char *)m.Files[0].Data;
        const char *row = oem ? strstr(oem, "catalog = d1, rdcuxhci.cat\r\n") : NULL;
        check(ok && t.Reads == 4 && t.Catalogs == 1 && row &&
              strstr(row + 1, "catalog = d1, rdcuxhci.cat\r\n") &&
              strstr(oem, "[Defaults]\r\nscsi = RDCUXW2K\r\n"),
              "full assembly keeps the default and binds both OEM options");
        for (i = 2; i < 6; i++) {
            RDCUB_HASH hash;
            if (!m.Files[i].Data) {
                check(0, "full assembly stores a verified CD member");
                continue;
            }
            RdcubSha256(m.Files[i].Data, 1, hash);
            check(m.Source.Input[i].Size == 1 && m.Source.Input[i].Machine == RDCUB_X86 &&
                  !memcmp(hash, m.Source.Input[i].Actual, sizeof(hash)),
                  "full assembly records CD size, architecture and digest");
        }
        if (image) {
            check(ok && floppy_check(&m), "full floppy round-trips its FAT12 inventory");
            if (ok) {
                unsigned char *bytes = (unsigned char *)m.Image.Data;
                bytes[FAT_DATA] ^= 1;
                check(!floppy_check(&m), "floppy readback rejects changed member bytes");
            }
        } else check(!m.Image.Data, "full folder needs no generated image");
    }
    for (i = 0; i < m.Source.Count; i++) free((void *)m.Files[i].Data);
    free((void *)m.Image.Data);
}

static int test_launch(const char *path, char *command, const char *root,
                       int window, int capture, const INST_BOOT_FRONT *front)
{
    (void)front;
    if (strcmp(root, "E:\\USB Setup")) return -1;
    if (window && capture &&
        !strcmp(path, "E:\\USB Setup\\BOOT\\CONVERT\\X86\\RDCUBOOT.EXE") &&
        !strcmp(command, "\"E:\\USB Setup\\BOOT\\CONVERT\\X86\\RDCUBOOT.EXE\""
                         " /convert /list /controller:1234:ff:1f.7 /source:\"E:\\USB Setup\""))
        return RDCUB_RECOVERY;
    if (!window && !capture && !strcmp(path, "E:\\USB Setup\\BOOT\\W9X\\SETUP.EXE") &&
        !strcmp(command, "\"E:\\USB Setup\\BOOT\\W9X\\SETUP.EXE\""
                         " /w9x /convert /controller:1234:ff:1f.7 /source:\"E:\\USB Setup\""))
        return RDCUB_DECLINED;
    return -1;
}

static int test_present(const char *root, const char *path)
{
    if (!strcmp(path, "SHA256.TXT")) return 1;
    if (!strcmp(path, "BOOT/IMAGES/RDCUXP.IMG")) return 1;
    if (inst_starts(path, "BOOT/SETUP-NT/X64/")) return inst_eq(leaf(path), "RDCUXHCI.CAT");
    return inst_starts(path, "BOOT/SETUP-NT/X86/") && !inst_eq(leaf(path), root);
}

static int test_xhci_present(const char *root, const char *path)
{
    if (!strcmp(path, "SHA256.TXT")) return 1;
    if (!strcmp(path, "BOOT/IMAGES/RDCUN31X.IMG") ||
        !strcmp(path, "BOOT/IMAGES/RDCUNT4X.IMG")) return 1;
    return (inst_starts(path, "BOOT/SETUP-NT/NT31X/") ||
            inst_starts(path, "BOOT/SETUP-NT/NT35X/") ||
            inst_starts(path, "BOOT/SETUP-NT/NT4X/")) && !inst_eq(leaf(path), root);
}

static int test_xhci_all_images(const char *root, const char *path)
{
    return !strcmp(path, "BOOT/IMAGES/RDCUN35X.IMG") || test_xhci_present(root, path);
}

static void test_xhci_targets(void (*check)(int, const char *))
{
    char path[RDCUB_PATH];
    unsigned i;
#ifdef RDCU_SCOPE_98UP
    for (i = 9; i < INST_BOOT_SYSTEMS; i++)
        check(!setup_path(i, RDCUB_PROVIDER, path),
              "98-up has no hosted Setup provider path");
    check(!media_targets("", INST_BOOT_FOLDER, 1, test_xhci_present) &&
          !media_targets("", INST_BOOT_FLOPPY, 1, test_xhci_all_images),
          "98-up refuses hosted Setup media even when present");
#else
    static const char *const providers[] = {
        "BOOT/SETUP-NT/NT31X/RDCUBOOT.SYS", "BOOT/SETUP-NT/NT35X/RDCUBOOT.SYS",
        "BOOT/SETUP-NT/NT35X/RDCUBOOT.SYS", "BOOT/SETUP-NT/NT4X/RDCUBOOT.SYS"
    };
    for (i = 0; i < sizeof(providers) / sizeof(providers[0]); i++)
        check(setup_path(9 + i, RDCUB_PROVIDER, path) && !strcmp(path, providers[i]),
              "xHCI target resolves to its Setup provider");
    check(media_targets("", INST_BOOT_FOLDER, 1, test_xhci_present) == (15u << 9),
          "all complete xHCI folders are offered");
    check(media_targets("", INST_BOOT_FLOPPY, 1, test_xhci_present) == ((1u << 9) | (1u << 12)),
          "omitted xHCI image removes the NT 3.5 and 3.51 floppy offers");
    check(media_targets("", INST_BOOT_FLOPPY, 1, test_xhci_all_images) == (15u << 9),
          "the NT 3.5 xHCI image restores both the 3.5 and 3.51 floppy offers");
    check(!media_targets("RDCUBOOT.CAT", INST_BOOT_FOLDER, 1, test_xhci_present),
          "xHCI folders without catalogs are refused");
#endif
}

static int test_folder_put(const FOLDER_TARGET *dst, const char *name, RDCUB_VIEW file, int *made)
{
    (void)name;
    *made = file.Data[0] != 2 || dst->Id.Serial != 0;
    return file.Data[0] != 2;
}

static int test_folder_remove(const FOLDER_TARGET *dst, const char *name, RDCUB_VIEW file, int *made)
{
    (void)dst;
    (void)made;
    return file.Data[0] == 1 && !strcmp(name, "TXTSETUP.OEM");
}

static void test_folder_rollback(void (*check)(int, const char *))
{
    static const unsigned char first[] = { 1 }, second[] = { 2 };
    FOLDER_TARGET target = {0};
    BOOT_MEDIA m = {0};

    m.Source.Count = 2;
    strcpy(m.Source.Input[0].Path, "X86/TXTSETUP.OEM");
    strcpy(m.Source.Input[1].Path, "X86/RDCUXHCI.CAT");
    m.Files[0].Data = first;
    m.Files[1].Data = second;
    check(folder_members(&target, &m, test_folder_put, test_folder_remove) == RDCUB_ROLLED_BACK,
          "folder rollback skips the pre-existing file whose creation failed");
    target.Id.Serial = 1;
    check(folder_members(&target, &m, test_folder_put, test_folder_remove) == RDCUB_RECOVERY,
          "folder rollback reports a newly created file it cannot verify or remove");
}

void inst_btm_selftest(void (*check)(int, const char *))
{
    static const char root[] = "E:\\USB Setup";
    char windows[MAX_PATH];
    unsigned n, folder;
    INST_OPTS o = {0};
    INST_BOOT_FRONT front = {0};

    n = GetWindowsDirectoryA(windows, sizeof(windows));
    if (n && n + 2 < sizeof(windows)) {
        strcat(windows, "\\");
        check(path_exact(windows, 0) && !path_exact(windows, 1),
              "folder validation accepts one final backslash only for directories");
        strcat(windows, "\\");
        check(!path_exact(windows, 0), "folder validation refuses an empty component");
    } else check(0, "folder validation test path");
    check(below("E:\\stick\\setup", "E:\\stick\\setup\\") &&
          !below("E:\\stick\\setup2", "E:\\stick\\setup\\") &&
          below("E:\\stick\\setup", "E:\\"),
          "overlap checks use path component boundaries");
    folder = media_targets("", INST_BOOT_FOLDER, 0, test_present);
    check(folder == ((1u << 4) | (1u << 5) | (1u << 6)) &&
          !media_targets("RDCUHLPR.SYS", INST_BOOT_FOLDER, 1, test_present),
          "only complete Setup inventories are offered, not a lone catalog");
    check(media_targets("", INST_BOOT_FLOPPY, 1, test_present) == (1u << 5) &&
          !media_targets("", INST_BOOT_FLOPPY, 0, test_present),
          "floppy offers require NT and the matching packaged image");
    check(!catalog_exports(NULL), "missing catalog DLL disables full assembly");

    strcpy(o.Boot.Controller, "1234:ff:1f.7");
    o.List = 1;
    check(converter_start("E:\\USB Setup\\BOOT\\CONVERT\\X86\\RDCUBOOT.EXE", root,
                          RDCUB_NT4, &o, 1, &front, test_launch) == RDCUB_RECOVERY,
          "NT command-line plan is quoted, captured and returns the child exit");
    o.List = 0;
    check(converter_start("E:\\USB Setup\\BOOT\\W9X\\SETUP.EXE", root,
                          RDCUB_W9X, &o, 0, &front, test_launch) == RDCUB_DECLINED,
          "9x interactive converter gets /w9x and returns the child exit");

    test_xhci_targets(check);
    test_folder_rollback(check);
    test_full(check, INST_BOOT_FOLDER, 4, 1);
    test_full(check, INST_BOOT_FLOPPY, 4, 1);
    test_full(check, INST_BOOT_FOLDER, 3, 1);
    test_full(check, INST_BOOT_FOLDER, 4, 0);
    test_full(check, INST_BOOT_FLOPPY, 4, 2);
}
