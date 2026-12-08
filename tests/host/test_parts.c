/* test_parts.c - the parts of the package this build carries
 * (src/installer/rdcu_inst_parts.c; design record 0002, section 9.1): the
 * package check requires exactly the parts the build carries. This
 * project's own suite, not one of xHCI98's. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_parts.h"

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *b;

    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (n = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    b = (char *)malloc((size_t)n + 1);
    if (b == NULL) {
        fclose(f);
        return NULL;
    }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) {
        free(b);
        fclose(f);
        return NULL;
    }
    b[n] = '\0';
    fclose(f);
    return b;
}

static int is(const char *a, const char *b)
{
    return a != NULL && b != NULL && strcmp(a, b) == 0;
}

/* The family folder's name, a backslash and the row of instPkgFiles. */
static int is_row(const char *got, int fam, const char *local)
{
    char want[128];
    const char *rel = inst_pkg_rel(fam, local);

    if (rel == NULL || got == NULL ||
        strlen(inst_family_dir(fam)) + 1 + strlen(rel) >= sizeof(want)) {
        return 0;
    }
    strcpy(want, inst_family_dir(fam));
    strcat(want, "\\");
    strcat(want, rel);
    return strcmp(got, want) == 0;
}

/* Roadmap task 11.3 (design record 0002, section 9.4): XHCIPFW and the
 * mark service go with the connection manager. */
