/* test_wwdm.c - whether rdc-winwdm is installed, the rules alone
 * (src/installer/rdcu_inst_wwdm.c; design record 0054; roadmap task 25.7,
 * question 497): which systems need it, the path the NT service's
 * ImagePath and the Windows 95 StaticVxD value name, the verdict from what
 * was read, and the user's message and the log line. This project's own
 * suite.
 *
 * C89, built by tests/run-host-tests.ps1. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_wwdm.h"

#define ROOT "C:\\WINNT"

static WWDM_SEEN seen(int key, int start, unsigned long startType,
                      unsigned long startValue, int path,
                      unsigned long pathType, const char *text, int file)
{
    WWDM_SEEN s;

    memset(&s, 0, sizeof(s));
    s.Key = key;
    s.Start = start;
    s.StartType = startType;
    s.StartValue = startValue;
    s.Path = path;
    s.PathType = pathType;
    strncpy(s.PathText, text, sizeof(s.PathText) - 1);
    s.File = file;
    return s;
}

/* the NT path made from an ImagePath of type REG_EXPAND_SZ, or "" */
static const char *nt_path(int kind, const char *v)
{
    static char out[WWDM_PATH];
    WWDM_SEEN s = seen(WWDM_PRESENT, WWDM_PRESENT, WWDM_REG_DWORD, 3UL,
                       WWDM_PRESENT, WWDM_REG_EXPAND_SZ, v, WWDM_PRESENT);

    if (!inst_wwdm_file_path(kind, &s, ROOT, out, sizeof(out))) {
        return "";
    }
    return out;
}

static const char *p95(const char *v, unsigned long type)
{
    static char out[WWDM_PATH];
    WWDM_SEEN s = seen(WWDM_PRESENT, WWDM_ABSENT, 0UL, 0UL, WWDM_PRESENT, type,
                       v, WWDM_PRESENT);

    if (!inst_wwdm_file_path(WWDM_SYS_95, &s, "C:\\WINDOWS", out, sizeof(out))) {
        return "";
    }
    return out;
}

#define CHECK_STR(got, want, what) CHECK(strcmp((got), (want)) == 0, what)

static void test_kind(void)
{
    CHECK_EQ(inst_wwdm_kind(0, 4UL, 0UL), WWDM_SYS_95, "Windows 95 (4.00) needs it");
    CHECK_EQ(inst_wwdm_kind(0, 4UL, 3UL), WWDM_SYS_NONE, "a 4.03 is no 95");
    CHECK_EQ(inst_wwdm_kind(0, 4UL, 10UL), WWDM_SYS_NONE, "98 (first edition and SE) does not");
    CHECK_EQ(inst_wwdm_kind(0, 4UL, 90UL), WWDM_SYS_NONE, "ME does not");
    CHECK_EQ(inst_wwdm_kind(0, 3UL, 10UL), WWDM_SYS_NONE, "Win32s on 3.1 is not looked at");
    CHECK_EQ(inst_wwdm_kind(1, 3UL, 10UL), WWDM_SYS_NT3, "NT 3.1");
    CHECK_EQ(inst_wwdm_kind(1, 3UL, 50UL), WWDM_SYS_NT3, "NT 3.5");
    CHECK_EQ(inst_wwdm_kind(1, 3UL, 51UL), WWDM_SYS_NT3, "NT 3.51");
    CHECK_EQ(inst_wwdm_kind(1, 4UL, 0UL), WWDM_SYS_NT4, "NT 4.0");
    CHECK_EQ(inst_wwdm_kind(1, 5UL, 0UL), WWDM_SYS_NONE, "2000 does not");
    CHECK_EQ(inst_wwdm_kind(1, 10UL, 0UL), WWDM_SYS_NONE, "10 does not");
    CHECK(inst_wwdm_key(WWDM_SYS_NONE) == NULL, "no key where none is needed");
    CHECK_STR(inst_wwdm_key(WWDM_SYS_NT3), "System\\CurrentControlSet\\Services\\WDMHOST",
              "NT 3.x: the host's service");
    CHECK_STR(inst_wwdm_key(WWDM_SYS_NT4), "System\\CurrentControlSet\\Services\\WDMHOST",
              "NT 4.0: the host's service");
    CHECK_STR(inst_wwdm_key(WWDM_SYS_95), "System\\CurrentControlSet\\Services\\VxD\\WDMKIT",
              "95: the static VxD's key");
}

