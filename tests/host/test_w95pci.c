/*
 * test_w95pci.c - the helper's pciread job, the installer's side and the
 * helper's meeting (design record 0057, question 1333): every pciread job
 * file the Windows 95 route writes (rdcu_inst_w95.c) is read back by the
 * helper's parser (di/rdcu_di_core.c), and every result the helper's
 * writer makes for it is read back by the route's parser to its verdict
 * and double word. This project's own suite, beside test_dijob.c, which
 * holds the other jobs.
 *
 * C89, built by tests/run-host-tests.ps1.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../installer/rdcu_inst_w95.h"
#include "../installer/di/rdcu_di_core.h"
#include "test_harness.h"

#define V "3.1.0.0"
#define RES "C:\\WINDOWS\\RDCUDI.RES"

static const char *xhci =
    "PCI\\VEN_1B36&DEV_000D\\BUS_00&DEV_05&FUNC_00";

static void test_job(void)
{
    char text[INST_DI_JOB_BYTES + 1];
    char path[128];
    char tail[256];
    char longId[202];
    DI_CMD c;

    CHECK(inst_di_jobpath(path, sizeof(path), "C:\\WINDOWS") &&
          inst_w95_pci_jobfile(text, sizeof(text), RES, 1234UL, xhci) &&
          inst_di_cmdline(tail, sizeof(tail), V, path),
          "the route writes a pciread job");
    CHECK(strcmp(text, "RDCUDI-JOB 1\r\nJOB pciread\r\nRESULT " RES
                 "\r\nHWND 1234\r\nDEVICE PCI\\VEN_1B36&DEV_000D\\BUS_00&DEV_05"
                 "&FUNC_00\r\nEND\r\n") == 0,
          "its lines, in record 27's order, no INF and no FLAGS");
    memset(&c, 0, sizeof(c));
    CHECK(di_parse(tail, text, V, &c) == DI_PARSE_OK &&
          c.job == DI_JOB_PCIREAD && strcmp(c.devid, xhci) == 0 &&
          c.hwnd == 1234UL && c.flags == 0 && strcmp(c.result, RES) == 0,
          "read back by the helper");
    CHECK(!inst_w95_pci_jobfile(text, sizeof(text), RES, 0UL, NULL),
          "no pciread without a device");
    CHECK(!inst_w95_pci_jobfile(text, sizeof(text), RES, 0UL, ""),
          "nor with an empty one");
    CHECK(!inst_w95_pci_jobfile(text, sizeof(text), RES, 0UL, "PCI\\A B"),
          "nor with a space in it");
    CHECK(!inst_w95_pci_jobfile(text, sizeof(text), RES, 0UL, "PCI\\A\tB"),
          "nor with a control character");
    CHECK(!inst_w95_pci_jobfile(text, sizeof(text), RES, 65536UL, xhci),
          "nor a handle above 16 bits");
    CHECK(!inst_w95_pci_jobfile(text, sizeof(text), "RDCUDI.RES", 0UL, xhci),
          "nor a result path not drive-rooted");
    CHECK(!inst_w95_pci_jobfile(text, sizeof(text), "C:\\LONGFOLDER\\R.RES",
                                0UL, xhci), "nor one not 8.3");
    CHECK(!inst_w95_pci_jobfile(text, 40, RES, 0UL, xhci),
          "nor into a buffer it does not fit");
    memset(longId, 'I', 201);
    memcpy(longId, "PCI\\", 4);
    longId[201] = '\0';
    CHECK(!inst_w95_pci_jobfile(text, sizeof(text), RES, 0UL, longId),
          "nor an id of 201 characters");
    longId[200] = '\0';
    CHECK(inst_w95_pci_jobfile(text, sizeof(text), RES, 0UL, longId) &&
          di_parse(tail, text, V, &c) == DI_PARSE_OK &&
          strcmp(c.devid, longId) == 0, "a 200-character id, read back");

    /* The helper refuses a pciread with no DEVICE line, or with an INF or
     * FLAGS line, as it refuses every malformed job. */
    memset(&c, 0, sizeof(c));
    CHECK(di_parse(tail, "RDCUDI-JOB 1\r\nJOB pciread\r\nRESULT " RES
                   "\r\nHWND 0\r\nEND\r\n", V, &c) == DI_PARSE_COMMAND,
          "the helper: pciread with no DEVICE refused");
    CHECK(di_parse(tail, "RDCUDI-JOB 1\r\nJOB pciread\r\nRESULT " RES
                   "\r\nHWND 0\r\nDEVICE PCI\\X\\Y\r\nFLAGS force\r\nEND\r\n",
                   V, &c) == DI_PARSE_COMMAND,
          "the helper: pciread with FLAGS refused");
    CHECK(di_parse(tail, "RDCUDI-JOB 1\r\nJOB pciread\r\nRESULT " RES
                   "\r\nHWND 0\r\nDEVICE PCI\\X\\Y\r\nINF C:\\A.INF\r\nEND\r\n",
                   V, &c) == DI_PARSE_COMMAND,
          "the helper: pciread with INF refused");
}

