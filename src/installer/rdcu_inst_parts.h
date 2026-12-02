/* rdcu_inst_parts.h - the parts of the package this build carries (design
 * record 0002, section 9.1, Q20: adopted for the work, open to the
 * maintainers).
 *
 * The declaration is shared by Setup and the package builders. Each
 * carried part needs its files for the running Windows family.
 *
 * This file and rdcu_inst_parts.c are this project's own, outside the
 * arrival plan. Pure C, no Windows header (rdcu_inst_core.h for its
 * constants alone); tests\host\test_parts.c. */

#ifndef RDCU_INST_PARTS_H
#define RDCU_INST_PARTS_H

#define INST_PART_UAS       0   /* the UAS disk driver: rdcuas.inf, .sys */
/* Roadmap task 11.3 (design record 0002, section 9.4): the two parts that
 * go with the connection manager. Each is carried; the package check holds
 * its files to whether the connection manager is in the package, all of
 * them with it and none without it. */
#define INST_PART_PFW       1   /* XHCIPFW: cm\RDCUPFW.VXD in 98-me\,
                                   cm\RDCUPFW.SYS in nt-x86\, none in
                                   nt-x64\                               */
#define INST_PART_MARK      2   /* the mark service for the program's
                                   architecture, tools\rdcumark\; read on
                                   NT alone                              */
#define INST_PARTS          3

/* 1 when this build's package carries the part. */
int inst_part_carried(int part);

/* Task 11.3: the index-th file of INST_PART_PFW or INST_PART_MARK, from
 * the package's root, for the family folder fam (INST_FAM_*) and the
 * program's architecture arch (INST_ARCH_*); NULL after the last, and for
 * any other part, family or architecture. */
const char *inst_part_tb_file(int part, int fam, int arch, int index);

/* Task 11.3: the verdict for one of those parts: carried, its files
 * present of total, and whether the package holds the connection manager
 * (haveCm). Not carried, or no connection manager: none of its files may
 * be there. */
int inst_part_tb_verdict(int carried, int haveCm, int present, int total);

/* A part's files as the package holds them: present of total. */
#define INST_PART_ABSENT        0   /* not carried, none there: goes on  */
#define INST_PART_PRESENT       1   /* carried, all there                */
#define INST_PART_MISSING       (-1) /* carried, a file not there        */
#define INST_PART_UNEXPECTED    (-2) /* not carried, a file there        */
int inst_part_verdict(int carried, int present, int total);

/* The refusal's text for a verdict below 0, else NULL. For
 * INST_PART_PFW and INST_PART_MARK it ends with ": ", the file's path to
 * follow it. */
const char *inst_part_refusal(int part, int verdict);
/* What the console says once of a part not carried. */
const char *inst_part_note(int part);

/* 1 when a registry key of this package's own, which the uninstall has
 * just taken its values out of, is to be removed: nothing is left in it. A
 * value the package does not know, or a subkey, keeps the key. */
int inst_part_key_goes(unsigned long subkeys, unsigned long values);

/* Design record 0002, section 8.4 (roadmap question 72): 1 when a device
 * instance id is the device node Windows 2000 to 7 make for the x86
 * helper, a legacy driver: ROOT\LEGACY_RDCUHLPR\<instance>, any case; the
 * finishing service's ROOT\LEGACY_RDCUFIN\<instance> too. The
 * uninstall removes it once the helper's service is gone or marked for
 * deletion. */
int inst_part_hlpr_node(const char *id);

/* The service that owns a node inst_part_hlpr_node accepts: "rdcuhlpr" for
 * ROOT\LEGACY_RDCUHLPR\<instance>, "rdcufin" for ROOT\LEGACY_RDCUFIN\<instance>
 * (the upgrade's finishing service), else NULL. */
const char *inst_part_legacy_svc(const char *id);

#endif
