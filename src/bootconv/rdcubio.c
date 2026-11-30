/*
 * Converter input validation and durable transaction I/O.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "rdcubio.h"
/* The boot piece's image-reader type is distinct from the plan reader. */
#define RDCUB_READ RDCUB_IMAGE_READ
#include "../ntboot/rdcubtp.h"
#undef RDCUB_READ
#include <string.h>

#define ROLE_BIT(role) (1u << (role))
#define BOTH (RDCUB_FILE_DURABLE | RDCUB_MIRROR_DURABLE)
#define APPLY_PROOF (BOTH | RDCUB_PRECONDITIONS | RDCUB_BACKUP_DURABLE)
#define UNDO_PROOF (BOTH | RDCUB_ITEM_VERIFIED | RDCUB_BACKUP_DURABLE)

static int nextLine(RDCUB_VIEW *text, char *line, size_t cap)
{
    size_t used = 0;
    if (!text->Size) return 0;
    while (text->Size && *text->Data != '\r' && *text->Data != '\n') {
        if ((*text->Data < 32 && *text->Data != '\t') ||
            *text->Data > 126 || used + 1 >= cap)
            return -1;
        line[used++] = (char)*text->Data++;
        --text->Size;
    }
    if (text->Size && *text->Data == '\r') {
        ++text->Data;
        --text->Size;
        if (!text->Size || *text->Data != '\n') return -1;
    }
    if (text->Size) {
        ++text->Data;
        --text->Size;
    }
    line[used] = 0;
    return 1;
}

static int hexDigit(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int decodeHash(const char *s, RDCUB_HASH h)
{
    unsigned i;
    if (strlen(s) != 64) return 0;
    for (i = 0; i < 32; ++i) {
        int hi = hexDigit(s[i * 2]), lo = hexDigit(s[i * 2 + 1]);
        if (hi < 0 || lo < 0) return 0;
        h[i] = (unsigned char)(hi * 16 + lo);
    }
    return 1;
}

static unsigned fold(unsigned c)
{
    return c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c;
}

static int caseEqual(const char *a, const char *b)
{
    while (*a && fold((unsigned char)*a) == fold((unsigned char)*b)) {
        ++a;
        ++b;
    }
    return fold((unsigned char)*a) == fold((unsigned char)*b);
}

static int casePrefix(const char *prefix, const char *text)
{
    while (*prefix && fold((unsigned char)*prefix) == fold((unsigned char)*text)) {
        ++prefix;
        ++text;
    }
    return !*prefix;
}

/* Older NT returns DOS object-manager links as a list. Only the first
 * string is the live mapping. Read it without crossing the returned size. */
static int ntLinkNumber(const char **p, unsigned *number)
{
    const char *s = *p;
    unsigned n = 0;
    if (*s < '0' || *s > '9' || (*s == '0' && s[1] >= '0' && s[1] <= '9'))
        return 0;
    do {
        unsigned digit = (unsigned)(*s++ - '0');
        if (n > (0xffffffffu - digit) / 10u) return 0;
        n = n * 10u + digit;
    } while (*s >= '0' && *s <= '9');
    *p = s;
    *number = n;
    return 1;
}

int RdcubNtDiskLink(const char *text, size_t size, unsigned *disk,
                    unsigned *partition)
{
    static const char diskPrefix[] = "\\Device\\Harddisk";
    static const char partPrefix[] = "\\Partition";
    const char *p;
    unsigned d, part;
    if (!memchr(text, 0, size) || !casePrefix(diskPrefix, text)) return 0;
    p = text + sizeof(diskPrefix) - 1;
    if (!ntLinkNumber(&p, &d) || !casePrefix(partPrefix, p)) return 0;
    p += sizeof(partPrefix) - 1;
    if (!ntLinkNumber(&p, &part) || *p) return 0;
    *disk = d;
    *partition = part;
    return 1;
}

#ifdef RDCUB_WINDOWS_IO
/* The WDK amd64 CRT's strspn pulls in the stack-cookie failure imports. */
static const char *decimalEnd(const char *text)
{
    while (*text >= '0' && *text <= '9') ++text;
    return text;
}
#endif

static int safePath(const char *path)
{
    const char *start = path;
    unsigned c;
    if (strlen(path) >= RDCUB_PATH) return 0;
    do {
        c = (unsigned char)*path;
        if (!c || c == '/') {
            if (path == start || path[-1] == '.' || path[-1] == ' ')
                return 0;
            start = path + 1;
        } else if (c < 32 || c > 126 || strchr("\\:\"?*<>|~", c)) return 0;
        ++path;
    } while (c);
    return 1;
}

static unsigned section(const char *line)
{
    static const char *const names[] = {0, "[NT31]", "[NT35]", "[NT4]",
                                       "[X86]", "[X64]", "[W9X]"};
    unsigned i;
#ifdef RDCU_SCOPE_98UP
    for (i = RDCUB_NTX86; i <= RDCUB_W9X; ++i)
#else
    for (i = RDCUB_NT31; i <= RDCUB_W9X; ++i)
#endif
        if (!strcmp(line, names[i])) return i;
    return 0;
}

static unsigned findRole(unsigned family, const char *name)
{
    char path[RDCUB_PATH];
    unsigned role;
    for (role = 1; role <= RDCUB_R_KEYS; ++role)
        if (RdcubSourcePath(family, role, path) && !strcmp(name, path)) return role;
    return 0;
}

static unsigned requiredRoles(unsigned family, unsigned controller)
{
    unsigned role, need = 0;
    char path[RDCUB_PATH];
    for (role = 1; role <= RDCUB_R_XHC; ++role)
        if (RdcubSourcePath(family, role, path)) need |= ROLE_BIT(role);
    if (family <= RDCUB_NT4) {
        need |= ROLE_BIT(RDCUB_R_MSC) | ROLE_BIT(RDCUB_R_KEYS);
        if (controller && controller != RDCUB_XHCI) need |= ROLE_BIT(RDCUB_R_EHC);
    }
    return need;
}

static int manifest(RDCUB_VIEW view, RDCUB_SOURCE *source, unsigned controller)
{
    char line[RDCUB_PATH + 96];
    char *name, *hash, *path;
    unsigned family = 0, sections = 0, roles = 0, role, seen = 0;
    RDCUB_HASH value;
    int got;
    if (nextLine(&view, line, sizeof(line)) != 1 ||
        strcmp(line, "RDCU-SOURCES 1")) return 0;
    while ((got = nextLine(&view, line, sizeof(line))) > 0) {
        if (*line == '[') {
            family = section(line);
            if (!family || (sections & ROLE_BIT(family))) return 0;
            sections |= ROLE_BIT(family);
            roles = 0;
            continue;
        }
        if (!family) return 0;
        name = strchr(line, ' ');
        if (!name) return 0;
        *name++ = 0;
        hash = strchr(name, ' ');
        if (!hash) return 0;
        *hash++ = 0;
        path = strchr(hash, ' ');
        if (!strcmp(line, "resource")) {
            if (path) return 0;
            path = name;
            role = findRole(family, path);
            if (role < RDCUB_R_XHC) return 0;
        } else if (!strcmp(line, "file")) {
            const char *leaf;
            if (!path) return 0;
            *path++ = 0;
            role = findRole(family, path);
            if (!role || role == RDCUB_MANIFEST || role >= RDCUB_R_XHC) return 0;
            leaf = strrchr(path, '/') + 1;
            if (role == RDCUB_WORKER) leaf = "WORKER";
            if (role == RDCUB_FRONT && family != RDCUB_W9X) leaf = "LAUNCHER";
            if (strcmp(name, leaf)) return 0;
        } else return 0;
        if ((roles & ROLE_BIT(role)) || !decodeHash(hash, value)) return 0;
        roles |= ROLE_BIT(role);
        if (family == source->Family) {
            if (source->Count == RDCUB_MAX_INPUTS) return 0;
            source->Input[source->Count].Role = role;
            strcpy(source->Input[source->Count].Path, path);
            memcpy(source->Input[source->Count++].Expected, value, sizeof(value));
            seen |= ROLE_BIT(role);
        }
    }
    roles = requiredRoles(source->Family, controller) & ~ROLE_BIT(RDCUB_MANIFEST);
    return got == 0 && (seen & roles) == roles;
}

static int sums(RDCUB_VIEW view, RDCUB_SOURCE *source)
{
    char line[RDCUB_PATH + 67];
    RDCUB_HASH value;
    unsigned i, need = 0, seen = 0;
    int got;
    for (i = 0; i < source->Count; ++i)
        if (source->Input[i].Role < RDCUB_R_XHC) need |= ROLE_BIT(i);
    while ((got = nextLine(&view, line, sizeof(line))) > 0) {
        const char *path = line + 66;
        if (strlen(line) < 67 || line[64] != ' ' || line[65] != ' ' ||
            !safePath(path)) return 0;
        line[64] = 0;
        if (!decodeHash(line, value)) return 0;
        for (i = 0; i < source->Count; ++i) {
            RDCUB_INPUT *input = &source->Input[i];
            if (!(need & ROLE_BIT(i)) || !caseEqual(input->Path, path)) continue;
            if (seen & ROLE_BIT(i)) return 0;
            seen |= ROLE_BIT(i);
            if (input->Role == RDCUB_MANIFEST)
                memcpy(input->Expected, value, sizeof(value));
            else if (memcmp(input->Expected, value, sizeof(value))) return 0;
        }
    }
    return got == 0 && seen == need;
}

int RdcubReadSources(const RDCUB_PACKAGE_IO *io, unsigned family, unsigned controller,
                     RDCUB_SOURCE *source)
{
    RDCUB_VIEW views[RDCUB_MAX_INPUTS], sum, provider;
    RDCUB_INPUT *v;
    unsigned i;
    int ok = 0;
    memset(source, 0, sizeof(*source));
    memset(views, 0, sizeof(views));
    memset(&sum, 0, sizeof(sum));
    memset(&provider, 0, sizeof(provider));
    if (!family || family > RDCUB_W9X) return 0;
    source->Version = RDCUB_VERSION;
    source->Family = family;
    source->Count = 1;
    v = &source->Input[0];
    v->Role = RDCUB_MANIFEST;
    if (!RdcubSourcePath(family, v->Role, v->Path) ||
        !io->Open(io->Context, v->Path, &views[0]) ||
        !views[0].Size || views[0].Size > RDCUB_MAX_IMAGE ||
        !manifest(views[0], source, controller) ||
        !io->Open(io->Context, "SHA256.TXT", &sum) ||
        !sum.Size || sum.Size > RDCUB_MAX_IMAGE || !sums(sum, source)) goto done;
    for (i = 1; i < source->Count; ++i) {
        v = &source->Input[i];
        if (v->Role >= RDCUB_R_XHC) continue;
        if (!io->Open(io->Context, v->Path, &views[i])) goto done;
        if (v->Role == RDCUB_PROVIDER) provider = views[i];
    }
    for (i = 0; i < source->Count; ++i) {
        int machine;
        v = &source->Input[i];
        if (v->Role >= RDCUB_R_XHC &&
            (!io->Resource || !provider.Data || provider.Size > RDCUB_MAX_IMAGE ||
             !io->Resource(io->Context, provider, v->Path, &views[i]))) goto done;
        if (!views[i].Data || !views[i].Size || views[i].Size > RDCUB_MAX_IMAGE) goto done;
        v->Size = (RDCUB_U32)views[i].Size;
        RdcubSha256(views[i].Data, views[i].Size, v->Actual);
        if (memcmp(v->Actual, v->Expected, sizeof(v->Actual))) goto done;
        machine = io->Machine(io->Context, v->Role, views[i]);
        if (machine < 0) goto done;
        v->Machine = (unsigned)machine;
        switch (v->Role) {
        case RDCUB_XHC:
        case RDCUB_WORKER:
            if (v->Machine != (unsigned)(family == RDCUB_NTX64 ? RDCUB_AMD64 : RDCUB_X86))
                goto done;
            break;
        case RDCUB_PROVIDER:
        case RDCUB_HOST:
        case RDCUB_HELPER:
        case RDCUB_VXD:
        case RDCUB_FRONT:
            if (v->Machine != RDCUB_X86) goto done;
            break;
        default:
            if (v->Machine != (unsigned)(v->Role >= RDCUB_R_XHC && v->Role < RDCUB_R_KEYS ?
                               RDCUB_X86 : 0)) goto done;
        }
    }
    if (family != RDCUB_W9X &&
        (!io->Catalog || !io->Catalog(io->Context, source, views))) goto done;
    source->Proof = RDCUB_VERIFIED | (family != RDCUB_W9X ? RDCUB_CATALOG : 0);
    ok = 1;
done:
    if (sum.Data) io->Release(io->Context, sum);
    for (i = source->Count; i > 0; --i)
        if (views[i - 1].Data && source->Input[i - 1].Role >= RDCUB_R_XHC)
            io->Release(io->Context, views[i - 1]);
    for (i = 0; i < source->Count; ++i)
        if (views[i].Data && source->Input[i].Role < RDCUB_R_XHC)
            io->Release(io->Context, views[i]);
    if (!ok) memset(source, 0, sizeof(*source));
    return ok;
}

static int exact(const RDCUB_TRANSACTION_IO *io, const RDCUB_OP *op,
                 const RDCUB_STATE *want)
{
    RDCUB_STATE actual;
    unsigned n;
    if (io->Read(io->Context, &op->Target, &actual) != 1 ||
        actual.Present != want->Present || actual.Type != want->Type ||
        actual.Size != want->Size) return 0;
    if (!want->Present) return 1;
    switch (op->Target.Kind) {
    case RDCUB_FILE:
    case RDCUB_KEEP_FILE:
    case RDCUB_GIVEBACK:
        n = sizeof(RDCUB_HASH);
        break;
    default: n = want->Size; break;
    }
    return n <= sizeof(actual.Bytes) && !memcmp(actual.Bytes, want->Bytes, n);
}

static int persist(const RDCUB_TRANSACTION_IO *io, RDCUB_JOURNAL *j,
                   unsigned char *wire, size_t cap)
{
    size_t n = RdcubJournalPack(j, wire, cap);
    return n && io->Save(io->Context, RDCUB_COPY_FILE, wire, n) &&
           io->Save(io->Context, RDCUB_COPY_MIRROR, wire, n);
}

static int step(const RDCUB_TRANSACTION_IO *io, RDCUB_JOURNAL *j, unsigned event,
                unsigned index, unsigned proof, unsigned char *wire, size_t cap)
{
    RDCUB_PROGRESS next;
    if (!RdcubJournalStep(j->Plan.Count, &j->Progress, event, index, proof, &next))
        return 0;
    if (event == RDCUB_APPLY_WRITE || event == RDCUB_UNDO_WRITE) return 1;
    j->Progress = next;
    return persist(io, j, wire, cap);
}

int RdcubApply(const RDCUB_TRANSACTION_IO *io, const RDCUB_PLAN *plan,
               const RDCUB_HASH confirmed, const RDCUB_HASH transaction,
               unsigned char *wire, size_t cap, RDCUB_JOURNAL *j)
{
    RDCUB_HASH fresh;
    unsigned i;
    if (!plan->Count) return RDCUB_OK;
    if (!io->Fresh(io->Context, fresh) || memcmp(confirmed, fresh, sizeof(fresh)) ||
        !RdcubJournalBegin(plan, transaction, wire, cap, j) ||
        memcmp(j->PlanHash, confirmed, sizeof(fresh))) return RDCUB_REFUSED;
    for (i = 0; i < plan->Source.Count; ++i)
        if (!io->CheckSource(io->Context, &plan->Source.Input[i])) return RDCUB_REFUSED;
    for (i = 0; i < plan->Count; ++i)
        if (!exact(io, &plan->Op[i], &plan->Op[i].Old)) return RDCUB_REFUSED;
    {
        int reserved = io->Reserve(io->Context);
        if (reserved != RDCUB_OK)
            return reserved == RDCUB_REFUSED ? RDCUB_REFUSED : RDCUB_RECOVERY;
    }
    if (!persist(io, j, wire, cap)) goto rollback;
    /* Save every give-back file before changing any binding. */
    for (i = 0; i < plan->Count; ++i) {
        const RDCUB_OP *op = &plan->Op[i];
        if (op->Backup && (!exact(io, op, &op->Old) ||
            !io->SaveBackup(io->Context, op) || !io->CheckBackup(io->Context, op)))
            goto rollback;
    }
    for (i = 0; i < plan->Count; ++i) {
        const RDCUB_OP *op = &plan->Op[i];
        unsigned k;
        for (k = 0; op->SourceRole && k < plan->Source.Count; ++k)
            if (op->SourceRole == plan->Source.Input[k].Role) break;
        if (!exact(io, op, &op->Old) ||
            !step(io, j, RDCUB_APPLY_INTENT, i, APPLY_PROOF, wire, cap) ||
            (op->SourceRole && (k == plan->Source.Count ||
             !io->CheckSource(io->Context, &plan->Source.Input[k]))) ||
            !exact(io, op, &op->Old) ||
            !step(io, j, RDCUB_APPLY_WRITE, i, APPLY_PROOF, wire, cap) ||
            !io->Write(io->Context, op, 0) || !exact(io, op, &op->New) ||
            !step(io, j, RDCUB_APPLY_PROGRESS, i, APPLY_PROOF | RDCUB_ITEM_VERIFIED,
                  wire, cap)) goto rollback;
    }
    if (step(io, j, RDCUB_COMMIT, RDCUB_MAX_OPS, BOTH, wire, cap))
        return RDCUB_RESTART;

rollback:
    /* Reservation belongs to this run. Undo first makes the last attempted
     * checkpoint durable on both copies, including any pending write intent.
     * The same locked observation still proves the alternate boot path. */
    return RdcubUndo(io, j, 0, plan->Volume, plan->Os, plan->Width, 1,
                     wire, cap, j) == RDCUB_OK ? RDCUB_ROLLED_BACK : RDCUB_RECOVERY;
}

int RdcubUndo(const RDCUB_TRANSACTION_IO *io, const RDCUB_JOURNAL *file,
              const RDCUB_JOURNAL *mirror, const RDCUB_HASH volume, unsigned os,
              unsigned width, int alternateBoot, unsigned char *wire,
              size_t cap, RDCUB_JOURNAL *j)
{
    RDCUB_RESTORE restore;
    RDCUB_DIAG diag;
    unsigned i;
    int result = RdcubRestorePlan(file, mirror, volume, os, width, alternateBoot,
                                 io->Read, io->Context, &restore, &diag);
    if (result != RDCUB_OK) return result;
    *j = restore.Copy == RDCUB_COPY_FILE ? *file : *mirror;
    if (j->Progress.Phase != RDCUB_CLOSED) {
        if (!persist(io, j, wire, cap)) return RDCUB_RECOVERY;
        if (j->Progress.Phase != RDCUB_UNDO &&
            !step(io, j, RDCUB_BEGIN_UNDO, RDCUB_MAX_OPS, BOTH, wire, cap))
            return RDCUB_RECOVERY;
        while (j->Progress.Remaining) {
            const RDCUB_OP *op;
            i = j->Progress.Remaining - 1;
            op = &j->Plan.Op[i];
            if (!j->Progress.Intent &&
                !step(io, j, RDCUB_UNDO_INTENT, i, BOTH, wire, cap))
                return RDCUB_RECOVERY;
            if (!exact(io, op, &op->Old)) {
                if (!exact(io, op, &op->New) ||
                    (op->Backup && !io->CheckBackup(io->Context, op)) ||
                    !step(io, j, RDCUB_UNDO_WRITE, i, UNDO_PROOF, wire, cap) ||
                    !io->Write(io->Context, op, 1) || !exact(io, op, &op->Old))
                    return RDCUB_RECOVERY;
            }
            if (!step(io, j, RDCUB_UNDO_PROGRESS, i, UNDO_PROOF, wire, cap))
                return RDCUB_RECOVERY;
        }
        for (i = 0; i < j->Plan.Count; ++i)
            if (!exact(io, &j->Plan.Op[i], &j->Plan.Op[i].Old)) return RDCUB_RECOVERY;
        if (!step(io, j, RDCUB_CLOSE, RDCUB_MAX_OPS, UNDO_PROOF, wire, cap))
            return RDCUB_RECOVERY;
    }
    else if (!file) {
        size_t n = RdcubJournalPack(j, wire, cap);
        if (!n || !io->Save(io->Context, RDCUB_COPY_FILE, wire, n)) return RDCUB_RECOVERY;
    }
    return io->RemoveMirror(io->Context, j) ? RDCUB_OK : RDCUB_RECOVERY;
}

unsigned RdcubCheckedWidth(unsigned reported, int requireNative, int nativeKnown,
                           int wowKnown, int emulated)
{
    if ((requireNative && !nativeKnown) ||
        (reported == RDCUB_AMD64 && (!nativeKnown || !wowKnown)) ||
        (emulated && reported != RDCUB_AMD64)) return 0;
    return reported;
}

/* Convert the generated record 0068 key inventory into the planner's
 * exact UTF-16LE value representation. Destination policy stays in RdcubPlan. */
int RdcubHostedRows(RDCUB_VIEW view, RDCUB_ROW *rows, unsigned cap, unsigned *count)
{
    static const char base[] = "Services\\";
    static const char drivers[] = "WDMHOST\\Drivers\\";
    char key[RDCUB_PATH] = "Services\\";
    unsigned seen = 0, n = 0;
    unsigned long pos = 0;
    RDCUB_KEYLINE line;
    int status;
    *count = 0;
    if (view.Size > RDCUB_MAX_IMAGE) return 0;
    while ((status = RdcubKeysNext((const char *)view.Data,
                                   (unsigned long)view.Size, &pos, &line)) > 0) {
        RDCUB_ROW *row;
        RDCUB_STATE *state;
        unsigned i;
        if (line.Kind == RDCUB_KEY_KEY) {
            if (!line.TextLength || line.TextLength >= sizeof(key) - sizeof(base) + 1 ||
                memchr(line.Text, 0, line.TextLength)) return 0;
            memcpy(key + sizeof(base) - 1, line.Text, line.TextLength);
            key[sizeof(base) - 1 + line.TextLength] = 0;
            if (!strcmp(key, "Services\\WDMHOST") ||
                (line.TextLength > sizeof(drivers) - 1 &&
                 !memcmp(line.Text, drivers, sizeof(drivers) - 1))) continue;
            return 0;
        }
        if (line.NameLength >= RDCUB_NAME ||
            (line.NameLength && memchr(line.Name, 0, line.NameLength))) return 0;
        if (!strcmp(key, "Services\\WDMHOST")) {
            unsigned bit = 0;
            if (line.Kind == RDCUB_KEY_DWORD && line.Dword == 4000 &&
                line.NameLength == 11 && !memcmp(line.Name, "BootQuietMs", 11)) bit = 1;
            if (line.Kind == RDCUB_KEY_DWORD && line.Dword == 10000 &&
                line.NameLength == 10 && !memcmp(line.Name, "BootWaitMs", 10)) bit = 2;
            if (!bit || (seen & bit)) return 0;
            seen |= bit;
            continue;
        }
        if (n == cap || !key[sizeof(base) - 1]) return 0;
        row = &rows[n++];
        memset(row, 0, sizeof(*row));
        row->Target.Kind = RDCUB_VALUE;
        strcpy(row->Target.Path, key);
        if (line.NameLength) memcpy(row->Target.Name, line.Name, line.NameLength);
        state = &row->New;
        state->Present = RDCUB_PRESENT;
        if (line.Kind == RDCUB_KEY_DWORD) {
            state->Type = RDCUB_DWORD;
            state->Size = 4;
            for (i = 0; i < 4; ++i) state->Bytes[i] = (unsigned char)(line.Dword >> (8 * i));
        } else if (line.Kind == RDCUB_KEY_BINARY) {
            long size = RdcubKeyBytes(&line, state->Bytes, sizeof(state->Bytes));
            if (size < 1) return 0;
            state->Type = RDCUB_BINARY;
            state->Size = size;
        } else {
            unsigned multi = line.Kind == RDCUB_KEY_MULTI;
            unsigned terms = multi ? 2 : 1;
            if (line.TextLength > sizeof(state->Bytes) / 2 - terms) return 0;
            state->Type = multi ? RDCUB_MULTI : line.Kind == RDCUB_KEY_EXPAND ?
                RDCUB_EXPAND : RDCUB_SZ;
            for (i = 0; i < line.TextLength; ++i) {
                unsigned char c = (unsigned char)line.Text[i];
                if (c < 32 || c > 126 || (multi && c == '|' &&
                    (!i || i + 1 == line.TextLength || line.Text[i - 1] == '|'))) return 0;
                state->Bytes[2 * i] = multi && c == '|' ? 0 : c;
            }
            state->Size = 2 * (line.TextLength + terms);
        }
    }
    if (status || seen != 3 || !n) return 0;
    *count = n;
    return 1;
}

#ifdef RDCUB_WINDOWS_IO
#include <windows.h>
#include <winioctl.h>
#include <setupapi.h>
#include "rdcubwin.h"
#ifdef RDCUB_FRONT_W9X
#include "../installer/rdcu_inst_bdkw.h"
#include "../installer/rdcu_inst_core.h"
#include "../installer/rdcu_inst_nusb.h"
#endif
#ifdef RDCUB_BUILD_PIN
#include "rdcubpin.h"
#endif

typedef BOOL (WINAPI *VERSION_EX)(LPOSVERSIONINFOA);
typedef BOOL (WINAPI *IS_WOW64)(HANDLE, PBOOL);
typedef VOID (WINAPI *NATIVE_INFO)(LPSYSTEM_INFO);

/* The VC6 headers still name the last two words as reserved. */
typedef struct {
    OSVERSIONINFOA Version;
    WORD ServicePackMajor, ServicePackMinor, SuiteMask;
    BYTE ProductType, Reserved;
} RDCUB_VERSION_EX;

static unsigned windowsVersion(HMODULE k, int *requireNative)
{
#ifdef RDCUB_FRONT_W9X
    VERSION_EX extended = (VERSION_EX)GetProcAddress(k, "GetVersionExA");
    OSVERSIONINFOA os;
    (void)requireNative;
    memset(&os, 0, sizeof(os));
    os.dwOSVersionInfoSize = sizeof(os);
    if (!extended || !extended(&os) ||
        os.dwPlatformId != VER_PLATFORM_WIN32_WINDOWS || os.dwMajorVersion != 4) return 0;
    /* ME can report minor 10 for compatibility. Build 3000 distinguishes
     * it from 98 SE even when the high word encodes 4.10. */
    if (os.dwMinorVersion == 90 ||
        (os.dwMinorVersion == 10 && LOWORD(os.dwBuildNumber) == 3000)) return RDCUB_OS_ME;
    return os.dwMinorVersion == 10 && LOWORD(os.dwBuildNumber) == 2222 ? RDCUB_OS_98SE : 0;
#else
    RDCUB_VERSION_EX extendedOs;
    DWORD version = GetVersion();
    unsigned major = LOBYTE(LOWORD(version)), minor = HIBYTE(LOWORD(version));
    VERSION_EX extended;
    if (version & 0x80000000UL) return 0;
    if (major == 3) {
        if (minor == 10) return RDCUB_OS_NT31;
        if (minor == 50) return RDCUB_OS_NT35;
        if (minor == 51) return RDCUB_OS_NT351;
    }
    if (major == 4 && !minor) return RDCUB_OS_NT4;
    if (major == 5) {
        if (!minor) return RDCUB_OS_W2K;
        if (minor == 1) return RDCUB_OS_XP;
        if (minor == 2) {
            extended = (VERSION_EX)GetProcAddress(k, "GetVersionExA");
            memset(&extendedOs, 0, sizeof(extendedOs));
            extendedOs.Version.dwOSVersionInfoSize = sizeof(extendedOs);
            if (!extended || !extended(&extendedOs.Version) ||
                extendedOs.ProductType < 1 || extendedOs.ProductType > 3) return 0;
            *requireNative = 1;
            return extendedOs.ProductType == 1 ? RDCUB_OS_XP : RDCUB_OS_2003;
        }
    }
    return 0;
#endif
}

static unsigned windowsWidth(HMODULE k, unsigned os, int requireNative)
{
    SYSTEM_INFO info;
    IS_WOW64 wow = 0;
    NATIVE_INFO native = 0;
    BOOL emulated = FALSE;
    unsigned reported = 0;
    GetSystemInfo(&info);
    if (os == RDCUB_OS_XP || os == RDCUB_OS_2003) {
        native = (NATIVE_INFO)GetProcAddress(k, "GetNativeSystemInfo");
        if (native) native(&info);
        else if (requireNative) return 0;
        wow = (IS_WOW64)GetProcAddress(k, "IsWow64Process");
        if (wow && !wow(GetCurrentProcess(), &emulated)) return 0;
    }
    if (info.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL) reported = RDCUB_X86;
    else if (info.wProcessorArchitecture == 9) reported = RDCUB_AMD64;
    return RdcubCheckedWidth(reported, requireNative, native != 0, wow != 0, emulated);
}

int RdcubWindowsInit(RDCUB_WINDOWS *w, int w9x, const char *source)
{
    HMODULE k = GetModuleHandleA("KERNEL32.DLL");
    DWORD serial;
    char root[4];
    unsigned n;
    int requireNative = 0;
    memset(w, 0, sizeof(*w));
    if (!k || !(w->Os = windowsVersion(k, &requireNative))) return 0;
    w->Width = windowsWidth(k, w->Os, requireNative);
    w->Family = RdcubFamily(w->Os, w->Width);
    if (!w->Family || ((w->Family == RDCUB_W9X) != w9x)) return 0;
    n = GetWindowsDirectoryA(w->Windows, sizeof(w->Windows));
    if (n < 3 || n >= sizeof(w->Windows) || w->Windows[1] != ':' ||
        w->Windows[2] != '\\') return 0;
#ifndef RDCUB_FRONT_NT
#if defined(_WIN64)
    if (w->Width != RDCUB_AMD64) return 0;
#else
    if (w->Width != RDCUB_X86) return 0;
#endif
#endif
    n = GetSystemDirectoryA(w->System, sizeof(w->System));
    if (n < 3 || n >= sizeof(w->System)) return 0;
    memcpy(root, w->Windows, 3);
    root[3] = 0;
    if (!GetVolumeInformationA(root, 0, 0, &serial, 0, 0, 0, 0)) return 0;
    RdcubSha256((const unsigned char *)&serial, sizeof(serial), w->Volume);
    strcpy(w->Source, source);
    return 1;
}

static int absent(DWORD status)
{
    return status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND;
}

static int directoryChain(char path[MAX_PATH], int file);
static int installedPath(const RDCUB_WINDOWS *, const char *, char path[MAX_PATH]);

static int readInstalledFile(const RDCUB_WINDOWS *w, const RDCUB_TARGET *target,
                             RDCUB_STATE *s)
{
    char path[MAX_PATH];
    HANDLE h;
    BY_HANDLE_FILE_INFORMATION info;
    DWORD got, flags, size;
    unsigned char *data;
    int ok = 0;
    if (!installedPath(w, target->Path, path)) return 0;
    flags = GetFileAttributesA(path);
    if (flags == (DWORD)-1) return absent(GetLastError());
    if (!directoryChain(path, 1)) return 0;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (!GetFileInformationByHandle(h, &info) || info.nNumberOfLinks != 1 ||
        info.dwFileAttributes != flags || info.nFileSizeHigh ||
        info.nFileSizeLow > RDCUB_MAX_IMAGE) goto done;
    size = info.nFileSizeLow;
    s->Present = RDCUB_PRESENT;
    s->Size = size;
    if (target->Kind == RDCUB_INI) {
        s->Type = flags;
        if (size > RDCUB_DATA) ok = 1;
        else ok = ReadFile(h, s->Bytes, size, &got, 0) && got == size;
    } else {
        data = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, size ? size : 1);
        if (!data) goto done;
        if (ReadFile(h, data, size, &got, 0) && got == size) {
            s->Type = flags;
            RdcubSha256(data, size, s->Bytes);
            ok = 1;
        }
        HeapFree(GetProcessHeap(), 0, data);
    }
done:
    CloseHandle(h);
    return ok;
}