static void tb_parts(void)
{
    char *b;
    char *s;
    char *e;

    CHECK_EQ(inst_part_carried(INST_PART_PFW), 1, "XHCIPFW carried");
    CHECK_EQ(inst_part_carried(INST_PART_MARK), 1, "the mark service carried");

    /* XHCIPFW: the VxD in 98-me\cm\, the x86 image in nt-x86\cm\, neither
     * in nt-x64\; the program's architecture does not choose it. */
    CHECK(is(inst_part_tb_file(INST_PART_PFW, INST_FAM_9X, INST_ARCH_X86, 0),
             "98-me\\cm\\RDCUPFW.VXD"), "98 SE and ME: RDCUPFW.VXD");
    CHECK(is(inst_part_tb_file(INST_PART_PFW, INST_FAM_NT86, INST_ARCH_X86, 0),
             "nt-x86\\cm\\RDCUPFW.SYS"), "32-bit NT: RDCUPFW.SYS");
    CHECK(inst_part_tb_file(INST_PART_PFW, INST_FAM_NT64, INST_ARCH_AMD64, 0) == NULL,
          "64-bit NT: no XHCIPFW");
    CHECK(inst_part_tb_file(INST_PART_PFW, INST_FAM_9X, INST_ARCH_X86, 1) == NULL &&
          inst_part_tb_file(INST_PART_PFW, INST_FAM_NT86, INST_ARCH_X86, 1) == NULL,
          "one file each");
    /* Each is the family's row of the installer's table of package files. */
    CHECK(is_row(inst_part_tb_file(INST_PART_PFW, INST_FAM_9X, INST_ARCH_X86, 0),
                 INST_FAM_9X, "RDCUPFW.VXD"), "98-me's row of instPkgFiles");
    CHECK(is_row(inst_part_tb_file(INST_PART_PFW, INST_FAM_NT86, INST_ARCH_X86, 0),
                 INST_FAM_NT86, "RDCUPFW.SYS"), "nt-x86's row of instPkgFiles");
    CHECK(is(inst_pkg_rel(INST_FAM_95, "RDCUPFW.VXD"), "RDCUPFW.VXD"),
          "95 stages the Windows 95 VxD");
    CHECK(inst_pkg_rel(INST_FAM_NT34, "RDCUPFW.VXD") == NULL &&
          inst_pkg_rel(INST_FAM_95, "RDCUPFW.SYS") == NULL &&
          inst_pkg_rel(INST_FAM_NT34, "RDCUPFW.SYS") == NULL,
          "nt3-4 does not stage the VxD, nor either the NT driver");
    CHECK(inst_pkg_rel(INST_FAM_NT64, "RDCUPFW.VXD") == NULL &&
          inst_pkg_rel(INST_FAM_NT64, "RDCUPFW.SYS") == NULL &&
          inst_pkg_rel(INST_FAM_9X, "RDCUPFW.SYS") == NULL &&
          inst_pkg_rel(INST_FAM_NT86, "RDCUPFW.VXD") == NULL,
          "the table has no other row for them");

    /* The mark service: the program's own image, on NT alone. */
    CHECK(is(inst_part_tb_file(INST_PART_MARK, INST_FAM_NT86, INST_ARCH_X86, 0),
             "tools\\rdcumark\\RDCUMARK.EXE"), "32-bit NT: RDCUMARK.EXE");
    CHECK(is(inst_part_tb_file(INST_PART_MARK, INST_FAM_NT64, INST_ARCH_AMD64, 0),
             "tools\\rdcumark\\RDCUMK64.EXE"), "64-bit NT: RDCUMK64.EXE");
    CHECK(inst_part_tb_file(INST_PART_MARK, INST_FAM_9X, INST_ARCH_X86, 0) == NULL,
          "98 SE and ME run no mark service");
    CHECK(inst_part_tb_file(INST_PART_MARK, INST_FAM_NT86, INST_ARCH_AMD64, 0) == NULL &&
          inst_part_tb_file(INST_PART_MARK, INST_FAM_NT64, INST_ARCH_X86, 0) == NULL,
          "no other architecture's image");
    CHECK(inst_part_tb_file(INST_PART_MARK, INST_FAM_NT86, INST_ARCH_X86, 1) == NULL &&
          inst_part_tb_file(INST_PART_MARK, INST_FAM_NT64, INST_ARCH_AMD64, 1) == NULL,
          "one file each");
    CHECK(inst_part_tb_file(INST_PART_UAS, INST_FAM_NT86, INST_ARCH_X86, 0) == NULL &&
          inst_part_tb_file(INST_PARTS, INST_FAM_NT86, INST_ARCH_X86, 0) == NULL &&
          inst_part_tb_file(INST_PART_PFW, INST_FAM_COUNT, INST_ARCH_X86, 0) == NULL &&
          inst_part_tb_file(INST_PART_PFW, -1, INST_ARCH_X86, 0) == NULL,
          "no other part or family");

    /* All with the connection manager, none without it. */
    CHECK_EQ(inst_part_tb_verdict(1, 1, 1, 1), INST_PART_PRESENT,
             "with it, there");
    CHECK_EQ(inst_part_tb_verdict(1, 1, 0, 1), INST_PART_MISSING,
             "with it, missing");
    CHECK_EQ(inst_part_tb_verdict(1, 1, 0, 0), INST_PART_PRESENT,
             "with it, none for this family (64-bit XHCIPFW)");
    CHECK_EQ(inst_part_tb_verdict(1, 0, 0, 1), INST_PART_ABSENT,
             "without it, not there");
    CHECK_EQ(inst_part_tb_verdict(1, 0, 1, 1), INST_PART_UNEXPECTED,
             "without it, there");
    CHECK_EQ(inst_part_tb_verdict(0, 1, 1, 1), INST_PART_UNEXPECTED,
             "not carried, there");
    CHECK_EQ(inst_part_tb_verdict(0, 1, 0, 1), INST_PART_ABSENT,
             "not carried, not there");

    /* The texts (roadmap question 30), each followed by the file's path. */
    CHECK(is(inst_part_refusal(INST_PART_PFW, INST_PART_MISSING),
             "The Thunderbolt / USB4 driver's PCI-port filter is missing; "
             "unzip this release's package again: "), "XHCIPFW missing");
    CHECK(is(inst_part_refusal(INST_PART_MARK, INST_PART_MISSING),
             "The Thunderbolt / USB4 driver's safe-removal mark service is "
             "missing; unzip this release's package again: "),
          "the mark service missing");
    CHECK(is(inst_part_refusal(INST_PART_PFW, INST_PART_UNEXPECTED),
             "This package has no Thunderbolt / USB4 driver (rdcucm.sys), "
             "but holds a file of its support; unzip this release's "
             "package again: ") &&
          is(inst_part_refusal(INST_PART_MARK, INST_PART_UNEXPECTED),
             inst_part_refusal(INST_PART_PFW, INST_PART_UNEXPECTED)),
          "a file of either without the connection manager");
    CHECK(inst_part_refusal(INST_PART_PFW, INST_PART_PRESENT) == NULL &&
          inst_part_refusal(INST_PART_PFW, INST_PART_ABSENT) == NULL &&
          inst_part_refusal(INST_PART_MARK, INST_PART_PRESENT) == NULL &&
          inst_part_refusal(INST_PART_MARK, INST_PART_ABSENT) == NULL,
          "no refusal where the package is whole");
    CHECK(inst_part_note(INST_PART_PFW)[0] == '\0' &&
          inst_part_note(INST_PART_MARK)[0] == '\0', "no note of their own");

    /* The engine: its mark service's image is the one named here, and the
     * package check reads both parts once it knows whether the connection
     * manager is there, before the run goes on without it. */
    b = slurp("../installer/rdcu_inst_eng.c");
    CHECK(b != NULL, "rdcu_inst_eng.c read");
    if (b == NULL) {
        return;
    }
    CHECK(strstr(b, "\"rdcuxhci.inf\", \"rdcuas.inf\", \"rdcucm.inf\"") != NULL &&
          strstr(b, "\"rdcuxhci\", \"rdcuas\", \"rdcucm\"") != NULL,
          "the engine installs the packaged UAS INF and service");
    CHECK(strstr(b, "return INST_MY_ARCH == INST_ARCH_X86 ? \"RDCUMARK.EXE\" : "
                    "\"RDCUMK64.EXE\";") != NULL &&
          strstr(b, "join(src, sizeof(src), root, \"tools\\\\rdcumark\");") != NULL,
          "mk_install reads tools\\rdcumark\\ and the same two names");
    s = strstr(b, "static int check_package(void)");
    CHECK(s != NULL, "check_package found");
    if (s != NULL) {
        char *cm = strstr(s, "haveCm = (cmFiles == 3);");
        char *p1 = strstr(s, "static const int tbParts[] = { INST_PART_PFW, INST_PART_MARK };");
        char *rd = strstr(s, "rel = inst_part_tb_file(tbParts[p], pkgFam,");
        char *vd = strstr(s, "v = inst_part_tb_verdict(inst_part_carried(tbParts[p]), haveCm,");
        char *rf = strstr(s, "return refuse(inst_part_refusal(tbParts[p], v),");
        char *no = strstr(s, "This package has no Thunderbolt / USB4 driver (rdcucm.sys); ");

        e = strstr(s, "\n}");
        CHECK(e != NULL && cm != NULL && p1 != NULL && rd != NULL && vd != NULL &&
              rf != NULL && no != NULL && cm < p1 && p1 < rd && rd < vd &&
              vd < rf && rf < no && no < e,
              "the parts read after the connection manager, refused before the run goes on");
    }
    free(b);
}

