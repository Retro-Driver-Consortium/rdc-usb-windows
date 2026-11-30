/*
 * test_dijob.c - the installer and its 98 SE / ME helper read each other
 * (design record 27 sections 4.1 and 4.2, roadmap-usb4.md tasks 42-A.1 and
 * 42-A.2).
 *
 * Links the installer's pure half (xhciinst\inst_core.c) with the helper's
 * (xhciinst\di\di_core.c): every job file and command line the installer
 * writes is read back by the helper's own parser, field by field, and every
 * result file the helper's writer makes is read back by the installer's
 * parser to the verdict it means. Neither side's own vectors can show that
 * the two agree; this file is where they meet.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../installer/rdcu_inst_core.h"
#include "../installer/di/rdcu_di_core.h"
#include "test_harness.h"

#define V "3.1.0.0"

static const char *rootHub =
    "USB\\RDCUXHCI_ROOT_HUB\\0PCI&VEN_1B36&DEV_000D&SUBSYS_11001AF4&REV_01"
    "\\BUS_00&DEV_03&FUNC_00";

/* One job written by the installer and read by the helper. */
static void round_trip(int job, int dijob, const char *devId,
                       const char *inf, int force, int quiet,
                       unsigned long hwnd, const char *what)
{
    char text[INST_DI_JOB_BYTES + 1];
    char path[128];
    char tail[256];
    DI_CMD c;
    int ok;

    ok = inst_di_jobpath(path, sizeof(path), "C:\\RDCUSB") &&
         inst_di_jobfile(text, sizeof(text), job, "C:\\RDCUSB\\RDCUDI.RES",
                         hwnd, devId, inf, force, quiet) &&
         inst_di_cmdline(tail, sizeof(tail), V, path);
    CHECK(ok, what);
    if (!ok) {
        return;
    }
    memset(&c, 0, sizeof(c));
    CHECK(di_parse(tail, text, V, &c) == DI_PARSE_OK, what);
    CHECK(c.job == dijob, what);
    CHECK(strcmp(c.version, V) == 0, what);
    CHECK(strcmp(c.result, "C:\\RDCUSB\\RDCUDI.RES") == 0, what);
    CHECK(c.hwnd == hwnd, what);
    if (devId != NULL) {
        CHECK(strcmp(c.devid, devId) == 0, what);
    }
    if (inf != NULL) {
        CHECK(strcmp(c.inf, inf) == 0, what);
    }
    CHECK(((c.flags & DI_FLAG_FORCE) != 0) == (force != 0), what);
    if (job == INST_DI_INSTALL) {
        CHECK(((c.flags & DI_FLAG_QUIET) != 0) == (quiet != 0), what);
    }
}

static void test_jobs(void)
{
    char longId[201];
    const char *pci = "PCI\\VEN_8086&DEV_15EC&SUBSYS_00000000&REV_00\\"
                      "BUS_00&DEV_0D&FUNC_00";

    round_trip(INST_DI_PROBE, DI_JOB_PROBE, NULL, NULL, 0, 0, 1234UL,
               "the probe, read by the helper");
    round_trip(INST_DI_INSTALL, DI_JOB_INSTALL, pci, "C:\\RDCUSB\\RDCUCM.INF",
               0, 1, 0UL, "an install, quiet, read by the helper");
    round_trip(INST_DI_INSTALL, DI_JOB_INSTALL, pci, "C:\\RDCUSB\\RDCUXHCI.INF",
               1, 1, 65535UL, "an install, force and quiet, read by the helper");
    round_trip(INST_DI_INSTALL, DI_JOB_INSTALL, pci, "C:\\RDCUSB\\RDCUXHCI.INF",
               0, 0, 4660UL, "an install with no FLAGS line, read by the helper");
    round_trip(INST_DI_INSTALL, DI_JOB_INSTALL, rootHub,
               "C:\\RDCUSB\\RDCUXHCI.INF", 0, 1, 0UL,
               "a root hub's 87-character id, read by the helper");
    round_trip(INST_DI_REMOVE, DI_JOB_REMOVE, rootHub, NULL, 0, 0, 0UL,
               "a removal, read by the helper");
    round_trip(INST_DI_REMOVESTALE, DI_JOB_REMOVESTALE, rootHub, NULL, 0, 0,
               0UL, "a stale entry's removal, read by the helper");
    {
        char text[INST_DI_JOB_BYTES + 1];
        CHECK(!inst_di_jobfile(text, sizeof(text), INST_DI_REMOVESTALE,
                               "C:\\RDCUSB\\RDCUDI.RES", 0UL, pci, NULL, 0, 0),
              "the installer writes no removestale for a controller");
    }
    memset(longId, 'I', 200);
    memcpy(longId, "PCI\\", 4);
    longId[200] = '\0';
    round_trip(INST_DI_INSTALL, DI_JOB_INSTALL, longId,
               "C:\\RDCUSB\\RDCUXHCI.INF", 1, 1, 1UL,
               "a 200-character id, read by the helper");
}

