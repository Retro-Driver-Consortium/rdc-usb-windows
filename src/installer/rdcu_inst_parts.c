/* rdcu_inst_parts.c - the parts of the package this build carries. See
 * rdcu_inst_parts.h. Pure C, no Windows header. */

#include <stddef.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_parts.h"

/* Task 11.30 carries the pinned function driver's UAS INF and image,
 * with its IOS bridge in the 98 SE and ME package. */
#define INST_CARRIES_UAS    1

int inst_part_carried(int part)
{
    if (part == INST_PART_PFW || part == INST_PART_MARK) {
        /* Task 11.3: scripts\make-packages.ps1 writes both beside the
         * connection manager (design record 0017, section 7.2). */
        return 1;
    }
    return part == INST_PART_UAS ? INST_CARRIES_UAS : 0;
}

const char *inst_part_tb_file(int part, int fam, int arch, int index)
{
    if (index != 0) {
        return NULL;
    }
    if (part == INST_PART_PFW) {
        /* The family folders' rows of instPkgFiles; 64-bit Windows runs
         * neither image (design record 0017, section 3.5). */
        if (fam == INST_FAM_9X) {
            return "98-me\\cm\\RDCUPFW.VXD";
        }
        if (fam == INST_FAM_NT86) {
            return "nt-x86\\cm\\RDCUPFW.SYS";
        }
        return NULL;
    }
    if (part == INST_PART_MARK) {
        /* The engine's mk_exe for the program's own architecture; 98 SE
         * and ME run no mark service (inst_mk_system). */
        if (fam == INST_FAM_NT86 && arch == INST_ARCH_X86) {
            return "tools\\rdcumark\\RDCUMARK.EXE";
        }
        if (fam == INST_FAM_NT64 && arch == INST_ARCH_AMD64) {
            return "tools\\rdcumark\\RDCUMK64.EXE";
        }
        return NULL;
    }
    return NULL;
}

int inst_part_tb_verdict(int carried, int haveCm, int present, int total)
{
    return inst_part_verdict(carried && haveCm, present, total);
}

int inst_part_verdict(int carried, int present, int total)
{
    if (carried) {
        return present == total ? INST_PART_PRESENT : INST_PART_MISSING;
    }
    return present == 0 ? INST_PART_ABSENT : INST_PART_UNEXPECTED;
}

const char *inst_part_refusal(int part, int verdict)
{
    if (part == INST_PART_PFW || part == INST_PART_MARK) {
        if (verdict == INST_PART_MISSING) {
            return part == INST_PART_PFW ?
                   "The Thunderbolt / USB4 driver's PCI-port filter is "
                   "missing; unzip this release's package again: " :
                   "The Thunderbolt / USB4 driver's safe-removal mark "
                   "service is missing; unzip this release's package "
                   "again: ";
        }
        if (verdict == INST_PART_UNEXPECTED) {
            return "This package has no Thunderbolt / USB4 driver "
                   "(rdcucm.sys), but holds a file of its support; unzip "
                   "this release's package again: ";
        }
        return NULL;
    }
    if (part != INST_PART_UAS) {
        return NULL;
    }
    if (verdict == INST_PART_MISSING) {
        return "The UAS disk driver is incomplete (rdcuas.inf and "
               "rdcuas.sys belong together).";
    }
    if (verdict == INST_PART_UNEXPECTED) {
        return "This release has no UAS disk driver, and the folder holds "
               "rdcuas.inf or rdcuas.sys. Unzip this release's package "
               "again.";
    }
    return NULL;
}

int inst_part_key_goes(unsigned long subkeys, unsigned long values)
{
    return subkeys == 0UL && values == 0UL;
}

/* ROOT\LEGACY_<service>\<instance>, the legacy device node Windows makes
 * for one of the package's own legacy drivers: the helper, and the
 * upgrade's finishing service. Returns the service's name, or NULL. */
static const char *legacy_node_service(const char *id)
{
    static const struct {
        const char *prefix;
        const char *service;
    } nodes[] = {
        { "ROOT\\LEGACY_RDCUHLPR\\", "rdcuhlpr" },
        { "ROOT\\LEGACY_RDCUFIN\\", "rdcufin" }
    };
    size_t n;

    if (id == NULL) {
        return NULL;
    }
    for (n = 0; n < sizeof(nodes) / sizeof(nodes[0]); n++) {
        const char *want = nodes[n].prefix;
        size_t i;

        for (i = 0; want[i] != '\0'; i++) {
            int c = (unsigned char)id[i];

            if (c >= 'a' && c <= 'z') {
                c = c - 'a' + 'A';
            }
            if (c != want[i]) {
                break;
            }
        }
        if (want[i] != '\0') {
            continue;
        }
        /* One more part, the instance, and nothing under it. */
        if (id[i] == '\0') {
            return NULL;
        }
        for (; id[i] != '\0'; i++) {
            if (id[i] == '\\') {
                return NULL;
            }
        }
        return nodes[n].service;
    }
    return NULL;
}

const char *inst_part_legacy_svc(const char *id)
{
    return legacy_node_service(id);
}

int inst_part_hlpr_node(const char *id)
{
    return legacy_node_service(id) != NULL;
}

const char *inst_part_note(int part)
{
    return part == INST_PART_UAS ?
           "This package has no UAS disk driver (rdcuas.sys); continuing\n"
           "without it." : "";
}