/* Each name of instPkgFiles has one row (inst_pkg_rel reads the first
 * row of a name, so a second would never be read), and the storage
 * front end's image is read in both the folders that carry it (design
 * records 0072 and 0071). */
static void pkg_rows(void)
{
    int i;
    int j;
    int twice = 0;

    for (i = 0; i < instPkgFileCount; i++) {
        for (j = i + 1; j < instPkgFileCount; j++) {
            if (inst_eq(instPkgFiles[i].Local, instPkgFiles[j].Local)) {
                twice++;
            }
        }
    }
    CHECK_EQ(twice, 0, "no name of instPkgFiles has two rows");
    /* Roadmap task 18.10 (maintainers: "Align in next release"): the
     * connection manager in 95\cm\ and nt3-4\cm\, Thunderbolt networking
     * in their cm\tbnet\, as the other families carry them. */
    CHECK(is(inst_pkg_rel(INST_FAM_95, "rdcunetw.inf"), "cm\\tbnet\\rdcunetw.inf") &&
          is(inst_pkg_rel(INST_FAM_95, "rdcunet.sys"), "cm\\tbnet\\rdcunet.sys") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcunetw.inf"), "cm\\tbnet\\rdcunetw.inf") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcunet.sys"), "cm\\tbnet\\rdcunet.sys"),
          "hosted networking pair is in 95\\cm\\tbnet and nt3-4\\cm\\tbnet");
    CHECK(is(inst_pkg_rel(INST_FAM_95, "rdcucmw.inf"), "cm\\rdcucmw.inf") &&
          is(inst_pkg_rel(INST_FAM_95, "rdcucm.sys"), "cm\\rdcucm.sys") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcucmw.inf"), "cm\\rdcucmw.inf") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcucm.sys"), "cm\\rdcucm.sys"),
          "hosted connection manager is in 95\\cm and nt3-4\\cm");
    CHECK(is(inst_pkg_rel(INST_FAM_95, "rdcuhdu.inf"), "USBDRV\\hid\\95\\rdcuhdu.inf") &&
          is(inst_pkg_rel(INST_FAM_95, "rdcuhdu.sys"), "USBDRV\\hid\\95\\rdcuhdu.sys") &&
          is(inst_pkg_rel(INST_FAM_95, "hidclass.sys"), "USBDRV\\hid\\95\\hidclass.sys") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcuhdu.inf"), "USBDRV\\hid\\nt3-4\\rdcuhdu.inf") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcuhdu.sys"), "USBDRV\\hid\\nt3-4\\rdcuhdu.sys") &&
          is(inst_pkg_rel(INST_FAM_NT34, "hidclass.sys"), "USBDRV\\hid\\nt3-4\\hidclass.sys"),
          "the HID pair and its stand-in are in USBDRV\\hid\\95 and \\nt3-4");
    CHECK(inst_pkg_rel(INST_FAM_9X, "rdcunetw.inf") == NULL &&
          inst_pkg_rel(INST_FAM_NT86, "rdcunetw.inf") == NULL &&
          inst_pkg_rel(INST_FAM_NT64, "rdcunetw.inf") == NULL &&
          inst_pkg_rel(INST_FAM_95, "rdcunet.inf") == NULL &&
          inst_pkg_rel(INST_FAM_NT34, "rdcunet.inf") == NULL &&
          inst_pkg_rel(INST_FAM_95, "rdcunet6.sys") == NULL &&
          inst_pkg_rel(INST_FAM_NT34, "rdcunet6.sys") == NULL,
          "hosted form carries only the NDIS 5 image");
    {
        static const struct {
            const char *File;
            const char *Kind;
            unsigned Families;
        } offers[] = {
            { "rdcuflp9.inf", "floppy", 1 }, { "rdcuflpm.inf", "floppy", 1 },
            { "rdcuprnm.inf", "printer", 1 },
            { "rdcuptpm.inf", "ptp", 1 }, { "rdcucdc.inf", "cdc", 6 },
            { "rdcucdcm.inf", "cdc", 2 }, { "rdcurnds.inf", "network", 6 },
            { "rdcurtsm.inf", "storage", 1 }, { "rdcuasio.inf", "uas", 1 },
            { "rdcuasio.pdr", "uas", 1 }, { "rdcuvdu.inf", "video", 3 },
            { "rdcuvdu.sys", "video", 3 }, { "rdcucam.exe", "video", 3 },
            { "rdcuuac1.inf", "test\\uac1", 1 }, { "rdcuuac1.sys", "test\\uac1", 1 }
        };
        unsigned n;
        for (n = 0; n < sizeof(offers) / sizeof(offers[0]); n++) {
            for (i = INST_FAM_9X; i <= INST_FAM_NT64; i++) {
                char path[80];
                const char *rel = inst_pkg_rel(i, offers[n].File);
                sprintf(path, "USBDRV\\%s\\%s\\%s", offers[n].Kind,
                        inst_family_dir(i), offers[n].File);
                CHECK((offers[n].Families & (1U << i)) ? is(rel, path) : rel == NULL,
                      "offer has its exact kind and family path");
            }
        }
    }
    CHECK(inst_own_service("rdcuas"), "the UAS service belongs to this package");
    CHECK(inst_pkg_rel(INST_FAM_9X, "rdcuflpn.inf") == NULL &&
          is(inst_pkg_rel(INST_FAM_NT86, "rdcuflpn.inf"), "rdcuflpn.inf") &&
          is(inst_pkg_rel(INST_FAM_NT64, "rdcuflpn.inf"), "rdcuflpn.inf"),
          "the Basic NT floppy INF stays beside the controller");
    CHECK(inst_pkg_offer_file("USBDRV\\video\\98-me\\rdcucam.exe") &&
          inst_pkg_offer_file("USBDRV\\retired\\98-me\\retired.inf") &&
          !inst_pkg_offer_file("USBDRV\\..\\98-me\\rdcucam.exe") &&
          !inst_pkg_offer_file("USBDRV\\video\\98-me\\..\\rdcucam.exe") &&
          inst_pkg_offer_file("USBDRV\\storage\\98-me\\rdcurtsm.inf") &&
          inst_pkg_9x_offer_leaf("USBDRV\\storage\\98-me\\rdcurtsm.inf") == NULL,
          "offer journal accepts older files and confines them to the 98-me tree");
    {
        static const INST_PKG_FILE names[] = {
            { "vid", { "USBDRV\\video\\98-me\\Same.inf", NULL, NULL } },
            { "other", { "USBDRV\\storage\\98-me\\same.inf", NULL, NULL } },
            { "docs1", { "USBDRV\\video\\98-me\\README.TXT", NULL, NULL } },
            { "docs2", { "USBDRV\\test\\uac1\\98-me\\readme.txt", NULL, NULL } },
            { "snd", { "USBDRV\\audio\\98-me\\sAME.INF", NULL, NULL } }
        };

        CHECK(inst_pkg_9x_offer_unique(instPkgFiles, instPkgFileCount),
              "the shipped 9x offer inventory has unique local names");
        CHECK(inst_pkg_9x_offer_unique(names, 4),
              "storage and READMEs do not consume names in the shared folder");
        CHECK(!inst_pkg_9x_offer_unique(names, 5),
              "reject a case-insensitive name collision across offered families");
    }
    CHECK(instPkgFileCount <= INST_PKG_FILE_MAX, "package inventory fits the installer");
    for (i = INST_FAM_9X; i <= INST_FAM_NT64; i++) {
        char path[80];
        const char *cat = inst_pkg_rel(i, "rdcuas.cat");
        sprintf(path, "USBDRV\\uas\\%s\\rdcuas.inf", inst_family_dir(i));
        CHECK(is(inst_pkg_rel(i, "rdcuas.inf"), path), "UAS INF offer path");
        sprintf(path, "USBDRV\\uas\\%s\\rdcuas.sys", inst_family_dir(i));
        CHECK(is(inst_pkg_rel(i, "rdcuas.sys"), path), "UAS image offer path");
        CHECK(i == INST_FAM_NT64 ? is(cat, "USBDRV\\uas\\nt-x64\\rdcuas.cat") :
              cat == NULL, "UAS catalog is only in the amd64 offer");
    }
    CHECK(is(inst_pkg_rel(INST_FAM_95, "rdcumsiw.inf"),
             "rdcumsiw.inf") &&
          inst_pkg_rel(INST_FAM_NT34, "rdcumsiw.inf") == NULL &&
          inst_pkg_rel(INST_FAM_95, "rdcumsio.inf") == NULL &&
          inst_pkg_rel(INST_FAM_NT34, "rdcumsio.inf") == NULL &&
          is(inst_pkg_rel(INST_FAM_9X, "rdcumsio.inf"), "rdcumsio.inf") &&
          inst_pkg_rel(INST_FAM_9X, "rdcumsiw.inf") == NULL,
          "each package carries its own storage-unit INF");
    CHECK(is(inst_pkg_rel(INST_FAM_9X, "rdcumsc.sys"), "rdcumsc.sys") &&
          is(inst_pkg_rel(INST_FAM_95, "rdcumsc.sys"),
             "rdcumsc.sys") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcumsc.sys"),
             "rdcumsc.sys") &&
          is(inst_pkg_rel(INST_FAM_9X, "rdcumsc.inf"), "rdcumsc.inf") &&
          inst_pkg_rel(INST_FAM_NT86, "rdcumsc.sys") == NULL,
          "the storage front end read in 98-me, 95 and nt3-4");
    /* Record 0072, section 2.5 (task 18.7): the storage set, the UAS driver
     * of Windows 95 and NT 3.1 to 4.0, sits in 95\ and nt3-4\ beside the
     * controller drivers, none of it under USBDRV. */
    CHECK(is(inst_pkg_rel(INST_FAM_95, "rdcumscw.inf"), "rdcumscw.inf") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcumscw.inf"), "rdcumscw.inf") &&
          is(inst_pkg_rel(INST_FAM_95, "rdcumsio.pdr"), "rdcumsio.pdr") &&
          inst_pkg_rel(INST_FAM_NT34, "rdcumsio.pdr") == NULL,
          "the storage set of 95 and nt3-4 in their family folders");
    CHECK(inst_pkg_rel(INST_FAM_NT86, "rdcumscw.inf") == NULL &&
          inst_pkg_rel(INST_FAM_NT64, "rdcumscw.inf") == NULL &&
          inst_pkg_rel(INST_FAM_9X, "rdcumscw.inf") == NULL &&
          inst_pkg_rel(INST_FAM_NT86, "rdcumsiw.inf") == NULL &&
          inst_pkg_rel(INST_FAM_NT64, "rdcumsiw.inf") == NULL &&
          is(inst_pkg_rel(INST_FAM_9X, "rdcumsio.pdr"), "rdcumsio.pdr") &&
          inst_pkg_rel(INST_FAM_NT86, "rdcumsio.pdr") == NULL &&
          inst_pkg_rel(INST_FAM_NT64, "rdcumsio.pdr") == NULL &&
          inst_pkg_rel(INST_FAM_NT64, "rdcumsc.sys") == NULL,
          "the move leaves the 98-me, nt-x86 and nt-x64 columns as they were");
}

