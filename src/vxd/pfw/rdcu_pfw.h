/*
 * rdcu_pfw.h - RDCUPFW.VXD, shared by rdcu_pfw.c (the control procedure
 * and the log), rdcu_pfw_io.c (the configuration ports) and
 * rdcu_pfw_data.c (the data); record 32.
 *
 * From xHCI98 3.6.0.0 (src/pfw/pfw.h); "record 32" and "record 30"
 * below are that project's design records, and a section with no record
 * named is record 32's.
 */

#ifndef RDCU_PFW_H
#define RDCU_PFW_H

#include "rdcu_pfw_vmm.h"
#include "rdcu_pfw_scan.h"

#ifdef RDCU95_HOST_TEST
void PfwControl(void);
#else
void __declspec(naked) PfwControl(void);
#endif

extern PFW_DDB RDCUPFW_DDB;
#ifndef RDCU95_HOST_TEST
/* Both the control object and the .def use the DDB's undecorated name. */
#pragma aux RDCUPFW_DDB "*";
#endif
extern PFW_RESULT PfwRes;
extern unsigned long PfwLogRc;      /* the registry write's outcome */
extern const char PfwStamp[];

#endif
