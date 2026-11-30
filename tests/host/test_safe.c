/* test_safe.c - the pure half of where the installer and the Tree start
 * programs from, and of the uninstall's private copy
 * (src/installer/rdcu_inst_safe.c; design record 0002, section 9.2). This
 * project's own suite, not one of xHCI98's. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_safe.h"

int main(void)
{
    RdcuHostNoDialogs();
    {
    char leaf[INST_UNDIR_LEAF_CHARS];
    char small[8];
    char cmd[256];
    unsigned long s0;
    unsigned long s1;
    int i;
    int same;

    /* The private folder's name: RDCUhhhh.hhh, 8.3, 28 bits of the seed. */
    inst_undir_leaf(leaf, sizeof(leaf), 0x0123456UL);
    CHECK(strcmp(leaf, "RDCU0123.456") == 0, "the leaf's form");
    inst_undir_leaf(leaf, sizeof(leaf), 0xFFFFFFFFUL);
    CHECK(strcmp(leaf, "RDCUFFFF.FFF") == 0, "28 bits of the seed");
    CHECK_EQ((int)strlen(leaf), 12, "8.3: twelve characters");
    inst_undir_leaf(small, sizeof(small), 1UL);
    CHECK(small[0] == '\0', "a buffer too small takes nothing");

    CHECK_EQ(inst_undir_leaf_ok("RDCU0123.456"), 1, "the form taken");
    CHECK_EQ(inst_undir_leaf_ok("rdcuabcd.ef0"), 1, "either case");
    CHECK_EQ(inst_undir_leaf_ok("RDCUUN"), 0, "the old fixed name refused");
    CHECK_EQ(inst_undir_leaf_ok("RDCU0123.45"), 0, "too short");
    CHECK_EQ(inst_undir_leaf_ok("RDCU0123.4567"), 0, "too long");
    CHECK_EQ(inst_undir_leaf_ok("RDCU01G3.456"), 0, "not hex");
    CHECK_EQ(inst_undir_leaf_ok("RDCU0123_456"), 0, "no dot");
    CHECK_EQ(inst_undir_leaf_ok("XDCU0123.456"), 0, "not RDCU");
    CHECK_EQ(inst_undir_leaf_ok("RDCU..\\..\\.."), 0, "no path parts");
    CHECK_EQ(inst_undir_leaf_ok(""), 0, "empty");
    CHECK_EQ(inst_undir_leaf_ok(NULL), 0, "none");

    /* Every leaf made is one the copy takes for its own. */
    same = 1;
    for (i = 0; i < 64; i++) {
        inst_undir_leaf(leaf, sizeof(leaf),
                        inst_undir_seed(1000UL, 4UL, 77UL, (unsigned long)i));
        if (!inst_undir_leaf_ok(leaf)) {
            same = 0;
        }
    }
    CHECK(same, "every leaf made has the form");
    /* The seeds of neighbouring tries, and of runs a tick apart, differ in
     * the bits the leaf uses. */
    s0 = inst_undir_seed(1000UL, 4UL, 77UL, 0UL) & 0x0FFFFFFFUL;
    s1 = inst_undir_seed(1000UL, 4UL, 77UL, 1UL) & 0x0FFFFFFFUL;
    CHECK(s0 != s1, "two tries, two names");
    s1 = inst_undir_seed(1001UL, 4UL, 77UL, 0UL) & 0x0FFFFFFFUL;
    CHECK(s0 != s1, "a tick apart, two names");
    s1 = inst_undir_seed(1000UL, 8UL, 77UL, 0UL) & 0x0FFFFFFFUL;
    CHECK(s0 != s1, "two processes, two names");

    /* The starter's exit code: the copy's own, else failed. */
    for (i = 0; i <= 5; i++) {
        CHECK_EQ(inst_un_child_code(1, (unsigned long)i), i,
                 "an installer's code passes through");
    }
    CHECK_EQ(inst_un_child_code(1, 6UL), 2, "an unknown code is failed");
    CHECK_EQ(inst_un_child_code(1, 0xC0000005UL), 2,
             "a crash's status is failed");
    CHECK_EQ(inst_un_child_code(1, 259UL), 2,
             "STILL_ACTIVE is failed");
    CHECK_EQ(inst_un_child_code(0, 0UL), 2, "not waited for: failed");
    CHECK_EQ(inst_un_child_code(0, 3UL), 2, "not read: failed");

    /* The Tree's command line for a device's properties. */
    CHECK_EQ(inst_props_cmd(cmd, sizeof(cmd), "C:\\WINDOWS\\system32\\rundll32.exe",
                            "C:\\WINDOWS\\system32\\devmgr.dll",
                            "PCI\\VEN_1B36&DEV_000D\\3&1&0"), 1, "made");
    CHECK(strcmp(cmd, "\"C:\\WINDOWS\\system32\\rundll32.exe\" "
                      "C:\\WINDOWS\\system32\\devmgr.dll,DeviceProperties_RunDLL "
                      "/DeviceID PCI\\VEN_1B36&DEV_000D\\3&1&0") == 0,
          "rundll32 quoted, the library by its path, the id");
    CHECK_EQ(inst_props_cmd(cmd, sizeof(cmd), "C:\\Program Files\\r.exe",
                            "C:\\W\\devmgr.dll", "X"), 1,
             "a program's path with a space is quoted");
    CHECK_EQ(inst_props_cmd(cmd, sizeof(cmd), "C:\\W\\rundll32.exe",
                            "C:\\My Windows\\devmgr.dll", "X"), 0,
             "a library's path with a space is refused");
    CHECK(cmd[0] == '\0', "nothing left on a refusal");
    CHECK_EQ(inst_props_cmd(cmd, sizeof(cmd), "C:\\W\\rundll32.exe",
                            "C:\\W,X\\devmgr.dll", "X"), 0,
             "a library's path with a comma is refused");
    CHECK_EQ(inst_props_cmd(cmd, sizeof(cmd), "C:\\W\\r\"x.exe",
                            "C:\\W\\devmgr.dll", "X"), 0, "a quote refused");
    CHECK_EQ(inst_props_cmd(cmd, sizeof(cmd), "C:\\W\\rundll32.exe",
                            "C:\\W\\devmgr.dll", "A\"B"), 0,
             "a quote in the id refused");
    CHECK_EQ(inst_props_cmd(cmd, sizeof(cmd), "rundll32.exe",
                            "C:\\W\\devmgr.dll", ""), 0, "no id");
    CHECK_EQ(inst_props_cmd(cmd, 20, "C:\\W\\rundll32.exe",
                            "C:\\W\\devmgr.dll", "X"), 0, "too long");

    printf("test_safe: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
