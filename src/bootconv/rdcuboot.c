/*
 * Win32 converter front ends, design record 0002 section 9.8.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <windows.h>
#include <string.h>
#include "rdcubwin.h"

typedef struct {
    unsigned Convert, Restore, List, Yes, Help, W9x;
    char Controller[13], Source[MAX_PATH];
} OPTIONS;

static int outputOk = 1;

static void say(const char *s)
{
    DWORD written, size = (DWORD)strlen(s);
    if (size && (!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), s, size, &written, 0) ||
                 written != size)) outputOk = 0;
}

static int eq(const char *a, const char *b)
{
    return lstrcmpiA(a, b) == 0;
}

/* Only slash switches and literal paths are accepted. The launcher builds
 * a fresh argument vector from these fields, so quoting cannot add options. */
static int word(const char **line, char *word, size_t cap)
{
    unsigned n = 0;
    int quote = 0;
    const char *p = *line;
    while (*p == ' ' || *p == '\t') ++p;
    if (!*p) return 0;
    while (*p && (quote || (*p != ' ' && *p != '\t'))) {
        if (*p == '"') quote = !quote;
        else {
            if ((unsigned char)*p < 32 || (unsigned char)*p > 126 || n + 1 >= cap)
                return -1;
            word[n++] = *p;
        }
        ++p;
    }
    if (quote || !n) return -1;
    word[n] = 0;
    *line = p;
    return 1;
}

static int absolute(const char *path)
{
    size_t n = strlen(path);
    return n >= 3 && ((path[0] >= 'A' && path[0] <= 'Z') ||
           (path[0] >= 'a' && path[0] <= 'z')) && path[1] == ':' && path[2] == '\\';
}

static int bdf(const char *s)
{
    unsigned i, n = (unsigned)strlen(s);
    if (n != 7 && n != 12) return 0;
    for (i = 0; i < n; ++i) {
        if (i == n - 2) {
            if (s[i] != '.') return 0;
        } else if (i == n - 5 || (n == 12 && i == 4)) {
            if (s[i] != ':') return 0;
        } else if (!strchr("0123456789ABCDEFabcdef", s[i])) return 0;
    }
    return strchr("01234567", s[n - 1]) != 0 &&
           strchr("01", s[n - 4]) != 0;
}

static int parse(const char *line, OPTIONS *o)
{
    char arg[MAX_PATH + 16], *value;
    int got;
    unsigned *flag;
    memset(o, 0, sizeof(*o));
    if (word(&line, arg, sizeof(arg)) != 1) return 0;
    while ((got = word(&line, arg, sizeof(arg))) == 1) {
        flag = 0;
        if (eq(arg, "/convert")) flag = &o->Convert;
        else if (eq(arg, "/restore")) flag = &o->Restore;
        else if (eq(arg, "/list")) flag = &o->List;
        else if (eq(arg, "/yes")) flag = &o->Yes;
        else if (eq(arg, "/help")) flag = &o->Help;
        else if (eq(arg, "/w9x")) flag = &o->W9x;
        else {
            value = strchr(arg, ':');
            if (!value) return 0;
            *value++ = 0;
            if (eq(arg, "/source") && !o->Source[0] &&
                strlen(value) < sizeof(o->Source) && absolute(value))
                strcpy(o->Source, value);
            else if (eq(arg, "/controller") && !o->Controller[0] && bdf(value))
                strcpy(o->Controller, value);
            else return 0;
        }
        if (flag && (*flag)++) return 0;
    }
    return got == 0 && !(o->Convert && o->Restore) && !(o->List && o->Yes) &&
           !(o->Restore && (o->Source[0] || o->Controller[0]));
}

