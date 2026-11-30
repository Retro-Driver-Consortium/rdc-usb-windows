/* rdcu_inst_ext.c - the external drivers' folder in the download, and the
 * page's choice (design record 0002, section 9.6; roadmap task 11.9). */

#include <stdio.h>
#include <string.h>
#include "rdcu_inst_ext.h"

int inst_ext_carried(unsigned long attrs, unsigned long error)
{
    if (attrs == 0xFFFFFFFFUL) {
        /* ERROR_FILE_NOT_FOUND, ERROR_PATH_NOT_FOUND. */
        return error == 2UL || error == 3UL ? INST_EXT_ABSENT :
               INST_EXT_UNREAD;
    }
    /* FILE_ATTRIBUTE_DIRECTORY, FILE_ATTRIBUTE_REPARSE_POINT. */
    return (attrs & 0x10UL) != 0 && (attrs & 0x400UL) == 0 ?
           INST_EXT_FOLDER : INST_EXT_FOREIGN;
}

int inst_ext_page(int usb, int carried)
{
    return usb != 0 && carried == INST_EXT_FOLDER;
}

int inst_ext_control(const char *text, unsigned long len, const char *pin,
                     char hashes[INST_EXT_CONTROL_COUNT][65])
{
    static const char *const names[] = {
        "SHA256.TXT", "STAGE.TXT", "NOTICE.md", "READ.TXT"
    };
    char actual[65];
    char line[160], rel[INST_OTHER_REL_CHARS];
    const char *end = text + len;
    int i;

    memset(hashes, 0, INST_EXT_CONTROL_COUNT * 65);
    inst_sha256((const unsigned char *)text, len, actual);
    if (!inst_eq(actual, pin) || memchr(text, 0, len) != NULL) {
        return 0;
    }
    while (text < end) {
        const char *lf = (const char *)memchr(text, '\n', end - text);
        size_t n = (lf != NULL ? lf : end) - text;
        if (n != 0 && text[n - 1] == '\r') {
            n--;
        }
        if (n >= sizeof(line)) {
            return 0;
        }
        memcpy(line, text, n);
        line[n] = '\0';
        if (inst_sums_parse(line, actual, rel, sizeof(rel)) != 1) {
            return 0;
        }
        for (i = 0; i < INST_EXT_CONTROL_COUNT && !inst_eq(rel, names[i]); i++) {
        }
        if (i == INST_EXT_CONTROL_COUNT || hashes[i][0] != '\0') {
            return 0;
        }
        strcpy(hashes[i], actual);
        text = lf != NULL ? lf + 1 : end;
    }
    return hashes[0][0] != '\0' && hashes[1][0] != '\0' && hashes[2][0] != '\0';
}

int inst_ext_inventory_subset(const char *after, const char *before)
{
    while (*after != '\0') {
        const char *end = strchr(after, '|');
        size_t n = end != NULL ? (size_t)(end - after) : strlen(after);
        const char *p = before;
        int found = 0;
        while (*p != '\0' && !found) {
            const char *sep = strchr(p, '|');
            size_t m = sep != NULL ? (size_t)(sep - p) : strlen(p);
            found = m == n && inst_eqn(p, after, n);
            p += m + (sep != NULL);
        }
        if (!found) {
            return 0;
        }
        after += n + (end != NULL);
    }
    return 1;
}

