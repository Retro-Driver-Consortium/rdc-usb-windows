/* rdcu_inst_nusb.c - the NUSB classifier on Windows 98 SE (design record
 * 0002, section 7): the table of the two supported profiles and the rule.
 * See rdcu_inst_nusb.h. Pure C, no Windows header.
 *
 * Where the table's facts come from. Each SHA-256 was read from the file
 * of that name in the package it is listed under: NUSB 3.3's nusb33e.exe
 * (SHA-256 f1f30a800cf6013eb6f18db775d88e777ddc3924622e6560edd2dcd7b53698d3)
 * and NUSB 3.6's nusb36e.exe
 * (42b13ce440cc6528600a7b085226050d855c50199ecde6cbd6f31cbf83a69621), the
 * two packages docs\testing\usb-stack-detection-facts.md names; the sizes
 * that record read in a 98 SE guest are those of these files. 98 SE's own
 * four USB drivers and its NTMAP.SYS are docs\gap-analysis\frameworks.csv's
 * rows for "98 SE" (4.10.0.2222). 98 SE's own USB.INF and NTMAP.INF stay
 * NUSB_ANY, any bytes that are not a profile's (roadmap question 1362);
 * their bytes as the 98 SE media has them (PRECOPY1.CAB of the 4.10.2222
 * CD whose other files are frameworks.csv's) are inst_nusb_se_media's.
 * No file of NUSB's is in this repository or its package. */

#include <stdio.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_nusb.h"

/* Windows ME inbox files (design record 0142, section 4). */
#define ME_USBSTOR_INF \
    "9917C2476296CDE348554EA5E7D8A4BE469CC8EB23162D2CFF8493987F51B818"
#define ME_USBNTMAP_INF \
    "1F3C8BF9887DB9D69A31CCECF3FDFCEF5BB8082935EC251C69C5EA27D4956326"
#define ME_USBMPHLP \
    "0CF971891BAE64EE35E90181B3659DA0A6A4DC0556BA09BEAAFB5790EBBCA836"

/* 98 SE's own (frameworks.csv). */
#define SE_USBD \
    "0118DB141D3FD7A51C72AB71D575939794FE5985CAF76D7570A352C00AF6F56A"
#define SE_USBHUB \
    "E898B75F2449EB9E5BBCB3FADF7387C9819F1C7D2C6D49BAD83D8236F46AFC31"
#define SE_UHCD \
    "7457D69EBC5D7ED456C8401B19C218A21FE16ADC8BC8E3D0D2C744785654554B"
#define SE_OPENHCI \
    "6E3D33A8868CE146F37EE24556692E477928E57E2B4FE5D4A865DB6200CE401D"
#define SE_NTMAP \
    "6E453D9645A3B674C112A7C7770E5788F3D336E154F20B4F1808991186C53C04"

/* The same file in both packages. */
#define N_USBSTOR \
    "B92A6A1582287867D4950495C0A746F0F5D8831BC311061423F8645073E42D8C"
#define N_USBNTMAP \
    "D1595CDBFDC22925C4E47D1720F117FE6C9BEDA36417BA41A1FD7398878CC6E4"
#define N_USBAUTH \
    "12B09E67A5A9A8A883AB40B91C59BE294F2DDC5940B9780C056176DF04A463D1"
#define N_USBU2A \
    "1C5656DCF3DBBCA97236FC0239537A34AE5A6CA1597F29CADC9C38537B2A7B78"
#define N_USBMPHLP \
    "E8E0604FDDCD1772F1C5CBA99DE9D72D79288D0B303ED3E7BF02D36160698C1C"
#define N_NTMAP \
    "3E94CB12EC6C590D352753A20F8F98EC1E3DFDB2091D2455A9BC72E03F6E943B"
#define N_USBPORT \
    "EEC79B5A4CCE9C40A7D2484AA48F0FBEE7745FC447093D840BBD51A28C3F9B55"
#define N_USBEHCI \
    "E25024B003328562F89D45D96A40E3750418331358B17882EB793D5857507750"
#define N_USBHUB20 \
    "FE9DE344ED8718671CCE2CF719C9123C64D4D8376A5F7EB335F83BBF5B82E0D5"
#define N_USB2UN \
    "5B29E234257EB48B986F257B12443563F8B54C33295999DF5336B2255D9632D2"

const NUSB_FILE instNusbFile[NUSB_FILES] = {
    /* The storage part: left whole by NUSB's own uninstall. */
    { "USBSTOR.SYS", NUSB_DIR_DRIVERS, NUSB_PART_STOR,
      { N_USBSTOR, N_USBSTOR }, NUSB_NO, NULL },
    { "USBNTMAP.SYS", NUSB_DIR_DRIVERS, NUSB_PART_STOR,
      { N_USBNTMAP, N_USBNTMAP }, NUSB_NO, NULL },
    { "USBAUTH.SYS", NUSB_DIR_DRIVERS, NUSB_PART_STOR,
      { N_USBAUTH, N_USBAUTH }, NUSB_NO, NULL },
    { "USBU2A.SYS", NUSB_DIR_DRIVERS, NUSB_PART_STOR,
      { N_USBU2A, N_USBU2A }, NUSB_NO, NULL },
    { "USBMPHLP.PDR", NUSB_DIR_IOS, NUSB_PART_STOR,
      { N_USBMPHLP, N_USBMPHLP }, NUSB_NO, NULL },
    /* 98 SE's own NTMAP.SYS is copied only by its 1394.INF and SBP2.INF
     * (section 7.6): a machine that never had a 1394 controller has none. */
    { "NTMAP.SYS", NUSB_DIR_DRIVERS, NUSB_PART_STOR,
      { N_NTMAP, N_NTMAP }, SE_NTMAP, NULL, 1 },
    { "USBSTOR.INF", NUSB_DIR_INF, NUSB_PART_STOR,
      { "E78B5F2D2D30B039D74D670F09BA41C39BDFCA058B72FD7C22EB7D55F81F0F6B",
        "946BC7D6CACD5572A23A7B72907D53E406D3B5C05125751C394757CD76B67E57" },
      NUSB_NO, "USBSTOR.SYS" },
    { "USBNTMAP.INF", NUSB_DIR_INF, NUSB_PART_STOR,
      { "372D0A4829EAB33CF5C6A1FCA347A3BE45DA82D69A692E89B33D28DC02848657",
        "C22C79C61ED685516047DEB640667657585D65ED40C3A649F31DDB47CCA624FB" },
      NUSB_NO, "USBMPHLP.PDR" },
    { "NTMAP.INF", NUSB_DIR_INF, NUSB_PART_STOR,
      { "D62D69C0591E05F924793F0D7314AC15B80228321160E55317AA2D7D39D71FC4",
        "C4A7476C31DFF7DCF739E4D88459D928D2E5B592F3D7BA3C16E5C9B5688FD546" },
      NUSB_ANY, NULL },
    /* The USB 2.0 part: what NUSB's own uninstall removes. */
    { "USBPORT.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB2,
      { N_USBPORT, N_USBPORT }, NUSB_NO, NULL },
    { "USBEHCI.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB2,
      { N_USBEHCI, N_USBEHCI }, NUSB_NO, NULL },
    { "USBHUB20.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB2,
      { N_USBHUB20, N_USBHUB20 }, NUSB_NO, NULL },
    { "USB2.INF", NUSB_DIR_INF, NUSB_PART_USB2,
      { "8A583C40A063E9CF39F920D1DF4D5288AAB5D0B6F4AA276C93073F9C2D4EA10E",
        "A9C75950F2805A1F00EB1222DE525BEE8EAF0689D88143A9C8078208AF7F1F06" },
      NUSB_NO, "USBEHCI.SYS" },
    { "_USB2UN.INF", NUSB_DIR_INF, NUSB_PART_USB2,
      { N_USB2UN, N_USB2UN }, NUSB_NO, NULL },
    /* The USB 1.1 part: 98 SE's own under 3.3, replaced by 3.6. */
    { "USBD.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB11,
      { SE_USBD,
        "E165029E43579A207D3E2A85169563B2DB8C8F16DFF41BEC2EF1A5E829AB9B25" },
      SE_USBD, NULL, 1 },
    { "USBHUB.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB11,
      { SE_USBHUB,
        "AF0249A41110AB5F1E850AEB285C9722BC4FF0C14CA2B6114E7C70289268C4E5" },
      SE_USBHUB, NULL, 1 },
    { "UHCD.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB11,
      { SE_UHCD,
        "DE598350BD163EA87F28BFF7019C8160D134560F46B7CF74077D668DA89E91D7" },
      SE_UHCD, NULL, 1 },
    { "OPENHCI.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB11,
      { SE_OPENHCI,
        "71D039BB9CF160C6480325D914D3263A655B18619A982B1FB1A37E22D9CC5829" },
      SE_OPENHCI, NULL, 1 },
    { "USBCCGP.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB11,
      { NUSB_NO,
        "4C1B3E8F3F658E356A955108FF84FB5C95244CB2A9D323AA0DFAEF92927C66C5" },
      NUSB_NO, NULL },
    { "WDMSTUB.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB11,
      { NUSB_NO,
        "90B89433C76D50DDDDB32AB261B6D910DA9A51920387144C8608EC7244AE7F2A" },
      NUSB_NO, NULL },
    { "QV2KUX.SYS", NUSB_DIR_DRIVERS, NUSB_PART_USB11,
      { NUSB_NO,
        "D42E03F224F19BC7F1B7110F558FDD7216012F3247CA76CC215C9B377A4FB1B1" },
      NUSB_NO, NULL },
    { "USB.INF", NUSB_DIR_INF, NUSB_PART_USB11,
      { NUSB_ANY,
        "F67BA17B96E557CA206523303335BB66A6F255E08A7997B16930D455EE197839" },
      NUSB_ANY, NULL }
};

