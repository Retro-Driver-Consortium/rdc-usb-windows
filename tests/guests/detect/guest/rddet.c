/*
 * rddet.c - the read-only probe of the USB stack detection readings
 * (tests/guests/detect/README.md). Test code only: it reads, per PCI USB
 * host controller, what the installer's detection (design record 0002,
 * sections 7 and 8) would read, and writes it as text lines. It changes
 * nothing: every registry key is opened for reading, no device or service
 * is touched.
 *
 *   RDDET [file]     the report to the file (appended), else to stdout
 *
 * One image runs on Windows 98, 98 SE, ME, NT 3.51, NT 4.0 and 2000 to 10
 * (the x86 build; an amd64 build of the same source for 64-bit Windows).
 * Only kernel32, advapi32 and user32 calls that NT 3.51 has are imported;
 * the configuration manager (CFGMGR32.DLL), the service controller's
 * newer calls, VERSION.DLL and IsWow64Process are looked up at run time,
 * so a system without them still gets the registry's half of the report.
 * No C run time library.
 *
 * Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
 */

#include <windows.h>
#include <stdarg.h>

/* ------------------------------------------------------------------ text */

static HANDLE Out;
static char OBuf[8192];
static int OLen;

static int Len(const char *s)
{
    int n = 0;
    while (s[n]) {
        n++;
    }
    return n;
}

static char Up(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c;
}

static int SameI(const char *a, const char *b)
{
    while (*a && Up(*a) == Up(*b)) {
        a++;
        b++;
    }
    return Up(*a) == Up(*b);
}

static int StartsI(const char *s, const char *p)
{
    while (*p) {
        if (Up(*s) != Up(*p)) {
            return 0;
        }
        s++;
        p++;
    }
    return 1;
}

static int HasI(const char *s, const char *p)
{
    for (; *s; s++) {
        if (StartsI(s, p)) {
            return 1;
        }
    }
    return 0;
}

static void Cpy(char *d, const char *s, int n)
{
    int i = 0;
    while (s[i] && i < n - 1) {
        d[i] = s[i];
        i++;
    }
    d[i] = 0;
}

static void Cat(char *d, const char *s, int n)
{
    int l = Len(d);
    Cpy(d + l, s, n - l);
}

static void Flush(void)
{
    DWORD w;
    if (OLen) {
        WriteFile(Out, OBuf, OLen, &w, NULL);
        OLen = 0;
    }
}

static void PutC(char c)
{
    if (OLen >= (int)sizeof(OBuf)) {
        Flush();
    }
    OBuf[OLen++] = c;
}

static void Put(const char *s)
{
    while (*s) {
        PutC(*s++);
    }
}

/* A value's text, every byte outside printable ASCII written as \xHH. */
static void PutEsc(const char *s, int n)
{
    static const char hex[] = "0123456789ABCDEF";
    int i;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c >= 0x20 && c < 0x7F) {
            PutC((char)c);
        } else {
            PutC('\\');
            PutC('x');
            PutC(hex[c >> 4]);
            PutC(hex[c & 15]);
        }
    }
}

static void Pf(const char *fmt, ...)
{
    char b[1100];
    va_list a;
    va_start(a, fmt);
    wvsprintfA(b, fmt, a);
    va_end(a);
    Put(b);
}

static void Nl(void)
{
    PutC('\r');
    PutC('\n');
}

/* ------------------------------------------------------------- run time */

typedef DWORD DEVINST;
typedef DWORD CONFIGRET;
typedef CONFIGRET (WINAPI *PF_LOCATE)(DEVINST *, char *, ULONG);
typedef CONFIGRET (WINAPI *PF_REL)(DEVINST *, DEVINST, ULONG);
typedef CONFIGRET (WINAPI *PF_ID)(DEVINST, char *, ULONG, ULONG);
typedef CONFIGRET (WINAPI *PF_STATUS)(ULONG *, ULONG *, DEVINST, ULONG);
typedef CONFIGRET (WINAPI *PF_PROP)(DEVINST, ULONG, ULONG *, void *, ULONG *, ULONG);
typedef BOOL (WINAPI *PF_VERSIONEX)(OSVERSIONINFOA *);
typedef BOOL (WINAPI *PF_WOW)(HANDLE, BOOL *);
typedef BOOL (WINAPI *PF_WOWOFF)(void **);
typedef DWORD (WINAPI *PF_FVSIZE)(char *, DWORD *);
typedef BOOL (WINAPI *PF_FVINFO)(char *, DWORD, DWORD, void *);
typedef BOOL (WINAPI *PF_VQV)(void *, char *, void **, UINT *);

static PF_LOCATE CmLocate;
static PF_REL CmChild, CmSibling;
static PF_ID CmId;
static PF_STATUS CmStatus;
static PF_PROP CmProp;
static PF_FVSIZE FvSize;
static PF_FVINFO FvInfo;
static PF_VQV Vqv;

static int Is9x;
static DWORD Major, Minor, Build;
static char WinDir[MAX_PATH];
static char EnumRoot[64];
static char ClassRoot[80];

static void *Mem(DWORD n)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n);
}

static void Free(void *p)
{
    HeapFree(GetProcessHeap(), 0, p);
}

/* ------------------------------------------------------------- registry */

#define VBUF 16384

/* A value's data as text: strings as they are, a multi-string's items
 * between "|" with their count, a DWORD in hex, binary in hex bytes (the
 * first 64), with the registry type and the length in bytes. */