int inst_ext_pending(const char *data, char *hash, char *before, size_t cap,
                     char *name, size_t nameCap)
{
    const char *returned;
    size_t n;
    if (!inst_starts(data, "pending ") || strlen(data) < 73 ||
        data[72] != ' ' || strspn(data + 8, "0123456789abcdefABCDEF") != 64) {
        return 0;
    }
    data += 8;
    memcpy(hash, data, 64);
    hash[64] = '\0';
    data += 65;
    returned = strchr(data, '>');
    n = returned != NULL ? (size_t)(returned - data) : strlen(data);
    if (n >= cap || nameCap == 0) {
        return 0;
    }
    name[0] = '\0';
    if (returned != NULL) {
        const char *p = returned + 1;
        size_t digits;
        if (!inst_starts(p, "oem")) {
            return 0;
        }
        digits = strspn(p + 3, "0123456789");
        if (digits == 0 || !inst_eq(p + 3 + digits, ".inf") ||
            strlen(p) >= nameCap) {
            return 0;
        }
        strcpy(name, p);
    }
    memcpy(before, data, n);
    before[n] = '\0';
    return 1;
}

const INST_EXT_LABEL instExtLabels[INST_EXT_LABEL_COUNT] = {
    { "w8", "W8 W8X64" },
    { "w7_64", "W7X64" },
    { "w7", "W7 W7X64" },
    { "wvista64", "WVISTA64" },
    { "wvista", "WVISTA WVISTA64" },
    { "wxp64", "WXP64" },
    { "wxp", "WXP WXP64" },
    { "w2k", "W2K" },
    { "wxpvis64", "WXP64 WVISTA64" },
    { "wxpvis", "WXP WVISTA" },
    { "w2k-xp", "W2K WXP" },
    { "wxp-7", "WXP WXP64 WVISTA WVISTA64 W7 W7X64" },
    { "w2k-7", "W2K WXP WXP64 WVISTA WVISTA64 W7 W7X64" },
    { "w98se-me", "W98SE WME" },
    { "w98se-2k", "W98SE WME W2K" },
    { "w98se-xp", "W98SE WME W2K WXP" },
    { "w98se-vista", "W98SE WME W2K WXP WXP64 WVISTA WVISTA64" }
};

int inst_ext_label(const char *name)
{
    int i;
    for (i = 0; i < INST_EXT_LABEL_COUNT; i++) {
        if (inst_eq(name, instExtLabels[i].Name)) {
            return i;
        }
    }
    return -1;
}

INST_U32 inst_ext_mask(int label)
{
    INST_U32 mask = 0;
    if (label >= 0 && label < INST_EXT_LABEL_COUNT) {
        inst_sys_mask(instExtLabels[label].Tokens, &mask);
    }
    return mask;
}

void inst_ext_stage_row(INST_EXT_ROW *row, const char *id, int label,
                        const INST_STAGE_LINE *stage)
{
    row->Id = id;
    row->Label = instExtLabels[label].Name;
    row->Systems = stage->Systems;
    row->Candidates = stage->Systems;
    row->Mixed = 1;
    row->Stage = stage->Stage;
}

int inst_ext_row_for(const INST_EXT_ROW *row, int token)
{
    int label = inst_ext_label(row->Label);
    const char *name;
    INST_U32 bit, mask;
    if (label < 0 || token < 0 || token >= INST_SYS_COUNT || !row->Stage) {
        return 0;
    }
    bit = (INST_U32)1 << token;
    mask = row->Candidates != 0 ? row->Candidates : inst_ext_mask(label);
    name = instExtLabels[label].Name;
    /* Only the four named bare labels need a verified mixed-folder fact.
     * An explicit exception still requires the actual per-INF intersection. */
    if (!row->Mixed && (inst_eq(name, "wxp") || inst_eq(name, "wvista") ||
        inst_eq(name, "w7") || inst_eq(name, "w98se-vista")) &&
        (inst_eq(inst_sys_name(token), "WXP64") ||
         inst_eq(inst_sys_name(token), "WVISTA64") ||
         inst_eq(inst_sys_name(token), "W7X64"))) {
        return 0;
    }
    return (mask & row->Systems & bit) != 0;
}

int inst_ext_choose(const INST_EXT_ROW *rows, int count, const char *id,
                     int token)
{
    int i, label, best = -1;
    for (i = 0; i < count; i++) {
        if (inst_eq(rows[i].Id, id) && inst_ext_row_for(&rows[i], token)) {
            label = inst_ext_label(rows[i].Label);
            if (best < 0 || label < best) {
                best = label;
            }
        }
    }
    return best;
}

