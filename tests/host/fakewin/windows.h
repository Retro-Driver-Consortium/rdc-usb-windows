/*
 * fakewin/windows.h - the Win32 declarations used by the boot probe,
 * silent install and per-driver journal host suites (test_bootp.c,
 * test_silentinst.c and test_fnj.c). The suites put this header first on
 * the compiler's include path and supply the routines they call for the
 * registry, configuration manager, SetupAPI, volume and disk.
 *
 * The declarations are the platform's shapes as far as the units use them:
 * the structures' sizes and field order are the platform's on x86, which is
 * the only target these suites build for. C89.
 */

#ifndef RDCU_FAKEWIN_WINDOWS_H
#define RDCU_FAKEWIN_WINDOWS_H

#include <stddef.h>

#ifndef WINAPI
#define WINAPI
#endif

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef unsigned long ULONG;
typedef long LONG;
typedef unsigned int UINT;
typedef void *PVOID;
typedef void *HANDLE;
typedef void *HMODULE;
typedef void *HWND;
typedef void *HKEY;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef const char *PCSTR;
typedef BYTE *LPBYTE;
typedef DWORD *LPDWORD;
typedef DWORD *PDWORD;
typedef ULONG *PULONG;
typedef HKEY *PHKEY;
typedef unsigned long REGSAM;
typedef DWORD ULONG_PTR;
typedef int (*FARPROC)(void);

typedef struct _SECURITY_ATTRIBUTES {
    DWORD nLength;
    PVOID lpSecurityDescriptor;
    BOOL bInheritHandle;
} SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;

typedef struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME, *LPFILETIME;

typedef struct _PROCESS_INFORMATION {
    HANDLE hProcess;
    HANDLE hThread;
    DWORD dwProcessId;
    DWORD dwThreadId;
} PROCESS_INFORMATION;

typedef struct _GUID {
    DWORD Data1;
    WORD Data2;
    WORD Data3;
    BYTE Data4[8];
} GUID;

/* Eight bytes on x86, as the platform's is; the two units only place it. */
typedef struct _LARGE_INTEGER {
    DWORD LowPart;
    LONG HighPart;
} LARGE_INTEGER;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#define MAX_PATH                260
#define INVALID_HANDLE_VALUE    ((HANDLE)(DWORD)-1)
#define FILE_SHARE_READ         0x00000001UL
#define FILE_SHARE_WRITE        0x00000002UL
#define OPEN_EXISTING           3UL
#define ERROR_SUCCESS           0L
#define ERROR_FILE_NOT_FOUND    2L
#define ERROR_PATH_NOT_FOUND    3L
#define ERROR_ACCESS_DENIED     5L
#define ERROR_MORE_DATA         234L

/* Registry types, keys and access flags used by the fixtures. */
#define REG_BINARY              3UL
#define REG_SZ                  1UL
#define REG_EXPAND_SZ           2UL
#define KEY_QUERY_VALUE         0x0001UL
#define KEY_SET_VALUE           0x0002UL
#define KEY_READ                0x00020019UL
#define HKEY_LOCAL_MACHINE      ((HKEY)(DWORD)0x80000002UL)

HANDLE WINAPI CreateFileA(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES,
                          DWORD, DWORD, HANDLE);
BOOL WINAPI DeviceIoControl(HANDLE, DWORD, PVOID, DWORD, PVOID, DWORD,
                            LPDWORD, PVOID);
BOOL WINAPI CloseHandle(HANDLE);
UINT WINAPI GetSystemDirectoryA(LPSTR, UINT);
FARPROC WINAPI GetProcAddress(HMODULE, LPCSTR);
BOOL WINAPI FreeLibrary(HMODULE);

LONG WINAPI RegOpenKeyExA(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
LONG WINAPI RegCreateKeyExA(HKEY, LPCSTR, DWORD, LPSTR, DWORD, REGSAM,
                            LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD);
LONG WINAPI RegQueryValueExA(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE,
                             LPDWORD);
LONG WINAPI RegQueryInfoKeyA(HKEY, LPSTR, LPDWORD, LPDWORD, LPDWORD,
                             LPDWORD, LPDWORD, LPDWORD, LPDWORD, LPDWORD,
                             LPDWORD, LPFILETIME);
LONG WINAPI RegSetValueExA(HKEY, LPCSTR, DWORD, DWORD, const BYTE *, DWORD);
LONG WINAPI RegCloseKey(HKEY);

#endif /* RDCU_FAKEWIN_WINDOWS_H */
