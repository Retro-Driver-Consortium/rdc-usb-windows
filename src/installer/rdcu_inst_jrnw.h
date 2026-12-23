/* rdcu_inst_jrnw.h - the upgrade's journal on the system (design record
 * 0002, sections 6.6 and 6.7): JRN_IO for rdcu_inst_jrn.c, on the registry,
 * RegFlushKey, the boot marker file and the trigger, in rdcu_inst_jrnw.c;
 * and what the engine is to give the finishing step when the upgrade is
 * wired in (section 6.12, "The wiring"). Pure C here; the .c is the
 * programs'. */

#ifndef RDCU_INST_JRNW_H
#define RDCU_INST_JRNW_H

#include "rdcu_inst_jrn.h"

/* The names (section 6.6; Q44, roadmap question 880): the
 * journal's store and the result under HKEY_LOCAL_MACHINE, the marker's
 * file name in the install folder, the finishing program and the trigger
 * that starts it. */
#define JRNW_STORE_KEY      "Software\\RdcUsb\\Upgrade"
#define JRNW_RESULT_KEY     "Software\\RdcUsb\\UpgradeResult"
#define JRNW_RESULT_VALUE   "Result"
#define JRNW_MARKER         "RDCUUPG.BOT"
#define JRNW_PROGRAM        "RDCUFIN.EXE"
#define JRNW_PROGRAM64      "RDCUFN64.EXE"
#define JRNW_SERVICE        "rdcufin"
#define JRNW_SERVICE_SHOWN  "RDC USB upgrade finish"
#define JRNW_RUNSERVICES \
    "Software\\Microsoft\\Windows\\CurrentVersion\\RunServices"
/* Not RdcUsbUpgrade, record 0002's first proposal: a name of that form is a
 * driver setting's (AGENTS.md), which this is not; named as the Tree's Run
 * value is, RDC USB Tree (Q43). */
#define JRNW_RUNSERVICES_VALUE "RDC USB Upgrade"
#define JRNW_SWITCH         "/finish"
#define JRNW_UAS_SWITCH     "/uascheck "

int inst_uas_finish_9x(unsigned long nonce, void (*log)(const char *line));

#define JRNW_PATH           272

/* A device entry's target (JRN_K_DEVICE) and the engine's own kinds
 * (JRN_K_OTHER) are read and changed by the engine, as JRN_IO's three
 * target calls say; NULL until the wiring, which then answers "not read". */
typedef struct JRNW_DEV {
    void *Ctx;
    int (*Read)(void *ctx, int kind, const char *target, char *buf,
                size_t cap);
    int (*Apply)(void *ctx, int kind, const char *target, const char *data);
    int (*Durable)(void *ctx, int kind, const char *target);
} JRNW_DEV;

typedef struct JRNW {
    JRN_IO Io;
    int Nt;
    char Marker[JRNW_PATH];         /* the boot marker's full path        */
    char Source[JRNW_PATH];         /* the finishing program to register  */
    char Start[JRNW_PATH];          /* its copy, as this program reaches it */
    char Seen[JRNW_PATH];           /* its copy, as the system starts it  */
    JRNW_DEV Dev;
    void (*Log)(const char *line);
} JRNW;

/* CopyFile's work and answer (0 failed, GetLastError the reason), the copy
 * on the disk when it returns on 98 and ME. There a flush commits only what
 * was written through its own handle, and CopyFile closes its own without
 * one: a power cut then leaves the copy absent or its bytes wrong. So there
 * the copy is written, flushed and closed here, with the source's
 * attributes and last write time. On NT it is CopyFile. */
int inst_jrnw_copy(const char *from, const char *to, int failIfExists, int nt);

/* A file another call renamed or wrote, its data and its name on the disk
 * before the caller goes on: 1 done, 0 failed. On NT it is opened and
 * flushed. On 98 and ME its bytes are first written again as they are
 * through the handle flushed (inst_jrnw_copy says why), its last write
 * time kept. The one helper for every such flush. */
int inst_jrnw_flush_name(const char *path, int nt);

/* Fills w for the system: installDir the folder that holds the marker
 * (no backslash at the end), source the finishing program this package
 * carries (RDCUFIN.EXE, or RDCUFN64.EXE on 64-bit Windows), log may be
 * NULL. 1 filled; 0 a path too long or the system folder not read. */
int inst_jrnw_windows_dir(char *out, size_t cap);
int inst_jrnw_init(JRNW *w, const char *installDir, const char *source,
                   void (*log)(const char *line));

/* ---- what the engine gives the finishing step (the wiring) ---------------
 * Declared here, written in the engine at the wiring (rdcu_inst_eng.c is
 * not changed by this groundwork): until then rdcufin.c does not link. */

/* The one-run-at-a-time lock of task 11.20, the engine's run guard: 1
 * taken; 0 another run holds it. */
int inst_upg_lock(void);
void inst_upg_unlock(void);

/* The engine's steps for the journal (stage 2's check and removals, the
 * rollback's read-back, its last flush, this package's uninstall) and its
 * device targets; the install folder recorded by this project's own record
 * (Software\RdcUsb). 1 given. */
int inst_upg_ops(JRN_OPS *ops, JRNW_DEV *dev, char *installDir, size_t cap,
                 void (*log)(const char *line));

/* The journal's I/O the engine's steps use for the boot marker around a
 * UAS drive's removal (design record 0056, section 11); given before the
 * journal is taken up. */
void inst_upg_io(const JRN_IO *io);

/* Append a deletion to WININIT.INI with the installer's run guard held. */
int inst_jrnw_delete_9x(const char *path, void (*log)(const char *));
int inst_jrnw_delete_uas_9x(const char *path, void (*log)(const char *));

#endif