/* A result file made by the helper's writer, read by the installer. */
static const char *res_text(char *buf, size_t cap, const char *const *lines,
                            int n)
{
    int i;

    buf[0] = '\0';
    for (i = 0; i < n; i++) {
        if (lines[i] != NULL && strlen(buf) + strlen(lines[i]) < cap) {
            strcat(buf, lines[i]);
        }
    }
    return buf;
}

static void test_results(void)
{
    static char lines[16][DI_LINE_MAX];
    const char *ptr[16];
    char text[4096];
    DI_OUT o;
    DI_CMD c;
    INST_DI_RESULT r;
    int n;
    int i;

    memset(&c, 0, sizeof(c));
    c.job = DI_JOB_INSTALL;
    strcpy(c.version, V);
    strcpy(c.result, "C:\\RDCUSB\\RDCUDI.RES");
    strcpy(c.devid, rootHub);
    strcpy(c.inf, "C:\\RDCUSB\\RDCUXHCI.INF");
    c.flags = DI_FLAG_QUIET;

#define PUT(x) do { strcpy(lines[n], (x)); n++; } while (0)
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_found(&o, 1));
    PUT(di_out_driver(&o, "C:\\RDCUSB\\RDCUXHCI.INF", "Xhci98.Hub",
                      "xHCI98 USB Root Hub", 0, 0x5B21U));
    PUT(di_out_node(&o, 0x00000040UL, 0));
    PUT(di_out_default(&o, "DIF_SELECTBESTCOMPATDRV"));
    PUT(di_out_ids(&o, "HardwareID", "USB\\RDCUXHCI_ROOT_HUB"));
    PUT(di_out_call(&o, "DiCallClassInstaller", "DIF_INSTALLDEVICE", 0));
    PUT(di_out_flags(&o, 0x00000080UL));
    PUT(di_out_result(&o, di_verdict(DI_JOB_INSTALL, 0, 0x00000080UL), 0));
    PUT(di_out_end(&o));
    for (i = 0; i < n; i++) {
        ptr[i] = lines[i];
    }
    CHECK(inst_di_parse(res_text(text, sizeof(text), ptr, n), V,
                        INST_DI_INSTALL, rootHub, "C:\\RDCUSB\\RDCUXHCI.INF",
                        &r) == INST_DI_V_INSTALLED_RESTART && r.Ended,
          "the helper's installed-restart, with NODE, DEFAULT and IDS lines");

    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_found(&o, 1));
    PUT(di_out_call(&o, "DiCallClassInstaller", "DIF_INSTALLDEVICE", 0));
    PUT(di_out_flags(&o, 0UL));
    PUT(di_out_result(&o, di_verdict(DI_JOB_INSTALL, 0, 0UL), 0));
    PUT(di_out_end(&o));
    for (i = 0; i < n; i++) {
        ptr[i] = lines[i];
    }
    CHECK(inst_di_parse(res_text(text, sizeof(text), ptr, n), V,
                        INST_DI_INSTALL, rootHub, "C:\\RDCUSB\\RDCUXHCI.INF",
                        &r) == INST_DI_V_INSTALLED,
          "the helper's installed");
    CHECK(inst_di_parse(text, V, INST_DI_INSTALL, rootHub,
                        "C:\\RDCUSB\\RDCUCM.INF", &r) == INST_DI_V_NONE,
          "another job's file is not taken as this one's");

    c.job = DI_JOB_PROBE;
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_result(&o, "probed", 0));
    PUT(di_out_end(&o));
    for (i = 0; i < n; i++) {
        ptr[i] = lines[i];
    }
    CHECK(inst_di_parse(res_text(text, sizeof(text), ptr, n), V,
                        INST_DI_PROBE, NULL, NULL, &r) == INST_DI_V_PROBED,
          "the helper's probe");

    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_refused(&o, "command", "job-file"));
    PUT(di_out_end(&o));
    for (i = 0; i < n; i++) {
        ptr[i] = lines[i];
    }
    CHECK(inst_di_parse(res_text(text, sizeof(text), ptr, n), V,
                        INST_DI_INSTALL, rootHub, "C:\\RDCUSB\\RDCUXHCI.INF",
                        &r) == INST_DI_V_REFUSED,
          "the helper's refusal of a job file");

    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, "2.4.0.0"));
    PUT(di_out_refused(&o, "version", NULL));
    PUT(di_out_end(&o));
    for (i = 0; i < n; i++) {
        ptr[i] = lines[i];
    }
    CHECK(inst_di_parse(res_text(text, sizeof(text), ptr, n), V,
                        INST_DI_INSTALL, rootHub, "C:\\RDCUSB\\RDCUXHCI.INF",
                        &r) == INST_DI_V_REFUSED,
          "the helper's version refusal");
