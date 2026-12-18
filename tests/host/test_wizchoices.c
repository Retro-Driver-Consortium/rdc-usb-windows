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
static int bootOnComp, ehciHere, pfwShown, trayHere, restageSys, leftHere;
static int storageTick, storageWrites;
static int usbChoice, usbOffered, usbNotHere, xhciKeeps, tbHave, tbOwn, tbChoice;
static char driversText[160];
static int storShown, storOffered, storChoice;
static int fastChoice, trayChoice, compOwed, restageHere, restageChoice;
static int leftChoice, takeHere, takeOwn, takeChoiceW;
static int ehciFixed, ehciChoice, pfwOwn, pfwChoice;
static int drawn;
static char dirChoice[] = "C:\\RDC";
static char storNote[120] = "A lone USBSTOR.INF was found.";
static const char removal[] = "Earlier storage selected for removal.";
static const char *const fnHeads[] = { "", "Basic drivers", "Class drivers",
                                       "Manufacturer drivers" };
static const char fnRest[] = "Other manufacturer drivers";
static int othTier = INST_TIER_CLASS;
static HWND othList;
static int allDrawn, classHeadingDrawn, testRowDrawn, midiDrawn, audioDrawn, restDrawn, mfrDrawn;
static int absentDrawn, restX = -1, absentX = -1;
static int storageFinal;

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
{
    (void)dlg;
    if (id == IDC_C_DRIVERS_T) {
        inst_copy(driversText, s, sizeof(driversText));
    }
}

static int comp_owed(void) { return compOwed; }
static int set_usb_rows(void) { return 0; }
static void comp_layout(HWND dlg) { (void)dlg; }

int inst_eng_tb_forced(void) { return 0; }

void inst_eng_stor_choose(int include)
{
    storageTick = include;
    storageWrites++;
}

int inst_eng_fn_count(void) { return INST_FN_COUNT; }
static int allOffers, engineUas, audioAvailable, mfrPresent, restTick;
static int realtekTick;
static int othBoxH = 12;
static char mfrLabel[1200];
int inst_eng_fn_all_state(void) { return allOffers; }
int inst_eng_fn_can_all(void) { return mfrLabel[0] != '\0'; }
void inst_eng_fn_all(int tick) { allOffers = engineUas = tick; }
int inst_eng_uas_state(void) { return engineUas; }
int inst_eng_fn_group_state(int tier) { (void)tier; return 0; }
int inst_eng_fn_can_group(int tier) { (void)tier; return 0; }
void inst_eng_fn_group(int tier, int tick) { (void)tier; (void)tick; }
void inst_eng_fn_tick(int row, int tick)
{ if (row == INST_FN_REALTEK) realtekTick = tick; }
int inst_eng_fn_present(int row) { return row == INST_FN_REALTEK && mfrPresent; }
void inst_eng_fn_rest(int tick) { restTick = realtekTick = tick; }

void inst_eng_stor_comp_note(char *out, size_t cap) { (void)out; (void)cap; }
static char storShort[200];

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
    if (row == INST_FN_AUDIO && audioAvailable) {
        *tier = INST_TIER_CLASS;
        *tick = 0;
        *way = INST_CLS_OUT;
        return 1;
    }
    if (row != INST_FN_REALTEK || !mfrLabel[0]) { return 0; }
    *tier = INST_TIER_MFR;
    *tick = realtekTick;
    *way = INST_CLS_STAGE;
    return 1;
}

const char *inst_eng_fn_label(int row)
{ return row == INST_FN_AUDIO ? "USB Audio and MIDI (UAC 1.0, 2.0 and 3.0)" : mfrLabel; }
void inst_eng_fn_devices(int row, char *line, size_t cap)
{
    (void)row;
    deviceNameReads++;
    inst_copy(line, "Matching reader", cap);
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

static HWND make_px(HWND dlg, const char *cls, const char *text, DWORD style,
                    int x, int y, int w, int h, int id, HFONT font)
{
    (void)dlg; (void)cls; (void)text; (void)y;
    (void)w; (void)h; (void)font;
    drawn += (style & BS_AUTOCHECKBOX) == BS_AUTOCHECKBOX;
    allDrawn += id == IDC_OL_BASE + FN_ALL_BOX && strcmp(text, "Select all") == 0;
    classHeadingDrawn += id == IDC_OL_BASE + 90 + INST_TIER_CLASS &&
                         strcmp(text, "Class drivers") == 0;
    restDrawn += id == IDC_OL_BASE + FN_REST_BOX && strcmp(text, fnRest) == 0;
    if (id == IDC_OL_BASE + FN_REST_BOX) restX = x;
    if (id == IDC_OL_BASE + INST_FN_REALTEK && strcmp(text, mfrLabel) == 0) {
        absentDrawn++;
        absentX = x;
    }
    mfrDrawn += id == IDC_OL_BASE + INST_FN_REALTEK &&
                strstr(text, "Matching reader") != NULL;
    testRowDrawn += id == IDC_OL_BASE + INST_FN_UAC1;
    midiDrawn += id == IDC_OL_BASE + INST_FN_MIDI;
    audioDrawn += id == IDC_OL_BASE + INST_FN_AUDIO &&
                  strcmp(text, "USB Audio and MIDI (UAC 1.0, 2.0 and 3.0)") == 0;
    return (HWND)id;
}

static void tb_add(TEXTBUF *t, const char *s)
{ strncat(t->Buf, s, sizeof(t->Buf) - strlen(t->Buf) - 1); }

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
        { IDC_C_TRAY, 0 }
    };
    RECT prev = { 0, 0, 0, 0 };
    int i, first = 1;

    storShown = INST_STOR_INFO;
    trayHere = 1;
    rectangles[IDC_C_DRIVERS].bottom = 20;
    rectangles[IDC_C_STOR].bottom = 20;
    rectangles[IDC_C_TRAY].bottom = 20;
    CHECK_EQ(rows_stack(NULL, rows, 3, comp_shown, 4, 4, 0), 78,
             "measure a storage sentence between two boxes");
    CHECK_EQ(rows_stack(NULL, rows, 3, comp_shown, 4, 4, 1), 78,
             "place a storage sentence between two boxes");
    CHECK(rectangles[IDC_C_STOR].top == 0 &&
          rectangles[IDC_C_STOR_T].top == 32 &&
          rectangles[IDC_C_STOR_T].bottom == 50 &&
          rectangles[IDC_C_TRAY].top == 58,
          "the information line takes one row with no space for its hidden box");
    for (i = 0; i < 3; i++) {
        CHECK(st_comp_row(NULL, rows[i], "98 SE with NUSB", 8, 2, &prev, &first),
              "the Components self-test checks the information row's geometry");
    }
}