/* The older systems' folders replace winwdm\ (maintainers: "95\ and nt3-4\
 * (Recommended)"): a row's fourth path is for Windows 95 and its fifth for NT
 * 3.1 to 4.0; a class file is in USBDRV\\<class>\\95\\ or \\nt3-4\\, each folder of the
 * system its path says, and no path names the old folder. */
static void older_layout(void)
{
    int i;
    int bad = 0;
    int rows = 0;

    CHECK_EQ(INST_FAM_COUNT, 5, "five family folders: 98-me, nt-x86, nt-x64, 95, nt3-4");
    CHECK(is(inst_family_dir(INST_FAM_95), "95") &&
          is(inst_family_dir(INST_FAM_NT34), "nt3-4"),
          "the older systems' folders are 95 and nt3-4");
    CHECK(inst_family_of_dir("95") == INST_FAM_95 &&
          inst_family_of_dir("nt3-4") == INST_FAM_NT34 &&
          inst_family_of_dir("winwdm") == -1,
          "a /dir finds 95 and nt3-4, not winwdm");
    /* A row's two paths: the same image, once for each system. */
    CHECK(is(inst_pkg_rel(INST_FAM_95, "rdcuxhci.sys"), "rdcuxhci.sys") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcuxhci.sys"), "rdcuxhci.sys") &&
          is(inst_pkg_rel(INST_FAM_95, "rdcuxhcw.inf"), "rdcuxhcw.inf") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcuxhcw.inf"), "rdcuxhcw.inf"),
          "the controller INF and image are in 95 and in nt3-4");
    CHECK(inst_pkg_rel(INST_FAM_95, "rdcucmf.inx") == NULL &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcucmf.inx"), "cm\\rdcucmf.inx"),
          "the tunnel ports' filter is in nt3-4 alone");
    CHECK(is(inst_pkg_rel(INST_FAM_95, "rdcuau95.inf"),
             "USBDRV\\audio\\95\\rdcuau95.inf") &&
          is(inst_pkg_rel(INST_FAM_95, "rdcumd95.inf"),
             "USBDRV\\midi\\95\\rdcumd95.inf") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcuauwn.inf"),
             "USBDRV\\audio\\nt3-4\\rdcuauwn.inf") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcumdwn.inf"),
             "USBDRV\\midi\\nt3-4\\rdcumdwn.inf") &&
          inst_pkg_rel(INST_FAM_NT34, "rdcuau95.inf") == NULL &&
          inst_pkg_rel(INST_FAM_95, "rdcuauwn.inf") == NULL,
          "each system's audio and MIDI INFs are in its own class folders");
    CHECK(is(inst_pkg_rel(INST_FAM_95, "rdcuaud.sys"),
             "USBDRV\\audio\\95\\rdcuaud.sys") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcuaud.sys"),
             "USBDRV\\audio\\nt3-4\\rdcuaud.sys") &&
          is(inst_pkg_rel(INST_FAM_95, "rdcumidi.sys"),
             "USBDRV\\midi\\95\\rdcumidi.sys") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcumidi.sys"),
             "USBDRV\\midi\\nt3-4\\rdcumidi.sys"),
          "a class image has a row of two paths, one in each system's class folder");
    CHECK(is(inst_pkg_rel(INST_FAM_95, "rdcuserw.inf"),
             "USBDRV\\serial\\95\\rdcuserw.inf") &&
          is(inst_pkg_rel(INST_FAM_NT34, "rdcuprmn.dll"),
             "USBDRV\\printer\\nt3-4\\rdcuprmn.dll"),
          "the serial and printer files are in the class folders too");
    for (i = 0; i < instPkgFileCount; i++) {
        int f;

        for (f = INST_FAM_95; f <= INST_FAM_NT34; f++) {
            const char *rel = instPkgFiles[i].Fam[f];
            const char *dir = inst_family_dir(f);
            size_t n = dir != NULL ? strlen(dir) : 0;

            if (rel == NULL) {
                continue;
            }
            rows++;
            if (strncmp(rel, "USBDRV\\", 7) == 0) {
                /* USBDRV\\<class>\\<family folder>\\<file>, from the package's root. */
                const char *first = strchr(rel + 7, '\\');
                if (first == NULL || strncmp(first + 1, dir, n) != 0 ||
                    first[1 + n] != '\\') {
                    bad++;
                }
            } else if (strncmp(rel, "cm\\tbnet\\", 9) == 0) {
                /* Thunderbolt networking in the family's cm\tbnet\ (roadmap
                 * task 18.10): its files alone. */
                if (strchr(rel + 9, '\\') != NULL ||
                    strncmp(rel + 9, "rdcunet", 7) != 0) bad++;
            } else if (strncmp(rel, "cm\\", 3) == 0) {
                /* The connection manager in the family's cm\: its files
                 * alone. */
                if (strchr(rel + 3, '\\') != NULL ||
                    strncmp(rel + 3, "rdcucm", 6) != 0) bad++;
            } else if (strchr(rel, '\\') != NULL ||
                       strncmp(rel, "winwdm", 6) == 0) {
                bad++;      /* a file of the family's own folder, with no path */
            }
        }
    }
    CHECK_EQ(bad, 0, "each 95 and nt3-4 path is in its own folder, its cm\\ or cm\\tbnet\\, or a class folder");
    CHECK(rows > 20, "the table carries the older systems' files");
}

