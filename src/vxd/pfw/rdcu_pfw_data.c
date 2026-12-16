/*
 * rdcu_pfw_data.c - RDCUPFW.VXD's data: the device descriptor block, the
 * result of the step and the stamp (sections 5.1 and 6).
 *
 * In an object of its own: the 98 DDK's LINK 5.12 mislinks a reference
 * from an object's code back to data that object defined earlier (record
 * 30 section 6.1), so every data reference from the code is an external.
 *
 * From xHCI98 3.6.0.0 (src/pfw/pfw_data.c); "record 32" and "record 30"
 * below are that project's design records, and a section with no record
 * named is record 32's.
 */

#include "rdcu_pfw.h"
#include "rdcu_pfw_mbox.h"
#ifdef RDCU95_HOST_TEST
#include "../../include/rdcu_version.h"
#else
#include "../rdcu_version.h"

/* The export the .def names (RDCUPFW_DDB @1), undecorated. */
#pragma aux RDCUPFW_DDB "*";
#endif

PFW_DDB RDCUPFW_DDB = {
    0, PFW_DDK_VERSION, PFW_UNDEFINED_DEVICE_ID,
    RDCU_VERSION_MAJOR, RDCU_VERSION_MINOR, 0,
    { 'R', 'D', 'C', 'U', 'P', 'F', 'W', ' ' },
    PFW_INIT_ORDER,
    (unsigned long)PfwControl, 0, 0, 0, 0,
    (unsigned long)&PfwMailbox, 0, 0, 0,
    PFW_DDB_PREV, sizeof(PFW_DDB),
    PFW_DDB_RSV1, PFW_DDB_RSV2, PFW_DDB_RSV3
};

PFW_RESULT PfwRes = { 0 };

unsigned long PfwLogRc = 0;

const char PfwStamp[] = "RDCUPFW.VXD " XHCI_VER_STR;