static void test_nt_path(void)
{
    char out[WWDM_PATH];
    WWDM_SEEN s;

    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\drivers\\WDMHOST.SYS"),
              "C:\\WINNT\\System32\\drivers\\WDMHOST.SYS", "what HOSTCTL install writes");
    CHECK_STR(nt_path(WWDM_SYS_NT3, "\\systemroot\\system32\\drivers\\wdmhost.sys"),
              "C:\\WINNT\\system32\\drivers\\wdmhost.sys", "the prefix in any case");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "System32\\drivers\\WDMHOST.SYS"),
              "C:\\WINNT\\System32\\drivers\\WDMHOST.SYS", "a path from the system root");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\??\\D:\\KIT\\WDMHOST.SYS"), "D:\\KIT\\WDMHOST.SYS",
              "a \\?? path");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\DosDevices\\d:\\KIT\\WDMHOST.SYS"), "d:\\KIT\\WDMHOST.SYS",
              "a \\DosDevices path");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "%SystemRoot%\\System32\\drivers\\WDMHOST.SYS"),
              "C:\\WINNT\\%SystemRoot%\\System32\\drivers\\WDMHOST.SYS",
              "no environment string expanded, as NT's loader expands none");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "C:\\WINNT\\System32\\drivers\\WDMHOST.SYS"), "",
              "a Win32 path is not one the loader takes");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\Device\\Harddisk0\\Partition1\\WDMHOST.SYS"), "",
              "another object name is not followed");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\"), "", "a root with no file");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\..\\WDMHOST.SYS"), "", "a .. part");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\\\WDMHOST.SYS"), "", "an empty part");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\drivers\\"), "", "a folder, not a file");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\drivers\\WDM*.SYS"), "", "a wild card");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32/drivers/WDMHOST.SYS"), "", "a slash");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\drivers\\WDMHOST\x01.SYS"), "",
              "a control byte");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\drivers\\WDMHOST\xE9.SYS"), "",
              "a byte above 0x7E");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\??\\1:\\WDMHOST.SYS"), "", "a drive that is no letter");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\drivers\\WDMHOST.SYS."), "",
              "a trailing period, which the Win32 lookup would drop");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\drivers\\WDMHOST.SYS "), "",
              "a trailing space, which the Win32 lookup would drop");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32.\\drivers\\WDMHOST.SYS"), "",
              "a folder ending in a period");
    CHECK_STR(nt_path(WWDM_SYS_NT4, "\\SystemRoot\\System32\\drivers\\.WDMHOST.SYS"),
              "C:\\WINNT\\System32\\drivers\\.WDMHOST.SYS", "a leading period is kept");
    CHECK_STR(nt_path(WWDM_SYS_NT4, ""), "", "an empty value");
    /* no ImagePath: the loader's default */
    s = seen(WWDM_PRESENT, WWDM_PRESENT, WWDM_REG_DWORD, 3UL, WWDM_ABSENT, 0UL, "", WWDM_PRESENT);
    CHECK_EQ(inst_wwdm_file_path(WWDM_SYS_NT4, &s, ROOT, out, sizeof(out)), 1, "no ImagePath");
    CHECK_STR(out, "C:\\WINNT\\System32\\drivers\\WDMHOST.SYS", "the default path");
    /* a value of another type is not a path */
    s = seen(WWDM_PRESENT, WWDM_PRESENT, WWDM_REG_DWORD, 3UL, WWDM_PRESENT, WWDM_REG_DWORD,
             "\\SystemRoot\\System32\\drivers\\WDMHOST.SYS", WWDM_PRESENT);
    CHECK_EQ(inst_wwdm_file_path(WWDM_SYS_NT4, &s, ROOT, out, sizeof(out)), 0, "a REG_DWORD ImagePath");
    s.PathType = WWDM_REG_SZ;
    CHECK_EQ(inst_wwdm_file_path(WWDM_SYS_NT4, &s, ROOT, out, sizeof(out)), 1, "a REG_SZ ImagePath");
    /* the system root */
    CHECK_EQ(inst_wwdm_file_path(WWDM_SYS_NT4, &s, "", out, sizeof(out)), 0, "no system root");
    CHECK_EQ(inst_wwdm_file_path(WWDM_SYS_NT4, &s, "C:\\WINNT\\", out, sizeof(out)), 0,
             "a system root ending in a backslash");
    CHECK_EQ(inst_wwdm_file_path(WWDM_SYS_NT4, &s, NULL, out, sizeof(out)), 0, "a null system root");
    /* the result's length */
    CHECK_EQ(inst_wwdm_file_path(WWDM_SYS_NT4, &s, ROOT, out, 37), 0, "one byte short");
    CHECK_EQ(inst_wwdm_file_path(WWDM_SYS_NT4, &s, ROOT, out, 38), 1, "the result just fits");
    CHECK_STR(out, "C:\\WINNT\\System32\\drivers\\WDMHOST.SYS", "the result that just fits");
    CHECK_EQ(inst_wwdm_file_path(WWDM_SYS_NONE, &s, ROOT, out, sizeof(out)), 0, "no kind, no path");
}