/* A result file from lines, as the helper writes them one at a time. */
static char *join(char *buf, size_t cap, const char *const *lines, int n)
{
    int i;

    buf[0] = '\0';
    for (i = 0; i < n; i++) {
        if (strlen(buf) + strlen(lines[i]) < cap) {
            strcat(buf, lines[i]);
        }
    }
    return buf;
}

static void test_results(void)
{
    static char lines[12][DI_LINE_MAX];
    const char *ptr[12];
    char text[4096];
    char bad[4096];
    DI_OUT o;
    DI_CMD c;
    INST_DI_RESULT r;
    INST_U32 cfg;
    int n;
    int i;

    memset(&c, 0, sizeof(c));
    c.job = DI_JOB_PCIREAD;
    strcpy(c.version, V);
    strcpy(c.result, RES);
    strcpy(c.devid, xhci);

#define PUT(x) do { strcpy(lines[n], (x)); ptr[n] = lines[n]; n++; } while (0)
    /* read: the qemu-xhci's class 0C0330, revision 01. */
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_call(&o, "DiGetClassDevsEx", "DIGCF_PRESENT|DIGCF_ALLCLASSES", 0));
    PUT(di_out_found(&o, 1));
    PUT(di_out_call(&o, "CM_Call_Enumerator_Function",
                    "PCI_ENUM_FUNC_GET_DEVICE_INFO", 0));
    PUT(di_out_config(&o, DI_PCI_CONFIG_OFFSET, 0x0C033001UL));
    PUT(di_out_result_text(&o, DI_V_READ, NULL));
    PUT(di_out_end(&o));
    join(text, sizeof(text), ptr, n);
    CHECK(strstr(text, "JOB pciread PCI\\VEN_1B36&DEV_000D\\BUS_00&DEV_05&"
                 "FUNC_00\r\n") != NULL, "the helper's JOB line");
    CHECK(strstr(text, "CONFIG 00000008 0C033001\r\n") != NULL,
          "the helper's CONFIG line");
    CHECK(inst_w95_pci_parse(text, V, xhci, &r, &cfg) == W95_DI_V_READ &&
          cfg == 0x0C033001UL && r.Ended && r.Lines == 7,
          "read, with its double word");
    CHECK(inst_w95_config_type(cfg) == STK_T_XHCI, "and its type, xHCI");
    CHECK(inst_w95_pci_parse(text, V, "PCI\\VEN_8086&DEV_7020\\BUS_00&DEV_01"
                             "&FUNC_02", &r, &cfg) == INST_DI_V_NONE &&
          cfg == 0UL, "another device's file is not this one's");
    CHECK(inst_w95_pci_parse(text, "3.1.0.1", xhci, &r, &cfg) == INST_DI_V_NONE,
          "another version's file is not this one's");
    CHECK(inst_w95_pci_parse(NULL, V, xhci, &r, &cfg) == INST_DI_V_NONE,
          "no file, no verdict");
    strcpy(bad, text);
    memcpy(strstr(bad, "JOB pciread"), "JOB remove ", 11);
    CHECK(inst_w95_pci_parse(bad, V, xhci, &r, &cfg) == INST_DI_V_NONE,
          "another job's JOB line on the same device: none");

    /* A second CONFIG line, one of another offset, one cut short, one with
     * a word after it, one with nine digits, or one with a digit that is
     * not hex: no read. */
    for (i = 0; i < 6; i++) {
        static const char *const forms[6] = {
            "CONFIG 00000008 0C033001\r\nCONFIG 00000008 0C033001\r\n",
            "CONFIG 0000000C 0C033001\r\n",
            "CONFIG 00000008 0C0330\r\n",
            "CONFIG 00000008 0C033001 X\r\n",
            "CONFIG 00000008 00C033001\r\n",
            "CONFIG 00000008 0C03300G\r\n"
        };
        char head[512];
        char *at;
        size_t cut;
        at = strstr(text, "CONFIG ");
        cut = (size_t)(at - text);
        memcpy(head, text, cut);
        head[cut] = '\0';
        /* the END line's count made to agree with the lines above it */
        sprintf(bad, "%s%sRESULT read\r\nEND %d\r\n", head, forms[i],
                i == 0 ? 8 : 7);
        CHECK(inst_w95_pci_parse(bad, V, xhci, &r, &cfg) == INST_DI_V_NONE &&
              cfg == 0UL, "a CONFIG line not of its one form: no read");
    }
    /* read with no CONFIG line at all; an END count that differs; a line
     * after END; two RESULT lines. */
    sprintf(bad, "RDCUDI " V "\r\nJOB pciread %s\r\nRESULT read\r\nEND 3\r\n",
            xhci);
    CHECK(inst_w95_pci_parse(bad, V, xhci, &r, &cfg) == INST_DI_V_NONE,
          "read with no CONFIG line: no read");
    strcpy(bad, text);
    *strstr(bad, "END 7") = '\0';
    strcat(bad, "END 6\r\n");
    CHECK(inst_w95_pci_parse(bad, V, xhci, &r, &cfg) == INST_DI_V_NONE,
          "an END count that differs: none");
    strcpy(bad, text);
    strcat(bad, "RESULT read\r\n");
    CHECK(inst_w95_pci_parse(bad, V, xhci, &r, &cfg) == INST_DI_V_NONE,
          "a line after END: none");
    strcpy(bad, text);
    *strstr(bad, "END 7") = '\0';
    strcat(bad, "RESULT read\r\nEND 8\r\n");
    CHECK(inst_w95_pci_parse(bad, V, xhci, &r, &cfg) == INST_DI_V_NONE,
          "two RESULT lines: none");
    strcpy(bad, text);
    *strstr(bad, "END 7") = '\0';
    CHECK(inst_w95_pci_parse(bad, V, xhci, &r, &cfg) == INST_DI_V_NONE,
          "no END line: none");
    /* A CONFIG line whose extra word lies past the parser's line buffer
     * (spaces before it): no read, not a read of its first part. */
    {
        char *at = strstr(text, "CONFIG ");
        size_t cut = (size_t)(at - text);
        char *q;
        memcpy(bad, text, cut);
        q = bad + cut;
        strcpy(q, "CONFIG 00000008 0C033001");
        q += strlen(q);
        memset(q, ' ', 600);
        q += 600;
        strcpy(q, "X\r\nRESULT read\r\nEND 7\r\n");
        CHECK(inst_w95_pci_parse(bad, V, xhci, &r, &cfg) == INST_DI_V_NONE &&
              cfg == 0UL, "a CONFIG line longer than the buffer: no read");
        q = bad;
        strcpy(q, "RDCUDI 2.4.0.0\r\nRESULT refused system");
        q += strlen(q);
        memset(q, ' ', 600);
        q += 600;
        strcpy(q, "X\r\nEND 2\r\n");
        CHECK(inst_w95_pci_parse(bad, V, xhci, &r, &cfg) == INST_DI_V_NONE,
              "a refusal longer than the buffer: no verdict either");
    }

    /* not-present: no devnode for the id among the present devices. */
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_found(&o, 0));
    PUT(di_out_result(&o, DI_V_NOT_PRESENT, 0));
    PUT(di_out_end(&o));
    CHECK(inst_w95_pci_parse(join(text, sizeof(text), ptr, n), V, xhci, &r,
                             &cfg) == INST_DI_V_NOT_PRESENT, "not present");

    /* failed: the configuration manager's answer, CR_INVALID_DEVNODE. */
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_found(&o, 1));
    PUT(di_out_call(&o, "CM_Call_Enumerator_Function",
                    "PCI_ENUM_FUNC_GET_DEVICE_INFO", 5));
    PUT(di_out_error(&o, "CR", 5));
    PUT(di_out_result_text(&o, DI_V_FAILED, DI_SELF_CMFAILED));
    PUT(di_out_end(&o));
    CHECK(inst_w95_pci_parse(join(text, sizeof(text), ptr, n), V, xhci, &r,
                             &cfg) == INST_DI_V_FAILED &&
          strcmp(r.Error, DI_SELF_CMFAILED) == 0 && cfg == 0UL,
          "failed: the configuration manager's call");

    /* failed: no entry point. */
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_found(&o, 1));
    PUT(di_out_error(&o, DI_SELF_NOCONFIGMG, 0));
    PUT(di_out_result_text(&o, DI_V_FAILED, DI_SELF_NOCONFIGMG));
    PUT(di_out_end(&o));
    CHECK(inst_w95_pci_parse(join(text, sizeof(text), ptr, n), V, xhci, &r,
                             &cfg) == INST_DI_V_FAILED &&
          strcmp(r.Error, DI_SELF_NOCONFIGMG) == 0 &&
          strstr(r.Detail, DI_SELF_NOCONFIGMG) != NULL,
          "failed: no entry point, its name and detail");

    /* A CONFIG line beside a failure is no answer. */
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_config(&o, DI_PCI_CONFIG_OFFSET, 0x0C033001UL));
    PUT(di_out_result_text(&o, DI_V_FAILED, DI_SELF_CMFAILED));
    PUT(di_out_end(&o));
    CHECK(inst_w95_pci_parse(join(text, sizeof(text), ptr, n), V, xhci, &r,
                             &cfg) == INST_DI_V_NONE && cfg == 0UL,
          "a CONFIG line beside a failure: no verdict");

    /* refused, as for every job, whatever the version line. */
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, "2.4.0.0"));
    PUT(di_out_refused(&o, "system", "4.10.1998"));
    PUT(di_out_end(&o));
    CHECK(inst_w95_pci_parse(join(text, sizeof(text), ptr, n), V, xhci, &r,
                             &cfg) == INST_DI_V_REFUSED &&
          strstr(r.Detail, "system") != NULL, "refused, with its reason");

    /* An install's verdict word is no pciread's. */
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_result(&o, DI_V_INSTALLED, 0));
    PUT(di_out_end(&o));
    CHECK(inst_w95_pci_parse(join(text, sizeof(text), ptr, n), V, xhci, &r,
                             &cfg) == INST_DI_V_NONE,
          "installed is no verdict of a pciread");

    /* A probe's file is no pciread's. */
    c.job = DI_JOB_PROBE;
    n = 0;
    di_out_init(&o);
    PUT(di_out_header(&o, V));
    PUT(di_out_job(&o, &c));
    PUT(di_out_result_text(&o, DI_V_READ, NULL));
    PUT(di_out_end(&o));
    CHECK(inst_w95_pci_parse(join(text, sizeof(text), ptr, n), V, xhci, &r,
                             &cfg) == INST_DI_V_NONE,
          "a probe's JOB line is no pciread's");
