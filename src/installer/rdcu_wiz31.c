/* The USER32 sheet and control adapters for NT 3.1 and 3.5 (0232, route 3). */
#define WIN32_LEAN_AND_MEAN
#include "rdcu_wiz31.h"
#include "rdcuwiz_res.h"
#include <string.h>
#include <limits.h>

typedef struct {
    PROPSHEETPAGEA spec;
    HWND window;
    SIZE size;
} PAGE31;

static HWND keySheet;           /* the sheet key_filter serves */
static HHOOK keyHook;

typedef struct {
    const PROPSHEETHEADERA *header;
    HWND category;
    POINT pageOrigin;
    int current;
    BOOL wizard;
    BOOL dispatching;
} SHEET31;

int rdcu31_wiz_action(int page, int count, int button, LONG result)
{
    if (result == 0) {
        switch (button) {
        case PSBTN_BACK:
            if (page > 0) return page - 1;
            break;
        case PSBTN_NEXT:
            if (page < count - 1) return page + 1;
            break;
        case PSBTN_FINISH:
            return RDCU31_ACCEPT;
        case PSBTN_CANCEL:
            return RDCU31_CANCEL;
        }
    }
    return page;
}

/* The buffer has room for three extra bytes. Measure each candidate as
 * drawn, since the dots can change the spacing of the preceding glyph. */
void rdcu31_fit_cell(char *text, int width, int (*measure)(void *, const char *, int),
                     void *context)
{
    char *end = text + strlen(text);

    if (measure(context, text, (int)(end - text)) <= width) return;
    while (end > text) {
        end = CharPrevA(text, end);
        memcpy(end, "...", 4);
        if (measure(context, text, (int)(end - text) + 3) <= width) return;
    }
    text[0] = '\0';
}

HPROPSHEETPAGE rdcu31_CreatePropertySheetPageA(const PROPSHEETPAGEA *spec)
{
    PAGE31 *page;

    if (spec->dwSize != PROPSHEETPAGEA_V1_SIZE || spec->pfnDlgProc == NULL ||
        (spec->dwFlags & ~(PSP_USETITLE | PSP_HASHELP)) != 0) {
        return NULL;
    }
    page = (PAGE31 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                               sizeof(*page));
    if (page != NULL) {
        memcpy(&page->spec, spec, PROPSHEETPAGEA_V1_SIZE);
    }
    return (HPROPSHEETPAGE)page;
}

BOOL rdcu31_DestroyPropertySheetPage(HPROPSHEETPAGE page)
{
    return HeapFree(GetProcessHeap(), 0, page);
}

static PAGE31 *sheet_page(const SHEET31 *s, int index)
{
    return (PAGE31 *)s->header->phpage[index];
}

static HWND current_page(const SHEET31 *s)
{
    return s->current < 0 ? NULL : sheet_page(s, s->current)->window;
}

static LONG notify_page(HWND sheet, HWND page, UINT code)
{
    PSHNOTIFY n;

    if (page == NULL) return 0;
    n.hdr.hwndFrom = sheet;
    n.hdr.idFrom = 0;
    n.hdr.code = code;
    n.lParam = 0;
    SetWindowLongA(page, DWL_MSGRESULT, 0);
    SendMessageA(page, WM_NOTIFY, 0, (LPARAM)&n);
    return GetWindowLongA(page, DWL_MSGRESULT);
}

static BOOL show_page(HWND sheet, SHEET31 *s, int index)
{
    PAGE31 *page = sheet_page(s, index);

    if (page->window == NULL) {
        HWND w = CreateDialogParamA(page->spec.hInstance,
                                    page->spec.pszTemplate, sheet,
                                    page->spec.pfnDlgProc, (LPARAM)&page->spec);
        if (w == NULL) return FALSE;
        page->window = w;
        SetWindowLongA(w, GWL_STYLE,
                       GetWindowLongA(w, GWL_STYLE) & ~WS_CAPTION);
        SetWindowLongA(w, GWL_EXSTYLE,
                       GetWindowLongA(w, GWL_EXSTYLE) | WS_EX_CONTROLPARENT);
        if (!SetWindowPos(w, s->category != NULL ? s->category : HWND_TOP,
                          s->pageOrigin.x, s->pageOrigin.y,
                          page->size.cx, page->size.cy,
                          SWP_NOACTIVATE | SWP_FRAMECHANGED)) {
            return FALSE;
        }
        EnableWindow(w, TRUE);
    }
    if (s->current >= 0) ShowWindow(current_page(s), SW_HIDE);
    s->current = index;
    ShowWindow(page->window, SW_SHOWNA);
    return TRUE;
}

static void activate_page(HWND sheet, SHEET31 *s, int index, int direction)
{
    HWND focus = GetFocus();
    int old = s->current;
    int count = (int)s->header->nPages;

    while (index >= 0 && index < count) {
        HWND w;

        if (!show_page(sheet, s, index)) break;
        w = current_page(s);
        if (notify_page(sheet, w, PSN_SETACTIVE) == 0) {
            if (s->category != NULL) {
                SendMessageA(s->category, CB_SETCURSEL, index, 0);
            }
            if (focus != s->category || focus == NULL) {
                focus = GetNextDlgTabItem(w, NULL, FALSE);
                if (focus == NULL) focus = GetNextDlgTabItem(sheet, NULL, FALSE);
                if (focus != NULL) {
                    SendMessageA(sheet, WM_NEXTDLGCTL, (WPARAM)focus, TRUE);
                }
            }
            return;
        }
        if (direction == 0) break;
        index += direction;
        if (old >= 0 && (index < 0 || index >= count)) {
            /* A run of skipped pages at the end leaves the old one active. */
            if (show_page(sheet, s, old)) {
                notify_page(sheet, current_page(s), PSN_SETACTIVE);
                return;
            }
            break;
        }
    }
    EndDialog(sheet, -1);
}

