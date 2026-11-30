/* rdcu_inst_bdk.c - the Windows disk's device path for the 98 SE and ME
 * boot converter (design record 0002, section 6.12, Q45).
 *
 * An incomplete read leaves the chain unread so the converter can
 * distinguish an unknown path from a controller absent from the path. */

#include <stdio.h>
#include <string.h>

#include "rdcu_inst_bdk.h"

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

static int eq_i(const char *a, const char *b)
{
    while (*a != '\0' && lower((unsigned char)*a) == lower((unsigned char)*b)) {
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static void say(const BDK_IO *io, const char *a, const char *b)
{
    char line[BDK_ID_CHARS + 200];

    if (io->Log == NULL) {
        return;
    }
    if (strlen(a) + (b != NULL ? strlen(b) : 0) + 1 > sizeof(line)) {
        b = "(too long for the log)";
    }
    strcpy(line, a);
    if (b != NULL) {
        strcat(line, b);
    }
    io->Log(io->Ctx, line);
}

static void unread(const BDK_IO *io, BDK_PATH *p, const char *why,
                   const char *what)
{
    p->State = -1;
    p->Count = 0;
    strncpy(p->Why, why, sizeof(p->Why) - 1);
    p->Why[sizeof(p->Why) - 1] = '\0';
    say(io, "windows disk (98 SE, ME): not read: ", why);
    if (what != NULL) {
        say(io, "windows disk (98 SE, ME): at ", what);
    }
}

/* 1 when the assignment's text holds the letter (98's value lists the
 * letters a disk's partitions were given, "CD" for two). */
static int holds(const char *letters, char letter)
{
    const char *s;

    for (s = letters; *s != '\0'; s++) {
        if (lower((unsigned char)*s) == lower((unsigned char)letter)) {
            return 1;
        }
    }
    return 0;
}

void inst_bdk_read(const BDK_IO *io, BDK_PATH *p)
{
    char id[BDK_ID_CHARS];
    char letters[64];
    char up[BDK_ID_CHARS];
    unsigned long i;
    unsigned found = 0;
    int r;

    memset(p, 0, sizeof(*p));
    if (!((io->Letter >= 'A' && io->Letter <= 'Z') ||
          (io->Letter >= 'a' && io->Letter <= 'z'))) {
        unread(io, p, "the Windows folder is not on a lettered drive", NULL);
        return;
    }
    for (i = 0;; i++) {
        if (i >= BDK_NODES_MAX) {
            unread(io, p, "more device nodes than the bound", NULL);
            return;
        }
        r = io->Node(io->Ctx, i, id, sizeof(id));
        if (r == BDK_ABSENT) {
            break;
        }
        if (r != BDK_PRESENT) {
            unread(io, p, "the device tree", NULL);
            return;
        }
        r = io->Letters(io->Ctx, id, letters, sizeof(letters));
        if (r == BDK_ABSENT) {
            continue;
        }
        if (r != BDK_PRESENT) {
            unread(io, p, "a drive letter assignment", id);
            return;
        }
        if (!holds(letters, io->Letter)) {
            continue;
        }
        if (found++ == 0) {
            strcpy(p->Ids[0], id);
        } else {
            unread(io, p, "more than one device holds the Windows drive", id);
            return;
        }
    }
    if (found == 0) {
        /* A drive in MS-DOS compatibility mode is served through the BIOS,
         * whose USB disk emulation may be behind any controller. */
        unread(io, p, "no device holds the Windows drive (MS-DOS "
                      "compatibility mode, or not traced)", NULL);
        return;
    }
    r = io->Started(io->Ctx, p->Ids[0]);
    if (r != 1) {
        unread(io, p, r == 0 ? "the Windows disk is not started or has a "
                               "problem code"
                             : "the Windows disk's status", p->Ids[0]);
        return;
    }
    say(io, "windows disk (98 SE, ME): ", p->Ids[0]);
    p->Count = 1;
    for (;;) {
        r = io->Parent(io->Ctx, p->Ids[p->Count - 1], up, sizeof(up));
        if (r == BDK_ABSENT) {
            break;
        }
        if (r != BDK_PRESENT) {
            unread(io, p, "a parent of the Windows disk", NULL);
            return;
        }
        if (p->Count >= BDK_DEPTH) {
            unread(io, p, "the Windows disk's chain is longer than the bound",
                   NULL);
            return;
        }
        strcpy(p->Ids[p->Count++], up);
        say(io, "windows disk (98 SE, ME): under ", up);
    }
    p->State = 1;
}

int inst_bdk_has(const BDK_PATH *p, const char *instanceId)
{
    unsigned i;

    if (p->State != 1) {
        return -1;
    }
    for (i = 0; i < p->Count; i++) {
        if (eq_i(p->Ids[i], instanceId)) {
            return 1;
        }
    }
    return 0;
}
