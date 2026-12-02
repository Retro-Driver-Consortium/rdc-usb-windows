/* Win9x CONFIGMG and Enum evidence, compiled into GUIEJ so the journal has a
   single writer. Two chains: the leg's target and, for leg D, the second disk.

   Hash tags (verdict.py reads them):
     AHASH  the ACTIVE image: the file the registry names for a live devnode
            (Services\Class\<Driver>\NTMPDriver, loaded by NTKERN from
            %windir%\SYSTEM32\DRIVERS) and the IOS port drivers, which IOS
            loads from SYSTEM\IOSUBSYS
     IMAGE  the image of the process that owns the Tree window (Toolhelp)
     SELF   GUIEJ.EXE; RUNHELP the running E0HELP process; RUNENTRY the file the Run
            value E0LEG names (recorded, not the proof)
     HASH   every other copy found, so a second differing copy is visible */
typedef DWORD (WINAPI *LOCATE)(DWORD *, char *, DWORD);
typedef DWORD (WINAPI *REL)(DWORD *, DWORD, DWORD);
typedef DWORD (WINAPI *GETID)(DWORD, char *, DWORD, DWORD);
typedef DWORD (WINAPI *STATUS)(DWORD *, DWORD *, DWORD, DWORD);

typedef struct {
    char usb[256];
    char ids[64][256];
    BYTE disk[64];
    unsigned n;
} Chain;

static HMODULE cfgmgr;
static LOCATE cm_locate;
static REL cm_child, cm_sibling, cm_parent;
static GETID cm_id;
static STATUS cm_status;
static Chain chains[2];
static Chain *chain = &chains[0];
static char controller_class[256];
static char hashed[48][MAX_PATH];
static unsigned hashed_n;

static const char *const pdrs[] = {"rdcumsio.pdr", "rdcuasio.pdr"};
static const char *const drivers[] = {
    "rdcuxhci.sys", "rdcumsc.sys", "rdcumsio.pdr", "rdcuas.sys", "rdcuasio.pdr",
    "xhci98.sys", "xhciuas.sys", "xhciuas.pdr", "usbmphlp.pdr", "usbstor.sys",
    "usbhub.sys", "usbd.sys", "usbhub20.sys", "rdcuehci.sys", "rdcucm.sys",
    "rdcunet.sys", "rdcupfw.vxd", "rdcuuac1.sys", "rdcuptp.sys",
};

static int reg_read(HKEY root, const char *path, const char *name, char *out, DWORD cap)
{
    HKEY key;
    DWORD kind = 0, size = cap;
    LONG error;
    out[0] = 0;
    if (RegOpenKeyExA(root, path, 0, KEY_READ, &key) != ERROR_SUCCESS)
        return 0;
    error = RegQueryValueExA(key, name, NULL, &kind, (BYTE *)out, &size);
    RegCloseKey(key);
    out[cap - 1] = 0;
    if (error == ERROR_SUCCESS && (kind == REG_SZ || kind == REG_EXPAND_SZ))
        return 1;
    out[0] = 0;
    return 0;
}

typedef struct {
    DWORD h[8], words, used;
    BYTE block[64];
} Hash;

static DWORD rr(DWORD x, unsigned n) { return (x >> n) | (x << (32 - n)); }

