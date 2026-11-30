/* test_vid.c - the webcam driver rdcuvdu and the plan of each run for it
 * (src/installer/rdcu_inst_vid.c; this repository's design record 0062;
 * rdc-usb-function-drivers' design record 0044, section 2). This project's own
 * suite, not one of xHCI98's. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_vid.h"

static int way(int nt, int major, int minor, int arch, int served,
               int staged)
{
    return inst_vid_way(nt, (unsigned long)major, (unsigned long)minor, arch,
                        served, staged);
}

int main(void)
{
    RdcuHostNoDialogs();
    {
    int i;

    /* The names: 8.3, this project's prefix, the kind's two letters. */
    CHECK(strlen(INST_VID_INF) <= 12 && strlen(INST_VID_SYS) <= 12, "8.3 names");
    CHECK(strncmp(INST_VID_INF, "rdcu", 4) == 0 &&
          strncmp(INST_VID_SYS, "rdcu", 4) == 0, "this project's prefix");
    CHECK(strcmp(INST_VID_INF + strlen(INST_VID_INF) - 4, ".inf") == 0 &&
          strcmp(INST_VID_SYS + strlen(INST_VID_SYS) - 4, ".sys") == 0,
          "the file kinds");

    /* The systems the driver is for (record 0044, section 2). */
    CHECK(inst_vid_for(0, 4, 10, 0) && inst_vid_for(0, 4, 90, 0) &&
          inst_vid_for(1, 5, 0, 0) && inst_vid_for(1, 5, 1, 0),
          "98 first edition and SE, ME, 2000 and XP");
    CHECK(!inst_vid_for(0, 4, 0, 0), "95 is not");
    CHECK(!inst_vid_for(1, 3, 51, 0) && !inst_vid_for(1, 4, 0, 0),
          "NT 3.51 and NT 4.0 are not");
    CHECK(!inst_vid_for(1, 5, 2, 0) && !inst_vid_for(1, 6, 0, 0) &&
          !inst_vid_for(1, 10, 0, 0), "XP x64, Vista and 10 are not");
    CHECK(!inst_vid_for(1, 5, 0, 1) && !inst_vid_for(0, 4, 90, 1),
          "no amd64 image");

    /* The way, with and without a service (record 0044, section 2). */
    for (i = 0; i < 4; i++) {
        /* 98 (4.10), ME (4.90), 2000 (5.0), XP (5.1). */
        int major = i < 2 ? 4 : 5;
        int minor = i == 0 ? 10 : i == 1 ? 90 : i == 2 ? 0 : 1;

        CHECK_EQ(way(i < 2 ? 0 : 1, major, minor, 0, 0, 0), INST_VID_STAGE,
                 "no service: staged");
        CHECK_EQ(way(i < 2 ? 0 : 1, major, minor, 0, 0, 1), INST_VID_STAGE,
                 "staged again where a service is still absent");
        CHECK_EQ(way(i < 2 ? 0 : 1, major, minor, 0, 0, -1), INST_VID_STAGE,
                 "an unread record does not stop the stage");
        CHECK_EQ(way(i < 2 ? 0 : 1, major, minor, 0, 1, 1), INST_VID_REMOVE,
                 "service now present: remove what an earlier run staged");
        CHECK_EQ(way(i < 2 ? 0 : 1, major, minor, 0, 1, 0), INST_VID_KEEP,
                 "service present, nothing staged: keep Windows' own");
        CHECK_EQ(way(i < 2 ? 0 : 1, major, minor, 0, 1, -1), INST_VID_UNREAD,
                 "service present, the record unread: nothing is removed");
        CHECK_EQ(way(i < 2 ? 0 : 1, major, minor, 0, -1, 1), INST_VID_UNREAD,
                 "a service unread: nothing, and say so");
    }

    /* Not for this system: nothing, whatever was read. */
    CHECK_EQ(way(0, 4, 0, 0, 1, 1), INST_VID_OUT, "95");
    CHECK_EQ(way(1, 5, 2, 0, 0, 1), INST_VID_OUT, "XP x64");
    CHECK_EQ(way(1, 5, 1, 1, 0, 0), INST_VID_OUT, "amd64 XP");

    /* The package's pair (design record 0062, section 9.1). */
    CHECK(strcmp(INST_VID_DIR, "video") == 0 && strlen(INST_VID_DIR) <= 8,
          "the pair's folder, within 8.3");
    CHECK_EQ(inst_vid_carried(1, 1), INST_VID_P_BOTH, "both files");
    CHECK_EQ(inst_vid_carried(0, 0), INST_VID_P_NONE, "neither file");
    CHECK_EQ(inst_vid_carried(1, 0), INST_VID_P_BROKEN, "the INF alone");
    CHECK_EQ(inst_vid_carried(0, 1), INST_VID_P_BROKEN, "the image alone");
    CHECK_EQ(inst_vid_carried(-1, 1), INST_VID_P_BROKEN, "the INF unread");
    CHECK_EQ(inst_vid_carried(1, -1), INST_VID_P_BROKEN, "the image unread");
    CHECK_EQ(inst_vid_carried(-1, -1), INST_VID_P_BROKEN, "neither read");
    CHECK_EQ(inst_vid_carried(0, -1), INST_VID_P_BROKEN,
             "one absent, one unread");
    CHECK_EQ(inst_vid_carried(-1, 0), INST_VID_P_BROKEN,
             "one unread, one absent");

    /* The pair's names, as the package copy's walk asks of each file. */
    CHECK(inst_vid_file_is("rdcuvdu.inf") && inst_vid_file_is("rdcuvdu.sys"),
          "the two names");
    CHECK(inst_vid_file_is("RDCUVDU.INF") && inst_vid_file_is("RdcuVdu.Sys"),
          "in either case");
    CHECK(!inst_vid_file_is("rdcuvdu.in_") && !inst_vid_file_is("rdcuvdu") &&
          !inst_vid_file_is("rdcuvdu.infx") && !inst_vid_file_is("") &&
          !inst_vid_file_is("rdcuhdu.inf") && !inst_vid_file_is("usbvideo.inf"),
          "no other name");

    /* The ids, as src\wdm\class\rdcuvdu.inf's [Models] has them. */
    CHECK(strcmp(instVidIds[0], "USB\\Class_0E&SubClass_03&Prot_00") == 0 &&
          strcmp(instVidIds[1], "USB\\Class_0E&SubClass_01&Prot_00") == 0 &&
          strcmp(instVidIds[2], "USB\\Class_0E&SubClass_01&Prot_01") == 0 &&
          instVidIds[INST_VID_IDS] == NULL, "the three ids, then NULL");

    printf("test_vid: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