static int sourceRoot(char path[MAX_PATH])
{
    static const char *const tails[] = {
        "\\BOOT\\CONVERT\\RDCUBOOT.EXE", "\\BOOT\\CONVERT\\X86\\RDCUBOOT.EXE",
        "\\BOOT\\CONVERT\\X64\\RDCUBOOT.EXE", "\\BOOT\\W9X\\SETUP.EXE"
    };
    unsigned i, n, len;
    n = GetModuleFileNameA(0, path, MAX_PATH);
    if (!n || n >= MAX_PATH || !absolute(path)) return 0;
    for (i = 0; i < sizeof(tails) / sizeof(tails[0]); ++i) {
        len = (unsigned)strlen(tails[i]);
        if (n >= len + 2 && eq(path + n - len, tails[i])) {
            if (n - len == 2) path[3] = 0;
            else path[n - len] = 0;
            return 1;
        }
    }
    return 0;
}

static void sayHash(const RDCUB_HASH hash)
{
    static const char hex[] = "0123456789abcdef";
    char buf[65];
    unsigned i;
    for (i = 0; i < 32; ++i) {
        buf[2 * i] = hex[hash[i] >> 4];
        buf[2 * i + 1] = hex[hash[i] & 15];
    }
    buf[64] = 0;
    say(buf);
}