static void PutData(DWORD type, const unsigned char *d, DWORD n)
{
    DWORD i;
    Pf("[t%lu n%lu] ", type, n);
    if (type == REG_SZ || type == REG_EXPAND_SZ) {
        int l = 0;
        while (l < (int)n && d[l]) {
            l++;
        }
        PutEsc((const char *)d, l);
    } else if (type == REG_MULTI_SZ) {
        int items = 0;
        DWORD p = 0;
        while (p < n && d[p]) {
            int l = 0;
            while (p + l < n && d[p + l]) {
                l++;
            }
            if (items) {
                Put(" | ");
            }
            PutEsc((const char *)d + p, l);
            items++;
            p += l + 1;
        }
        Pf(" {%d items}", items);
    } else if (type == REG_DWORD && n == 4) {
        Pf("0x%08lX", *(const DWORD *)d);
    } else {
        for (i = 0; i < n && i < 64; i++) {
            Pf("%02X", d[i]);
            if (i + 1 < n && i < 63) {
                PutC(',');
            }
        }
        if (n > 64) {
            Pf("...(+%lu)", n - 64);
        }
    }
}

static LONG Open(HKEY root, const char *path, HKEY *k)
{
    return RegOpenKeyExA(root, path, 0, KEY_READ, k);
}

/* One named value, read into buf (zero-terminated); returns its type or 0. */
static DWORD Get(HKEY k, const char *name, unsigned char *buf, DWORD size, DWORD *len)
{
    DWORD type = 0;
    DWORD n = size - 2;
    if (RegQueryValueExA(k, name, NULL, &type, buf, &n) != ERROR_SUCCESS) {
        if (len) {
            *len = 0;
        }
        buf[0] = 0;
        return 0;
    }
    buf[n] = 0;
    buf[n + 1] = 0;
    if (len) {
        *len = n;
    }
    return type ? type : REG_NONE + 100;
}

static void DumpValues(HKEY k, const char *prefix)
{
    char name[300];
    unsigned char *data = (unsigned char *)Mem(VBUF);
    DWORD i;
    if (!data) {
        return;
    }
    for (i = 0;; i++) {
        DWORD nl = sizeof(name), dl = VBUF, type = 0;
        LONG r = RegEnumValueA(k, i, name, &nl, NULL, &type, data, &dl);
        if (r == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (r != ERROR_SUCCESS) {
            Pf("%s! enum value %lu error %ld", prefix, i, r);
            Nl();
            break;
        }
        /* Never written: a machine's identity. */
        if (SameI(name, "ProductId") || SameI(name, "RegisteredOwner")
            || SameI(name, "RegisteredOrganization") || SameI(name, "DigitalProductId")) {
            continue;
        }
        Pf("%s%s = ", prefix, name[0] ? name : "(default)");
        PutData(type, data, dl);
        Nl();
    }
    Free(data);
}

static void DumpKey(HKEY root, const char *path, const char *prefix)
{
    HKEY k;
    LONG r = Open(root, path, &k);
    if (r != ERROR_SUCCESS) {
        Pf("%s! open %s error %ld", prefix, path, r);
        Nl();
        return;
    }
    DumpValues(k, prefix);
    RegCloseKey(k);
}

/* A whole subtree, keys and values, to a depth. */
static void DumpTree(HKEY root, const char *path, int depth)
{
    HKEY k;
    char *sub;
    char *child;
    DWORD i;
    LONG r = Open(root, path, &k);
    Pf("key %s", path);
    if (r != ERROR_SUCCESS) {
        Pf(" ! open error %ld", r);
        Nl();
        return;
    }
    Nl();
    DumpValues(k, "  ");
    sub = (char *)Mem(600);
    child = (char *)Mem(1200);
    if (sub && child && depth > 0) {
        for (i = 0;; i++) {
            DWORD n = 600;
            FILETIME ft;
            if (RegEnumKeyExA(k, i, sub, &n, NULL, NULL, NULL, &ft) != ERROR_SUCCESS) {
                break;
            }
            Cpy(child, path, 1200);
            Cat(child, "\\", 1200);
            Cat(child, sub, 1200);
            DumpTree(root, child, depth - 1);
        }
    }
    if (sub) {
        Free(sub);
    }
    if (child) {
        Free(child);
    }
    RegCloseKey(k);
}

/* ----------------------------------------------------------------- files */

static void FileFacts(const char *path, const char *prefix)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(path, &fd);
    Pf("%sfile %s", prefix, path);
    if (h == INVALID_HANDLE_VALUE) {
        Pf(" absent (error %lu)", GetLastError());
        Nl();
        return;
    }
    FindClose(h);
    Pf(" present size %lu", fd.nFileSizeLow);
    if (FvSize && FvInfo && Vqv) {
        DWORD dummy = 0;
        DWORD n = FvSize((char *)path, &dummy);
        if (n) {
            void *b = Mem(n + 16);
            VS_FIXEDFILEINFO *fi = NULL;
            UINT fl = 0;
            if (b && FvInfo((char *)path, 0, n, b) && Vqv(b, "\\", (void **)&fi, &fl) && fi) {
                Pf(" version %u.%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS),
                   HIWORD(fi->dwFileVersionLS), LOWORD(fi->dwFileVersionLS));
            }
            if (b) {
                Free(b);
            }
        } else {
            Put(" no version resource");
        }
    }
    Nl();
}

/* A driver file named by a service's ImagePath, or by the service's name. */
static void ImageFile(const char *image, const char *svc, char *out, int n)
{
    if (!image || !image[0]) {
        Cpy(out, WinDir, n);
        Cat(out, Is9x ? "\\SYSTEM32\\DRIVERS\\" : "\\system32\\drivers\\", n);
        Cat(out, svc, n);
        Cat(out, ".sys", n);
    } else if (StartsI(image, "\\SystemRoot\\")) {
        Cpy(out, WinDir, n);
        Cat(out, image + 11, n);
    } else if (StartsI(image, "%SystemRoot%\\")) {
        Cpy(out, WinDir, n);
        Cat(out, image + 12, n);
    } else if (StartsI(image, "\\??\\")) {
        Cpy(out, image + 4, n);
    } else if (image[1] == ':') {
        Cpy(out, image, n);
    } else {
        Cpy(out, WinDir, n);
        Cat(out, "\\", n);
        Cat(out, image, n);
    }
}