static void test_usb_driver_line(void)
{
    static const int lines[2][2][2] = {
        { { INST_PT_DRIVERS_TOOLS, INST_PT_DRIVERS_TOOLS },
          { INST_PT_DRIVERS_OFF, INST_PT_DRIVERS_OFF } },
        { { INST_PT_DRIVERS_T, INST_PT_DRIVERS_KEEP },
          { INST_PT_DRIVERS_T, INST_PT_DRIVERS_KEEP } }
    };
    const INST_PAGE_TEXT *t = NULL;
    int notHere, usb, tb, keeps, i;

    for (notHere = 0; notHere < 2; notHere++) {
        for (usb = 0; usb < 2; usb++) {
            for (tb = 0; tb < 2; tb++) {
                for (keeps = 0; keeps < 2; keeps++) {
                    CHECK(inst_drivers_line(notHere, usb, tb, keeps) ==
                          (notHere ? INST_PT_DRIVERS_T8 : lines[usb][tb][keeps]),
                          "USB driver line follows all box states");
                }
            }
        }
    }
    for (i = 0; i < instPageTextCount; i++) {
        if (instPageTexts[i].Id == INST_PT_DRIVERS_KEEP) {
            t = &instPageTexts[i];
        }
    }
    CHECK(t != NULL && t->Width == 272 && t->Height == 24 &&
          strcmp(t->Text, "The RDC USB 3 driver is stored; these controllers "
                          "keep their current driver. To switch one, use "
                          "Device Manager (Update Driver).") == 0 &&
          inst_text_lines(t->Text, inst_page_cols(t->Width)) <=
          inst_page_rows(t->Height + 2), "keep text and its page dimensions");

    xhciKeeps = takeHere = takeOwn = 1;
    checked[IDC_C_DRIVERS] = BST_CHECKED;
    comp_usb_state(NULL);
    CHECK(strcmp(driversText, inst_page_text(INST_PT_DRIVERS_T)) == 0,
          "checked takeover suppresses the keep sentence");
    takeOwn = 0;
    comp_usb_state(NULL);
    CHECK(strcmp(driversText, inst_page_text(INST_PT_DRIVERS_KEEP)) == 0,
          "cleared takeover shows the keep sentence");
    xhciKeeps = takeHere = 0;
}