static void wizard_buttons(HWND sheet, DWORD flags)
{
    HWND back = GetDlgItem(sheet, IDC_BACK31);
    HWND next = GetDlgItem(sheet, IDC_NEXT31);
    HWND finish = GetDlgItem(sheet, IDC_FINISH31);
    BOOL finishing = (flags & (PSWIZB_FINISH | PSWIZB_DISABLEDFINISH)) != 0;
    int def = IDCANCEL;

    EnableWindow(back, (flags & PSWIZB_BACK) != 0);
    EnableWindow(next, (flags & PSWIZB_NEXT) != 0);
    EnableWindow(finish, (flags & PSWIZB_FINISH) != 0);
    ShowWindow(next, finishing ? SW_HIDE : SW_SHOWNA);
    ShowWindow(finish, finishing ? SW_SHOWNA : SW_HIDE);
    if (finishing && IsWindowEnabled(finish)) def = IDC_FINISH31;
    else if (!finishing && IsWindowEnabled(next)) def = IDC_NEXT31;
    else if (IsWindowEnabled(back)) def = IDC_BACK31;
    SendMessageA(sheet, DM_SETDEFID, def, 0);
}

static void wizard_press(HWND sheet, SHEET31 *s, int button)
{
    UINT code;
    LONG result;
    int dest;
    UINT i;

    switch (button) {
    case PSBTN_BACK:   code = PSN_WIZBACK; break;
    case PSBTN_NEXT:   code = PSN_WIZNEXT; break;
    case PSBTN_FINISH: code = PSN_WIZFINISH; break;
    case PSBTN_CANCEL: code = PSN_QUERYCANCEL; break;
    case PSBTN_HELP:   code = PSN_HELP; break;
    default: return;
    }
    result = notify_page(sheet, current_page(s), code);
    dest = rdcu31_wiz_action(s->current, (int)s->header->nPages, button, result);
    if (dest == RDCU31_ACCEPT) {
        EndDialog(sheet, IDOK);
    } else if (dest == RDCU31_CANCEL) {
        for (i = 0; i < s->header->nPages; ++i) {
            notify_page(sheet, sheet_page(s, i)->window, PSN_RESET);
        }
        EndDialog(sheet, IDCANCEL);
    } else if (dest != s->current) {
        activate_page(sheet, s, dest, dest > s->current ? 1 : -1);
    }
}

static void settings_press(HWND sheet, SHEET31 *s, int button)
{
    UINT i;

    switch (button) {
    case PSBTN_CANCEL:
        EndDialog(sheet, IDCANCEL);
        break;
    case PSBTN_HELP:
        notify_page(sheet, current_page(s), PSN_HELP);
        break;
    case PSBTN_OK:
        if (notify_page(sheet, current_page(s), PSN_KILLACTIVE) != 0) return;
        for (i = 0; i < s->header->nPages; ++i) {
            if (notify_page(sheet, sheet_page(s, i)->window, PSN_APPLY) != 0) {
                if ((int)i != s->current) activate_page(sheet, s, (int)i, 0);
                return;
            }
        }
        EndDialog(sheet, IDOK);
        break;
    }
}

static void press_button(HWND sheet, SHEET31 *s, int button)
{
    if (s->current < 0 || s->dispatching) return;
    s->dispatching = TRUE;
    if (s->wizard) wizard_press(sheet, s, button);
    else settings_press(sheet, s, button);
    s->dispatching = FALSE;
}

static void change_category(HWND sheet, SHEET31 *s)
{
    int index = (int)SendMessageA(s->category, CB_GETCURSEL, 0, 0);

    if (index < 0 || index == s->current || s->dispatching) return;
    s->dispatching = TRUE;
    if (notify_page(sheet, current_page(s), PSN_KILLACTIVE) != 0) {
        SendMessageA(s->category, CB_SETCURSEL, s->current, 0);
    } else {
        activate_page(sheet, s, index, 0);
    }
    s->dispatching = FALSE;
}

static const int buttonId[] = {
    IDC_BACK31, IDC_NEXT31, IDC_FINISH31, IDOK, 0, IDCANCEL, IDHELP
};

static BOOL sheet_layout(HWND sheet, SHEET31 *s)
{
    RECT size, frame, client;
    UINT i;
    int dx, dy;
    BOOL categories = !s->wizard && s->header->nPages > 1;

    SetRect(&size, 0, 0, 0, 0);
    for (i = 0; i < s->header->nPages; ++i) {
        PAGE31 *page = sheet_page(s, i);
        const PROPSHEETPAGEA *p = &page->spec;
        HRSRC resource = FindResourceA(p->hInstance, p->pszTemplate, RT_DIALOG);
        HGLOBAL data;
        const DLGTEMPLATE *tmpl;
        RECT bounds;

        if (resource == NULL ||
            SizeofResource(p->hInstance, resource) < sizeof(*tmpl)) return FALSE;
        data = LoadResource(p->hInstance, resource);
        if (data == NULL) return FALSE;
        tmpl = (const DLGTEMPLATE *)LockResource(data);
        if (tmpl == NULL || tmpl->cx <= 0 || tmpl->cy <= 0) return FALSE;
        SetRect(&bounds, 0, 0, tmpl->cx, tmpl->cy);
        if (!MapDialogRect(sheet, &bounds)) return FALSE;
        page->size.cx = bounds.right;
        page->size.cy = bounds.bottom;
        if (tmpl->cx > size.right) size.right = tmpl->cx;
        if (tmpl->cy > size.bottom) size.bottom = tmpl->cy;
        if (categories &&
            SendMessageA(s->category, CB_ADDSTRING, 0,
                         (LPARAM)p->pszTitle) < 0) return FALSE;
    }
    /* The sheet and page templates share a font, so one MapDialogRect
     * converts the largest page and the margins to their pixel sizes. */
    size.right += 12;
    size.bottom += categories ? 51 : 32;
    if (!MapDialogRect(sheet, &size) ||
        !GetWindowRect(sheet, &frame) || !GetClientRect(sheet, &client)) {
        return FALSE;
    }
    dx = size.right - client.right;
    dy = size.bottom - client.bottom;
    for (i = 0; i < sizeof(buttonId) / sizeof(buttonId[0]); ++i) {
        HWND b = buttonId[i] != 0 ? GetDlgItem(sheet, buttonId[i]) : NULL;
        RECT r;
        POINT pt;

        if (b == NULL) continue;
        if (!GetWindowRect(b, &r)) return FALSE;
        pt.x = r.left;
        pt.y = r.top;
        ScreenToClient(sheet, &pt);
        if (!SetWindowPos(b, NULL, pt.x + dx, pt.y + dy, 0, 0,
                          SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE)) return FALSE;
    }
    if (!categories) ShowWindow(s->category, SW_HIDE);
    if (!(s->header->dwFlags & PSH_HASHELP)) {
        ShowWindow(GetDlgItem(sheet, IDHELP), SW_HIDE);
    }
    SetRect(&size, 0, 0, 6, categories ? 25 : 6);
    if (!MapDialogRect(sheet, &size)) return FALSE;
    s->pageOrigin.x = size.right;
    s->pageOrigin.y = size.bottom;
    dx += frame.right - frame.left;
    dy += frame.bottom - frame.top;
    return SetWindowPos(sheet, NULL, (GetSystemMetrics(SM_CXSCREEN) - dx) / 2,
                        (GetSystemMetrics(SM_CYSCREEN) - dy) / 2, dx, dy,
                        SWP_NOZORDER | SWP_NOACTIVATE);
}