static void test_95_path(void)
{
    CHECK_STR(p95("C:\\WINDOWS\\WINWDM\\WINWDM.386", WWDM_REG_SZ), "C:\\WINDOWS\\WINWDM\\WINWDM.386",
              "what WINWDM's installer writes");
    CHECK_STR(p95("d:\\KIT\\WINWDM.386", WWDM_REG_SZ), "d:\\KIT\\WINWDM.386", "another folder");
    CHECK_STR(p95("WINWDM.386", WWDM_REG_SZ), "", "a name with no drive");
    CHECK_STR(p95("C:WINWDM.386", WWDM_REG_SZ), "", "a drive with no root");
    CHECK_STR(p95("\\WINDOWS\\WINWDM.386", WWDM_REG_SZ), "", "a root with no drive");
    CHECK_STR(p95("C:\\WINDOWS\\WINWDM\\WINWDM.386", WWDM_REG_EXPAND_SZ), "",
              "not a REG_SZ (VMM reads a string)");
    CHECK_STR(p95("C:\\WINDOWS\\..\\WINWDM.386", WWDM_REG_SZ), "", "a .. part");
    CHECK_STR(p95("C:\\", WWDM_REG_SZ), "", "a drive alone");
}

/* the fixture's file: one path present, the rest as fileState says */
static const char *filePresent;
static int fileOther;
static int fileAsked;
static char fileLast[WWDM_PATH];

static int fixture_file(void *ctx, const char *path)
{
    (void)ctx;
    fileAsked++;
    strncpy(fileLast, path, sizeof(fileLast) - 1);
    return (filePresent != NULL && strcmp(path, filePresent) == 0) ? WWDM_PRESENT : fileOther;
}

static int judge(int kind, WWDM_SEEN *s, char *where)
{
    fileAsked = 0;
    fileLast[0] = '\0';
    return inst_wwdm_judge(kind, s, kind == WWDM_SYS_95 ? "C:\\WINDOWS" : ROOT, fixture_file, NULL,
                           where, WWDM_PATH + 32);
}

#define NTKEY "System\\CurrentControlSet\\Services\\WDMHOST"
#define KEY95 "System\\CurrentControlSet\\Services\\VxD\\WDMKIT"
#define NTFILE "C:\\WINNT\\System32\\drivers\\WDMHOST.SYS"