typedef LONG (WINAPI *QUERY_W)(HKEY, LPCWSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
typedef LONG (WINAPI *SET_W)(HKEY, LPCWSTR, DWORD, DWORD, const BYTE *, DWORD);

static void wideName(const char *ascii, WCHAR name[RDCUB_NAME])
{
    while (*ascii) *name++ = (WCHAR)(unsigned char)*ascii++;
    *name = 0;
}

static int readRegistry(const RDCUB_WINDOWS *w, const char *path, const char *value,
                        RDCUB_STATE *s)
{
    LONG status;
    HKEY key;
    DWORD type = 0, size = sizeof(s->Bytes);
    QUERY_W query;
    WCHAR name[RDCUB_NAME];
    memset(s, 0, sizeof(*s));
    status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &key);
    if (status != ERROR_SUCCESS) return absent((DWORD)status);
    if (!value) status = ERROR_SUCCESS;
    else if (w->Family == RDCUB_W9X)
        status = RegQueryValueExA(key, value, 0, &type, s->Bytes, &size);
    else {
        query = (QUERY_W)GetProcAddress(GetModuleHandleA("ADVAPI32.DLL"),
                                       "RegQueryValueExW");
        status = ERROR_CALL_NOT_IMPLEMENTED;
        if (query) {
            wideName(value, name);
            status = query(key, name, 0, &type, s->Bytes, &size);
        }
    }
    RegCloseKey(key);
    if (status == ERROR_SUCCESS || status == ERROR_MORE_DATA) {
        s->Present = RDCUB_PRESENT;
        if (value) {
            s->Type = type;
            s->Size = size;
        }
        return 1;
    }
    return absent((DWORD)status);
}

int RdcubReadTarget(const void *context, const RDCUB_TARGET *target, RDCUB_STATE *s)
{
    if (target->Kind == RDCUB_KEY || target->Kind == RDCUB_VALUE)
        return readRegistry(context, target->Path,
                            target->Kind == RDCUB_VALUE ? target->Name : 0, s);
    memset(s, 0, sizeof(*s));
    return readInstalledFile(context, target, s);
}
#endif

/* Resource offsets are relative to the resource directory, while the
 * resource data entry contains a section-relative image address. */
static unsigned get16(const unsigned char *p)
{
    return p[0] | ((unsigned)p[1] << 8);
}

static unsigned get32(const unsigned char *p)
{
    return get16(p) | (get16(p + 2) << 16);
}

static const unsigned char *at(RDCUB_VIEW view, unsigned off, unsigned len)
{
    if (!view.Data || off > view.Size || len > view.Size - off) return 0;
    return view.Data + off;
}

static const unsigned char *imageHeader(RDCUB_VIEW image)
{
    const unsigned char *mz = at(image, 0, 64);
    if (!mz || get16(mz) != 0x5a4d) return 0;
    return at(image, get32(mz + 60), 24);
}

static const unsigned char *peOptional(RDCUB_VIEW image, const unsigned char *header)
{
    if (!header || get32(header) != 0x4550 || get16(header + 20) < 70) return 0;
    return at(image, (unsigned)(header - image.Data) + 24, get16(header + 20));
}

int RdcubSourceMachine(void *context, unsigned role, RDCUB_VIEW image)
{
    const unsigned char *h, *opt;
    unsigned machine, magic, subsystem;
    (void)context;
    switch (role) {
    case RDCUB_MANIFEST: case RDCUB_TAG: case RDCUB_OEM: case RDCUB_CAT:
    case RDCUB_INF: case RDCUB_R_KEYS: return 0;
    }
    h = imageHeader(image);
    if (!h) return -1;
    if (role == RDCUB_VXD)
        return get16(h) == 0x454c && get16(h + 8) >= 2 && get16(h + 10) == 4 ?
               RDCUB_X86 : -1;
    opt = peOptional(image, h);
    if (!opt) return -1;
    magic = get16(opt);
    subsystem = get16(opt + 68);
    if (role == RDCUB_FRONT || role == RDCUB_WORKER) {
        if (subsystem != 3) return -1;
    } else if (subsystem != 1) return -1;
    machine = get16(h + 4);
    if (machine == 0x14c && magic == 0x10b) return RDCUB_X86;
    return machine == 0x8664 && magic == 0x20b ? RDCUB_AMD64 : -1;
}

static const unsigned char *rva(RDCUB_VIEW image, const unsigned char *pe,
                                unsigned address, unsigned size)
{
    unsigned off = (unsigned)(pe - image.Data) + 24 + get16(pe + 20);
    unsigned sections = get16(pe + 6), i;
    const unsigned char *s = at(image, off, sections * 40);
    if (!s) return 0;
    for (i = 0; i < sections; ++i, s += 40) {
        unsigned base = get32(s + 12), rawSize = get32(s + 16), raw = get32(s + 20);
        if (address >= base && address - base <= rawSize &&
            size <= rawSize - (address - base) &&
            raw <= image.Size && address - base <= image.Size - raw)
            return at(image, raw + (address - base), size);
    }
    return 0;
}

static const unsigned char *entries(RDCUB_VIEW tree, unsigned off, unsigned *count)
{
    const unsigned char *h = at(tree, off, 16);
    if (!h) return 0;
    *count = get16(h + 12) + get16(h + 14);
    return at(tree, off + 16, *count * 8);
}

int RdcubSourceResource(void *context, RDCUB_VIEW image, const char *name,
                        RDCUB_VIEW *view)
{
    const unsigned char *pe, *opt, *table, *record, *wide, *lang;
    unsigned base, length, off, i, j, count, langs, size, matches = 0;
    RDCUB_VIEW tree;
    (void)context;
    pe = imageHeader(image);
    if (!pe || get32(pe) != 0x4550 || get16(pe + 20) < 120) return 0;
    opt = at(image, (unsigned)(pe - image.Data) + 24, 120);
    if (!opt || get16(opt) != 0x10b || get32(opt + 92) < 3) return 0;
    base = get32(opt + 112);
    tree.Size = get32(opt + 116);
    tree.Data = rva(image, pe, base, (unsigned)tree.Size);
    if (!tree.Data || !base) return 0;
    table = entries(tree, 0, &count);
    if (!table) return 0;
    off = 0;
    for (i = 0; i < count; ++i) {
        if (get32(table + i * 8) != 10) continue;
        if (off) return 0;
        off = get32(table + i * 8 + 4);
        if (!(off & 0x80000000u)) return 0;
    }
    if (!off) return 0;
    table = entries(tree, off & 0x7fffffffu, &count);
    if (!table || count > RDCUB_MAX_INPUTS) return 0;
    for (i = 0; i < count; ++i) {
        off = get32(table + i * 8);
        if (!(off & 0x80000000u)) return 0;
        off &= 0x7fffffffu;
        wide = at(tree, off, 2);
        if (!wide) return 0;
        length = get16(wide);
        wide = at(tree, off + 2, length * 2);
        if (!wide || !length || length > 8) return 0;
        for (j = 0; j < length && name[j]; ++j)
            if (get16(wide + 2 * j) != (unsigned char)name[j]) break;
        if (j != length || name[j]) continue;
        if (matches++) return 0;
        off = get32(table + i * 8 + 4);
        if (!(off & 0x80000000u)) return 0;
        lang = entries(tree, off & 0x7fffffffu, &langs);
        if (!lang || langs != 1 || (get32(lang) & 0x80000000u)) return 0;
        record = at(tree, get32(lang + 4), 16);
        if (!record || get32(record) < base) return 0;
        size = get32(record + 4);
        view->Data = at(tree, get32(record) - base, size);
        view->Size = size;
        if (!view->Data || !size) {
            view->Data = 0;
            return 0;
        }
    }
    return matches == 1;
}

static int der(RDCUB_VIEW *in, unsigned tag, RDCUB_VIEW *out)
{
    unsigned n, len = 0;
    const unsigned char *p = in->Data;
    if (in->Size < 2 || p[0] != tag) return 0;
    n = p[1];
    p += 2;
    in->Size -= 2;
    if (n & 128) {
        n &= 127;
        if (!n || n > 4 || n > in->Size || !*p) return 0;
        in->Size -= n;
        while (n--) len = (len << 8) | *p++;
        if (len < 128) return 0;
    } else len = n;
    if (len > in->Size) return 0;
    out->Data = p;
    out->Size = len;
    in->Data = p + len;
    in->Size -= len;
    return 1;
}

static int oid(RDCUB_VIEW *in, const unsigned char *bytes, size_t size)
{
    RDCUB_VIEW field;
    return der(in, 6, &field) && field.Size == size && !memcmp(field.Data, bytes, size);
}

static char *trim(char *text)
{
    char *end;
    while (*text == ' ' || *text == '\t') ++text;
    end = text + strlen(text);
    while (end > text && (end[-1] == ' ' || end[-1] == '\t')) --end;
    *end = 0;
    return text;
}

static int catalogReference(RDCUB_VIEW view, unsigned family, unsigned role,
                             char observed[1024])
{
    char line[1024], *text, *value, *comma, *suffix;
    unsigned inSection = 0, sections = 0, links = 0;
    int got, inf = role == RDCUB_INF;
    int hosted = family >= RDCUB_NT31 && family <= RDCUB_NT4;
    const char *sectionName = "[Files.scsi.rdcuxhci]";
    if (observed) strcpy(observed, "catalog reference absent");
    if (role != RDCUB_OEM && !inf) return 0;
    if (inf) sectionName = "[Version]";
    else if (hosted) sectionName = "[Files.scsi.rdcuwdm]";
    while ((got = nextLine(&view, line, sizeof(line))) > 0) {
        text = strchr(line, ';');
        if (text) *text = 0;
        text = trim(line);
        if (*text == '[') {
            inSection = caseEqual(text, sectionName);
            if (inSection && ++sections > 1) {
                if (observed) strcpy(observed, "duplicate catalog section");
                return 0;
            }
            continue;
        }
        value = strchr(text, '=');
        if (!value) continue;
        *value++ = 0;
        text = trim(text);
        suffix = inf ? strchr(text, '.') : 0;
        if (suffix) {
            *suffix = 0;
            if (caseEqual(text, "CatalogFile")) {
                if (observed) strcpy(observed, "decorated CatalogFile reference");
                return 0;
            }
            continue;
        }
        if (!caseEqual(text, inf ? "CatalogFile" : "catalog")) continue;
        if (hosted || !inSection || ++links > 1) {
            if (observed) strcpy(observed, hosted ? "catalog reference is not allowed for hosted NT" :
                                 !inSection ? "catalog reference outside the required section" :
                                 "duplicate catalog reference");
            return 0;
        }
        if (observed) strcpy(observed, trim(value));
        if (!inf) {
            comma = strchr(value, ',');
            if (!comma) return 0;
            *comma++ = 0;
            if (!caseEqual(trim(value), "d1")) return 0;
            value = comma;
        }
        if (!caseEqual(trim(value), "rdcuxhci.cat")) return 0;
    }
    if (observed && got < 0) strcpy(observed, "invalid INF/OEM line");
    return got == 0 && sections == 1 && links == (hosted ? 0u : 1u);
}

int RdcubCatalogReference(RDCUB_VIEW view, unsigned family, unsigned role)
{
    return catalogReference(view, family, role, 0);
}

static int catalogRecords(RDCUB_VIEW cat, RDCUB_VIEW *members)
{
    static const unsigned char signedData[] = {0x2a,0x86,0x48,0x86,0xf7,0x0d,1,7,2};
    static const unsigned char catalog[] = {0x2b,6,1,4,1,0x82,0x37,10,1};
    RDCUB_VIEW top, wrapped, message, inner, ctl, skip, signers;
    if (!der(&cat, 0x30, &top) || cat.Size ||
        !oid(&top, signedData, sizeof(signedData)) ||
        !der(&top, 0xa0, &wrapped) || top.Size ||
        !der(&wrapped, 0x30, &message) || wrapped.Size ||
        !der(&message, 2, &skip) || !der(&message, 0x31, &skip) ||
        !der(&message, 0x30, &inner) || !oid(&inner, catalog, sizeof(catalog)) ||
        !der(&inner, 0xa0, &wrapped) || inner.Size ||
        !der(&wrapped, 0x30, &ctl) || wrapped.Size ||
        !der(&ctl, 0x30, &skip) || !der(&ctl, 4, &skip) || skip.Size != 16 ||
        !der(&ctl, 0x17, &skip) || !der(&ctl, 0x30, &skip) ||
        !der(&ctl, 0x30, members)) return 0;
    /* MakeCat emits the catalog-level OSAttr in an optional extension. */
    if (ctl.Size && (!der(&ctl, 0xa0, &skip) || ctl.Size)) return 0;
    if (message.Size && *message.Data == 0xa0 && !der(&message, 0xa0, &skip)) return 0;
    if (message.Size && *message.Data == 0xa1 && !der(&message, 0xa1, &skip)) return 0;
    return der(&message, 0x31, &signers) && !message.Size;
}

/* The standard tag is the hex encoding of the CTL member's
 * SHA-1 indirect-data digest. Both must identify the same SIP content. */
static int indirectMatches(RDCUB_VIEW attribute, RDCUB_VIEW tag)
{
    static const unsigned char sha1[] = {0x2b,0x0e,3,2,0x1a};
    RDCUB_VIEW set, body, subject, digestInfo, algorithm, param, digest;
    unsigned i;
    if (!der(&attribute, 0x31, &set) || attribute.Size ||
        !der(&set, 0x30, &body) || set.Size || !der(&body, 0x30, &subject) ||
        !der(&body, 0x30, &digestInfo) || body.Size ||
        !der(&digestInfo, 0x30, &algorithm) || !oid(&algorithm, sha1, sizeof(sha1)) ||
        (algorithm.Size && (!der(&algorithm, 5, &param) || param.Size || algorithm.Size)) ||
        !der(&digestInfo, 4, &digest) || digestInfo.Size || digest.Size != 20 ||
        tag.Size != 82 || get16(tag.Data + 80)) return 0;
    for (i = 0; i < digest.Size; ++i) {
        unsigned hi = get16(tag.Data + 4 * i), lo = get16(tag.Data + 4 * i + 2);
        if (hi > 127 || lo > 127 || hexDigit(hi) != (digest.Data[i] >> 4) ||
            hexDigit(lo) != (digest.Data[i] & 15)) return 0;
    }
    return 1;
}

/* Ready catalogs use whole-file bindings. Older signed X64 catalogs can
 * supply the same coverage through their File attribute and SIP tag. */
int RdcubCatalogMembers(RDCUB_VIEW cat, const RDCUB_SOURCE *source,
                        RDCUB_SIP_CHECK sip, void *context)
{
    static const unsigned char indirect[] = {0x2b,6,1,4,1,0x82,0x37,2,1,4};
    static const unsigned char memberInfo[] = {0x2b,6,1,4,1,0x82,0x37,12,2,1};
    static const unsigned char attribute[] = {0,'R',0,'d',0,'c',0,'S',0,'h',0,'a',
                                               0,'2',0,'5',0,'6'};
    static const unsigned char fileAttribute[] = {0,'F',0,'i',0,'l',0,'e'};
    RDCUB_VIEW list, item, attributes, attr, set, seq, name, flags, value, tag;
    const unsigned char *attributeName = sip ? fileAttribute : attribute;
    size_t attributeSize = sip ? sizeof(fileAttribute) : sizeof(attribute);
    unsigned i, j, seen = 0, needed = 0, found, digests;
    char binding[96], *colon;
    RDCUB_HASH hash;
    if (source->Count > RDCUB_MAX_INPUTS) return 0;
    for (i = 0; i < source->Count; ++i) {
        unsigned role = source->Input[i].Role;
        if (role == RDCUB_PROVIDER || role == RDCUB_HOST || role == RDCUB_TAG ||
            role == RDCUB_OEM || role == RDCUB_XHC || role == RDCUB_HELPER ||
            role == RDCUB_INF) needed |= ROLE_BIT(i);
    }
    if (!needed || !catalogRecords(cat, &list)) return 0;
    while (list.Size) {
        if (!der(&list, 0x30, &item) || !der(&item, 4, &tag) ||
            !der(&item, 0x31, &attributes) || item.Size) return 0;
        found = digests = 0;
        while (attributes.Size) {
            RDCUB_VIEW candidate;
            if (!der(&attributes, 0x30, &attr)) return 0;
            candidate = attr;
            if (sip && oid(&candidate, indirect, sizeof(indirect))) {
                if (digests++ || !indirectMatches(candidate, tag)) return 0;
                continue;
            }
            if (!oid(&attr, memberInfo, sizeof(memberInfo))) continue;
            if (!der(&attr, 0x31, &set) || attr.Size ||
                !der(&set, 0x30, &seq) || set.Size || !der(&seq, 0x1e, &name) ||
                !der(&seq, 2, &flags) || !der(&seq, 4, &value) || seq.Size) return 0;
            if (name.Size != attributeSize || memcmp(name.Data, attributeName, name.Size))
                continue;
            if (found++ || flags.Size != 4 || memcmp(flags.Data, "\x10\x01\x00\x01", 4) ||
                value.Size < 2 || value.Size % 2 || value.Size / 2 > sizeof(binding))
                return 0;
            for (j = 0; j < value.Size / 2; ++j) {
                unsigned c = get16(value.Data + 2 * j);
                if (c > 126 || (!c && j + 1 != value.Size / 2)) return 0;
                binding[j] = (char)c;
            }
            if (binding[j - 1]) return 0;
            if (!sip) {
                colon = strchr(binding, ':');
                if (!colon) return 0;
                *colon++ = 0;
                if (!decodeHash(colon, hash)) return 0;
            }
            for (i = 0; i < source->Count; ++i) {
                const char *leaf = strrchr(source->Input[i].Path, '/');
                if ((needed & ROLE_BIT(i)) && leaf && caseEqual(binding, leaf + 1)) break;
            }
            if (i == source->Count) {
                if (!sip) return 0;
                continue;
            }
            if (seen & ROLE_BIT(i)) return 0;
            if (sip ? !sip(context, &source->Input[i], tag) :
                      memcmp(hash, source->Input[i].Actual, sizeof(hash)) != 0) return 0;
            seen |= ROLE_BIT(i);
        }
        if (sip ? digests != 1 : found != 1) return 0;
    }
    return seen == needed;
}

int RdcubCatalogDigests(RDCUB_VIEW cat, const RDCUB_SOURCE *source)
{
    return RdcubCatalogMembers(cat, source, 0, 0);
}

#ifdef RDCUB_WINDOWS_IO
static int directoryChain(char path[MAX_PATH], int file)
{
    WIN32_FIND_DATAA record;
    char *p, *component = path + 3;
    if (strlen(path) < 3 || path[1] != ':' || path[2] != '\\') return 0;
    for (p = component; ; ++p) {
        char c = *p;
        HANDLE h;
        if (c == '\\' || !c) {
            if (p == component) return !c && !file && p == path + 3;
            if (p[-1] == '.' || p[-1] == ' ') return 0;
            *p = 0;
            h = FindFirstFileA(path, &record);
            if (h == INVALID_HANDLE_VALUE) {
                *p = c;
                return 0;
            }
            FindClose(h);
            if (!caseEqual(record.cFileName, component) ||
                (record.dwFileAttributes & 0x400u) ||
                (!!(record.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) !=
                 (!!c || !file))) {
                *p = c;
                return 0;
            }
            *p = c;
            if (!c) return 1;
            component = p + 1;
        } else if ((unsigned char)c < 32 || (unsigned char)c > 126 ||
                   strchr(":/\"?*<>|~", c)) return 0;
    }
}

static HANDLE openBlob(char path[MAX_PATH], BY_HANDLE_FILE_INFORMATION *info,
                       unsigned limit)
{
    HANDLE h;
    if (!directoryChain(path, 1)) return INVALID_HANDLE_VALUE;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, 0);
    if (h != INVALID_HANDLE_VALUE &&
        (!GetFileInformationByHandle(h, info) || info->nNumberOfLinks != 1 ||
         (info->dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | 0x400u)) ||
         info->nFileSizeHigh || info->nFileSizeLow > limit)) {
        CloseHandle(h);
        h = INVALID_HANDLE_VALUE;
    }
    return h;
}

static int readBlob(const char *root, const char *relative, unsigned limit,
                    RDCUB_VIEW *view)
{
    char path[MAX_PATH], *p;
    HANDLE h;
    BY_HANDLE_FILE_INFORMATION info;
    unsigned char *data;
    DWORD got;
    int ok;
    if (!*root || strlen(root) + strlen(relative) + 1 >= sizeof(path)) return 0;
    strcpy(path, root);
    if (path[strlen(path) - 1] != '\\') strcat(path, "\\");
    p = path + strlen(path);
    strcat(path, relative);
    for (; *p; ++p) if (*p == '/') *p = '\\';
    h = openBlob(path, &info, limit);
    if (h == INVALID_HANDLE_VALUE) return 0;
    data = (unsigned char *)HeapAlloc(GetProcessHeap(), 0,
                                      info.nFileSizeLow + 1);
    ok = data && ReadFile(h, data, info.nFileSizeLow, &got, 0) &&
         got == info.nFileSizeLow;
    CloseHandle(h);
    if (!ok) {
        if (data) HeapFree(GetProcessHeap(), 0, data);
        return 0;
    }
    data[got] = 0;
    view->Data = data;
    view->Size = got;
    return 1;
}

static int openSource(void *context, const char *relative, RDCUB_VIEW *view)
{
    const RDCUB_WINDOWS *w = (const RDCUB_WINDOWS *)context;
    return readBlob(w->Source, relative, RDCUB_MAX_IMAGE, view);
}

static void releaseBlob(void *context, RDCUB_VIEW view)
{
    (void)context;
    HeapFree(GetProcessHeap(), 0, (void *)view.Data);
}

static int openResource(void *context, RDCUB_VIEW provider, const char *name,
                        RDCUB_VIEW *view)
{
    RDCUB_VIEW resource;
    unsigned char *data;
    if (!RdcubSourceResource(context, provider, name, &resource)) return 0;
    data = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, resource.Size);
    if (!data) return 0;
    memcpy(data, resource.Data, resource.Size);
    view->Data = data;
    view->Size = resource.Size;
    return 1;
}

typedef BOOL (WINAPI *SIP_HASH)(HANDLE, LPDWORD, BYTE *, DWORD);

typedef struct {
    const RDCUB_WINDOWS *Windows;
    SIP_HASH Hash;
} SIP_CONTEXT;

static int sipMember(void *context, const RDCUB_INPUT *input, RDCUB_VIEW tag)
{
    const SIP_CONTEXT *sip = (const SIP_CONTEXT *)context;
    const RDCUB_WINDOWS *w = sip->Windows;
    char path[MAX_PATH], *p;
    BY_HANDLE_FILE_INFORMATION info;
    RDCUB_HASH hash;
    unsigned char digest[20], *data;
    DWORD size = sizeof(digest), got;
    HANDLE h;
    unsigned i;
    int ok = 0;
    if (tag.Size != 2 * sizeof(digest) * 2 + 2 || get16(tag.Data + tag.Size - 2) ||
        strlen(w->Source) + strlen(input->Path) + 1 >= sizeof(path)) return 0;
    strcpy(path, w->Source);
    if (path[strlen(path) - 1] != '\\') strcat(path, "\\");
    p = path + strlen(path);
    strcat(p, input->Path);
    for (; *p; ++p) if (*p == '/') *p = '\\';
    h = openBlob(path, &info, RDCUB_MAX_IMAGE);
    if (h == INVALID_HANDLE_VALUE) return 0;
    data = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, input->Size);
    if (data && info.nFileSizeLow == input->Size &&
        sip->Hash(h, &size, digest, 0) && size == sizeof(digest) &&
        SetFilePointer(h, 0, 0, FILE_BEGIN) == 0 &&
        ReadFile(h, data, input->Size, &got, 0) && got == input->Size) {
        RdcubSha256(data, got, hash);
        if (!memcmp(hash, input->Actual, sizeof(hash))) {
            for (i = 0; i < sizeof(digest); ++i)
                if (hexDigit(get16(tag.Data + 4 * i)) != (digest[i] >> 4) ||
                    hexDigit(get16(tag.Data + 4 * i + 2)) != (digest[i] & 15)) break;
            ok = i == sizeof(digest);
        }
    }
    if (data) HeapFree(GetProcessHeap(), 0, data);
    CloseHandle(h);
    return ok;
}