#undef PUT

    CHECK(W95_DI_PCIREAD != INST_DI_PROBE && W95_DI_PCIREAD != INST_DI_INSTALL &&
          W95_DI_PCIREAD != INST_DI_REMOVE &&
          W95_DI_PCIREAD != INST_DI_REMOVESTALE,
          "pciread's number is none of the engine's other jobs");
    CHECK(W95_DI_V_READ > INST_DI_V_KEPT && W95_DI_V_READ != 13,
          "read's number is none of the engine's verdicts (13 the timeout)");
}

/* Design record 0257: the class route's install job, written by the route
 * and read back by the helper, and the helper's choice of the class
 * list's node. */
static void test_class_job(void)
{
    static const char *ohci = "PCI\\VEN_106B&DEV_003F\\BUS_00&DEV_05&FUNC_00";
    static const char *inf = "C:\\RDC\\PKG\\95\\RDCUEHCW.INF";
    char text[INST_DI_JOB_BYTES + 1];
    char plain[INST_DI_JOB_BYTES + 1];
    char path[128];
    char tail[256];
    char longId[66];
    DI_CMD c;

    CHECK(inst_di_jobpath(path, sizeof(path), "C:\\WINDOWS") &&
          inst_w95_class_jobfile(text, sizeof(text), RES, 7UL, ohci, inf,
                                 "PCI\\CC_0C0310", 0, 1, 0) &&
          inst_di_cmdline(tail, sizeof(tail), V, path),
          "the route writes a class route install job");
    CHECK(strcmp(text, "RDCUDI-JOB 1\r\nJOB install\r\nRESULT " RES
                 "\r\nHWND 7\r\nDEVICE PCI\\VEN_106B&DEV_003F\\BUS_00&DEV_05"
                 "&FUNC_00\r\nINF C:\\RDC\\PKG\\95\\RDCUEHCW.INF\r\n"
                 "CLASSID PCI\\CC_0C0310\r\nFLAGS quiet\r\nEND\r\n") == 0,
          "its CLASSID line after INF, before FLAGS");
    memset(&c, 0, sizeof(c));
    CHECK(di_parse(tail, text, V, &c) == DI_PARSE_OK &&
          c.job == DI_JOB_INSTALL && strcmp(c.devid, ohci) == 0 &&
          strcmp(c.inf, inf) == 0 && strcmp(c.classid, "PCI\\CC_0C0310") == 0 &&
          c.section[0] == '\0' && c.flags == DI_FLAG_QUIET,
          "read back by the helper, the class id kept");
    CHECK(inst_w95_class_jobfile(text, sizeof(text), RES, 7UL, ohci, inf,
                                 "PCI\\CC_0C0300", 1, 1, 1) &&
          strstr(text, "CLASSID PCI\\CC_0C0300\r\nFLAGS force quiet nocopy\r\n"
                 "END\r\n") != NULL &&
          di_parse(tail, text, V, &c) == DI_PARSE_OK &&
          strcmp(c.classid, "PCI\\CC_0C0300") == 0 &&
          c.flags == (DI_FLAG_FORCE | DI_FLAG_QUIET | DI_FLAG_NOCOPY),
          "with every flag");
    /* The engine's own install job is unchanged and carries none. */
    CHECK(inst_di_jobfile_section(plain, sizeof(plain), INST_DI_INSTALL, RES,
                                  7UL, ohci, inf, NULL, 0, 1, 0) &&
          strstr(plain, "CLASSID") == NULL &&
          di_parse(tail, plain, V, &c) == DI_PARSE_OK && c.classid[0] == '\0',
          "an install job without the line: no class id");
    CHECK(!inst_w95_class_jobfile(text, sizeof(text), RES, 7UL, ohci, inf,
                                  NULL, 0, 1, 0) &&
          !inst_w95_class_jobfile(text, sizeof(text), RES, 7UL, ohci, inf,
                                  "", 0, 1, 0) &&
          !inst_w95_class_jobfile(text, sizeof(text), RES, 7UL, ohci, inf,
                                  "PCI\\CC 0C0310", 0, 1, 0) &&
          !inst_w95_class_jobfile(text, sizeof(text), RES, 7UL, ohci, inf,
                                  "PCI\\CC_0C0310\t", 0, 1, 0),
          "no class id, an empty one, a space or a control character: no job");
    memset(longId, 'A', 64);
    longId[64] = '\0';
    CHECK(!inst_w95_class_jobfile(text, sizeof(text), RES, 7UL, ohci, inf,
                                  longId, 0, 1, 0), "a class id of 64: no job");
    longId[63] = '\0';
    CHECK(inst_w95_class_jobfile(text, sizeof(text), RES, 7UL, ohci, inf,
                                 longId, 0, 1, 0) &&
          di_parse(tail, text, V, &c) == DI_PARSE_OK &&
          strcmp(c.classid, longId) == 0, "63 written and read");
    CHECK(!inst_w95_class_jobfile(text, sizeof(text), RES, 7UL, ohci,
                                  "C:\\RDC\\RDCUEHCW.TXT", "PCI\\CC_0C0310",
                                  0, 1, 0), "an INF path the engine refuses: no job");
    CHECK(!inst_w95_class_jobfile(text, 40, RES, 7UL, ohci, inf,
                                  "PCI\\CC_0C0310", 0, 1, 0) && text[0] == '\0',
          "a buffer too small: no job, empty");

    /* The helper's strict reading of the line. */
    {
        static const char head[] = "RDCUDI-JOB 1\r\nJOB install\r\nRESULT " RES
            "\r\nHWND 0\r\nDEVICE PCI\\VEN_106B&DEV_003F\\X\r\nINF " "C:\\A\\B.INF\r\n";
        static const char *const bad[] = {
            "CLASSID\r\nEND\r\n",
            "CLASSID PCI\\CC_0C0310 X\r\nEND\r\n",
            "FLAGS quiet\r\nCLASSID PCI\\CC_0C0310\r\nEND\r\n",
            "CLASSID PCI\\CC_0C0310\r\nCLASSID PCI\\CC_0C0300\r\nEND\r\n",
            "CLASSID PCI\\CC_0C0310\r\nSECTION Ehci.Dev\r\nEND\r\n",
            "CLASSID " "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
            "\r\nEND\r\n"
        };
        char job[512];
        unsigned i;

        for (i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
            strcpy(job, head);
            strcat(job, bad[i]);
            memset(&c, 0, sizeof(c));
            CHECK(di_parse(tail, job, V, &c) == DI_PARSE_COMMAND &&
                  c.job == DI_JOB_NONE, bad[i]);
        }
        strcpy(job, "RDCUDI-JOB 1\r\nJOB remove\r\nRESULT " RES "\r\nHWND 0\r\n"
               "DEVICE PCI\\VEN_106B&DEV_003F\\X\r\nCLASSID PCI\\CC_0C0310\r\n"
               "END\r\n");
        CHECK(di_parse(tail, job, V, &c) == DI_PARSE_COMMAND,
              "a remove job takes no CLASSID line");
        strcpy(job, head);
        strcat(job, "SECTION Ehci.Dev\r\nCLASSID PCI\\CC_0C0310\r\nEND\r\n");
        CHECK(di_parse(tail, job, V, &c) == DI_PARSE_COMMAND &&
              c.job == DI_JOB_NONE && c.classid[0] == '\0' &&
              strcmp(c.why, "classid") == 0,
              "SECTION and CLASSID together: refused, the class route names no section");
    }

    /* The class list's node: its hardware id the class id, its INF the
     * job's. */
    CHECK(di_class_node("PCI\\CC_0C0310", "PCI\\CC_0C0310",
                        "C:\\RDC\\PKG\\95\\RDCUEHCW.INF", inf),
          "the OHCI model of the job's INF");
    CHECK(di_class_node("PCI\\CC_0C0310", "pci\\cc_0c0310", "RDCUEHCW.INF", inf),
          "without case, a bare INF name");
    CHECK(!di_class_node("PCI\\CC_0C0310", "PCI\\CC_0C0300",
                         "C:\\RDC\\PKG\\95\\RDCUEHCW.INF", inf),
          "the UHCI model is not the OHCI one");
    CHECK(!di_class_node("PCI\\CC_0C0310", "PCI\\CC_0C031",
                         "C:\\RDC\\PKG\\95\\RDCUEHCW.INF", inf), "a prefix is not it");
    CHECK(!di_class_node("PCI\\CC_0C0310", "PCI\\CC_0C0310",
                         "C:\\WINDOWS\\INF\\OTHER\\X.INF", inf), "another INF's node");
    CHECK(!di_class_node("PCI\\CC_0C0310", "PCI\\CC_0C0310", "", inf),
          "a node with no INF name");
    CHECK(!di_class_node("PCI\\CC_0C0310", NULL,
                         "C:\\RDC\\PKG\\95\\RDCUEHCW.INF", inf),
          "a node with no hardware id");
    CHECK(!di_class_node("", "", "C:\\RDC\\PKG\\95\\RDCUEHCW.INF", inf) &&
          !di_class_node(NULL, "PCI\\CC_0C0310", "RDCUEHCW.INF", inf),
          "no class id: no node");
}