static void ListDir(const char *pattern, const char *prefix)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    int count = 0;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                Pf("%s%s size %lu", prefix, fd.cFileName, fd.nFileSizeLow);
                Nl();
                count++;
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    Pf("%s(%d files match %s)", prefix, count, pattern);
    Nl();
}

/* ------------------------------------------------------ the services */

typedef SC_HANDLE (WINAPI *PF_OSCM)(char *, char *, DWORD);
typedef SC_HANDLE (WINAPI *PF_OSVC)(SC_HANDLE, char *, DWORD);
typedef BOOL (WINAPI *PF_QSS)(SC_HANDLE, SERVICE_STATUS *);
typedef BOOL (WINAPI *PF_CSH)(SC_HANDLE);
static PF_OSCM ScOpenManager;
static PF_OSVC ScOpen;
static PF_QSS ScQuery;
static PF_CSH ScClose;

static void ServiceFacts(const char *svc, const char *prefix)
{
    char path[400];
    char file[MAX_PATH];
    unsigned char *v;
    HKEY k;
    LONG r;
    Cpy(path, "SYSTEM\\CurrentControlSet\\Services\\", 400);
    Cat(path, svc, 400);
    r = Open(HKEY_LOCAL_MACHINE, path, &k);
    Pf("%sservice %s", prefix, svc);
    if (r != ERROR_SUCCESS) {
        Pf(" key absent (error %ld)", r);
        Nl();
        return;
    }
    Nl();
    {
        char p2[64];
        Cpy(p2, prefix, 60);
        Cat(p2, "  ", 64);
        DumpValues(k, p2);
    }
    v = (unsigned char *)Mem(VBUF);
    if (v) {
        Get(k, "ImagePath", v, VBUF, NULL);
        ImageFile((char *)v, svc, file, MAX_PATH);
        FileFacts(file, prefix);
        Free(v);
    }
    RegCloseKey(k);
    if (ScOpenManager && ScOpen && ScQuery && ScClose) {
        SC_HANDLE m = ScOpenManager(NULL, NULL, GENERIC_READ);
        if (m) {
            SC_HANDLE s = ScOpen(m, (char *)svc, SERVICE_QUERY_STATUS);
            if (s) {
                SERVICE_STATUS st;
                if (ScQuery(s, &st)) {
                    Pf("%sservice state %lu exit %lu", prefix, st.dwCurrentState, st.dwWin32ExitCode);
                } else {
                    Pf("%sservice state ! query error %lu", prefix, GetLastError());
                }
                ScClose(s);
            } else {
                Pf("%sservice state ! open error %lu", prefix, GetLastError());
            }
            ScClose(m);
            Nl();
        }
    }
}

/* ---------------------------------------------- the configuration manager */

static const struct {
    ULONG id;
    const char *name;
} Props[] = {
    { 0x01, "DeviceDesc" }, { 0x02, "HardwareID" }, { 0x03, "CompatibleIDs" },
    { 0x05, "Service" }, { 0x08, "Class" }, { 0x09, "ClassGUID" }, { 0x0A, "Driver" },
    { 0x0B, "ConfigFlags" }, { 0x0C, "Mfg" }, { 0x0D, "FriendlyName" },
    { 0x0E, "LocationInformation" }, { 0x12, "UpperFilters" }, { 0x13, "LowerFilters" },
};

static void CmProps(DEVINST d, const char *prefix)
{
    unsigned char *b = (unsigned char *)Mem(VBUF);
    int i;
    if (!b || !CmProp) {
        return;
    }
    for (i = 0; i < (int)(sizeof(Props) / sizeof(Props[0])); i++) {
        ULONG type = 0, n = VBUF - 2, need = 0;
        CONFIGRET r;
        /* The size the configuration manager says the value needs, asked
         * with no buffer; then the value itself. */
        r = CmProp(d, Props[i].id, NULL, NULL, &need, 0);
        Pf("%s%s need %lu (cr %lu) ", prefix, Props[i].name, need, r);
        {
            /* volatile: the compiler would make this loop a call to memset,
             * which no C run time is here to supply. */
            volatile unsigned char *vb = b;
            ULONG z;
            for (z = 0; z < VBUF; z++) {
                vb[z] = 0;
            }
        }
        r = CmProp(d, Props[i].id, &type, b, &n, 0);
        if (r != 0) {
            Pf("= ! cr %lu", r);
        } else {
            Put("= ");
            PutData(type, b, n);
            /* A string typed REG_SZ whose buffer goes on past its first
             * zero (9x's configuration manager answers the id lists so):
             * the items after it, up to an empty one or the size the
             * manager said it needs. */
            if (type == REG_SZ) {
                ULONG p = 0, lim = (need && need < n) ? need + 1 : n;
                int more = 0;
                while (p < lim && b[p]) {
                    p++;
                }
                p++;
                while (p < lim && b[p]) {
                    int l = 0;
                    while (p + l < lim && b[p + l]) {
                        l++;
                    }
                    Put(more ? " | " : " {after the zero: ");
                    PutEsc((const char *)b + p, l);
                    more++;
                    p += l + 1;
                }
                if (more) {
                    Pf(" (%d more)}", more);
                }
            }
        }
        Nl();
    }
    Free(b);
}