static int signedCatalog(const RDCUB_WINDOWS *w, const RDCUB_SOURCE *source, RDCUB_VIEW view)
{
    SIP_CONTEXT context;
    char path[MAX_PATH];
    HMODULE library;
    int ok;
    if (w->Family != RDCUB_NTX64 ||
        strlen(w->System) + sizeof("\\WINTRUST.DLL") > sizeof(path)) return 0;
    strcpy(path, w->System);
    strcat(path, "\\WINTRUST.DLL");
    library = LoadLibraryA(path);
    if (!library) return 0;
    context.Windows = w;
    context.Hash = (SIP_HASH)GetProcAddress(library, "CryptCATAdminCalcHashFromFileHandle");
    ok = context.Hash && RdcubCatalogMembers(view, source, sipMember, &context);
    FreeLibrary(library);
    return ok;
}

/* BOOT whole-file bindings establish membership independently of trust. */
static int proofFailed(const RDCUB_WINDOWS *w, const char *proof, const char *item,
                       const char *detail, const RDCUB_STATE *state, int kind)
{
    if (w->Report) w->Report(proof, item, detail, state, kind);
    return 0;
}

static int catalogSource(void *context, const RDCUB_SOURCE *source,
                         const RDCUB_VIEW *views)
{
    unsigned i, roles = 0;
    const RDCUB_WINDOWS *w = (const RDCUB_WINDOWS *)context;
    for (i = 0; i < source->Count; ++i) {
        unsigned role = source->Input[i].Role;
        if (role == RDCUB_CAT) {
            if (!RdcubCatalogDigests(views[i], source) &&
                !signedCatalog(w, source, views[i]))
                return proofFailed(w, "INF/OEM catalog binding", source->Input[i].Path,
                                   "catalog member digests do not match the package", 0, 0);
        } else if (role == RDCUB_OEM || role == RDCUB_INF) {
            char observed[1024];
            if (!catalogReference(views[i], source->Family, role, observed))
                return proofFailed(w, "INF/OEM catalog binding", source->Input[i].Path,
                                   *observed ? observed : "catalog reference empty", 0, 0);
        } else continue;
        roles |= ROLE_BIT(role);
    }
    return roles == (ROLE_BIT(RDCUB_CAT) | ROLE_BIT(RDCUB_OEM) |
        (source->Family <= RDCUB_NT4 ? 0 : ROLE_BIT(RDCUB_INF)));
}

int RdcubWindowsSources(const RDCUB_WINDOWS *w, unsigned controller, RDCUB_SOURCE *source)
{
    RDCUB_PACKAGE_IO io;
    if (!source) return 0;
    if (!w->Source[0]) {
        memset(source, 0, sizeof(*source));
        return 0;
    }
    io.Context = (void *)w;
    io.Open = openSource;
    io.Resource = openResource;
    io.Release = releaseBlob;
    io.Machine = RdcubSourceMachine;
    io.Catalog = catalogSource;
    if (RdcubReadSources(&io, w->Family, controller, source)) return 1;
    return proofFailed(w, "BOOT source inventory", "SOURCES.TXT / SHA256.TXT",
                       "required source missing, unreadable or different", 0, 0);
}

/* Keep reads and replacement at the same canonical, volume-relative path. */
static int installedPath(const RDCUB_WINDOWS *w, const char *relative,
                         char path[MAX_PATH])
{
    char *leaf;
    if (strlen(w->Windows) + strlen(relative) + 1 >= MAX_PATH) return 0;
    strcpy(path, w->Windows);
    strcat(path, "\\");
    strcat(path, relative);
    leaf = strrchr(path, '\\');
    *leaf = 0;
    if (!directoryChain(path, 0)) return 0;
    *leaf = '\\';
    return 1;
}

/* A staging file must belong to this call. Never truncate the previous
 * checkpoint, or reuse a staging file left by an interrupted run. */
static int storeFile(const RDCUB_WINDOWS *w, const char *relative,
                     const unsigned char *data, DWORD size, DWORD attrs,
                     int replace)
{
    char path[MAX_PATH], temporary[MAX_PATH], *leaf;
    HANDLE h;
    BY_HANDLE_FILE_INFORMATION info;
    DWORD flags, got, unique;
    unsigned i;
    static DWORD sequence;
    int ok;
    if (!installedPath(w, relative, path)) return 0;
    flags = GetFileAttributesA(path);
    if (flags == (DWORD)-1) {
        if (!absent(GetLastError())) return 0;
    } else {
        if (!replace) return 0;
        h = openBlob(path, &info, RDCUB_MAX_IMAGE);
        if (h == INVALID_HANDLE_VALUE) return 0;
        CloseHandle(h);
    }
    strcpy(temporary, path);
    leaf = strrchr(temporary, '\\') + 1;
    if ((size_t)(leaf - temporary) + sizeof("R0000000.NEW") > MAX_PATH) return 0;
    /* A crash may leave the staging file. Use a new name on a retry so
     * the abandoned file cannot prevent checkpointing during restore. */
    unique = GetTickCount() ^ GetCurrentProcessId() ^ ++sequence;
    leaf[0] = 'R';
    for (i = 1; i <= 7; ++i) {
        leaf[i] = "0123456789ABCDEF"[unique & 15];
        unique >>= 4;
    }
    strcpy(leaf + 8, ".NEW");
    h = CreateFileA(temporary, GENERIC_WRITE, 0, 0, CREATE_NEW,
                    FILE_ATTRIBUTE_NORMAL, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(h, data, size, &got, 0) && got == size &&
         FlushFileBuffers(h);
    if (!CloseHandle(h)) ok = 0;
    if (ok && SetFileAttributesA(temporary, attrs) &&
        MoveFileExA(temporary, path, MOVEFILE_WRITE_THROUGH |
                    (replace ? MOVEFILE_REPLACE_EXISTING : 0))) {
        /* A filesystem can set Archive while moving the staged file. */
        return GetFileAttributesA(path) == attrs ||
               (SetFileAttributesA(path, attrs) && GetFileAttributesA(path) == attrs);
    }
    SetFileAttributesA(temporary, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(temporary);
    return 0;
}

static int noMirror(void)
{
    HKEY key;
    DWORD status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, RDCUB_MIRROR_KEY, 0,
                                 KEY_READ, &key);
    if (status == ERROR_SUCCESS) RegCloseKey(key);
    return absent(status);
}

static int archiveWindows(RDCUB_WINDOWS *w);

static int reserveWindows(void *context)
{
    RDCUB_WINDOWS *w = (RDCUB_WINDOWS *)context;
    char directory[MAX_PATH], files[MAX_PATH];
    if (!noMirror() || !installedPath(w, "RDCUBAK", directory) ||
        strlen(directory) + sizeof("\\FILES") > MAX_PATH) return RDCUB_REFUSED;
    if (w->Archive && !archiveWindows(w)) return RDCUB_RECOVERY;
    if (!CreateDirectoryA(directory, 0)) return RDCUB_REFUSED;
    strcpy(files, directory);
    strcat(files, "\\FILES");
    if (CreateDirectoryA(files, 0)) return RDCUB_OK;
    return RemoveDirectoryA(directory) ? RDCUB_REFUSED : RDCUB_RECOVERY;
}

static int saveWindows(void *context, unsigned copy, const unsigned char *data,
                       size_t size)
{
    const RDCUB_WINDOWS *w = (const RDCUB_WINDOWS *)context;
    RDCUB_VIEW check;
    HKEY key;
    DWORD type, got = (DWORD)size;
    unsigned char *buffer;
    int ok;
    if (!size || size > RDCUB_MAX_WIRE) return 0;
    if (copy == RDCUB_COPY_FILE) {
        if (!storeFile(w, RDCUB_RESTORE_PATH, data, (DWORD)size,
                       FILE_ATTRIBUTE_NORMAL, 1) ||
            !readBlob(w->Windows, RDCUB_RESTORE_PATH, RDCUB_MAX_WIRE, &check)) return 0;
        ok = check.Size == size && !memcmp(check.Data, data, size);
        releaseBlob(0, check);
        return ok;
    }
    if (copy != RDCUB_COPY_MIRROR) return 0;
    buffer = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, size);
    if (!buffer) return 0;
    ok = 0;
    if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, RDCUB_MIRROR_KEY, 0, 0, 0,
                       KEY_SET_VALUE | KEY_QUERY_VALUE, 0, &key, 0) == ERROR_SUCCESS) {
        ok = RegSetValueExA(key, "Record", 0, REG_BINARY, data, got) == ERROR_SUCCESS &&
             RegFlushKey(key) == ERROR_SUCCESS &&
             RegQueryValueExA(key, "Record", 0, &type, buffer, &got) == ERROR_SUCCESS &&
             type == REG_BINARY && got == size && !memcmp(buffer, data, size);
        RegCloseKey(key);
    }
    HeapFree(GetProcessHeap(), 0, buffer);
    return ok;
}

static int backupPath(const RDCUB_OP *op, char relative[RDCUB_PATH])
{
    strcpy(relative, RDCUB_RESTORE_FILES "\\");
    return RdcubBackupName(op->Backup, relative + strlen(relative));
}

static int viewMatches(RDCUB_VIEW view, DWORD size, const unsigned char *expected)
{
    RDCUB_HASH hash;
    if (view.Size != size) return 0;
    RdcubSha256(view.Data, view.Size, hash);
    return !memcmp(hash, expected, sizeof(hash));
}

static int archiveRecord(const RDCUB_WINDOWS *w, const char *name,
                         RDCUB_HASH record, unsigned char files[RDCUB_MAX_OPS])
{
    char relative[RDCUB_PATH], path[MAX_PATH], *leaf;
    RDCUB_VIEW view;
    unsigned i;
    strcpy(relative, name);
    strcat(relative, "\\BOOT.RST");
    if (!readBlob(w->Windows, relative, RDCUB_MAX_WIRE, &view)) return 0;
    RdcubSha256(view.Data, view.Size, record);
    releaseBlob(0, view);
    strcpy(relative, name);
    strcat(relative, "\\FILES");
    if (!installedPath(w, relative, path) || !directoryChain(path, 0)) return 0;
    strcat(relative, "\\");
    leaf = relative + strlen(relative);
    memset(files, 0, RDCUB_MAX_OPS);
    for (i = 0; i < w->File->Plan.Count; ++i) {
        const RDCUB_OP *op = &w->File->Plan.Op[i];
        int ok;
        if (!op->Backup) continue;
        if (!RdcubBackupName(op->Backup, leaf) || !installedPath(w, relative, path)) return 0;
        if (GetFileAttributesA(path) == (DWORD)-1 && absent(GetLastError()))
            continue; /* A closed rollback may have stopped during backup. */
        if (!readBlob(w->Windows, relative, RDCUB_MAX_IMAGE, &view)) return 0;
        ok = viewMatches(view, op->Old.Size, op->Old.Bytes);
        releaseBlob(0, view);
        if (!ok) return 0;
        files[i] = 1;
    }
    return 1;
}

static int archiveWindows(RDCUB_WINDOWS *w)
{
    char original[MAX_PATH], archive[MAX_PATH], name[] = "RDCB0000";
    RDCUB_HASH before, after, expected;
    unsigned char files[RDCUB_MAX_OPS], saved[RDCUB_MAX_OPS];
    unsigned i, j;
    size_t size;
    if (!w->File || w->File->Progress.Phase != RDCUB_CLOSED ||
        !installedPath(w, "RDCUBAK", original)) return 0;
    size = RdcubJournalPack(w->File, w->Wire, RDCUB_MAX_WIRE);
    if (!size) return 0;
    RdcubSha256(w->Wire, size, expected);
    if (!archiveRecord(w, "RDCUBAK", before, files) ||
        memcmp(before, expected, sizeof(before))) return 0;
    for (i = 0; i < 65536UL; ++i) {
        for (j = 0; j < 4; ++j) name[7 - j] = "0123456789ABCDEF"[(i >> (4 * j)) & 15];
        if (!installedPath(w, name, archive)) return 0;
        if (GetFileAttributesA(archive) != (DWORD)-1) continue;
        if (!absent(GetLastError())) return 0;
        if (!MoveFileExA(original, archive, MOVEFILE_WRITE_THROUGH)) return 0;
        strcpy(w->Archived, archive);
        return archiveRecord(w, name, after, saved) &&
               !memcmp(before, after, sizeof(before)) && !memcmp(files, saved, sizeof(files));
    }
    return 0;
}

static int saveWindowsBackup(void *context, const RDCUB_OP *op)
{
    const RDCUB_WINDOWS *w = (const RDCUB_WINDOWS *)context;
    char backup[RDCUB_PATH];
    RDCUB_VIEW view;
    int ok;
    if (!backupPath(op, backup) ||
        !readBlob(w->Windows, op->Target.Path, RDCUB_MAX_IMAGE, &view)) return 0;
    ok = viewMatches(view, op->Old.Size, op->Old.Bytes) &&
         storeFile(w, backup, view.Data, (DWORD)view.Size, FILE_ATTRIBUTE_NORMAL, 0);
    releaseBlob(0, view);
    return ok;
}

static int readBackup(const RDCUB_WINDOWS *w, const RDCUB_OP *op, RDCUB_VIEW *view)
{
    char path[RDCUB_PATH];
    if (!backupPath(op, path) ||
        !readBlob(w->Windows, path, RDCUB_MAX_IMAGE, view)) return 0;
    if (viewMatches(*view, op->Old.Size, op->Old.Bytes)) return 1;
    releaseBlob(0, *view);
    return 0;
}

static int checkWindowsBackup(void *context, const RDCUB_OP *op)
{
    RDCUB_VIEW view;
    if (!readBackup((const RDCUB_WINDOWS *)context, op, &view)) return 0;
    releaseBlob(0, view);
    return 1;
}

static int readInput(const RDCUB_WINDOWS *w, const RDCUB_INPUT *input, RDCUB_VIEW *view)
{
    RDCUB_VIEW provider;
    int ok;
    if (input->Role >= RDCUB_R_XHC) {
        char path[RDCUB_PATH];
        if (!RdcubSourcePath(w->Family, RDCUB_PROVIDER, path) ||
            !openSource((void *)w, path, &provider)) return 0;
        ok = openResource(0, provider, input->Path, view);
        releaseBlob(0, provider);
    } else ok = openSource((void *)w, input->Path, view);
    if (!ok) return 0;
    if (viewMatches(*view, input->Size, input->Expected)) return 1;
    releaseBlob(0, *view);
    return 0;
}

static int checkWindowsSource(void *context, const RDCUB_INPUT *input)
{
    RDCUB_VIEW view;
    if (!readInput((const RDCUB_WINDOWS *)context, input, &view)) return 0;
    releaseBlob(0, view);
    return 1;
}

static unsigned undoEnumService(const RDCUB_PLAN *plan, const RDCUB_OP *op)
{
    static const char prefix[] = "SYSTEM\\ControlSet";
    const char *tail = op->Target.Path + sizeof(prefix) - 1;
    if (!plan || op->Target.Kind != RDCUB_KEY || !op->New.Present || op->Old.Present ||
        !casePrefix(prefix, op->Target.Path) || strlen(tail) < 3 ||
        tail[0] < '0' || tail[0] > '9' || tail[1] < '0' || tail[1] > '9' ||
        tail[2] < '0' || tail[2] > '9')
        return 0;
    tail += 3;
    if ((plan->Family == RDCUB_NTX86 || plan->Family == RDCUB_NTX64) &&
        caseEqual(tail, "\\Services\\rdcuxhci")) return RDCUB_XHC;
    if (plan->Family == RDCUB_NTX86 && caseEqual(tail, "\\Services\\rdcuhlpr"))
        return RDCUB_HELPER;
    return 0;
}

static int undoEnumInstance(unsigned service, const char *controller, const char *instance)
{
    static const char *const hub[] = {
        "USB\\RDCUXHCI_ROOT_HUB\\", "USB\\RDCUXHCI_HUB\\", "USB\\RDCUXHCI_HUB30\\"
    };
    unsigned i;
    if (service == RDCUB_HELPER) return caseEqual(instance, "ROOT\\LEGACY_RDCUHLPR\\0000");
    if (service != RDCUB_XHC) return 0;
    if ((*controller && caseEqual(instance, controller)) ||
        caseEqual(instance, "ROOT\\LEGACY_RDCUXHCI\\0000")) return 1;
    for (i = 0; i < sizeof(hub) / sizeof(hub[0]); ++i) {
        if (casePrefix(hub[i], instance)) {
            const char *id = instance + strlen(hub[i]);
            return *id && !strchr(id, '\\');
        }
    }
    return 0;
}

static int enumCounter(HKEY key, const char *name, DWORD *number)
{
    DWORD type, size = sizeof(*number);
    return RegQueryValueExA(key, name, 0, &type, (BYTE *)number, &size) == ERROR_SUCCESS &&
           type == REG_DWORD && size == sizeof(*number);
}

static int serviceEnumOwned(HKEY key, unsigned service, const char *controller)
{
    DWORD children, values, count, next, i;
    if (RegQueryInfoKeyA(key, 0, 0, 0, &children, 0, 0, &values, 0, 0, 0, 0) != ERROR_SUCCESS ||
        !enumCounter(key, "Count", &count) || !enumCounter(key, "NextInstance", &next) ||
        children || count > 64 || values != count + 2 || next != count) return 0;
    for (i = 0; i < count; ++i) {
        char name[3], instance[MAX_PATH];
        DWORD type, size = sizeof(instance);
        if (i < 10) {
            name[0] = (char)('0' + i);
            name[1] = 0;
        } else {
            name[0] = (char)('0' + i / 10);
            name[1] = (char)('0' + i % 10);
            name[2] = 0;
        }
        if (RegQueryValueExA(key, name, 0, &type, (BYTE *)instance, &size) != ERROR_SUCCESS ||
            type != REG_SZ || size < 2 || size > sizeof(instance) || instance[size - 1] ||
            strlen(instance) != size - 1 || !undoEnumInstance(service, controller, instance))
            return 0;
    }
    return 1;
}

static LONG removeOwnedEnum(HKEY serviceKey, unsigned service, const char *controller)
{
    HKEY enumeration;
    LONG status = RegOpenKeyExA(serviceKey, "Enum", 0, KEY_READ, &enumeration);
    if (status != ERROR_SUCCESS) return status;
    if (!serviceEnumOwned(enumeration, service, controller)) status = ERROR_ACCESS_DENIED;
    RegCloseKey(enumeration);
    if (status == ERROR_SUCCESS) status = RegDeleteKeyA(serviceKey, "Enum");
    if (status == ERROR_SUCCESS) status = RegFlushKey(serviceKey);
    return status;
}

static int writeRegistry(const RDCUB_WINDOWS *w, const RDCUB_OP *op,
                         const RDCUB_STATE *state)
{
    const RDCUB_TARGET *target = &op->Target;
    HKEY key, child;
    LONG status;
    DWORD children, values, disposition;
    if (target->Kind == RDCUB_KEY) {
        char path[RDCUB_PATH], *leaf;
        strcpy(path, target->Path);
        leaf = strrchr(path, '\\');
        if (!leaf) return 0;
        *leaf++ = 0;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0,
                          KEY_QUERY_VALUE | KEY_CREATE_SUB_KEY | KEY_ENUMERATE_SUB_KEYS,
                          &key) != ERROR_SUCCESS) return 0;
        if (state->Present) {
            status = RegCreateKeyExA(key, leaf, 0, 0, 0, KEY_READ, 0, &child, &disposition);
            if (status == ERROR_SUCCESS) {
                RegCloseKey(child);
                if (disposition != REG_CREATED_NEW_KEY) status = ERROR_ALREADY_EXISTS;
            }
        } else {
            status = RegOpenKeyExA(key, leaf, 0, KEY_READ, &child);
            if (status == ERROR_SUCCESS) {
                status = RegQueryInfoKeyA(child, 0, 0, 0, &children, 0, 0, &values,
                                          0, 0, 0, 0);
                if (status == ERROR_SUCCESS && children == 1 && !values) {
                    unsigned service = undoEnumService(w->RestorePlan, op);
                    if (service) {
                        /* The journal owns the service root, and this is its sole child. */
                        status = removeOwnedEnum(child, service, w->RestorePlan->ControllerId);
                        if (status == ERROR_SUCCESS)
                            status = RegQueryInfoKeyA(child, 0, 0, 0, &children, 0, 0, &values,
                                                      0, 0, 0, 0);
                    }
                }
                RegCloseKey(child);
                if (status == ERROR_SUCCESS)
                    status = children || values ? ERROR_ACCESS_DENIED : RegDeleteKeyA(key, leaf);
            }
        }
    } else {
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, target->Path, 0,
                          KEY_QUERY_VALUE | KEY_SET_VALUE, &key) != ERROR_SUCCESS) return 0;
        if (!state->Present) status = RegDeleteValueA(key, target->Name);
        else if (w->Family == RDCUB_W9X)
            status = RegSetValueExA(key, target->Name, 0, state->Type, state->Bytes, state->Size);
        else {
            WCHAR name[RDCUB_NAME];
            SET_W set = (SET_W)GetProcAddress(GetModuleHandleA("ADVAPI32.DLL"),
                                              "RegSetValueExW");
            wideName(target->Name, name);
            status = set ? set(key, name, 0, state->Type, state->Bytes, state->Size) :
                           ERROR_CALL_NOT_IMPLEMENTED;
        }
    }
    if (status == ERROR_SUCCESS) status = RegFlushKey(key);
    RegCloseKey(key);
    return status == ERROR_SUCCESS;
}

static int writeWindows(void *context, const RDCUB_OP *op, int undo)
{
    const RDCUB_WINDOWS *w = (const RDCUB_WINDOWS *)context;
    const RDCUB_STATE *state = undo ? &op->Old : &op->New;
    const RDCUB_STATE *prior = undo ? &op->New : &op->Old;
    const RDCUB_TARGET *target = &op->Target;
    RDCUB_VIEW view;
    unsigned i;
    int ok;
    RDCUB_TRANSACTION_IO checker;
    memset(&checker, 0, sizeof(checker));
    checker.Context = context;
    checker.Read = RdcubReadTarget;
    if (!exact(&checker, op, prior)) return 0;
    if (exact(&checker, op, state)) return 1;
    if (target->Kind == RDCUB_KEY || target->Kind == RDCUB_VALUE)
        ok = writeRegistry(w, op, state);
    else if (!state->Present) {
        char path[MAX_PATH];
        ok = installedPath(w, target->Path, path) && directoryChain(path, 1) &&
             DeleteFileA(path);
    } else if (target->Kind == RDCUB_INI)
        ok = storeFile(w, target->Path, state->Bytes, state->Size,
                       state->Type, prior->Present);
    else {
        if (undo) {
            if (!readBackup(w, op, &view)) return 0;
        } else {
            const RDCUB_SOURCE *source = w->TransactionSource;
            if (!source) return 0;
            for (i = 0; i < source->Count; ++i)
                if (source->Input[i].Role == op->SourceRole) break;
            if (i == source->Count || !readInput(w, &source->Input[i], &view)) return 0;
        }
        ok = viewMatches(view, state->Size, state->Bytes) &&
             storeFile(w, target->Path, view.Data, (DWORD)view.Size,
                       state->Type, prior->Present);
        releaseBlob(0, view);
    }
    return ok && exact(&checker, op, state);
}

static int removeWindowsMirror(void *context, const RDCUB_JOURNAL *journal)
{
    HKEY parent, key;
    DWORD children, values, status;
    (void)context;
    status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\RdcUsb", 0,
                           KEY_READ | KEY_WRITE, &parent);
    if (status != ERROR_SUCCESS) return absent(status);
    status = RegOpenKeyExA(parent, "Boot", 0, KEY_READ | KEY_SET_VALUE, &key);
    if (status == ERROR_SUCCESS) {
        status = RegDeleteValueA(key, "Record");
        if (status == ERROR_SUCCESS) status = RegFlushKey(key);
        if (absent(status)) status = ERROR_SUCCESS;
        if (status == ERROR_SUCCESS)
            status = RegQueryInfoKeyA(key, 0, 0, 0, &children, 0, 0, &values, 0, 0, 0, 0);
        RegCloseKey(key);
        if (status == ERROR_SUCCESS && journal->Plan.BootAbsent && !children && !values) {
            status = RegDeleteKeyA(parent, "Boot");
            if (status == ERROR_SUCCESS) status = RegFlushKey(parent);
        }
        if (status == ERROR_SUCCESS) {
            DWORD found = RegOpenKeyExA(parent, "Boot", 0, KEY_QUERY_VALUE, &key);
            if (found == ERROR_SUCCESS) {
                status = absent(RegQueryValueExA(key, "Record", 0, 0, 0, 0)) ?
                    ERROR_SUCCESS : ERROR_INVALID_DATA;
                RegCloseKey(key);
            } else if (!absent(found)) status = found;
        }
    } else if (absent(status)) status = ERROR_SUCCESS;
    RegCloseKey(parent);
    return status == ERROR_SUCCESS;
}

unsigned RdcubReadJournals(const RDCUB_WINDOWS *w, RDCUB_JOURNAL *file,
                           RDCUB_JOURNAL *mirror)
{
    HKEY key;
    DWORD size, type;
    RDCUB_VIEW view;
    unsigned char *raw;
    unsigned seen = 0;
    if (readBlob(w->Windows, RDCUB_RESTORE_PATH, RDCUB_MAX_WIRE, &view)) {
        if (RdcubJournalUnpack(view.Data, view.Size, file)) seen |= RDCUB_COPY_FILE;
        releaseBlob(0, view);
    }
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, RDCUB_MIRROR_KEY, 0,
                      KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return seen;
    if (RegQueryValueExA(key, "Record", 0, &type, 0, &size) == ERROR_SUCCESS &&
        type == REG_BINARY && size && size <= RDCUB_MAX_WIRE) {
        raw = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, size);
        if (raw) {
            if (RegQueryValueExA(key, "Record", 0, &type, raw, &size) == ERROR_SUCCESS &&
                type == REG_BINARY && RdcubJournalUnpack(raw, size, mirror))
                seen |= RDCUB_COPY_MIRROR;
            HeapFree(GetProcessHeap(), 0, raw);
        }
    }
    RegCloseKey(key);
    return seen;
}
/* These observations can be read even when the conversion route is refused. */
static int registryState(const RDCUB_WINDOWS *w, const char *key,
                         const char *name, RDCUB_STATE *state)
{
    int ok = readRegistry(w, key, name, state);
    if (!ok && w->NativeReadFailed) *w->NativeReadFailed = 1;
    return ok;
}