static void hash_block(Hash *s)
{
    static const DWORD k[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
    };
    DWORD w[64], a,b,c,d,e,f,g,h,t,u,x,y;
    unsigned i;
    for (i = 0; i < 16; ++i) {
        BYTE *p = s->block + i * 4;
        w[i] = ((DWORD)p[0] << 24) | ((DWORD)p[1] << 16) | ((DWORD)p[2] << 8) | p[3];
    }
    for (; i < 64; ++i) {
        x = w[i-15]; y = w[i-2];
        w[i] = w[i-16] + (rr(x,7)^rr(x,18)^(x>>3)) + w[i-7] + (rr(y,17)^rr(y,19)^(y>>10));
    }
    a=s->h[0]; b=s->h[1]; c=s->h[2]; d=s->h[3];
    e=s->h[4]; f=s->h[5]; g=s->h[6]; h=s->h[7];
    for (i = 0; i < 64; ++i) {
        t = h + (rr(e,6)^rr(e,11)^rr(e,25)) + ((e&f)^(~e&g)) + k[i] + w[i];
        u = (rr(a,2)^rr(a,13)^rr(a,22)) + ((a&b)^(a&c)^(b&c));
        h=g; g=f; f=e; e=d+t; d=c; c=b; b=a; a=t+u;
    }
    s->h[0]+=a; s->h[1]+=b; s->h[2]+=c; s->h[3]+=d;
    s->h[4]+=e; s->h[5]+=f; s->h[6]+=g; s->h[7]+=h;
    s->used = 0;
}

/* Emits "<tag> tick digest path"; returns 0 when the file cannot be read. */
static int hash_tag(const char *tag, const char *path)
{
    static BYTE buf[4096];
    Hash s = {{0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19},0,0,{0}};
    char digest[65];
    DWORD i, n, bits;
    BOOL ok;
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    while ((ok = ReadFile(f, buf, sizeof(buf), &n, NULL)) && n) {
        s.words += n;
        for (i = 0; i < n; ++i) {
            s.block[s.used++] = buf[i];
            if (s.used == 64)
                hash_block(&s);
        }
    }
    CloseHandle(f);
    if (!ok || s.words > 0x1fffffffUL) {
        emit("E0 GUIEJ ERROR %lu could not read %s", GetTickCount(), path);
        return 0;
    }
    bits = s.words << 3;
    s.block[s.used++] = 0x80;
    if (s.used > 56) {
        ZeroMemory(s.block + s.used, 64 - s.used);
        hash_block(&s);
    }
    ZeroMemory(s.block + s.used, 64 - s.used);
    for (i = 0; i < 4; ++i)
        s.block[63-i] = (BYTE)(bits >> (i*8));
    hash_block(&s);
    for (i = 0; i < 8; ++i)
        sprintf(digest + 8*i, "%08lx", s.h[i]);
    emit("E0 GUIEJ %s %lu %s %s", tag, GetTickCount(), digest, path);
    return 1;
}

static void hash_file(const char *path)
{
    hash_tag("HASH", path);
}

static void active(const char *role, const char *id, const char *path)
{
    unsigned i;
    for (i = 0; i < hashed_n; ++i)
        if (!_stricmp(hashed[i], path))
            return;
    if (hashed_n < sizeof(hashed) / sizeof(hashed[0]))
        strcpy(hashed[hashed_n++], path);
    emit("E0 GUIEJ ACTIVE %lu role=%s id=%s path=%s", GetTickCount(), role, id, path);
    if (!hash_tag("AHASH", path)) {
        if (strcmp(role, "ios"))
            emit("E0 GUIEJ ERROR %lu active image missing: %s", GetTickCount(), path);
        else
            emit("E0 GUIEJ ABSENT %lu %s", GetTickCount(), path);
    }
}