/* Issue 0092: the class writer and reply parser use the same INF name. */
static void test_class_inf_handoff(void)
{
    static const char longInf[] = "C:\\LongFolder\\95\\RDCUEHCW.INF";
    static const char alias[] = "C:\\LONGFO~1\\95\\RDCUEHCW.INF";
    static const char ok83[] = "C:\\RDCUSB\\95\\RDCUEHCW.INF";
    INST_DI_PREPARED_JOB prepared;
    INST_DI_RESULT r;
    char job[INST_DI_JOB_BYTES + 1];
    char line[DI_PATH_MAX + 16];
    char reply[1024];

    CHECK(inst_di_prepare_job(&prepared, job, sizeof(job), INST_DI_INSTALL,
                              RES, 7UL, xhci, longInf, alias, NULL,
                              "PCI\\CC_0C0330", inst_w95_class_jobfile, 0, 1, 0),
          "the engine prepares a class install job with the alias");
    CHECK(prepared.ReplyInf == prepared.Alias && prepared.ReplyInf != alias,
          "the class reply uses the prepared job's copy of the alias");
    sprintf(line, "\r\nINF %s\r\n", alias);
    CHECK(strstr(job, line) != NULL && strstr(job, longInf) == NULL,
          "the class job's INF line names the alias");
    CHECK(strstr(job, "\r\nCLASSID PCI\\CC_0C0330\r\n") != NULL,
          "the prepared job carries the class id");
    sprintf(reply, "RDCUDI " V "\r\nJOB install %s %s\r\n"
            "RESULT installed\r\nEND 3\r\n", xhci, alias);
    CHECK(inst_di_parse_prepared(&prepared, reply, V, INST_DI_INSTALL, xhci,
                                 &r) == INST_DI_V_INSTALLED,
          "the alias confirms the class install verdict");
    sprintf(reply, "RDCUDI " V "\r\nJOB install %s %s\r\n"
            "RESULT installed\r\nEND 3\r\n", xhci, longInf);
    CHECK(inst_di_parse_prepared(&prepared, reply, V, INST_DI_INSTALL, xhci,
                                 &r) == INST_DI_V_NONE,
          "a reply echoing the long name fails the class install check");

    CHECK(inst_di_prepare_job(&prepared, job, sizeof(job), INST_DI_INSTALL,
                              RES, 7UL, xhci, ok83, alias, NULL,
                              "PCI\\CC_0C0330", inst_w95_class_jobfile, 0, 1, 0),
          "the class writer accepts an already 8.3 INF");
    CHECK(prepared.ReplyInf == ok83,
          "the class reply keeps the caller's already 8.3 INF");
    sprintf(line, "\r\nINF %s\r\n", ok83);
    CHECK(strstr(job, line) != NULL, "the class job names the already 8.3 INF");

    CHECK(!inst_di_prepare_job(&prepared, job, sizeof(job), INST_DI_INSTALL,
                               RES, 7UL, xhci, longInf, NULL, NULL,
                               "PCI\\CC_0C0330", inst_w95_class_jobfile, 0, 1, 0),
          "the class writer refuses a long INF without a short path");
    CHECK(prepared.ReplyInf == longInf,
          "the class reply keeps the caller's INF when no short path is given");
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    test_job();
    test_results();
    test_class_job();
    test_class_inf_handoff();
    printf("test_w95pci: %d checks, %d failures\n", checks, failures);
    return failures;
    }
}