static BOOL CALLBACK sheet_proc(HWND sheet, UINT msg, WPARAM wp, LPARAM lp)
{
    SHEET31 *s = (SHEET31 *)GetWindowLongA(sheet, GWL_USERDATA);
    int button;

    if (msg == WM_INITDIALOG) {
        s = (SHEET31 *)lp;
        SetWindowLongA(sheet, GWL_USERDATA, (LONG)s);
        s->category = GetDlgItem(sheet, IDC_CATEGORY31);
        keySheet = sheet;
        SetWindowTextA(sheet, s->header->pszCaption);
        if (!sheet_layout(sheet, s)) {
            EndDialog(sheet, -1);
            return FALSE;
        }
        if (s->wizard) wizard_buttons(sheet, 0);
        s->dispatching = TRUE;
        if (s->header->dwFlags & PSH_USECALLBACK) {
            s->header->pfnCallback(sheet, PSCB_INITIALIZED, 0);
        }
        activate_page(sheet, s, 0, s->wizard ? 1 : 0);
        s->dispatching = FALSE;
        return FALSE;
    }
    if (s == NULL) return FALSE;
    switch (msg) {
    case PSM_SETWIZBUTTONS:
        if (s->wizard) wizard_buttons(sheet, (DWORD)lp);
        return TRUE;
    case PSM_PRESSBUTTON:
        press_button(sheet, s, (int)wp);
        return TRUE;
    case PSM_GETCURRENTPAGEHWND:
        SetWindowLongA(sheet, DWL_MSGRESULT, (LONG)current_page(s));
        return TRUE;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) != SC_CLOSE) break;
        /* fall through */
    case WM_CLOSE:
        press_button(sheet, s, PSBTN_CANCEL);
        return TRUE;
    case WM_COMMAND:
        if (!s->wizard && LOWORD(wp) == IDC_CATEGORY31 &&
            HIWORD(wp) == CBN_SELCHANGE) {
            change_category(sheet, s);
            return TRUE;
        }
        for (button = 0; button <= PSBTN_MAX; ++button) {
            if (buttonId[button] != 0 && LOWORD(wp) == buttonId[button]) {
                HWND b = GetDlgItem(sheet, buttonId[button]);
                if (b != NULL && IsWindowVisible(b) && IsWindowEnabled(b)) {
                    press_button(sheet, s, button);
                }
                return TRUE;
            }
        }
        break;
    }
    return FALSE;
}

/* NT 3.1 and 3.5 know no WS_EX_CONTROLPARENT: their dialog manager moves the
 * focus among the sheet's own controls and never into the page. */
#define TABS31 96
typedef struct {
    HWND item[TABS31];
    int count;
} TABS31LIST;

static void tab_items(HWND parent, HWND page, TABS31LIST *t)
{
    HWND w;

    for (w = GetWindow(parent, GW_CHILD); w != NULL;
         w = GetWindow(w, GW_HWNDNEXT)) {
        LONG style = GetWindowLongA(w, GWL_STYLE);

        if (!(style & WS_VISIBLE) || (style & WS_DISABLED)) {
            continue;
        }
        if (w == page) {
            tab_items(w, NULL, t);
        } else if ((style & WS_TABSTOP) && t->count < TABS31) {
            t->item[t->count++] = w;
        }
    }
}

/* The control Tab goes to from `from`, or before it; NULL where none. */
static HWND tab_target(HWND sheet, HWND page, HWND from, BOOL back)
{
    TABS31LIST t;
    int i;

    t.count = 0;
    tab_items(sheet, page, &t);
    for (i = 0; i < t.count; ++i) {
        if (t.item[i] == from || IsChild(t.item[i], from)) {
            return t.item[(i + (back ? t.count - 1 : 1)) % t.count];
        }
    }
    return NULL;
}

static BOOL is_radio(HWND w)
{
    char name[16];

    return w != NULL && GetClassNameA(w, name, sizeof(name)) != 0 &&
           lstrcmpiA(name, "Button") == 0 &&
           (GetWindowLongA(w, GWL_STYLE) & 0xFL) == BS_AUTORADIOBUTTON;
}

/* An arrow key in the page: the next choice of the group, chosen. */
static HWND radio_target(HWND page, HWND from, BOOL back)
{
    HWND to;

    if (page == NULL || !is_radio(from) || GetParent(from) != page) {
        return NULL;
    }
    to = GetNextDlgGroupItem(page, from, back);
    return to != from && is_radio(to) ? to : NULL;
}

