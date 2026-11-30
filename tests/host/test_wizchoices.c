/* The wizard's choices and Summary with a small dialog fixture. */
#include "test_harness.h"

typedef void *HWND;
typedef void *HDC;
typedef void *HFONT;
typedef unsigned long DWORD;
typedef struct _OSVERSIONINFOA OSVERSIONINFOA;
#define BST_UNCHECKED 0
#define BST_CHECKED 1
#define BST_INDETERMINATE 2
#define BS_AUTOCHECKBOX 3
#define BS_3STATE 5
#define BS_TOP 0x400
#define BS_MULTILINE 0x2000
#define BS_NOTIFY 0x4000

#include "../installer/rdcu_inst_cls.h"
#include "../installer/rdcu_inst_eng.h"
#include "../installer/rdcuwiz_res.h"
#include <string.h>

typedef struct _TEXTBUF {
    char Buf[2048];
} TEXTBUF;

static unsigned checked[4000];
static int enabled[4000];
static INST_ENV systemNow;
static INST_OTHPKG_VIEW packages[2];
static int bootOnComp, ehciHere, pfwShown, trayHere, restageSys, leftHere;
static int storageTick, storageWrites;
static int usbChoice, usbOffered, usbNotHere, tbHave, tbOwn, tbChoice;
static int uasOwn, uasChoice, storShown, storOffered, storChoice;
static int fastChoice, trayChoice, compOwed, restageHere, restageChoice;
static int leftChoice, takeHere, takeOwn, takeChoiceW;
static int ehciFixed, ehciChoice, pfwOwn, pfwChoice;
static int othPageSet = INST_SET_EXT, othBoxH = 16, drawn, emptyNote;
static char dirChoice[] = "C:\\RDC";
static char storNote[120] = "A lone USBSTOR.INF was found.";
static const char removal[] = "Earlier storage selected for removal.";
static const char *const fnHeads[] = { "", "Basic", "Class", "Manufacturer", "", "Test" };
static HWND othList;
static int allDrawn, testHeadingDrawn, testRowDrawn;
static int summaryUsb, storageFinal;

#define GetDlgItem(dlg, id) ((HWND)(id))
#define GET_PROC(h) 0
#define SET_PROC(h, p) ((void)(h))
static int othBoxProc;

static unsigned IsDlgButtonChecked(HWND dlg, int id)
{ (void)dlg; return checked[id]; }

static void CheckDlgButton(HWND dlg, int id, unsigned check)
{ (void)dlg; checked[id] = check; }

static void EnableWindow(HWND win, int on)
{ enabled[(int)win] = on; }

static void SetDlgItemTextA(HWND dlg, int id, const char *s)
{ (void)dlg; (void)id; (void)s; }

static int comp_owed(void) { return compOwed; }
static int set_usb_rows(void) { return 0; }
static void comp_layout(HWND dlg) { (void)dlg; }

int inst_eng_uas_follows_xhci(void) { return 1; }
int inst_eng_uas_offered(void) { return inst_fn_for(INST_FN_UAS, &systemNow); }
int inst_eng_tb_forced(void) { return 0; }
void inst_eng_uas_choose(int include) { (void)include; }

void inst_eng_stor_choose(int include)
{
    storageTick = include;
    storageWrites++;
}

int inst_eng_fn_count(void) { return INST_FN_COUNT; }
static int allOffers, engineUas, testAvailable;
static char mfrLabel[1200];
int inst_eng_fn_all_state(void) { return allOffers; }
int inst_eng_fn_can_all(void) { return mfrLabel[0] != '\0'; }
void inst_eng_fn_all(int tick) { allOffers = engineUas = tick; }
int inst_eng_uas_state(void) { return engineUas; }
int inst_eng_fn_group_state(int tier) { (void)tier; return 0; }
int inst_eng_fn_can_group(int tier) { (void)tier; return 0; }
void inst_eng_fn_group(int tier, int tick) { (void)tier; (void)tick; }
void inst_eng_fn_tick(int row, int tick) { (void)row; (void)tick; }

int inst_eng_stor_state(int *offered, int *tick, char *note, size_t cap)
{
    *offered = *tick = 0;
    inst_copy(note, "A lone USBSTOR.INF was found.", cap);
    return 1;
}

int inst_eng_fn_can_choose(int row) { return row != INST_FN_UAS || !allOffers; }
static int deviceNameReads;
int inst_eng_fn_state(int row, int *tier, int *tick, int *way)
{
    if (row == INST_FN_UAC1 && testAvailable) {
        *tier = INST_TIER_TEST;
        *tick = 0;
        *way = INST_CLS_OUT;
        return 1;
    }
    if (row != INST_FN_REALTEK || !mfrLabel[0]) { return 0; }
    *tier = INST_TIER_MFR;
    *tick = 1;
    *way = INST_CLS_STAGE;
    return 1;
}