static int administrator(void)
{
#ifdef RDCUB_FRONT_W9X
    return 0;
#else
    SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
    HANDLE token;
    PSID admin;
    DWORD size = 0, i;
    TOKEN_GROUPS *groups = 0;
    int found = 0;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return 0;
    if (!AllocateAndInitializeSid(&authority, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                  DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &admin)) {
        CloseHandle(token);
        return 0;
    }
    GetTokenInformation(token, TokenGroups, 0, 0, &size);
    if (size && size <= 65536)
        groups = (TOKEN_GROUPS *)HeapAlloc(GetProcessHeap(), 0, size);
    if (groups && GetTokenInformation(token, TokenGroups, groups, size, &size))
        for (i = 0; i < groups->GroupCount; ++i)
            if ((groups->Groups[i].Attributes & SE_GROUP_ENABLED) &&
                EqualSid(groups->Groups[i].Sid, admin)) found = 1;
    if (groups) HeapFree(GetProcessHeap(), 0, groups);
    FreeSid(admin);
    CloseHandle(token);
    return found;
#endif
}

static int recoveryPathsAbsent(const RDCUB_WINDOWS *w)
{
    char path[MAX_PATH];
    return installedPath(w, "RDCUBAK", path) &&
           GetFileAttributesA(path) == (DWORD)-1 && absent(GetLastError()) &&
           noMirror();
}

HANDLE RdcubRunLock(const RDCUB_WINDOWS *w)
{
    HANDLE lock;
    SetLastError(ERROR_SUCCESS);
    /* Match the unprefixed event used by older NT Setup and 9x Setup. */
    lock = CreateEventA(0, TRUE, FALSE,
                        w->Family == RDCUB_NTX86 || w->Family == RDCUB_NTX64 ?
                        "Global\\RdcuSetupRun" : "RdcuSetupRun");
    if (lock && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(lock);
        return 0;
    }
    return lock;
}

typedef DWORD (WINAPI *DOS_DEVICE)(LPCSTR, LPSTR, DWORD);

/* Leave room for the Win32 ANSI wrapper's 16-bit wide-buffer length. */
static char *queryDosMapping(DOS_DEVICE query, const char *name, DWORD *count)
{
    const DWORD limit = 32767;
    HANDLE heap = GetProcessHeap();
    DWORD cap = 256, n;
    int retry;
    char *target;
    for (;;) {
        target = (char *)HeapAlloc(heap, 0, cap);
        if (!target) return 0;
        memset(target, 1, cap);
        n = query(name, target, cap);
        if (n && (n < cap || (n == cap && memchr(target, 0, cap)))) {
            /* Older NT can write the terminator just beyond the count. */
            if (n < cap && !target[n]) ++n;
            *count = n;
            return target;
        }
        /* A full buffer without a NUL may have truncated the mapping. */
        retry = n ? n == cap : GetLastError() == ERROR_INSUFFICIENT_BUFFER;
        HeapFree(heap, 0, target);
        if (!retry || cap == limit) return 0;
        cap = cap <= limit / 2 ? cap * 2 : limit;
    }
}

/* The NT 5.x fallback allows the link numbering it accepted before. */
static int partitionDiskNumber(const char *target, DWORD *disk)
{
    static const char prefix[] = "\\Device\\Harddisk";
    const char *p = target + sizeof(prefix) - 1;
    DWORD value = 0;
    if (!casePrefix(prefix, target) || *p < '0' || *p > '9') return 0;
    while (*p >= '0' && *p <= '9') {
        if (value > 99) return 0;
        value = 10 * value + (unsigned)(*p++ - '0');
    }
    if (!casePrefix("\\Partition", p)) return 0;
    p += strlen("\\Partition");
    if (*p < '0' || *p > '9' || *decimalEnd(p)) return 0;
    *disk = value;
    return 1;
}

static int diskPartition(const char *volume, HANDLE handle, DWORD *disk,
                          LARGE_INTEGER *start, LARGE_INTEGER *length)
{
    char *target;
    DWORD n, number[3], size;
    PARTITION_INFORMATION partition;
    DOS_DEVICE query;
    int ok;
    if (DeviceIoControl(handle, 0x002d1080UL, 0, 0, number, sizeof(number), &size, 0) &&
        size == sizeof(number) && number[0] == FILE_DEVICE_DISK && number[2] &&
        number[2] != (DWORD)-1) *disk = number[1];
    else {
        query = (DOS_DEVICE)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "QueryDosDeviceA");
        target = query ? queryDosMapping(query, volume + 4, &n) : 0;
        if (!target) return 0;
        ok = memchr(target, 0, n) != 0 && partitionDiskNumber(target, disk);
        HeapFree(GetProcessHeap(), 0, target);
        if (!ok) return 0;
    }
    if (!DeviceIoControl(handle, IOCTL_DISK_GET_PARTITION_INFO, 0, 0,
                         &partition, sizeof(partition), &size, 0) ||
        size < sizeof(partition) || !partition.PartitionNumber || !partition.RecognizedPartition)
        return 0;
    *start = partition.StartingOffset;
    *length = partition.PartitionLength;
    return 1;
}

static int ntDiskMapping(DOS_DEVICE query, const char *name, unsigned *disk,
                         unsigned *partition)
{
    DWORD n;
    char *target = queryDosMapping(query, name, &n);
    int ok;
    if (!target) return 0;
    ok = RdcubNtDiskLink(target, n, disk, partition);
    HeapFree(GetProcessHeap(), 0, target);
    return ok;
}

static int ntDiskLayout(const unsigned char *data, DWORD got, unsigned part,
                        LARGE_INTEGER start, LARGE_INTEGER length)
{
    const size_t header = offsetof(DRIVE_LAYOUT_INFORMATION, PartitionEntry);
    PARTITION_INFORMATION entry;
    DWORD count, i;
    unsigned matches = 0;
    if (got < header) return 0;
    count = get32(data);
    if (count > (got - header) / sizeof(entry)) return 0;
    for (i = 0; i < count; ++i) {
        memcpy(&entry, data + header + i * sizeof(entry), sizeof(entry));
        if (entry.PartitionNumber != part) continue;
        if (!entry.RecognizedPartition || entry.StartingOffset.QuadPart != start.QuadPart ||
            entry.PartitionLength.QuadPart != length.QuadPart) return 0;
        ++matches;
    }
    return matches == 1;
}

static void observeOlderController(RDCUB_WINDOWS *w, const char *requested,
                                   RDCUB_OBSERVATION *o, unsigned port);

/* Read a single volume extent and its MBR disk signature. The disk number
 * is only a lookup key: it may change after restarting. */
static int observeDisk(RDCUB_WINDOWS *w, RDCUB_OBSERVATION *o, const char *requested)
{
    struct {
        DWORD Count, Pad, Disk, Pad2;
        LARGE_INTEGER Start, Length;
    } extent;
    union {
        DRIVE_LAYOUT_INFORMATION Layout;
        unsigned char Data[4096];
    } layout;
    unsigned char identity[20], descriptor[1024];
    DWORD property[3] = {0, 0, 0};
    char volume[] = "\\\\.\\C:", physical[32], digits[12], *p;
    HANDLE h;
    DWORD got, disk;
    unsigned char address[8];
    unsigned scsiPort = 256;
    unsigned bus = 0, legacyDisk, legacyPart, aliasDisk, aliasPart;
    PARTITION_INFORMATION partition;
    DOS_DEVICE query = 0;
    int legacy = w->Family >= RDCUB_NT31 && w->Family <= RDCUB_NT4;
    int ok;
    volume[4] = w->Windows[0];
    if (legacy) {
        query = (DOS_DEVICE)GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "QueryDosDeviceA");
        if (!query || !ntDiskMapping(query, volume + 4, &legacyDisk, &legacyPart) ||
            !legacyPart) return 0;
    }
    h = CreateFileA(volume, legacy ? GENERIC_READ : 0,
                    FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    if (legacy) {
        ok = DeviceIoControl(h, IOCTL_DISK_GET_PARTITION_INFO, 0, 0,
                             &partition, sizeof(partition), &got, 0) &&
             got >= sizeof(partition) && partition.RecognizedPartition &&
             partition.PartitionNumber == legacyPart;
        if (ok) {
            extent.Disk = legacyDisk;
            extent.Start = partition.StartingOffset;
            extent.Length = partition.PartitionLength;
        }
    } else {
        /* IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, as in rdcu_inst_bootp.c. */
        ok = DeviceIoControl(h, 0x00560000UL, 0, 0, &extent, sizeof(extent), &got, 0);
        if (ok) ok = got >= sizeof(extent) && extent.Count == 1;
        else if (GetLastError() != ERROR_MORE_DATA && GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
            CloseHandle(h);
            /* GET_PARTITION_INFO requires FILE_READ_ACCESS. */
            h = CreateFileA(volume, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                            OPEN_EXISTING, 0, 0);
            if (h == INVALID_HANDLE_VALUE) return 0;
            ok = diskPartition(volume, h, &extent.Disk, &extent.Start, &extent.Length);
        }
    }
    CloseHandle(h);
    if (!ok || extent.Start.QuadPart < 0 || extent.Length.QuadPart <= 0) return 0;
    p = digits + sizeof(digits);
    *--p = 0;
    disk = extent.Disk;
    do {
        *--p = (char)('0' + disk % 10);
        disk /= 10;
    } while (disk);
    strcpy(physical, "\\\\.\\PhysicalDrive");
    strcat(physical, p);
    if (legacy && (!ntDiskMapping(query, physical + 4, &aliasDisk, &aliasPart) ||
                   aliasDisk != legacyDisk || aliasPart)) return 0;
    h = CreateFileA(physical, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                    OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    ok = DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_LAYOUT, 0, 0, &layout, sizeof(layout), &got, 0) &&
         got <= sizeof(layout) && got >= offsetof(DRIVE_LAYOUT_INFORMATION, PartitionEntry) &&
         layout.Layout.Signature;
    if (ok && legacy)
        ok = ntDiskLayout(layout.Data, got, legacyPart, extent.Start, extent.Length) &&
             ntDiskMapping(query, volume + 4, &aliasDisk, &aliasPart) &&
             aliasDisk == legacyDisk && aliasPart == legacyPart &&
             ntDiskMapping(query, physical + 4, &aliasDisk, &aliasPart) &&
             aliasDisk == legacyDisk && !aliasPart;
    /* WDK 7.1 ntddstor.h: StorageDeviceProperty, PropertyStandardQuery.
     * Only positively identified local buses can authorize withdrawal. */
    if (ok && DeviceIoControl(h, 0x002d1400UL, property, sizeof(property),
                             descriptor, sizeof(descriptor), &got, 0) &&
        got >= 32 && get32(descriptor) >= 32 && get32(descriptor + 4) >= 32 &&
        !descriptor[8]) {
        bus = get32(descriptor + 28);
        if (descriptor[10] && bus != 7) bus = 0;
    }
    /* IOCTL_SCSI_GET_ADDRESS and SCSI_ADDRESS, DDK ntddscsi.h.
     * RDC UAS publishes a USB descriptor and uses path and target zero. */
    if (legacy && requested && bus == 7 &&
        DeviceIoControl(h, 0x00041018UL, 0, 0, address, sizeof(address), &got, 0) &&
        got == sizeof(address) && get32(address) == sizeof(address) &&
        !address[5] && !address[6])
        scsiPort = address[4];
    w->AlternateBoot = bus == 1 || bus == 2 || bus == 3 || bus == 8 ||
                       bus == 10 || bus == 11; /* SCSI, ATAPI, ATA, RAID, SAS, SATA. */
    /* The interim refusal in question 2030 depends on tying older NT
     * controller proof to BusTypeUsb and this guard. Without proof the
     * planner refuses the controller. Only a committed journal recheck
     * clears the guard, and that recheck cannot produce a fresh plan. */
    o->UpgradeGuard = bus == 7; /* BusTypeUsb. */
    if (ok && legacy && requested) {
        w->OlderController = RDCUB_OLD_SKIPPED;
        if (bus == 7) observeOlderController(w, requested, o, scsiPort);
    }
    CloseHandle(h);
    if (!ok) return 0;
    memcpy(identity, &layout.Layout.Signature, 4);
    memcpy(identity + 4, &extent.Start, 8);
    memcpy(identity + 12, &extent.Length, 8);
    RdcubSha256(identity, sizeof(identity), o->Disk);
    strcpy(o->DiskId, physical + 4);
    return 1;
}

typedef HDEVINFO (WINAPI *DEV_SET)(const GUID *, PCSTR, HWND, DWORD);
typedef BOOL (WINAPI *DEV_ENUM)(HDEVINFO, DWORD, PSP_DEVINFO_DATA);
typedef BOOL (WINAPI *DEV_PROP)(HDEVINFO, PSP_DEVINFO_DATA, DWORD, PDWORD, PBYTE, DWORD, PDWORD);
typedef BOOL (WINAPI *DEV_ID)(HDEVINFO, PSP_DEVINFO_DATA, PSTR, DWORD, PDWORD);
typedef BOOL (WINAPI *DEV_CLOSE)(HDEVINFO);

/* Missing binding properties can be distinguished from unreadable ones. */
static int noDeviceProperty(DEV_PROP read, HDEVINFO set, SP_DEVINFO_DATA *dev,
                            DWORD property)
{
    DWORD size;
    return !read(set, dev, property, 0, 0, 0, &size) &&
           GetLastError() == ERROR_INVALID_DATA;
}

typedef struct {
    RDCUB_CDDB Ids[RDCUB_MAX_ROWS];
    unsigned Count;
    char Service[RDCUB_NAME], Driver[RDCUB_NAME];
    int FiltersClear, BindingKnown;
} CONTROLLER_READ;

/* Required properties must have exactly one terminated string. A missing
 * binding is meaningful only when SetupAPI says it has no data. */
static int deviceString(DEV_PROP read, HDEVINFO set, SP_DEVINFO_DATA *dev,
                        DWORD property, char out[RDCUB_NAME])
{
    DWORD size, type;
    if (!read(set, dev, property, &type, (PBYTE)out, RDCUB_NAME, &size)) {
        out[0] = 0;
        return GetLastError() == ERROR_INVALID_DATA;
    }
    if (type == REG_SZ && size > 1 && size <= RDCUB_NAME &&
        memchr(out, 0, size) == out + size - 1) return 1;
    out[0] = 0;
    return 0;
}

static int controllerIds(CONTROLLER_READ *r, const char *ids, DWORD size)
{
    const char *p = ids, *end = ids + size - 1;
    char normalized[RDCUB_NAME];
    if (size < 2 || ids[size - 1] || ids[size - 2]) return 0;
    while (p < end && *p) {
        RDCUB_CDDB *id;
        unsigned i;
        if (strlen(p) >= RDCUB_NAME || !RdcubCddbId(p, normalized) ||
            !casePrefix("PCI#VEN_", normalized) || r->Count >= RDCUB_MAX_ROWS - 6)
            return 0;
        for (i = 0; i < r->Count; ++i)
            if (caseEqual(r->Ids[i].Id, p)) break;
        if (i != r->Count) return 0;
        id = &r->Ids[r->Count++];
        id->Kind = RDCUB_CD_CONTROLLER;
        strcpy(id->Id, p);
        p += strlen(p) + 1;
    }
    return p == end && r->Count != 0;
}

/* rdc-winwdm src/include/wkhostinv.h, record 0056.
 * SHA-256 dc65e643fc57f902885b737ae3e96e32535184d09bb60edbabd2a00a6c8f6c01.
 * Git blob 501c1c0dea77e2294ffbd2cf86b387bb064caf1b (maintainers: "Accept (Recommended)").
 * The header and both arrays are little-endian words with append-only strides.
 * The tree request is the read-only text query from record 0003. */
#define RDCUB_WDM_INVENTORY 0x00226430UL
#define RDCUB_WDM_TREE 0x00222410UL
#define RDCUB_INV_PREFIX 32
#define RDCUB_INV_UNKNOWN 0xffffffffUL
#define RDCUB_INV_LIMIT (1024UL * 1024UL)
#define RDCUB_TREE_LIMIT (64UL * 1024UL)

static int inventoryHeader(const unsigned char *data, DWORD *ports)
{
    DWORD size = get32(data), head = get32(data + 8);
    DWORD nc = get32(data + 12), cs = get32(data + 16);
    DWORD np = get32(data + 20), ps = get32(data + 24);
    if (get32(data + 4) != 1 || head < RDCUB_INV_PREFIX || head > size ||
        size > RDCUB_INV_LIMIT || cs < 44 || ps < 28 || nc > (size - head) / cs)
        return 0;
    *ports = head + nc * cs;
    return np <= (size - *ports) / ps && *ports + np * ps == size;
}

static unsigned char *readInventory(HANDLE host, DWORD *ports, unsigned *why)
{
    HANDLE heap = GetProcessHeap();
    DWORD cap = RDCUB_INV_PREFIX, got, size;
    unsigned attempt;
    *why = RDCUB_OLD_INVENTORY;
    for (attempt = 0; attempt < 6; ++attempt) {
        unsigned char *data = (unsigned char *)HeapAlloc(heap, 0, cap);
        if (!data) break;
        if (!DeviceIoControl(host, RDCUB_WDM_INVENTORY, 0, 0, data, cap, &got, 0)) {
            DWORD error = GetLastError();
            HeapFree(heap, 0, data);
            if (error == ERROR_INVALID_FUNCTION) *why = RDCUB_OLD_UNSUPPORTED;
            if (error != ERROR_BUSY) break;
            continue; /* The host already waits up to one second per attempt. */
        }
        if (got >= RDCUB_INV_PREFIX && got <= cap && inventoryHeader(data, ports)) {
            size = get32(data);
            if (got == size) return data;
            if (got == RDCUB_INV_PREFIX && size > cap) {
                cap = size;
                HeapFree(heap, 0, data);
                continue;
            }
        }
        HeapFree(heap, 0, data);
        break;
    }
    return 0;
}

static unsigned inventoryController(const unsigned char *data, const char *requested,
                                    const unsigned char **selected, char bdf[13], unsigned *why)
{
    static const char hex[] = "0123456789ABCDEF";
    static const unsigned types[] = {RDCUB_UHCI, RDCUB_OHCI, RDCUB_EHCI, RDCUB_XHCI};
    const unsigned char *row = data + get32(data + 8);
    DWORD i, stride = get32(data + 16);
    unsigned count = 0, type = 0;
    strcpy(bdf, "0000:00:00.0");
    for (i = 0; i < get32(data + 12); ++i, row += stride) {
        DWORD bus = get32(row + 4), dev = get32(row + 8), fn = get32(row + 12);
        DWORD vendor = get32(row + 16), device = get32(row + 20), kind = get32(row + 36);
        char at[13];
        if (!kind) continue;
        if (kind > 4 || get32(row + 24) != 0x0c || get32(row + 28) != 3 ||
            get32(row + 32) != (kind - 1) * 16 || bus > 255 || dev > 31 || fn > 7 ||
            !vendor || vendor >= 0xffff || device > 0xffff) {
            *why = RDCUB_OLD_INVENTORY;
            return 0;
        }
        strcpy(at, "0000:00:00.0");
        at[5] = hex[bus >> 4]; at[6] = hex[bus & 15];
        at[8] = hex[dev >> 4]; at[9] = hex[dev & 15];
        at[11] = hex[fn];
        if (*requested && !caseEqual(requested, at) && !caseEqual(requested, at + 5)) continue;
        if (++count != 1) continue;
        strcpy(bdf, at);
        *selected = row;
        type = types[kind - 1];
    }
    return count == 1 ? type : 0;
}

/* WH_IOCTL_TREE lines begin with indentation, node, state and function
 * service. Filters follow that service as separate tokens. */
static int treeFunction(char *tree, DWORD node, const char *service)
{
    char *p = tree, *eol;
    unsigned matches = 0;
    size_t len = strlen(service);
    while ((eol = strstr(p, "\r\n")) != 0) {
        DWORD number = 0;
        const char *end;
        while (p < eol && *p == ' ') ++p;
        end = decimalEnd(p);
        if (end == p || *end != ' ') return 0;
        while (p < end) {
            unsigned digit = (unsigned)(*p++ - '0');
            if (number > (0xffffffffUL - digit) / 10) return 0;
            number = number * 10 + digit;
        }
        if (number == node) {
            const char *name;
            if (++matches != 1 || (size_t)(eol - p) <= sizeof(" started ") - 1 + len ||
                memcmp(p, " started ", sizeof(" started ") - 1)) return 0;
            name = p + sizeof(" started ") - 1;
            if (!casePrefix(service, name) || name[len] != ' ') return 0;
            name += len + 1;
            if (casePrefix("lower:", name) || casePrefix("upper:", name)) return 0;
        }
        p = eol + 2;
    }
    return !*p && matches == 1;
}

static DWORD inventoryStorage(const unsigned char *data, DWORD offset,
                              DWORD controller, unsigned port)
{
    DWORD i, stride = get32(data + 24), storage = RDCUB_INV_UNKNOWN;
    const unsigned char *row = data + offset;
    for (i = 0; i < get32(data + 20); ++i, row += stride) {
        DWORD number = get32(row + 8), node = get32(row + 4);
        if (number == RDCUB_INV_UNKNOWN) return RDCUB_INV_UNKNOWN;
        if (number != port) continue;
        if (storage != RDCUB_INV_UNKNOWN || get32(row) != controller ||
            node == RDCUB_INV_UNKNOWN || node == controller ||
            get32(row + 12) != RDCUB_INV_UNKNOWN || get32(row + 16) != RDCUB_INV_UNKNOWN ||
            get32(row + 20) != RDCUB_INV_UNKNOWN || get32(row + 24) != RDCUB_INV_UNKNOWN)
            return RDCUB_INV_UNKNOWN;
        storage = node;
    }
    return storage;
}

static void observeOlderController(RDCUB_WINDOWS *w, const char *requested,
                                   RDCUB_OBSERVATION *o, unsigned port)
{
    const unsigned char *selected;
    unsigned char *data;
    char bdf[13], *tree = 0;
    const char *service;
    DWORD ports, node, storage, got;
    unsigned type;
    HANDLE heap = GetProcessHeap();
    HANDLE host = CreateFileA("\\\\.\\WDMHOST", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              0, OPEN_EXISTING, 0, 0);
    w->OlderController = RDCUB_OLD_UNAVAILABLE;
    if (host == INVALID_HANDLE_VALUE) return;
    data = readInventory(host, &ports, &w->OlderController);
    if (!data) goto done;
    if (get32(data + 28)) goto done;
    w->OlderController = RDCUB_OLD_SELECTION;
    type = inventoryController(data, requested, &selected, bdf, &w->OlderController);
    if (!type) goto done;
    node = get32(selected);
    w->OlderController = RDCUB_OLD_HOSTING;
    service = type == RDCUB_XHCI ? "rdcuxhci" : "rdcuehci";
    if (node == RDCUB_INV_UNKNOWN || get32(selected + 40) != 2) goto done;
    w->OlderController = RDCUB_OLD_TREE;
    tree = (char *)HeapAlloc(heap, 0, RDCUB_TREE_LIMIT);
    if (!tree || !DeviceIoControl(host, RDCUB_WDM_TREE, 0, 0, tree, RDCUB_TREE_LIMIT, &got, 0) ||
        !got || got >= RDCUB_TREE_LIMIT || memchr(tree, 0, got)) goto done;
    tree[got] = 0;
    w->OlderController = RDCUB_OLD_HOSTING;
    if (!treeFunction(tree, node, service)) goto done;
    w->OlderController = RDCUB_OLD_DISK_PORT;
    if (port > 255) goto done;
    w->OlderController = RDCUB_OLD_ANCESTRY;
    storage = inventoryStorage(data, ports, node, port);
    if (storage == RDCUB_INV_UNKNOWN || !treeFunction(tree, storage, "rdcuas")) goto done;
    /* Node numbers are only valid this boot. Use the PCI identity in the observation. */
    strcpy(o->ControllerId, bdf);
    o->ControllerId[12] = '-';
    {
        unsigned i;
        static const char hex[] = "0123456789ABCDEF";
        DWORD ids = (get32(selected + 16) << 16) | get32(selected + 20);
        for (i = 0; i < 8; ++i) o->ControllerId[13 + i] = hex[(ids >> (28 - i * 4)) & 15];
        o->ControllerId[21] = 0;
    }
    RdcubSha256((const unsigned char *)o->ControllerId, strlen(o->ControllerId), o->PathIdentity);
    o->Controller = type;
    o->Eligible = o->ControllerKnown = o->OwnershipKnown = 1;
    w->OlderController = 0;
done:
    if (tree) HeapFree(heap, 0, tree);
    if (data) HeapFree(heap, 0, data);
    CloseHandle(host);
}

static void observeController(const RDCUB_WINDOWS *w, const char *requested,
                              RDCUB_OBSERVATION *o, CONTROLLER_READ *binding)
{
    static const char *const classes[] = {
        "PCI\\CC_0C0330", "PCI\\CC_0C0320", "PCI\\CC_0C0300", "PCI\\CC_0C0310"
    };
    static const char hex[] = "0123456789ABCDEF";
    char module[MAX_PATH], id[RDCUB_NAME], bdf[] = "0000:00:00.0";
    HMODULE library;
    HDEVINFO set;
    DEV_SET open;
    DEV_ENUM next;
    DEV_PROP property;
    DEV_ID instance;
    DEV_CLOSE close;
    SP_DEVINFO_DATA dev;
    unsigned count = 0, controller = 0, index, type;
    DWORD size, regType, bus, address;
    unsigned char ids[1024];
    if (strlen(w->System) + sizeof("\\SETUPAPI.DLL") > sizeof(module)) return;
    strcpy(module, w->System);
    strcat(module, "\\SETUPAPI.DLL");
    library = LoadLibraryA(module);
    if (!library) return;
    open = (DEV_SET)GetProcAddress(library, "SetupDiGetClassDevsA");
    next = (DEV_ENUM)GetProcAddress(library, "SetupDiEnumDeviceInfo");
    property = (DEV_PROP)GetProcAddress(library, "SetupDiGetDeviceRegistryPropertyA");
    instance = (DEV_ID)GetProcAddress(library, "SetupDiGetDeviceInstanceIdA");
    close = (DEV_CLOSE)GetProcAddress(library, "SetupDiDestroyDeviceInfoList");
    if (!open || !next || !property || !instance || !close) goto done;
    set = open(0, "PCI", 0, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) goto done;
    for (index = 0; index < 1024; ++index) {
        const char *p, *end;
        memset(&dev, 0, sizeof(dev));
        dev.cbSize = sizeof(dev);
        if (!next(set, index, &dev)) {
            if (GetLastError() == ERROR_NO_MORE_ITEMS) {
                o->Eligible = count;
                o->ControllerKnown = controller != 0 && (*requested || count == 1);
                o->Controller = o->ControllerKnown ? controller : 0;
                if (o->ControllerKnown) {
                    RdcubSha256((const unsigned char *)o->ControllerId,
                                strlen(o->ControllerId), o->PathIdentity);
                }
            }
            break;
        }
        if (!property(set, &dev, SPDRP_COMPATIBLEIDS, &regType, ids, sizeof(ids), &size)) {
            if (GetLastError() == ERROR_INVALID_DATA) continue;
            break;
        }
        if (regType != REG_MULTI_SZ || size < 2 || size > sizeof(ids) ||
            ids[size - 1] || ids[size - 2]) break;
        end = (const char *)ids + size;
        type = 0;
        for (p = (const char *)ids; p < end && *p; p += strlen(p) + 1) {
            unsigned i;
            for (i = 0; i < sizeof(classes) / sizeof(classes[0]); ++i)
                if (caseEqual(p, classes[i])) {
                    if (type && type != i + 1) goto closeSet;
                    type = i + 1;
                }
        }
        if (!type || ((w->Family == RDCUB_NTX86 || w->Family == RDCUB_NTX64) &&
                      type != RDCUB_XHCI)) continue;
        ++count;
        /* setupapi.h in WDK 7.1 defines SPDRP_BUSNUMBER and SPDRP_ADDRESS. */
        if (!property(set, &dev, 0x15, &regType, (PBYTE)&bus, sizeof(bus), &size) ||
            regType != REG_DWORD || size != sizeof(bus) || bus > 255 ||
            !property(set, &dev, 0x1c, &regType, (PBYTE)&address, sizeof(address), &size) ||
            regType != REG_DWORD || size != sizeof(address) ||
            HIWORD(address) > 31 || LOWORD(address) > 7) break;
        bdf[5] = hex[bus >> 4];
        bdf[6] = hex[bus & 15];
        bdf[8] = hex[HIWORD(address) >> 4];
        bdf[9] = hex[HIWORD(address) & 15];
        bdf[11] = hex[LOWORD(address)];
        if (*requested && !caseEqual(requested, bdf) && !caseEqual(requested, bdf + 5)) continue;
        if (controller) {
            if (*requested) break;
            continue;
        }
        if (!instance(set, &dev, id, sizeof(id), 0)) break;
        strcpy(o->ControllerId, id);
        controller = type;
        binding->FiltersClear = noDeviceProperty(property, set, &dev, 17) &&
                                noDeviceProperty(property, set, &dev, 18);
        binding->BindingKnown = deviceString(property, set, &dev, 4, binding->Service) &&
                                deviceString(property, set, &dev, 9, binding->Driver);
        if (!property(set, &dev, SPDRP_HARDWAREID, &regType, ids, sizeof(ids), &size) ||
            regType != REG_MULTI_SZ || size > sizeof(ids) ||
            !controllerIds(binding, (const char *)ids, size))
            binding->Count = 0;
    }
closeSet:
    close(set);
done:
    FreeLibrary(library);
}