static void CmNode(DEVINST d, const char *prefix, int props)
{
    char id[400];
    ULONG st = 0, pr = 0;
    CONFIGRET r;
    id[0] = 0;
    CmId(d, id, sizeof(id), 0);
    r = CmStatus(&st, &pr, d, 0);
    Pf("%snode %s status 0x%08lX problem %lu (cr %lu)", prefix, id, st, pr, r);
    Nl();
    if (props) {
        CmProps(d, prefix);
    }
}

static void CmTree(DEVINST d, int depth)
{
    DEVINST c;
    char pad[80];
    int i;
    for (i = 0; i < depth && i < 30; i++) {
        pad[2 * i] = ' ';
        pad[2 * i + 1] = ' ';
    }
    pad[2 * i] = 0;
    CmNode(d, pad, 0);
    if (CmChild(&c, d, 0) == 0) {
        do {
            CmTree(c, depth + 1);
        } while (CmSibling(&c, c, 0) == 0);
    }
}

/* ------------------------------------------------------- one controller */

static const char *TypeOf(const char *list, DWORD n, int multi)
{
    /* The type only from an exact PCI\CC_0C03xx entry (record 0002, 8.3). */
    static const struct {
        const char *id;
        const char *t;
    } T[] = { { "PCI\\CC_0C0300", "UHCI" }, { "PCI\\CC_0C0310", "OHCI" },
              { "PCI\\CC_0C0320", "EHCI" }, { "PCI\\CC_0C0330", "XHCI" } };
    char item[300];
    DWORD p = 0;
    while (p < n && list[p]) {
        int l = 0, j;
        while (p + l < n && list[p + l] && !(!multi && list[p + l] == ',')) {
            l++;
        }
        Cpy(item, list + p, l + 1 < 300 ? l + 1 : 300);
        for (j = 0; j < 4; j++) {
            if (SameI(item, T[j].id)) {
                return T[j].t;
            }
        }
        p += l + 1;
    }
    return "none";
}

static void DriverKey(const char *drv, const char *prefix)
{
    char path[400];
    unsigned char *v;
    HKEY k;
    LONG r;
    Cpy(path, ClassRoot, 400);
    Cat(path, drv, 400);
    r = Open(HKEY_LOCAL_MACHINE, path, &k);
    Pf("%sdriverkey %s", prefix, path);
    if (r != ERROR_SUCCESS) {
        Pf(" absent (error %ld)", r);
        Nl();
        return;
    }
    Nl();
    {
        char p2[64];
        Cpy(p2, prefix, 60);
        Cat(p2, "  ", 64);
        DumpValues(k, p2);
    }
    v = (unsigned char *)Mem(VBUF);
    if (v) {
        char f[MAX_PATH];
        if (Get(k, "InfPath", v, VBUF, NULL) && v[0]) {
            Cpy(f, WinDir, MAX_PATH);
            Cat(f, "\\INF\\", MAX_PATH);
            Cat(f, (char *)v, MAX_PATH);
            FileFacts(f, prefix);
            if (Is9x) {
                Cpy(f, WinDir, MAX_PATH);
                Cat(f, "\\INF\\OTHER\\", MAX_PATH);
                Cat(f, (char *)v, MAX_PATH);
                FileFacts(f, prefix);
            }
        }
        /* 9x: the WDM driver files the driver key names. */
        if (Is9x && Get(k, "NTMPDriver", v, VBUF, NULL) && v[0]) {
            char *s = (char *)v;
            while (*s) {
                char one[100];
                int l = 0;
                while (*s == ' ' || *s == ',') {
                    s++;
                }
                while (s[l] && s[l] != ' ' && s[l] != ',' && l < 99) {
                    l++;
                }
                if (!l) {
                    break;
                }
                Cpy(one, s, l + 1);
                Cpy(f, WinDir, MAX_PATH);
                Cat(f, "\\SYSTEM32\\DRIVERS\\", MAX_PATH);
                Cat(f, one, MAX_PATH);
                FileFacts(f, prefix);
                s += l;
            }
        }
        if (Is9x && Get(k, "PortDriver", v, VBUF, NULL) && v[0]) {
            Cpy(f, WinDir, MAX_PATH);
            Cat(f, "\\SYSTEM\\IOSUBSYS\\", MAX_PATH);
            Cat(f, (char *)v, MAX_PATH);
            FileFacts(f, prefix);
        }
        Free(v);
    }
    RegCloseKey(k);
}

static char CurConfig[16];