const char *inst_eng_fn_label(int row)
{ return row == INST_FN_UAC1 ? "USB Audio 1.0 test (rdcuuac1)" : mfrLabel; }
void inst_eng_fn_devices(int row, char *line, size_t cap)
{
    (void)row;
    deviceNameReads++;
    if (cap < sizeof(mfrLabel)) { inst_copy(line, "", cap); }
}
int inst_eng_other_pkg(int set, int row, INST_OTHPKG_VIEW *view)
{
    if (set != INST_SET_EXT || row >= 2) { return 0; }
    *view = packages[row];
    return 1;
}

int inst_eng_other_pkg_tick(int set, int row, int tick)
{
    CHECK_EQ(set, INST_SET_EXT, "only the External group is changed");
    CHECK(!tick || !packages[row].Blocked, "group never selects a barred package");
    packages[row].Wanted = tick;
    return 1;
}

int inst_eng_fn_line(int row, const char *dir, char *line, size_t cap)
{
    (void)dir;
    if (row != INST_FN_STORAGE || !storageFinal) { return 0; }
    inst_copy(line, removal, cap);
    return 1;
}

static int dlu_x(HWND page, int x) { (void)page; return x; }
static int text_h(HDC dc, const char *text, int w, int *wide)
{ (void)dc; (void)text; (void)w; (void)wide; return 16; }

static int othlist_static(HWND page, HDC dc, HFONT font, const char *text,
                          int x, int y, int w)
{
    (void)page; (void)dc; (void)font; (void)x; (void)w;
    emptyNote += strcmp(text, "No eligible drivers in this group.") == 0;
    return y + 16;
}

static HWND make_px(HWND dlg, const char *cls, const char *text, DWORD style,
                    int x, int y, int w, int h, int id, HFONT font)
{
    (void)dlg; (void)cls; (void)text; (void)x; (void)y;
    (void)w; (void)h; (void)font;
    drawn += (style & BS_AUTOCHECKBOX) == BS_AUTOCHECKBOX;
    allDrawn += id == IDC_OL_BASE + FN_ALL_BOX && strcmp(text, "Select all") == 0;
    testHeadingDrawn += id == IDC_OL_BASE + 90 + INST_TIER_TEST && strcmp(text, "Test") == 0;
    testRowDrawn += id == IDC_OL_BASE + INST_FN_UAC1 && strstr(text, "rdcuuac1") != NULL;
    return (HWND)id;
}

static void tb_add(TEXTBUF *t, const char *s)
{ strncat(t->Buf, s, sizeof(t->Buf) - strlen(t->Buf) - 1); }

int inst_eng_other_summary(int usb, int row, const char *dir,
                           char *text, size_t cap)
{
    (void)dir;
    summaryUsb = usb;
    if (!usb || row > 0) { return 0; }
    inst_copy(text, "External drivers: not copied.", cap);
    return 1;
}

void inst_eng_stor_summary(char *text, size_t cap)
{
    if (storShown == INST_STOR_INFO) {
        inst_copy(text, "NUSB's USB storage found and kept", cap);
        return;
    }
    inst_copy(text, "USB storage on Windows 98 SE: ", cap);
    strncat(text, storageFinal ? removal : "status", cap - strlen(text) - 1);
}

int inst_eng_stor_summary_final(void) { return storageFinal; }

int inst_eng_fn_basic_line(int row, char *text, size_t cap)
{ (void)row; (void)text; (void)cap; return 0; }

typedef struct { long left, top, right, bottom; } RECT;
typedef struct { long x, y; } POINT;
#define SWP_NOZORDER 1
#define SWP_NOSIZE 2
static RECT rectangles[4000];

static int comp_du(HWND d, int units) { (void)d; return 2 * units; }
static int comp_text_h(HWND d, int id) { (void)d; (void)id; return 18; }
static int boot_row_height(HWND d, int id) { (void)d; (void)id; return 20; }
static void GetWindowRect(HWND w, RECT *r) { *r = rectangles[(int)w]; }
static void ScreenToClient(HWND d, POINT *p) { (void)d; (void)p; }
static void SetWindowPos(HWND w, HWND after, int x, int y, int width,
                         int height, unsigned flags)
{
    RECT *r = &rectangles[(int)w];
    (void)after;
    if (flags & SWP_NOSIZE) {
        width = r->right - r->left;
        height = r->bottom - r->top;
    }
    r->left = x;
    r->top = y;
    r->right = x + width;
    r->bottom = y + height;
}
static RECT st_rect(HWND d, HWND w) { (void)d; return rectangles[(int)w]; }

