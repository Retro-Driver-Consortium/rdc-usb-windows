/* prnjob.c - a guest tool of tests/guests/installer/inst_ntprn.py (task 19.1-R, the printer spooler on NT 4.0).
 * Test code, not a product file. Builds with MSVC 6.0 (build_prnjob.cmd) and uses only winspool.drv and advapi32.
 *
 *   PRNJOB port    adds the value "\\.\USBPRN1" to the local port list in the registry
 *                  (HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Ports), the list the local print
 *                  monitor reads when the spooler starts (the caller restarts the spooler after it)
 *   PRNJOB list    prints the ports and the printer drivers the spooler knows
 *   PRNJOB adddrv  adds the "Generic / Text Only" driver from the files in the spooler's driver directory
 *   PRNJOB job N   AddPrinter on that port (a "Generic / Text Only" driver, else the first driver listed),
 *                  then one RAW job of 1000 bytes (byte n is 'A' + n % 26, line ends every 50 bytes, except that
 *                  the first bytes are "RDCU-" N "-": N is the run's nonce, 16 hex digits, so that a trace of
 *                  another run cannot match this run's job), and
 *                  waits until the spooler has no job left; prints the printer's and the job's status words
 *
 * Every step prints one line "PRN <step>: ok" or "PRN <step>: failed <win32 error>" so that the rig's judge
 * reads text, not screens. The last line is "PRN END failures N". */
#include <windows.h>
#include <winspool.h>
#include <stdio.h>
#include <string.h>

#define PORT "\\\\.\\USBPRN1"
#define PNAME "RDC USB test printer"
#define JOBLEN 1000

static int failures;

static void step(const char *name, int ok)
{
    if (ok) {
        printf("PRN %s: ok\n", name);
    } else {
        printf("PRN %s: failed %lu\n", name, GetLastError());
        ++failures;
    }
    fflush(stdout);
}

static int doPort(void)
{
    HKEY k;
    LONG r = RegCreateKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Ports", 0, NULL, 0,
                             KEY_SET_VALUE, NULL, &k, NULL);
    if (r != ERROR_SUCCESS) {
        SetLastError((DWORD)r);
        step("registry ports key", 0);
        return 1;
    }
    r = RegSetValueExA(k, PORT, 0, REG_SZ, (const BYTE *)"", 1);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS) SetLastError((DWORD)r);
    step("registry port value", r == ERROR_SUCCESS);
    return failures;
}

static int doList(void)
{
    DWORD need = 0, n = 0, i;
    BYTE *buf;
    EnumPortsA(NULL, 1, NULL, 0, &need, &n);
    buf = (BYTE *)LocalAlloc(LPTR, need ? need : 1);
    if (buf && EnumPortsA(NULL, 1, buf, need, &need, &n)) {
        PORT_INFO_1A *p = (PORT_INFO_1A *)buf;
        int found = 0;
        for (i = 0; i < n; ++i) {
            printf("PRN port: %s\n", p[i].pName);
            if (_stricmp(p[i].pName, PORT) == 0) found = 1;
        }
        printf("PRN port count %lu\n", n);
        step("port " PORT " known to the spooler", found);
    } else {
        step("EnumPorts", 0);
    }
    if (buf) LocalFree(buf);
    need = n = 0;
    EnumPrinterDriversA(NULL, NULL, 1, NULL, 0, &need, &n);
    buf = (BYTE *)LocalAlloc(LPTR, need ? need : 1);
    if (buf && EnumPrinterDriversA(NULL, NULL, 1, buf, need, &need, &n)) {
        DRIVER_INFO_1A *d = (DRIVER_INFO_1A *)buf;
        for (i = 0; i < n; ++i) printf("PRN driver: %s\n", d[i].pName);
        printf("PRN driver count %lu\n", n);
    } else {
        step("EnumPrinterDrivers", 0);
    }
    if (buf) LocalFree(buf);
    return failures;
}

/* the name of the driver to use: "Generic / Text Only" when listed, else the first one */
static int pickDriver(char *out, int cap)
{
    DWORD need = 0, n = 0, i;
    BYTE *buf;
    int got = 0;
    EnumPrinterDriversA(NULL, NULL, 1, NULL, 0, &need, &n);
    buf = (BYTE *)LocalAlloc(LPTR, need ? need : 1);
    if (buf && EnumPrinterDriversA(NULL, NULL, 1, buf, need, &need, &n) && n) {
        DRIVER_INFO_1A *d = (DRIVER_INFO_1A *)buf;
        strncpy(out, d[0].pName, cap - 1);
        out[cap - 1] = 0;
        got = 1;
        for (i = 0; i < n; ++i) {
            if (_stricmp(d[i].pName, "Generic / Text Only") == 0) {
                strncpy(out, d[i].pName, cap - 1);
                break;
            }
        }
    }
    if (buf) LocalFree(buf);
    return got;
}

/* the "Generic / Text Only" driver of NT 4.0's ntprint.inf (RASDD.DLL, data file TXTONLY.DLL, RASDDUI.DLL, RASDDUI.HLP),
 * whose files the caller has copied into the spooler's driver directory (the base image has no printer driver) */
static int doAddDrv(void)
{
    DRIVER_INFO_3A di;
    memset(&di, 0, sizeof(di));
    di.cVersion = 2;
    di.pName = "Generic / Text Only";
    di.pEnvironment = "Windows NT x86";
    di.pDriverPath = "RASDD.DLL";
    di.pDataFile = "TXTONLY.DLL";
    di.pConfigFile = "RASDDUI.DLL";
    di.pHelpFile = "RASDDUI.HLP";
    di.pDefaultDataType = "RAW";
    step("AddPrinterDriver Generic / Text Only", AddPrinterDriverA(NULL, 3, (LPBYTE)&di) != 0);
    return failures;
}