#undef PUT
}

/* removestale's "kept" (record 27 section 9.1): the helper's writer read
 * by the installer to INST_DI_V_KEPT with its reason, a step. */
static void test_kept(void)
{
    static char lines[8][DI_LINE_MAX];
    const char *ptr[8];
    char text[4096];
    DI_OUT o;
    DI_CMD c;
    INST_DI_RESULT r;
    int n = 0;
    int i;

    memset(&c, 0, sizeof(c));
    c.job = DI_JOB_REMOVESTALE;
    strcpy(c.version, V);
    strcpy(c.result, "C:\\RDCUSB\\RDCUDI.RES");
    strcpy(c.devid, rootHub);
    di_out_init(&o);
    strcpy(lines[n++], di_out_header(&o, V));
    strcpy(lines[n++], di_out_job(&o, &c));
    strcpy(lines[n++], di_out_found(&o, 1));
    strcpy(lines[n++], di_out_call(&o, "SURegOpenKey", "USB\\0009", 0));
    strcpy(lines[n++], di_out_result_text(&o, DI_V_KEPT, DI_KEPT_KEY));
    strcpy(lines[n++], di_out_end(&o));
    for (i = 0; i < n; i++) {
        ptr[i] = lines[i];
    }
    res_text(text, sizeof(text), ptr, n);
    CHECK(inst_di_parse(text, V, INST_DI_REMOVESTALE, rootHub, NULL, &r) ==
          INST_DI_V_KEPT, "kept read as kept");
    CHECK(strcmp(r.Detail, "key") == 0, "kept: the reason");
    CHECK(inst_di_outcome(INST_DI_REMOVESTALE, INST_DI_V_KEPT) ==
          INST_DI_OUT_STEPS, "kept is a step, not a failure");
    CHECK(!inst_di_unfinished(INST_DI_V_KEPT), "kept is a finished job");
    CHECK(strcmp(inst_di_kept_text(r.Detail), "Windows set it up again") == 0,
          "kept: key back");
    CHECK(strcmp(inst_di_kept_text("devnode"), "Windows set it up again") == 0,
          "kept: devnode");
    CHECK(strcmp(inst_di_kept_text("key-unreadable"), "it could not be checked") == 0,
          "kept: unreadable");
    CHECK(strcmp(inst_di_kept_text("list"), "it could not be checked") == 0,
          "kept: the present list not made is no setup by Windows");
    CHECK(inst_di_parse(text, V, INST_DI_REMOVE, rootHub, NULL, &r) ==
          INST_DI_V_NONE, "kept is no verdict of a plain removal");
}

