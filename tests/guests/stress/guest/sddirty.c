/* Read the Win9x System Monitor Dirty Data gauge without opening the UAS disk. */
#include <windows.h>
#include <stdio.h>

static LONG query(const char *path, DWORD *value)
{
    HKEY key;
    DWORD size = sizeof(*value);
    LONG rc = RegOpenKeyExA(HKEY_DYN_DATA, path, 0, KEY_READ, &key);

    if (rc != ERROR_SUCCESS)
        return rc;
    rc = RegQueryValueExA(key, "VFAT\\DirtyData", NULL, NULL, (BYTE *)value, &size);
    RegCloseKey(key);
    if (rc == ERROR_SUCCESS && size != sizeof(*value))
        return ERROR_INVALID_DATA;
    return rc;
}

int main(int argc, char **argv)
{
    DWORD dirty = 0, unused = 0;
    LONG rc;
    FILE *out;
    int written;

    if (argc != 2)
        return 2;
    out = fopen(argv[1], "w");
    if (out == NULL)
        return 3;

    rc = query("PerfStats\\StartStat", &unused);
    if (rc == ERROR_SUCCESS) {
        rc = query("PerfStats\\StatData", &dirty);
        query("PerfStats\\StopStat", &unused);
    }
    if (rc == ERROR_SUCCESS)
        written = fprintf(out, "value=%lu\n", (unsigned long)dirty);
    else
        written = fprintf(out, "error=%ld\n", (long)rc);
    if (fclose(out) != 0 || written < 0)
        return 3;
    return 0;
}