static void test_verdict(void)
{
    WWDM_SEEN s;
    char w[WWDM_PATH + 32];
    const char *f = "\\SystemRoot\\System32\\drivers\\WDMHOST.SYS";

    filePresent = NTFILE;
    fileOther = WWDM_ABSENT;
    s = seen(WWDM_PRESENT, WWDM_PRESENT, WWDM_REG_DWORD, 3UL, WWDM_PRESENT, WWDM_REG_EXPAND_SZ, f,
             WWDM_ABSENT);
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_FOUND, "NT: installed, on demand");
    CHECK_STR(w, NTFILE, "found: the file named");
    CHECK_EQ(s.File, WWDM_PRESENT, "the file's state kept");
    CHECK_EQ(fileAsked, 1, "the file asked once");
    s.StartValue = 0UL;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_FOUND, "NT: Start 0");
    s.StartValue = 1UL;
    CHECK_EQ(judge(WWDM_SYS_NT3, &s, w), WWDM_FOUND, "NT: Start 1 (HOSTCTL boot)");
    s.StartValue = 2UL;
    CHECK_EQ(judge(WWDM_SYS_NT3, &s, w), WWDM_FOUND, "NT: Start 2 (HOSTCTL boot auto)");
    s.StartValue = 4UL;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_DISABLED, "NT: Start 4");
    CHECK_STR(w, "WDMHOST", "disabled: the service named");
    CHECK_EQ(fileAsked, 0, "disabled: no file asked");
    s.StartValue = 5UL;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_DISABLED, "NT: Start 5");
    s.StartValue = 3UL;
    s.StartType = WWDM_REG_SZ;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_DISABLED, "NT: Start not a REG_DWORD");
    s.StartType = WWDM_REG_DWORD;
    s.Start = WWDM_ABSENT;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_DISABLED, "NT: no Start");
    s.Start = WWDM_UNREAD;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_NOT_READ, "NT: Start not read");
    CHECK_STR(w, NTKEY "\\Start", "Start not read: the value named");
    s.Start = WWDM_PRESENT;
    s.Key = WWDM_ABSENT;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_NO_KEY, "NT: no key");
    CHECK_STR(w, NTKEY, "no key: the key named");
    s.Key = WWDM_UNREAD;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_NOT_READ, "NT: the key not read");
    CHECK_STR(w, NTKEY, "the key not read: the key named");
    s.Key = WWDM_PRESENT;
    s.Path = WWDM_UNREAD;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_NOT_READ, "NT: ImagePath not read");
    CHECK_STR(w, NTKEY "\\ImagePath", "ImagePath not read: the value named");
    s.Path = WWDM_ABSENT;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_FOUND, "NT: no ImagePath, the default file there");
    CHECK_STR(fileLast, NTFILE, "no ImagePath: the default file asked");
    s.Path = WWDM_PRESENT;
    strcpy(s.PathText, "C:\\WINNT\\System32\\drivers\\WDMHOST.SYS");
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_BAD_PATH, "NT: a Win32 ImagePath");
    CHECK_STR(w, NTKEY "\\ImagePath", "a bad path: the value named");
    CHECK_EQ(fileAsked, 0, "a bad path: no file asked");
    strcpy(s.PathText, "\\SystemRoot\\System32\\drivers\\WDMHOST.SYS.");
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_BAD_PATH,
             "NT: a trailing period, the plain name present: not found by the plain name");
    CHECK_EQ(fileAsked, 0, "a trailing period: no file asked");
    strcpy(s.PathText, f);
    filePresent = NULL;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_NO_FILE, "NT: the file not there");
    CHECK_STR(w, NTFILE, "no file: the file named");
    fileOther = WWDM_UNREAD;
    CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_NOT_READ, "NT: the file not read");
    CHECK_STR(w, NTFILE, "the file not read: the file named");

    filePresent = "C:\\WINDOWS\\WINWDM\\WINWDM.386";
    fileOther = WWDM_ABSENT;
    s = seen(WWDM_PRESENT, WWDM_UNREAD, 0UL, 9UL, WWDM_PRESENT, WWDM_REG_SZ,
             "C:\\WINDOWS\\WINWDM\\WINWDM.386", WWDM_ABSENT);
    CHECK_EQ(judge(WWDM_SYS_95, &s, w), WWDM_FOUND, "95: installed, no Start looked at");
    CHECK_STR(w, "C:\\WINDOWS\\WINWDM\\WINWDM.386", "95 found: the file named");
    s.Path = WWDM_ABSENT;
    CHECK_EQ(judge(WWDM_SYS_95, &s, w), WWDM_NO_PATH, "95: no StaticVxD");
    CHECK_STR(w, KEY95, "no StaticVxD: the key named");
    s.Path = WWDM_UNREAD;
    CHECK_EQ(judge(WWDM_SYS_95, &s, w), WWDM_NOT_READ, "95: StaticVxD not read");
    CHECK_STR(w, KEY95 "\\StaticVxD", "StaticVxD not read: the value named");
    s.Path = WWDM_PRESENT;
    strcpy(s.PathText, "WINWDM.386");
    CHECK_EQ(judge(WWDM_SYS_95, &s, w), WWDM_BAD_PATH, "95: a name with no drive");
    strcpy(s.PathText, "C:\\KIT\\WINWDM.386");
    CHECK_EQ(judge(WWDM_SYS_95, &s, w), WWDM_NO_FILE, "95: WINWDM.386 not there");
    s.Key = WWDM_ABSENT;
    CHECK_EQ(judge(WWDM_SYS_95, &s, w), WWDM_NO_KEY, "95: no key");
    CHECK_EQ(judge(WWDM_SYS_NONE, &s, w), WWDM_FOUND, "nothing needed: found");
    CHECK_STR(w, "", "nothing needed: nothing named");
    CHECK_EQ(fileAsked, 0, "nothing needed: no file asked");
}