static void test_undo_nocopy(void)
{
    char text[INST_DI_JOB_BYTES + 1];
    char tail[256];
    DI_CMD c;
    int n;

    CHECK(inst_di_cmdline(tail, sizeof(tail), V, "C:\\RDCU\\JOB.TXT"),
          "the undo job's command line");
    for (n = 0; n < 2; n++) {
        CHECK(inst_di_jobfile_ex(text, sizeof(text), INST_DI_INSTALL,
                                  "C:\\RDCU\\RESULT.TXT", 0, rootHub,
                                  "C:\\WINDOWS\\INF\\OTHER\\OLD.INF", 1, 1, n),
              "a forward or put-back install job written");
        CHECK(di_parse(tail, text, V, &c) == DI_PARSE_OK &&
              ((c.flags & DI_FLAG_NOCOPY) != 0) == n,
              "no-copy only for put-back; an older job without it still copies");
        CHECK((strstr(text, "nocopy") != NULL) == n,
              "the optional flag is carried by the job file");
    }
}

/* The Windows 98 SE disk table uses its setup root for an empty field
 * and the specified directory for a drive-qualified fourth field. */
static int disk_source(const char *inf, const char *windowsSource,
                       char *source, size_t cap)
{
    char row[256], key[16], value[256];
    const char *p = inst_inf_section(inf, "SourceDisksNames");
    if (inst_inf_line(p, row, sizeof(row)) == NULL ||
        !inst_inf_kv(row, key, sizeof(key), value, sizeof(value))) {
        return 0;
    }
    if (!inst_inf_field(value, 3, source, cap) ||
        source[0] == '\0' || source[1] != ':') {
        inst_copy(source, windowsSource, cap);
    }
    return 1;
}

static void test_copy_source(void)
{
    static const char original[] =
        "[Version]\r\nLayoutFile=layout.inf\r\n"
        "[SourceDisksNames]\r\n"
        "1=\"RDC, disk\",rdcuxhci.sys,, ; keep\r\n"
        "2=%Disk%,,,\\extra,0\r\n"
        "3=%Blank%\r\n"
        "[SourceDisksFiles]\r\nrdcuxhci.sys=1\r\n"
        "[SourceDisksNames.x86]\r\n1=%Disk%,,,\\nt\r\n";
    static const char osOnly[] = "[Version]\r\nLayoutFile=layout.inf\r\n";
    static const char root[] = "D:\\USBTEST";
    static const char audio[] = "D:\\USBTEST\\USBDRV\\audio\\98-me";
    static const char setup[] = "C:\\WIN98";
    char windowsSource[sizeof(setup)];
    char bytes[512], source[128], retry[512];
    size_t n;

    strcpy(windowsSource, setup);
    CHECK(disk_source(original, windowsSource, source, sizeof(source)) &&
          strcmp(source, setup) == 0, "old copy queue starts at Windows media");
    n = inst_9x_inf_media(original, root, NULL, 0);
    CHECK(n > 0 && n <= sizeof(bytes) &&
          inst_9x_inf_media(original, root, bytes, sizeof(bytes)) == n &&
          n == strlen(bytes) + 1, "sizes and writes the local INF");
    CHECK(disk_source(bytes, windowsSource, source, sizeof(source)) &&
          strcmp(source, root) == 0, "xHCI wizard uses the retained package");
    CHECK(strstr(bytes, "1=\"RDC, disk\",rdcuxhci.sys,,\"D:\\USBTEST\"; keep\r\n")
          != NULL, "the tag, quoted comma and comment are preserved");
    CHECK(strstr(bytes, "2=%Disk%,,,\"D:\\USBTEST\\extra\",0\r\n") != NULL,
          "relative media subdirectory and trailing field are preserved");
    CHECK(strstr(bytes, "3=%Blank%,,,\"D:\\USBTEST\"\r\n") != NULL,
          "short media rows acquire a disk path");
    CHECK(strstr(bytes, "LayoutFile=layout.inf\r\n") != NULL &&
          strstr(bytes, "[SourceDisksNames.x86]\r\n1=%Disk%,,,\\nt\r\n") != NULL,
          "inbox media and the decorated disk table stay intact");
    CHECK(inst_9x_inf_media(original, audio, retry, sizeof(retry)) != 0 &&
          disk_source(retry, windowsSource, source, sizeof(source)) &&
          strcmp(source, audio) == 0, "a selected USBDRV set uses its own folder");
    CHECK(inst_9x_inf_media(original, root, bytes, n - 1) == 0 &&
          strcmp(windowsSource, setup) == 0, "interrupted staging leaves SourcePath");
    CHECK(inst_9x_inf_media(original, root, retry, sizeof(retry)) == n &&
          disk_source(retry, windowsSource, source, sizeof(source)) &&
          strcmp(source, root) == 0 && strcmp(windowsSource, setup) == 0,
          "retry can publish the same path with SourcePath intact");
    CHECK(inst_9x_inf_media(osOnly, root, bytes, sizeof(bytes)) == sizeof(osOnly) &&
          strcmp(bytes, osOnly) == 0, "an INF without local media stays byte identical");
}