static void Controller(const char *inst)
{
    char path[600];
    unsigned char *hw, *cid, *v;
    DWORD hwn = 0, cidn = 0, hwt, cidt;
    HKEY k;
    DEVINST d;
    CONFIGRET r;

    Nl();
    Pf("[controller %s]", inst);
    Nl();
    Cpy(path, EnumRoot, 600);
    Cat(path, inst, 600);
    if (Open(HKEY_LOCAL_MACHINE, path, &k) != ERROR_SUCCESS) {
        Put("reg ! open failed");
        Nl();
        return;
    }
    DumpValues(k, "reg.");
    hw = (unsigned char *)Mem(VBUF);
    cid = (unsigned char *)Mem(VBUF);
    v = (unsigned char *)Mem(VBUF);
    if (!hw || !cid || !v) {
        RegCloseKey(k);
        return;
    }
    hwt = Get(k, "HardwareID", hw, VBUF, &hwn);
    cidt = Get(k, "CompatibleIDs", cid, VBUF, &cidn);
    Pf("type.reg hardware %s compatible %s",
       TypeOf((char *)hw, hwn, hwt == REG_MULTI_SZ), TypeOf((char *)cid, cidn, cidt == REG_MULTI_SZ));
    Nl();

    /* The hardware profile's flags: a device disabled in this profile. */
    if (Is9x) {
        Cpy(path, "Config\\", 600);
        Cat(path, CurConfig, 600);
        Cat(path, "\\Enum\\", 600);
    } else {
        Cpy(path, "SYSTEM\\CurrentControlSet\\Hardware Profiles\\Current\\System\\CurrentControlSet\\Enum\\", 600);
    }
    Cat(path, inst, 600);
    {
        HKEY p;
        if (Open(HKEY_LOCAL_MACHINE, path, &p) == ERROR_SUCCESS) {
            DumpValues(p, "profile.");
            RegCloseKey(p);
        } else {
            Put("profile. (no key)");
            Nl();
        }
    }

    if (Get(k, "Driver", v, VBUF, NULL) && v[0]) {
        DriverKey((char *)v, "");
    } else {
        Put("driverkey (no Driver value)");
        Nl();
    }
    if (!Is9x) {
        if (Get(k, "Service", v, VBUF, NULL) && v[0]) {
            ServiceFacts((char *)v, "");
        } else {
            Put("service (no Service value)");
            Nl();
        }
    }
    {
        static const char *F[] = { "LowerFilters", "UpperFilters" };
        int i;
        for (i = 0; i < 2; i++) {
            DWORD t = Get(k, F[i], v, VBUF, NULL);
            if (t == REG_MULTI_SZ) {
                char *s = (char *)v;
                while (*s) {
                    if (!Is9x) {
                        ServiceFacts(s, "filter ");
                    }
                    s += Len(s) + 1;
                }
            }
        }
    }
    RegCloseKey(k);

    if (!CmLocate) {
        Put("cm ! no configuration manager");
        Nl();
    } else {
        int how = 0;
        Cpy(path, inst, 600);
        r = CmLocate(&d, path, 0);
        if (r != 0) {
            Pf("cm.locate normal cr %lu", r);
            Nl();
            if (!Is9x) {
                r = CmLocate(&d, path, 1);  /* CM_LOCATE_DEVNODE_PHANTOM */
                how = 1;
            }
        }
        if (r != 0) {
            Pf("cm.locate %s cr %lu: not present", how ? "phantom" : "normal", r);
            Nl();
        } else {
            unsigned char *b = (unsigned char *)Mem(VBUF);
            Pf("cm.locate %s ok", how ? "phantom" : "normal");
            Nl();
            CmNode(d, "cm.", 1);
            if (b && CmProp) {
                ULONG t = 0, n = VBUF - 2;
                if (CmProp(d, 0x02, &t, b, &n, 0) == 0) {
                    Pf("type.cm hardware %s", TypeOf((char *)b, n, t == REG_MULTI_SZ));
                }
                t = 0;
                n = VBUF - 2;
                if (CmProp(d, 0x03, &t, b, &n, 0) == 0) {
                    Pf(" compatible %s", TypeOf((char *)b, n, t == REG_MULTI_SZ));
                }
                Nl();
            }
            if (b) {
                Free(b);
            }
            if (!how) {
                DEVINST c, g;
                if (CmChild(&c, d, 0) == 0) {
                    do {
                        CmNode(c, "child.", 1);
                        if (CmChild(&g, c, 0) == 0) {
                            do {
                                CmNode(g, "  grandchild.", 0);
                            } while (CmSibling(&g, g, 0) == 0);
                        }
                    } while (CmSibling(&c, c, 0) == 0);
                } else {
                    Put("child (none)");
                    Nl();
                }
            }
        }
    }
    Free(hw);
    Free(cid);
    Free(v);
}

/* Every instance under Enum\<bus>, each passed to fn if it qualifies. */
static int Walk(const char *bus, int (*fn)(const char *inst, HKEY k))
{
    char *path = (char *)Mem(800);
    char *dev = (char *)Mem(400);
    char *in = (char *)Mem(400);
    char *full = (char *)Mem(900);
    HKEY b, dk, ik;
    DWORD i, j;
    int count = 0;
    if (!path || !dev || !in || !full) {
        return 0;
    }
    Cpy(path, EnumRoot, 800);
    Cat(path, bus, 800);
    if (Open(HKEY_LOCAL_MACHINE, path, &b) == ERROR_SUCCESS) {
        for (i = 0;; i++) {
            DWORD n = 400;
            FILETIME ft;
            if (RegEnumKeyExA(b, i, dev, &n, NULL, NULL, NULL, &ft) != ERROR_SUCCESS) {
                break;
            }
            if (RegOpenKeyExA(b, dev, 0, KEY_READ, &dk) != ERROR_SUCCESS) {
                Pf("! open %s\\%s failed", bus, dev);
                Nl();
                continue;
            }
            for (j = 0;; j++) {
                n = 400;
                if (RegEnumKeyExA(dk, j, in, &n, NULL, NULL, NULL, &ft) != ERROR_SUCCESS) {
                    break;
                }
                Cpy(full, bus, 900);
                Cat(full, "\\", 900);
                Cat(full, dev, 900);
                Cat(full, "\\", 900);
                Cat(full, in, 900);
                if (RegOpenKeyExA(dk, in, 0, KEY_READ, &ik) == ERROR_SUCCESS) {
                    count += fn(full, ik);
                    RegCloseKey(ik);
                } else {
                    Pf("! open %s failed", full);
                    Nl();
                }
            }
            RegCloseKey(dk);
        }
        RegCloseKey(b);
    } else {
        Pf("(no %s)", path);
        Nl();
    }
    Free(path);
    Free(dev);
    Free(in);
    Free(full);
    return count;
}

static char *Found[64];
static int NFound;