/* The Windows 95 backend wires the NHI into the same inventory and helper
 * path as USB, with no NT bridge filter in its INF table. */
static void w95_cm(void)
{
    char *b = slurp("../installer/rdcu_inst_w95w.c");
    CHECK(b != NULL, "Windows 95 backend read");
    if (b == NULL) {
        return;
    }
    CHECK(strstr(b, "{ W95_INF_XHCI, W95_INF_EHCI, W95_INF_CM }") != NULL &&
          strstr(b, "{ \"rdcuxhci.sys\", \"rdcuehci.sys\", \"rdcucm.sys\" }") != NULL &&
          strstr(b, "rdcucmf.inx") == NULL,
          "three hosted controller pairs, no NT filter");
    CHECK(strstr(b, "inst_w95_inf_names(cmModels, \"Cm.Dev\", c->Ids,") != NULL &&
          strstr(b, "inst_w95_slot(c->Facts.Type)") != NULL &&
          strstr(b, "inf[k] = file_bytes(infSrc[k]") != NULL,
          "NHI discovered by its actual models and selected by its own INF slot");
    CHECK(strstr(b, "inst_tb_decide(cmThere,") != NULL &&
          strstr(b, "ops->Ask(INST_Q_TB, text, line, sizeof(line))") != NULL &&
          strstr(b, "inst_w95_cm_plan(ctls, nCtl, cmInclude, &cmBox)") != NULL,
          "existing Thunderbolt question drives the NHI plan");
    CHECK(strstr(b, "inst_w95_rec_sum(&rec, infName[i], hash)") != NULL &&
          strstr(b, "inst_w95_rec_sum(&rec, imgName[i], hash)") != NULL &&
          strstr(b, "put_inf_new(infName[i], infSrc[i], to)") != NULL &&
          strstr(b, "inst_w95_rec_ctl(&rec, ctls[i].Id)") != NULL &&
          strstr(b, "infShort[k],") != NULL &&
          strstr(b, "inst_w95_class_id(ctls[i].Ctrl.Type)") != NULL &&
          strstr(b, "ops->Opts->Force,") != NULL,
          "NHI INF, image and controller recorded before binding through helper");
    CHECK(strstr(b, "src95(src, sizeof(src), imgName[2])") != NULL &&
          strstr(b, "join(to, sizeof(to), dir, imgName[2])") != NULL &&
          strstr(b, "remove_copies(dir, \"rdcucm.sys\", byName") != NULL &&
          strstr(b, "sizeof(infName) / sizeof(infName[0])") != NULL,
          "CM image staged and removed, replacement table fits every INF");
    free(b);
}