static void number(unsigned value)
{
    char digits[12], *p = digits + sizeof(digits);
    *--p = 0;
    do {
        *--p = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    say(p);
}

static void state(const RDCUB_TARGET *target, const RDCUB_STATE *value)
{
    static const char hex[] = "0123456789abcdef";
    unsigned i;
    char pair[3];
    if (!value->Present) {
        say("absent");
        return;
    }
    say("type ");
    number(value->Type);
    say(", size ");
    number(value->Size);
    if (target->Kind == RDCUB_FILE || target->Kind == RDCUB_KEEP_FILE ||
        target->Kind == RDCUB_GIVEBACK) {
        say(", SHA-256 ");
        sayHash(value->Bytes);
        return;
    }
    pair[2] = 0;
    if (value->Size) say(", bytes ");
    for (i = 0; i < value->Size; ++i) {
        pair[0] = hex[value->Bytes[i] >> 4];
        pair[1] = hex[value->Bytes[i] & 15];
        say(pair);
    }
}

static void sayPrintable(const char *s)
{
    char text[128];
    while (*s) {
        unsigned i = 0;
        while (*s && i < sizeof(text) - 1) {
            unsigned char c = (unsigned char)*s++;
            text[i++] = c >= 32 && c <= 126 ? (char)c : '?';
        }
        text[i] = 0;
        say(text);
    }
}

static void reportProof(const char *proof, const char *item, const char *detail,
                        const RDCUB_STATE *observed, int kind)
{
    RDCUB_TARGET target;
    sayPrintable(proof); say(" failed: "); sayPrintable(item); say(" ("); sayPrintable(detail);
    if (observed) {
        say("; observed ");
        if (observed->Present && kind == RDCUB_KEY)
            say("present key");
        else if (observed->Present && kind != RDCUB_FILE && observed->Size > sizeof(observed->Bytes)) {
            say("type "); number(observed->Type);
            say(", size "); number(observed->Size);
        } else {
            target.Kind = kind == RDCUB_FILE ? RDCUB_FILE : RDCUB_VALUE;
            state(&target, observed);
        }
    }
    say(").\r\n");
}

static void planText(const RDCUB_PLAN *plan, const RDCUB_RESTORE *restore)
{
    unsigned i, k, count = restore ? restore->Count : plan->Count;
    say("OS "); number(plan->Os);
    say(", width "); say(plan->Width == RDCUB_AMD64 ? "amd64" : "x86");
    say(", route "); say(RdcubFamilyFolder(plan->Family));
    say("\r\nDisk "); say(plan->DiskId);
    say("\r\nController "); say(plan->ControllerId);
    say("\r\n");
    if (!restore)
        for (i = 0; i < plan->Source.Count; ++i) {
            say(plan->Source.Input[i].Path); say("  ");
            sayHash(plan->Source.Input[i].Actual); say("\r\n");
        }
    for (k = 0; k < count; ++k) {
        const RDCUB_OP *op;
        i = restore ? count - k - 1 : k;
        op = &plan->Op[i];
        say(op->Target.Path);
        if (op->Target.Name[0]) { say("\\"); say(op->Target.Name); }
        say("  ");
        if (restore && restore->Action[i] == RDCUB_UNDO_ALREADY_OLD) say("already restored: ");
        state(&op->Target, restore ? &op->New : &op->Old);
        say(" -> ");
        state(&op->Target, restore ? &op->Old : &op->New);
        say("\r\n");
    }
    if (!restore && plan->Restart) say("Restart required after conversion.\r\n");
}

static int confirm(const OPTIONS *o)
{
    HANDLE input;
    DWORD mode, got;
    char reply[16];
    say("Windows may stop before logon if the USB boot path fails. Keep a "
        "separate way to start Windows and the restore files.\r\n"
        "Keep the whole RDCUBAK directory on separate recovery media before moving the disk.\r\n");
    if (!outputOk) return 0;
    if (o->Yes) return 1;
    input = GetStdHandle(STD_INPUT_HANDLE);
    if (!GetConsoleMode(input, &mode)) return 0;
    say(o->Restore ? "Apply this restore plan? [y/N] " :
                     "Apply this boot-from-USB plan? [y/N] ");
    return outputOk && ReadFile(input, reply, sizeof(reply), &got, 0) && got == 3 &&
           (reply[0] == 'y' || reply[0] == 'Y') &&
           reply[1] == '\r' && reply[2] == '\n';
}

typedef struct {
    RDCUB_HASH Transaction, PlanHash;
    RDCUB_PROGRESS Progress;
} JOURNAL_STAMP;

static void stampJournal(const RDCUB_JOURNAL *journal, JOURNAL_STAMP *stamp)
{
    memset(stamp, 0, sizeof(*stamp));
    if (journal) {
        memcpy(stamp->Transaction, journal->Transaction, sizeof(stamp->Transaction));
        memcpy(stamp->PlanHash, journal->PlanHash, sizeof(stamp->PlanHash));
        stamp->Progress = journal->Progress;
    }
}

static int changedInputs(const RDCUB_SOURCE *source, const RDCUB_SOURCE *saved)
{
    unsigned i, j;
    if (source->Count != saved->Count) return 1;
    for (i = 0; i < source->Count; ++i) {
        const RDCUB_INPUT *current = &source->Input[i];
        for (j = 0; j < saved->Count; ++j) {
            const RDCUB_INPUT *old = &saved->Input[j];
            if (current->Role == old->Role && current->Size == old->Size &&
                !strcmp(current->Path, old->Path) &&
                !memcmp(current->Actual, old->Actual, sizeof(RDCUB_HASH))) break;
        }
        if (j == saved->Count) return 1;
    }
    return 0;
}

static int execute(RDCUB_WINDOWS *w, const OPTIONS *o)
{
    static RDCUB_PLAN plan, fresh;
    static RDCUB_JOURNAL file, mirror, result;
    static RDCUB_SOURCE source;
    static RDCUB_OBSERVATION observation;
    static unsigned char wire[RDCUB_MAX_WIRE];
    RDCUB_TRANSACTION_IO io;
    RDCUB_DIAG diag;
    RDCUB_RESTORE reverse;
    RDCUB_HASH confirmed, transaction;
    unsigned copies;
    const RDCUB_JOURNAL *fromFile, *fromMirror, *chosen;
    DWORD nonce[2];
    int rc;
    outputOk = 1;
    w->Controller = o->Controller;
    w->Observation = &observation;
    w->VerifiedSource = &source;
    w->FreshPlan = &fresh;
    w->File = &file;
    w->Mirror = &mirror;
    w->Wire = wire;
    RdcubWindowsTransaction(w, &io);
    copies = RdcubObserve(w, o->Controller, &observation, o->Restore ? 0 : &source,
                          &file, &mirror);
    fromFile = copies & RDCUB_COPY_FILE ? &file : 0;
    fromMirror = copies & RDCUB_COPY_MIRROR ? &mirror : 0;
    if (o->Restore) {
        rc = RdcubRestorePlan(fromFile, fromMirror, w->Volume, w->Os, w->Width,
                             o->List || w->AlternateBoot, io.Read, io.Context, &reverse, &diag);
        if (rc != RDCUB_OK) goto refused;
        chosen = reverse.Copy == RDCUB_COPY_FILE ? fromFile : fromMirror;
        if (chosen->Progress.Phase != RDCUB_CLOSED && (!observation.DiskKnown ||
            memcmp(chosen->Plan.Disk, observation.Disk, sizeof(observation.Disk)))) {
            diag.Reason = RDCUB_DISK;
            diag.Item = 0;
            rc = RDCUB_REFUSED;
            if (!o->List) goto refused;
        }
        say(reverse.Copy == RDCUB_COPY_FILE ? "Using BOOT.RST.\r\n" :
                                             "Using the registry mirror.\r\n");
        planText(&chosen->Plan, &reverse);
        if (o->List) {
            if (!w->AlternateBoot && chosen->Progress.Phase != RDCUB_CLOSED) {
                rc = RDCUB_REFUSED;
                diag.Reason = RDCUB_LIVE;
                diag.Item = 0;
                goto refused;
            }
            if (rc != RDCUB_OK) goto refused;
            return RDCUB_OK;
        }
        if (!observation.Admin || !observation.SafeTarget) {
            say("Restore requires a safe system directory and administrator rights.\r\n");
            return RDCUB_REFUSED;
        }
        if (!fromMirror && chosen->Progress.Phase == RDCUB_CLOSED && observation.BootAbsent)
            return RDCUB_OK;
        if (!confirm(o)) return RDCUB_DECLINED;
        /* Re-observe the disk and live path after consent. The undo engine
         * independently rechecks each target before writing it. */
        {
            RDCUB_HASH disk;
            RDCUB_RESTORE current;
            JOURNAL_STAMP beforeFile, beforeMirror, after;
            memcpy(disk, chosen->Plan.Disk, sizeof(disk));
            stampJournal(fromFile, &beforeFile);
            stampJournal(fromMirror, &beforeMirror);
            if (RdcubObserve(w, o->Controller, &observation, 0, &file, &mirror) != copies ||
                !observation.Admin || !observation.SafeTarget ||
                (chosen->Progress.Phase != RDCUB_CLOSED &&
                 (!observation.DiskKnown || memcmp(disk, observation.Disk, sizeof(disk)))))
                return RDCUB_REFUSED;
            stampJournal(fromFile, &after);
            if (memcmp(&beforeFile, &after, sizeof(after))) return RDCUB_REFUSED;
            stampJournal(fromMirror, &after);
            if (memcmp(&beforeMirror, &after, sizeof(after)) ||
                RdcubRestorePlan(fromFile, fromMirror, w->Volume, w->Os, w->Width,
                                 w->AlternateBoot, io.Read, io.Context,
                                 &current, &diag) != RDCUB_OK ||
                current.Copy != reverse.Copy || current.Count != reverse.Count ||
                memcmp(current.Action, reverse.Action, reverse.Count * sizeof(current.Action[0])))
                return RDCUB_REFUSED;
        }
        w->RestorePlan = &chosen->Plan;
        return RdcubUndo(&io, fromFile, fromMirror, w->Volume, w->Os, w->Width,
                         w->AlternateBoot, wire, sizeof(wire), &result);
    }
    if (fromFile && fromMirror &&
        (memcmp(fromFile->Transaction, fromMirror->Transaction, sizeof(RDCUB_HASH)) ||
         memcmp(fromFile->PlanHash, fromMirror->PlanHash, sizeof(RDCUB_HASH)) ||
         memcmp(&fromFile->Progress, &fromMirror->Progress, sizeof(RDCUB_PROGRESS)))) {
        say("The recovery copies differ. Use /restore.\r\n");
        return RDCUB_REFUSED;
    }
    if (w->Committed && (!observation.SourceCount ||
        changedInputs(observation.Sources, &fromFile->Plan.Source))) {
        diag.Reason = RDCUB_CHANGED;
        diag.Item = 0;
        rc = RDCUB_REFUSED;
        goto refused;
    }
    rc = RdcubPlan(&observation, fromFile ? fromFile : fromMirror, &plan, &diag);
    if (rc != RDCUB_OK) goto refused;
    planText(&plan, 0);
    if (o->List || !plan.Count) return RDCUB_OK;
    if (!RdcubPlanHash(&plan, wire, sizeof(wire), confirmed)) return RDCUB_REFUSED;
    if (!w->AlternateBoot)
        say("Cannot verify an alternate boot path for recovery.\r\n");
    if (!confirm(o)) return RDCUB_DECLINED;
    memcpy(wire, confirmed, sizeof(confirmed));
    nonce[0] = GetTickCount();
    nonce[1] = GetCurrentProcessId();
    memcpy(wire + sizeof(confirmed), nonce, sizeof(nonce));
    RdcubSha256(wire, sizeof(confirmed) + sizeof(nonce), transaction);
    w->TransactionSource = &plan.Source;
    rc = RdcubApply(&io, &plan, confirmed, transaction, wire, sizeof(wire), &result);
    if (rc == RDCUB_REFUSED) say("Boot plan changed or could not be reserved. Use /list.\r\n");
    return rc;

refused:
#ifdef RDCUB_FRONT_W9X
    if (!o->Restore && w->W9xMissing) {
        static const struct { unsigned Bit; const char *Text; } missing[] = {
            { RDCUB9X_PACKAGE,
              "The package has no verified Windows Own RDCUMSBV.VXD build." },
            { RDCUB9X_OWN,
              "The installed RDCUMSBV.VXD is unreadable, missing or differs from the package." },
            { RDCUB9X_STATIC,
              "SYSTEM.INI or the RDCUMSBV static registry load is unreadable, foreign or duplicated." },
            { RDCUB9X_NUSB,
              "Setup could not establish a coherent NUSB state." },
            { RDCUB9X_CONTROLLER,
              "Setup could not verify the selected PCI USB controller and its installed RDC binding." },
            { RDCUB9X_COMPANIONS,
              "Setup needs an explicit, complete RDC-owned companion group." },
            { RDCUB9X_GIVEBACK,
              "Setup could not verify the current RDC binding and recovery INF for every selected function." },
            { RDCUB9X_IOS,
              "Setup could not verify the installed RDC USB storage drivers and their device bindings." },
            { RDCUB9X_BRIDGE,
              "The installed USB storage drivers do not support starting Windows from USB." },
            { RDCUB9X_HANDOFF,
              "The installed USB storage drivers do not support handing the USB boot disk back to the firmware." },
            { RDCUB9X_INI_SIZE,
              "SYSTEM.INI exceeds the 4096-byte restore record limit." },
            { RDCUB9X_NUSB_INF,
              "Setup could not finish reading the installed INFs for the NUSB check." },
            { RDCUB9X_BINDING,
              "Setup could not read a device binding needed for USB boot." },
            { RDCUB9X_FD_RECEIPT,
              "Setup could not verify the package record for the installed USB storage drivers." },
            { RDCUB9X_WINDOWS_HANDOFF,
              "Setup could not verify that Windows can take over the selected USB controller and return it to the firmware." },
            { RDCUB9X_STORAGE_MULTIPLE,
              "Setup found more than one RDC USB storage unit and could not identify the boot disk." },
            { RDCUB9X_STORAGE_ROUTE,
              "Setup could not verify that the USB boot disk is connected to the selected controller and has no extra storage drivers." },
        };
        unsigned i, missingBits = w->W9xMissing;
        if (missingBits & (RDCUB9X_NUSB_INF | RDCUB9X_BINDING)) missingBits &= ~RDCUB9X_NUSB;
        for (i = 0; i < sizeof(missing) / sizeof(missing[0]); ++i)
            if (missingBits & missing[i].Bit) {
                say(missing[i].Text);
                say("\r\n");
            }
    }
#endif
    say("Boot operation refused. Reason "); number(diag.Reason);
    say(", item "); number(diag.Item); say(".\r\n");
    if (!copies && observation.BootAbsent && !observation.BackupAvailable &&
        (diag.Reason == RDCUB_TRANSACTION || diag.Reason == RDCUB_COPIES))
        say("If RDCUBAK contains only empty folders, move it aside before retrying. Keep any recovery files.\r\n");
    else if (!o->Restore && fromFile && w->Archive && diag.Reason == RDCUB_TRANSACTION)
        say("Keep the closed recovery directory for its original Windows volume. Move it aside before retrying.\r\n");
    else if (diag.Reason == RDCUB_TRANSACTION || diag.Reason == RDCUB_COPIES)
        say("Check the recovery record with /restore /list, then use /restore from an alternate boot path.\r\n");
    else if (!o->Restore && w->Committed)
        say("Use /list to inspect the conversion and /restore to undo the saved plan.\r\n");
    else if (diag.Reason == RDCUB_DISK)
        say("The Windows volume could not be matched to a single identified disk.\r\n");
    else if (diag.Reason == RDCUB_CONTROLLER) {
        static const struct { unsigned Reason; const char *Text; } older[] = {
            { RDCUB_OLD_SKIPPED,
              "The WDMHOST controller inventory was not requested because the Windows disk was not identified as USB.\r\n" },
            { RDCUB_OLD_UNAVAILABLE,
              "The WDMHOST controller inventory could not be opened.\r\n" },
            { RDCUB_OLD_UNSUPPORTED,
              "The installed WDMHOST does not provide the controller inventory.\r\n" },
            { RDCUB_OLD_INVENTORY,
              "WDMHOST did not return a complete supported controller inventory.\r\n" },
            { RDCUB_OLD_SELECTION,
              "The WDMHOST inventory did not identify a single matching PCI USB controller.\r\n" },
            { RDCUB_OLD_TREE,
              "WDMHOST did not return a complete controller tree.\r\n" },
            { RDCUB_OLD_HOSTING,
              "The selected PCI USB controller could not be verified as running an RDC driver.\r\n" },
            { RDCUB_OLD_DISK_PORT,
              "The Windows disk did not provide a usable USB SCSI address.\r\n" },
            { RDCUB_OLD_ANCESTRY,
              "The Windows disk could not be linked to a dedicated RDC storage port on the selected controller.\r\n" },
        };
        const char *message = "The USB controller could not be identified.\r\n";
        unsigned i;
        if (w->Family >= RDCUB_NT31 && w->Family <= RDCUB_NT4) {
            for (i = 0; i < sizeof(older) / sizeof(older[0]); ++i) {
                if (older[i].Reason == w->OlderController) {
                    message = older[i].Text;
                    break;
                }
            }
        }
        say(message);
    }
    else if (diag.Reason == RDCUB_OWNERSHIP && w->Family >= RDCUB_NT31 &&
             w->Family <= RDCUB_NT4 && observation.OwnershipKnown && observation.UpgradeGuard)
        say("The Windows disk was linked to a dedicated RDC storage port, but the USB-system upgrade guard prevents conversion.\r\n");
    else if (diag.Reason == RDCUB_SPACE)
        say("Check available space for the recovery directory. Keep existing recovery files.\r\n");
    else if (diag.Reason == RDCUB_LIVE)
        say("Start Windows from the saved non-USB path before using /restore.\r\n");
    else if (!observation.NativeFailure &&
             (diag.Reason == RDCUB_DEPENDENCY ||
             (diag.Reason == RDCUB_SOURCE_BAD && observation.SourceCount &&
              (w->Family == RDCUB_NTX86 || w->Family == RDCUB_NTX64))))
        say("Cannot verify the installed boot dependencies and USBSTOR retention.\r\n");
    if (!o->Restore) {
        unsigned i;
        if (observation.NativeFailure) {
            say(observation.NativeFailure); say("\r\n");
            if (observation.NativeFile) { say(observation.NativeFile); say("\r\n"); }
        }
        for (i = 0; i < observation.SourceCount; ++i) {
            unsigned k;
            for (k = 0; k < observation.Sources[i].Count; ++k) {
                say(observation.Sources[i].Input[k].Path); say("  ");
                sayHash(observation.Sources[i].Input[k].Actual); say("\r\n");
            }
        }
    }
    return rc;
}
#ifdef RDCUB_FRONT_NT
static int launch(RDCUB_WINDOWS *w, const OPTIONS *o)
{
    RDCUB_SOURCE inventory;
    char command[MAX_PATH + 100];
    unsigned i;
    if (!RdcubWindowsSources(w, 0, &inventory)) {
        say("Cannot verify the worker against the BOOT source inventory.\r\n"
            "If this system was already converted, use /restore to undo the saved plan.\r\n");
        return RDCUB_REFUSED;
    }
    strcpy(command, "RDCUBOOT.EXE");
    if (o->Convert) strcat(command, " /convert");
    if (o->List) strcat(command, " /list");
    if (o->Yes) strcat(command, " /yes");
    if (o->Controller[0]) {
        strcat(command, " /controller:");
        strcat(command, o->Controller);
    }
    strcat(command, " /source:\"");
    strcat(command, w->Source);
    strcat(command, "\"");
    for (i = 0; i < inventory.Count; ++i)
        if (inventory.Input[i].Role == RDCUB_WORKER)
            return RdcubLaunchWorker(w, &inventory.Input[i], command);
    return RDCUB_REFUSED;
}
#endif

static int run(void)
{
    OPTIONS o;
    RDCUB_WINDOWS w;
    HANDLE lock;
    int rc;
    if (!parse(GetCommandLineA(), &o)) {
        say("Invalid boot conversion switches. Use /help.\r\n");
        return RDCUB_SYNTAX;
    }
    if (o.Help || (!o.Convert && !o.Restore && !o.List)) {
        say("USB boot conversion\r\n"
            "  /convert [/yes] [/controller:<BDF>] [/source:<absolute path>]\r\n"
            "  /restore [/yes]\r\n"
            "  /list [/convert or /restore]\r\n");
#ifdef RDCUB_FRONT_W9X
        say("  Include /w9x with an operation.\r\n");
#endif
        return RDCUB_OK;
    }
#ifdef RDCUB_FRONT_W9X
    if (!o.W9x) {
        say("Include /w9x with this operation.\r\n");
        return RDCUB_SYNTAX;
    }
#else
    if (o.W9x) {
        say("/w9x is accepted by BOOT\\W9X\\SETUP.EXE.\r\n");
        return RDCUB_SYNTAX;
    }
#endif
    if (!o.Restore && !o.Source[0] && !sourceRoot(o.Source)) {
        say("Cannot resolve the BOOT package. Supply /source.\r\n");
        return RDCUB_REFUSED;
    }
    if (!RdcubWindowsInit(&w, o.W9x, o.Source)) {
        say("Cannot identify a supported Windows family and native width.\r\n");
        return RDCUB_REFUSED;
    }
    w.Report = reportProof;
#ifdef RDCUB_FRONT_NT
    if (!o.Restore) return launch(&w, &o);
    if (w.Width != RDCUB_X86) {
        say("Run BOOT\\CONVERT\\X64\\RDCUBOOT.EXE /restore on this system.\r\n");
        return RDCUB_REFUSED;
    }
#endif
    say("Recovery directory: ");
    say(w.Windows);
    say("\\RDCUBAK\r\n");
    lock = RdcubRunLock(&w);
    if (!lock) {
        say("Cannot take Setup's shared run lock. No changes.\r\n");
        return RDCUB_REFUSED;
    }
    rc = execute(&w, &o);
    CloseHandle(lock);
    if (w.Archived[0]) {
        say("Previous recovery directory: ");
        say(w.Archived);
        say("\r\n");
    }
    if (rc == RDCUB_RESTART) say("Conversion applied. Restart required.\r\n");
    else if (rc == RDCUB_ROLLED_BACK) say("Changes were rolled back. No restart required.\r\n");
    else if (rc == RDCUB_RECOVERY) say("Recovery incomplete. Keep the recovery directory.\r\n");
    else if (rc == RDCUB_OK && o.Restore && !o.List) say("Restore complete.\r\n");
    else say("No changes.\r\n");
    return rc;
}

int main(void)
{
    ExitProcess((UINT)run());
    return 0;
}
