#ifndef RDCU_WIZ31_H
#define RDCU_WIZ31_H

#define IDD_SHEET31       123
#define IDD_SETSHEET31    124
#define IDC_CATEGORY31   1740
#define IDC_BACK31       0x3023
#define IDC_NEXT31       0x3024
#define IDC_FINISH31     0x3025
#define RDCU31_BAR_CLASS "RdcuBar31"

#ifndef RC_INVOKED
#include <windows.h>
#include <commctrl.h>

enum { RDCU31_ACCEPT = -1, RDCU31_CANCEL = -2 };

int rdcu31_wiz_action(int page, int count, int button, LONG result);
void rdcu31_fit_cell(char *text, int width, int (*measure)(void *, const char *, int),
                     void *context);
BOOL rdcu31_register_bar(HINSTANCE instance);
void rdcu31_selftest(HINSTANCE instance, void (*check)(int, const char *));

HPROPSHEETPAGE rdcu31_CreatePropertySheetPageA(const PROPSHEETPAGEA *page);
BOOL rdcu31_DestroyPropertySheetPage(HPROPSHEETPAGE page);
int rdcu31_PropertySheetA(const PROPSHEETHEADERA *header);

int rdcu31_list_count(HWND list);
BOOL rdcu31_list_clear(HWND list);
int rdcu31_list_column(HWND list, int index, const LVCOLUMNA *column);
int rdcu31_list_insert(HWND list, const LVITEMA *item);
void rdcu31_list_text(HWND list, int index, int column, const char *text);
void rdcu31_list_state(HWND list, int index, UINT state, UINT mask);
BOOL rdcu31_list_rect(HWND list, int index, RECT *rect);
int rdcu31_list_columns(HWND list);

HBRUSH rdcu31_GetSysColorBrush(int index);
int rdcu31_SetScrollInfo(HWND window, int bar, const SCROLLINFO *info,
                         BOOL redraw);

#ifdef RDCU_EARLY_WIZ
#define CreatePropertySheetPageA rdcu31_CreatePropertySheetPageA
#define DestroyPropertySheetPage rdcu31_DestroyPropertySheetPage
#define PropertySheetA rdcu31_PropertySheetA
#define GetSysColorBrush rdcu31_GetSysColorBrush
#define SetScrollInfo rdcu31_SetScrollInfo

#undef ListView_GetItemCount
#undef ListView_DeleteAllItems
#undef ListView_InsertColumn
#undef ListView_InsertItem
#undef ListView_SetItemText
#undef ListView_SetItemState
#undef ListView_GetItemRect
#undef ListView_GetHeader
#undef Header_GetItemCount

#define ListView_GetItemCount(lv) rdcu31_list_count(lv)
#define ListView_DeleteAllItems(lv) rdcu31_list_clear(lv)
#define ListView_InsertColumn(lv, i, c) rdcu31_list_column(lv, i, c)
#define ListView_InsertItem(lv, item) rdcu31_list_insert(lv, item)
#define ListView_SetItemText(lv, i, c, text) rdcu31_list_text(lv, i, c, text)
#define ListView_SetItemState(lv, i, state, mask) rdcu31_list_state(lv, i, state, mask)
#define ListView_GetItemRect(lv, i, rect, code) rdcu31_list_rect(lv, i, rect)
#define ListView_GetHeader(lv) (lv)
#define Header_GetItemCount(lv) rdcu31_list_columns(lv)
#endif
#endif
#endif