static int PciOne(const char *inst, HKEY k)
{
    unsigned char *a = (unsigned char *)Mem(VBUF);
    unsigned char *b = (unsigned char *)Mem(VBUF);
    unsigned char *c = (unsigned char *)Mem(400);
    unsigned char *s = (unsigned char *)Mem(400);
    DWORD an = 0, bn = 0, i;
    int usb = 0;
    if (!a || !b || !c || !s) {
        return 0;
    }
    Get(k, "HardwareID", a, VBUF, &an);
    Get(k, "CompatibleIDs", b, VBUF, &bn);
    Get(k, "Class", c, 400, NULL);
    Get(k, Is9x ? "Driver" : "Service", s, 400, NULL);
    for (i = 0; i < an; i++) {
        if (!a[i]) {
            a[i] = ',';
        }
    }
    for (i = 0; i < bn; i++) {
        if (!b[i]) {
            b[i] = ',';
        }
    }
    usb = HasI((char *)a, "CC_0C03") || HasI((char *)b, "CC_0C03");
    Pf("pci %s class \"%s\" %s \"%s\"%s", inst, c, Is9x ? "driver" : "service", s, usb ? " USB" : "");
    Nl();
    if (usb && NFound < 64) {
        Found[NFound] = (char *)Mem(Len(inst) + 1);
        if (Found[NFound]) {
            Cpy(Found[NFound], inst, Len(inst) + 1);
            NFound++;
        }
    }
    Free(a);
    Free(b);
    Free(c);
    Free(s);
    return usb;
}

/* A USB or storage device instance: its ids, class, driver key and node. */
static int UsbOne(const char *inst, HKEY k)
{
    unsigned char *v = (unsigned char *)Mem(VBUF);
    if (!v) {
        return 0;
    }
    Nl();
    Pf("[device %s]", inst);
    Nl();
    DumpValues(k, "reg.");
    if (Get(k, "Driver", v, VBUF, NULL) && v[0]) {
        DriverKey((char *)v, "");
    }
    if (CmLocate) {
        DEVINST d;
        char id[600];
        Cpy(id, inst, 600);
        if (CmLocate(&d, id, 0) == 0) {
            CmNode(d, "cm.", 0);
        } else {
            Put("cm.node not present");
            Nl();
        }
    }
    Free(v);
    return 1;
}

static int RootOne(const char *inst, HKEY k)
{
    unsigned char *v = (unsigned char *)Mem(VBUF);
    int hit = 0;
    if (!v) {
        return 0;
    }
    /* Root-enumerated entries that belong to a USB or storage stack. */
    Get(k, "Class", v, VBUF, NULL);
    if (SameI((char *)v, "USB") || SameI((char *)v, "SCSIAdapter") || SameI((char *)v, "hdc")) {
        hit = 1;
    }
    Get(k, "HardwareID", v, VBUF, NULL);
    if (HasI((char *)v, "USB") || HasI((char *)v, "NTMAP") || HasI((char *)v, "WDMSTUB")) {
        hit = 1;
    }
    Free(v);
    return hit ? UsbOne(inst, k) : 0;
}

/* ------------------------------------------------------------- sections */