/* A table path's place in the download, from the package root. */
static int download_path(const char *rel, const char *dir, char *out, size_t cap)
{
    const char *src = inst_pkg_src_rel(rel);

    if (src == NULL || strlen(dir) + strlen(src) + 2 > cap) {
        return 0;
    }
    if (inst_starts(src, "USBDRV\\") || src != rel) {
        strcpy(out, src);
    } else {
        sprintf(out, "%s\\%s", dir, src);
    }
    return 1;
}

/* Design record 0072, section 2.2: the download keeps the UAS set in each
 * family folder beside rdcuxhci.inf, while the table keeps its USBDRV\uas
 * names for the install folder. No other row of a family comes to a UAS
 * file's download path, and no USBDRV\uas path is left in the download. */
static void uas_download_layout(void)
{
    static const char *const uasNames[] = {
        "rdcuas.inf", "rdcuas.sys", "rdcuas.cat", "rdcuasio.inf", "rdcuasio.pdr"
    };
    int fam, i, j, k;

    CHECK(is(inst_pkg_src_rel("USBDRV\\uas\\nt-x64\\rdcuas.cat"), "nt-x64\\rdcuas.cat") &&
          is(inst_pkg_src_rel("usbdrv\\UAS\\98-me\\rdcuasio.pdr"), "98-me\\rdcuasio.pdr"),
          "a UAS table path is the family folder's in the download");
    CHECK(is(inst_pkg_src_rel("USBDRV\\gamepad\\98-me\\rdcupad.sys"),
             "USBDRV\\gamepad\\98-me\\rdcupad.sys") &&
          is(inst_pkg_src_rel("USBDRV\\uasx\\98-me\\a.inf"), "USBDRV\\uasx\\98-me\\a.inf") &&
          is(inst_pkg_src_rel("USBDRV\\uas\\rdcuas.inf"), "USBDRV\\uas\\rdcuas.inf") &&
          is(inst_pkg_src_rel("rdcuxhci.inf"), "rdcuxhci.inf") &&
          inst_pkg_src_rel(NULL) == NULL,
          "other paths, and a UAS path without a family folder, stay as they are");
    for (fam = INST_FAM_9X; fam <= INST_FAM_NT64; fam++) {
        const char *dir = inst_family_dir(fam);
        for (k = 0; k < (int)(sizeof(uasNames) / sizeof(uasNames[0])); k++) {
            const char *rel = inst_pkg_rel(fam, uasNames[k]);
            const char *src = inst_pkg_src_rel(rel);
            if (rel == NULL) {
                continue;
            }
            CHECK(inst_starts(rel, INST_UAS_OFFER_PREFIX) && src != NULL &&
                  strlen(src) == strlen(dir) + 1 + strlen(uasNames[k]) &&
                  inst_eqn(src, dir, strlen(dir)) && src[strlen(dir)] == '\\' &&
                  inst_eq(src + strlen(dir) + 1, uasNames[k]),
                  "each UAS row is in its own family folder in the download");
        }
        for (i = 0; i < instPkgFileCount; i++) {
            char wa[128];
            if (!download_path(instPkgFiles[i].Fam[fam], dir, wa, sizeof(wa))) {
                continue;
            }
            CHECK(!inst_starts(wa, INST_UAS_OFFER_PREFIX),
                  "no download path is under USBDRV\\uas");
            if (!inst_starts(instPkgFiles[i].Fam[fam], INST_UAS_OFFER_PREFIX)) {
                continue;
            }
            for (j = 0; j < instPkgFileCount; j++) {
                char wb[128];
                if (j != i && download_path(instPkgFiles[j].Fam[fam], dir, wb, sizeof(wb))) {
                    CHECK(!inst_eq(wa, wb), "no other package file has a UAS file's download path");
                }
            }
        }
    }
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    uas_download_layout();
    pkg_rows();
    older_layout();
    w95_cm();
    CHECK_EQ(inst_part_carried(INST_PART_UAS), 1, "the pinned UAS driver is carried");
    CHECK_EQ(inst_part_carried(INST_PARTS), 0, "no such part");
    tb_parts();

    /* Not carried: none of its files, or the package is another's. */
    CHECK_EQ(inst_part_verdict(0, 0, 2), INST_PART_ABSENT,
             "not carried, none there");
    CHECK_EQ(inst_part_verdict(0, 1, 2), INST_PART_UNEXPECTED,
             "not carried, one there");
    CHECK_EQ(inst_part_verdict(0, 2, 2), INST_PART_UNEXPECTED,
             "not carried, both there");
    /* Carried: every file, as the arrived check has it. */
    CHECK_EQ(inst_part_verdict(1, 2, 2), INST_PART_PRESENT,
             "carried, both there");
    CHECK_EQ(inst_part_verdict(1, 1, 2), INST_PART_MISSING,
             "carried, one missing");
    CHECK_EQ(inst_part_verdict(1, 0, 2), INST_PART_MISSING,
             "carried, none there");

    /* The texts (roadmap question 30). */
    CHECK(inst_part_refusal(INST_PART_UAS, INST_PART_ABSENT) == NULL &&
          inst_part_refusal(INST_PART_UAS, INST_PART_PRESENT) == NULL,
          "no refusal where the package is as the build says");
    CHECK(strcmp(inst_part_refusal(INST_PART_UAS, INST_PART_UNEXPECTED),
                 "This release has no UAS disk driver, and the folder holds "
                 "rdcuas.inf or rdcuas.sys. Unzip this release's package "
                 "again.") == 0, "a file of a part not carried");
    CHECK(strcmp(inst_part_refusal(INST_PART_UAS, INST_PART_MISSING),
                 "The UAS disk driver is incomplete (rdcuas.inf and "
                 "rdcuas.sys belong together).") == 0,
          "a carried part's file missing");
    CHECK(strcmp(inst_part_note(INST_PART_UAS),
                 "This package has no UAS disk driver (rdcuas.sys); "
                 "continuing\nwithout it.") == 0, "the note");
    CHECK(inst_part_refusal(INST_PARTS, INST_PART_MISSING) == NULL &&
          inst_part_note(INST_PARTS)[0] == '\0', "no such part: no text");

    /* This package's own key after the uninstall took its values out. */
    CHECK(inst_part_key_goes(0UL, 0UL), "an empty key of the package goes");
    CHECK(!inst_part_key_goes(0UL, 1UL), "a value it does not know keeps it");
    CHECK(!inst_part_key_goes(1UL, 0UL), "a subkey keeps it");

    /* Roadmap question 72: the helper's legacy device node. */
    CHECK(inst_part_hlpr_node("ROOT\\LEGACY_RDCUHLPR\\0000"),
          "the helper's node");
    CHECK(inst_part_hlpr_node("Root\\legacy_rdcuhlpr\\0000"), "any case");
    CHECK(inst_part_hlpr_node("ROOT\\LEGACY_RDCUHLPR\\0001"),
          "another instance of it");
    CHECK(!inst_part_hlpr_node("ROOT\\LEGACY_RDCUHLPR"), "no instance");
    CHECK(!inst_part_hlpr_node("ROOT\\LEGACY_RDCUHLPR\\"), "an empty one");
    CHECK(!inst_part_hlpr_node("ROOT\\LEGACY_RDCUHLPR\\0000\\X"),
          "nothing under the instance");
    CHECK(!inst_part_hlpr_node("ROOT\\LEGACY_RDCUHLPR2\\0000"),
          "another service whose name begins the same");
    CHECK(!inst_part_hlpr_node("ROOT\\LEGACY_RDCUXHCI\\0000") &&
          !inst_part_hlpr_node("ROOT\\LEGACY_NULL\\0000") &&
          !inst_part_hlpr_node("PCI\\VEN_1B36&DEV_000D\\3&0&50") &&
          !inst_part_hlpr_node("") && !inst_part_hlpr_node(NULL),
          "no other device");

    /* The finishing service's legacy node, with its own service name. */
    CHECK(inst_part_hlpr_node("ROOT\\LEGACY_RDCUFIN\\0000"),
          "the finishing service's node");
    CHECK(inst_part_hlpr_node("Root\\legacy_rdcufin\\0000"),
          "any case, the finishing service");
    CHECK(inst_part_legacy_svc("ROOT\\LEGACY_RDCUFIN\\0000") != NULL &&
          strcmp(inst_part_legacy_svc("ROOT\\LEGACY_RDCUFIN\\0000"),
                 "rdcufin") == 0,
          "that node belongs to rdcufin");
    CHECK(inst_part_legacy_svc("ROOT\\LEGACY_RDCUHLPR\\0000") != NULL &&
          strcmp(inst_part_legacy_svc("ROOT\\LEGACY_RDCUHLPR\\0000"),
                 "rdcuhlpr") == 0,
          "the helper's node belongs to rdcuhlpr");
    CHECK(!inst_part_hlpr_node("ROOT\\LEGACY_RDCUFIN") &&
          !inst_part_hlpr_node("ROOT\\LEGACY_RDCUFIN\\") &&
          !inst_part_hlpr_node("ROOT\\LEGACY_RDCUFIN\\0000\\X") &&
          !inst_part_hlpr_node("ROOT\\LEGACY_RDCUFIN2\\0000"),
          "no instance, an empty one, a child, another service");
    CHECK(inst_part_legacy_svc(NULL) == NULL &&
          inst_part_legacy_svc("") == NULL &&
          inst_part_legacy_svc("ROOT\\LEGACY_RDCUXHCI\\0000") == NULL,
          "no other device has a service here");

    printf("test_parts: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