static int up(int c)
{
    return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
}

static int eq_nocase(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (up((unsigned char)*a) != up((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static void copy(char *out, size_t cap, const char *s)
{
    size_t n;

    if (cap == 0) {
        return;
    }
    n = strlen(s);
    if (n >= cap) {
        n = cap - 1;
    }
    memcpy(out, s, n);
    out[n] = '\0';
}

static void add(char *out, size_t cap, const char *s)
{
    size_t n = strlen(out);

    if (n < cap) {
        copy(out + n, cap - n, s);
    }
}

int inst_nusb_index(const char *name)
{
    int i;

    for (i = 0; name != NULL && i < NUSB_FILES; i++) {
        if (eq_nocase(name, instNusbFile[i].Name)) {
            return i;
        }
    }
    return -1;
}

void inst_nusb_input_clear(NUSB_INPUT *in)
{
    memset(in, 0, sizeof(*in));
}

void inst_nusb_file(NUSB_INPUT *in, int index, int state, const char *hash)
{
    NUSB_FILE_IN *f;
    char h[65];
    size_t i;

    if (index < 0 || index >= NUSB_FILES) {
        return;
    }
    f = &in->File[index];
    if (state == NUSB_ABSENT) {
        return;                 /* a copy not found adds nothing */
    }
    if (state != NUSB_PRESENT || hash == NULL || strlen(hash) != 64) {
        f->State = NUSB_UNREAD;
        f->Copies++;
        return;
    }
    for (i = 0; i < 64; i++) {
        h[i] = (char)up((unsigned char)hash[i]);
    }
    h[64] = '\0';
    if (f->Copies > 0 && f->State == NUSB_PRESENT &&
        strcmp(f->Hash, h) != 0) {
        f->Differ = 1;
    }
    if (f->State != NUSB_UNREAD) {
        if (f->Copies == 0) {
            memcpy(f->Hash, h, 65);
        }
        f->State = NUSB_PRESENT;
    }
    f->Copies++;
}

/* 1 when the text holds a line that is [Manufacturer], any case. */
static int has_manufacturer(const char *text, size_t n)
{
    static const char want[] = "[MANUFACTURER]";
    size_t i = 0;

    while (i < n) {
        size_t j = 0;

        while (i < n && (text[i] == ' ' || text[i] == '\t')) {
            i++;
        }
        while (i + j < n && want[j] != '\0' &&
               up((unsigned char)text[i + j]) == want[j]) {
            j++;
        }
        if (want[j] == '\0') {
            return 1;
        }
        while (i < n && text[i] != '\n') {
            i++;
        }
        i++;
    }
    return 0;
}

static int name_char(int c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-' ||
           c == '$' || c == '~';
}

/* 1 when the text names file as a word, any case. */
static int names_file(const char *text, size_t n, const char *file)
{
    size_t m = strlen(file);
    size_t i;
    size_t j;

    if (m == 0 || n < m) {
        return 0;
    }
    for (i = 0; i + m <= n; i++) {
        if (i > 0 && name_char((unsigned char)text[i - 1])) {
            continue;
        }
        for (j = 0; j < m; j++) {
            if (up((unsigned char)text[i + j]) != up((unsigned char)file[j])) {
                break;
            }
        }
        if (j == m && (i + m == n || !name_char((unsigned char)text[i + m]))) {
            return 1;
        }
    }
    return 0;
}

int inst_nusb_inf_kind(const char *name, const char *text, size_t n)
{
    int i = inst_nusb_index(name);

    if (i >= 0 && instNusbFile[i].Dir == NUSB_DIR_INF) {
        return i;
    }
    /* RDC's INF can name a table file in a comment. Table names above
     * still count, so a literal USBSTOR.INF is checked by its hash. */
    if (text == NULL || !has_manufacturer(text, n) ||
        inst_inf_provider_is_rdc(text)) {
        return -1;
    }
    for (i = 0; i < NUSB_FILES; i++) {
        if (instNusbFile[i].Dir == NUSB_DIR_INF &&
            instNusbFile[i].KeyFile != NULL &&
            names_file(text, n, instNusbFile[i].KeyFile)) {
            return i;
        }
    }
    return -1;
}

/* The file name at the end of a path. */
static const char *base_name(const char *path)
{
    const char *b = path;

    for (; *path != '\0'; path++) {
        if (*path == '\\' || *path == '/' || *path == ':') {
            b = path + 1;
        }
    }
    return b;
}

void inst_nusb_inf_copy(NUSB_INPUT *in, const char *name, int kind,
                        int state, const char *hash)
{
    const char *b;

    if (kind < 0 || kind >= NUSB_FILES ||
        instNusbFile[kind].Dir != NUSB_DIR_INF) {
        return;
    }
    inst_nusb_file(in, kind, state, hash);
    if (state == NUSB_ABSENT || name == NULL) {
        return;
    }
    b = base_name(name);
    if (in->InfSeenCount < NUSB_INF_SEEN && strlen(b) < NUSB_INF_NAME) {
        copy(in->InfSeen[in->InfSeenCount], NUSB_INF_NAME, b);
        in->InfSeenKind[in->InfSeenCount] = kind;
        in->InfSeenCount++;
    } else {
        in->InfSeenMore++;
    }
}

int inst_nusb_inf_named(const NUSB_INPUT *in, const char *infPath)
{
    const char *b;
    int i;

    if (infPath == NULL || infPath[0] == '\0') {
        return -1;
    }
    b = base_name(infPath);
    for (i = 0; i < in->InfSeenCount; i++) {
        if (eq_nocase(b, in->InfSeen[i])) {
            return in->InfSeenKind[i];
        }
    }
    if (in->InfSeenMore > 0) {
        return -2;
    }
    /* Read by inst_nusb_file alone, with no names kept: one of the
     * table's INFs under its own name, there. */
    i = inst_nusb_index(b);
    if (in->InfSeenCount == 0 && i >= 0 &&
        instNusbFile[i].Dir == NUSB_DIR_INF &&
        in->File[i].State == NUSB_PRESENT) {
        return i;
    }
    return -1;
}

/* 98 SE's own bytes, from the 98 SE CD (4.10.2222), PRECOPY1.CAB:
 * USB.INF 24,922 bytes, NTMAP.INF 1,343 bytes. */
const char *inst_nusb_se_media(int index)
{
    static const char usbInf[] =
        "3D9DAD93CD26FD4C2D87A6B95C5D5B2231DEB113A6A7AD21326F9BA8FD3622F0";
    static const char ntmapInf[] =
        "D7FC534E1440A079007E5A6B5408D54627F6CBF3CEF91E104155D09834F54183";

    if (index < 0 || index >= NUSB_FILES) {
        return NULL;
    }
    if (eq_nocase(instNusbFile[index].Name, "USB.INF")) {
        return usbInf;
    }
    if (eq_nocase(instNusbFile[index].Name, "NTMAP.INF")) {
        return ntmapInf;
    }
    return NULL;
}

/* Calls fn for each name in a filter value: names separated by NULs,
 * commas or blanks. Returns the count of names. */
typedef void (*NUSB_NAME_FN)(void *ctx, const char *name);

static int each_name(const char *v, size_t n, NUSB_NAME_FN fn, void *ctx)
{
    char name[260];     /* a path, whose file name is taken */
    size_t i = 0;
    size_t j;
    int count = 0;

    if (v == NULL) {
        return 0;
    }
    while (i < n) {
        while (i < n && (v[i] == '\0' || v[i] == ',' || v[i] == ' ' ||
                         v[i] == '\t')) {
            i++;
        }
        j = 0;
        while (i < n && v[i] != '\0' && v[i] != ',' && v[i] != ' ' &&
               v[i] != '\t') {
            if (j + 1 < sizeof(name)) {
                name[j++] = v[i];
            } else {
                j = sizeof(name);   /* too long for any file of the table */
            }
            i++;
        }
        if (j == 0) {
            continue;
        }
        if (j >= sizeof(name)) {
            name[0] = '?';
            j = 1;
        }
        name[j] = '\0';
        fn(ctx, base_name(name));
        count++;
    }
    return count;
}

typedef struct NUSB_VALUE_CTX {
    const char *File;
    int Match;          /* entries that are the file */
} NUSB_VALUE_CTX;

static void value_name(void *p, const char *name)
{
    NUSB_VALUE_CTX *c = (NUSB_VALUE_CTX *)p;

    if (eq_nocase(name, c->File)) {
        c->Match++;
    }
}

/* A driver value read as entries (separated as each_name separates them,
 * each entry's folder ignored, any case): 1 when it is the file alone, 2
 * when the file is among other entries (a list), 0 when no entry is it. */
static int value_is(const char *value, const char *file)
{
    NUSB_VALUE_CTX c;
    int n;

    if (value == NULL || value[0] == '\0') {
        return 0;
    }
    c.File = file;
    c.Match = 0;
    n = each_name(value, strlen(value), value_name, &c);
    if (c.Match == 0) {
        return 0;
    }
    return n == 1 ? 1 : 2;
}

typedef struct NUSB_FILTER_CTX {
    const NUSB_INPUT *In;
    int Gone;           /* names a table binary that is absent */
    int Foreign;        /* names a file that is no table binary */
    int NtMap;          /* names USBNTMAP.SYS */
} NUSB_FILTER_CTX;

static void filter_name(void *p, const char *name)
{
    NUSB_FILTER_CTX *c = (NUSB_FILTER_CTX *)p;
    int k = inst_nusb_index(name);

    if (k < 0 || instNusbFile[k].Dir == NUSB_DIR_INF) {
        c->Foreign++;
        return;
    }
    if (c->In->File[k].State == NUSB_ABSENT) {
        c->Gone++;
    }
    if (eq_nocase(name, "USBNTMAP.SYS")) {
        c->NtMap++;
    }
}

static void filters(const NUSB_INPUT *in, const NUSB_DEV *d, int upperOnly,
                    NUSB_FILTER_CTX *c)
{
    memset(c, 0, sizeof(*c));
    c->In = in;
    each_name(d->Upper, d->Upper != NULL ? d->UpperBytes : 0, filter_name,
              c);
    if (!upperOnly) {
        each_name(d->Lower, d->Lower != NULL ? d->LowerBytes : 0,
                  filter_name, c);
    }
}

static int bound(const NUSB_INPUT *in, const NUSB_DEV *devs, int n, int i,
                 int depth)
{
    const NUSB_DEV *d = &devs[i];
    const char *file;
    const char *loader;
    int inf;
    int v;
    NUSB_FILTER_CTX c;

    if (d->Package && d->Role != NUSB_ROLE_UAS) {
        return NUSB_B_SKIP;
    }
    /* A disk unit under a device that is the package's is the package's
     * path too. */
    if (d->Role == NUSB_ROLE_DISK && depth == 0 && d->Parent >= 0 &&
        d->Parent < n && d->Parent != i &&
        bound(in, devs, n, d->Parent, 1) == NUSB_B_SKIP) {
        return NUSB_B_SKIP;
    }
    if (d->Unread) {
        return NUSB_B_UNREAD;
    }
    if (d->Rdc) {
        return NUSB_B_RDC;
    }
    if (d->Role == NUSB_ROLE_UAS) {
        return NUSB_B_SKIP;
    }
    if (d->Role == NUSB_ROLE_DISK && d->Parent >= 0 && d->Parent < n &&
        devs[d->Parent].Role == NUSB_ROLE_UAS) {
        return NUSB_B_ODD;
    }
    if (!d->HasDriver) {
        return NUSB_B_NONE;
    }
    if (d->Driver == NULL || d->Driver[0] == '\0') {
        /* No driver file named: none where nothing loads one (NUSB's own
         * USBSTOR_BULKNO section sets nothing), another where a loader is
         * named (a VxD's). */
        return (d->DevLoader == NULL || d->DevLoader[0] == '\0' ||
                d->Problem == 28UL) ? NUSB_B_NONE : NUSB_B_OTHER;
    }
    if (d->Role == NUSB_ROLE_EHCI) {
        return value_is(d->Driver, "USBEHCI.SYS") == 1 ? NUSB_B_NUSB :
               NUSB_B_OTHER;
    }
    if (d->Role == NUSB_ROLE_USB) {
        file = "USBSTOR.SYS";
        loader = "*NTKERN";
        inf = inst_nusb_index("USBSTOR.INF");
    } else {
        file = "USBMPHLP.PDR";
        loader = "*IOS";
        inf = inst_nusb_index("USBNTMAP.INF");
    }
    v = value_is(d->Driver, file);
    if (v == 0) {
        return NUSB_B_OTHER;
    }
    if (v == 2 || d->DevLoader == NULL || !eq_nocase(d->DevLoader, loader)) {
        return NUSB_B_ODD;
    }
    v = inst_nusb_inf_named(in, d->InfPath);
    if (v == -2) {
        return NUSB_B_UNREAD;
    }
    if (v != inf) {
        return NUSB_B_ODD;
    }
    if (d->Role == NUSB_ROLE_USB) {
        filters(in, d, 1, &c);
        if (c.NtMap == 0) {
            return NUSB_B_ODD;
        }
    }
    if (d->Role == NUSB_ROLE_UAS_UNIT) {
        const NUSB_DEV *parent;

        if (d->Parent < 0 || d->Parent >= n || d->Parent == i) {
            return NUSB_B_ODD;
        }
        parent = &devs[d->Parent];
        if (parent->Role != NUSB_ROLE_UAS || parent->Unread || !parent->Rdc ||
            parent->Upper == NULL || parent->UpperBytes != sizeof("USBNTMAP.SYS") ||
            parent->Upper[sizeof("USBNTMAP.SYS") - 1] != '\0' ||
            !eq_nocase(parent->Upper, "USBNTMAP.SYS")) {
            return NUSB_B_ODD;
        }
        return NUSB_B_RDC;
    }
    if (in->Me) {
        const NUSB_FILE_IN *image = &in->File[inst_nusb_index(file)];
        const NUSB_FILE_IN *model = &in->File[inf];
        int disk = d->Role == NUSB_ROLE_DISK;

        if (image->State == NUSB_PRESENT && !image->Differ &&
            strcmp(image->Hash, disk ? ME_USBMPHLP : N_USBSTOR) == 0 &&
            model->State == NUSB_PRESENT && !model->Differ &&
            strcmp(model->Hash, disk ? ME_USBNTMAP_INF : ME_USBSTOR_INF) == 0) {
            return NUSB_B_ME;
        }
    }
    return NUSB_B_NUSB;
}

int inst_nusb_dev_bound(const NUSB_INPUT *in, const NUSB_DEV *devs, int n,
                        int i)
{
    if (devs == NULL || i < 0 || i >= n) {
        return NUSB_B_UNREAD;
    }
    return bound(in, devs, n, i, 0);
}

void inst_nusb_bindings(NUSB_INPUT *in, const NUSB_DEV *devs, int n)
{
    NUSB_FILTER_CTX c;
    int i;
    int b;
    int pb;

    for (i = 0; devs != NULL && i < n; i++) {
        const NUSB_DEV *d = &devs[i];

        b = bound(in, devs, n, i, 0);
        if (b == NUSB_B_SKIP) {
            continue;
        }
        if (b == NUSB_B_UNREAD) {
            in->Unread++;
            continue;
        }
        if (d->Role == NUSB_ROLE_EHCI) {
            if (b == NUSB_B_NUSB) {
                in->EhciNusb++;
            }
        } else if (b == NUSB_B_ODD ||
                   (d->Role == NUSB_ROLE_UAS_UNIT && b != NUSB_B_RDC)) {
            in->StorOdd++;
        } else if (d->Role == NUSB_ROLE_USB) {
            if (b == NUSB_B_NUSB) {
                in->StorNusb++;
            } else if (b == NUSB_B_RDC) {
                in->StorOurs++;
            } else if (b == NUSB_B_OTHER) {
                in->StorOther++;
            } else if (b != NUSB_B_ME) {
                in->StorFree++;
            }
        } else if (b == NUSB_B_NUSB) {
            in->UnitNusb++;
        } else if (b == NUSB_B_OTHER) {
            in->UnitOther++;
        }
        /* Parent and child together: a disk unit on USBMPHLP.PDR under a
         * USB device that is not on USBSTOR.SYS, or the reverse. */
        if (d->Role == NUSB_ROLE_DISK && d->Parent >= 0 && d->Parent < n &&
            d->Parent != i && devs[d->Parent].Role == NUSB_ROLE_USB) {
            pb = bound(in, devs, n, d->Parent, 0);
            if (pb != NUSB_B_UNREAD &&
                (pb == NUSB_B_NUSB || pb == NUSB_B_ME) !=
                (b == NUSB_B_NUSB || b == NUSB_B_ME)) {
                in->Split++;
            }
        }
        filters(in, d, 0, &c);
        in->FilterGone += c.Gone;
        if (b == NUSB_B_NUSB || b == NUSB_B_ME) {
            in->FilterForeign += c.Foreign;
        }
    }
}

const char *inst_nusb_bound_name(int bound)
{
    static const char *const names[] = {
        "no driver", "NUSB's, as its INF sets it", "another driver",
        "NUSB's file, not as NUSB's INF sets it", "the RDC storage driver",
        "not read", "this package's", "Windows ME inbox storage"
    };

    return bound >= 0 && bound <= NUSB_B_ME ? names[bound] : "?";
}

int inst_nusb_role(int ehci, int bulk, int unit)
{
    if (ehci) {
        return NUSB_ROLE_EHCI;
    }
    if (bulk) {
        return NUSB_ROLE_USB;
    }
    return unit ? NUSB_ROLE_DISK : -1;
}

const char *inst_nusb_rdc_file(int role)
{
    return role == NUSB_ROLE_USB ? "rdcumsc.sys" :
           role == NUSB_ROLE_DISK ? "rdcumsio.pdr" :
           role == NUSB_ROLE_UAS ? "rdcuas.sys" :
           role == NUSB_ROLE_UAS_UNIT ? "rdcuasio.pdr" : NULL;
}

/* A value as read: the text where it was read under a key that is there,
 * else none. */
static const char *read_text(int keyRd, int rd, const char *v)
{
    return keyRd == NUSB_RD_READ && rd == NUSB_RD_READ && v != NULL ? v :
           "";
}

/* 1 when the device is on this project's storage driver (design record
 * 0002, section 7.8.1): the USB device's NTMPDriver names rdcumsc.sys alone
 * through rdcumsc.inf, or the disk unit's PortDriver rdcumsio.pdr alone
 * through rdcumsio.inf. The file name is matched as a whole entry, any
 * case, its folder ignored; the INF by its file name, any case, alone or
 * after the provider's name, as Windows keeps it in INF\OTHER. */
static int stor_ours(int role, const char *driver, const char *inf)
{
    const char *file = inst_nusb_rdc_file(role);
    const char *infName;

    if (role == NUSB_ROLE_USB) {
        infName = "rdcumsc.inf";
    } else if (role == NUSB_ROLE_DISK) {
        infName = "rdcumsio.inf";
    } else if (role == NUSB_ROLE_UAS) {
        infName = "rdcuas.inf";
    } else if (role == NUSB_ROLE_UAS_UNIT) {
        infName = "rdcuasio.inf";
    } else {
        return 0;
    }
    if (value_is(driver, file) != 1 || inf == NULL) {
        return 0;
    }
    inf = base_name(inf);
    if (strlen(inf) == sizeof("Retro Driver Consortium") - 1 + strlen(infName) &&
        eq_nocase(inf + sizeof("Retro Driver Consortium") - 1, infName)) {
        char provider[sizeof("Retro Driver Consortium")];

        copy(provider, sizeof(provider), inf);
        return eq_nocase(provider, "Retro Driver Consortium");
    }
    return eq_nocase(inf, infName);
}

void inst_nusb_dev_fill(NUSB_DEV *d, const NUSB_READ *r)
{
    memset(d, 0, sizeof(*d));
    d->Role = r->Role;
    d->Parent = -1;
    d->Package = r->Package;
    d->Problem = r->Problem;
    d->HasDriver = r->Key == NUSB_RD_READ;
    /* A value of a key that is not there is not read, and cannot fail. */
    d->Unread = r->Key == NUSB_RD_UNREAD ||
                (r->Key == NUSB_RD_READ &&
                 (r->LoaderRd == NUSB_RD_UNREAD ||
                  r->DriverRd == NUSB_RD_UNREAD ||
                  r->InfRd == NUSB_RD_UNREAD)) ||
                r->UpperRd == NUSB_RD_UNREAD || r->LowerRd == NUSB_RD_UNREAD ||
                ((r->Role == NUSB_ROLE_DISK || r->Role == NUSB_ROLE_UAS_UNIT) &&
                 r->ParentRd == NUSB_RD_UNREAD);
    d->DevLoader = read_text(r->Key, r->LoaderRd, r->Loader);
    d->Driver = read_text(r->Key, r->DriverRd, r->Driver);
    d->InfPath = read_text(r->Key, r->InfRd, r->InfPath);
    /* A value not read is empty, so no device matches (design record 0002,
     * section 7.8.1). */
    d->Rdc = stor_ours(r->Role, d->Driver, d->InfPath);
    if (r->UpperRd == NUSB_RD_READ && r->Upper != NULL) {
        d->Upper = r->Upper;
        d->UpperBytes = r->UpperBytes;
    }
    if (r->LowerRd == NUSB_RD_READ && r->Lower != NULL) {
        d->Lower = r->Lower;
        d->LowerBytes = r->LowerBytes;
    }
}

int inst_nusb_rd_key(unsigned long err)
{
    /* ERROR_SUCCESS; ERROR_FILE_NOT_FOUND. */
    return err == 0UL ? NUSB_RD_READ : err == 2UL ? NUSB_RD_NOT :
           NUSB_RD_UNREAD;
}

int inst_nusb_rd_filter(unsigned long err, unsigned long type,
                        unsigned long n, unsigned long cap)
{
    if (err == 2UL) {
        return NUSB_RD_NOT;
    }
    /* REG_SZ, REG_BINARY, REG_MULTI_SZ; two bytes of cap kept for the
     * NULs after the value, and a value that fills the rest may be cut. */
    if (err != 0UL || (type != 1UL && type != 3UL && type != 7UL) ||
        cap < 3UL || n > cap - 3UL) {
        return NUSB_RD_UNREAD;
    }
    return NUSB_RD_READ;
}

/* What one record holds as read; its NUSB_DEV points into it. */
typedef struct NUSB_BUF {
    char Loader[64];
    char Driver[NUSB_VALUE_CHARS];
    char Inf[NUSB_VALUE_CHARS];
    char Upper[NUSB_FILTER_BYTES];
    char Lower[NUSB_FILTER_BYTES];
    char Parent[NUSB_VALUE_CHARS];
    const char *Id;
} NUSB_BUF;

/* A string value as read, kept terminated whatever the reader did. */
static int read_value(const NUSB_REG *reg, const char *path,
                      const char *name, char *buf, size_t cap)
{
    int rd;

    buf[0] = '\0';
    rd = reg->Text(reg->Ctx, path, name, buf, cap);
    buf[cap - 1] = '\0';
    if (rd != NUSB_RD_READ) {
        buf[0] = '\0';
    }
    return rd == NUSB_RD_READ || rd == NUSB_RD_NOT ? rd : NUSB_RD_UNREAD;
}

/* A filter value as read: its bytes and the two NULs after them, or
 * unread where the reader says more than the buffer keeps for that. */
static int read_filter(const NUSB_REG *reg, const char *id, const char *name,
                       char *buf, size_t cap, size_t *bytes)
{
    int rd;

    *bytes = 0;
    memset(buf, 0, cap);
    rd = reg->Filter(reg->Ctx, id, name, buf, cap, bytes);
    if (rd == NUSB_RD_READ && *bytes + 2 > cap) {
        rd = NUSB_RD_UNREAD;
    }
    if (rd != NUSB_RD_READ) {
        *bytes = 0;
        buf[0] = '\0';
        return rd == NUSB_RD_NOT ? NUSB_RD_NOT : NUSB_RD_UNREAD;
    }
    buf[*bytes] = '\0';
    buf[*bytes + 1] = '\0';
    return NUSB_RD_READ;
}

/* Device dv's record: 1 made, 0 not one of the three roles. */
static int dev_read(const NUSB_REG *reg, const NUSB_DEVIN *dv, NUSB_DEV *nd,
                    NUSB_BUF *b)
{
    NUSB_READ r;

    memset(&r, 0, sizeof(r));
    r.Role = dv->Uas ? NUSB_ROLE_UAS : dv->UasUnit ? NUSB_ROLE_UAS_UNIT :
             inst_nusb_role(dv->Ehci, dv->Bulk, dv->Unit);
    if (r.Role < 0) {
        return 0;
    }
    /* A Bulk-Only device one of this package's INFs matches (a UAS drive)
     * is the package's, and so is a disk unit under it. */
    r.Package = (r.Role == NUSB_ROLE_USB || r.Role == NUSB_ROLE_UAS) &&
                dv->PackageInf;
    r.Problem = dv->Problem;
    b->Id = dv->Id;
    /* The driver key the Enum entry names: none named, or one that is not
     * there, is no driver (question 1540); one that will not open, or
     * whose path cannot be built, is a failed read. */
    r.Key = NUSB_RD_NOT;
    if (dv->DriverNamed) {
        r.Key = dv->KeyPath == NULL ? NUSB_RD_UNREAD :
                reg->Key(reg->Ctx, dv->KeyPath);
        if (r.Key != NUSB_RD_READ && r.Key != NUSB_RD_NOT) {
            r.Key = NUSB_RD_UNREAD;
        }
    }
    if (r.Key == NUSB_RD_READ) {
        r.LoaderRd = read_value(reg, dv->KeyPath, "DevLoader", b->Loader,
                                sizeof(b->Loader));
        r.Loader = b->Loader;
        r.DriverRd = read_value(reg, dv->KeyPath,
                                (r.Role == NUSB_ROLE_DISK ||
                                 r.Role == NUSB_ROLE_UAS_UNIT) ?
                                "PortDriver" : "NTMPDriver", b->Driver,
                                sizeof(b->Driver));
        r.Driver = b->Driver;
        r.InfRd = read_value(reg, dv->KeyPath, "InfPath", b->Inf,
                             sizeof(b->Inf));
        r.InfPath = b->Inf;
    }
    r.UpperRd = read_filter(reg, dv->Id, "UpperFilters", b->Upper,
                            sizeof(b->Upper), &r.UpperBytes);
    r.Upper = b->Upper;
    r.LowerRd = read_filter(reg, dv->Id, "LowerFilters", b->Lower,
                            sizeof(b->Lower), &r.LowerBytes);
    r.Lower = b->Lower;
    if (r.Role == NUSB_ROLE_DISK || r.Role == NUSB_ROLE_UAS_UNIT) {
        /* Its USB device: the devnode's parent (question 1539). */
        b->Parent[0] = '\0';
        if (!reg->Parent(reg->Ctx, dv->Id, b->Parent, sizeof(b->Parent))) {
            b->Parent[0] = '\0';
        }
        b->Parent[sizeof(b->Parent) - 1] = '\0';
        r.ParentRd = b->Parent[0] != '\0' ? NUSB_RD_READ : NUSB_RD_UNREAD;
    }
    inst_nusb_dev_fill(nd, &r);
    /* An INF Windows' own device installer took is in INF\OTHER under the
     * provider's name before its own, and the driver key names it by its
     * short name (RETROD~4.INF), so only its text says whose it is. */
    if (!nd->Rdc && !nd->Unread && reg->RdcInf != NULL &&
        inst_nusb_rdc_file(r.Role) != NULL &&
        value_is(nd->Driver, inst_nusb_rdc_file(r.Role)) == 1 &&
        nd->InfPath[0] != '\0') {
        nd->Rdc = reg->RdcInf(reg->Ctx, base_name(nd->InfPath), r.Role);
    }
    return 1;
}

/* Each string of a filter value, in the log. */
static void log_filter(const NUSB_REG *reg, const char *id, const char *name,
                       const char *v, size_t n)
{
    char line[NUSB_VALUE_CHARS * 2 + NUSB_FILTER_BYTES];
    size_t off;

    for (off = 0; v != NULL && off < n; off += strlen(v + off) + 1) {
        if (v[off] != '\0') {
            line[0] = '\0';
            add(line, sizeof(line), "nusb: ");
            add(line, sizeof(line), id);
            add(line, sizeof(line), " ");
            add(line, sizeof(line), name);
            add(line, sizeof(line), ": ");
            add(line, sizeof(line), v + off);
            reg->Log(reg->Ctx, line);
        }
    }
}

int inst_nusb_read_devs(const NUSB_REG *reg, NUSB_INPUT *in)
{
    char line[NUSB_VALUE_CHARS * 6];
    char num[48];
    NUSB_DEVIN dv;
    NUSB_DEV *nd;
    NUSB_BUF *nb;
    const char **ids;
    size_t cnt = (size_t)(reg->Count > 0 ? reg->Count : 1);
    int n = 0;
    int i;
    int b;

    nd = (NUSB_DEV *)reg->Alloc(cnt * sizeof(*nd));
    nb = (NUSB_BUF *)reg->Alloc(cnt * sizeof(*nb));
    ids = (const char **)reg->Alloc(cnt * sizeof(*ids));
    if (nd == NULL || nb == NULL || ids == NULL) {
        /* Nothing judged: a failed read, so never cleanly absent. */
        reg->Log(reg->Ctx, "nusb: no memory for the devices' records");
        in->Unread++;
        if (nd != NULL) {
            reg->Free(nd);
        }
        if (nb != NULL) {
            reg->Free(nb);
        }
        if (ids != NULL) {
            reg->Free((void *)ids);
        }
        return 0;
    }
    for (i = 0; i < reg->Count; i++) {
        memset(&dv, 0, sizeof(dv));
        if (!reg->Dev(reg->Ctx, i, &dv) || dv.Id == NULL) {
            continue;
        }
        if (dev_read(reg, &dv, &nd[n], &nb[n])) {
            ids[n] = nb[n].Id;
            n++;
        }
    }
    for (i = 0; i < n; i++) {
        if (nd[i].Role == NUSB_ROLE_DISK || nd[i].Role == NUSB_ROLE_UAS_UNIT) {
            nd[i].Parent = inst_nusb_parent(ids, n, nb[i].Parent);
        }
    }
    inst_nusb_bindings(in, nd, n);
    for (i = 0; i < n; i++) {
        b = inst_nusb_dev_bound(in, nd, n, i);
        line[0] = '\0';
        add(line, sizeof(line), "nusb: ");
        add(line, sizeof(line), nb[i].Id);
        sprintf(num, " role %d, problem %lu, loader ", nd[i].Role,
                nd[i].Problem);
        add(line, sizeof(line), num);
        add(line, sizeof(line), nd[i].DevLoader[0] ? nd[i].DevLoader : "none");
        add(line, sizeof(line), ", driver ");
        add(line, sizeof(line), nd[i].Driver[0] ? nd[i].Driver : "none");
        add(line, sizeof(line), ", InfPath ");
        add(line, sizeof(line), nd[i].InfPath[0] ? nd[i].InfPath : "none");
        add(line, sizeof(line), ", parent ");
        add(line, sizeof(line), (nd[i].Role != NUSB_ROLE_DISK &&
                                 nd[i].Role != NUSB_ROLE_UAS_UNIT) ? "-" :
                                nd[i].Parent >= 0 ? ids[nd[i].Parent] :
                                nb[i].Parent[0] ? nb[i].Parent : "unread");
        add(line, sizeof(line), ": ");
        add(line, sizeof(line), inst_nusb_bound_name(b));
        reg->Log(reg->Ctx, line);
        log_filter(reg, nb[i].Id, "UpperFilters", nd[i].Upper,
                   nd[i].UpperBytes);
        log_filter(reg, nb[i].Id, "LowerFilters", nd[i].Lower,
                   nd[i].LowerBytes);
    }
    reg->Free(nd);
    reg->Free(nb);
    reg->Free((void *)ids);
    return n;
}

int inst_nusb_parent(const char *const *ids, int n, const char *parentId)
{
    int i;

    if (ids == NULL || parentId == NULL || parentId[0] == '\0') {
        return -1;
    }
    for (i = 0; i < n; i++) {
        if (ids[i] != NULL && eq_nocase(ids[i], parentId)) {
            return i;
        }
    }
    return -1;
}

/* 98 first edition's own four USB drivers (frameworks.csv, "98 FE", 4.10.0.1998;
 * design record 0226): NUSB does not install there, so these are the system's
 * own bytes with no NUSB. */
#define FE_USBD     "25E843C95221CF5A6A464F2373E7F99F7164A1A451E2E1EE670FF81E1A4A9C59"
#define FE_USBHUB     "20F095F3E9DCD79BC8E42E2CE9BDAE8E1C8E0BA0F21F6DF860B8D134356D585F"
#define FE_UHCD     "2199CB6C2930BBE64E5260B16C3B78AFC78759F1064A32A43FED225A96C67FFB"
#define FE_OPENHCI     "2E672222C6BAEE0E81194795B244BAF6B90D74BB8F144F348157B2ACD31A1B27"

/* The system's own bytes of file i: 98 SE's (the table), or the first
 * edition's where the input says that is the system. */
static const char *se_hash(const NUSB_INPUT *in, int i)
{
    if (in->Fe) {
        const char *n = instNusbFile[i].Name;

        if (eq_nocase(n, "USBD.SYS")) return FE_USBD;
        if (eq_nocase(n, "USBHUB.SYS")) return FE_USBHUB;
        if (eq_nocase(n, "UHCD.SYS")) return FE_UHCD;
        if (eq_nocase(n, "OPENHCI.SYS")) return FE_OPENHCI;
        /* The first edition has no NTMAP.SYS (frameworks.csv). */
        if (eq_nocase(n, "NTMAP.SYS")) return NUSB_NO;
    }
    return instNusbFile[i].Se;
}

/* 1 when what was read of file i is what want says: NUSB_NO absent,
 * NUSB_ANY bytes that are no profile's (98 SE's own INF, whose bytes this
 * table does not hold; a missing one is not NUSB's doing either), else
 * present with that hash; and where the hash is 98 SE's own of a file 98 SE
 * puts in place only with the first device that needs it, absent too. */
static int is(const NUSB_INPUT *in, int i, const char *want)
{
    const NUSB_FILE_IN *f = &in->File[i];
    int p;

    if (f->State == NUSB_UNREAD) {
        return 0;
    }
    if (want[0] == '\0') {
        return f->State == NUSB_ABSENT;
    }
    if (f->State != NUSB_PRESENT) {
        /* 98 SE's own copy, not yet put in place (SeMayLack). */
        return want[0] == '*' ||
               (instNusbFile[i].SeMayLack && se_hash(in, i)[0] != '*' &&
                strcmp(want, se_hash(in, i)) == 0);
    }
    if (want[0] != '*') {
        return strcmp(f->Hash, want) == 0;
    }
    for (p = 0; p < NUSB_98SE_PROFILES; p++) {
        if (instNusbFile[i].Hash[p][0] != '*' &&
            strcmp(f->Hash, instNusbFile[i].Hash[p]) == 0) {
            return 0;
        }
    }
    return 1;
}

/* 1 when file i's bytes are those of some profile or of 98 SE. */
static int known(const NUSB_INPUT *in, int i)
{
    int p;

    if (in->File[i].State != NUSB_PRESENT) {
        return 1;
    }
    for (p = 0; p < NUSB_98SE_PROFILES; p++) {
        if (is(in, i, instNusbFile[i].Hash[p])) {
            return 1;
        }
    }
    return is(in, i, se_hash(in, i));
}

/* 1 when file i is one 98 itself has (its USB 1.1 drivers and NTMAP.SYS)
 * in bytes of no profile and not 98's first ones, as Microsoft's later
 * versions of them are, which its updates and packages made of those
 * install. The bytes are not known here; but none of these files is a USB
 * storage driver, so whatever they are they say nothing of one (issue
 * 0126). A file whose copies differ, or one not read, is not this. */
static int updated(const NUSB_INPUT *in, int i)
{
    return instNusbFile[i].SeMayLack && in->File[i].State == NUSB_PRESENT &&
           !in->File[i].Differ && !known(in, i);
}

/* A part against a profile (NUSB_P_NONE: against 98 SE alone). */
static int part_state(const NUSB_INPUT *in, int profile, int part)
{
    int i;
    int all = 1;
    int se = 1;
    int foreign = 0;

    for (i = 0; i < NUSB_FILES; i++) {
        if (instNusbFile[i].Part != part) {
            continue;
        }
        if (in->File[i].State == NUSB_UNREAD) {
            return NUSB_PS_UNREAD;
        }
        if (!is(in, i, se_hash(in, i))) {
            se = 0;
        }
        if (profile == NUSB_P_NONE ||
            !is(in, i, instNusbFile[i].Hash[profile])) {
            all = 0;
        }
        if (!known(in, i) || in->File[i].Differ) {
            foreign = 1;
        }
    }
    if (se) {
        return NUSB_PS_ABSENT;
    }
    if (all && !foreign) {
        return NUSB_PS_WHOLE;
    }
    return foreign ? NUSB_PS_FOREIGN : NUSB_PS_PARTIAL;
}

/* 1 when every file of the part is as the profile has it (which for 3.3's
 * USB 1.1 part is as 98 SE has it). */
static int part_ok(const NUSB_INPUT *in, int profile, int part)
{
    int i;

    for (i = 0; i < NUSB_FILES; i++) {
        if (instNusbFile[i].Part == part &&
            (in->File[i].Differ ||
             !is(in, i, instNusbFile[i].Hash[profile]))) {
            return 0;
        }
    }
    return 1;
}

static int part_gone(const NUSB_INPUT *in, int part)
{
    int i;

    for (i = 0; i < NUSB_FILES; i++) {
        if (instNusbFile[i].Part == part &&
            in->File[i].State != NUSB_ABSENT) {
            return 0;
        }
    }
    return 1;
}

static void item(NUSB_RESULT *r, const char *text)
{
    if (r->ItemCount < NUSB_ITEMS) {
        copy(r->Item[r->ItemCount++], NUSB_ITEM_CHARS, text);
    } else {
        r->ItemsMore++;
    }
}

int inst_nusb_uas_unit(const char *id, int removable)
{
    if (inst_starts(id, "RDCUUAS\\IosCdRom\\") ||
        inst_starts(id, "RDCUUAS\\CdRom")) {
        return NUSB_UAS_OPTICAL;
    }
    if (!inst_uas_ios_disk(id) && !inst_starts(id, "RDCUUAS\\Disk")) {
        return NUSB_UAS_UNKNOWN;
    }
    return removable < 0 ? NUSB_UAS_UNKNOWN :
           removable ? NUSB_UAS_REMOVABLE : NUSB_UAS_FIXED;
}

int inst_nusb_uas_profile(const NUSB_RESULT *r, int me)
{
    return r->Outcome == NUSB_COHERENT &&
           (me ? r->Profile == NUSB_P_ME :
            (r->Profile == NUSB_P_33 || r->Profile == NUSB_P_36));
}

const char *inst_nusb_uas_plan(int mapped, unsigned units, unsigned fixed,
                               int incomplete, int profile)
{
    if (mapped) {
        return "Windows Map is configured. It serves fixed disks only.";
    }
    if (units & NUSB_UAS_OPTICAL) {
        return "Windows Map requires fixed disks only.\n"
               "This UAS device also has an optical drive.";
    }
    if (units & NUSB_UAS_REMOVABLE) {
        return "Windows Map requires fixed disks only.\n"
               "This UAS device also has removable storage.";
    }
    if (!profile) {
        return "Windows Map requires a verified Windows mapper stack.";
    }
    if (!fixed || incomplete) {
        return "Setup could not verify that all UAS units are fixed disks.";
    }
    return "Windows Map switching is unavailable in this installer.";
}

const char *inst_nusb_profile_name(int profile)
{
    if (profile == NUSB_P_ME) {
        return "Windows ME inbox";
    }
    return profile == NUSB_P_33 ? "3.3" : profile == NUSB_P_36 ? "3.6" : "";
}

/* The profile what was read is nearest to: the one whose storage part is
 * whole, else whose USB 2.0 part is, else whose USBSTOR.INF or USB2.INF is
 * there. */
static int nearest(const NUSB_INPUT *in)
{
    int p;
    int k;
    int i;

    for (k = NUSB_PART_STOR; k <= NUSB_PART_USB2; k++) {
        for (p = NUSB_98SE_PROFILES - 1; p >= 0; p--) {
            if (part_ok(in, p, k) && (p == NUSB_P_33 ||
                                      part_ok(in, p, NUSB_PART_USB11))) {
                return p;
            }
        }
    }
    for (k = NUSB_PART_STOR; k <= NUSB_PART_USB2; k++) {
        for (p = 0; p < NUSB_98SE_PROFILES; p++) {
            if (part_ok(in, p, k)) {
                return p;
            }
        }
    }
    for (i = 0; i < NUSB_FILES; i++) {
        if (instNusbFile[i].Dir != NUSB_DIR_INF ||
            instNusbFile[i].KeyFile == NULL) {
            continue;
        }
        for (p = 0; p < NUSB_98SE_PROFILES; p++) {
            if (in->File[i].State == NUSB_PRESENT &&
                strcmp(in->File[i].Hash, instNusbFile[i].Hash[p]) == 0) {
                return p;
            }
        }
    }
    return NUSB_P_NONE;
}

/* The binaries are from the ME media inventory in frameworks.csv.
 * The INF is the usbntmap.inf member of ME OEM PRECOPY1.CAB (record 0142). */
static void classify_me(const NUSB_INPUT *in, NUSB_RESULT *r)
{
    static const struct {
        const char *Name;
        const char *Hash;
    } mapper[] = {
        { "USBNTMAP.SYS", "D1595CDBFDC22925C4E47D1720F117FE6C9BEDA36417BA41A1FD7398878CC6E4" },
        { "USBMPHLP.PDR", ME_USBMPHLP },
        { "USBNTMAP.INF", ME_USBNTMAP_INF }
    };
    char text[NUSB_ITEM_CHARS];
    int i;

    for (i = 0; i < 3; i++) {
        int index = inst_nusb_index(mapper[i].Name);

        if (in->File[index].Differ || !is(in, index, mapper[i].Hash)) {
            sprintf(text, "%s: Windows ME inbox file absent, unreadable or different",
                    mapper[i].Name);
            item(r, text);
        }
    }
    if (in->Unread || in->InfSeenMore || in->StorOdd || in->UnitOther ||
        in->StorOther || in->Split || in->FilterGone || in->FilterForeign ||
        in->StorNusb || in->UnitNusb || in->EhciNusb) {
        item(r, "Windows ME storage bindings are inconsistent or unreadable");
    }
    r->Outcome = r->ItemCount == 0 ? NUSB_COHERENT : NUSB_UNKNOWN;
    r->Part[NUSB_PART_STOR] = r->ItemCount == 0 ? NUSB_PS_WHOLE : NUSB_PS_PARTIAL;
    if (r->Outcome == NUSB_COHERENT) {
        r->Profile = NUSB_P_ME;
    }
}

void inst_nusb_classify(const NUSB_INPUT *in, NUSB_RESULT *r)
{
    char text[NUSB_ITEM_CHARS];
    int p;
    int k;
    int i;
    int clean = 1;
    int found = NUSB_P_NONE;
    int bindOk;

    memset(r, 0, sizeof(*r));
    r->Profile = NUSB_P_NONE;
    if (in->Me) {
        classify_me(in, r);
        return;
    }
    r->Ours = in->StorOurs > 0;
    r->StorByNusb = in->StorNusb > 0 || in->UnitNusb > 0;

    for (i = 0; i < NUSB_FILES; i++) {
        if (!is(in, i, se_hash(in, i)) && !updated(in, i)) {
            clean = 0;
        }
    }
    /* Cleanly absent: nothing of a profile, no device on a file of one,
     * no filter naming one, nothing unread. A storage device on this
     * project's driver alone is this project's own install, not another
     * driver's, so it stays cleanly absent (design record 0072, section
     * 3). A clue alone changes nothing. */
    if (clean && in->StorNusb == 0 && in->UnitNusb == 0 &&
        in->EhciNusb == 0 && in->FilterGone == 0 && in->Unread == 0 &&
        in->StorOther == 0 && in->UnitOther == 0 && in->StorOdd == 0 &&
        in->Split == 0 && in->FilterForeign == 0) {
        r->Outcome = NUSB_CLEAN;
        for (k = 0; k < NUSB_PARTS; k++) {
            r->Part[k] = NUSB_PS_ABSENT;
        }
        return;
    }
    for (p = 0; p < NUSB_98SE_PROFILES && found == NUSB_P_NONE; p++) {
        if (part_ok(in, p, NUSB_PART_STOR) && part_ok(in, p, NUSB_PART_USB2) &&
            part_ok(in, p, NUSB_PART_USB11)) {
            found = p;
        }
    }
    /* The storage owner, read apart from the files: every storage device
     * on the profile's drivers, or on this project's where its record
     * says it moved them. */
    bindOk = in->StorOther == 0 && in->UnitOther == 0 &&
             (in->StorOurs == 0 || in->Migrated) && in->FilterGone == 0 &&
             in->Unread == 0 && in->StorOdd == 0 && in->Split == 0 &&
             in->FilterForeign == 0;
    if (found != NUSB_P_NONE && bindOk) {
        r->Outcome = NUSB_COHERENT;
        r->Profile = found;
        for (k = 0; k < NUSB_PARTS; k++) {
            r->Part[k] = part_state(in, found, k);
        }
        return;
    }

    r->Outcome = NUSB_UNKNOWN;
    r->Profile = found != NUSB_P_NONE ? found : nearest(in);
    for (k = 0; k < NUSB_PARTS; k++) {
        r->Part[k] = part_state(in, r->Profile, k);
    }
    /* What NUSB's own uninstall leaves: the storage part whole, the USB
     * 2.0 part gone, the USB 1.1 part as the profile has it. */
    if (found == NUSB_P_NONE && r->Profile != NUSB_P_NONE &&
        part_ok(in, r->Profile, NUSB_PART_STOR) &&
        part_gone(in, NUSB_PART_USB2) &&
        part_ok(in, r->Profile, NUSB_PART_USB11)) {
        r->Uninstalled = 1;
        r->EhciLeft = in->EhciNusb;
        if (bindOk) {
            /* Roadmap question 68, a fourth outcome: the storage part is
             * the profile's byte for byte and serves the drives as
             * before, so it is treated as the coherent case is
             * and left alone; the controllers still set to the deleted
             * USBEHCI.SYS are said, not working, and nothing is offered
             * to repair them. No list: there is nothing to confirm. */
            r->Outcome = NUSB_LEFT;
            return;
        }
        sprintf(text, "NUSB %s's storage part without its USB 2.0 part, as "
                "NUSB's own uninstall leaves it",
                inst_nusb_profile_name(r->Profile));
        item(r, text);
    } else if (found == NUSB_P_NONE) {
        for (i = 0; i < NUSB_FILES; i++) {
            const NUSB_FILE *t = &instNusbFile[i];
            const NUSB_FILE_IN *f = &in->File[i];
            const char *want = r->Profile != NUSB_P_NONE ?
                               t->Hash[r->Profile] : se_hash(in, i);

            if (f->State == NUSB_UNREAD) {
                sprintf(text, "%s: could not be read", t->Name);
            } else if (f->Differ) {
                sprintf(text, "%s: its copies differ", t->Name);
            } else if (is(in, i, want) ||
                       (r->Profile == NUSB_P_NONE && updated(in, i))) {
                continue;
            } else if (f->State == NUSB_ABSENT) {
                sprintf(text, "%s: not there", t->Name);
            } else if (want[0] == '\0') {
                sprintf(text, "%s: there, and not expected", t->Name);
            } else if (known(in, i)) {
                sprintf(text, "%s: another NUSB's or Windows 98's own",
                        t->Name);
            } else {
                sprintf(text, "%s: not a file of NUSB 3.3 or 3.6", t->Name);
            }
            item(r, text);
        }
    }
    if (r->Uninstalled && in->EhciNusb > 0) {
        sprintf(text, "%d USB 2.0 controller(s) still set to USBEHCI.SYS, "
                "which is not there", in->EhciNusb);
        item(r, text);
    }
    if (in->StorOther > 0 || in->UnitOther > 0) {
        sprintf(text, "%d USB storage device(s) on another driver",
                in->StorOther + in->UnitOther);
        item(r, text);
    }
    if (in->StorOurs > 0 && !in->Migrated) {
        sprintf(text, "%d USB storage device(s) on the RDC driver, with no "
                "record of the move", in->StorOurs);
        item(r, text);
    }
    if (in->StorOdd > 0) {
        sprintf(text, "%d USB storage device(s) on NUSB's files, not as "
                "NUSB's INFs set them", in->StorOdd);
        item(r, text);
    }
    if (in->Split > 0) {
        sprintf(text, "%d USB disk(s) whose USB device and disk unit are not "
                "both on NUSB's drivers", in->Split);
        item(r, text);
    }
    if (in->FilterGone > 0) {
        sprintf(text, "%d device filter(s) naming a file that is not there",
                in->FilterGone);
        item(r, text);
    }
    if (in->FilterForeign > 0) {
        sprintf(text, "%d device filter(s) on NUSB's drivers naming a file "
                "of no NUSB profile", in->FilterForeign);
        item(r, text);
    }
    if (in->Unread > 0) {
        sprintf(text, "%d reading(s) failed", in->Unread);
        item(r, text);
    }
}

int inst_nusb_sound(const NUSB_RESULT *r)
{
    return r->Outcome == NUSB_COHERENT || r->Outcome == NUSB_LEFT;
}

int inst_nusb_file_owner(const NUSB_INPUT *in, const char *name)
{
    int i = inst_nusb_index(name);
    int p;

    if (i < 0 || in->File[i].State == NUSB_ABSENT) {
        return NUSB_FO_ABSENT;
    }
    if (in->File[i].State == NUSB_UNREAD) {
        return NUSB_FO_UNREAD;
    }
    if (se_hash(in, i)[0] != '\0' && se_hash(in, i)[0] != '*' &&
        strcmp(in->File[i].Hash, se_hash(in, i)) == 0) {
        return NUSB_FO_SE;
    }
    if (inst_nusb_se_media(i) != NULL &&
        strcmp(in->File[i].Hash, inst_nusb_se_media(i)) == 0) {
        return NUSB_FO_SE;
    }
    for (p = 0; p < NUSB_98SE_PROFILES; p++) {
        if (instNusbFile[i].Hash[p][0] != '\0' &&
            instNusbFile[i].Hash[p][0] != '*' &&
            strcmp(in->File[i].Hash, instNusbFile[i].Hash[p]) == 0) {
            return NUSB_FO_NUSB;
        }
    }
    return NUSB_FO_OTHER;
}

void inst_nusb_box(const NUSB_RESULT *r, int haveDriver, int confirmed,
                   NUSB_BOX *b)
{
    b->Available = 0;
    b->Ticked = 0;
    b->Confirm = 0;
    if (!haveDriver || r->Outcome == NUSB_COHERENT) {
        return;         /* the row reports */
    }
    if (r->Outcome == NUSB_CLEAN) {
        b->Available = 1;
        b->Ticked = 1;
    } else if (r->Outcome == NUSB_LEFT) {
        b->Available = 1;
    } else {
        /* (maintainers: "Offered after confirming") */
        b->Confirm = !confirmed;
        b->Available = confirmed ? 1 : 0;
    }
}

static const char nusbKept[] = "NUSB's USB storage found and kept";

void inst_nusb_short(const NUSB_RESULT *r, int haveDriver, int install,
                     char *out, size_t cap)
{
    char t[120];

    if (r->Outcome == NUSB_COHERENT) {
        copy(out, cap, nusbKept);
        return;
    } else if (r->Outcome == NUSB_CLEAN) {
        strcpy(t, install && r->Ours ?
               "The RDC USB storage driver is here; it will be updated." :
               install ?
               "No USB storage driver found; the RDC one will be installed." :
               haveDriver ?
               "No USB storage driver found; the RDC one is not installed." :
               "No USB storage driver found; this package has none yet.");
    } else if (r->Uninstalled) {
        sprintf(t, "NUSB %s's storage left by its uninstall: left as it "
                "is.", inst_nusb_profile_name(r->Profile));
    } else {
        strcpy(t, "Unknown USB storage files found: the RDC one is not "
               "installed.");
    }
    copy(out, cap, t);
}

void inst_nusb_note(const NUSB_RESULT *r, int haveDriver, int install,
                    char *out, size_t cap)
{
    char t[160];
    int i;

    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    if (r->Outcome == NUSB_LEFT) {
        sprintf(t, "NUSB %s's storage drivers are installed and complete; "
                "NUSB's own uninstall removed its USB 2.0 drivers. ",
                inst_nusb_profile_name(r->Profile));
        add(out, cap, t);
        add(out, cap, haveDriver ?
            "They will be used. Tick to move your USB drives to the RDC "
            "storage driver instead." :
            "They keep serving USB drives; nothing of NUSB is changed.");
        if (r->EhciLeft > 0) {
            sprintf(t, " %d USB 2.0 controller(s) still set to USBEHCI.SYS, "
                    "which is not there: not working, left as they are.",
                    r->EhciLeft);
            add(out, cap, t);
        }
        return;
    }
    if (r->Outcome == NUSB_COHERENT) {
        copy(out, cap, nusbKept);
        return;
    }
    if (r->Outcome == NUSB_CLEAN) {
        add(out, cap, install && r->Ours ?
            "The RDC USB storage driver is here; it will be updated." :
            install ?
            "No USB storage driver was found; the RDC storage driver will "
            "be installed." :
            haveDriver ?
            "No USB storage driver was found. The RDC storage driver is "
            "not installed." :
            "No USB storage driver was found. This package has none yet, "
            "so USB drives need one from elsewhere.");
        return;
    }
    add(out, cap, "Setup cannot tell whose USB storage driver this is. It "
        "is left as it is, and the RDC storage driver is not installed. "
        "Found: ");
    for (i = 0; i < r->ItemCount; i++) {
        if (i > 0) {
            add(out, cap, "; ");
        }
        add(out, cap, r->Item[i]);
    }
    if (r->ItemsMore > 0) {
        sprintf(t, "; and %d more (see the log)", r->ItemsMore);
        add(out, cap, t);
    }
    add(out, cap, ".");
}

void inst_nusb_log_line(const NUSB_RESULT *r, char *out, size_t cap)
{
    static const char *const outcome[5] = {
        "?", "supported and coherent", "cleanly absent",
        "unknown or inconsistent", "storage left by NUSB's uninstall"
    };
    static const char *const part[5] = {
        "absent", "whole", "partial", "foreign", "unread"
    };
    char t[240];

    sprintf(t, "nusb: %s; profile %s; storage %s, usb2 %s, usb11 %s; "
            "uninstalled %d; items %d",
            outcome[r->Outcome >= 1 && r->Outcome <= 4 ? r->Outcome : 0],
            r->Profile == NUSB_P_NONE ? "none" :
            inst_nusb_profile_name(r->Profile),
            part[r->Part[NUSB_PART_STOR]], part[r->Part[NUSB_PART_USB2]],
            part[r->Part[NUSB_PART_USB11]], r->Uninstalled,
            r->ItemCount + r->ItemsMore);
    copy(out, cap, t);
}
