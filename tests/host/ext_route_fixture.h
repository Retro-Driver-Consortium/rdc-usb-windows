/* Host fixtures for record 0083. Files and registry values live only here;
 * audited image hashes are supplied by the fixture, not fabricated images. */
typedef unsigned long DWORD;
typedef long LONG;
typedef unsigned char BYTE;
typedef BYTE *LPBYTE;
typedef DWORD *LPDWORD;
typedef void *HANDLE;
typedef void *HKEY;
typedef void *HWND;
typedef struct { DWORD dwOSVersionInfoSize, dwMajorVersion, dwMinorVersion, dwBuildNumber, dwPlatformId; char szCSDVersion[128]; } OSVERSIONINFOA;
#ifndef VER_PLATFORM_WIN32_NT
#define VER_PLATFORM_WIN32_NT 2
#endif
typedef unsigned int UINT;
typedef int BOOL;
#define MAX_PATH 260
#define TRUE 1
#define FALSE 0
#define HKEY_LOCAL_MACHINE ((HKEY)1)
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_NO_MORE_FILES 18
#define ERROR_MORE_DATA 234
#define REG_SZ 1
#define REG_MULTI_SZ 7
#define REG_DWORD 4
#define KEY_SET_VALUE 2
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1
typedef struct { DWORD dwFileAttributes, nFileSizeHigh, nFileSizeLow; char cFileName[MAX_PATH], cAlternateFileName[14]; } WIN32_FIND_DATAA;
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "test_harness.h"
#include "../installer/rdcu_inst_eng.h"
#include "../installer/rdcu_inst_una.h"

static char output[32768];
static const char *answers[3];
static int asked, cancelAsk, writes, saved, failCopy, badCopy, failSave;
static int attrError = 2;
static unsigned long attrs = FILE_ATTRIBUTE_DIRECTORY;
typedef struct FX_FILE {
    char path[512];
    char sha[65];
    unsigned long size;
    int state;
    char *bytes;
} FX_FILE;
#ifndef FX_FILE_MAX
#define FX_FILE_MAX 32
#endif
static FX_FILE files[FX_FILE_MAX];
static int fileCount;
/* One folder under two names: the first's files are the second's. */
static const char *fxAlias[2];
static const char *fx_real(const char *path)
{
    static char real[512];
    size_t n = fxAlias[0] ? strlen(fxAlias[0]) : 0;

    if (n == 0 || _strnicmp(path, fxAlias[0], n) != 0 ||
        (path[n] != '\\' && path[n] != '\0')) return path;
    strcpy(real, fxAlias[1]);
    strcat(real, path + n);
    return real;
}
static FX_FILE *fx_file(const char *path)
{
    int i;
    path = fx_real(path);
    for (i = 0; i < fileCount; i++)
        if (_stricmp(files[i].path, path) == 0) return &files[i];
    return NULL;
}
static FX_FILE *fx_add(const char *path, const char *sha)
{
    FX_FILE *f = fx_file(path);
    if (!f) { f = &files[fileCount++]; memset(f, 0, sizeof(*f)); strcpy(f->path, fx_real(path)); }
    f->state = 1; f->size = 17; strcpy(f->sha, sha);
    { char *p; for (p = f->sha; *p; p++) if (*p >= 'a' && *p <= 'f') *p -= 'a' - 'A'; }
    return f;
}
static void fx_out(const char *s) { strcat(output, s); }
static void say(const char *fmt, ...)
{
    char b[4096]; va_list a;
    va_start(a, fmt); vsprintf(b, fmt, a); va_end(a); fx_out(b);
}
#define logl say
static DWORD fx_attrs(const char *p) { (void)p; return attrs; }
static DWORD fx_error(void) { return (DWORD)attrError; }
static int file_state(const char *p)
{
    FX_FILE *f = fx_file(p); return f ? f->state : 0;
}
static int fx_hash(const char *p, unsigned long *n, char *h)
{
    FX_FILE *f = fx_file(p);
    if (!f || f->state != 1) return 0;
    strcpy(h, f->sha); if (n) *n = f->size; return 1;
}
static unsigned char *file_read(const char *p, unsigned long *n)
{
    FX_FILE *f = fx_file(p); unsigned char *b;
    if (!f || !f->bytes) return NULL;
    *n = f->size; b = (unsigned char *)malloc(*n + 1);
    if (b) memcpy(b, f->bytes, *n + 1);
    return b;
}
static int fx_delete(const char *p)
{
    FX_FILE *f = fx_file(p); if (f) f->state = 0; writes++; return 1;
}
static int fx_rmdir(const char *p) { (void)p; return 1; }
static int fx_answer(char *b, size_t n)
{
    if (cancelAsk) return 0;
    inst_copy(b, answers[asked] ? answers[asked] : "", n); asked++; return 1;
}
static void fx_reset(void)
{
    memset(files, 0, sizeof(files)); fileCount = 0;
    answers[0] = answers[1] = answers[2] = NULL; asked = 0; cancelAsk = 0;
    writes = saved = failCopy = badCopy = failSave = 0;
    output[0] = 0; attrs = FILE_ATTRIBUTE_DIRECTORY; attrError = 2;
}
#define GetFileAttributesA fx_attrs
#define GetLastError fx_error
#define DeleteFileA fx_delete
#define RemoveDirectoryA fx_rmdir