static void binding(const char *id, const char *evidence, DWORD status, DWORD problem)
{
    char path[512], link[256], cls[80], owner[256], loader[100], desc[256], parent[256];
    char windir[MAX_PATH], image[MAX_PATH + 300];
    sprintf(path, "Enum\\%s", id);
    reg_read(HKEY_LOCAL_MACHINE, path, "Driver", link, sizeof(link));
    reg_read(HKEY_LOCAL_MACHINE, path, "Class", cls, sizeof(cls));
    reg_read(HKEY_LOCAL_MACHINE, path, "DeviceDesc", desc, sizeof(desc));
    reg_read(HKEY_LOCAL_MACHINE, path, "Parent", parent, sizeof(parent));
    sprintf(path, "System\\CurrentControlSet\\Services\\Class\\%s", link);
    reg_read(HKEY_LOCAL_MACHINE, path, "NTMPDriver", owner, sizeof(owner));
    reg_read(HKEY_LOCAL_MACHINE, path, "DevLoader", loader, sizeof(loader));
    emit("E0 GUIEJ %s %lu id=%s | class=%s | driver=%s | owner=%s | loader=%s | parent=%s | status=%08lX problem=%lu | %s",
         evidence, GetTickCount(), id, cls, link, owner, loader, parent, status, problem, desc);
    if (!strcmp(evidence, "LIVE") && chain->n)
        chain->disk[chain->n - 1] = (BYTE)(!_stricmp(cls, "DiskDrive") ||
            find_text(id, "RDCUMS\\GENDISK\\") == id ||
            find_text(id, "RDCUUAS\\IOSDISK\\") == id);
    if (find_text(id, "PCI\\VEN_1B36&DEV_000D") == id && find_text(owner, "rdcuxhci"))
        strcpy(controller_class, path);
    /* A started devnode's WDM image, as NTKERN loads it. */
    if ((!strcmp(evidence, "LIVE") || !strcmp(evidence, "CONTROLLER")) && *owner &&
        !strchr(owner, '\\') && (status & 8) && !problem &&
        GetWindowsDirectoryA(windir, sizeof(windir)) && strlen(windir) + strlen(owner) < MAX_PATH) {
        sprintf(image, "%s\\SYSTEM32\\DRIVERS\\%s", windir, owner);
        active("ntmp", id, image);
    }
}

static void live_walk(DWORD node, unsigned depth)
{
    DWORD child, next, st = 0, problem = 0;
    char id[256];
    if (depth >= 32 || chain->n >= 64 || cm_id(node, id, sizeof(id), 0))
        return;
    if (cm_status(&st, &problem, node, 0))
        problem = 0xffffffffUL;
    strcpy(chain->ids[chain->n++], id);
    binding(id, "LIVE", st, problem);
    if (!cm_child(&child, node, 0)) {
        do {
            live_walk(child, depth + 1);
            if (cm_sibling(&next, child, 0))
                break;
            child = next;
        } while (chain->n < 64);
    }
}

/* The USB instance's own serial: the last part of its instance ID, exactly. */
static int serial_is(const char *id, const char *serial)
{
    const char *last = strrchr(id, '\\');
    return last && !_stricmp(last + 1, serial);
}

/* The chain's place in CONFIGMG's tree: each parent up to the root, so the
   verdict can join the fixture to the controller whose image was hashed. */
static void ancestry(int which, DWORD node)
{
    char line[900], id[256];
    DWORD parent;
    unsigned depth;
    line[0] = 0;
    for (depth = 0; cm_parent && depth < 12 && !cm_parent(&parent, node, 0); ++depth) {
        if (cm_id(parent, id, sizeof(id), 0) || strlen(line) + strlen(id) + 2 >= sizeof(line))
            break;
        if (line[0])
            strcat(line, ">");
        strcat(line, id);
        node = parent;
    }
    emit("E0 GUIEJ ANCESTRY %lu %d %s", GetTickCount(), which, line[0] ? line : "-");
}