static void radio_choose(HWND page, HWND from, HWND to)
{
    /* One tab stop for the group, at the choice, as later systems keep it. */
    SetWindowLongA(from, GWL_STYLE,
                   GetWindowLongA(from, GWL_STYLE) & ~WS_TABSTOP);
    SetWindowLongA(to, GWL_STYLE, GetWindowLongA(to, GWL_STYLE) | WS_TABSTOP);
    SendMessageA(from, BM_SETCHECK, BST_UNCHECKED, 0);
    SendMessageA(to, BM_SETCHECK, BST_CHECKED, 0);
    SetFocus(to);
    SendMessageA(page, WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(to), BN_CLICKED),
                 (LPARAM)to);
}

/* 1 the label underlines c: "&c", where "&&" is an ampersand. */
static BOOL has_mnemonic(HWND w, char c)
{
    char text[96];
    const char *at;

    if (GetWindowTextA(w, text, sizeof(text)) == 0) {
        return FALSE;
    }
    for (at = text; *at != '\0'; ++at) {
        if (*at == '&' && *++at != '&') {
            char have[2], want[2];

            have[0] = *at;
            want[0] = c;
            have[1] = want[1] = '\0';
            return *at != '\0' && lstrcmpiA(have, want) == 0;
        }
        if (*at == '\0') {
            break;
        }
    }
    return FALSE;
}

/* Alt and a letter in the page, whose labels the old dialog manager does
 * not read either: the button is pressed, a text's control gets the focus.
 * The page's and the sheet's own letters differ. */
static BOOL alt_key(HWND page, char c)
{
    HWND w;
    char name[16];

    for (w = page != NULL ? GetWindow(page, GW_CHILD) : NULL; w != NULL;
         w = GetWindow(w, GW_HWNDNEXT)) {
        LONG style = GetWindowLongA(w, GWL_STYLE);

        if (!(style & WS_VISIBLE) || (style & WS_DISABLED) ||
            GetClassNameA(w, name, sizeof(name)) == 0) {
            continue;
        }
        if (lstrcmpiA(name, "Button") == 0 &&
            ((style & 0xFL) == BS_PUSHBUTTON ||
             (style & 0xFL) == BS_DEFPUSHBUTTON) && has_mnemonic(w, c)) {
            SetFocus(w);
            PostMessageA(page, WM_COMMAND,
                         MAKEWPARAM(GetDlgCtrlID(w), BN_CLICKED), (LPARAM)w);
            return TRUE;
        }
        if (lstrcmpiA(name, "Static") == 0 && !(style & SS_NOPREFIX) &&
            has_mnemonic(w, c)) {
            HWND to = GetNextDlgTabItem(page, w, FALSE);

            if (to != NULL) {
                SetFocus(to);
                return TRUE;
            }
        }
    }
    return FALSE;
}

static LRESULT CALLBACK key_filter(int code, WPARAM wp, LPARAM lp)
{
    const MSG *m = (const MSG *)lp;

    if (code == MSGF_DIALOGBOX &&
        (m->message == WM_KEYDOWN || m->message == WM_SYSCHAR) &&
        keySheet != NULL && IsChild(keySheet, m->hwnd)) {
        SHEET31 *s = (SHEET31 *)GetWindowLongA(keySheet, GWL_USERDATA);
        HWND page = s != NULL ? current_page(s) : NULL;
        HWND from = GetFocus();
        HWND to;

        if (m->message == WM_SYSCHAR) {
            if (alt_key(page, (char)m->wParam)) {
                return 1;
            }
        } else if (m->wParam == VK_TAB && GetKeyState(VK_CONTROL) >= 0) {
            to = tab_target(keySheet, page, from, GetKeyState(VK_SHIFT) < 0);
            if (to != NULL) {
                if (GetParent(to) == keySheet) {
                    SendMessageA(keySheet, WM_NEXTDLGCTL, (WPARAM)to, TRUE);
                } else {
                    SetFocus(to);
                }
                return 1;
            }
        } else if (m->wParam == VK_DOWN || m->wParam == VK_RIGHT ||
                   m->wParam == VK_UP || m->wParam == VK_LEFT) {
            to = radio_target(page, from,
                              m->wParam == VK_UP || m->wParam == VK_LEFT);
            if (to != NULL) {
                radio_choose(page, from, to);
                return 1;
            }
        }
    }
    return CallNextHookEx(keyHook, code, wp, lp);
}

int rdcu31_PropertySheetA(const PROPSHEETHEADERA *header)
{
    SHEET31 s;
    HWND sheetBefore = keySheet;
    HHOOK hookBefore = keyHook;
    int outcome = -1;
    UINT i;

    memset(&s, 0, sizeof(s));
    s.header = header;
    s.current = -1;
    s.wizard = (header->dwFlags & PSH_WIZARD) != 0;
    if (header->nPages != 0 && rdcu31_register_bar(header->hInstance)) {
        /* 3.51 and later have the style. One hook serves a sheet opened from
         * a sheet. */
        if (hookBefore == NULL && LOWORD(GetVersion()) != 0x3303 &&
            LOBYTE(GetVersion()) < 4) {
            keyHook = SetWindowsHookExA(WH_MSGFILTER, key_filter, NULL,
                                        GetCurrentThreadId());
        }
        outcome = (int)DialogBoxParamA(header->hInstance,
                      MAKEINTRESOURCEA(s.wizard ? IDD_SHEET31 : IDD_SETSHEET31),
                      header->hwndParent, sheet_proc, (LPARAM)&s);
        if (hookBefore == NULL && keyHook != NULL) {
            UnhookWindowsHookEx(keyHook);
        }
        keyHook = hookBefore;
        keySheet = sheetBefore;
    }
    /* DialogBox has destroyed its child windows before the page copies go. */
    for (i = 0; i < header->nPages; ++i) {
        rdcu31_DestroyPropertySheetPage(header->phpage[i]);
    }
    return outcome == IDCANCEL ? 0 : outcome;
}

