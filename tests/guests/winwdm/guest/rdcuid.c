/* Read the Windows volume and the single IDE disk in the guest fixture. */
#include <windows.h>
#include <winioctl.h>
#include <stddef.h>
#include <string.h>

static void line(const char *text)
{
    DWORD count;
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    WriteFile(out, text, lstrlenA(text), &count, 0);
    WriteFile(out, "\r\n", 2, &count, 0);
}

static void alias(const char *name)
{
    /* The older ANSI wrapper doubles the capacity in a 16-bit field. */
    static char target[32767];
    char text[80];
    DWORD cap = 256, n, error;
    for (;;) {
        memset(target, 1, cap);
        n = QueryDosDeviceA(name, target, cap);
        if (n && n <= cap) {
            if (n < cap && !target[n]) ++n;
            if (memchr(target, 0, n)) {
                wsprintfA(text, "alias %s %u", name, n);
                line(text);
                line(target);
                wsprintfA(text, "alias_buffer %s %u", name, cap);
                line(text);
                return;
            }
        }
        error = n ? ERROR_INVALID_DATA : GetLastError();
        if (error != ERROR_INSUFFICIENT_BUFFER || cap == sizeof(target)) break;
        cap = cap <= sizeof(target) / 2 ? cap * 2 : sizeof(target);
    }
    wsprintfA(text, "alias_error %s %u", name, error);
    line(text);
    wsprintfA(text, "alias_buffer %s %u", name, cap);
    line(text);
}

static void partition(const char *label, const PARTITION_INFORMATION *p)
{
    char text[128];
    wsprintfA(text, "%s %u %u %08x%08x %08x%08x", label,
              p->PartitionNumber, (unsigned)p->RecognizedPartition,
              (DWORD)p->StartingOffset.HighPart, p->StartingOffset.LowPart,
              (DWORD)p->PartitionLength.HighPart, p->PartitionLength.LowPart);
    line(text);
}

static DWORD registryStatus(const char *path)
{
    HKEY key;
    LONG rc = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key);
    if (rc == ERROR_SUCCESS) RegCloseKey(key);
    return rc;
}

void main(void)
{
    static union {
        DRIVE_LAYOUT_INFORMATION Header;
        unsigned char Bytes[4096];
    } layout;
    const DWORD header = offsetof(DRIVE_LAYOUT_INFORMATION, PartitionEntry);
    char windows[MAX_PATH], volume[] = "\\\\.\\C:", text[128];
    DWORD n, got, i;
    HANDLE h;
    PARTITION_INFORMATION part;

    wsprintfA(text, "registry %u %u %u",
              registryStatus("Enum\\PCI"),
              registryStatus("SYSTEM\\CurrentControlSet\\Enum\\PCI"),
              registryStatus("HARDWARE\\DESCRIPTION\\System\\MultifunctionAdapter"));
    line(text);
    n = GetWindowsDirectoryA(windows, sizeof(windows));
    if (!n || n >= sizeof(windows) || windows[1] != ':') {
        line("Windows directory unavailable");
        ExitProcess(1);
    }
    volume[4] = windows[0];
    alias(volume + 4);
    alias("PhysicalDrive0");

    h = CreateFileA(volume, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) {
        wsprintfA(text, "volume_open_error %u", GetLastError());
        line(text);
    } else {
        if (DeviceIoControl(h, IOCTL_DISK_GET_PARTITION_INFO, 0, 0, &part, sizeof(part), &got, 0)) {
            wsprintfA(text, "partition_bytes %u", got);
            line(text);
            if (got >= sizeof(part)) partition("volume", &part);
        } else {
            wsprintfA(text, "partition_error %u", GetLastError());
            line(text);
        }
        CloseHandle(h);
    }

    h = CreateFileA("\\\\.\\PhysicalDrive0", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                    OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) {
        wsprintfA(text, "disk_open_error %u", GetLastError());
        line(text);
    } else {
        if (DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_LAYOUT, 0, 0, layout.Bytes, sizeof(layout), &got, 0)) {
            wsprintfA(text, "layout_bytes %u", got);
            line(text);
            if (got >= header && got <= sizeof(layout)) {
                wsprintfA(text, "layout %u %08x", layout.Header.PartitionCount, layout.Header.Signature);
                line(text);
                if (layout.Header.PartitionCount <= (got - header) / sizeof(part))
                    for (i = 0; i < layout.Header.PartitionCount; ++i)
                        partition("entry", (const PARTITION_INFORMATION *)(layout.Bytes +
                                  header + i * sizeof(part)));
            }
        } else {
            wsprintfA(text, "layout_error %u", GetLastError());
            line(text);
        }
        CloseHandle(h);
    }
    ExitProcess(0);
}
