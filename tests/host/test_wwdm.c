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
                 "Services\\WDMHOST is not in the registry. Install rdc-winwdm from its release "
                 "archive (SETUP.EXE in its NT3 folder), restart Windows, then run this Setup "
                 "again. Nothing has been changed.", "NT 3.x, no key: the NT3 folder");
    inst_wwdm_text(WWDM_SYS_NT4, WWDM_DISABLED, "WDMHOST", m, sizeof(m));
    CHECK(strstr(m, "not found: its service WDMHOST is disabled. ") != NULL, "NT 4.0 disabled");
    CHECK(strstr(m, "in its DESKTOP folder") != NULL, "NT 4.0: the DESKTOP folder");
    inst_wwdm_text(WWDM_SYS_95, WWDM_NO_FILE, "C:\\WINDOWS\\WINWDM\\WINWDM.386", m, sizeof(m));
    CHECK(strstr(m, "C:\\WINDOWS\\WINWDM\\WINWDM.386 is not there. ") != NULL, "95: no file");
    CHECK(strstr(m, "in its DESKTOP folder") != NULL, "95: the DESKTOP folder");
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

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_kind();
    test_nt_path();
    test_95_path();
    test_verdict();
    test_text();
    printf("test_wwdm: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
