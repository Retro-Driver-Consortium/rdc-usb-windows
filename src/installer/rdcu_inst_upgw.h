/* rdcu_inst_upgw.h - the upgrade from xHCI98, its first stage: the system
 * reads and writes that need nothing of the engine (design record 0056,
 * sections 2.2 to 2.5). This project's own, outside the arrival plan and
 * its maps, so that xHCI98's names stay as xHCI98 spells them. Pure C
 * here; the .c is the programs'. */

#ifndef RDCU_INST_UPGW_H
#define RDCU_INST_UPGW_H

#include <stddef.h>

#include "rdcu_inst_x98.h"
#include "rdcu_inst_upg.h"

/* The release found (section 2.2): the bound image's version (NT: the
 * xhci98 service's ImagePath; 98 SE and ME: images9x, the NTMPDriver names
 * of the controllers bound to xhci98, in System32\Drivers), else
 * xhcicm.sys, else the Tree in xHCI98's recorded folder; and the uninstall
 * entry's DisplayVersion. Each read goes to inst_x98_release_add; two that
 * differ are logged as mixed. */
void inst_upgw_release(X98_REL *rel, int nt, const char *const *images9x,
                       unsigned n9x, void (*log)(const char *line));

/* A restart owed for xHCI98 (section 2.2): 1, 0, or -1 not read. */
int inst_upgw_restart_owed(int nt, void (*log)(const char *line));

/* The restore point (Q1179): on ME and XP to 10, begun and ended at once,
 * best effort, its answer logged. */
void inst_upgw_restore_point(int nt, unsigned long major,
                             unsigned long minor, void (*log)(const char *line));

/* xHCI98's Tree asked to quit (section 2.3, step 9): its quit event set
 * and WM_CLOSE posted to its window; never terminated. */
void inst_upgw_tree_close(int nt, unsigned long major,
                          void (*log)(const char *line));

/* The rollback material of one controller (Q1178): its INF by the name in
 * its driver key's InfPath, the section InfSection and InfSectionExt name
 * (sectionExt may be NULL or ""), every file the section copies present
 * and opened for reading where [DestinationDirs] places it. 1 complete; 0
 * something missing; -1 not read. */
int inst_upgw_material(const char *infName, const char *section,
                       const char *sectionExt, int nt,
                       void (*log)(const char *line));

/* As material, additionally visiting each readable destination. A visitor
 * returns 1 only when its saved bytes were kept or matched. */
int inst_upgw_material_ex(const char *infName, const char *section,
                          const char *sectionExt, int nt,
                          void (*log)(const char *line),
                          int (*file)(void *ctx, const char *path), void *ctx);

/* An INF's text by the name in a driver key's InfPath, for the changed-
 * settings list's defaults (record 0002, section 6.5): the file
 * inst_upgw_material reads (%windir%\INF, then INF\OTHER on 98 SE and ME).
 * 1 with *text, free it with inst_upgw_inf_free; 0 absent; -1 not read. */
int inst_upgw_inf_text(const char *infName, int nt, char **text);
void inst_upgw_inf_free(char *text);

/* A key under HKEY_LOCAL_MACHINE as a copy (inst_upg_copy_add's form, in
 * the order of its names), "-" for no such key: JRN_PRESENT or
 * JRN_UNREADABLE. */
int inst_upgw_key_read(const char *key, char *buf, size_t cap);

/* The key given data: "-" deletes it (a key with a subkey is not deleted:
 * not done); else the key made where it is not and given the copy whole
 * (inst_upg_key_put). 1 done. */
int inst_upgw_key_apply(const char *key, const char *data);

/* The key's hive written to the disk (NT: RegFlushKey on the key, or on
 * its parent where it is gone; 98 SE and ME: on HKEY_LOCAL_MACHINE). */
int inst_upgw_key_durable(const char *key, int nt);

/* The keep text of a key (section 2.3, step 3): prefix, then the key as
 * inst_upgw_key_read reads it. JRN_PRESENT, JRN_ABSENT (no key: nothing
 * kept) or JRN_UNREADABLE. */
int inst_upgw_key_copy(const char *prefix, const char *key, char *buf,
                       size_t cap);

/* xHCI98's recorded install folder (Software\xhci98, InstallDir): 1 and
 * the folder; 0 none or not read. */
int inst_upgw_x98_dir(char *buf, size_t cap);

/* 1 when one of the table's services is running (NT; 98 SE and ME have
 * no service controller for them: 0); -1 not read. Query xhciuas alone
 * if uasOnly is set, or the other table services otherwise. */
int inst_upgw_service_running(int nt, int uasOnly);

/* A service asked to stop and read until it is stopped, for up to 30 s
 * (NT; record 0056, section 8, step 4): 1 stopped or not there; 0 still
 * running, or not read. A line to log. */
int inst_upgw_service_stop(const char *name, void (*log)(const char *line));

/* The DriverVer version of an INF in %windir%\INF (then INF\OTHER on 98 SE
 * and ME) by its name (record 0056, section 7.2): 1 and out; 0 the INF has
 * none; -1 the INF absent or not read, or its DriverVer does not parse. */
int inst_upgw_inf_version(const char *infName, int nt, char *out,
                          size_t cap);

#endif