int main(void)
{
    TEXTBUF text;
    const char *first;

    RdcuHostNoDialogs();
    usbOffered = usbChoice = 1;
    checked[IDC_C_DRIVERS] = BST_CHECKED;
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

    othlist_fn_sync();
    CHECK(!choice_page_has_rows(INST_TIER_BASIC) &&
          !choice_page_has_rows(INST_TIER_CLASS) &&
          !choice_page_has_rows(INST_TIER_MFR), "all empty driver pages can be skipped");
    audioAvailable = 1;
    strcpy(mfrLabel, "Realtek storage");
    CHECK(!choice_page_has_rows(INST_TIER_BASIC) &&
          choice_page_has_rows(INST_TIER_CLASS) &&
          choice_page_has_rows(INST_TIER_MFR), "only pages with visible offers appear");
    othlist_choice_rows(NULL, NULL, NULL, 200);
    CHECK(!allDrawn && classHeadingDrawn == 1 && audioDrawn == 1 &&
          !restDrawn && !mfrDrawn,
          "Class draws the combined Audio and MIDI box");
    othTier = INST_TIER_BASIC;
    allDrawn = classHeadingDrawn = 0;
    othlist_choice_rows(NULL, NULL, NULL, 200);
    CHECK(!allDrawn && !classHeadingDrawn && !testRowDrawn && !restDrawn,
          "Basic omits the Class and Manufacturer controls");
    othTier = INST_TIER_MFR;
    othlist_choice_rows(NULL, NULL, NULL, 200);
    CHECK(!testRowDrawn && !midiDrawn && audioDrawn == 1,
          "no driver page draws the test row or a separate MIDI box");
    othlist_fn_sync();
    CHECK(restDrawn == 1 && !mfrDrawn && !deviceNameReads &&
          absentDrawn == 1 && absentX > restX &&
          checked[othlist_id(FN_REST_BOX)] == BST_UNCHECKED &&
          checked[othlist_id(INST_FN_REALTEK)] == BST_UNCHECKED,
          "Manufacturer lists each absent driver, indented under its unticked header");
    othlist_fn_click(NULL, othlist_id(FN_REST_BOX), FN_REST_BOX);
    CHECK(restTick && realtekTick,
          "the remaining Manufacturer choice reaches the engine and its child");
    othlist_fn_sync();
    CHECK(checked[othlist_id(FN_REST_BOX)] == BST_CHECKED &&
          checked[othlist_id(INST_FN_REALTEK)] == BST_CHECKED,
          "the header's tick shows on its children");
    realtekTick = 0;
    othlist_fn_sync();
    CHECK(checked[othlist_id(FN_REST_BOX)] == BST_UNCHECKED,
          "clearing the only child clears the header");
    mfrPresent = 1;
    restDrawn = 0;
    othlist_choice_rows(NULL, NULL, NULL, 200);
    othlist_fn_sync();
    CHECK(mfrDrawn == 1 && restDrawn == 0 && deviceNameReads == 1 &&
          checked[othlist_id(INST_FN_REALTEK)] == BST_UNCHECKED,
          "Manufacturer shows the matching reader separately from the absent group");
    restTick = 0;
    checked[othlist_id(INST_FN_REALTEK)] = BST_CHECKED;
    othlist_fn_click(NULL, othlist_id(INST_FN_REALTEK), INST_FN_REALTEK);
    CHECK(realtekTick && !restTick, "a named tick leaves the remaining group clear");
    othTier = INST_TIER_CLASS;
    othlist_fn_sync();
    checked[IDC_C_DRIVERS] = BST_CHECKED;
    CHECK(!engineUas, "the UAS choice starts clear");
    inst_eng_fn_all(1);
    comp_usb_state(NULL);
    CHECK(allOffers && engineUas, "/allclass still selects UAS through the engine");
    inst_eng_fn_all(0);
    comp_usb_state(NULL);
    CHECK(!allOffers && !engineUas, "and clearing it restores the UAS choice");

    usbChoice = 0;
    text.Buf[0] = '\0';
    summary_driver_choices(&text);
    CHECK(strstr(text.Buf, storNote) != NULL &&
          strstr(text.Buf, "USB storage on Windows 98 SE") != NULL,
          "an active function plan still shows the lone USBSTOR.INF note");
    usbChoice = 1;
    storageFinal = 1;
    text.Buf[0] = '\0';
    summary_driver_choices(&text);
    CHECK(strstr(text.Buf, storNote) == NULL,
          "Summary suppresses stale storage notes after a final outcome");

    inst_copy(storNote, removal, sizeof(storNote));
    text.Buf[0] = '\0';
    summary_fn_choices(&text);
    summary_driver_choices(&text);
    first = strstr(text.Buf, removal);
    CHECK(first && strstr(first + strlen(removal), removal) == NULL &&
          strstr(text.Buf, "USB storage on Windows 98 SE: Earlier storage"),
          "Summary shows the storage removal once, in the storage section");

    storageFinal = 0;
    storShown = INST_STOR_BOX;
    storOffered = 1;
    storChoice = 0;
    inst_copy(storShort, inst_page_text(INST_PT_STOR_T), sizeof(storShort));
    checked[IDC_C_STOR] = storChoice ? BST_CHECKED : BST_UNCHECKED;
    CHECK(comp_shown(IDC_C_STOR) && comp_shown(IDC_C_STOR_T) &&
          checked[IDC_C_STOR] == BST_UNCHECKED && strstr(storShort, "NUSB") != NULL,
          "coherent NUSB shows a clear box and names the reason");
    storageWrites = 0;
    checked[IDC_C_STOR] = BST_CHECKED;
    comp_keep(NULL);
    CHECK(storageWrites == 1 && storageTick, "NUSB permits one explicit checkbox choice");
    usbChoice = 0;
    text.Buf[0] = '\0';
    summary_driver_choices(&text);
    CHECK(strstr(text.Buf, "USB storage on Windows 98 SE") != NULL,
          "coherent NUSB retains the storage Summary");
    storShown = storOffered = storChoice = 1;
    CHECK(comp_shown(IDC_C_STOR) && comp_shown(IDC_C_STOR_T) && storChoice,
          "clean absence shows the checked storage box");

    test_usb_driver_line();
    test_kept_storage_layout();
    printf("test_wizchoices: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