#include "ext_wiz_body.h"

static void test_kept_storage_layout(void)
{
    static const int rows[][2] = {
        { IDC_C_DRIVERS, IDC_C_DRIVERS_T },
        { IDC_C_STOR, IDC_C_STOR_T },
        { IDC_C_UAS, 0 }
    };
    RECT prev = { 0, 0, 0, 0 };
    int i, first = 1;

    storShown = INST_STOR_INFO;
    rectangles[IDC_C_DRIVERS].bottom = 20;
    rectangles[IDC_C_STOR].bottom = 20;
    rectangles[IDC_C_UAS].bottom = 20;
    CHECK_EQ(rows_stack(NULL, rows, 3, comp_shown, 4, 4, 0), 78,
             "measure a storage sentence between two boxes");
    CHECK_EQ(rows_stack(NULL, rows, 3, comp_shown, 4, 4, 1), 78,
             "place a storage sentence between two boxes");
    CHECK(rectangles[IDC_C_STOR].top == 0 &&
          rectangles[IDC_C_STOR_T].top == 32 &&
          rectangles[IDC_C_STOR_T].bottom == 50 &&
          rectangles[IDC_C_UAS].top == 58,
          "the information line takes one row with no space for its hidden box");
    for (i = 0; i < 3; i++) {
        CHECK(st_comp_row(NULL, rows[i], "98 SE with NUSB", 8, 2, &prev, &first),
              "the Components self-test checks the information row's geometry");
    }
}