static void System(void)
{
    char b[300];
    PF_VERSIONEX vx = (PF_VERSIONEX)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetVersionExA");
    OSVERSIONINFOA o;
    PF_WOW wow = (PF_WOW)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "IsWow64Process");
    BOOL w = FALSE;
    o.dwOSVersionInfoSize = sizeof(o);
    o.szCSDVersion[0] = 0;
    if (vx && vx(&o)) {
        Is9x = o.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS;
        Major = o.dwMajorVersion;
        Minor = o.dwMinorVersion;
        Build = o.dwBuildNumber & 0xFFFF;
    } else {
        DWORD v = GetVersion();
        Is9x = (v & 0x80000000) != 0 && LOBYTE(LOWORD(v)) >= 4;
        Major = LOBYTE(LOWORD(v));
        Minor = HIBYTE(LOWORD(v));
        Build = 0;
    }
    if (wow) {
        wow(GetCurrentProcess(), &w);
    }
    GetWindowsDirectoryA(WinDir, MAX_PATH);
    Pf("RDDET 1 platform %s version %lu.%lu build %lu csd \"%s\" wow64 %d", Is9x ? "9x" : "nt", Major,
       Minor, Build, o.szCSDVersion, w ? 1 : 0);
    Nl();
    Pf("windir %s", WinDir);
    Nl();
    if (Is9x) {
        HKEY k;
        Cpy(EnumRoot, "Enum\\", 64);
        Cpy(ClassRoot, "System\\CurrentControlSet\\Services\\Class\\", 80);
        if (Open(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion", &k) == ERROR_SUCCESS) {
            static const char *N[] = { "Version", "VersionNumber", "SubVersionNumber", "ProductName" };
            int i;
            for (i = 0; i < 4; i++) {
                unsigned char v[300];
                DWORD n;
                DWORD t = Get(k, N[i], v, sizeof(v), &n);
                Pf("os.%s = ", N[i]);
                if (t) {
                    PutData(t, v, n);
                }
                Nl();
            }
            RegCloseKey(k);
        }
        if (Open(HKEY_LOCAL_MACHINE, "System\\CurrentControlSet\\Control\\IDConfigDB", &k) == ERROR_SUCCESS) {
            unsigned char v[64];
            Get(k, "CurrentConfig", v, sizeof(v), NULL);
            Cpy(CurConfig, (char *)v, 16);
            RegCloseKey(k);
        }
        if (!CurConfig[0]) {
            Cpy(CurConfig, "0001", 16);
        }
        Pf("os.CurrentConfig = %s", CurConfig);
        Nl();
    } else {
        HKEY k;
        Cpy(EnumRoot, "SYSTEM\\CurrentControlSet\\Enum\\", 64);
        Cpy(ClassRoot, "SYSTEM\\CurrentControlSet\\Control\\Class\\", 80);
        if (Open(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows NT\\CurrentVersion", &k) == ERROR_SUCCESS) {
            static const char *N[] = { "ProductName", "CurrentVersion", "CurrentBuildNumber", "CSDVersion",
                                       "CurrentType", "ReleaseId", "UBR" };
            int i;
            for (i = 0; i < 7; i++) {
                unsigned char v[300];
                DWORD n;
                DWORD t = Get(k, N[i], v, sizeof(v), &n);
                Pf("os.%s = ", N[i]);
                if (t) {
                    PutData(t, v, n);
                }
                Nl();
            }
            RegCloseKey(k);
        }
        b[0] = 0;
        GetEnvironmentVariableA("PROCESSOR_ARCHITECTURE", b, sizeof(b));
        Pf("os.PROCESSOR_ARCHITECTURE = %s", b);
        Nl();
    }
}

static void LoadRunTime(void)
{
    HMODULE c = LoadLibraryA("CFGMGR32.DLL");
    HMODULE v = LoadLibraryA("VERSION.DLL");
    HMODULE a = GetModuleHandleA("ADVAPI32.DLL");
    if (c) {
        CmLocate = (PF_LOCATE)GetProcAddress(c, "CM_Locate_DevNodeA");
        CmChild = (PF_REL)GetProcAddress(c, "CM_Get_Child");
        CmSibling = (PF_REL)GetProcAddress(c, "CM_Get_Sibling");
        CmId = (PF_ID)GetProcAddress(c, "CM_Get_Device_IDA");
        CmStatus = (PF_STATUS)GetProcAddress(c, "CM_Get_DevNode_Status");
        CmProp = (PF_PROP)GetProcAddress(c, "CM_Get_DevNode_Registry_PropertyA");
        if (!CmChild || !CmSibling || !CmId || !CmStatus) {
            CmLocate = NULL;
        }
    }
    if (v) {
        FvSize = (PF_FVSIZE)GetProcAddress(v, "GetFileVersionInfoSizeA");
        FvInfo = (PF_FVINFO)GetProcAddress(v, "GetFileVersionInfoA");
        Vqv = (PF_VQV)GetProcAddress(v, "VerQueryValueA");
    }
    if (a) {
        ScOpenManager = (PF_OSCM)GetProcAddress(a, "OpenSCManagerA");
        ScOpen = (PF_OSVC)GetProcAddress(a, "OpenServiceA");
        ScQuery = (PF_QSS)GetProcAddress(a, "QueryServiceStatus");
        ScClose = (PF_CSH)GetProcAddress(a, "CloseServiceHandle");
    }
    Pf("runtime cfgmgr32 %s cm %s cm_prop %s version.dll %s scm %s", c ? "loaded" : "absent",
       CmLocate ? "yes" : "no", CmProp ? "yes" : "no", FvInfo ? "yes" : "no", ScQuery ? "yes" : "no");
    Nl();
}

/* Services that name USB or a USB stack, from the registry. */
static void UsbServices(void)
{
    HKEY b;
    DWORD i;
    char name[300];
    Nl();
    Put("[services]");
    Nl();
    if (Open(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Services", &b) != ERROR_SUCCESS) {
        return;
    }
    for (i = 0;; i++) {
        DWORD n = sizeof(name);
        FILETIME ft;
        HKEY k;
        unsigned char v[600];
        int hit;
        if (RegEnumKeyExA(b, i, name, &n, NULL, NULL, NULL, &ft) != ERROR_SUCCESS) {
            break;
        }
        hit = HasI(name, "usb") || HasI(name, "uhc") || HasI(name, "ohc") || HasI(name, "ehc")
              || HasI(name, "xhc") || HasI(name, "rdcu") || HasI(name, "hcd") || HasI(name, "ucx")
              || HasI(name, "openhci");
        if (!hit && Is9x) {
            continue;
        }
        if (!hit && RegOpenKeyExA(b, name, 0, KEY_READ, &k) == ERROR_SUCCESS) {
            Get(k, "ImagePath", v, sizeof(v), NULL);
            hit = HasI((char *)v, "usb") || HasI((char *)v, "hci");
            RegCloseKey(k);
        }
        if (hit) {
            ServiceFacts(name, "");
        }
    }
    RegCloseKey(b);
}

static void Files(void)
{
    static const char *Drv[] = {
        "usbd.sys", "usbhub.sys", "uhcd.sys", "openhci.sys", "usbport.sys", "usbuhci.sys", "usbohci.sys",
        "usbehci.sys", "usbhub20.sys", "usbccgp.sys", "usbstor.sys", "usbntmap.sys", "ntmap.sys",
        "usbauth.sys", "usbu2a.sys", "wdmstub.sys", "qv2kux.sys", "usbxhci.sys", "ucx01000.sys",
        "usbhub3.sys", "usbd98.sys", "usbhub98.sys", "usbnt.sys", "rdcuxhci.sys", "rdcuhlpr.sys",
        "rdcuusb.sys", "xhci98.sys", "usbdstub.sys", "hidusb.sys", "usbscan.sys", NULL };
    static const char *Inf[] = { "usb.inf", "usb2.inf", "usbport.inf", "usbstor.inf", "usbntmap.inf",
                                 "ntmap.inf", "nodriver.inf", "_usb2un.inf", "_nusb.inf", "1394.inf",
                                 "usbxhci.inf", NULL };
    static const char *Sub[] = { "usbmphlp.pdr", "ntmaphlp.pdr", "disktsd.vxd", "cdvsd.vxd", NULL };
    char f[MAX_PATH];
    int i;
    Nl();
    Put("[files]");
    Nl();
    for (i = 0; Drv[i]; i++) {
        Cpy(f, WinDir, MAX_PATH);
        Cat(f, Is9x ? "\\SYSTEM32\\DRIVERS\\" : "\\system32\\drivers\\", MAX_PATH);
        Cat(f, Drv[i], MAX_PATH);
        FileFacts(f, "");
    }
    for (i = 0; Inf[i]; i++) {
        Cpy(f, WinDir, MAX_PATH);
        Cat(f, "\\INF\\", MAX_PATH);
        Cat(f, Inf[i], MAX_PATH);
        FileFacts(f, "");
    }
    if (Is9x) {
        for (i = 0; Sub[i]; i++) {
            Cpy(f, WinDir, MAX_PATH);
            Cat(f, "\\SYSTEM\\IOSUBSYS\\", MAX_PATH);
            Cat(f, Sub[i], MAX_PATH);
            FileFacts(f, "");
        }
        Cpy(f, WinDir, MAX_PATH);
        Cat(f, "\\INF\\OTHER\\*.*", MAX_PATH);
        ListDir(f, "inf-other ");
        Cpy(f, WinDir, MAX_PATH);
        Cat(f, "\\OPTIONS\\CABS\\*.*", MAX_PATH);
        ListDir(f, "cabs ");
    } else {
        Cpy(f, WinDir, MAX_PATH);
        Cat(f, "\\inf\\oem*.inf", MAX_PATH);
        ListDir(f, "oem ");
    }
}

/* 9x: the configuration manager's view as the dynamic registry holds it. */
static void DynData(void)
{
    HKEY b;
    DWORD i;
    char name[64];
    char path[200];
    Nl();
    Put("[dyn]");
    Nl();
    if (Open(HKEY_DYN_DATA, "Config Manager\\Enum", &b) != ERROR_SUCCESS) {
        Put("! no Config Manager\\Enum");
        Nl();
        return;
    }
    for (i = 0;; i++) {
        DWORD n = sizeof(name);
        FILETIME ft;
        HKEY k;
        if (RegEnumKeyExA(b, i, name, &n, NULL, NULL, NULL, &ft) != ERROR_SUCCESS) {
            break;
        }
        Cpy(path, "Config Manager\\Enum\\", 200);
        Cat(path, name, 200);
        if (Open(HKEY_DYN_DATA, path, &k) == ERROR_SUCCESS) {
            unsigned char hk[400];
            unsigned char st[16];
            unsigned char pr[16];
            DWORD sn = 0, pn = 0;
            Get(k, "HardWareKey", hk, sizeof(hk), NULL);
            Get(k, "Status", st, sizeof(st), &sn);
            Get(k, "Problem", pr, sizeof(pr), &pn);
            Pf("dyn %s %s status 0x%08lX problem %lu", name, hk, sn >= 4 ? *(DWORD *)st : 0xFFFFFFFF,
               pn >= 4 ? *(DWORD *)pr : 0xFFFFFFFF);
            Nl();
            RegCloseKey(k);
        }
    }
    RegCloseKey(b);
}

/* ---------------------------------------------------------------- entry */

static int Main(void)
{
    char *cmd = GetCommandLineA();
    char file[MAX_PATH];
    int q = 0, i;
    /* The first argument after the program's own name, if any. */
    while (*cmd && (q || *cmd != ' ')) {
        if (*cmd == '"') {
            q = !q;
        }
        cmd++;
    }
    while (*cmd == ' ') {
        cmd++;
    }
    for (i = 0; cmd[i] && cmd[i] != ' ' && i < MAX_PATH - 1; i++) {
        file[i] = cmd[i];
    }
    file[i] = 0;
    if (file[0]) {
        Out = CreateFileA(file, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (Out == INVALID_HANDLE_VALUE) {
            return 2;
        }
        SetFilePointer(Out, 0, NULL, FILE_END);
    } else {
        Out = GetStdHandle(STD_OUTPUT_HANDLE);
    }

    System();
    LoadRunTime();
    if (!Is9x) {
        /* 64-bit Windows: this x86 image reads System32, not SysWOW64. */
        PF_WOWOFF off = (PF_WOWOFF)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"),
                                                  "Wow64DisableWow64FsRedirection");
        void *old = NULL;
        if (off) {
            off(&old);
        }
    }

    Nl();
    Put("[pci]");
    Nl();
    Walk("PCI", PciOne);
    for (i = 0; i < NFound; i++) {
        Controller(Found[i]);
    }

    /* Root hubs and every USB device, present or left behind. */
    Nl();
    Put("[usb]");
    Nl();
    Walk("USB", UsbOne);
    Walk("USBSTOR", UsbOne);
    Walk("ROOT", RootOne);
    Flush();

    UsbServices();
    Files();
    if (Is9x) {
        DynData();
    }
    if (!Is9x && Major < 5) {
        /* No Plug and Play: what the registry holds about the hardware and
         * who claimed which resources. */
        Nl();
        Put("[legacy]");
        Nl();
        DumpTree(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System", 6);
        DumpTree(HKEY_LOCAL_MACHINE, "HARDWARE\\RESOURCEMAP", 4);
        DumpTree(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP", 3);
    }
    if (CmLocate) {
        DEVINST root;
        Nl();
        Put("[tree]");
        Nl();
        if (CmLocate(&root, NULL, 0) == 0) {
            CmTree(root, 0);
        }
    }
    Nl();
    Put("RDDET END");
    Nl();
    Flush();
    if (file[0]) {
        CloseHandle(Out);
    }
    return 0;
}

void __cdecl mainCRTStartup(void)
{
    ExitProcess((UINT)Main());
}