static int doJob(const char *nonce)
{
    PRINTER_INFO_2A pi;
    DOC_INFO_1A di;
    char drv[128], data[JOBLEN];
    HANDLE ph;
    DWORD did, wrote = 0, i, t0;
    int idle = 0;

    if (!pickDriver(drv, sizeof(drv))) {
        step("a printer driver is installed", 0);
        return failures;
    }
    printf("PRN driver chosen: %s\n", drv);
    memset(&pi, 0, sizeof(pi));
    pi.pPrinterName = PNAME;
    pi.pPortName = PORT;
    pi.pDriverName = drv;
    pi.pPrintProcessor = "winprint";
    pi.pDatatype = "RAW";
    pi.Attributes = 0;
    ph = AddPrinterA(NULL, 2, (LPBYTE)&pi);
    if (ph == NULL && GetLastError() == ERROR_PRINTER_ALREADY_EXISTS) {
        ph = NULL;
    }
    if (ph != NULL) ClosePrinter(ph);
    step("AddPrinter on " PORT, ph != NULL || GetLastError() == ERROR_PRINTER_ALREADY_EXISTS);
    if (!OpenPrinterA(PNAME, &ph, NULL)) {
        step("OpenPrinter", 0);
        return failures;
    }
    step("OpenPrinter", 1);
    for (i = 0; i < JOBLEN; ++i) data[i] = (char)((i % 50) == 49 ? '\n' : 'A' + (int)(i % 26));
    /* the nonce overlay: "RDCU-" + 16 hex digits + "-" in bytes 0 to 21 (none of them is a line end) */
    memcpy(data, "RDCU-", 5);
    memcpy(data + 5, nonce, 16);
    data[21] = '-';
    printf("PRN nonce %s\n", nonce);
    di.pDocName = "rdc spooler reading";
    di.pOutputFile = NULL;
    di.pDatatype = "RAW";
    did = StartDocPrinterA(ph, 1, (LPBYTE)&di);
    step("StartDocPrinter", did != 0);
    if (did != 0) {
        step("StartPagePrinter", StartPagePrinter(ph) != 0);
        step("WritePrinter 1000 bytes", WritePrinter(ph, data, JOBLEN, &wrote) && wrote == JOBLEN);
        step("EndPagePrinter", EndPagePrinter(ph) != 0);
        step("EndDocPrinter", EndDocPrinter(ph) != 0);
    }
    /* the spooler hands the job to the port monitor; wait until it has no job left (up to 120 s) */
    t0 = GetTickCount();
    while (GetTickCount() - t0 < 120000UL) {
        DWORD need = 0, n = 0, err;
        BYTE *jb;
        BOOL r = EnumJobsA(ph, 0, 16, 1, NULL, 0, &need, &n);
        err = GetLastError();
        if (r) {
            /* the call succeeded with no buffer: the queue holds no job */
            if (++idle >= 3) break;
        } else if (err == ERROR_INSUFFICIENT_BUFFER && need > 0) {
            JOB_INFO_1A *j;
            idle = 0;
            jb = (BYTE *)LocalAlloc(LPTR, need);
            if (jb == NULL) {
                step("EnumJobs buffer", 0);
                break;
            }
            if (EnumJobsA(ph, 0, 16, 1, jb, need, &need, &n)) {
                if (n) {
                    j = (JOB_INFO_1A *)jb;
                    printf("PRN job %lu status %08lx pages %lu\n", j->JobId, j->Status, j->PagesPrinted);
                    fflush(stdout);
                }
            } else {
                step("EnumJobs with a buffer", 0);
                LocalFree(jb);
                break;
            }
            LocalFree(jb);
        } else {
            /* any other failure is a failed call, never an empty queue */
            SetLastError(err);
            step("EnumJobs", 0);
            break;
        }
        Sleep(2000);
    }
    step("the spooler's job list is empty", idle >= 3);
    {
        DWORD need = 0;
        BYTE *pb;
        GetPrinterA(ph, 2, NULL, 0, &need);
        pb = (BYTE *)LocalAlloc(LPTR, need ? need : 1);
        if (pb && GetPrinterA(ph, 2, pb, need, &need)) {
            PRINTER_INFO_2A *q = (PRINTER_INFO_2A *)pb;
            /* the queue's own driver and port, read back from the spooler (not the names this tool asked for) */
            printf("PRN printer status %08lx jobs %lu port %s driver %s\n", q->Status, q->cJobs,
                   q->pPortName ? q->pPortName : "(none)", q->pDriverName ? q->pDriverName : "(none)");
            step("GetPrinter reports no job", q->cJobs == 0);
        } else {
            step("GetPrinter", 0);
        }
        if (pb) LocalFree(pb);
    }
    ClosePrinter(ph);
    return failures;
}

int main(int argc, char **argv)
{
    int rc;
    if (argc < 2) {
        printf("usage: PRNJOB port | list | adddrv | job\n");
        return 2;
    }
    if (_stricmp(argv[1], "port") == 0) rc = doPort();
    else if (_stricmp(argv[1], "list") == 0) rc = doList();
    else if (_stricmp(argv[1], "adddrv") == 0) rc = doAddDrv();
    else if (_stricmp(argv[1], "job") == 0) rc = doJob(argc > 2 && strlen(argv[2]) == 16 ? argv[2] : "0000000000000000");
    else {
        printf("usage: PRNJOB port | list | adddrv | job\n");
        return 2;
    }
    printf("PRN END failures %d\n", failures);
    return rc ? 1 : 0;
}
