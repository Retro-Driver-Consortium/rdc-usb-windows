/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Exercise the wizard layout on its actual Components dialog. */
#include <windows.h>
#include <string.h>
#include "test_harness.h"
#include "../installer/rdcu_inst_eng.h"
#include "../installer/rdcu_inst_stk.h"
#include "../installer/rdcu_wiz_lay.h"
#include "../installer/rdcuwiz_res.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

static HINSTANCE hInst;
static INST_OPTS options;
static INST_OPTS *opts = &options;
static int bootOnComp, bootOffers, bootGate, bootCleared;
static int storShown, pfwShown, restageSys, trayHere, ehciHere, leftHere, takeHere;
static int compGap;
static char storShort[200];
static RECT st_rect(HWND d, HWND c);

#ifdef _WIN64
static INT_PTR CALLBACK st_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
#else
static BOOL CALLBACK st_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
#endif
{
    (void)dlg;
    (void)msg;
    (void)wp;
    (void)lp;
    return FALSE;
}

static void st(int ok, const char *what)
{
    CHECK(ok, what);
}

#include "wizcomponents_body.h"

int main(void)
{
    HWND parent;

    RdcuHostNoDialogs();
    hInst = GetModuleHandleA(NULL);
    parent = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 1, 1,
                           NULL, NULL, hInst, NULL);
    CHECK_EQ(parent != NULL, 1, "create a hidden parent for Components");
    if (parent) {
        storShown = INST_STOR_INFO;
        CHECK_EQ(comp_shown(IDC_C_STOR_T), INST_STOR_INFO,
                 "Components shows the storage information line");
        st_comp_variant(parent, "98 SE with NUSB", INST_STOR_INFO, 1, 0, 1, 1, 1, 1,
                        "NUSB's USB storage found and kept");
        DestroyWindow(parent);
    }
    printf("test_wizcomponents: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
