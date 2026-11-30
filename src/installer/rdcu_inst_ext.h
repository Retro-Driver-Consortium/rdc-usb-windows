/* rdcu_inst_ext.h - the external drivers of rdc-usb-external-drivers the
 * external download carries in EXTDRV\, and the page that offers them
 * (design record 0002, section 9.6; roadmap task 11.9). The download's
 * layout is design record 0012, section 11.13. This file and rdcu_inst_ext.c
 * are this project's own, outside the arrival plan. Pure C, no Windows
 * header; tests\host\test_ext.c. */

#ifndef RDCU_INST_EXT_H
#define RDCU_INST_EXT_H

#include <stddef.h>
#include "rdcu_inst_core.h"
#include "rdcu_inst_nt.h"

/* The folder in the download that carries the external drivers, beside the
 * family folders (design record 0012, section 11.13). */
#define INST_EXT_DIR        "EXTDRV"

/* What the download carries, read from the folder's attributes as
 * inst_cls_dir reads CLASS's: a folder; proven absent; something else of
 * that name (a file, a reparse point), never read through; or not known. */
#define INST_EXT_ABSENT     0
#define INST_EXT_FOLDER     1
#define INST_EXT_FOREIGN    2
#define INST_EXT_UNREAD     (-1)
#define INST_EXT_CONTROL_COUNT 4
int inst_ext_control(const char *text, unsigned long len, const char *pin,
                     char hashes[INST_EXT_CONTROL_COUNT][65]);
int inst_ext_inventory_subset(const char *after, const char *before);
int inst_ext_pending(const char *data, char *hash, char *before, size_t cap,
                     char *name, size_t nameCap);

int inst_ext_carried(unsigned long attrs, unsigned long error);

/* The page's choice: 1 shown (the USB drivers are in the run and the
 * download carries the external set), 0 skipped. */
int inst_ext_page(int usb, int carried);

/* Ordered by the total priority of record 0002 section 9.7. */
#define INST_EXT_LABEL_COUNT 17
typedef struct INST_EXT_LABEL {
    const char *Name;
    const char *Tokens;
} INST_EXT_LABEL;
extern const INST_EXT_LABEL instExtLabels[INST_EXT_LABEL_COUNT];
int inst_ext_label(const char *name);
INST_U32 inst_ext_mask(int label);
/* One per-INF policy fact supplied by the checked source table, not inferred
 * from a folder. Candidates overrides the label only for a documented path
 * exception. Mixed permits the bare label's extra x64 candidates. Systems
 * is the actual INF/dependency mask. Stage 0 includes unsupported COPY rows. */
typedef struct INST_EXT_ROW {
    const char *Id;
    const char *Label;
    INST_U32 Systems;
    INST_U32 Candidates;    /* 0: use label mask */
    int Mixed;
    int Stage;
} INST_EXT_ROW;
/* STAGE.TXT already gives the checked per-INF intersection. */
void inst_ext_stage_row(INST_EXT_ROW *row, const char *id, int label,
                        const INST_STAGE_LINE *stage);
int inst_ext_row_for(const INST_EXT_ROW *row, int token);
/* Winning label index, independent of row order; -1: no offer. */
int inst_ext_choose(const INST_EXT_ROW *rows, int count, const char *id,
                     int token);
/* A package is one choice, however many INFs and dependencies it contains.
 * Eligible includes table, dependencies and the engine's signature gate. */
typedef struct INST_EXT_PKG {
    const char *Id;
    int Eligible;
    int Tick;
    int CanClear;  /* earlier selection on this system */
} INST_EXT_PKG;
void inst_ext_first(INST_EXT_PKG *pkgs, int count, const int *installed);
/* 1 valid, 0 refusal with a line; validates even negative individual ids.
 * carried is INST_EXT_* after the complete optional inventory is checked. */
int inst_ext_validate(INST_OPTS *opts, INST_EXT_PKG *pkgs, int count,
                       int carried, char *line, size_t cap);
void inst_ext_apply(INST_EXT_PKG *pkgs, int count, const INST_OPTS *opts);
int inst_ext_group_state(const INST_EXT_PKG *pkgs, int count);

/* Record 0083: exact audited images, no automatic selection. */
#define INST_EXT_OLD_COUNT 2
typedef struct INST_EXT_OLD {
    const char *Name;
    const char *Image;
    const char *Rel;
    const char *Sha;
    const char *InfRel; /* NULL: the selected-device INF is generated */
    const char *InfSha;
    const char *Inf;
    int NtOnly;
} INST_EXT_OLD;
extern const INST_EXT_OLD instExtOld[INST_EXT_OLD_COUNT];
int inst_ext_old_allowed(int index, int nt, const char *sha);
/* Exactly USB\VID_hhhh&PID_hhhh, upper case; no class or instance match. */
int inst_ext_old_id(const char *id);
int inst_ext_old_instance(const char *instance, char *id, size_t cap);
int inst_ext_old_select(NTI_DRV *d, const char *id);
/* libusb's selected-id hosted INF, or 0 for bad input/short output. */
int inst_ext_old_inf(const char *id, char *out, size_t cap);
/* Default and unattended choices never select an external driver. */
int inst_ext_old_pick(const char *answer, int unattended);

#endif