static void test_text(void)
{
    char m[600];
    char small[16];

    inst_wwdm_text(WWDM_SYS_NT3, WWDM_NO_KEY, "Services\\WDMHOST", m, sizeof(m));
    CHECK_STR(m, "This Windows needs rdc-winwdm, installed first, and it was not found: "
                 "Services\\WDMHOST is not in the registry. Install rdc-winwdm first "
                 "(from the releases of github.com/Retro-Driver-Consortium/"
                 "rdc-winwdm; SETUP.EXE at the top of the unzipped folder), restart Windows, then run this Setup "
                 "again. Nothing has been changed.", "NT 3.x, no key");
    inst_wwdm_text(WWDM_SYS_NT3, WWDM_NO_HOST, "Services\\WDMHOST", m, sizeof(m));
    CHECK_STR(m, "rdc-winwdm is installed, but its host service is not registered: "
                 "Services\\WDMHOST is not in the registry. Run HOSTCTL host register from the "
                 "nt3-4\\host\\ folder of the rdc-winwdm kit, then run this Setup again. "
                 "Nothing has been changed.", "NT: the kit without its service");
    {
        WWDM_SEEN s;
        char w[WWDM_PATH + 32];

        memset(&s, 0, sizeof(s));
        s.Key = WWDM_ABSENT;
        s.Kit = WWDM_PRESENT;
        CHECK_EQ(judge(WWDM_SYS_NT3, &s, w), WWDM_NO_HOST, "NT 3.x: kit, no service");
        CHECK_EQ(judge(WWDM_SYS_NT4, &s, w), WWDM_NO_HOST, "NT 4.0: kit, no service");
        CHECK_EQ(judge(WWDM_SYS_95, &s, w), WWDM_NO_KEY, "95 has no such service");
        s.Kit = WWDM_ABSENT;
        CHECK_EQ(judge(WWDM_SYS_NT3, &s, w), WWDM_NO_KEY, "NT 3.x: no kit");
        s.Kit = WWDM_UNREAD;
        CHECK_EQ(judge(WWDM_SYS_NT3, &s, w), WWDM_NO_KEY, "a kit not read is not claimed");
    }
    inst_wwdm_text(WWDM_SYS_NT4, WWDM_DISABLED, "WDMHOST", m, sizeof(m));
    CHECK(strstr(m, "not found: its service WDMHOST is disabled. ") != NULL, "NT 4.0 disabled");
    CHECK(strstr(m, "at the top of the unzipped folder") != NULL, "NT 4.0: the Setup to run");
    inst_wwdm_text(WWDM_SYS_95, WWDM_NO_FILE, "C:\\WINDOWS\\WINWDM\\WINWDM.386", m, sizeof(m));
    CHECK(strstr(m, "C:\\WINDOWS\\WINWDM\\WINWDM.386 is not there. ") != NULL, "95: no file");
    CHECK(strstr(m, "at the top of the unzipped folder") != NULL, "95: the Setup to run");
    inst_wwdm_text(WWDM_SYS_95, WWDM_NO_KEY, "Services\\VxD\\WDMKIT", m, sizeof(m));
    CHECK_STR(m, "This Windows needs rdc-winwdm 1.7 or later, installed first, and it was not "
                 "found: Services\\VxD\\WDMKIT is not in the registry. Install rdc-winwdm first "
                 "(from the releases of github.com/Retro-Driver-Consortium/"
                 "rdc-winwdm; SETUP.EXE at the top of the unzipped folder), restart Windows, then run this "
                 "Setup again. Nothing has been changed.", "95, no key: the version needed");
    inst_wwdm_old_text("1.6", m, sizeof(m));
    CHECK_STR(m, "This Windows needs rdc-winwdm 1.7 or later, and version 1.6 is installed. "
                 "Install the newer rdc-winwdm first (from the releases of "
                 "github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE at the top of the "
                 "unzipped folder), restart Windows, then run this Setup again. Nothing has been changed.",
              "95, an earlier version");
    inst_wwdm_old_text("", m, sizeof(m));
    CHECK_STR(m, "This Windows needs rdc-winwdm 1.7 or later, and the version installed could "
                 "not be read. Install the newer rdc-winwdm first (from the releases of "
                 "github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE at the top of the "
                 "unzipped folder), restart Windows, then run this Setup again. Nothing has been changed.",
              "95, no version");
    inst_wwdm_old_text("1.6 beta", m, sizeof(m));
    CHECK(strstr(m, "could not be read") != NULL && strstr(m, "beta") == NULL,
          "a version in another form is not shown");
    small[0] = 'x';
    inst_wwdm_old_text("1.6", small, 0);
    CHECK(small[0] == 'x', "a zero buffer is left alone");
    inst_wwdm_old_text("1.6", small, sizeof(small));
    CHECK_STR(small, "This Windows ne", "cut to the buffer");
    inst_wwdm_text(WWDM_SYS_95, WWDM_NO_PATH, "Services\\VxD\\WDMKIT", m, sizeof(m));
    CHECK(strstr(m, "WDMKIT names no file. ") != NULL, "95: no StaticVxD");
    inst_wwdm_text(WWDM_SYS_NT4, WWDM_BAD_PATH, "ImagePath", m, sizeof(m));
    CHECK_STR(m, "Setup could not check whether rdc-winwdm is installed: ImagePath names its "
                 "file in a form Setup does not read. Nothing has been changed.",
              "a path not followed: not checked, not said refused");
    inst_wwdm_text(WWDM_SYS_NT4, WWDM_NOT_READ, "Services\\WDMHOST", m, sizeof(m));
    CHECK_STR(m, "Setup could not check whether rdc-winwdm is installed: Services\\WDMHOST "
                 "could not be read. Nothing has been changed.", "not read");
    inst_wwdm_text(WWDM_SYS_NT4, WWDM_FOUND, "C:\\WINNT\\System32\\drivers\\WDMHOST.SYS", m,
                   sizeof(m));
    CHECK_STR(m, "rdc-winwdm is installed (found: C:\\WINNT\\System32\\drivers\\WDMHOST.SYS), "
                 "but this package does not install its drivers on this Windows yet. Nothing "
                 "has been changed.", "found");
    CHECK(strstr(m, "Nothing has been changed.") != NULL, "every message says nothing changed");
    inst_wwdm_text(WWDM_SYS_NT4, WWDM_FOUND, NULL, m, sizeof(m));
    CHECK(strstr(m, "(found: )") != NULL, "no where: an empty name");
    memset(small, 'x', sizeof(small));
    inst_wwdm_text(WWDM_SYS_NT4, WWDM_NO_KEY, "Services\\WDMHOST", small, sizeof(small));
    CHECK_EQ(strlen(small), sizeof(small) - 1, "cut short to the buffer");
    small[0] = 'q';
    inst_wwdm_text(WWDM_SYS_NT4, WWDM_NO_KEY, "x", small, 0);
    CHECK_EQ(small[0], 'q', "a buffer of 0 bytes is not written");
    inst_wwdm_log_line(WWDM_SYS_NT3, WWDM_NO_FILE, "C:\\WINNT\\X.SYS", m, sizeof(m));
    CHECK_STR(m, "winwdm: no file (NT 3.x; C:\\WINNT\\X.SYS); stopped before any change", "log, NT 3.x");
    inst_wwdm_log_line(WWDM_SYS_95, WWDM_FOUND, "C:\\W.386", m, sizeof(m));
    CHECK_STR(m, "winwdm: found (95; C:\\W.386); stopped before any change", "log, 95");
    inst_wwdm_log_line(WWDM_SYS_NT4, 99, "k", m, sizeof(m));
    CHECK_STR(m, "winwdm: ? (NT 4.0; k); stopped before any change", "log, an unknown verdict");
}