static void controlSetPath(char *path, unsigned set, const char *tail)
{
    strcpy(path, "SYSTEM\\ControlSet000\\");
    path[17] = (char)('0' + set / 100);
    path[18] = (char)('0' + set / 10 % 10);
    path[19] = (char)('0' + set % 10);
    strcat(path, tail);
}

/* A closed restore can leave a Service property on the controller's
 * Enum instance. The native service and file checks still require absence. */
static int restoredController(const RDCUB_WINDOWS *w, const RDCUB_OBSERVATION *o,
                              const CONTROLLER_READ *binding, const RDCUB_JOURNAL *file)
{
    const RDCUB_PLAN *plan = &file->Plan;
    char current[RDCUB_PATH], next[RDCUB_PATH];
    unsigned i;
    int currentCreated = 0, defaultCreated = 0, imageCreated = 0;
    if (!w->Archive || !w->AlternateBoot || !o->DiskKnown || !o->ControllerKnown ||
        !o->SelectKnown || !o->OwnershipKnown ||
        binding->Driver[0] || !caseEqual(binding->Service, "rdcuxhci") ||
        (w->Family != RDCUB_NTX86 && w->Family != RDCUB_NTX64) ||
        plan->Family != w->Family || plan->Os != o->Os || plan->Width != o->Width ||
        plan->Controller != RDCUB_XHCI || o->Controller != RDCUB_XHCI ||
        plan->Current != o->Current || plan->Default != o->Default ||
        !caseEqual(plan->ControllerId, o->ControllerId) ||
        memcmp(plan->PathIdentity, o->PathIdentity, sizeof(RDCUB_HASH)) ||
        memcmp(plan->Volume, o->Volume, sizeof(RDCUB_HASH)) ||
        memcmp(plan->Disk, o->Disk, sizeof(RDCUB_HASH)))
        return 0;
    controlSetPath(current, o->Current, "Services\\rdcuxhci");
    controlSetPath(next, o->Default, "Services\\rdcuxhci");
    for (i = 0; i < plan->Count; ++i) {
        const RDCUB_OP *op = &plan->Op[i];
        if (!op->New.Present || op->Old.Present) continue;
        if (op->Target.Kind == RDCUB_KEY) {
            currentCreated |= caseEqual(op->Target.Path, current);
            defaultCreated |= caseEqual(op->Target.Path, next);
        } else if (op->Target.Kind == RDCUB_FILE) {
            imageCreated |= caseEqual(op->Target.Path, "SYSTEM32\\DRIVERS\\RDCUXHCI.SYS");
        }
    }
    return currentCreated && defaultCreated && imageCreated;
}

static int registryProof(const RDCUB_WINDOWS *w, const char *proof, const char *key,
                         const char *name, const char *expected, const RDCUB_STATE *state)
{
    char item[RDCUB_PATH + RDCUB_NAME + 2];
    strcpy(item, key);
    if (name) {
        strcat(item, "\\");
        strcat(item, name);
    }
    return proofFailed(w, proof, item, state ? expected : "unreadable", state, name ? RDCUB_VALUE : RDCUB_KEY);
}

static int presenceProof(const RDCUB_WINDOWS *w, const char *proof, const char *key,
                         const char *name, int present)
{
    RDCUB_STATE state;
    if (!registryState(w, key, name, &state))
        return registryProof(w, proof, key, name, 0, 0);
    return !!state.Present == present ||
           registryProof(w, proof, key, name, present ? "expected present" : "expected absent", &state);
}

#define NATIVE_USB_CLASS "{36FC9E60-C465-11CF-8056-444553540000}"

static int stateText(const RDCUB_STATE *s, const char *text)
{
    size_t i, n = strlen(text);
    if (!s->Present || (s->Type != REG_SZ && s->Type != REG_EXPAND_SZ) ||
        s->Size != 2 * (n + 1)) return 0;
    for (i = 0; i <= n; ++i)
        if (fold(get16(s->Bytes + 2 * i)) != fold((unsigned char)text[i])) return 0;
    return 1;
}

static int registryTextProof(const RDCUB_WINDOWS *w, const char *proof, const char *key,
                             const char *name, const char *expected)
{
    RDCUB_STATE state;
    if (!registryState(w, key, name, &state))
        return registryProof(w, proof, key, name, 0, 0);
    return stateText(&state, expected) || registryProof(w, proof, key, name, expected, &state);
}

static int imagePathProof(const RDCUB_WINDOWS *w, const char *proof, const char *key,
                          const char *name, int required)
{
    char image[RDCUB_PATH];
    RDCUB_STATE state;
    if (!registryState(w, key, "ImagePath", &state))
        return registryProof(w, proof, key, "ImagePath", 0, 0);
    if (!state.Present && !required) return 1;
    strcpy(image, "\\SystemRoot\\System32\\drivers\\");
    strcat(image, name);
    strcat(image, ".sys");
    return stateText(&state, image) || stateText(&state, image + strlen("\\SystemRoot\\")) ||
           registryProof(w, proof, key, "ImagePath", image, &state);
}

static const RDCUB_INPUT *sourceRole(const RDCUB_SOURCE *source, unsigned role)
{
    unsigned i;
    for (i = 0; i < source->Count; ++i)
        if (source->Input[i].Role == role) return &source->Input[i];
    return 0;
}

static int verifiedRole(const RDCUB_WINDOWS *w, const RDCUB_SOURCE *source,
                        unsigned role, RDCUB_VIEW *view)
{
    const RDCUB_INPUT *entry = sourceRole(source, role);
    return entry && readInput(w, entry, view);
}

/* Check the names used by the record 0058 retention path and its x86
 * resolver in the same catalog-bound images that will be installed. */
static int hasWide(RDCUB_VIEW view, const char *text)
{
    size_t n = strlen(text) + 1, i, j;
    if (2 * n > view.Size) return 0;
    for (i = 0; i <= view.Size - 2 * n; i += 2) {
        for (j = 0; j < n; ++j)
            if (get16(view.Data + i + 2 * j) != (unsigned char)text[j]) break;
        if (j == n) return 1;
    }
    return 0;
}

/* PE/COFF, Import Directory Table and PE32+ Import Lookup Table. */
static int nativeResolver(RDCUB_VIEW image)
{
    static const char kernel[] = "ntoskrnl.exe", resolver[] = "MmGetSystemRoutineAddress";
    const unsigned char *pe, *opt, *entry, *name;
    unsigned imports, size, offset, lookup;
    if (RdcubSourceMachine(0, RDCUB_XHC, image) != RDCUB_AMD64) return 0;
    pe = imageHeader(image);
    if (get16(pe + 20) < 128) return 0;
    opt = pe + 24;
    if (get32(opt + 108) < 2) return 0;
    imports = get32(opt + 120);
    size = get32(opt + 124);
    if (!imports || size > image.Size || size > (unsigned)-1 - imports) return 0;
    for (offset = 0; offset + 20 <= size; offset += 20) {
        entry = rva(image, pe, imports + offset, 20);
        if (!entry) return 0;
        /* A zero descriptor ends the import directory. */
        if (!get32(entry) && !get32(entry + 4) && !get32(entry + 8) &&
            !get32(entry + 12) && !get32(entry + 16)) break;
        if (!get32(entry + 12)) return 0;
        name = rva(image, pe, get32(entry + 12), sizeof(kernel));
        if (!name || name[sizeof(kernel) - 1] || !caseEqual((const char *)name, kernel))
            continue;
        lookup = get32(entry);
        if (!lookup) lookup = get32(entry + 16);
        while (lookup && lookup <= (unsigned)-1 - 8) {
            entry = rva(image, pe, lookup, 8);
            if (!entry || (!get32(entry) && !get32(entry + 4))) break;
            if (!get32(entry + 4) && get32(entry) <= (unsigned)-1 - 2) {
                name = rva(image, pe, get32(entry) + 2, sizeof(resolver));
                if (name && !memcmp(name, resolver, sizeof(resolver))) return 1;
            }
            lookup += 8;
        }
    }
    return 0;
}

static int retentionMarkers(const RDCUB_WINDOWS *w, const RDCUB_SOURCE *source,
                            unsigned role, const char *file, const char *const *markers)
{
    RDCUB_VIEW image;
    int ok = 1;
    if (!verifiedRole(w, source, role, &image))
        return proofFailed(w, "Retention marker", file, "package image unreadable or changed", 0, 0);
    for (; *markers; ++markers)
        if (!hasWide(image, *markers)) {
            RDCUB_STATE state;
            char item[RDCUB_PATH];
            memset(&state, 0, sizeof(state));
            strcpy(item, file);
            strcat(item, " ");
            strcat(item, *markers);
            proofFailed(w, "Retention marker", item, "required in verified image", &state, 0);
            ok = 0;
        }
    if (w->Family == RDCUB_NTX64 && role == RDCUB_XHC && !nativeResolver(image))
        ok = proofFailed(w, "Retention marker", file, "missing kernel resolver import", 0, 0);
    releaseBlob(0, image);
    return ok;
}

static int nativeRetention(const RDCUB_WINDOWS *w, const RDCUB_SOURCE *source)
{
    static const char *const xhci[] = {
        "\\Registry\\Machine\\SYSTEM\\CurrentControlSet\\Services\\usbstor",
        "IoRegisterShutdownNotification", 0
    };
    static const char *const helper[] = { "\\Device\\RdcuHelper", 0 };
    int ok = retentionMarkers(w, source, RDCUB_XHC, "RDCUXHCI.SYS", xhci);
    if (w->Family != RDCUB_NTX64)
        ok &= retentionMarkers(w, source, RDCUB_HELPER, "RDCUHLPR.SYS", helper);
    return ok;
}

/* Read one literal field from a bounded, already verified INF. The supported
 * recipe has no Includes, Needs or substituted service data in these rows. */
static int infField(RDCUB_VIEW view, const char *sectionName, const char *name,
                    char *value, size_t cap)
{
    char line[1024], *p, *eq;
    int got, inSection = 0, sections = 0, matches = 0;
    value[0] = 0;
    while ((got = nextLine(&view, line, sizeof(line))) > 0) {
        p = strchr(line, ';');
        if (p) *p = 0;
        p = trim(line);
        if (*p == '[') {
            inSection = caseEqual(p, sectionName);
            if (inSection && ++sections > 1) return 0;
        } else if (inSection && (eq = strchr(p, '=')) != 0) {
            *eq++ = 0;
            if (caseEqual(trim(p), name)) {
                eq = trim(eq);
                if (++matches > 1 || !*eq || strlen(eq) >= cap) return 0;
                strcpy(value, eq);
            }
        }
    }
    return got == 0 && sections == 1;
}

static int infIs(RDCUB_VIEW view, const char *sectionName, const char *name,
                 const char *expected)
{
    char value[128];
    return infField(view, sectionName, name, value, sizeof(value)) &&
           caseEqual(value, expected);
}

static int infProof(const RDCUB_WINDOWS *w, const char *proof, RDCUB_VIEW inf,
                    const char *section, const char *name, const char *expected,
                    char value[128])
{
    char item[RDCUB_PATH];
    int read = infField(inf, section, name, value, 128);
    if (read && (!expected || caseEqual(value, expected))) return 1;
    strcpy(item, section);
    strcat(item, " ");
    strcat(item, name);
    return proofFailed(w, proof, item,
                       !read ? "duplicate or invalid field or section" :
                       *value ? value : "absent or empty", 0, 0);
}

static void nativeText(RDCUB_STATE *state, const char *text)
{
    unsigned i;
    memset(state, 0, sizeof(*state));
    if (!*text) return;
    state->Present = RDCUB_PRESENT;
    state->Type = REG_SZ;
    state->Size = (DWORD)(2 * (strlen(text) + 1));
    for (i = 0; text[i]; ++i) state->Bytes[2 * i] = (unsigned char)text[i];
}

static int rdcTemplate(const RDCUB_WINDOWS *w, RDCUB_VIEW inf, const char *sectionName,
                       const char *name, const char *binary, const char *start,
                       RDCUB_SERVICE *service)
{
    static const char proof[] = "INF service recipe";
    char value[128];
    int ok = infProof(w, proof, inf, sectionName, "ServiceType", "1", value);
    ok &= infProof(w, proof, inf, sectionName, "StartType", start, value);
    ok &= infProof(w, proof, inf, sectionName, "ServiceBinary", binary, value);
    ok &= infProof(w, proof, inf, sectionName, "ErrorControl", "1", value);
    ok &= infProof(w, proof, inf, sectionName, "Dependencies", "", value);
    if (!infProof(w, proof, inf, sectionName, "LoadOrderGroup", 0, value)) ok = 0;
    else if (value[0] && !caseEqual(value, "Base"))
        ok = proofFailed(w, proof, sectionName, value, 0, 0);
    if (!ok) return 0;
    strcpy(service->Service, name);
    service->ErrorControl.Present = RDCUB_PRESENT;
    service->ErrorControl.Type = REG_DWORD;
    service->ErrorControl.Size = 4;
    service->ErrorControl.Bytes[0] = 1;
    nativeText(&service->Group, value);
    return 1;
}

/* Normalize spaces only outside quoted OEM fields. Each required row must
 * appear once under the ready option whose catalog was verified. */
static int nativeOem(const RDCUB_WINDOWS *w, RDCUB_VIEW oem, int amd64)
{
    static const char *const rows[] = {
        "driver=d1,rdcuxhci.sys,rdcuxhci", "dll=d1,rdcuhlpr.sys",
        "id=\"PCI\\CC_0C0330\",\"rdcuxhci\"",
        "id=\"USB\\RDCUXHCI_ROOT_HUB\",\"rdcuxhci\"",
        "id=\"USB\\RDCUXHCI_HUB\",\"rdcuxhci\"",
        "id=\"USB\\RDCUXHCI_HUB30\",\"rdcuxhci\""
    };
    static const char *const rows64[] = {
        "driver=d1,rdcuxhci.sys,rdcuxhci", "inf=d1,rdcuxhci.inf", "catalog=d1,rdcuxhci.cat",
        "id=\"PCI\\CC_0C0330\",\"rdcuxhci\"",
        "id=\"USB\\RDCUXHCI_ROOT_HUB\",\"rdcuxhci\"",
        "id=\"USB\\RDCUXHCI_HUB\",\"rdcuxhci\"",
        "id=\"USB\\RDCUXHCI_HUB30\",\"rdcuxhci\"",
        "id=\"USB\\RDCUXHCI_COMPOSITE\",\"rdcuxhci\""
    };
    const char *const *expected = amd64 ? rows64 : rows;
    unsigned files = amd64 ? 3 : 2, count = amd64 ? 8 : 6;
    char line[1024], *p, *to;
    unsigned sectionType = 0, i, seen = 0, sections = 0;
    int got;
    if (amd64 && !infIs(oem, "[Defaults]", "scsi", "RDCUXHCI"))
        return proofFailed(w, "INF/OEM catalog binding", "[Defaults] scsi", "expected RDCUXHCI", 0, 0);
    while ((got = nextLine(&oem, line, sizeof(line))) > 0) {
        int quoted = 0;
        p = strchr(line, ';');
        if (p) *p = 0;
        for (p = to = line; *p; ++p) {
            if (amd64 && *p == '"') quoted = !quoted;
            if (quoted || (*p != ' ' && *p != '\t')) *to++ = *p;
        }
        *to = 0;
        if (line[0] == '[') {
            sectionType = caseEqual(line, "[Files.scsi.RDCUXHCI]") ? 1 :
                          caseEqual(line, "[HardwareIds.scsi.RDCUXHCI]") ? 2 : 0;
            if (amd64 && sectionType && (sections & sectionType))
                return proofFailed(w, "INF/OEM catalog binding", line, "duplicate OEM section", 0, 0);
            sections |= sectionType;
            continue;
        }
        for (i = 0; i < count; ++i) {
            if (sectionType != (i < files ? 1u : 2u) || !caseEqual(line, expected[i])) continue;
            if (seen & (1u << i))
                return proofFailed(w, "INF/OEM catalog binding", expected[i], "duplicate OEM row", 0, 0);
            seen |= 1u << i;
            break;
        }
        if (amd64 && sectionType && line[0] && i == count)
            return proofFailed(w, "INF/OEM catalog binding", "TXTSETUP.OEM", "unexpected OEM row", 0, 0);
    }
    if (got < 0)
        return proofFailed(w, "INF/OEM catalog binding", "TXTSETUP.OEM", "invalid line", 0, 0);
    for (i = 0; i < count; ++i)
        if (!(seen & (1u << i)))
            proofFailed(w, "INF/OEM catalog binding", expected[i], "OEM row absent", 0, 0);
    return seen == (1u << count) - 1;
}

static int amd64Inf(const RDCUB_WINDOWS *w, RDCUB_VIEW inf, RDCUB_SERVICE *service)
{
    static const char *const sections[] = {
        "[Xhci.Dev.NTamd64.Services]", "[RootHub.Dev.NTamd64.Services]",
        "[Hub.Dev.NTamd64.Services]", "[Comp.Dev.NTamd64.Services]"
    };
    unsigned i;
    if (!infIs(inf, "[Version]", "ClassGUID", NATIVE_USB_CLASS) ||
        !infIs(inf, "[Version]", "Provider", "%Provider%") ||
        !infIs(inf, "[Strings]", "Provider", "\"Retro Driver Consortium\"") ||
        !infIs(inf, "[Manufacturer]", "%Mfg%", "XhciModels,NTamd64,NTamd64.6.0") ||
        !infIs(inf, "[XhciModels.NTamd64]", "%XhciDesc%", "Xhci.Dev,PCI\\CC_0C0330") ||
        !infIs(inf, "[XhciModels.NTamd64]", "%RootHubDesc%", "RootHub.Dev,USB\\RDCUXHCI_ROOT_HUB") ||
        !infIs(inf, "[XhciModels.NTamd64]", "%HubDesc%", "Hub.Dev,USB\\RDCUXHCI_HUB") ||
        !infIs(inf, "[XhciModels.NTamd64]", "%Hub30Desc%", "Hub.Dev,USB\\RDCUXHCI_HUB30") ||
        !infIs(inf, "[XhciModels.NTamd64]", "%CompositeDesc%", "Comp.Dev,USB\\RDCUXHCI_COMPOSITE") ||
        !rdcTemplate(w, inf, "[Xhci.AddService]", "rdcuxhci", "%12%\\rdcuxhci.sys", "3", service))
        return 0;
    for (i = 0; i < sizeof(sections) / sizeof(sections[0]); ++i)
        if (!infIs(inf, sections[i], "AddService", "rdcuxhci,0x00000002,Xhci.AddService") ||
            !infIs(inf, sections[i], "Include", "") || !infIs(inf, sections[i], "Needs", ""))
            return 0;
    return 1;
}

static void addCddb(CONTROLLER_READ *r, unsigned kind, const char *id)
{
    RDCUB_CDDB *row = &r->Ids[r->Count++];
    row->Kind = kind;
    strcpy(row->Id, id);
    strcpy(row->Service, kind == RDCUB_CD_DISK ? "USBSTOR" : "rdcuxhci");
    strcpy(row->ClassGuid, NATIVE_USB_CLASS);
}

static int storageBinding(RDCUB_VIEW inf, const char *sectionName)
{
    char add[128], *p, *to;
    if (!infField(inf, sectionName, "AddService", add, sizeof(add))) return 0;
    for (p = to = add; *p; ++p)
        if (*p != ' ' && *p != '\t') *to++ = *p;
    *to = 0;
    return caseEqual(add, "USBSTOR,0x00000002,USBSTOR.AddService") ||
           caseEqual(add, "USBSTOR,0x0002,USBSTOR.AddService") ||
           caseEqual(add, "USBSTOR,2,USBSTOR.AddService");
}