void inst_ext_first(INST_EXT_PKG *pkgs, int count, const int *installed)
{
    int i;
    for (i = 0; i < count; i++) {
        pkgs[i].Tick = pkgs[i].Eligible && installed != NULL && installed[i];
    }
}

int inst_ext_validate(INST_OPTS *opts, INST_EXT_PKG *pkgs, int count,
                       int carried, char *line, size_t cap)
{
    int n, i, j;
    line[0] = '\0';
    for (i = 0; i < count; i++) {
        for (j = 0; j < i; j++) {
            if (inst_eq(pkgs[i].Id, pkgs[j].Id)) {
                inst_copy(line, "ambiguous external package id", cap);
                return 0;
            }
        }
    }
    for (n = 0; n < opts->ChoiceCount; n++) {
        INST_CHOICE *c = &opts->Choice[n];
        if (c->Tier == INST_TIER_EXT && c->Tick && carried != INST_EXT_FOLDER) {
            inst_copy(line, "external set is absent or invalid", cap);
            return 0;
        }
        if (c->Tier != 0 || strchr(c->Id, '/') == NULL) {
            continue;
        }
        for (i = 0; i < count; i++) {
            if (inst_eq(c->Id, pkgs[i].Id)) {
                break;
            }
        }
        if (carried != INST_EXT_FOLDER || i == count ||
            (!pkgs[i].Eligible && (c->Tick || !pkgs[i].CanClear))) {
            char text[160];
            sprintf(text, "%s: unknown or ineligible external package", c->Id);
            inst_copy(line, text, cap);
            return 0;
        }
        inst_copy(c->Id, pkgs[i].Id, sizeof(c->Id));
    }
    return 1;
}

void inst_ext_apply(INST_EXT_PKG *pkgs, int count, const INST_OPTS *opts)
{
    int n, i;
    for (n = 0; n < opts->ChoiceCount; n++) {
        const INST_CHOICE *c = &opts->Choice[n];
        for (i = 0; i < count; i++) {
            if (pkgs[i].Eligible && (c->Tier == INST_TIER_EXT ||
                (c->Tier == 0 && inst_eq(c->Id, pkgs[i].Id)))) {
                pkgs[i].Tick = c->Tick;
            }
        }
    }
}

int inst_ext_group_state(const INST_EXT_PKG *pkgs, int count)
{
    int i, n = 0, ticks = 0;
    for (i = 0; i < count; i++) {
        if (pkgs[i].Eligible) {
            n++;
            ticks += pkgs[i].Tick != 0;
        }
    }
    return ticks == 0 ? 0 : ticks == n ? 1 : 2;
}

const INST_EXT_OLD instExtOld[INST_EXT_OLD_COUNT] = {
    { "libusb0", "libusb0.sys", "generic\\libusb0\\w98se-me\\LIBUSB0.SYS",
      "59a797c84f844be59aebfe7c4a1273a912b9ca43ba63e35db2972541fbdcb854",
      NULL, NULL, "rdculib.inf", 0 },
    { "ftdibus", "ftdibus.sys", "serial\\ftdi\\w2k\\i386\\ftdibus.sys",
      "648d93bcbec0ce98d4f7e899f276a72f107a87c4215e07399961511da3c39fde",
      "serial\\ftdi\\w2k\\ftdibus.inf",
      "28c5d483663f238eeb286d53d9a61e1618bfa914ac3128e774623bd09bb04600",
      "ftdibus.inf", 1 }
};

int inst_ext_old_allowed(int index, int nt, const char *sha)
{
    return index >= 0 && index < INST_EXT_OLD_COUNT && sha != NULL &&
           (!instExtOld[index].NtOnly || nt) &&
           inst_eq(instExtOld[index].Sha, sha);
}