static void test_shipped_media(void)
{
    static const char base[] = "D:\\USBTEST";
    char rel[128], input[160], dir[160], source[160];
    static char original[65536], projected[65536], retry[65536];
    char *leaf;
    const char *local;
    FILE *list, *inf;
    size_t n, need;
    int listed = 0, changed = 0, unchanged = 0;

    list = fopen("shipped9x\\files.lst", "r");
    CHECK(list != NULL, "read the shipped 98-me INF inventory");
    if (list == NULL) return;
    while (fgets(rel, sizeof(rel), list) != NULL) {
        leaf = strchr(rel, '\n');
        CHECK(leaf != NULL, "read a complete package path");
        if (leaf == NULL) break;
        *leaf = '\0';
        listed++;
        sprintf(input, "shipped9x\\%s", rel);
        inf = fopen(input, "rb");
        CHECK(inf != NULL, rel);
        if (inf == NULL) continue;
        n = fread(original, 1, sizeof(original), inf);
        CHECK(n < sizeof(original) && feof(inf) && !ferror(inf), rel);
        fclose(inf);
        if (n >= sizeof(original)) continue;
        original[n] = '\0';
        CHECK(strlen(original) == n, rel);
        /* The family prefix is stripped from the flat copy. USBDRV
         * offer paths are retained in full. */
        local = inst_starts(rel, "98-me\\") ? strrchr(rel, '\\') + 1 : rel;
        sprintf(dir, "%s\\%s", base, local);
        *strrchr(dir, '\\') = '\0';
        need = inst_9x_inf_media(original, dir, NULL, 0);
        CHECK(need > 0 && need <= sizeof(projected), rel);
        if (need == 0 || need > sizeof(projected)) continue;
        if (inst_9x_inf_media(original, dir, projected, sizeof(projected)) != need) {
            CHECK(0, rel);
            continue;
        }
        if (strstr(original, "[SourceDisksNames]") != NULL) {
            changed++;
            CHECK(disk_source(projected, "C:\\WIN98", source, sizeof(source)) &&
                  strcmp(source, dir) == 0, rel);
        } else {
            unchanged++;
            CHECK(need == n + 1 && memcmp(original, projected, need) == 0, rel);
        }
        CHECK(inst_9x_inf_media(projected, dir, retry, sizeof(retry)) == need &&
              memcmp(projected, retry, need) == 0, rel);
    }
    CHECK(feof(list) && !ferror(list), "read the whole package inventory");
    fclose(list);
    CHECK(changed + unchanged == listed, "check every listed INF");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_copy_source();
    test_shipped_media();
    test_undo_nocopy();
    test_jobs();
    test_results();
    test_kept();
    printf("test_dijob: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