static void enum_scan(const char *path, unsigned depth, const char *serial)
{
    HKEY key;
    DWORD index, size, node, status, problem;
    char name[256], id[256], nested[768];
    if (depth > 3 || RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key) != ERROR_SUCCESS)
        return;
    for (index = 0; ; ++index) {
        size = sizeof(name);
        if (RegEnumKeyExA(key, index, name, &size, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;
        if (strlen(path) + size + 2 >= sizeof(nested))
            continue;
        sprintf(nested, "%s\\%s", path, name);
        if (depth < 2) {
            enum_scan(nested, depth + 1, serial);
            continue;
        }
        if (strlen(nested + 5) >= sizeof(id))
            continue;
        strcpy(id, nested + 5);
        if (!find_text(id, serial) && !find_text(id, "PCI\\VEN_1B36&DEV_000D") &&
            !find_text(id, "XHCIUAS\\") && !find_text(id, "RDCUUAS\\"))
            continue;
        binding(id, "ENUM", 0, 0);
        if (cm_locate(&node, id, 0) || cm_status(&status, &problem, node, 0))
            continue;
        if (find_text(id, "PCI\\VEN_1B36&DEV_000D") == id)
            binding(id, "CONTROLLER", status, problem);
        if (find_text(id, "USB\\VID_") == id && serial_is(id, serial) &&
            (status & 8) && !problem) {
            if (!*chain->usb) {
                strcpy(chain->usb, id);
                emit("E0 GUIEJ USBID %lu %d %s", GetTickCount(), (int)(chain - chains) + 1, id);
                live_walk(node, 0);
                ancestry((int)(chain - chains) + 1, node);
            } else {
                emit("E0 GUIEJ ERROR %lu ambiguous USB instance %s", GetTickCount(), id);
                failedMessage = 1;
            }
        }
    }
    RegCloseKey(key);
}

static int load_cfgmgr(void)
{
    if (!cfgmgr) {
        cfgmgr = LoadLibraryA("CFGMGR32.DLL");
        if (cfgmgr) {
            cm_locate = (LOCATE)GetProcAddress(cfgmgr, "CM_Locate_DevNodeA");
            cm_child = (REL)GetProcAddress(cfgmgr, "CM_Get_Child");
            cm_sibling = (REL)GetProcAddress(cfgmgr, "CM_Get_Sibling");
            cm_parent = (REL)GetProcAddress(cfgmgr, "CM_Get_Parent");
            cm_id = (GETID)GetProcAddress(cfgmgr, "CM_Get_Device_IDA");
            cm_status = (STATUS)GetProcAddress(cfgmgr, "CM_Get_DevNode_Status");
        }
    }
    return cm_locate && cm_child && cm_sibling && cm_id && cm_status;
}

/* One chain (0: the target, 1: leg D's second disk). */
static void scan_chain(int which, const char *serial)
{
    chain = &chains[which];
    ZeroMemory(chain, sizeof(*chain));
    if (load_cfgmgr())
        enum_scan("Enum", 0, serial);
    if (!*chain->usb || chain->n < 2)
        emit("E0 GUIEJ ERROR %lu missing live USB/disk chain %d", GetTickCount(), which + 1);
    chain = &chains[0];
}

static void inventory(const char *serial, int hash_files)
{
    char system[MAX_PATH], windir[MAX_PATH], path[MAX_PATH + 40];
    unsigned i;

    scan_chain(0, serial);
    if (!hash_files)
        return;
    /* IOS loads every port driver in SYSTEM\IOSUBSYS: that copy is the active one. */
    if (GetSystemDirectoryA(system, sizeof(system))) {
        for (i = 0; i < sizeof(pdrs) / sizeof(pdrs[0]); ++i) {
            sprintf(path, "%s\\IOSUBSYS\\%s", system, pdrs[i]);
            active("ios", "IOSUBSYS", path);
        }
    }
    /* Every other copy, so the verdict can require them all to agree. */
    if (GetSystemDirectoryA(system, sizeof(system)) && GetWindowsDirectoryA(windir, sizeof(windir))) {
        for (i = 0; i < sizeof(drivers) / sizeof(drivers[0]); ++i) {
            sprintf(path, "%s\\%s", system, drivers[i]);
            hash_file(path);
            sprintf(path, "%s\\IOSUBSYS\\%s", system, drivers[i]);
            if (strcmp(drivers[i] + strlen(drivers[i]) - 4, ".pdr"))
                hash_file(path);
            sprintf(path, "%s\\SYSTEM32\\DRIVERS\\%s", windir, drivers[i]);
            if (strcmp(drivers[i] + strlen(drivers[i]) - 4, ".sys"))
                hash_file(path);
        }
    }
    if (reg_read(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Windows\\CurrentVersion\\Run", "E0LEG",
                 path, sizeof(path)))
        hash_tag("RUNENTRY", path);   /* the Run value; RUNHELP is the running process */
    if (GetModuleFileNameA(NULL, path, MAX_PATH))
        hash_tag("SELF", path);
}

static int live_target(const char *id, int disk, int which)
{
    unsigned i;
    Chain *c = &chains[which];
    for (i = disk ? 1 : 0; i < (disk ? c->n : 1); ++i)
        if ((!disk || c->disk[i]) && c->ids[i][0] && !_stricmp(id, c->ids[i]))
            return 1;
    return 0;
}

typedef struct {
    const char *id, *bridge;
    char name[256], bridge_name[256], friendly[256];
} DiskProof;

static DiskProof disk_proof;

static int disk_property(const char *id, const char *property, char *value, DWORD size)
{
    char path[sizeof(chains[0].usb) + 6];
    sprintf(path, "Enum\\%s", id);
    return reg_read(HKEY_LOCAL_MACHINE, path, property, value, size);
}

struct settle_cm_scan {
    DWORD start;
    unsigned visited, logged, unread;
};

static int settle_cm_walk(DWORD node, unsigned depth, struct settle_cm_scan *scan)
{
    char id[256], klass[64];
    DWORD child, next, status = 0, problem = 0, cr;
    if (depth >= 32 || scan->visited >= 512 || scan->logged >= 224 ||
        GetTickCount() - scan->start >= 6000)
        return 0;
    ++scan->visited;
    if (cm_id(node, id, sizeof(id), 0)) {
        ++scan->unread;
    } else {
        klass[0] = 0;
        disk_property(id, "Class", klass, sizeof(klass));
        if (!_strnicmp(id, "PCI\\", 4) || !_strnicmp(id, "USB\\", 4) ||
            !_strnicmp(id, "USBSTOR\\", 8) || !_strnicmp(id, "ESDI\\", 5) ||
            !_strnicmp(id, "SCSI\\", 5) || !_strnicmp(id, "IDE\\", 4) ||
            !_strnicmp(id, "STORAGE\\", 8) || !_strnicmp(id, "RDCUMS\\", 7) ||
            !_strnicmp(id, "RDCUUAS\\", 8) || !_stricmp(klass, "USB") ||
            !_stricmp(klass, "Storage") || !_stricmp(klass, "DiskDrive") ||
            !_stricmp(klass, "SCSIAdapter") || !_stricmp(klass, "hdc") ||
            !_stricmp(klass, "CDROM") || !_stricmp(klass, "Volume")) {
            cr = cm_status(&status, &problem, node, 0);
            settle_note("CM %u cr=%08lX status=%08lX problem=%lu class=%s id=%s",
                        ++scan->logged, cr, status, problem, klass, id);
        }
    }
    cr = cm_child(&child, node, 0);
    if (cr) {
        if (cr != 0x0DUL)
            ++scan->unread;
        return 1;
    }
    do {
        if (!settle_cm_walk(child, depth + 1, scan))
            return 0;
        cr = cm_sibling(&next, child, 0);
        if (!cr)
            child = next;
    } while (!cr);
    if (cr != 0x0DUL)
        ++scan->unread;
    return 1;
}

static void settle_cm_inventory(void)
{
    DWORD root, cr;
    struct settle_cm_scan scan;
    int complete;
    ZeroMemory(&scan, sizeof(scan));
    scan.start = GetTickCount();
    cr = load_cfgmgr() ? cm_locate(&root, NULL, 0) : (DWORD)-1;
    complete = !cr && settle_cm_walk(root, 0, &scan);
    settle_note("CONFIGMG rootCr=%08lX visited=%u count=%u unread=%u complete=%d",
                cr, scan.visited, scan.logged, scan.unread, complete && !scan.unread);
}

static void trim_disk_name(char *name)
{
    size_t n = strlen(name);
    while (n && isspace((unsigned char)name[n - 1]))
        name[--n] = 0;
}

/* Resolve a live CONFIGMG ancestor by devnode handle, independently of
   registry Parent strings (which can be blank for these 98 SE devices). */
static int disk_ancestor(DWORD node, const char *expected, char *actual, DWORD size)
{
    DWORD ancestor;
    unsigned depth;
    for (depth = 0; cm_parent && depth < 32 && !cm_parent(&ancestor, node, 0); ++depth) {
        if (cm_id(ancestor, actual, size, 0))
            return 0;
        if (!_stricmp(actual, expected))
            return 1;
        node = ancestor;
    }
    return 0;
}

/* Only an actual DiskDrive leaf can identify the mounted fixture. The IOS
   bridge is a stop-set member, but cannot stand in for the ESDI instance. */
static int bind_disk(const char *letter, const char *transport)
{
    Chain *c = &chains[0];
    const char *prefix = !strcmp(transport, "bot") ? "RDCUMS\\GENDISK\\" : "RDCUUAS\\IOSDISK\\";
    DWORD node, bridge, status, problem;
    unsigned i;
    char cls[80], assignment[32], actual_bridge[256], actual_usb[256];
    char root[] = "X:\\";

    if (failedMessage || !*c->usb || letter[0] < 'D' || letter[0] > 'Z')
        return 0;
    root[0] = letter[0];
    if (GetDriveTypeA(root) <= DRIVE_NO_ROOT_DIR ||
        !(GetLogicalDrives() & (1UL << (letter[0] - 'A'))))
        return 0;
    for (i = 1; i < c->n; ++i) {
        const char *candidate = c->ids[i];
        ZeroMemory(assignment, sizeof(assignment));
        if (!c->disk[i] || _strnicmp(candidate, "ESDI\\", 5) ||
            !disk_property(candidate, "Class", cls, sizeof(cls)) || _stricmp(cls, "DiskDrive") ||
            !disk_property(candidate, "CurrentDriveLetterAssignment", assignment, sizeof(assignment)) ||
            toupper((unsigned char)assignment[0]) != letter[0] ||
            (assignment[1] && strcmp(assignment + 1, ":")))
            continue;
        if (disk_proof.id)
            return 0;
        disk_proof.id = candidate;
    }
    if (!disk_proof.id || cm_locate(&node, (char *)disk_proof.id, 0) ||
        cm_status(&status, &problem, node, 0) || !(status & 8) || problem)
        return 0;
    for (i = 1; i < c->n; ++i) {
        if (!_strnicmp(c->ids[i], prefix, strlen(prefix))) {
            if (disk_proof.bridge)
                return 0;
            disk_proof.bridge = c->ids[i];
        }
    }
    if (!disk_proof.bridge ||
        !disk_ancestor(node, disk_proof.bridge, actual_bridge, sizeof(actual_bridge)) ||
        cm_locate(&bridge, actual_bridge, 0) ||
        !disk_ancestor(bridge, c->usb, actual_usb, sizeof(actual_usb)) ||
        !disk_property(disk_proof.id, "DeviceDesc", disk_proof.name, sizeof(disk_proof.name)) ||
        !disk_property(disk_proof.bridge, "DeviceDesc", disk_proof.bridge_name, sizeof(disk_proof.bridge_name)) ||
        !*disk_proof.name || !*disk_proof.bridge_name)
        return 0;
    if (!disk_property(disk_proof.id, "FriendlyName", disk_proof.friendly, sizeof(disk_proof.friendly)))
        disk_proof.friendly[0] = 0;
    trim_disk_name(disk_proof.name);
    trim_disk_name(disk_proof.bridge_name);
    trim_disk_name(disk_proof.friendly);
    if (disk_proof.friendly[0])
        emit("E0 GUIEJ DISK_FRIENDLY %lu %s", GetTickCount(), disk_proof.friendly);
    emit("E0 GUIEJ DISK_LINK %lu id=%s bridge=%s usb=%s", GetTickCount(),
         disk_proof.id, actual_bridge, actual_usb);
    emit("E0 GUIEJ DISK_BIND %lu %s id=%s bridge=%s usb=%s", GetTickCount(), letter,
         disk_proof.id, disk_proof.bridge, c->usb);
    return 1;
}