static int storageIds(const RDCUB_WINDOWS *w, RDCUB_VIEW inf, CONTROLLER_READ *r, int amd64)
{
    static const char proof[] = "USBSTOR template";
    static const char *const ids[] = {
        "USB\\Class_08&SubClass_06&Prot_50", "USB\\Class_08&SubClass_05&Prot_50",
        "USB\\Class_08&SubClass_02&Prot_50"
    };
    char line[1024], *p, *eq, *id, value[128];
    unsigned i, seen = 0;
    int got, models = 0, ok;
    ok = infProof(w, proof, inf, "[Version]", "ClassGUID", NATIVE_USB_CLASS, value);
    if (!(storageBinding(inf, "[USBSTOR_BULK.NT.Services]") ||
          (!amd64 && storageBinding(inf, "[USBSTOR_BULK.Services]")))) {
        infField(inf, "[USBSTOR_BULK.NT.Services]", "AddService", value, sizeof(value));
        ok = proofFailed(w, proof, "USBSTOR_BULK AddService",
                         *value ? value : "no recognized AddService row", 0, 0);
    }
    ok &= infProof(w, proof, inf, "[USBSTOR.AddService]", "ServiceType", "1", value);
    ok &= infProof(w, proof, inf, "[USBSTOR.AddService]", "ServiceBinary", "%12%\\USBSTOR.SYS", value);
    if (amd64) {
        ok &= infProof(w, proof, inf, "[Manufacturer]", "%Generic.Mfg%", "Generic,NTamd64", value);
        ok &= infProof(w, proof, inf, "[USBSTOR_BULK.NT.Services]", "Include", "", value);
        ok &= infProof(w, proof, inf, "[USBSTOR_BULK.NT.Services]", "Needs", "", value);
        ok &= infProof(w, proof, inf, "[USBSTOR.AddService]", "StartType", "3", value);
        ok &= infProof(w, proof, inf, "[USBSTOR.AddService]", "ErrorControl", "1", value);
        ok &= infProof(w, proof, inf, "[USBSTOR.AddService]", "Dependencies", "", value);
        ok &= infProof(w, proof, inf, "[USBSTOR.AddService]", "LoadOrderGroup", "", value);
    }
    while ((got = nextLine(&inf, line, sizeof(line))) > 0) {
        p = strchr(line, ';');
        if (p) *p = 0;
        p = trim(line);
        if (*p == '[') {
            /* Windows 2000 uses Microsoft; XP uses Generic for class IDs. */
            models = amd64 ? caseEqual(p, "[Generic.NTamd64]") :
                     caseEqual(p, "[Microsoft]") || caseEqual(p, "[Microsoft.NTx86]") ||
                     caseEqual(p, "[Generic]") || caseEqual(p, "[Generic.NTx86]");
            continue;
        }
        if (!models || !(eq = strchr(p, '=')) || !(id = strchr(eq, ','))) continue;
        *id++ = 0;
        if (!caseEqual(trim(eq + 1), "USBSTOR_BULK") &&
            !caseEqual(trim(eq + 1), "USBSTOR_BULK.NT")) continue;
        for (i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
            if (caseEqual(trim(id), ids[i])) seen |= 1u << i;
    }
    if (got < 0)
        return proofFailed(w, proof, "USBSTOR.INF", "invalid model line", 0, 0);
    if (!(seen & 1))
        return proofFailed(w, proof, ids[0], "no matching bulk-only model row", 0, 0);
    if (!ok) return 0;
    for (i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
        if (seen & (1u << i)) addCddb(r, RDCUB_CD_DISK, ids[i]);
    return 1;
}

static int sameInstalledDriver(const RDCUB_WINDOWS *w, const RDCUB_SOURCE *source,
                               unsigned role, const char *path, int owned)
{
    RDCUB_TARGET t;
    RDCUB_STATE s;
    int noHelper = w->Family == RDCUB_NTX64 && role == RDCUB_HELPER;
    const RDCUB_INPUT *input = sourceRole(source, role);
    memset(&t, 0, sizeof(t));
    t.Kind = RDCUB_FILE;
    strcpy(t.Path, path);
    if (!input && !noHelper)
        return proofFailed(w, "File ownership", path, "no verified package image", 0, 0);
    if (!RdcubReadTarget(w, &t, &s)) {
        if (w->NativeReadFailed) *w->NativeReadFailed = 1;
        return proofFailed(w, "File ownership", path, "unreadable", 0, 0);
    }
    if (noHelper)
        return (!owned && !s.Present) ||
               proofFailed(w, "File ownership", path, "no native amd64 helper", &s, 1);
    return (s.Present ? owned && s.Size == input->Size &&
            !memcmp(s.Bytes, input->Actual, sizeof(RDCUB_HASH)) : !owned) ||
           proofFailed(w, "File ownership", path, owned ? "expected the verified image" :
                       "no owned service for this file", &s, 1);
}

static int registryDwordProof(const RDCUB_WINDOWS *w, const char *proof, const char *key,
                              const char *name, RDCUB_STATE *state)
{
    if (!registryState(w, key, name, state))
        return registryProof(w, proof, key, name, 0, 0);
    return (state->Present && state->Type == REG_DWORD && state->Size == 4 &&
            get32(state->Bytes) == 1) ||
           registryProof(w, proof, key, name, "expected DWORD 1", state);
}

static int serviceOwnership(const RDCUB_WINDOWS *w, unsigned set, const char *name,
                            int installed, int *owned)
{
    char key[RDCUB_PATH], tail[RDCUB_NAME + 10];
    RDCUB_STATE state;
    int ok = 1;
    strcpy(tail, "Services\\");
    strcat(tail, name);
    controlSetPath(key, set, tail);
    *owned = -1;
    if (!registryState(w, key, 0, &state))
        return registryProof(w, "Service ownership", key, 0, 0, 0);
    *owned = w->Committed && !installed &&
             (w->Family != RDCUB_NTX64 || caseEqual(name, "rdcuxhci")) ?
             !!state.Present : installed;
    if (!!state.Present != *owned)
        return registryProof(w, "Service ownership", key, 0,
                             *owned ? "expected installed service" : "no owned controller binding", &state);
    if (*owned) {
        ok = imagePathProof(w, "Service ownership", key, name, 1);
        if (w->Family == RDCUB_NTX64)
            ok &= registryDwordProof(w, "Service ownership", key, "Type", &state);
        ok &= presenceProof(w, "Service ownership", key, "DependOnService", 0);
        ok &= presenceProof(w, "Service ownership", key, "DependOnGroup", 0);
    }
    return ok;
}

static int boundInf(const RDCUB_WINDOWS *w, const CONTROLLER_READ *binding, unsigned set,
                    int *missingInf)
{
    static const char proof[] = "Installed INF binding";
    char key[RDCUB_PATH], driver[RDCUB_NAME], relative[RDCUB_PATH], value[128];
    char path[MAX_PATH];
    const char *suffix;
    RDCUB_STATE state;
    RDCUB_SERVICE service;
    RDCUB_VIEW inf;
    unsigned i;
    int ok;
    if (!casePrefix(NATIVE_USB_CLASS "\\", binding->Driver) ||
        strlen(binding->Driver) != sizeof(NATIVE_USB_CLASS) + 4)
        return proofFailed(w, proof, "controller Driver", binding->Driver, 0, 0);
    for (i = sizeof(NATIVE_USB_CLASS); binding->Driver[i]; ++i)
        if (binding->Driver[i] < '0' || binding->Driver[i] > '9')
            return proofFailed(w, proof, "controller Driver", binding->Driver, 0, 0);
    controlSetPath(key, set, "Control\\Class\\");
    strcat(key, binding->Driver);
    if (!registryState(w, key, "InfPath", &state))
        return registryProof(w, proof, key, "InfPath", 0, 0);
    if (!state.Present) {
        *missingInf = 1;
        if (w->Committed) return 0;
    }
    if (!state.Present || state.Type != REG_SZ || state.Size < 4 ||
        state.Size > 2 * sizeof(driver) || state.Size % 2)
        return registryProof(w, proof, key, "InfPath", "expected oem<number>.inf", &state);
    for (i = 0; i < state.Size / 2; ++i) {
        unsigned c = get16(state.Bytes + 2 * i);
        if ((!c && i + 1 != state.Size / 2) || c > 126)
            return registryProof(w, proof, key, "InfPath", "invalid string", &state);
        driver[i] = (char)c;
    }
    suffix = driver[i - 1] || !casePrefix("oem", driver) ? "" : decimalEnd(driver + 3);
    if (suffix == driver + 3 || !caseEqual(suffix, ".inf"))
        return registryProof(w, proof, key, "InfPath", "expected oem<number>.inf", &state);
    strcpy(relative, "INF\\");
    strcat(relative, driver);
    if (!readBlob(w->Windows, relative, RDCUB_MAX_IMAGE, &inf)) {
        if (w->NativeReadFailed &&
            (!installedPath(w, relative, path) ||
             GetFileAttributesA(path) != (DWORD)-1 || !absent(GetLastError())))
            *w->NativeReadFailed = 1;
        return proofFailed(w, proof, relative, "missing or unreadable", 0, 0);
    }
    memset(&service, 0, sizeof(service));
    if (w->Family == RDCUB_NTX64) {
        ok = amd64Inf(w, inf, &service);
    } else {
        ok = infProof(w, proof, inf, "[Version]", "ClassGUID", NATIVE_USB_CLASS, value);
        ok &= infProof(w, proof, inf, "[Version]", "Provider", "%Provider%", value);
        ok &= infProof(w, proof, inf, "[Strings]", "Provider", "\"Retro Driver Consortium\"", value);
        ok &= infProof(w, proof, inf, "[Xhci.AddService]", "ServiceBinary", "%12%\\rdcuxhci.sys", value);
    }
    releaseBlob(0, inf);
    return ok;
}

static int nativeRoots(const RDCUB_WINDOWS *w, unsigned set)
{
    char path[RDCUB_PATH];
    int ok;
    controlSetPath(path, set, "Services");
    ok = presenceProof(w, "Control set", path, 0, 1);
    controlSetPath(path, set, "Control\\CriticalDeviceDatabase");
    return ok & presenceProof(w, "Control set", path, 0, 1);
}

static int noClassFilters(const RDCUB_WINDOWS *w, unsigned set)
{
    char key[RDCUB_PATH];
    int ok;
    controlSetPath(key, set, "Control\\Class\\" NATIVE_USB_CLASS);
    ok = presenceProof(w, "Service ownership", key, "UpperFilters", 0);
    return ok & presenceProof(w, "Service ownership", key, "LowerFilters", 0);
}

static int cddbOwnership(const RDCUB_WINDOWS *w, unsigned set, const CONTROLLER_READ *r)
{
    char key[RDCUB_PATH], id[RDCUB_NAME];
    RDCUB_STATE s;
    unsigned i;
    int ok = 1;
    for (i = 0; i < r->Count; ++i) {
        const RDCUB_CDDB *row = &r->Ids[i];
        if (!RdcubCddbId(row->Id, id)) {
            ok = proofFailed(w, "Control set", row->Id, "invalid critical-device ID", 0, 0);
            continue;
        }
        controlSetPath(key, set, "Control\\CriticalDeviceDatabase\\");
        strcat(key, id);
        if (!registryState(w, key, 0, &s)) {
            ok = registryProof(w, "Control set", key, 0, 0, 0);
        } else if (s.Present) {
            ok &= registryTextProof(w, "Control set", key, "Service", row->Service);
            ok &= registryTextProof(w, "Control set", key, "ClassGUID", row->ClassGuid);
        }
    }
    return ok;
}

static int storageValue(const RDCUB_WINDOWS *w, const char *key, const char *name,
                        int kind, RDCUB_STATE *state)
{
    static const char proof[] = "USBSTOR template";
    if (!registryState(w, key, name, state))
        return registryProof(w, proof, key, name, 0, 0);
    if (kind == REG_DWORD) {
        unsigned max = caseEqual(name, "Type") ? 1 : 3;
        if (state->Present && state->Type == REG_DWORD && state->Size == 4 &&
            get32(state->Bytes) <= max && (max != 1 || get32(state->Bytes) == 1)) return 1;
        return registryProof(w, proof, key, name, max == 1 ? "expected driver Type 1" :
                             "expected ErrorControl 0 to 3", state);
    }
    if (!state->Present) return 1;
    if (kind == REG_SZ && state->Type == REG_SZ && state->Size >= 4 &&
        state->Size <= sizeof(state->Bytes) && !(state->Size % 2)) {
        unsigned i;
        for (i = 0; i + 2 < state->Size; i += 2) {
            unsigned c = get16(state->Bytes + i);
            if (c < 32 || c >= 127) break;
        }
        if (i + 2 == state->Size && !get16(state->Bytes + i)) return 1;
    }
    return registryProof(w, proof, key, name, kind == REG_SZ ? "expected a string" :
                         "expected no service dependencies", state);
}

static int serviceTemplate(const RDCUB_WINDOWS *w, unsigned set, RDCUB_SERVICE *service)
{
    static const char proof[] = "USBSTOR template";
    char key[RDCUB_PATH];
    RDCUB_STATE state;
    int ok;
    controlSetPath(key, set, "Services\\USBSTOR");
    strcpy(service->Service, "USBSTOR");
    if (!registryState(w, key, 0, &state))
        return registryProof(w, proof, key, 0, 0, 0);
    if (!state.Present && w->Family == RDCUB_NTX64) {
        /* The installed INF was checked before using its service template. */
        service->ErrorControl.Present = RDCUB_PRESENT;
        service->ErrorControl.Type = REG_DWORD;
        service->ErrorControl.Size = 4;
        service->ErrorControl.Bytes[0] = 1;
        return 1;
    }
    if (!state.Present)
        return registryProof(w, proof, key, 0,
            "Windows has not installed its USB mass-storage service. Connect a USB mass-storage "
            "device to a controller Windows already supports. Let Windows install its USB storage "
            "driver and use matching Windows media if prompted", &state);
    ok = storageValue(w, key, "Type", REG_DWORD, &state);
    ok &= storageValue(w, key, "Group", REG_SZ, &service->Group);
    ok &= storageValue(w, key, "DependOnService", REG_MULTI_SZ, &service->Dependencies);
    if (w->Family == RDCUB_NTX64) {
        ok &= registryDwordProof(w, proof, key, "ErrorControl", &service->ErrorControl);
    } else {
        ok &= storageValue(w, key, "ErrorControl", REG_DWORD, &service->ErrorControl);
    }
    ok &= imagePathProof(w, proof, key, "USBSTOR", 0);
    ok &= presenceProof(w, proof, key, "DependOnGroup", 0);
    return ok;
}

static void proofDword(unsigned char *bytes, DWORD value)
{
    unsigned i;
    for (i = 0; i < 4; ++i) bytes[i] = (unsigned char)(value >> (8 * i));
}

static void dependencyReadFailure(const RDCUB_WINDOWS *w, const char *file)
{
    char path[MAX_PATH], *leaf;
    WIN32_FIND_DATAA data;
    HANDLE find;
    RDCUB_STATE state;
    if (installedPath(w, file, path)) {
        leaf = strrchr(path, '\\');
        *leaf = 0;
        if (directoryChain(path, 0)) {
            *leaf = '\\';
            find = FindFirstFileA(path, &data);
            if (find != INVALID_HANDLE_VALUE) {
                FindClose(find);
                memset(&state, 0, sizeof(state));
                state.Present = RDCUB_PRESENT;
                state.Type = REG_BINARY;
                state.Size = 12;
                proofDword(state.Bytes, data.dwFileAttributes);
                proofDword(state.Bytes + 4, data.nFileSizeLow);
                proofDword(state.Bytes + 8, data.nFileSizeHigh);
                proofFailed(w, "Dependency", file,
                            "file unreadable or unsafe; attributes, size low and high in hex bytes", &state, 0);
                return;
            }
            if (absent(GetLastError())) {
                proofFailed(w, "Dependency", file, "file missing", 0, 0);
                return;
            }
        }
    }
    proofFailed(w, "Dependency", file, "file unreadable or unsafe; metadata unavailable", 0, 0);
}

static int nativeDependencies(const RDCUB_WINDOWS *w, RDCUB_OBSERVATION *o,
                              RDCUB_SERVICE *storage)
{
    static const char *const files[] = {
        RDCUB_NT_DEPENDENCIES("SYSTEM32\\DRIVERS\\")
    };
    static RDCUB_SERVICE other;
    RDCUB_VIEW view;
    unsigned i;
    unsigned current = o->Current, next = o->Default;
    int amd64 = w->Family == RDCUB_NTX64, ok = 0;
    if (amd64)
        o->NativeFailure = "USBSTOR service settings in the selected control sets are invalid or differ.";
    if (current && current <= 999 && next && next <= 999) {
        ok = serviceTemplate(w, current, storage);
        if (next != current) {
            char key[RDCUB_PATH];
            static const char proof[] = "USBSTOR template";
            memset(&other, 0, sizeof(other));
            if (!serviceTemplate(w, next, &other)) ok = 0;
            else if (ok) {
                controlSetPath(key, next, "Services\\USBSTOR");
                if (memcmp(&storage->Group, &other.Group, sizeof(other.Group)))
                    ok = registryProof(w, proof, key, "Group", "differs from the current set", &other.Group);
                if (memcmp(&storage->ErrorControl, &other.ErrorControl, sizeof(other.ErrorControl)))
                    ok = registryProof(w, proof, key, "ErrorControl", "differs from the current set",
                                       &other.ErrorControl);
            }
        }
    }
    for (i = 0; i < sizeof(files) / sizeof(files[0]); ++i) {
        if (amd64 && ok) {
            o->NativeFile = files[i];
            o->NativeFailure = "Cannot read the installed boot dependency.";
        }
        if (readBlob(w->Windows, files[i], RDCUB_MAX_IMAGE, &view)) {
            if (RdcubSourceMachine(0, RDCUB_XHC, view) != (amd64 ? RDCUB_AMD64 : RDCUB_X86)) {
                const unsigned char *header = imageHeader(view);
                const unsigned char *optional = peOptional(view, header);
                RDCUB_STATE state;
                memset(&state, 0, sizeof(state));
                state.Present = RDCUB_PRESENT;
                state.Type = REG_BINARY;
                state.Size = 6;
                if (optional) {
                    memcpy(state.Bytes, header + 4, 2);
                    memcpy(state.Bytes + 2, optional, 2);
                    memcpy(state.Bytes + 4, optional + 68, 2);
                }
                if (amd64 && ok)
                    o->NativeFailure = "The installed boot dependency has an invalid image or the wrong architecture.";
                ok = proofFailed(w, "Dependency", files[i],
                                 optional ? (amd64 ? "expected a native amd64 driver; PE machine, magic and subsystem in hex bytes" :
                                             "expected a native x86 driver; PE machine, magic and subsystem in hex bytes") :
                                 "missing or invalid PE headers", optional ? &state : 0, 0);
            }
            releaseBlob(0, view);
        } else {
            dependencyReadFailure(w, files[i]);
            ok = 0;
        }
    }
    if (ok) o->NativeFile = 0;
    return ok;
}

static void reportNativeTarget(const RDCUB_WINDOWS *w, const RDCUB_OBSERVATION *o,
                               const char *requested)
{
    if (!o->DiskKnown)
        proofFailed(w, "Boot disk", o->DiskId[0] ? o->DiskId : "system volume",
                    "disk identity unavailable", 0, 0);
    if (!o->ControllerKnown) {
        RDCUB_STATE state;
        memset(&state, 0, sizeof(state));
        state.Present = RDCUB_PRESENT;
        state.Type = REG_DWORD;
        state.Size = 4;
        proofDword(state.Bytes, o->Eligible);
        proofFailed(w, "Controller selection", *requested ? requested : "PCI xHCI controller",
                    o->Eligible > 1 && !o->Explicit ? "select a controller; eligible count in hex bytes" :
                    "controller identity unavailable; eligible count in hex bytes", &state, 0);
    }
}

static void readNative(const RDCUB_WINDOWS *w, RDCUB_OBSERVATION *o,
                           RDCUB_SOURCE *source, CONTROLLER_READ *binding)
{
    static RDCUB_SERVICE services[3];
    RDCUB_VIEW inf, oem;
    RDCUB_HASH evidence[5];
    unsigned i, sets[2], storage;
    int owned = 0, ok = 1, idsReady, missingInf = 0;
    int selectable, roots = 1, foreignBinding = 0, foreignServices = 0, foreignCddb = 0;
    char value[128];
    int amd64 = w->Family == RDCUB_NTX64;
    if (!amd64 && w->Family != RDCUB_NTX86) return;
    storage = amd64 ? 1 : 2;
    if (o->ControllerKnown && !o->OwnershipKnown)
        proofFailed(w, "Service ownership", o->ControllerId,
                    !binding->BindingKnown ? "binding unreadable" : "device filters present or unreadable", 0, 0);

    sets[0] = o->Current;
    sets[1] = o->Default;
    selectable = o->SelectKnown && sets[0] && sets[0] <= 999 && sets[1] && sets[1] <= 999;
    if (amd64 && (!o->ControllerKnown || !o->DiskKnown || !o->OwnershipKnown || !selectable))
        return;
    if (o->ControllerKnown && o->SelectKnown && sets[0] && sets[0] <= 999) {
        owned = caseEqual(binding->Service, "rdcuxhci") && binding->Driver[0] &&
            boundInf(w, binding, sets[0], &missingInf);
        /* CDDB can bind the recorded service without installing an OEM INF. */
        if (!owned && (binding->Service[0] || binding->Driver[0]) &&
            !(w->Committed && caseEqual(binding->Service, "rdcuxhci") &&
              (!binding->Driver[0] || missingInf))) {
            proofFailed(w, "Service ownership", "controller Service",
                        binding->Service[0] ? binding->Service : "absent", 0, 0);
            proofFailed(w, "Installed INF binding", "controller Driver",
                        binding->Driver[0] ? binding->Driver : "absent", 0, 0);
            foreignBinding = 1;
            if (amd64) {
                o->NativeFailure = "The installed xHCI binding conflicts with the package.";
                o->Foreign = 1;
                return;
            }
        }
        for (i = 0; i < 2; ++i) {
            int xhci, helper, ownership;
            if (!sets[i] || sets[i] > 999 || (i && sets[i] == sets[0])) continue;
            roots &= nativeRoots(w, sets[i]);
            ownership = noClassFilters(w, sets[i]);
            ownership &= serviceOwnership(w, sets[i], "rdcuxhci", owned, &xhci);
            ownership &= serviceOwnership(w, sets[i], "rdcuhlpr", owned && !amd64, &helper);
            if (xhci >= 0)
                ownership &= sameInstalledDriver(w, source, RDCUB_XHC, "SYSTEM32\\DRIVERS\\RDCUXHCI.SYS", xhci);
            if (helper >= 0)
                ownership &= sameInstalledDriver(w, source, RDCUB_HELPER, "SYSTEM32\\DRIVERS\\RDCUHLPR.SYS", helper);
            if (!ownership) foreignServices = 1;
        }
    }
    if (amd64) {
        if (!roots) {
            o->NativeFailure = "The Services or CriticalDeviceDatabase key is missing in a selected control set.";
            return;
        }
        if (foreignServices) {
            o->NativeFailure = "An installed xHCI or helper service, driver file, or USB class filter conflicts with the package.";
            o->Foreign = 1;
            return;
        }
        o->NativeFailure = "Cannot verify the packaged xHCI INF or controller IDs.";
    }
    memset(services, 0, sizeof(services));
    if (!binding->Count)
        ok = proofFailed(w, "Controller binding", "controller hardware IDs", "no verified IDs", 0, 0);
    if (verifiedRole(w, source, RDCUB_INF, &inf)) {
        if (amd64) {
            if (!amd64Inf(w, inf, &services[0]))
                ok = proofFailed(w, "INF/OEM catalog binding", "RDCUXHCI.INF", "invalid amd64 recipe", 0, 0);
        } else {
            ok &= infProof(w, "INF/OEM catalog binding", inf, "[Version]", "ClassGUID", NATIVE_USB_CLASS, value);
            ok &= rdcTemplate(w, inf, "[Xhci.AddService]", "rdcuxhci", "%12%\\rdcuxhci.sys", "3", &services[0]);
            ok &= rdcTemplate(w, inf, "[XhciHlpr.AddService]", "rdcuhlpr", "%12%\\rdcuhlpr.sys", "0", &services[1]);
        }
        releaseBlob(0, inf);
    } else ok = proofFailed(w, "INF/OEM catalog binding", "RDCUXHCI.INF", "unreadable or changed", 0, 0);
    if (amd64) {
        if (!ok) return;
        o->NativeFailure = "Cannot verify the packaged TXTSETUP.OEM boot recipe.";
    }
    if (verifiedRole(w, source, RDCUB_OEM, &oem)) {
        ok &= nativeOem(w, oem, amd64);
        releaseBlob(0, oem);
    } else ok = proofFailed(w, "INF/OEM catalog binding", "TXTSETUP.OEM", "unreadable or changed", 0, 0);
    if (amd64) {
        if (!ok) return;
        o->NativeFailure = "Cannot verify USBSTOR retention support in the packaged drivers.";
    }
    ok &= nativeRetention(w, source);
    if (amd64 && !ok) return;
    if (!amd64) ok &= nativeDependencies(w, o, &services[storage]);

    for (i = 0; i < binding->Count; ++i) {
        strcpy(binding->Ids[i].Service, "rdcuxhci");
        strcpy(binding->Ids[i].ClassGuid, NATIVE_USB_CLASS);
    }
    addCddb(binding, RDCUB_CD_ROOT, "USB\\RDCUXHCI_ROOT_HUB");
    addCddb(binding, RDCUB_CD_HUB, "USB\\RDCUXHCI_HUB");
    addCddb(binding, RDCUB_CD_HUB, "USB\\RDCUXHCI_HUB30");
    idsReady = 0;
    if (amd64) o->NativeFailure = "Cannot read the installed USBSTOR.INF.";
    if (readBlob(w->Windows, "INF\\USBSTOR.INF", RDCUB_MAX_IMAGE, &inf)) {
        if (amd64)
            o->NativeFailure = "The installed USBSTOR.INF does not match the boot recipe for this architecture.";
        idsReady = storageIds(w, inf, binding, amd64);
        RdcubSha256(inf.Data, inf.Size, evidence[3]);
        releaseBlob(0, inf);
    } else proofFailed(w, "USBSTOR template", "INF\\USBSTOR.INF", "missing or unreadable", 0, 0);
    if (amd64 && idsReady) ok &= nativeDependencies(w, o, &services[storage]);
    for (i = 0; i < 2; ++i)
        if (sets[i] && sets[i] <= 999 && (!i || sets[i] != sets[0]) &&
            !cddbOwnership(w, sets[i], binding)) foreignCddb = 1;
    if (!o->ControllerKnown || !o->DiskKnown || !o->OwnershipKnown || !selectable) return;
    /* Binding and service ownership preceded the recipe; CDDB followed it. */
    if (foreignBinding || (roots && foreignServices)) o->Foreign = 1;
    if (!roots || !ok || !idsReady || o->Foreign) return;
    if (foreignCddb) {
        if (amd64) o->NativeFailure = "A CriticalDeviceDatabase entry conflicts with the boot recipe.";
        o->Foreign = 1;
        return;
    }

    memcpy(evidence[0], o->Volume, sizeof(RDCUB_HASH));
    memcpy(evidence[1], o->Disk, sizeof(RDCUB_HASH));
    memcpy(evidence[2], o->PathIdentity, sizeof(RDCUB_HASH));
    RdcubSha256((const unsigned char *)binding->Driver, owned ? strlen(binding->Driver) : 0, evidence[4]);
    RdcubSha256((const unsigned char *)evidence, sizeof(evidence), o->Evidence);
    o->Services = services;
    o->ServiceCount = storage + 1;
    o->Ids = binding->Ids;
    o->IdCount = binding->Count;
    /* Record 0058's x86 resolver uses the helper at boot start.
     * The amd64 image imports the kernel resolver directly. */
    source->Proof |= RDCUB_DEPENDENCIES | RDCUB_RETENTION;
    o->NativeFailure = 0;
}

static void observeNative(const RDCUB_WINDOWS *w, RDCUB_OBSERVATION *o,
                           RDCUB_SOURCE *source, CONTROLLER_READ *binding)
{
    int readFailed = 0;
    RDCUB_WINDOWS reader = *w;
    if (w->Family == RDCUB_NTX64) reader.NativeReadFailed = &readFailed;
    readNative(&reader, o, source, binding);
    if (readFailed) {
        o->Foreign = 0;
        o->NativeFailure = "Cannot read an installed boot service, binding, filter, or driver file.";
    }
}

static int hostedServicesClear(const RDCUB_WINDOWS *w, unsigned set)
{
    char path[RDCUB_PATH];
    RDCUB_STATE state;
    controlSetPath(path, set, "Services\\WDMHOST");
    if (!registryState(w, path, 0, &state) || state.Present) return 0;
    controlSetPath(path, set, "Services\\rdcuboot");
    return registryState(w, path, 0, &state) && !state.Present;
}

static int hostedFilesOwned(const RDCUB_WINDOWS *w, const RDCUB_SOURCE *source)
{
    static const char *const names[] = {
        "rdcuxhci.sys", "rdcuehci.sys", "rdcuhdu.sys", "hidclass.sys", "rdcumsc.sys", "rdcuser.sys"
    };
    unsigned i;
    for (i = 0; i < source->Count; ++i) {
        const RDCUB_INPUT *input = &source->Input[i];
        RDCUB_TARGET t;
        RDCUB_STATE state;
        const char *name;
        if (input->Role == RDCUB_PROVIDER) name = "rdcuboot.sys";
        else if (input->Role == RDCUB_HOST) name = "wdmhost.sys";
        else if (input->Role >= RDCUB_R_XHC && input->Role <= RDCUB_R_SER)
            name = names[input->Role - RDCUB_R_XHC];
        else continue;
        memset(&t, 0, sizeof(t));
        t.Kind = RDCUB_FILE;
        strcpy(t.Path, "SYSTEM32\\DRIVERS\\");
        strcat(t.Path, name);
        if (!RdcubReadTarget(w, &t, &state) ||
            (state.Present && (state.Size != input->Size ||
             memcmp(state.Bytes, input->Actual, sizeof(RDCUB_HASH))))) return 0;
    }
    return 1;
}

static void observeHosted(const RDCUB_WINDOWS *w, RDCUB_OBSERVATION *o,
                           RDCUB_SOURCE *source)
{
    static RDCUB_ROW rows[RDCUB_MAX_ROWS];
    RDCUB_VIEW view;
    unsigned i;
    if (!hostedFilesOwned(w, source) ||
        (!w->Committed && o->SelectKnown && o->Current && o->Current <= 999 &&
         o->Default && o->Default <= 999 &&
         (!hostedServicesClear(w, o->Current) || !hostedServicesClear(w, o->Default))))
        o->Foreign = 1;
    for (i = 0; i < source->Count; ++i)
        if (source->Input[i].Role == RDCUB_R_KEYS) {
            if (readInput(w, &source->Input[i], &view)) {
                if (RdcubHostedRows(view, rows, RDCUB_MAX_ROWS, &o->RowCount)) o->Rows = rows;
                releaseBlob(0, view);
            }
            break;
        }
#ifdef RDCUB_HOST_SHA256
    if (o->RowCount && o->DiskKnown && o->ControllerKnown) {
        RDCUB_HASH pinned;
        if (decodeHash(RDCUB_HOST_SHA256, pinned))
            for (i = 0; i < source->Count; ++i)
                if (source->Input[i].Role == RDCUB_HOST &&
                    !memcmp(source->Input[i].Actual, pinned, sizeof(pinned)))
                    source->Proof |= RDCUB_HOST_CONTRACT;
        if (source->Proof & RDCUB_HOST_CONTRACT)
            RdcubSha256((const unsigned char *)o->ControllerId, strlen(o->ControllerId), o->Evidence);
    }
#endif
}

#ifdef RDCUB_FRONT_W9X
static void observe9xDisk(RDCUB_WINDOWS *w, RDCUB_OBSERVATION *o)
{
    static BDK_PATH chain;
    HMODULE cm;
    char module[MAX_PATH];
    unsigned i;
    if (strlen(w->System) + sizeof("\\CFGMGR32.DLL") > sizeof(module)) return;
    strcpy(module, w->System);
    strcat(module, "\\CFGMGR32.DLL");
    cm = LoadLibraryA(module);
    if (!cm) return;
    inst_bdk_read_module(cm, w->Windows[0], &chain, 0);
    FreeLibrary(cm);
    if (chain.State != BDK_PRESENT || !chain.Count || strlen(chain.Ids[0]) >= RDCUB_NAME) return;
    strcpy(o->DiskId, chain.Ids[0]);
    RdcubSha256((const unsigned char *)o->DiskId, strlen(o->DiskId), o->Disk);
    o->DiskKnown = 1;
    /* ESDI is the 9x protected-mode IDE enumerator. A readable chain
     * from that disk with no USB ancestry establishes an alternate path. */
    for (i = 0; i < chain.Count; ++i)
        if (casePrefix("USB\\", chain.Ids[i]) || casePrefix("USBSTOR\\", chain.Ids[i]) ||
            casePrefix("RDCUMS\\", chain.Ids[i])) {
            o->UpgradeGuard = 1;
            return;
        }
    w->AlternateBoot = casePrefix("ESDI\\", o->DiskId);
}

static int file9x(const RDCUB_WINDOWS *w, const char *path, RDCUB_STATE *state)
{
    RDCUB_TARGET target;
    char full[MAX_PATH];
    memset(state, 0, sizeof(*state));
    if (strlen(w->Windows) + strlen(path) + 2 > sizeof(full)) return 0;
    strcpy(full, w->Windows);
    strcat(full, "\\");
    strcat(full, path);
    if (GetFileAttributesA(full) == (DWORD)-1) return absent(GetLastError());
    memset(&target, 0, sizeof(target));
    target.Kind = RDCUB_FILE;
    strcpy(target.Path, path);
    return RdcubReadTarget(w, &target, state);
}

static int text9x(const RDCUB_WINDOWS *w, const char *key, const char *name,
                  char *out, size_t cap)
{
    RDCUB_STATE state;
    *out = 0;
    if (!registryState(w, key, name, &state)) return NUSB_RD_UNREAD;
    if (!state.Present) return NUSB_RD_NOT;
    if (state.Type != REG_SZ || !state.Size || state.Size > cap ||
        memchr(state.Bytes, 0, state.Size) != state.Bytes + state.Size - 1)
        return NUSB_RD_UNREAD;
    memcpy(out, state.Bytes, state.Size);
    return NUSB_RD_READ;
}

static int bound9x(const RDCUB_WINDOWS *w, const char *key, const char *name,
                   const char *expected)
{
    char value[RDCUB_PATH];
    return text9x(w, key, name, value, sizeof(value)) == NUSB_RD_READ &&
           caseEqual(value, expected);
}

static int contains9x(RDCUB_VIEW view, const char *text, size_t bytes)
{
    size_t i;
    if (bytes > view.Size) return 0;
    for (i = 0; i <= view.Size - bytes; ++i)
        if (!memcmp(view.Data + i, text, bytes)) return 1;
    return 0;
}

/* LE name tables (scripts/check-imports.ps1): Pascal name, then ordinal.
 * The first entry is the module name or description, with ordinal zero. */
static int ownNames9x(const unsigned char *p, unsigned size, const char *module)
{
    static const char ddb[] = "_RDCUMSBV_DDB";
    unsigned len;
    if (!p || !size || !(len = *p++) || len + 3 > size || get16(p + len) ||
        (module && (strlen(module) != len || memcmp(p, module, len)))) return 0;
    p += len + 2;
    size -= len + 3;
    if (module) return size && !*p;
    return size && (len = *p++) == sizeof(ddb) - 1 && len + 3 < size &&
        !memcmp(p, ddb, len) && get16(p + len) == 1 && !p[len + 2];
}

static int ownPackage9x(const RDCUB_WINDOWS *w, const RDCUB_SOURCE *source)
{
    static const char body[] = "unknown edge";
    RDCUB_VIEW view;
    const unsigned char *header;
    unsigned off, resident, entry, nonresident, size;
    int ok = 0;
    if (!source || !verifiedRole(w, source, RDCUB_VXD, &view)) return 0;
    header = imageHeader(view);
    off = header ? (unsigned)(header - view.Data) : 0;
    if (header && at(view, off, 0x90) && RdcubSourceMachine(0, RDCUB_VXD, view) == RDCUB_X86 &&
        !header[2] && !header[3] && get32(header + 0x74) == 0) {
        resident = get32(header + 0x58);
        entry = get32(header + 0x5c);
        nonresident = get32(header + 0x88);
        size = get32(header + 0x8c);
        ok = resident >= 0x90 && resident < entry && entry <= view.Size - off &&
            ownNames9x(at(view, off + resident, entry - resident), entry - resident,
                       "RDCUMSBV") &&
            ownNames9x(at(view, nonresident, size), size, 0) &&
            contains9x(view, body, sizeof(body));
    }
    releaseBlob(0, view);
    return ok;
}

/* All static loads are under the same 9x services root. A different
 * key can name the same image even when the canonical key is absent. */
static int staticAliases9x(const RDCUB_WINDOWS *w, int *foreign)
{
    static const char root[] = "System\\CurrentControlSet\\Services\\VxD";
    HKEY key;
    LONG status;
    DWORD index;
    *foreign = 0;
    status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, root, 0, KEY_READ, &key);
    if (status != ERROR_SUCCESS) return absent((DWORD)status);
    for (index = 0; ; ++index) {
        char name[256];
        unsigned char value[RDCUB_DATA];
        DWORD length = sizeof(name), size = sizeof(value), type = 0, i;
        HKEY item;
        status = RegEnumKeyExA(key, index, name, &length, 0, 0, 0, 0);
        if (status != ERROR_SUCCESS) break;
        if (caseEqual(name, "RDCUMSBV")) continue;
        status = RegOpenKeyExA(key, name, 0, KEY_READ, &item);
        if (absent((DWORD)status)) continue;
        if (status != ERROR_SUCCESS) break;
        status = RegQueryValueExA(item, "StaticVxD", 0, &type, value, &size);
        RegCloseKey(item);
        if (absent((DWORD)status)) continue;
        if (type != REG_SZ && (status == ERROR_SUCCESS || status == ERROR_MORE_DATA))
            continue;
        if (status != ERROR_SUCCESS) break;
        for (i = 0; i + sizeof("RDCUMSBV") - 1 <= size && value[i]; ++i)
            if (casePrefix("RDCUMSBV", (const char *)value + i)) *foreign = 1;
    }
    RegCloseKey(key);
    return status == ERROR_NO_MORE_ITEMS;
}

static void observe9xStatic(RDCUB_WINDOWS *w, RDCUB_OBSERVATION *o, RDCUB_SOURCE *source)
{
    RDCUB_TARGET target;
    RDCUB_STATE ini, key, start, installed;
    const RDCUB_INPUT *input = source ? sourceRole(source, RDCUB_VXD) : 0;
    unsigned loads;
    int alias, registryAlias, owned, package = ownPackage9x(w, source);
    if (source) source->Proof &= ~RDCUB_OWN_BUILD;
    o->ForeignStaticLoad = 0;
    o->OwnedIniLoad = 0;
    if (!package) w->W9xMissing |= RDCUB9X_PACKAGE;
    memset(&target, 0, sizeof(target));
    target.Kind = RDCUB_INI;
    strcpy(target.Path, "SYSTEM.INI");
    o->StaticLoadKnown = 0;
    if (!RdcubReadTarget(w, &target, &ini)) memset(&ini, 0, sizeof(ini));
    if (ini.Present && ini.Size > sizeof(ini.Bytes)) {
        w->W9xMissing |= RDCUB9X_INI_SIZE;
        return;
    }
    o->StaticLoadKnown = ini.Present && ini.Size && !memchr(ini.Bytes, 0, ini.Size) &&
        registryState(w, RDCUB_MSBV_KEY, 0, &key) && staticAliases9x(w, &registryAlias);
    if (!o->StaticLoadKnown) {
        w->W9xMissing |= RDCUB9X_STATIC;
        return;
    }
    loads = Rdcub9xIniLoads(&ini, 0, &alias);
    owned = file9x(w, "SYSTEM\\RDCUMSBV.VXD", &installed) &&
        (!installed.Present ? !loads && !alias && !registryAlias && !key.Present :
         input && installed.Size == input->Size &&
         !memcmp(installed.Bytes, input->Actual, sizeof(RDCUB_HASH)));
    if (!owned) w->W9xMissing |= RDCUB9X_OWN;
    o->ForeignStaticLoad = alias || registryAlias || loads > 1 || (loads && key.Present) ||
        (key.Present && (!bound9x(w, RDCUB_MSBV_KEY, "StaticVxD", "RDCUMSBV.VXD") ||
         !registryState(w, RDCUB_MSBV_KEY, "Start", &start) || !start.Present ||
         start.Type != REG_BINARY || start.Size != 1 || start.Bytes[0]));
    if (o->ForeignStaticLoad) w->W9xMissing |= RDCUB9X_STATIC;
    if (!o->ForeignStaticLoad && owned) o->OwnedIniLoad = loads;
    if (package && owned) source->Proof |= RDCUB_OWN_BUILD;
}

#define W9X_DEVICES 256
typedef struct {
    char Id[BDK_ID_CHARS], Parent[BDK_ID_CHARS], Key[RDCUB_PATH];
    unsigned Type, Bus, Device, Function;
    int Located, UnknownPci, Bulk, Unit, Named, Started;
    unsigned long Problem;
} W9X_DEVICE;

typedef struct {
    const RDCUB_WINDOWS *Win;
    W9X_DEVICE Devices[W9X_DEVICES];
    unsigned Count;
    int PciUnread, StorageUnread;
} W9X_DEVICES_READ;

static int pciLocation9x(const char *id, unsigned *bus, unsigned *device, unsigned *function)
{
    const char *p = strrchr(id, '\\');
    unsigned i, values[3];
    static const unsigned offsets[] = { 4, 11, 19 };
    if (!p || strlen(++p) != 21 || !casePrefix("BUS_", p) ||
        !casePrefix("&DEV_", p + 6) || !casePrefix("&FUNC_", p + 13)) return 0;
    for (i = 0; i < 3; ++i) {
        int hi = hexDigit(p[offsets[i]]), lo = hexDigit(p[offsets[i] + 1]);
        if (hi < 0 || lo < 0) return 0;
        values[i] = (unsigned)(hi * 16 + lo);
    }
    if (values[1] > 31 || values[2] > 7) return 0;
    *bus = values[0];
    *device = values[1];
    *function = values[2];
    return 1;
}

#define ENUM9X_PATH (BDK_ID_CHARS + sizeof("Enum\\"))

static int enumPath9x(const char *id, char path[ENUM9X_PATH])
{
    if (strlen(id) >= BDK_ID_CHARS) return 0;
    strcpy(path, "Enum\\");
    strcat(path, id);
    return 1;
}

static int driverKey9x(const char *driver, char key[RDCUB_PATH])
{
    static const char prefix[] = "System\\CurrentControlSet\\Services\\Class\\";
    const char *p = strchr(driver, '\\');
    if (!p || p == driver || strlen(p + 1) != 4 ||
        strspn(driver, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789") !=
        (size_t)(p - driver) || strspn(p + 1, "0123456789") != 4 ||
        sizeof(prefix) + strlen(driver) > RDCUB_PATH) return 0;
    strcpy(key, prefix);
    strcat(key, driver);
    return 1;
}

static int readEnumIds9x(const RDCUB_WINDOWS *w, const char *path, const char *name, RDCUB_STATE *s)
{
    if (!registryState(w, path, name, s) || s->Size > sizeof(s->Bytes)) return 0;
    if (!s->Present) return 1;
    if (!s->Size || s->Bytes[s->Size - 1]) return 0;
    if (s->Type == REG_SZ) {
        if (s->Size == sizeof(s->Bytes) ||
            memchr(s->Bytes, 0, s->Size) != s->Bytes + s->Size - 1) return 0;
        s->Size = (RDCUB_U32)inst_ids_split((char *)s->Bytes, s->Size + 1);
        return 1;
    }
    return (s->Type == REG_MULTI_SZ || s->Type == REG_BINARY) &&
        s->Size >= 2 && !s->Bytes[s->Size - 2];
}

static int visit9x(void *context, const char *id, const char *parent,
                   unsigned long status, unsigned long problem)
{
    W9X_DEVICES_READ *read = (W9X_DEVICES_READ *)context;
    static const char *const classes[] = {
        "0C0330", "0C0320", "0C0300", "0C0310"
    };
    RDCUB_STATE hw, compat, key;
    W9X_DEVICE *dev;
    char path[ENUM9X_PATH], driver[RDCUB_PATH];
    unsigned i, type = 0, bus, device, function;
    int pci, located, unknown, usbClass, kind, named;
    if (!casePrefix("PCI\\", id) && !casePrefix("USB\\", id) &&
        !casePrefix("USBSTOR\\", id) && !casePrefix("RDCUMS\\", id)) return 1;
    pci = casePrefix("PCI\\", id);
    located = pci && pciLocation9x(id, &bus, &device, &function);
    if (!enumPath9x(id, path) || !registryState(read->Win, path, 0, &key) || !key.Present ||
        !readEnumIds9x(read->Win, path, "HardwareID", &hw) ||
        !readEnumIds9x(read->Win, path, "CompatibleIDs", &compat)) {
        if (!pci) {
            read->StorageUnread = 1;
            return 1;
        }
        if (located && bus != 0) {
            read->PciUnread = 1;
            return 1;
        }
        memset(&hw, 0, sizeof(hw));
        memset(&compat, 0, sizeof(compat));
    }
    for (i = 0; i < sizeof(classes) / sizeof(classes[0]); ++i)
        if (inst_msz_has_class((const char *)hw.Bytes, hw.Size, classes[i]) ||
            inst_msz_has_class((const char *)compat.Bytes, compat.Size, classes[i])) {
            if (type) {
                read->PciUnread = 1;
                return 1;
            }
            type = i + 1;
        }
    kind = inst_stor_kind((const char *)hw.Bytes, hw.Size,
                          (const char *)compat.Bytes, compat.Size);
    usbClass = inst_msz_has_class((const char *)hw.Bytes, hw.Size, "0C03") ||
        inst_msz_has_class((const char *)compat.Bytes, compat.Size, "0C03");
    unknown = !type && casePrefix("PCI\\VEN_", id) &&
        (usbClass || (!compat.Size && (!located || bus == 0)));
    if (unknown && (!located || bus != 0)) {
        read->PciUnread = 1;
        return 1;
    }
    if (!type && !unknown && !kind && !casePrefix("RDCUMS\\", id)) return 1;
    if (read->Count == W9X_DEVICES) {
        if (pci) read->PciUnread = 1;
        else read->StorageUnread = 1;
        return 1;
    }
    dev = &read->Devices[read->Count++];
    memset(dev, 0, sizeof(*dev));
    strcpy(dev->Id, id);
    strcpy(dev->Parent, parent);
    dev->Type = type;
    dev->UnknownPci = unknown;
    if (located && (type || unknown)) {
        dev->Located = bus == 0;
        dev->Bus = bus;
        dev->Device = device;
        dev->Function = function;
    }
    dev->Bulk = kind == INST_STOR_KIND_BULK;
    dev->Unit = kind == INST_STOR_KIND_UNIT;
    dev->Problem = problem;
    dev->Started = (status & 8) != 0 && !problem;
    if (unknown) return 1;
    named = text9x(read->Win, path, "Driver", driver, sizeof(driver));
    dev->Named = named == NUSB_RD_READ && driver[0] && driverKey9x(driver, dev->Key);
    if (named == NUSB_RD_UNREAD || (driver[0] && !dev->Named)) {
        if (!pci || type == RDCUB_EHCI) read->StorageUnread = 1;
    }
    return 1;
}

static int nusbDevice9x(void *context, int i, NUSB_DEVIN *out)
{
    const W9X_DEVICE *dev = &((const W9X_DEVICES_READ *)context)->Devices[i];
    out->Id = dev->Id;
    out->Ehci = dev->Type == RDCUB_EHCI;
    out->Bulk = dev->Bulk;
    out->Unit = dev->Unit;
    out->Problem = dev->Problem;
    out->DriverNamed = dev->Named;
    out->KeyPath = dev->Named ? dev->Key : 0;
    return 1;
}

static int nusbKey9x(void *context, const char *path)
{
    RDCUB_STATE key;
    if (!registryState(((const W9X_DEVICES_READ *)context)->Win, path, 0, &key))
        return NUSB_RD_UNREAD;
    return key.Present ? NUSB_RD_READ : NUSB_RD_NOT;
}

static int nusbText9x(void *context, const char *path, const char *name, char *out, size_t cap)
{
    const RDCUB_WINDOWS *w = ((const W9X_DEVICES_READ *)context)->Win;
    /* Keep the Windows value names visible at the read for the settings check. */
    if (!strcmp(name, "DevLoader")) return text9x(w, path, "DevLoader", out, cap);
    if (!strcmp(name, "PortDriver")) return text9x(w, path, "PortDriver", out, cap);
    if (!strcmp(name, "NTMPDriver")) return text9x(w, path, "NTMPDriver", out, cap);
    if (!strcmp(name, "InfPath")) return text9x(w, path, "InfPath", out, cap);
    return NUSB_RD_UNREAD;
}

static int nusbFilter9x(void *context, const char *id, const char *name,
                        char *out, size_t cap, size_t *bytes)
{
    const RDCUB_WINDOWS *w = ((const W9X_DEVICES_READ *)context)->Win;
    RDCUB_STATE state;
    char path[ENUM9X_PATH];
    int upper = !strcmp(name, "UpperFilters");
    if ((!upper && strcmp(name, "LowerFilters")) || !enumPath9x(id, path) ||
        !registryState(w, path, upper ? "UpperFilters" : "LowerFilters", &state) ||
        state.Size > sizeof(state.Bytes) ||
        (state.Present && inst_nusb_rd_filter(0, state.Type, state.Size,
                                             (unsigned long)cap) != NUSB_RD_READ))
        return NUSB_RD_UNREAD;
    if (!state.Present) return NUSB_RD_NOT;
    memcpy(out, state.Bytes, state.Size);
    *bytes = state.Size;
    return NUSB_RD_READ;
}

static int nusbParent9x(void *context, const char *id, char *out, size_t cap)
{
    const W9X_DEVICES_READ *read = (const W9X_DEVICES_READ *)context;
    unsigned i;
    for (i = 0; i < read->Count; ++i)
        if (caseEqual(read->Devices[i].Id, id) && strlen(read->Devices[i].Parent) < cap) {
            strcpy(out, read->Devices[i].Parent);
            return 1;
        }
    return 0;
}

static void *nusbAlloc9x(size_t size)
{
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

static void nusbFree9x(void *data)
{
    HeapFree(GetProcessHeap(), 0, data);
}

static void digestText9x(const unsigned char *hash, char text[65])
{
    static const char hex[] = "0123456789ABCDEF";
    unsigned i;
    for (i = 0; i < sizeof(RDCUB_HASH); ++i) {
        text[2 * i] = hex[hash[i] >> 4];
        text[2 * i + 1] = hex[hash[i] & 15];
    }
    text[64] = 0;
}

static void nusbInfs9x(const RDCUB_WINDOWS *w, const char *dir, NUSB_INPUT *in, int *meTrace)
{
    char path[MAX_PATH], relative[MAX_PATH], hash[65];
    WIN32_FIND_DATAA found;
    HANDLE scan;
    strcpy(relative, dir);
    strcat(relative, "\\*.INF");
    if (strlen(w->Windows) + strlen(relative) + 2 > sizeof(path)) {
        ++in->Unread;
        return;
    }
    strcpy(path, w->Windows);
    strcat(path, "\\");
    strcat(path, relative);
    scan = FindFirstFileA(path, &found);
    if (scan == INVALID_HANDLE_VALUE) {
        if (!absent(GetLastError())) ++in->Unread;
        return;
    }
    do {
        RDCUB_VIEW view;
        RDCUB_HASH digest;
        int kind;
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (strlen(dir) + strlen(found.cFileName) + 2 > sizeof(relative)) {
            ++in->Unread;
            continue;
        }
        strcpy(relative, dir);
        strcat(relative, "\\");
        strcat(relative, found.cFileName);
        if (!readBlob(w->Windows, relative, RDCUB_MAX_IMAGE, &view)) {
            ++in->Unread;
            continue;
        }
        kind = inst_nusb_inf_kind(found.cFileName, (const char *)view.Data, view.Size);
        if (kind >= 0) {
            const NUSB_FILE *row = &instNusbFile[kind];
            RdcubSha256(view.Data, view.Size, digest);
            digestText9x(digest, hash);
            inst_nusb_inf_copy(in, found.cFileName, kind, NUSB_PRESENT, hash);
            if (!strcmp(hash, row->Hash[0]) || !strcmp(hash, row->Hash[1]) ||
                caseEqual(row->Name, "_USB2UN.INF") || caseEqual(row->Name, "USB2.INF"))
                *meTrace = 1;
        }
        releaseBlob(0, view);
    } while (FindNextFileA(scan, &found));
    if (GetLastError() != ERROR_NO_MORE_FILES) ++in->Unread;
    FindClose(scan);
}

static void nusbLog9x(void *context, const char *line)
{
    (void)context;
    (void)line;
}

static int meNusbFile9x(const NUSB_FILE *row, const char *hash)
{
    /* ME supplies these same storage binaries (frameworks.csv, ME rows). */
    if (caseEqual(row->Name, "USBSTOR.SYS") || caseEqual(row->Name, "USBNTMAP.SYS"))
        return 0;
    return row->Part == NUSB_PART_USB2 ||
        (strcmp(hash, row->Se) &&
         (!strcmp(hash, row->Hash[0]) || !strcmp(hash, row->Hash[1])));
}

static int observeNusb9x(RDCUB_WINDOWS *w, W9X_DEVICES_READ *read)
{
    NUSB_INPUT in;
    NUSB_RESULT result;
    NUSB_REG reg;
    RDCUB_STATE state;
    int i, meTrace = 0, unreadBeforeScan;
    inst_nusb_input_clear(&in);
    if (!registryState(w, "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\USB20U",
                       0, &state)) ++in.Unread;
    else in.Usb20u = state.Present != 0;
    for (i = 0; i < NUSB_FILES; ++i) {
        const NUSB_FILE *row = &instNusbFile[i];
        char path[RDCUB_PATH], hash[65];
        if (row->Dir == NUSB_DIR_INF) continue;
        strcpy(path, row->Dir == NUSB_DIR_IOS ? "SYSTEM\\IOSUBSYS\\" : "SYSTEM32\\DRIVERS\\");
        strcat(path, row->Name);
        if (!file9x(w, path, &state)) inst_nusb_file(&in, i, NUSB_UNREAD, 0);
        else if (!state.Present) inst_nusb_file(&in, i, NUSB_ABSENT, 0);
        else {
            digestText9x(state.Bytes, hash);
            inst_nusb_file(&in, i, NUSB_PRESENT, hash);
            if (meNusbFile9x(row, hash)) meTrace = 1;
        }
    }
    unreadBeforeScan = in.Unread;
    nusbInfs9x(w, "INF", &in, &meTrace);
    nusbInfs9x(w, "INF\\OTHER", &in, &meTrace);
    if (in.Unread != unreadBeforeScan) {
        /* A renamed NUSB INF can have any published filename. */
        w->W9xMissing |= RDCUB9X_NUSB_INF;
        return 0;
    }
    if (w->Os == RDCUB_OS_ME) {
        for (i = 0; i < NUSB_FILES; ++i)
            if (in.File[i].State == NUSB_UNREAD) return 0;
        return !meTrace && !in.Usb20u && !in.Unread && !in.InfSeenMore;
    }
    if (read->PciUnread || read->StorageUnread) return 0;
    memset(&reg, 0, sizeof(reg));
    reg.Ctx = read;
    reg.Count = read->Count;
    reg.Dev = nusbDevice9x;
    reg.Key = nusbKey9x;
    reg.Text = nusbText9x;
    reg.Filter = nusbFilter9x;
    reg.Parent = nusbParent9x;
    reg.Alloc = nusbAlloc9x;
    reg.Free = nusbFree9x;
    reg.Log = nusbLog9x;
    inst_nusb_read_devs(&reg, &in);
    inst_nusb_classify(&in, &result);
    return result.Outcome == NUSB_CLEAN || inst_nusb_sound(&result);
}
static int infPath9x(const RDCUB_WINDOWS *w, const char *name, char path[RDCUB_PATH])
{
    const char *leaf;
    if (strlen(name) > strlen(w->Windows) &&
        casePrefix(w->Windows, name) && name[strlen(w->Windows)] == '\\')
        name += strlen(w->Windows) + 1;
    if (casePrefix("INF\\", name)) {
        leaf = name + sizeof("INF\\") - 1;
        if (casePrefix("OTHER\\", leaf)) leaf += sizeof("OTHER\\") - 1;
        if (strlen(name) >= RDCUB_PATH) return 0;
        strcpy(path, name);
    } else {
        leaf = name;
        if (strlen(name) + sizeof("INF\\OTHER\\") > RDCUB_PATH) return 0;
        strcpy(path, "INF\\");
        strcat(path, leaf);
    }
    return strlen(leaf) > 4 && caseEqual(leaf + strlen(leaf) - 4, ".INF") &&
           safePath(leaf) && !strchr(leaf, '/');
}

/* SetupX can publish the INF in OTHER with the provider prepended.
 * An absent generated group copy is expected after record 0075's cleanup. */
static int bindingInf9x(const RDCUB_WINDOWS *w, const W9X_DEVICE *dev,
                        char path[RDCUB_PATH])
{
    static const char provider[] = "Retro Driver Consortium";
    static const char groupInf[] = "RDCUEHCC.INF"; /* Record 0075 draft. */
    char name[RDCUB_PATH], section[RDCUB_NAME], heading[RDCUB_NAME + 2];
    const char *leaf, *expected, *install;
    RDCUB_STATE state;
    RDCUB_VIEW view;
    int group, ok;
    if (text9x(w, dev->Key, "InfPath", name, sizeof(name)) != NUSB_RD_READ ||
        text9x(w, dev->Key, "InfSection", section, sizeof(section)) != NUSB_RD_READ ||
        !infPath9x(w, name, path)) return 0;
    leaf = strrchr(path, '\\') + 1;
    if (casePrefix(provider, leaf)) leaf += sizeof(provider) - 1;
    expected = dev->Type == RDCUB_XHCI ? "RDCUXHCI.INF" : "RDCUEHCI.INF";
    install = dev->Type == RDCUB_XHCI ? "Xhci.Dev" : "Ehci.Dev";
    group = dev->Type != RDCUB_XHCI && caseEqual(leaf, groupInf);
    if ((!group && (!caseEqual(leaf, expected) ||
                   (dev->Type != RDCUB_XHCI && dev->Type != RDCUB_EHCI))) ||
        !caseEqual(section, install) || !file9x(w, path, &state)) return 0;
    if (!state.Present && !strchr(name, '\\')) {
        strcpy(path, "INF\\OTHER\\");
        strcat(path, name);
        if (!file9x(w, path, &state)) return 0;
    }
    if (!state.Present) {
        *path = 0;
        return group && bound9x(w, dev->Key, "ProviderName", provider);
    }
    if (!readBlob(w->Windows, path, RDCUB_MAX_IMAGE, &view)) return 0;
    strcpy(heading, "[");
    strcat(heading, install);
    strcat(heading, "]");
    ok = inst_inf_is_ours((const char *)view.Data) &&
         infField(view, heading, "AddReg", section, sizeof(section)) && section[0];
    releaseBlob(0, view);
    return ok;
}

static int packagedDriver9x(const RDCUB_WINDOWS *w, const char *name)
{
    RDCUB_VIEW sumsView;
    RDCUB_SOURCE sumSource;
    RDCUB_STATE file;
    char installed[RDCUB_PATH];
    int ok;
    memset(&sumSource, 0, sizeof(sumSource));
    sumSource.Count = 1;
    /* Read the digest of one additional installed prerequisite through
     * the same duplicate and path checks as the BOOT source inventory. */
    sumSource.Input[0].Role = RDCUB_MANIFEST;
    strcpy(sumSource.Input[0].Path, "98-me/");
    strcat(sumSource.Input[0].Path, name);
    if (!openSource((void *)w, "SHA256.TXT", &sumsView)) return 0;
    ok = sums(sumsView, &sumSource);
    releaseBlob(0, sumsView);
    if (!ok || !openSource((void *)w, sumSource.Input[0].Path, &sumsView)) return 0;
    RdcubSha256(sumsView.Data, sumsView.Size, sumSource.Input[0].Actual);
    ok = sumsView.Size &&
         !memcmp(sumSource.Input[0].Actual, sumSource.Input[0].Expected, sizeof(RDCUB_HASH));
    releaseBlob(0, sumsView);
    strcpy(installed, "SYSTEM32\\DRIVERS\\");
    strcat(installed, name);
    return ok && file9x(w, installed, &file) && file.Present && file.Size &&
           !memcmp(file.Bytes, sumSource.Input[0].Expected, sizeof(RDCUB_HASH));
}

static int noFilters9x(const RDCUB_WINDOWS *w, const W9X_DEVICE *dev)
{
    char path[ENUM9X_PATH];
    RDCUB_STATE state;
    return enumPath9x(dev->Id, path) &&
        registryState(w, path, 0, &state) && state.Present &&
        registryState(w, path, "UpperFilters", &state) && !state.Present &&
        registryState(w, path, "LowerFilters", &state) && !state.Present;
}

static int controllerOwned9x(const RDCUB_WINDOWS *w, const W9X_DEVICE *dev, const char *driver)
{
    return dev->Named && dev->Started &&
        bound9x(w, dev->Key, "DevLoader", "*NTKERN") &&
        bound9x(w, dev->Key, "NTMPDriver", driver) && noFilters9x(w, dev);
}

static int samePciDevice9x(const W9X_DEVICE *a, const W9X_DEVICE *b)
{
    return a->Bus == b->Bus && a->Device == b->Device &&
           caseEqual(a->Parent, b->Parent);
}

static void observeController9x(RDCUB_WINDOWS *w, const W9X_DEVICES_READ *read,
                                const char *requested, RDCUB_OBSERVATION *o)
{
    static RDCUB_ROW rows[8];
    static const char hex[] = "0123456789ABCDEF";
    const W9X_DEVICE *selected = 0;
    const char *driver;
    unsigned i, rowCount = 0, ehci = 0, functions = 0;
    int owned = 1, giveBack = 1, image;
    if (read->PciUnread) return;
    for (i = 0; i < read->Count; ++i) {
        const W9X_DEVICE *dev = &read->Devices[i];
        char bdf[] = "0000:00:00.0";
        if (!dev->Type) continue;
        if (!dev->Located) return;
        ++o->Eligible;
        bdf[5] = hex[dev->Bus >> 4];
        bdf[6] = hex[dev->Bus & 15];
        bdf[8] = hex[dev->Device >> 4];
        bdf[9] = hex[dev->Device & 15];
        bdf[11] = hex[dev->Function];
        if (*requested && !caseEqual(requested, bdf) && !caseEqual(requested, bdf + 5))
            continue;
        if (selected) return;
        selected = dev;
    }
    if (!selected || strlen(selected->Id) >= sizeof(o->ControllerId)) return;
    strcpy(o->ControllerId, selected->Id);
    RdcubSha256((const unsigned char *)o->ControllerId, strlen(o->ControllerId), o->PathIdentity);
    o->Controller = selected->Type;
    o->ControllerKnown = 1;
    driver = selected->Type == RDCUB_XHCI ? "RDCUXHCI.SYS" : "RDCUEHCI.SYS";
    image = packagedDriver9x(w, driver);
    if (!image) w->W9xMissing |= RDCUB9X_CONTROLLER;
    if (selected->Type != RDCUB_XHCI)
        for (i = 0; i < read->Count; ++i)
            if (read->Devices[i].Type == RDCUB_EHCI &&
                samePciDevice9x(selected, &read->Devices[i])) ++ehci;
    for (i = 0; i < read->Count; ++i) {
        const W9X_DEVICE *dev = &read->Devices[i];
        char path[RDCUB_PATH];
        unsigned j;
        if (selected->Type != RDCUB_XHCI && dev->UnknownPci &&
            samePciDevice9x(selected, dev)) {
            w->W9xMissing |= RDCUB9X_COMPANIONS;
            return;
        }
        if (ehci ? (!dev->Type || !samePciDevice9x(selected, dev)) : dev != selected)
            continue;
        if ((functions & (1u << dev->Function)) ||
            (dev->Type == RDCUB_XHCI && dev != selected)) {
            w->W9xMissing |= RDCUB9X_COMPANIONS;
            return;
        }
        functions |= 1u << dev->Function;
        if (!controllerOwned9x(w, dev, driver)) owned = 0;
        else if (!bindingInf9x(w, dev, path)) giveBack = 0;
        else if (selected->Type != RDCUB_XHCI && *path) {
            for (j = 0; j < rowCount; ++j)
                if (caseEqual(rows[j].Target.Path, path)) break;
            if (j == rowCount) {
                memset(&rows[j], 0, sizeof(rows[j]));
                rows[j].Target.Kind = RDCUB_GIVEBACK;
                strcpy(rows[j].Target.Path, path);
                ++rowCount;
            }
        }
    }
    if (selected->Type != RDCUB_XHCI) {
        /* A companion named on the command line cannot stand in for the
         * EHCI function that owns the routing of its group. */
        o->GroupComplete = o->Explicit &&
            (selected->Type == RDCUB_EHCI ? ehci == 1 : !ehci);
        if (!o->GroupComplete || !owned) w->W9xMissing |= RDCUB9X_COMPANIONS;
        if (!giveBack) w->W9xMissing |= RDCUB9X_GIVEBACK;
        if (o->GroupComplete && image && owned && giveBack) {
            o->Rows = rows;
            o->RowCount = rowCount;
        }
    }
    o->OwnershipKnown = image && owned && giveBack;
    if ((!owned || !giveBack) && selected->Type == RDCUB_XHCI)
        w->W9xMissing |= RDCUB9X_CONTROLLER;
}

/* rdc-usb-function-drivers src/include/rdcumsbl.h, record 0049 section 14.4.
 * SHA-256 a879c4b36aa006f66f30c8814914a0d3b83b24769d6d4ec303c7ce99e53edd7b.
 * Git blob f7dd7213b77f680848d3070128182ab4c7e7793a (maintainers: "Accept (Recommended)"). */
enum {
    FD_SIZE_AT = 8, FD_VERSION_AT = 12, FD_ROLE_AT = 16,
    FD_BRIDGE_AT = 20, FD_HANDOFF_AT = 24, FD_SIZE = 28, FD_VERSION = 1,
    FD_SYS_ROLE = 1, FD_PDR_ROLE = 2,
    FD_SYS = 0, FD_PDR, FD_SYS_INF, FD_PDR_INF, FD_RECEIPT, FD_FILES,
    FD_RECEIPT_LIMIT = 512
};

static const char *const fdNames9x[FD_FILES] = {
    "RDCUMSC.SYS", "RDCUMSIO.PDR", "RDCUMSC.INF", "RDCUMSIO.INF", "RDCUMSBT.TXT"
};

static const char fdMagic9x[] = "RDCU9XFD";

typedef struct {
    unsigned Bridge, Handoff;
} FD_CLAIMS_9X;

static int fdDescriptor9x(RDCUB_VIEW image, unsigned role, FD_CLAIMS_9X *claims)
{
    const unsigned char *desc = 0;
    size_t i, magic = sizeof(fdMagic9x) - 1;
    if (image.Size < FD_SIZE) return 0;
    for (i = 0; i <= image.Size - magic; ++i) {
        if (memcmp(image.Data + i, fdMagic9x, magic)) continue;
        if (desc || image.Size - i < FD_SIZE) return 0;
        desc = image.Data + i;
    }
    if (!desc || get32(desc + FD_SIZE_AT) != FD_SIZE ||
        get32(desc + FD_VERSION_AT) != FD_VERSION ||
        get32(desc + FD_ROLE_AT) != role) return 0;
    claims->Bridge = get32(desc + FD_BRIDGE_AT);
    claims->Handoff = get32(desc + FD_HANDOFF_AT);
    return claims->Bridge <= 1 && claims->Handoff <= 1;
}

static const unsigned char *fdLine9x(RDCUB_VIEW *receipt, const char *key, size_t width)
{
    size_t prefix = strlen(key), len = prefix + 1 + width;
    const unsigned char *line = receipt->Data;
    if (receipt->Size < len + 2 || memcmp(line, key, prefix) ||
        line[prefix] != ' ' || line[len] != '\r' || line[len + 1] != '\n') return 0;
    receipt->Data += len + 2;
    receipt->Size -= len + 2;
    return line + prefix + 1;
}

static int fdHex9x(const unsigned char *s, size_t width)
{
    size_t i;
    if (!s) return 0;
    for (i = 0; i < width; ++i)
        if (hexDigit(s[i]) < 0 || (s[i] >= 'A' && s[i] <= 'F')) return 0;
    return 1;
}

static int fdProof9x(const RDCUB_VIEW files[FD_RECEIPT], RDCUB_VIEW receipt,
                    unsigned *proof)
{
    FD_CLAIMS_9X sys, pdr;
    const unsigned char *token;
    unsigned i;
    *proof = 0;
    if (!fdDescriptor9x(files[FD_SYS], FD_SYS_ROLE, &sys) ||
        !fdDescriptor9x(files[FD_PDR], FD_PDR_ROLE, &pdr) ||
        sys.Bridge != pdr.Bridge || sys.Handoff != pdr.Handoff) return 0;
    token = fdLine9x(&receipt, fdMagic9x, 1);
    if (!token || *token != '1' || !fdHex9x(fdLine9x(&receipt, "FD", 40), 40)) return 0;
    token = fdLine9x(&receipt, "BRIDGE", 1);
    if (!token || *token != '0' + sys.Bridge) return 0;
    token = fdLine9x(&receipt, "HANDOFF", 1);
    if (!token || *token != '0' + sys.Handoff) return 0;
    for (i = 0; i < FD_RECEIPT; ++i) {
        RDCUB_HASH hash;
        unsigned j;
        token = fdLine9x(&receipt, fdNames9x[i], 64);
        if (!fdHex9x(token, 64) || !files[i].Size) return 0;
        RdcubSha256(files[i].Data, files[i].Size, hash);
        for (j = 0; j < sizeof(hash); ++j)
            if (hash[j] != hexDigit(token[2 * j]) * 16 + hexDigit(token[2 * j + 1]))
                return 0;
    }
    if (receipt.Size) return 0;
    if (sys.Bridge) *proof |= RDCUB_BRIDGE;
    if (sys.Handoff) *proof |= RDCUB_HANDOFF;
    return 1;
}

static int fdAppliedInf9x(const RDCUB_WINDOWS *w, const W9X_DEVICE *dev,
                         const char *section, char path[RDCUB_PATH])
{
    RDCUB_STATE state, other;
    char name[RDCUB_PATH], alternate[RDCUB_PATH];
    if (!bound9x(w, dev->Key, "InfSection", section) ||
        text9x(w, dev->Key, "InfPath", name, sizeof(name)) != NUSB_RD_READ ||
        !infPath9x(w, name, path) || !file9x(w, path, &state)) return 0;
    if (strchr(name, '\\')) return state.Present && state.Size;

    /* A leaf alone cannot identify the applied copy if both exist. */
    strcpy(alternate, "INF\\OTHER\\");
    strcat(alternate, name);
    if (!file9x(w, alternate, &other) || state.Present == other.Present) return 0;
    if (state.Present) return state.Size != 0;
    strcpy(path, alternate);
    return other.Size != 0;
}

static unsigned bridgeFiles9x(const RDCUB_WINDOWS *w, const W9X_DEVICES_READ *read,
                              const char *controller, char sysInf[RDCUB_PATH],
                              char pdrInf[RDCUB_PATH])
{
    const W9X_DEVICE *parent = 0, *child = 0;
    unsigned i, j;
    RDCUB_STATE state;
    if (read->StorageUnread ||
        !file9x(w, "SYSTEM\\IOSUBSYS\\RDCUMSIO.PDR", &state) ||
        !state.Present || !state.Size ||
        !file9x(w, "SYSTEM32\\DRIVERS\\RDCUMSC.SYS", &state) ||
        !state.Present || !state.Size) return RDCUB9X_IOS;
    for (i = 0; i < read->Count; ++i) {
        const W9X_DEVICE *unit = &read->Devices[i];
        if (!casePrefix("RDCUMS\\GENDISK\\", unit->Id) || !unit->Named || !unit->Started ||
            !bound9x(w, unit->Key, "DevLoader", "*IOS") ||
            !bound9x(w, unit->Key, "PortDriver", "RDCUMSIO.PDR") ||
            !bound9x(w, unit->Key, "PreloadDrivers", "")) continue;
        for (j = 0; j < read->Count; ++j) {
            const W9X_DEVICE *usb = &read->Devices[j];
            if (!usb->Bulk || !usb->Named || !usb->Started || !caseEqual(unit->Parent, usb->Id) ||
                !bound9x(w, usb->Key, "DevLoader", "*NTKERN") ||
                !bound9x(w, usb->Key, "NTMPDriver", "RDCUMSC.SYS")) continue;
            if (parent) return RDCUB9X_STORAGE_MULTIPLE;
            parent = usb;
            child = unit;
        }
    }
    if (!parent || !fdAppliedInf9x(w, parent, "RdcuMsc", sysInf) ||
        !fdAppliedInf9x(w, child, "Child", pdrInf) || caseEqual(sysInf, pdrInf))
        return RDCUB9X_IOS;
    if (!noFilters9x(w, parent) || !noFilters9x(w, child) ||
        !*controller || !inst_bdk_walk_ancestor(parent->Id, controller))
        return RDCUB9X_STORAGE_ROUTE;
    return 0;
}

static int fdPackage9x(RDCUB_WINDOWS *w, const char *sysInf, const char *pdrInf,
                      unsigned *proof)
{
    RDCUB_SOURCE inventory;
    RDCUB_VIEW files[FD_FILES], view;
    RDCUB_HASH hash;
    unsigned i;
    int ok = 0;
    const char *installed[FD_RECEIPT];
    *proof = 0;
    memset(&inventory, 0, sizeof(inventory));
    memset(files, 0, sizeof(files));
    installed[FD_SYS] = "SYSTEM32\\DRIVERS\\RDCUMSC.SYS";
    installed[FD_PDR] = "SYSTEM\\IOSUBSYS\\RDCUMSIO.PDR";
    installed[FD_SYS_INF] = sysInf;
    installed[FD_PDR_INF] = pdrInf;
    inventory.Count = FD_FILES;
    for (i = 0; i < FD_FILES; ++i) {
        inventory.Input[i].Role = RDCUB_MANIFEST;
        strcpy(inventory.Input[i].Path, "98-me/");
        strcat(inventory.Input[i].Path, fdNames9x[i]);
    }
    if (!readBlob(w->Source, inventory.Input[FD_RECEIPT].Path,
                  FD_RECEIPT_LIMIT, &files[FD_RECEIPT])) return 0;
    if (!openSource(w, "SHA256.TXT", &view)) goto done;
    ok = sums(view, &inventory);
    releaseBlob(0, view);
    if (!ok) goto done;

    RdcubSha256(files[FD_RECEIPT].Data, files[FD_RECEIPT].Size, hash);
    ok = 0;
    if (memcmp(hash, inventory.Input[FD_RECEIPT].Expected, sizeof(hash))) goto done;
    for (i = 0; i < FD_RECEIPT; ++i) {
        RDCUB_INPUT *input = &inventory.Input[i];
        if (!readBlob(w->Source, input->Path, RDCUB_MAX_IMAGE, &view)) goto done;
        RdcubSha256(view.Data, view.Size, hash);
        releaseBlob(0, view);
        if (memcmp(hash, input->Expected, sizeof(hash))) goto done;
        if (!readBlob(w->Windows, installed[i], RDCUB_MAX_IMAGE, &files[i])) goto done;
        RdcubSha256(files[i].Data, files[i].Size, hash);
        if (memcmp(hash, input->Expected, sizeof(hash))) goto done;
    }
    ok = fdProof9x(files, files[FD_RECEIPT], proof);
done:
    for (i = 0; i < FD_FILES; ++i)
        if (files[i].Data) releaseBlob(0, files[i]);
    return ok;
}

static void observe9x(RDCUB_WINDOWS *w, RDCUB_OBSERVATION *o, RDCUB_SOURCE *source,
                      const char *controller)
{
    static W9X_DEVICES_READ read;
    char path[MAX_PATH], sysInf[RDCUB_PATH], pdrInf[RDCUB_PATH];
    HMODULE cm = 0;
    unsigned fdProof, storage;
    int walked = 0;
    w->W9xMissing = 0;
    if (source) source->Proof &= ~(RDCUB_BRIDGE | RDCUB_HANDOFF);
    observe9xStatic(w, o, source);
    read.Win = w;
    read.Count = 0;
    read.PciUnread = read.StorageUnread = 0;
    if (strlen(w->System) + sizeof("\\CFGMGR32.DLL") <= sizeof(path)) {
        strcpy(path, w->System);
        strcat(path, "\\CFGMGR32.DLL");
        cm = LoadLibraryA(path);
        if (cm) walked = inst_bdk_walk_module(cm, visit9x, &read);
    }
    if (walked) {
        observeController9x(w, &read, controller, o);
        RdcubSha256((const unsigned char *)read.Devices,
                    read.Count * sizeof(read.Devices[0]), o->Evidence);
        o->NusbCoherent = observeNusb9x(w, &read);
    }
    if (!o->ControllerKnown) w->W9xMissing |= RDCUB9X_CONTROLLER;
    if (!o->NusbCoherent) w->W9xMissing |= RDCUB9X_NUSB;
    if (read.StorageUnread) w->W9xMissing |= RDCUB9X_BINDING;
    storage = walked ? bridgeFiles9x(w, &read, o->ControllerId, sysInf, pdrInf) : RDCUB9X_IOS;
    if (cm) FreeLibrary(cm);
    w->W9xMissing |= storage;
    if (!source || storage) return;
    if (!fdPackage9x(w, sysInf, pdrInf, &fdProof)) {
        w->W9xMissing |= RDCUB9X_FD_RECEIPT;
        return;
    }
    if (fdProof & RDCUB_BRIDGE) source->Proof |= RDCUB_BRIDGE;
    else w->W9xMissing |= RDCUB9X_BRIDGE;
    if (!(fdProof & RDCUB_HANDOFF)) w->W9xMissing |= RDCUB9X_HANDOFF;
    else {
        /* The FD claim alone never sets RDCUB_HANDOFF. Only the record
         * 0075 Windows producer may clear this blocker with its evidence. */
        w->W9xMissing |= RDCUB9X_WINDOWS_HANDOFF;
    }
}
#endif

unsigned RdcubObserve(RDCUB_WINDOWS *w, const char *controller,
                       RDCUB_OBSERVATION *o, RDCUB_SOURCE *source,
                       RDCUB_JOURNAL *file, RDCUB_JOURNAL *mirror)
{
    static CONTROLLER_READ binding;
    DWORD sectors, bytes, clusters, total, serial;
    char root[4], path[MAX_PATH];
    unsigned copies;
    memset(o, 0, sizeof(*o));
    o->Os = w->Os;
    o->Width = w->Width;
    o->W9x = w->Family == RDCUB_W9X;
    o->Running = 1;
    strcpy(path, w->Windows);
    o->SafeTarget = directoryChain(path, 0);
    strcpy(path, w->System);
    o->SafeTarget = o->SafeTarget && directoryChain(path, 0) &&
        strlen(w->System) > strlen(w->Windows) &&
        casePrefix(w->Windows, w->System) &&
        caseEqual(w->System + strlen(w->Windows), o->W9x ? "\\SYSTEM" : "\\SYSTEM32");
    w->OlderController = 0;
    o->Explicit = !!*controller;
    w->AlternateBoot = w->Archive = w->Committed = 0;
    w->W9xMissing = 0;
    o->Snapshot = w;
    o->Read = RdcubReadTarget;
    o->Admin = o->W9x || administrator();
    if (!o->W9x) {
        static const char *const names[] = { "Current", "Default", "LastKnownGood" };
        unsigned *selected[3], i;
        HMODULE advapi = GetModuleHandleA("ADVAPI32.DLL");
        if (!advapi || !GetProcAddress(advapi, "RegQueryValueExW") ||
            !GetProcAddress(advapi, "RegSetValueExW")) o->SafeTarget = 0;
        selected[0] = &o->Current;
        selected[1] = &o->Default;
        selected[2] = &o->LastKnownGood;
        o->SelectKnown = 1;
        for (i = 0; i < 3; ++i) {
            RDCUB_STATE state;
            if (!registryState(w, "SYSTEM\\Select", names[i], &state)) {
                o->SelectKnown = 0;
                if (source && w->Family == RDCUB_NTX86)
                    registryProof(w, "Control set", "SYSTEM\\Select", names[i], 0, 0);
            } else if (!state.Present || state.Type != REG_DWORD || state.Size != 4) {
                o->SelectKnown = 0;
                if (source && w->Family == RDCUB_NTX86)
                    registryProof(w, "Control set", "SYSTEM\\Select", names[i], "expected a DWORD", &state);
            } else {
                *selected[i] = get32(state.Bytes);
                if (source && w->Family == RDCUB_NTX86 && ((i < 2 && !*selected[i]) || *selected[i] > 999))
                    registryProof(w, "Control set", "SYSTEM\\Select", names[i],
                                  i < 2 ? "expected 1 to 999" : "expected 0 to 999", &state);
            }
        }
    }
    memcpy(root, w->Windows, 3);
    root[3] = 0;
    if (GetVolumeInformationA(root, 0, 0, &serial, 0, 0, 0, 0))
        RdcubSha256((const unsigned char *)&serial, sizeof(serial), w->Volume);
    else o->SafeTarget = 0;
    memcpy(o->Volume, w->Volume, sizeof(o->Volume));
    if (GetDiskFreeSpaceA(root, &sectors, &bytes, &clusters, &total) &&
        bytes && sectors && sectors <= 0xffffffffUL / bytes) {
        bytes *= sectors;
        o->BackupFree = clusters > 0xffffffffUL / bytes ? 0xffffffffUL : clusters * bytes;
    }
    if (o->SafeTarget && !o->W9x)
        o->DiskKnown = observeDisk(w, o, source ? controller : 0);
#ifdef RDCUB_FRONT_W9X
    if (o->SafeTarget && o->W9x) observe9xDisk(w, o);
#endif
    if (!file || !mirror) return 0;
    copies = RdcubReadJournals(w, file, mirror);
    o->BootAbsent = noMirror();
    w->Archive = copies == RDCUB_COPY_FILE && o->BootAbsent &&
                 file->Progress.Phase == RDCUB_CLOSED;
    w->Committed = copies == (RDCUB_COPY_FILE | RDCUB_COPY_MIRROR) &&
                   file->Progress.Phase == RDCUB_COMMITTED &&
                   !memcmp(file->Transaction, mirror->Transaction, sizeof(RDCUB_HASH)) &&
                   !memcmp(file->PlanHash, mirror->PlanHash, sizeof(RDCUB_HASH)) &&
                   !memcmp(&file->Progress, &mirror->Progress, sizeof(RDCUB_PROGRESS));
    /* A committed recipe can be checked on USB. Fresh conversion is still
     * guarded, and restore independently requires an alternate boot path. */
    if (w->Committed) o->UpgradeGuard = 0;
    o->BackupAvailable = recoveryPathsAbsent(w) || w->Archive;
    o->JournalKnown = copies == (RDCUB_COPY_FILE | RDCUB_COPY_MIRROR) ||
        o->BackupAvailable || (copies == RDCUB_COPY_FILE && o->BootAbsent &&
                                file->Progress.Phase == RDCUB_CLOSED);
    if (source && o->SafeTarget) {
        RDCUB_STATE upgrade;
        if (!registryState(w, "Software\\RdcUsb\\Upgrade", 0, &upgrade) || upgrade.Present)
            o->UpgradeGuard = 1;
        if (!o->W9x && (w->Family < RDCUB_NT31 || w->Family > RDCUB_NT4)) {
            memset(&binding, 0, sizeof(binding));
            observeController(w, controller, o, &binding);
            o->OwnershipKnown = binding.BindingKnown && binding.FiltersClear;
            if (restoredController(w, o, &binding, file))
                binding.Service[0] = 0;
            o->Foreign = (binding.Service[0] || binding.Driver[0]) &&
                         !caseEqual(binding.Service, "rdcuxhci");
            if (w->Family == RDCUB_NTX86 || w->Family == RDCUB_NTX64)
                reportNativeTarget(w, o, controller);
        }
#ifdef RDCUB_FRONT_W9X
        if (o->W9x) {
            int verified = RdcubWindowsSources(w, 0, source);
            observe9x(w, o, verified ? source : 0, controller);
            if (verified) {
                o->Sources = source;
                o->SourceCount = 1;
            }
        }
#endif
    }
    if (source && !o->W9x && RdcubWindowsSources(w, o->Controller, source)) {
        o->Sources = source;
        o->SourceCount = 1;
        if (w->Family <= RDCUB_NT4) observeHosted(w, o, source);
        else if (w->Family == RDCUB_NTX86 || w->Family == RDCUB_NTX64)
            observeNative(w, o, source, &binding);
    }
    return copies;
}

static int freshWindows(void *context, RDCUB_HASH hash)
{
    RDCUB_WINDOWS *w = (RDCUB_WINDOWS *)context;
    unsigned copies;
    RDCUB_HASH transaction, planHash;
    int archive = w->Archive;
    const RDCUB_JOURNAL *existing;
    RDCUB_DIAG diag;
    if (archive) {
        memcpy(transaction, w->File->Transaction, sizeof(transaction));
        memcpy(planHash, w->File->PlanHash, sizeof(planHash));
    }
    copies = RdcubObserve(w, w->Controller, w->Observation, w->VerifiedSource,
                          w->File, w->Mirror);
    existing = copies & RDCUB_COPY_FILE ? w->File :
               copies & RDCUB_COPY_MIRROR ? w->Mirror : 0;
    return !w->Committed && archive == w->Archive &&
           (!archive || (!memcmp(transaction, w->File->Transaction, sizeof(transaction)) &&
                         !memcmp(planHash, w->File->PlanHash, sizeof(planHash)))) &&
           RdcubPlan(w->Observation, existing, w->FreshPlan, &diag) == RDCUB_OK &&
           RdcubPlanHash(w->FreshPlan, w->Wire, RDCUB_MAX_WIRE, hash);
}

void RdcubWindowsTransaction(RDCUB_WINDOWS *w, RDCUB_TRANSACTION_IO *io)
{
    io->Context = w;
    io->Read = RdcubReadTarget;
    io->Fresh = freshWindows;
    io->Reserve = reserveWindows;
    io->Save = saveWindows;
    io->SaveBackup = saveWindowsBackup;
    io->CheckBackup = checkWindowsBackup;
    io->CheckSource = checkWindowsSource;
    io->Write = writeWindows;
    io->RemoveMirror = removeWindowsMirror;
}

#endif

#if defined(RDCUB_WINDOWS_IO) && defined(RDCUB_FRONT_NT)
int RdcubLaunchWorker(const RDCUB_WINDOWS *w, const RDCUB_INPUT *worker,
                       char *command)
{
    char path[MAX_PATH], *p;
    BY_HANDLE_FILE_INFORMATION info;
    HANDLE h;
    STARTUPINFOA start;
    PROCESS_INFORMATION child;
    RDCUB_HASH hash;
    unsigned char *data;
    DWORD got, code;
    int result = RDCUB_REFUSED;
    if (strlen(w->Source) + strlen(worker->Path) + 1 >= sizeof(path)) return result;
    strcpy(path, w->Source);
    if (path[strlen(path) - 1] != '\\') strcat(path, "\\");
    p = path + strlen(path);
    strcat(p, worker->Path);
    for (; *p; ++p) if (*p == '/') *p = '\\';
    h = openBlob(path, &info, RDCUB_MAX_IMAGE);
    if (h == INVALID_HANDLE_VALUE) return result;
    data = 0;
    if (info.nFileSizeLow != worker->Size) goto done;
    data = (unsigned char *)HeapAlloc(GetProcessHeap(), 0, worker->Size);
    if (!data || !ReadFile(h, data, worker->Size, &got, 0) || got != worker->Size)
        goto done;
    RdcubSha256(data, worker->Size, hash);
    if (memcmp(hash, worker->Expected, sizeof(hash))) goto done;
    memset(&start, 0, sizeof(start));
    start.cb = sizeof(start);
    if (!CreateProcessA(path, command, 0, 0, FALSE, 0, 0, 0, &start, &child))
        goto done;
    CloseHandle(child.hThread);
    if (WaitForSingleObject(child.hProcess, INFINITE) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(child.hProcess, &code) && code <= RDCUB_RECOVERY)
        result = (int)code;
    else result = RDCUB_RECOVERY;
    CloseHandle(child.hProcess);
done:
    if (data) HeapFree(GetProcessHeap(), 0, data);
    CloseHandle(h);
    return result;
}
#endif