int main(void)
{
    TEXTBUF text;
    char storageText[200];
    const char *first;
    int i, row, group;
    static const int copies[][2] = { { 6, 2 }, { 6, 3 }, { 10, 0 } };

    RdcuHostNoDialogs();
    systemNow.Nt = 1;
    usbOffered = usbChoice = 1;
    checked[IDC_C_DRIVERS] = BST_CHECKED;
    for (i = 0; i < 3; i++) {
        systemNow.Major = copies[i][0];
        systemNow.Minor = copies[i][1];
        comp_usb_click(NULL);
        CHECK(uasOwn && !enabled[IDC_C_UAS] && checked[IDC_C_UAS] == BST_UNCHECKED,
              "clicking USB drivers leaves UAS off when the system has no offer");
    }
    systemNow.Major = 6;
    systemNow.Minor = 1;
    comp_usb_click(NULL);
    CHECK(enabled[IDC_C_UAS] && checked[IDC_C_UAS] == BST_CHECKED,
          "Windows 7 follows the USB drivers choice");
    checked[IDC_C_DRIVERS] = BST_UNCHECKED;
    comp_usb_click(NULL);
    CHECK(!enabled[IDC_C_UAS] && checked[IDC_C_UAS] == BST_UNCHECKED,
          "USB off closes its UAS box");

    storShown = storChoice = storageTick = 1;
    storOffered = 0;
    checked[IDC_C_STOR] = BST_UNCHECKED;
    comp_keep(NULL);
    CHECK(storChoice && storageTick && !storageWrites,
          "Back and Next retain a Function storage tick with the Components box greyed");
    storOffered = 1;
    comp_keep(NULL);
    CHECK(!storChoice && !storageTick && storageWrites == 1,
          "an offered storage box can clear the shared choice");

    othlist_choice_rows(NULL, NULL, NULL, 200);
    CHECK(!drawn && emptyNote == 1 && !enabled[othlist_id(INST_SET_EXT, 98)],
          "carried set with only other-system packages shows the empty group note");
    packages[0].Eligible = 1;
    emptyNote = 0;
    othlist_choice_rows(NULL, NULL, NULL, 200);
    CHECK(drawn == 1 && !emptyNote && enabled[othlist_id(INST_SET_EXT, 98)],
          "an applicable package replaces the empty group note");

    row = othlist_id(INST_SET_EXT, 0);
    group = othlist_id(INST_SET_EXT, 98);
    packages[0].Blocked = packages[0].Wanted = 1;
    ext_list_sync();
    CHECK(enabled[row] && checked[row] == BST_CHECKED &&
          enabled[group] && checked[group] == BST_CHECKED,
          "a retained barred package is checked and can be cleared");
    ext_group_tick(INST_SET_EXT, 0);
    ext_list_sync();
    CHECK(!enabled[row] && checked[row] == BST_UNCHECKED && !enabled[group],
          "group clear removes the retained choice and leaves the barred box off");
    ext_group_tick(INST_SET_EXT, 1);
    CHECK(!packages[0].Wanted, "group select cannot restore the barred package");

    othPageSet = -1;
    row = othlist_id(0, FN_ALL_BOX);
    othlist_fn_sync();
    CHECK(!enabled[row] && checked[row] == BST_UNCHECKED,
          "Select all is disabled when no bulk offer is eligible");
    memset(mfrLabel, 'r', sizeof(mfrLabel) - 1);
    othlist_choice_rows(NULL, NULL, NULL, 200);
    CHECK_EQ(allDrawn, 1, "Function drivers draws Select all once");
    CHECK_EQ(deviceNameReads, 0, "a full manufacturer label has no device-name space");
    CHECK(!testHeadingDrawn && !testRowDrawn, "no Test group without an eligible test");
    testAvailable = 1;
    mfrLabel[12] = '\0';
    othlist_choice_rows(NULL, NULL, NULL, 200);
    CHECK_EQ(deviceNameReads, 1, "a short label leaves space for device names");
    CHECK(testHeadingDrawn == 1 && testRowDrawn == 1, "the selectable UAC1 row is in Test");
    othlist_fn_sync();
    CHECK(enabled[row] && checked[row] == BST_UNCHECKED,
          "Select all becomes available with an eligible manufacturer");
    checked[IDC_C_DRIVERS] = BST_CHECKED;
    CHECK(!uasChoice && !uasOwn, "the Components UAS choice starts clear");
    checked[row] = BST_CHECKED;
    othlist_fn_click(NULL, row, FN_ALL_BOX);
    othlist_fn_sync();
    comp_usb_state(NULL);
    CHECK(allOffers && uasChoice && uasOwn && !enabled[IDC_C_UAS] &&
          checked[row] == BST_CHECKED && checked[IDC_C_UAS] == BST_CHECKED,
          "clicking Select all updates and locks the Components UAS choice");
    checked[row] = BST_UNCHECKED;
    othlist_fn_click(NULL, row, FN_ALL_BOX);
    othlist_fn_sync();
    comp_usb_state(NULL);
    CHECK(!allOffers && !uasChoice && !uasOwn && enabled[IDC_C_UAS] &&
          checked[row] == BST_UNCHECKED && checked[IDC_C_UAS] == BST_UNCHECKED,
          "clearing Select all restores the Components UAS choice");

    usbChoice = 0;
    text.Buf[0] = '\0';
    summary_driver_choices(&text);
    CHECK(!summaryUsb && strstr(text.Buf, "External drivers") == NULL,
          "wizard passes its USB choice to the external Summary");
    CHECK(strstr(text.Buf, storNote) != NULL &&
          strstr(text.Buf, "USB storage on Windows 98 SE") != NULL,
          "an active function plan still shows the lone USBSTOR.INF note");
    usbChoice = 1;
    storageFinal = 1;
    text.Buf[0] = '\0';
    summary_driver_choices(&text);
    CHECK(summaryUsb && strstr(text.Buf, "- External drivers: not copied.") != NULL &&
          strstr(text.Buf, storNote) == NULL,
          "Summary shows the set outcome and suppresses stale storage notes after a final outcome");

    inst_copy(storNote, removal, sizeof(storNote));
    text.Buf[0] = '\0';
    summary_fn_choices(&text);
    summary_driver_choices(&text);
    first = strstr(text.Buf, removal);
    CHECK(first && strstr(first + strlen(removal), removal) == NULL &&
          strstr(text.Buf, "USB storage on Windows 98 SE: Earlier storage"),
          "Summary shows the storage removal once, in the storage section");

    storageFinal = 0;
    storShown = INST_STOR_INFO;
    storOffered = storChoice = 0;
    CHECK(!comp_shown(IDC_C_STOR) && comp_shown(IDC_C_STOR_T),
          "coherent NUSB shows the static text without a box");
    comp_stor_text("NUSB's USB storage found and kept", storageText,
                   sizeof(storageText));
    CHECK(strcmp(storageText, "NUSB's USB storage found and kept") == 0,
          "the Components text is a single plain line");
    checked[IDC_C_STOR] = BST_CHECKED;
    comp_keep(NULL);
    CHECK_EQ(storageWrites, 1, "coherent NUSB has no choice to write");
    usbChoice = 0;
    text.Buf[0] = '\0';
    summary_driver_choices(&text);
    CHECK(strcmp(text.Buf, "NUSB's USB storage found and kept\n") == 0,
          "coherent NUSB Summary is one plain line");
    storShown = storOffered = storChoice = 1;
    CHECK(comp_shown(IDC_C_STOR) && comp_shown(IDC_C_STOR_T) && storChoice,
          "clean absence shows the checked storage box");

    test_kept_storage_layout();
    printf("test_wizchoices: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