typedef HBRUSH (WINAPI *COLORBRUSH31)(int);
typedef int (WINAPI *SCROLLINFO31)(HWND, int, const SCROLLINFO *, BOOL);

HBRUSH rdcu31_GetSysColorBrush(int index)
{
    static COLORBRUSH31 real;
    static BOOL resolved;
    static HBRUSH brush[32];

    if (!resolved) {
        real = (COLORBRUSH31)GetProcAddress(GetModuleHandleA("user32.dll"),
                                            "GetSysColorBrush");
        resolved = TRUE;
    }
    if (real != NULL) return real(index);
    if (index < 0 || index >= sizeof(brush) / sizeof(brush[0])) return NULL;
    if (brush[index] == NULL) brush[index] = CreateSolidBrush(GetSysColor(index));
    return brush[index];
}

int rdcu31_SetScrollInfo(HWND window, int bar, const SCROLLINFO *info,
                         BOOL redraw)
{
    static SCROLLINFO31 real;
    static BOOL resolved;

    if (!resolved) {
        real = (SCROLLINFO31)GetProcAddress(GetModuleHandleA("user32.dll"),
                                            "SetScrollInfo");
        resolved = TRUE;
    }
    if (real != NULL) return real(window, bar, info, redraw);
    if (info->fMask & SIF_RANGE) {
        int max = info->nMax;

        /* The old scroll bar has a fixed thumb. Keep its travel equal to
         * the range of positions the page-based scroll bar can reach. */
        if ((info->fMask & SIF_PAGE) && info->nPage > 1) {
            max -= (int)(info->nPage - 1);
            if (max < info->nMin) max = info->nMin;
        }
        SetScrollRange(window, bar, info->nMin, max, redraw);
    }
    if (info->fMask & SIF_POS) SetScrollPos(window, bar, info->nPos, redraw);
    return GetScrollPos(window, bar);
}

#define BAR_LO  0
#define BAR_HI  (sizeof(LONG))
#define BAR_POS (2 * sizeof(LONG))

static LONG bar_setpos(HWND bar, LONG pos)
{
    LONG lo = GetWindowLongA(bar, BAR_LO);
    LONG hi = GetWindowLongA(bar, BAR_HI);
    LONG old = GetWindowLongA(bar, BAR_POS);

    if (pos < lo) pos = lo;
    if (pos > hi) pos = hi;
    if (pos != old) {
        SetWindowLongA(bar, BAR_POS, pos);
        InvalidateRect(bar, NULL, FALSE);
    }
    return old;
}

static LRESULT CALLBACK bar_proc(HWND bar, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        SetWindowLongA(bar, BAR_HI, 100);
        return 0;
    case PBM_SETRANGE:
        {
            int lo = (short)LOWORD(lp);
            int hi = (short)HIWORD(lp);
            LRESULT old = MAKELPARAM(GetWindowLongA(bar, BAR_LO),
                                     GetWindowLongA(bar, BAR_HI));

            SetWindowLongA(bar, BAR_LO, lo);
            SetWindowLongA(bar, BAR_HI, hi >= lo ? hi : lo);
            bar_setpos(bar, GetWindowLongA(bar, BAR_POS));
            InvalidateRect(bar, NULL, FALSE);
            return old;
        }
    case PBM_SETPOS:
        return bar_setpos(bar, (LONG)wp);
    case PBM_GETPOS:
        return GetWindowLongA(bar, BAR_POS);
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        {
            PAINTSTRUCT paint;
            RECT filled, rest;
            LONG lo = GetWindowLongA(bar, BAR_LO);
            LONG hi = GetWindowLongA(bar, BAR_HI);
            LONG pos = GetWindowLongA(bar, BAR_POS);
            HDC dc = BeginPaint(bar, &paint);

            GetClientRect(bar, &filled);
            rest = filled;
            filled.right = hi > lo ? MulDiv(rest.right, pos - lo, hi - lo) : 0;
            rest.left = filled.right;
            FillRect(dc, &filled, rdcu31_GetSysColorBrush(COLOR_HIGHLIGHT));
            FillRect(dc, &rest, rdcu31_GetSysColorBrush(COLOR_WINDOW));
            EndPaint(bar, &paint);
            return 0;
        }
    }
    return DefWindowProcA(bar, msg, wp, lp);
}

