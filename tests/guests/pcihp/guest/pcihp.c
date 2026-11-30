/* Read present devnodes and the loaded image independently of PnP's service
 * database. A retained image after eject must be visible to the host. */
#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <cfg.h>
#include <stdio.h>
#include <string.h>

BOOL WINAPI EnumDeviceDrivers(LPVOID *, DWORD, LPDWORD);
DWORD WINAPI GetDeviceDriverBaseNameA(LPVOID, LPSTR, DWORD);

static int imageLoaded(void)
{
    static LPVOID modules[2048];
    DWORD bytes, i;
    char name[MAX_PATH];
    int loaded = 0;

    if (!EnumDeviceDrivers(modules, sizeof(modules), &bytes) ||
        !bytes || bytes > sizeof(modules))
        return -1;
    for (i = 0; i < bytes / sizeof(modules[0]); i++) {
        if (!GetDeviceDriverBaseNameA(modules[i], name, sizeof(name)))
            return -1;
        if (lstrcmpiA(name, "rdcuxhci.sys") == 0)
            loaded = 1;
    }
    return loaded;
}

static int snapshot(void)
{
    static const char pci[] = "PCI\\VEN_1B36&DEV_000D&";
    static const char hub[] = "USB\\RDCUXHCI_ROOT_HUB\\";
    HDEVINFO set;
    SP_DEVINFO_DATA dev;
    DWORD i, status, problem;
    char id[MAX_DEVICE_ID_LEN], service[MAX_PATH];
    unsigned int present[2] = {0, 0}, started[2] = {0, 0};
    int kind, ok, loaded;

    set = SetupDiGetClassDevsA(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE)
        return 0;
    dev.cbSize = sizeof(dev);
    ok = 0;
    for (i = 0; SetupDiEnumDeviceInfo(set, i, &dev); i++) {
        if (!SetupDiGetDeviceInstanceIdA(set, &dev, id, sizeof(id), NULL))
            goto done;
        if (_strnicmp(id, pci, sizeof(pci) - 1) == 0)
            kind = 0;
        else if (_strnicmp(id, hub, sizeof(hub) - 1) == 0)
            kind = 1;
        else
            continue;
        present[kind]++;
        if (CM_Get_DevNode_Status(&status, &problem, dev.DevInst, 0) != CR_SUCCESS)
            goto done;
        if ((status & DN_STARTED) && !(status & DN_HAS_PROBLEM) &&
            SetupDiGetDeviceRegistryPropertyA(set, &dev, SPDRP_SERVICE,
                                              NULL, (PBYTE)service, sizeof(service), NULL) &&
            lstrcmpiA(service, "rdcuxhci") == 0)
            started[kind]++;
    }
    ok = GetLastError() == ERROR_NO_MORE_ITEMS;

done:
    SetupDiDestroyDeviceInfoList(set);
    loaded = imageLoaded();
    if (!ok || loaded < 0)
        return 0;
    printf("PCIHP STATE %u %u %u %u %d\n", present[0], started[0],
           present[1], started[1], loaded);
    return 1;
}

int main(void)
{
    char key[40], path[MAX_PATH], off[MAX_PATH];
    DWORD length;
    FILE *file;
    unsigned int i;

    length = GetTempPathA(sizeof(path), path);
    if (!length || length > sizeof(path) - sizeof("PCIHP.KEY"))
        return 1;
    lstrcpyA(off, path);
    strcat(off, "PCIHP.OFF");
    strcat(path, "PCIHP.KEY");
    DeleteFileA(off);
    DeleteFileA(path);
    puts("PCIHP READY");
    for (i = 0; i < 900; i++) {
        if (!snapshot())
            puts("PCIHP SNAPSHOT FAILED");
        file = fopen(path, "r");
        if (file != NULL) {
            if (fgets(key, sizeof(key), file) != NULL) {
                key[strcspn(key, "\r\n")] = '\0';
                printf("PCIHP KEY %s\n", key);
            }
            fclose(file);
            DeleteFileA(path);
        }
        if (DeleteFileA(off)) {
            puts("PCIHP POWEROFF");
            return 0;
        }
        fflush(stdout);
        Sleep(2000);
    }
    return 1;
}