int inst_ext_old_id(const char *id)
{
    int i;
    if (id == NULL || strlen(id) != 21 ||
        strncmp(id, "USB\\VID_", 8) != 0 || strncmp(id + 12, "&PID_", 5) != 0) {
        return 0;
    }
    for (i = 8; i < 21; i++) {
        if (i >= 12 && i < 17) continue;
        if (!((id[i] >= '0' && id[i] <= '9') ||
              (id[i] >= 'A' && id[i] <= 'F'))) return 0;
    }
    return 1;
}

int inst_ext_old_pick(const char *answer, int unattended)
{
    if (unattended || answer == NULL || answer[0] < '1' ||
        answer[0] > '0' + INST_EXT_OLD_COUNT || answer[1] != '\0') return -1;
    return answer[0] - '1';
}

int inst_ext_old_inf(const char *id, char *out, size_t cap)
{
    char text[2048];
    int n;
    if (cap) out[0] = '\0';
    if (!inst_ext_old_id(id)) return 0;
    n = sprintf(text,
        "[Version]\r\nSignature=\"$CHICAGO$\"\r\n"
        "Class=LibUsbDevices\r\nClassGUID={EB781AAF-9C70-4523-A5DF-642A87ECA567}\r\n"
        "Provider=%%Provider%%\r\n[ClassInstall]\r\nAddReg=Class.Reg\r\n"
        "[Class.Reg]\r\nHKR,,,,libusb-win32\r\nHKR,,Icon,,\"-20\"\r\n"
        "[Manufacturer]\r\n%%Provider%%=Devices\r\n"
        "[Devices]\r\n%%DeviceDesc%%=Device,%s\r\n"
        "[Device]\r\nAddReg=Device.Reg\r\n"
        "[Device.Reg]\r\nHKR,,DevLoader,,*WDMKIT\r\n"
        "HKR,,NTMPDriver,,libusb0.sys\r\n"
        "[Device.Services]\r\nAddService=libusb0,2,Service\r\n"
        "[Service]\r\nServiceType=1\r\nStartType=3\r\nErrorControl=1\r\n"
        "ServiceBinary=%%10%%\\System32\\Drivers\\libusb0.sys\r\n"
        "[Strings]\r\nProvider=\"Retro Driver Consortium\"\r\n"
        "DeviceDesc=\"libusb-win32 (RDC)\"\r\n", id);
    if ((size_t)n >= cap) return 0;
    memcpy(out, text, (size_t)n + 1);
    return 1;
}

int inst_ext_old_select(NTI_DRV *d, const char *id)
{
    int i;
    int found = 0;
    for (i = 0; i < d->IdCount; i++) d->Ids[i].Kept = 0;
    if (!inst_ext_old_id(id)) return 0;
    for (i = 0; i < d->IdCount; i++) {
        if (strcmp(d->Ids[i].Id, id) == 0 && d->Ids[i].Sect >= 0) {
            d->Ids[i].Kept = 1;
            found = 1;
        }
    }
    return found;
}

int inst_ext_old_instance(const char *instance, char *id, size_t cap)
{
    size_t i;
    if (cap) id[0] = '\0';
    if (cap < 22 || instance == NULL || strlen(instance) < 23 ||
        instance[21] != '\\') return 0;
    memcpy(id, instance, 21);
    id[21] = '\0';
    if (!inst_ext_old_id(id)) { id[0] = '\0'; return 0; }
    /* The instance is a registry-key leaf, not a file path. In particular,
     * the host's PCI-qualified USB serial includes colons and periods. */
    for (i = 22; instance[i]; i++) {
        unsigned char c = (unsigned char)instance[i];
        if (c < 33 || c > 126 || c == '\\' || c == '"' || c == '|') {
            id[0] = '\0';
            return 0;
        }
    }
    return 1;
}