BOOL rdcu31_register_bar(HINSTANCE instance)
{
    WNDCLASSA wc;

    memset(&wc, 0, sizeof(wc));
    wc.cbWndExtra = 3 * sizeof(LONG);
    wc.hInstance = instance;
    wc.lpfnWndProc = bar_proc;
    wc.lpszClassName = RDCU31_BAR_CLASS;
    return RegisterClassA(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

#define LIST_COLUMNS 3

typedef struct {
    WNDPROC original;
    int count;
    int widths[LIST_COLUMNS];
    int edges[LIST_COLUMNS];
} LIST31;

static const char listProperty[] = "RdcuList31";

static LRESULT CALLBACK list_proc(HWND list, UINT msg, WPARAM wp, LPARAM lp)
{
    LIST31 *state = (LIST31 *)GetPropA(list, listProperty);
    WNDPROC original = state->original;

    if (msg == WM_NCDESTROY) {
        SetWindowLongA(list, GWL_WNDPROC, (LONG)original);
        RemovePropA(list, listProperty);
        HeapFree(GetProcessHeap(), 0, state);
    }
    return CallWindowProcA(original, list, msg, wp, lp);
}

static LIST31 *list_state(HWND list)
{
    LIST31 *state = (LIST31 *)GetPropA(list, listProperty);

    if (state == NULL) {
        state = (LIST31 *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY,
                                   sizeof(*state));
        if (state == NULL) return NULL;
        if (!SetPropA(list, listProperty, (HANDLE)state)) {
            HeapFree(GetProcessHeap(), 0, state);
            return NULL;
        }
        state->original = (WNDPROC)SetWindowLongA(list, GWL_WNDPROC, (LONG)list_proc);
        if (state->original == NULL) {
            RemovePropA(list, listProperty);
            HeapFree(GetProcessHeap(), 0, state);
            return NULL;
        }
    }
    return state;
}

int rdcu31_list_count(HWND list)
{
    return (int)SendMessageA(list, LB_GETCOUNT, 0, 0);
}

BOOL rdcu31_list_clear(HWND list)
{
    SendMessageA(list, LB_RESETCONTENT, 0, 0);
    return TRUE;
}

int rdcu31_list_column(HWND list, int index, const LVCOLUMNA *column)
{
    LIST31 *state = list_state(list);
    RECT base;
    int stops[LIST_COLUMNS];
    int i, width = 0;

    if (state == NULL || index < 0 || index > state->count ||
        index >= LIST_COLUMNS) return -1;
    SetRect(&base, 0, 0, 4, 0);
    if (!MapDialogRect(GetParent(list), &base) || base.right == 0) return -1;
    {
        int widths[LIST_COLUMNS];
        int count = state->count <= index ? index + 1 : state->count;

        memcpy(widths, state->widths, sizeof(widths));
        widths[index] = column->cx;
        for (i = 0; i < count; ++i) {
            width += widths[i];
            stops[i] = MulDiv(width, 4, base.right);
        }
        /* The state changes only when the tab stops were taken. */
        if (!SendMessageA(list, LB_SETTABSTOPS, count, (LPARAM)stops)) return -1;
        memcpy(state->widths, widths, sizeof(widths));
        state->count = count;
        for (i = 0; i < count; ++i) {
            state->edges[i] = MulDiv(stops[i], base.right, 4);
        }
    }
    return index;
}

int rdcu31_list_columns(HWND list)
{
    const LIST31 *state = (const LIST31 *)GetPropA(list, listProperty);

    return state != NULL ? state->count : 0;
}

static int measure_cell(void *context, const char *text, int length)
{
    SIZE size;

    if (!GetTextExtentPoint32A((HDC)context, text, length, &size)) return INT_MAX;
    return size.cx;
}

static void list_fit_cell(HWND list, int column, const char *text, char *out)
{
    const LIST31 *state = (const LIST31 *)GetPropA(list, listProperty);
    RECT client;
    HDC dc;
    HFONT font;
    HGDIOBJ oldFont = NULL;
    char *p = out;
    int left = 0, right;

    if (!GetClientRect(list, &client) || (dc = GetDC(list)) == NULL) {
        out[0] = '\0';
        return;
    }
    /* The last column ends clear of the vertical bar that rows may bring. */
    right = client.right - GetSystemMetrics(SM_CXVSCROLL);
    if (state != NULL) {
        if (column > 0 && column <= state->count) left = state->edges[column - 1];
        if (column + 1 < state->count && state->edges[column] < right) {
            right = state->edges[column];
        }
    }
    font = (HFONT)SendMessageA(list, WM_GETFONT, 0, 0);
    if (font != NULL) oldFont = SelectObject(dc, font);
    while (*text != '\0') {
        *p++ = *text == '\t' ? ' ' : *text;
        ++text;
    }
    *p = '\0';
    /* Allow for the inset and keep the text clear of the next tab stop. */
    rdcu31_fit_cell(out, right - left - 2, measure_cell, dc);
    if (oldFont != NULL) SelectObject(dc, oldFont);
    ReleaseDC(list, dc);
}

int rdcu31_list_insert(HWND list, const LVITEMA *item)
{
    char *cell = (char *)HeapAlloc(GetProcessHeap(), 0, strlen(item->pszText) + 4);
    int result;

    if (cell == NULL) return LB_ERRSPACE;
    list_fit_cell(list, 0, item->pszText, cell);
    result = (int)SendMessageA(list, LB_INSERTSTRING, item->iItem, (LPARAM)cell);
    HeapFree(GetProcessHeap(), 0, cell);
    return result;
}

void rdcu31_list_text(HWND list, int index, int column, const char *text)
{
    int length = (int)SendMessageA(list, LB_GETTEXTLEN, index, 0);
    int selected, top, i;
    size_t textLength;
    char *old, *row, *start, *end, *out;

    if (length < 0 || column < 0 || column >= LIST_COLUMNS) return;
    textLength = strlen(text);
    old = (char *)HeapAlloc(GetProcessHeap(), 0, length + 1);
    row = (char *)HeapAlloc(GetProcessHeap(), 0, length + textLength + column + 4);
    if (old != NULL && row != NULL &&
        SendMessageA(list, LB_GETTEXT, index, (LPARAM)old) != LB_ERR) {
        start = old;
        out = row;
        for (i = 0; i < column; ++i) {
            end = strchr(start, '\t');
            if (end == NULL) end = start + strlen(start);
            memcpy(out, start, end - start);
            out += end - start;
            *out++ = '\t';
            start = *end == '\t' ? end + 1 : end;
        }
        end = strchr(start, '\t');
        list_fit_cell(list, column, text, out);
        out += strlen(out);
        if (end != NULL) memcpy(out, end, strlen(end) + 1);
        else *out = '\0';

        selected = (int)SendMessageA(list, LB_GETCURSEL, 0, 0);
        top = (int)SendMessageA(list, LB_GETTOPINDEX, 0, 0);
        /* Keep the old row if Windows cannot allocate the replacement. */
        if (SendMessageA(list, LB_INSERTSTRING, index, (LPARAM)row) >= 0) {
            SendMessageA(list, LB_DELETESTRING, index + 1, 0);
            SendMessageA(list, LB_SETCURSEL, selected, 0);
            SendMessageA(list, LB_SETTOPINDEX, top, 0);
        }
    }
    if (old != NULL) HeapFree(GetProcessHeap(), 0, old);
    if (row != NULL) HeapFree(GetProcessHeap(), 0, row);
}

void rdcu31_list_state(HWND list, int index, UINT state, UINT mask)
{
    if ((mask & (LVIS_SELECTED | LVIS_FOCUSED)) != 0) {
        SendMessageA(list, LB_SETCURSEL, (state & mask) != 0 ? index : -1, 0);
    }
}

BOOL rdcu31_list_rect(HWND list, int index, RECT *rect)
{
    return SendMessageA(list, LB_GETITEMRECT, index, (LPARAM)rect) != LB_ERR;
}

/* The /selftest script drives the same modal dialogs as Setup. */
typedef struct {
    UINT code;
    int page;
} NOTICE31;

typedef struct {
    void (*check)(int, const char *);
    int step;
    int count;
    BOOL wizard;
    NOTICE31 seen[32];
} TEST31;

static TEST31 *test31;

static BOOL CALLBACK test_page(HWND page, UINT msg, WPARAM wp, LPARAM lp)
{
    int index;
    LONG result = 0;
    NMHDR *n;

    (void)wp;
    if (msg == WM_INITDIALOG) {
        SetWindowLongA(page, GWL_USERDATA, ((PROPSHEETPAGEA *)lp)->lParam);
        return TRUE;
    }
    if (msg != WM_NOTIFY) return FALSE;
    index = (int)GetWindowLongA(page, GWL_USERDATA);
    n = (NMHDR *)lp;
    if (n->hwndFrom != GetParent(page)) return FALSE;
    if (test31->count < sizeof(test31->seen) / sizeof(test31->seen[0])) {
        test31->seen[test31->count].code = n->code;
        test31->seen[test31->count].page = index;
    }
    ++test31->count;
    if (test31->wizard) {
        if (n->code == PSN_SETACTIVE) {
            if (index == 1 && test31->step <= 4) result = -1;
            SendMessageA(GetParent(page), PSM_SETWIZBUTTONS, 0,
                         index == 2 ? PSWIZB_FINISH :
                         PSWIZB_NEXT | (index ? PSWIZB_BACK : 0));
        } else if (n->code == PSN_WIZNEXT && test31->step == 1) result = -1;
        else if (n->code == PSN_QUERYCANCEL) result = TRUE;
    } else {
        if (n->code == PSN_KILLACTIVE &&
            (test31->step == 1 || test31->step == 3)) result = TRUE;
        if (n->code == PSN_APPLY && index == 0 && test31->step == 4) {
            result = PSNRET_INVALID_NOCHANGEPAGE;
        }
    }
    SetWindowLongA(page, DWL_MSGRESULT, result);
    return TRUE;
}

static int test_current(HWND sheet)
{
    HWND page = PropSheet_GetCurrentPageHwnd(sheet);

    return page != NULL ? (int)GetWindowLongA(page, GWL_USERDATA) : -1;
}

static BOOL test_key(HWND sheet, HWND from, WPARAM key)
{
    MSG m;

    memset(&m, 0, sizeof(m));
    SetFocus(from);
    m.hwnd = from;
    m.message = WM_KEYDOWN;
    m.wParam = key;
    return IsDialogMessageA(sheet, &m);
}

/* MSVC 6 posts these messages in its PropSheet macros. Send them here so
 * each timer step can check its result before advancing the script. */
static void test_press(HWND sheet, int button)
{
    SendMessageA(sheet, PSM_PRESSBUTTON, button, 0);
}

static void test_wizard_step(HWND sheet, int step)
{
    HWND back = GetDlgItem(sheet, IDC_BACK31);
    HWND next = GetDlgItem(sheet, IDC_NEXT31);
    HWND finish = GetDlgItem(sheet, IDC_FINISH31);
    HWND help = GetDlgItem(sheet, IDHELP);

    switch (step) {
    case 1:
        test31->check(!IsWindowEnabled(back) && IsWindowEnabled(next) &&
                      IsWindowVisible(next) && !IsWindowVisible(finish),
                      "early wizard: Back disabled and Next enabled");
        test31->check(test_key(sheet, help, VK_TAB) &&
                      GetParent(GetFocus()) == PropSheet_GetCurrentPageHwnd(sheet),
                      "early wizard: Tab crosses from sheet into page");
        {
            HWND page = PropSheet_GetCurrentPageHwnd(sheet);
            HWND first = tab_target(sheet, page, help, FALSE);

            test31->check(first != NULL && GetParent(first) == page &&
                          tab_target(sheet, page, first, TRUE) == help,
                          "early wizard: the systems without the style go into "
                          "the page and back");
        }
        test_press(sheet, PSBTN_NEXT);
        test31->check(test_current(sheet) == 0, "early wizard: Next veto");
        break;
    case 2:
        test_press(sheet, PSBTN_NEXT);
        test31->check(test_current(sheet) == 2, "early wizard: skip forward");
        SendMessageA(sheet, PSM_SETWIZBUTTONS, 0, PSWIZB_DISABLEDFINISH);
        test31->check(!IsWindowVisible(next) && IsWindowVisible(finish) &&
                      !IsWindowEnabled(finish), "early wizard: disabled Finish");
        SendMessageA(sheet, PSM_SETWIZBUTTONS, 0, PSWIZB_BACK | PSWIZB_FINISH);
        test31->check(IsWindowEnabled(back) && IsWindowEnabled(finish),
                      "early wizard: Back and Finish enabled");
        break;
    case 3:
        test31->check(test_key(sheet, finish, VK_ESCAPE) && test_current(sheet) == 2,
                      "early wizard: Escape sends a refused Cancel");
        break;
    case 4:
        test_press(sheet, PSBTN_BACK);
        test31->check(test_current(sheet) == 0, "early wizard: skip backward");
        break;
    case 5:
        test_press(sheet, PSBTN_NEXT);
        test31->check(test_current(sheet) == 1 && IsWindowEnabled(back) &&
                      IsWindowEnabled(next), "early wizard: Back and Next enabled");
        break;
    case 6:
        test_press(sheet, PSBTN_HELP);
        test_press(sheet, PSBTN_NEXT);
        break;
    case 7:
        test_press(sheet, PSBTN_FINISH);
        break;
    default:
        EndDialog(sheet, -1);
        break;
    }
}

static void test_settings_step(HWND sheet, int step)
{
    HWND combo = GetDlgItem(sheet, IDC_CATEGORY31);

    switch (step) {
    case 1:
    case 2:
        SendMessageA(combo, CB_SETCURSEL, 1, 0);
        SendMessageA(sheet, WM_COMMAND, MAKEWPARAM(IDC_CATEGORY31, CBN_SELCHANGE),
                     (LPARAM)combo);
        test31->check(test_current(sheet) == step - 1 &&
                      SendMessageA(combo, CB_GETCURSEL, 0, 0) == step - 1,
                      "early Settings: category follows kill result");
        break;
    case 3:
        test_press(sheet, PSBTN_OK);
        test31->check(test_current(sheet) == 1, "early Settings: OK kill veto");
        break;
    case 4:
        test_press(sheet, PSBTN_OK);
        test31->check(test_current(sheet) == 0 &&
                      SendMessageA(combo, CB_GETCURSEL, 0, 0) == 0,
                      "early Settings: select the page that refused apply");
        break;
    case 5:
        test31->check(test_key(sheet, PropSheet_GetCurrentPageHwnd(sheet),
                               VK_RETURN), "early Settings: Enter presses OK");
        break;
    default:
        EndDialog(sheet, -1);
        break;
    }
}

static void CALLBACK test_timer(HWND sheet, UINT msg, UINT timer, DWORD time)
{
    (void)msg;
    (void)timer;
    (void)time;
    ++test31->step;
    if (test31->wizard) test_wizard_step(sheet, test31->step);
    else test_settings_step(sheet, test31->step);
}

static int CALLBACK test_initialized(HWND sheet, UINT msg, LPARAM lp)
{
    (void)lp;
    if (msg == PSCB_INITIALIZED) {
        test31->check(test_current(sheet) == -1 && test31->count == 0,
                      "early sheet: initialized callback precedes the first page");
        if (!SetTimer(sheet, 1, 20, test_timer)) {
            EndDialog(sheet, -1);
            test31->check(FALSE, "early sheet: timer could not be created");
        }
    }
    return 0;
}

static void test_sheet(HINSTANCE instance, BOOL wizard,
                       void (*check)(int, const char *))
{
    static const int templates[] = { IDD_WELCOME, IDD_SUMMARY, IDD_FINISH };
    static const char *const titles[] = { "Welcome", "Summary", "Finish" };
    static const NOTICE31 wizardNotices[] = {
        { PSN_SETACTIVE, 0 }, { PSN_WIZNEXT, 0 }, { PSN_WIZNEXT, 0 },
        { PSN_SETACTIVE, 1 }, { PSN_SETACTIVE, 2 }, { PSN_QUERYCANCEL, 2 },
        { PSN_WIZBACK, 2 }, { PSN_SETACTIVE, 1 }, { PSN_SETACTIVE, 0 },
        { PSN_WIZNEXT, 0 }, { PSN_SETACTIVE, 1 }, { PSN_HELP, 1 },
        { PSN_WIZNEXT, 1 }, { PSN_SETACTIVE, 2 }, { PSN_WIZFINISH, 2 }
    };
    static const NOTICE31 settingsNotices[] = {
        { PSN_SETACTIVE, 0 }, { PSN_KILLACTIVE, 0 }, { PSN_KILLACTIVE, 0 },
        { PSN_SETACTIVE, 1 }, { PSN_KILLACTIVE, 1 }, { PSN_KILLACTIVE, 1 },
        { PSN_APPLY, 0 }, { PSN_SETACTIVE, 0 }, { PSN_KILLACTIVE, 0 },
        { PSN_APPLY, 0 }, { PSN_APPLY, 1 }
    };
    TEST31 state;
    PROPSHEETHEADERA header;
    HPROPSHEETPAGE pages[3];
    int count = wizard ? 3 : 2;
    int i;
    const NOTICE31 *expected = wizard ? wizardNotices : settingsNotices;
    size_t bytes = wizard ? sizeof(wizardNotices) : sizeof(settingsNotices);

    for (i = 0; i < count; ++i) {
        PROPSHEETPAGEA p;

        memset(&p, 0, sizeof(p));
        p.dwSize = PROPSHEETPAGEA_V1_SIZE;
        p.dwFlags = PSP_USETITLE | PSP_HASHELP;
        p.hInstance = instance;
        p.pszTemplate = MAKEINTRESOURCEA(templates[i]);
        p.pszTitle = titles[i];
        p.pfnDlgProc = test_page;
        p.lParam = i;
        pages[i] = rdcu31_CreatePropertySheetPageA(&p);
        if (pages[i] == NULL) {
            while (i > 0) rdcu31_DestroyPropertySheetPage(pages[--i]);
            check(FALSE, "early sheet: test page allocation");
            return;
        }
    }
    memset(&state, 0, sizeof(state));
    state.check = check;
    state.wizard = wizard;
    test31 = &state;
    memset(&header, 0, sizeof(header));
    header.dwSize = PROPSHEETHEADERA_V1_SIZE;
    header.dwFlags = PSH_USECALLBACK | PSH_HASHELP | (wizard ? PSH_WIZARD : 0);
    header.hInstance = instance;
    header.pszCaption = "RDC USB Setup";
    header.nPages = (UINT)count;
    header.phpage = pages;
    header.pfnCallback = test_initialized;
    check(rdcu31_PropertySheetA(&header) == IDOK,
          wizard ? "early wizard: Finish closed the sheet" : "early Settings: OK closed the sheet");
    test31 = NULL;
    check(state.count == (int)(bytes / sizeof(*expected)) &&
          memcmp(state.seen, expected, bytes) == 0,
          wizard ? "early wizard: notification order" : "early Settings: notification order");
}

void rdcu31_selftest(HINSTANCE instance, void (*check)(int, const char *))
{
    test_sheet(instance, TRUE, check);
    test_sheet(instance, FALSE, check);
}