static void test_system(void)
{
    /* every release: the version triple Windows reports, its id */
    static const struct { int Nt; unsigned long Major, Minor, Build; int Id; } rel[] = {
        { 0, 4UL, 0UL, 950UL,  WWDM_ID_95_RTM },
        { 0, 4UL, 0UL, 1111UL, WWDM_ID_95_OSR2 },
        { 0, 4UL, 0UL, 1214UL, WWDM_ID_95_OSR2 },
        { 1, 3UL, 10UL, 528UL, WWDM_ID_NT31 },
        { 1, 3UL, 50UL, 807UL, WWDM_ID_NT350 },
        { 1, 3UL, 51UL, 1057UL, WWDM_ID_NT351 },
        { 1, 4UL, 0UL, 1381UL, WWDM_ID_NT40 }
    };
    const unsigned long common = WWO_XHCI | WWO_EHCI | WWO_CM | WWO_USBD | WWO_HID |
                                 WWO_MSC | WWO_SERIAL | WWO_PRINTER | WWO_AUDIO |
                                 WWO_CONSOLE;
    unsigned i;
    int id;
    char line[64];

    for (i = 0; i < sizeof(rel) / sizeof(rel[0]); i++) {
        unsigned long o = inst_wwdm_offer(rel[i].Id);

        CHECK_EQ(inst_wwdm_system(rel[i].Nt, rel[i].Major, rel[i].Minor, rel[i].Build),
                 rel[i].Id, "each release is told by its version triple");
        CHECK(inst_wwdm_kind(rel[i].Nt, rel[i].Major, rel[i].Minor) != WWDM_SYS_NONE,
              "every release is one inst_wwdm_kind needs rdc-winwdm for");
        CHECK((o & common) == common,
              "every release gets every piece of the common set and the console");
        CHECK(strcmp(inst_wwdm_system_name(rel[i].Id), "none") != 0,
              "every release has a name");
        CHECK_EQ((o & WWO_SETUPDISK) != 0UL, rel[i].Nt, "the NT driver disk is for NT alone");
        CHECK_EQ((o & WWO_WINDOW) != 0UL,
                 rel[i].Id == WWDM_ID_NT351 || rel[i].Id == WWDM_ID_NT40,
                 "the Setup window serves NT 3.51 and 4.0 alone");
        CHECK_EQ(o & ~(common | WWO_SETUPDISK | WWO_WINDOW), 0UL, "no bit outside the table's");
    }
    CHECK_EQ(inst_wwdm_system(0, 4UL, 0UL, 0x40000000UL | 950UL), WWDM_ID_95_RTM,
             "the build is its low word");
    CHECK_EQ(inst_wwdm_system(0, 4UL, 0UL, 1110UL), WWDM_ID_95_RTM, "the build before OSR2");
    CHECK_EQ(inst_wwdm_system(0, 4UL, 10UL, 2222UL), WWDM_ID_NONE, "98 SE is none");
    CHECK_EQ(inst_wwdm_system(0, 4UL, 10UL, 1998UL), WWDM_ID_NONE, "98 is none");
    CHECK_EQ(inst_wwdm_system(0, 4UL, 90UL, 3000UL), WWDM_ID_NONE, "ME is none");
    CHECK_EQ(inst_wwdm_system(1, 3UL, 0UL, 100UL), WWDM_ID_NONE, "an NT 3.0 is none");
    CHECK_EQ(inst_wwdm_system(1, 3UL, 5UL, 807UL), WWDM_ID_NONE, "3.05 is none");
    CHECK_EQ(inst_wwdm_system(1, 4UL, 1UL, 1381UL), WWDM_ID_NONE, "an NT 4.1 is none");
    CHECK_EQ(inst_wwdm_system(1, 5UL, 0UL, 2195UL), WWDM_ID_NONE, "2000 is none");
    CHECK_EQ(inst_wwdm_system(1, 10UL, 0UL, 19045UL), WWDM_ID_NONE, "10 is none");

    CHECK_STR(inst_wwdm_system_name(WWDM_ID_95_OSR2), "Windows 95 OSR2 or later", "name, OSR2");
    CHECK_STR(inst_wwdm_system_name(WWDM_ID_NT350), "Windows NT 3.5", "name, NT 3.5");
    CHECK_STR(inst_wwdm_system_name(WWDM_ID_NONE), "none", "name, none");
    CHECK_STR(inst_wwdm_system_name(99), "none", "name, out of range");
    CHECK_STR(inst_wwdm_system_name(-1), "none", "name, negative");

    CHECK_EQ(inst_wwdm_offer(WWDM_ID_NONE), 0UL, "nothing offered where none is needed");
    CHECK_EQ(inst_wwdm_limits(WWDM_ID_NONE), 0UL, "no limit where none is needed");
    CHECK_EQ(inst_wwdm_offer(99), 0UL, "nothing offered out of range");
    CHECK_EQ(inst_wwdm_offer(-1), 0UL, "nothing offered for a negative id");
    for (id = 1; id < WWDM_ID_COUNT; id++) {
        CHECK(inst_wwdm_offer(id) != 0UL, "every id of the table has an offer");
    }
    CHECK_EQ(inst_wwdm_limits(WWDM_ID_NT31), WWL_DISK_LATE, "NT 3.1: the late disk");
    CHECK_EQ(inst_wwdm_limits(WWDM_ID_NT350), WWL_DISK_LATE, "NT 3.5: the late disk");
    CHECK_EQ(inst_wwdm_limits(WWDM_ID_NT351), 0UL, "NT 3.51: no limit");
    CHECK_EQ(inst_wwdm_limits(WWDM_ID_NT40), 0UL, "NT 4.0: no limit");
    CHECK_EQ(inst_wwdm_limits(WWDM_ID_95_RTM), WWL_NO_USB_OWN, "95: no USB of its own");
    CHECK_EQ(inst_wwdm_limits(WWDM_ID_95_OSR2), 0UL, "OSR2: no limit listed");

    inst_wwdm_system_line(WWDM_ID_95_OSR2, line, sizeof(line));
    CHECK_STR(line, "winwdm: system Windows 95 OSR2 or later", "the log line");
    inst_wwdm_system_line(WWDM_ID_NONE, line, sizeof(line));
    CHECK_STR(line, "winwdm: system none", "the log line, none");
    inst_wwdm_system_line(WWDM_ID_NT40, line, 12);
    CHECK_STR(line, "winwdm: sys", "the log line cut to the buffer");
    line[0] = 'x';
    line[1] = '\0';
    inst_wwdm_system_line(WWDM_ID_NT40, line, 0);
    CHECK_STR(line, "x", "a zero buffer is left alone");
}

static void test_version(void)
{
    static const char *const yes[] = { "1.7", "1.8", "1.9", "1.10", "2.0", "1.7.1", "10.0" };
    static const char *const no[] = { "1.5", "1.6", "1.6.9", "1.5.9", "0.9", "", "1", "1.", ".7", "v1.7",
        "1.7a", "1.7 ", " 1.7", "1.-7", "1.7.", "1.7.beta", "1.7.1x", "11111.0", "1.66666" };
    int i;

    for (i = 0; i < (int)(sizeof(yes) / sizeof(yes[0])); i++) {
        CHECK(inst_wwdm_version_from(yes[i], WWDM_95_MAJOR, WWDM_95_MINOR), yes[i]);
    }
    for (i = 0; i < (int)(sizeof(no) / sizeof(no[0])); i++) {
        CHECK(!inst_wwdm_version_from(no[i], WWDM_95_MAJOR, WWDM_95_MINOR), no[i]);
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_kind();
    test_nt_path();
    test_95_path();
    test_verdict();
    test_text();
    test_system();
    test_version();
    printf("test_wwdm: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
