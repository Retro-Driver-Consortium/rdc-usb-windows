/* rdcu_inst_stk.c - the USB stacks already on the system, and their boxes
 * (design record 0002, section 8). See rdcu_inst_stk.h. Pure C, no Windows
 * header.
 *
 * The class codes: a USB host controller is PCI base class 0Ch (serial
 * bus), sub-class 03h (USB), and its programming interface is 00h UHCI,
 * 10h OHCI, 20h EHCI, 30h xHCI (PCI Code and ID Assignment Specification,
 * the table of base class 0Ch; xHCI's 30h is also in the eXtensible Host
 * Controller Interface specification, section 5.2.1, "Class Code"), which
 * Windows spells PCI\CC_0C0300, _0C0310, _0C0320 and _0C0330.
 *
 * The drivers' names are as read in docs\testing\usb-stack-detection-
 * facts.md (tables 1 and 2): Windows 2000 names its UHCI and OHCI drivers
 * uhcd and openhci, XP to 7 usbuhci and usbohci; usbehci on all of them;
 * 98 SE and ME uhcd.sys and openhci.sys; USBXHCI on 8, 8.1 and 10 as the
 * arrived installer names it (inst_take_candidate). */

#include <stdio.h>
#include <string.h>

#include "rdcu_inst_core.h"
#include "rdcu_inst_nusb.h"
#include "rdcu_inst_stk.h"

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

/* The type an item names, STK_T_NONE for any other item. */
static int item_type(const char *item)
{
    static const char *const cc[STK_TYPES] = {
        "PCI\\CC_0C0300", "PCI\\CC_0C0310", "PCI\\CC_0C0320", "PCI\\CC_0C0330"
    };
    int t;

    for (t = 0; t < STK_TYPES; t++) {
        if (eq_nocase(item, cc[t])) {
            return t;
        }
    }
    return STK_T_NONE;
}

static int list_type(const char *list, size_t bytes)
{
    size_t off = 0;

    while (list != NULL && off < bytes && list[off] != '\0') {
        size_t n = 0;
        int t;

        while (off + n < bytes && list[off + n] != '\0') {
            n++;
        }
        if (off + n >= bytes) {
            break;          /* an item with no end: not read whole */
        }
        t = item_type(list + off);
        if (t != STK_T_NONE) {
            return t;
        }
        off += n + 1;
    }
    return STK_T_NONE;
}

int inst_stk_type(const char *hw, size_t hwBytes, const char *compat,
                  size_t compatBytes)
{
    int t = list_type(compat, compatBytes);

    return t != STK_T_NONE ? t : list_type(hw, hwBytes);
}

const char *inst_stk_type_name(int type)
{
    static const char *const name[STK_TYPES] = {
        "UHCI", "OHCI", "EHCI", "xHCI"
    };

    return type >= 0 && type < STK_TYPES ? name[type] : "";
}

/* This project's own driver for a type: its service, or NULL while it has
 * none. rdcuehci is the service rdcuehci.inf adds (design record 0015,
 * sections 6.3 and 8). */
static const char *ours(int type)
{
    return type == STK_T_XHCI ? "rdcuxhci" :
           type == STK_T_EHCI ? "rdcuehci" : NULL;
}

/* Whose a bound controller's driver is. *unread: its bytes could not be
 * told (98 SE: NUSB's file in an install that does not read coherent). */
static int owner(const STK_FACTS *f, const STK_ENV *env, int *unread)
{
    const char *s = f->Service != NULL ? f->Service : "";
    int fo = NUSB_FO_ABSENT;
    int mine = 0;

    *unread = 0;
    if (ours(f->Type) != NULL && eq_nocase(s, ours(f->Type))) {
        return STK_O_OURS;
    }
    if (env->Nt) {
        switch (f->Type) {
        case STK_T_UHCI:
            return eq_nocase(s, env->Win2000 ? "uhcd" : "usbuhci") ?
                   STK_O_WINDOWS : STK_O_OTHER;
        case STK_T_OHCI:
            return eq_nocase(s, env->Win2000 ? "openhci" : "usbohci") ?
                   STK_O_WINDOWS : STK_O_OTHER;
        case STK_T_EHCI:
            return eq_nocase(s, "usbehci") ? STK_O_WINDOWS : STK_O_OTHER;
        case STK_T_XHCI:
            return env->OwnXhci && eq_nocase(s, "USBXHCI") ?
                   STK_O_WINDOWS : STK_O_OTHER;
        default:
            return STK_O_OTHER;
        }
    }
    if (f->Type == STK_T_UHCI && eq_nocase(s, "uhcd")) {
        mine = 1;
        fo = env->UhcdOwner;
    } else if (f->Type == STK_T_OHCI && eq_nocase(s, "openhci")) {
        mine = 1;
        fo = env->OpenhciOwner;
    } else if (f->Type == STK_T_EHCI && eq_nocase(s, "usbehci")) {
        if (!env->Is98se) {
            return STK_O_OTHER;     /* ME has no EHCI driver of its own */
        }
        if (env->UsbehciOwner == NUSB_FO_NUSB) {
            /* One classification with section 7: NUSB's file in an
             * install that does not read coherent is "could not be read". */
            *unread = !env->NusbCoherent;
            return STK_O_NUSB;
        }
        if (env->UsbehciOwner == NUSB_FO_ABSENT && env->NusbLeft) {
            /* Roadmap question 68: after NUSB's own uninstall the
             * controller keeps its binding to NUSB's USBEHCI.SYS, which
             * is gone: NUSB's, bound and not working. It is never read as
             * served: a controller that reads started with a file there,
             * against the classifier's reading of that file, is "could
             * not be read". */
            *unread = 1;
            return STK_O_NUSB;
        }
        *unread = env->UsbehciOwner == NUSB_FO_UNREAD;
        return STK_O_OTHER;
    }
    if (!mine) {
        return STK_O_OTHER;
    }
    if (!env->Is98se) {
        return STK_O_WINDOWS;       /* ME's own */
    }
    if (fo == NUSB_FO_SE) {
        return STK_O_WINDOWS;
    }
    if (fo == NUSB_FO_NUSB) {
        return STK_O_NUSB;          /* 3.6's replacement of 98 SE's own */
    }
    *unread = fo == NUSB_FO_UNREAD;
    return STK_O_OTHER;
}

void inst_stk_classify(const STK_FACTS *f, const STK_ENV *env, STK_CTRL *c)
{
    int bound;
    int started;
    int unread = 0;

    memset(c, 0, sizeof(*c));
    c->Type = f->Type;
    c->Problem = f->Problem;
    copy(c->Driver, sizeof(c->Driver), f->Service != NULL ? f->Service : "");
    if (!f->Present) {
        c->State = STK_S_ABSENT;
        return;
    }
    if (!f->StatusRead || f->Type < 0 || f->Type >= STK_TYPES) {
        c->State = STK_S_UNREAD;
        return;
    }
    bound = f->HasDriver && !f->KeyGone &&
            (!env->Nt || (f->Service != NULL && f->Service[0] != '\0'));
    started = (f->Status & STK_DN_STARTED) != 0;
    if (!bound) {
        /* Roadmap question 69: a controller the user disabled is left
         * alone whether or not it has a driver. */
        c->State = f->Problem == STK_PROB_DISABLED ? STK_S_DISABLED :
                                                     STK_S_UNSERVED;
        c->Driver[0] = '\0';
        return;
    }
    c->Owner = owner(f, env, &unread);
    copy(c->Provider, sizeof(c->Provider),
         f->Provider != NULL ? f->Provider : "");
    copy(c->Inf, sizeof(c->Inf), f->Inf != NULL ? f->Inf : "");
    c->Backport = c->Owner == STK_O_WINDOWS && f->Type == STK_T_XHCI &&
                  env->XhciBackport;
    if (started && f->Problem == 0) {
        if (!env->Nt && f->FileState == 0) {
            /* 98 SE read started with the file already deleted. */
            c->State = STK_S_FAILED;
            c->FileGone = 1;
        } else if (!env->Nt && f->FileState < 0) {
            c->State = STK_S_UNREAD;
        } else {
            c->State = unread ? STK_S_UNREAD : STK_S_SERVED;
        }
    } else if (f->Problem == STK_PROB_DISABLED) {
        c->State = STK_S_DISABLED;
    } else if (!started) {
        c->State = STK_S_FAILED;
    } else {
        c->State = STK_S_UNREAD;    /* started, with a problem */
    }
}

int inst_stk_disabled_left(int type, unsigned long problem,
                           const char *service)
{
    if (problem != STK_PROB_DISABLED) {
        return 0;
    }
    return !(ours(type) != NULL && service != NULL &&
             eq_nocase(service, ours(type)));
}

int inst_stk_entry_counts(int hasNode)
{
    return hasNode ? 1 : 0;
}

int inst_stk_inbox_boot_left(int tickTakesAll, const char *service,
                             int bootPath)
{
    return tickTakesAll && service != NULL &&
           eq_nocase(service, "USBXHCI") && bootPath > 0;
}

int inst_stk_back(int settled, int present, const char *recorded,
                  const char *service, unsigned long problem,
                  int problemRead)
{
    return inst_stk_back_was(settled, present, recorded, service, problem,
                             problemRead, -1);
}

int inst_stk_back_was(int settled, int present, const char *recorded,
                      const char *service, unsigned long problem,
                      int problemRead, int wasStarted)
{
    int onIt;

    if (!present || service == NULL) {
        return STK_BACK_WAIT;
    }
    /* Code 1 (not configured) and 18 (reinstall): Windows is setting it
     * up; the restart finishes it. */
    if (problemRead && (problem == 1UL || problem == 18UL)) {
        return STK_BACK_WAIT;
    }
    onIt = recorded != NULL && recorded[0] != '\0' && service[0] != '\0' &&
           eq_nocase(service, recorded);
    if (!settled || !problemRead) {
        if (onIt && problemRead && problem == 0UL) {
            return STK_BACK_OK;
        }
        return STK_BACK_WAIT;
    }
    /* Not started before the takeover: back as it was (design record
     * 0002, section 8.4: a problem the recorded driver had before the
     * change is no failed restoration). */
    if (onIt && (problem == 0UL || wasStarted == 0)) {
        return STK_BACK_OK;
    }
    return STK_BACK_WRONG;
}

int inst_stk_rec_split(const char *data, char *three, size_t cap,
                       int *started)
{
    const char *p;
    size_t n;
    int semis = 0;

    *started = -1;
    if (cap == 0) {
        return 0;
    }
    three[0] = '\0';
    if (data == NULL) {
        return 1;
    }
    for (p = data; *p != '\0'; p++) {
        if (*p == ';' && ++semis == 3) {
            break;
        }
    }
    n = (size_t)(p - data);
    if (n + 1 > cap) {
        return 0;
    }
    memcpy(three, data, n);
    three[n] = '\0';
    if (semis == 3) {
        if (strcmp(p + 1, "1") == 0) {
            *started = 1;
        } else if (strcmp(p + 1, "0") == 0) {
            *started = 0;
        }
    }
    return 1;
}

int inst_stk_rec_add(char *data, size_t cap, int started)
{
    size_t n = strlen(data);

    if (started != 0 && started != 1) {
        return 1;
    }
    if (n + 3 > cap) {
        return 0;
    }
    data[n] = ';';
    data[n + 1] = started ? '1' : '0';
    data[n + 2] = '\0';
    return 1;
}

int inst_stk_rec_whole(int ended, unsigned long skipped)
{
    return ended && skipped == 0UL;
}

int inst_stk_rec_goes(int queried, unsigned long values,
                      unsigned long subkeys)
{
    return queried && values == 0UL && subkeys == 0UL;
}

void inst_stk_back_text(const char *name, const char *recorded,
                        const char *service, unsigned long problem,
                        char *out, size_t cap)
{
    char t[400];

    if (cap == 0) {
        return;
    }
    if (service == NULL || service[0] == '\0') {
        sprintf(t, "%.120s: has no driver, not %.40s as before. ", name,
                recorded);
    } else if (recorded != NULL && eq_nocase(service, recorded)) {
        sprintf(t, "%.120s: %.40s is on it and does not work (Code %lu). ",
                name, service, problem);
    } else {
        sprintf(t, "%.120s: runs %.40s, not %.40s as before. ", name,
                service, recorded);
    }
    strcat(t, "Setup keeps its record; restart Windows and run the "
              "uninstall again.\n");
    copy(out, cap, t);
}

void inst_stk_box(const STK_CTRL *c, int n, int type, STK_BOX *b)
{
    int i;
    int kinds;
    int rest;

    memset(b, 0, sizeof(*b));
    b->Type = type;
    for (i = 0; i < n; i++) {
        if (c[i].Type != type || c[i].State == STK_S_ABSENT) {
            continue;
        }
        b->Count++;
        if (c[i].State == STK_S_UNREAD) {
            b->Unread++;
        } else if (c[i].State == STK_S_UNSERVED) {
            b->Free++;
        } else if (c[i].Owner == STK_O_OURS) {
            /* Whatever its state: Setup's run is how a broken install of
             * this project's own driver is put right. */
            b->Ours++;
        } else if (c[i].State == STK_S_DISABLED) {
            b->Disabled++;
        } else if (c[i].State == STK_S_FAILED) {
            if (b->Failed++ == 0) {
                b->Problem = c[i].Problem;
                copy(b->Driver, sizeof(b->Driver), c[i].Driver);
            }
        } else if (c[i].Owner == STK_O_WINDOWS) {
            b->Windows++;
            if (c[i].Backport) {
                if (b->Backport++ == 0 && b->Failed == 0 && b->Other == 0) {
                    copy(b->Driver, sizeof(b->Driver), c[i].Driver);
                    copy(b->Provider, sizeof(b->Provider), c[i].Provider);
                    copy(b->Inf, sizeof(b->Inf), c[i].Inf);
                } else if (b->Failed == 0 && b->Other == 0) {
                    if (!eq_nocase(b->Driver, c[i].Driver)) {
                        b->Driver[0] = '\0';
                    }
                    if (!eq_nocase(b->Provider, c[i].Provider)) {
                        b->Provider[0] = '\0';
                    }
                    if (!eq_nocase(b->Inf, c[i].Inf)) {
                        b->Inf[0] = '\0';
                    }
                }
            }
        } else if (c[i].Owner == STK_O_NUSB) {
            b->Nusb++;
        } else {
            if (b->Other++ == 0 && b->Failed == 0) {
                copy(b->Driver, sizeof(b->Driver), c[i].Driver);
                copy(b->Provider, sizeof(b->Provider), c[i].Provider);
                copy(b->Inf, sizeof(b->Inf), c[i].Inf);
            } else if (b->Failed == 0) {
                int same = eq_nocase(b->Driver, c[i].Driver);

                if (!same || !eq_nocase(b->Provider, c[i].Provider) ||
                    !eq_nocase(b->Inf, c[i].Inf)) {
                    b->Provider[0] = '\0';
                    b->Inf[0] = '\0';
                }
                if (!same) {
                    b->Driver[0] = '\0';    /* more than one other driver */
                }
            }
        }
    }
    rest = b->Windows + b->Nusb + b->Other + b->Failed + b->Disabled;
    kinds = (b->Windows > 0) + (b->Nusb > 0) + (b->Other > 0) +
            (b->Failed > 0) + (b->Disabled > 0);
    /* (maintainers: "Ticked only where no stack serves it"): ticked where
     * a controller of the type has no driver, or this project's own (an
     * update); unticked where the detection could not be read. */
    b->Ticked = b->Unread == 0 && b->Free + b->Ours > 0;
    if (b->Count == 0) {
        b->State = STK_B_NONE;
    } else if (b->Unread > 0) {
        b->State = STK_B_UNREAD;
    } else if (rest == 0) {
        b->State = b->Ours > 0 ? STK_B_OURS : STK_B_FREE;
    } else if (b->Free + b->Ours > 0) {
        b->State = STK_B_MIXED;
    } else if (kinds > 1) {
        b->State = STK_B_OTHERS;
    } else if (b->Failed > 0) {
        b->State = STK_B_FAILED;
    } else if (b->Disabled > 0) {
        b->State = STK_B_DISABLED;
    } else if (b->Windows > 0) {
        b->State = STK_B_WINDOWS;
    } else if (b->Nusb > 0) {
        b->State = STK_B_NUSB;
    } else {
        b->State = STK_B_OTHER;
    }
}

int inst_stk_keeps(const STK_BOX *b)
{
    return b->Count > 0 && b->Free + b->Ours == 0 && b->Unread == 0 &&
           b->Windows == b->Backport &&
           ((b->State == STK_B_WINDOWS && b->Backport > 0) ||
            b->State == STK_B_OTHER || b->State == STK_B_OTHERS);
}

/* A draft for the maintainers. */
const char *inst_stk_found_none_text(int keeps)
{
    return keeps ? "USB 3 controllers found; another driver runs them."
                 : "No supported device found.";
}

const char *inst_stk_found_none_plan(int keeps)
{
    return keeps ? "USB 3 controllers found; another driver runs them: "
                   "drivers stored for later."
                 : "none found: drivers stored for later.";
}

const char *inst_stk_ntold_known(const char *service)
{
    /* WINUSB 1.4 (its NT line, as it stood at 1.3) (its service as read on NT 3.51 and 4.0, docs\testing\
     * usb-stack-detection-facts.md). Another stack is added here when it
     * is read. */
    if (service != NULL && eq_nocase(service, "usbnt")) {
        return "USBNT";
    }
    return NULL;
}

void inst_stk_box_ntold(int type, int stack, const char *name, int held,
                        int ours, STK_BOX *b)
{
    memset(b, 0, sizeof(*b));
    b->Type = type;
    if (type < 0 || type >= STK_TYPES) {
        b->State = STK_B_NONE;
        return;
    }
    if (stack == STK_NTO_SILENT) {
        /* Installed, and it does not say which controllers it holds:
         * could not be read, unticked. */
        b->State = STK_B_UNREAD;
        b->Count = 1;
        b->Unread = 1;
        return;
    }
    if (stack == STK_NTO_REPORTS && held > 0) {
        b->State = STK_B_OTHER;
        b->Count = held;
        b->Other = held;
        copy(b->Driver, sizeof(b->Driver), name != NULL ? name : "");
        return;
    }
    /* No stack, or one whose report lists no controller of the type: the
     * system serves nothing of its own, so nothing serves the type. */
    b->Ticked = 1;
    if (ours) {
        b->State = STK_B_OURS;
        b->Ours = 1;
        b->Count = 1;
    } else {
        b->State = STK_B_FREE;
    }
}

/* Question 1435 (design record 0061, section 4.3): on NT 3.1 to 4.0 and
 * Windows 95 the UHCI, OHCI and EHCI boxes act as one, one image
 * (rdcuehci.sys) serving the three with one core instance. */
static const char *const oneTick[3] = { "/uhci", "/ohci", "/ehci" };
static const char *const oneUntick[3] = { "/nouhci", "/noohci", "/noehci" };

int inst_stk_boxes_one(const int first[3], const int tick[3],
                       const int untick[3], int *ticked, char *why,
                       size_t cap)
{
    int tickAny = 0;
    int untickAny = 0;
    int all = 1;
    int t;

    if (cap > 0) {
        why[0] = '\0';
    }
    for (t = 0; t < 3; t++) {
        if (tick[t]) {
            tickAny = 1;
        }
        if (untick[t]) {
            untickAny = 1;
        }
        if (!first[t]) {
            all = 0;
        }
    }
    if (tickAny && untickAny) {
        char w[200];
        const char *a = NULL;
        const char *b = NULL;

        for (t = 0; t < 3; t++) {
            if (tick[t] && a == NULL) {
                a = oneTick[t];
            }
            if (untick[t] && b == NULL) {
                b = oneUntick[t];
            }
        }
        sprintf(w, "%s and %s were both given (the UHCI, OHCI and EHCI "
                "boxes act as one).", a != NULL ? a : "", b != NULL ? b : "");
        copy(why, cap, w);
        return 0;
    }
    *ticked = tickAny ? 1 : untickAny ? 0 : (all ? 1 : 0);
    return 1;
}

void inst_stk_boxes_one_note(char *out, size_t cap)
{
    copy(out, cap, "The UHCI, OHCI and EHCI boxes act as one: a tick or an "
          "untick of one is made on all three.");
}

int inst_stk_acts(int type, int carried, const STK_BOX *uhci,
                  const STK_BOX *ohci, int beside)
{
    if (!carried) {
        return 0;
    }
    if (type == STK_T_EHCI && !beside &&
        ((uhci != NULL && uhci->Windows > 0) ||
         (ohci != NULL && ohci->Windows > 0))) {
        /* (maintainers: "Not until it is read") */
        return STK_ACTS_COMPANIONS;
    }
    if (carried == STK_CARRY_PACKAGE) {
        return STK_ACTS_PACKAGE;        /* question 1713 */
    }
    return 1;
}

const char *inst_stk_switch(int type, int tick, int untick, int acts,
                            const STK_BOX *b)
{
    static const char *const both[STK_TYPES] = {
        "/uhci and /nouhci contradict each other.",
        "/ohci and /noohci contradict each other.",
        "/ehci and /noehci contradict each other.",
        "/xhci and /noxhci contradict each other."
    };
    static const char *const none[STK_TYPES] = {
        "/uhci: this package has no UHCI driver for this Windows.",
        "/ohci: this package has no OHCI driver for this Windows.",
        "/ehci: this package has no EHCI driver for this Windows.",
        "/xhci: this package has no xHCI driver."
    };
    static const char *const reports[STK_TYPES] = {
        "/uhci: Setup only reports the UHCI controllers here.",
        "/ohci: Setup only reports the OHCI controllers here.",
        "/ehci: Windows' own driver runs this controller's companion "
        "controllers; Setup only reports the EHCI controllers here.",
        "/xhci: Setup only reports the xHCI controllers here."
    };
    /* Question 1713: the driver is in the package's folder, and this Setup
     * does not install it. */
    static const char *const package[STK_TYPES] = {
        "/uhci: Setup does not install the RDC UHCI driver; it only\n"
        "reports the UHCI controllers.",
        "/ohci: Setup does not install the RDC OHCI driver; it only\n"
        "reports the OHCI controllers.",
        "/ehci: Setup does not install the RDC EHCI driver; it only\n"
        "reports the EHCI controllers.",
        "/xhci: Setup does not install the RDC xHCI driver; it only\n"
        "reports the xHCI controllers."
    };
    static const char *const unread[STK_TYPES] = {
        "/uhci: what runs the UHCI controllers could not be read; nothing "
        "is changed.",
        "/ohci: what runs the OHCI controllers could not be read; nothing "
        "is changed.",
        "/ehci: what runs the EHCI controllers could not be read; nothing "
        "is changed.",
        "/xhci: what runs the xHCI controllers could not be read; nothing "
        "is changed."
    };

    if (type < 0 || type >= STK_TYPES) {
        return NULL;
    }
    if (tick && untick) {
        return both[type];
    }
    if (!tick) {
        return NULL;
    }
    if (acts == 0) {
        return none[type];
    }
    if (acts == STK_ACTS_PACKAGE) {
        return package[type];
    }
    if (acts < 0) {
        return reports[type];
    }
    if (b != NULL && b->State == STK_B_UNREAD) {
        return unread[type];
    }
    return NULL;
}

int inst_stk_first(const STK_BOX *b, int arrived, int tickTakesAll, int sw)
{
    if (sw == STK_SW_UNTICK) {
        return 0;
    }
    if (sw == STK_SW_TICK) {
        return 1;
    }
    if (b->State == STK_B_NONE) {
        return arrived ? 1 : 0;
    }
    if (!b->Ticked) {
        return 0;
    }
    if (tickTakesAll && b->Windows + b->Nusb + b->Other + b->Failed > 0) {
        /* A tick here would also replace a driver that serves a
         * controller (on 8, 8.1 and 10 the box is all or nothing, roadmap
         * question 76): never by default, an update of this project's own
         * controllers included. The arrived default, ticked wherever this
         * project's driver runs a controller, did; a code review found it
         * (design record 0002, section 8.7). A disabled controller is no
         * reason: the plan leaves it whatever is ticked (question 69). */
        return 0;
    }
    return 1;
}

/* ---- EHCI: where rdcuehci.sys is offered (design record 0015, sections
 * 2.2 and 2.3) ------------------------------------------------------------ */

int inst_stk_ehci_family(int nt, unsigned long major, unsigned long minor,
                         unsigned long build, int x86)
{
    if (!x86) {
        return STK_EF_OTHER;
    }
    if (!nt) {
        if (major == 4UL && minor == 10UL) {
            /* 98 SE is 4.10.2222, the first edition 4.10.1998. */
            return build >= 2222UL ? STK_EF_98SE : STK_EF_98;
        }
        return major == 4UL && minor == 90UL ? STK_EF_ME : STK_EF_OTHER;
    }
    if (major == 5UL && minor == 0UL) {
        return STK_EF_2000;
    }
    if (major == 5UL && minor == 1UL) {
        return STK_EF_XP;
    }
    return STK_EF_OTHER;
}

int inst_stk_ehci_level(int family)
{
    /* Facts F2 and F12: usbehci.sys from 2000 SP4 and XP SP1 (XP SP1 and
     * SP2 not read from a medium of their own). */
    return family == STK_EF_2000 ? 4 : family == STK_EF_XP ? 1 : -1;
}

static int ehci_nt(int family)
{
    return family == STK_EF_2000 || family == STK_EF_XP;
}

static void ehci_found(STK_EHCI *r, int state, int how, unsigned long problem,
                       const char *driver)
{
    r->State = state;
    r->How = how;
    r->Problem = problem;
    copy(r->Driver, sizeof(r->Driver), driver != NULL ? driver : "");
}

void inst_stk_ehci(const STK_CTRL *c, int n, const STK_EHCI_SYS *s,
                   STK_EHCI *r)
{
    const STK_CTRL *bound = NULL;
    int unread = 0;
    int i;

    memset(r, 0, sizeof(*r));
    for (i = 0; i < n; i++) {
        if (c[i].Type != STK_T_EHCI || c[i].State == STK_S_ABSENT) {
            continue;
        }
        r->Count++;
        if (c[i].State == STK_S_UNREAD) {
            unread = 1;
        } else if (c[i].State == STK_S_UNSERVED) {
            r->Free++;
        } else if (c[i].Owner == STK_O_OURS) {
            r->Ours++;
        } else if (c[i].State == STK_S_DISABLED && c[i].Driver[0] == '\0') {
            /* Disabled with no driver: left alone (question 69); it is no
             * driver of the system's either. */
        } else if (bound == NULL) {
            /* Item 1: served, bound and not working, or disabled with a
             * driver: the system has that driver. */
            bound = &c[i];
        }
    }
    if (s->Family == STK_EF_OTHER) {
        r->State = STK_E_NOLINE;
        return;
    }
    if (r->Count == 0) {
        r->State = STK_E_NONE;
        return;
    }
    if (s->Family == STK_EF_98SE && s->NusbLeft) {
        /* After NUSB's own uninstall the controllers stay set to its
         * deleted USBEHCI.SYS: "could not be read" (roadmap question 68),
         * whatever that binding reads. */
        r->State = STK_E_UNREAD;
        return;
    }
    /* What was found comes before what could not be read: a definite
     * answer is the line's. */
    if (bound != NULL) {
        ehci_found(r, bound->Owner == STK_O_WINDOWS ? STK_E_WINDOWS :
                      bound->Owner == STK_O_NUSB ? STK_E_NUSB : STK_E_OTHER,
                   bound->State, bound->Problem, bound->Driver);
        return;
    }
    if (s->Family == STK_EF_98SE && !s->NusbLeft &&
        (s->NusbUsb2 == NUSB_PS_WHOLE || s->NusbUsb2 == NUSB_PS_PARTIAL)) {
        ehci_found(r, STK_E_NUSB, 0, 0, "");
        return;
    }
    if (s->Family == STK_EF_98SE && !s->NusbLeft &&
        s->NusbUsb2 == NUSB_PS_FOREIGN) {
        /* A file of NUSB's USB 2.0 part with bytes no profile has: another
         * USB 2.0 stack in NUSB's place. */
        ehci_found(r, STK_E_OTHER, 0, 0, "");
        return;
    }
    if (ehci_nt(s->Family) &&
        (s->DiskFile > 0 || s->SysInf > 0 || s->CacheFile > 0)) {
        ehci_found(r, STK_E_WINDOWS, 0, 0, "usbehci");
        return;
    }
    if (s->OtherInf > 0) {
        ehci_found(r, STK_E_STAGED, 0, 0, s->OtherName);
        return;
    }
    if (unread || s->OtherInf < 0 ||
        (s->Family == STK_EF_98SE &&
         (s->NusbLeft || s->NusbUsb2 == NUSB_PS_UNREAD)) ||
        (ehci_nt(s->Family) &&
         (s->DiskFile < 0 || s->SysInf < 0 || s->CacheFile == -1 ||
          !s->LevelRead))) {
        /* NUSB left by its own uninstall reads "could not be read"
         * (roadmap question 68). A cabinet of the driver cache that could
         * not be read may hold Windows' own driver (roadmap question
         * 220). */
        r->State = STK_E_UNREAD;
        return;
    }
    if (ehci_nt(s->Family) && s->Level >= inst_stk_ehci_level(s->Family)) {
        /* The level says usbehci.sys should be there, and none of item 2's
         * files is: the offer cannot be justified. */
        r->State = STK_E_LEVEL;
        return;
    }
    if (r->Free + r->Ours == 0) {
        r->State = STK_E_DISABLED;
        return;
    }
    r->State = r->Ours > 0 ? STK_E_OURS : STK_E_FREE;
    r->Offered = 1;
}

int inst_stk_ehci_own_value(const STK_EHCI_SYS *s)
{
    return s->SysInf > 0;
}

int inst_stk_ehci_own_failed(int keyFailed, int valueFailed)
{
    return keyFailed || valueFailed;
}

int inst_stk_ehci_handback_inf_failed(int acts, int infGot)
{
    return acts && !infGot;
}

const char *inst_stk_ehci_switch(int tick, int untick, int acts,
                                 const STK_EHCI *r)
{
    static char t[160];
    char name[STK_NAME_CHARS];

    if (tick && untick) {
        return "/ehci and /noehci contradict each other.";
    }
    if (!tick) {
        return NULL;
    }
    if (r->State == STK_E_WINDOWS && r->Ours > 0) {
        /* Question 1470: question 171's handback, which /ehci declines,
         * keeping this project's driver on its controllers. */
        return NULL;
    }
    if (!r->Offered) {
        copy(name, sizeof(name), r->Driver);
        switch (r->State) {
        case STK_E_NONE:
            return "/ehci: this computer has no EHCI controller; nothing is "
                   "changed.";
        case STK_E_NOLINE:
        case STK_E_LATER:
            return "/ehci: the RDC EHCI driver is not offered on this "
                   "Windows; nothing is changed.";
        case STK_E_WINDOWS:
            return "/ehci: Windows' own EHCI driver is installed; nothing is "
                   "changed.";
        case STK_E_NUSB:
            return "/ehci: NUSB's USB 2.0 driver is installed; nothing is "
                   "changed.";
        case STK_E_OTHER:
            sprintf(t, "/ehci: another EHCI driver (%s) is installed; "
                    "nothing is changed.",
                    name[0] != '\0' ? name : "not named");
            return t;
        case STK_E_STAGED:
            sprintf(t, "/ehci: another EHCI driver's INF (%s) is on this "
                    "system; nothing is changed.", name);
            return t;
        case STK_E_DISABLED:
            return "/ehci: the EHCI controllers are disabled in Device "
                   "Manager; nothing is changed.";
        default:
            return "/ehci: whether this system has an EHCI driver could not "
                   "be read; nothing is changed.";
        }
    }
    if (acts == 0) {
        return "/ehci: this package has no EHCI driver for this Windows.";
    }
    if (acts == STK_ACTS_PACKAGE) {
        return "/ehci: Setup does not install the RDC EHCI driver; it only\n"
               "reports the EHCI controllers.";
    }
    if (acts < 0) {
        return "/ehci: Windows' own driver runs this controller's companion "
               "controllers; Setup only reports the EHCI controllers here.";
    }
    return NULL;
}

void inst_stk_ehci_label(const STK_EHCI *r, char *out, size_t cap)
{
    char t[200];
    char cut[13];
    const char *name = cut;
    const char *obj = r->Count == 1 ? "it" : "them";
    size_t n;

    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    if (r->State == STK_E_NONE || r->State == STK_E_NOLINE) {
        return;
    }
    copy(cut, sizeof(cut), r->Driver);
    if (cut[0] == '\0') {
        name = "Another driver";
    }
    sprintf(t, "USB 2.0 controller%s (EHCI): ", r->Count == 1 ? "" : "s");
    n = strlen(t);
    switch (r->State) {
    case STK_E_LATER:
        strcpy(t + n, "not offered on this Windows yet");
        break;
    case STK_E_FREE:
        strcpy(t + n, "this Windows has no EHCI driver");
        break;
    case STK_E_OURS:
        if (r->Free > 0) {
            sprintf(t + n, "RDC driver on %d of %d; the rest have none",
                    r->Ours, r->Count);
        } else {
            /* Not "updated": this Setup does not install the EHCI driver
             * while its box only reports (design record 0002, section
             * 8.12). */
            sprintf(t + n, "the RDC driver runs %s", obj);
        }
        break;
    case STK_E_WINDOWS:
        /* Question 171: shown with its handback box where this project's
         * driver serves one of them. */
        strcpy(t + n, r->Ours > 0 ?
                      "Windows' own EHCI driver is now installed" :
                      "Windows' own driver is installed");
        break;
    case STK_E_NUSB:
        strcpy(t + n, "NUSB's USB 2.0 driver is installed");
        break;
    case STK_E_OTHER:
        if (r->How == STK_S_FAILED) {
            sprintf(t + n, "%s: not working (Code %lu)", name,
                    r->Problem % 1000UL);
        } else if (r->How == STK_S_DISABLED) {
            sprintf(t + n, "%s, disabled in Device Manager", name);
        } else if (r->How == STK_S_SERVED) {
            sprintf(t + n, "%s runs %s", name, obj);
        } else {
            strcpy(t + n, "another USB 2.0 driver is installed");
        }
        break;
    case STK_E_STAGED:
        sprintf(t + n, "another driver's INF is here (%s)", name);
        break;
    case STK_E_LEVEL:
        strcpy(t + n, "Windows' own driver expected, not found");
        break;
    case STK_E_DISABLED:
        strcpy(t + n, "disabled in Device Manager");
        break;
    default:
        strcpy(t + n, "what driver Windows has could not be read");
        break;
    }
    copy(out, cap, t);
}

int inst_stk_ehci_carry(int both, int offer)
{
    if (!both) {
        return STK_CARRY_NONE;
    }
    return offer ? STK_CARRY_SETUP : STK_CARRY_PACKAGE;
}

int inst_stk_ehci_takes(const STK_CTRL *c)
{
    if (c == NULL || c->Type != STK_T_EHCI) {
        return 0;
    }
    if (c->Owner == STK_O_OURS) {
        return c->State != STK_S_ABSENT && c->State != STK_S_UNREAD;
    }
    return c->State == STK_S_UNSERVED && c->Owner == STK_O_NONE;
}

int inst_stk_ehci_in(int acts, int offered, int tick, int untick, int window)
{
    if (acts != 1 || !offered) {
        return 0;
    }
    if (window >= 0) {
        return window != 0;     /* the window starts from the switches */
    }
    (void)tick;
    return !untick;
}

int inst_stk_ehci_still(int present, int hasDriver, const char *service,
                        unsigned long problem)
{
    if (!present) {
        return 0;
    }
    if (service != NULL && inst_eq(service, "rdcuehci")) {
        return 1;
    }
    return !hasDriver && (service == NULL || service[0] == '\0') &&
           problem != 22UL;
}

int inst_stk_rec_inbox(int tickTakesAll, const char *service, int bootLeft,
                       int disabledLeft)
{
    return tickTakesAll && service != NULL &&
           inst_eq(service, "USBXHCI") && !bootLeft && !disabledLeft;
}

void inst_stk_ehci_report(const STK_EHCI *r, int acts, char *out,
                          size_t cap)
{
    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    if (!r->Offered) {
        return;
    }
    if (acts == STK_ACTS_COMPANIONS) {
        copy(out, cap, "Setup only reports it: Windows' own driver runs its "
             "companion controllers.");
    } else if (acts == STK_ACTS_PACKAGE) {
        copy(out, cap, "Setup only reports it; the RDC EHCI driver is "
             "installed with Device Manager.");
    }
}

void inst_stk_ehci_log(const STK_EHCI *r, const STK_EHCI_SYS *s, char *out,
                       size_t cap)
{
    static const char *const state[12] = {
        "no controller", "not this driver's Windows", "not yet",
        "no EHCI driver", "this project's", "Windows' own", "NUSB's",
        "another's driver", "another's INF", "could not be read",
        "level without the file", "disabled"
    };
    char t[400];

    sprintf(t, "stack: EHCI rule: %s%s%.40s%s, box %s; family %d, level "
            "%d (read %d), usbehci.sys %d, Windows' INF %d, driver cache "
            "%d, another's INF %d%s%.40s, NUSB USB 2.0 part %d%s",
            r->State >= 0 && r->State < 12 ? state[r->State] : "?",
            r->Driver[0] != '\0' ? " (" : "", r->Driver,
            r->Driver[0] != '\0' ? ")" : "",
            r->Offered ? "offered, ticked" : "not offered", s->Family,
            s->Level, s->LevelRead, s->DiskFile, s->SysInf, s->CacheFile,
            s->OtherInf, s->OtherName[0] != '\0' ? " " : "", s->OtherName,
            s->NusbUsb2, s->NusbLeft ? ", left by its uninstall" : "");
    copy(out, cap, t);
}

/* s holds p, without case. */
static int has_nocase(const char *s, const char *p)
{
    size_t n = strlen(p);

    if (n == 0) {
        return 1;
    }
    for (; *s != '\0'; s++) {
        size_t i = 0;

        while (i < n && s[i] != '\0' &&
               up((unsigned char)s[i]) == up((unsigned char)p[i])) {
            i++;
        }
        if (i == n) {
            return 1;
        }
    }
    return 0;
}

static int starts_nocase(const char *s, const char *p)
{
    while (*p != '\0') {
        if (up((unsigned char)*s) != up((unsigned char)*p)) {
            return 0;
        }
        s++;
        p++;
    }
    return 1;
}

static int ends_nocase(const char *s, const char *p)
{
    size_t a = strlen(s);
    size_t b = strlen(p);

    return a >= b && eq_nocase(s + a - b, p);
}

int inst_stk_ehci_id(const char *id)
{
    if (id == NULL || !starts_nocase(id, "PCI\\VEN_")) {
        return 0;
    }
    return has_nocase(id, "&DEV_") || ends_nocase(id, "&CC_0C0320");
}

/* ---- an INF as Windows reads it: every section of a name, %tokens% from
 * [Strings] ---------------------------------------------------------------- */

/* The lines of every section named Name, one after the other: Windows
 * reads a section name given twice as one section. */
typedef struct {
    const char *Name;
    const char *Sect;       /* the current section's first line         */
    const char *P;          /* where its next line is read              */
    int Cut;                /* a line was longer than the buffer: what
                             * follows its cut is not read, so a result
                             * built from this section is not whole     */
} SECT_CUR;

static void cur_open(SECT_CUR *c, const char *text, const char *name)
{
    c->Cut = 0;
    c->Name = name;
    c->Sect = inst_inf_section(text, name);
    c->P = c->Sect;
}

/* 1 where the last line of [from, to) held more characters than a buffer of
 * cap takes. inst_raw_line trims what it copies, so the length is counted
 * on the raw line as it counts: a comment's characters are not, a quoted
 * semicolon is no comment. Trailing blanks past the buffer's end are
 * counted too (the reader stops copying at the limit), which is the
 * conservative side. */
static int raw_cut(const char *from, const char *to, size_t cap)
{
    const char *end = to;
    const char *s;
    size_t n = 0;
    int quoted = 0;
    int comment = 0;

    if (end > from && end[-1] == '\n') {
        end--;
    }
    s = end;
    while (s > from && s[-1] != '\n') {
        s--;
    }
    for (; s < end; s++) {
        if (*s == '"') {
            quoted = !quoted;
        }
        if (*s == ';' && !quoted) {
            comment = 1;
        }
        if (!comment) {
            n++;
        }
    }
    return n + 1 > cap;
}

static int cur_line(SECT_CUR *c, char *line, size_t cap)
{
    while (c->Sect != NULL) {
        const char *q = inst_inf_line(c->P, line, cap);

        if (q != NULL) {
            if (raw_cut(c->P, q, cap)) {
                c->Cut = 1;
            }
            c->P = q;
            return 1;
        }
        /* The next section of the name, from past this one's header. */
        c->Sect = inst_inf_section(c->Sect, c->Name);
        c->P = c->Sect;
    }
    return 0;
}

static void unquote(char *s)
{
    size_t n = strlen(s);

    if (n >= 2 && s[0] == '"' && s[n - 1] == '"') {
        memmove(s, s + 1, n - 2);
        s[n - 2] = '\0';
    }
}

/* Set where a token's [Strings] line was longer than the buffer (its value
 * is then partial); inst_stk_ehci_inf clears it and reads it, the code
 * being single-threaded. */
static int stringsCut;

static int strings_in(const char *text, const char *sect, const char *token,
                      char *out, size_t cap);

/* token's value in [Strings] (every section of that name), else in the
 * first [Strings.<language>] section that holds it. Windows reads the
 * section of the system's language first; the engine's call does not
 * carry the language, so any language's section is taken as found (the
 * conservative side for "a driver is present"; a token that differs from
 * one language to the next gets the first one in file order). */
static int strings_value(const char *text, const char *token, char *out,
                         size_t cap)
{
    const char *p = text;

    if (strings_in(text, "Strings", token, out, cap)) {
        return 1;
    }
    while (*p != '\0') {
        const char *e = strchr(p, '\n');
        const char *s = p;
        char name[INST_LINE_CHARS];
        size_t n;

        if (e == NULL) {
            e = p + strlen(p);
        }
        while (s < e && (*s == ' ' || *s == '\t')) {
            s++;
        }
        if (s < e && *s == '[' && e - s > 9 &&
            starts_nocase(s + 1, "Strings.")) {
            const char *r = memchr(s, ']', (size_t)(e - s));

            if (r != NULL) {
                n = (size_t)(r - s - 1);
                if (n < sizeof(name)) {
                    memcpy(name, s + 1, n);
                    name[n] = '\0';
                    if (strings_in(text, name, token, out, cap)) {
                        return 1;
                    }
                }
            }
        }
        p = *e == '\0' ? e : e + 1;
    }
    return 0;
}

/* token's value in the sections named sect. */
static int strings_in(const char *text, const char *sect, const char *token,
                      char *out, size_t cap)
{
    char line[INST_LINE_CHARS];
    char key[INST_LINE_CHARS];
    char value[INST_LINE_CHARS];
    SECT_CUR c;

    cur_open(&c, text, sect);
    /* Only the sought line's own cut matters, not an earlier long one. */
    while (c.Cut = 0, cur_line(&c, line, sizeof(line))) {
        if (inst_inf_kv(line, key, sizeof(key), value, sizeof(value)) &&
            eq_nocase(key, token)) {
            if (c.Cut) {
                stringsCut = 1;
            }
            unquote(value);
            copy(out, cap, value);
            return 1;
        }
    }
    return 0;
}

/* in with each %token% replaced by its value in [Strings], to out; %% is a
 * '%', and a token [Strings] does not hold is left as written. */
static void expand(const char *text, const char *in, char *out, size_t cap)
{
    char token[INST_LINE_CHARS];
    char value[INST_LINE_CHARS];
    size_t o = 0;
    size_t v;
    int found;

    if (cap == 0) {
        return;
    }
    while (*in != '\0') {
        const char *end = *in == '%' ? strchr(in + 1, '%') : NULL;
        size_t n;

        if (end == NULL) {
            if (o + 1 < cap) {
                out[o++] = *in;
            }
            in++;
            continue;
        }
        n = (size_t)(end - in - 1);
        found = 0;
        if (n > 0 && n < sizeof(token)) {
            memcpy(token, in + 1, n);
            token[n] = '\0';
            found = strings_value(text, token, value, sizeof(value));
        }
        if (n == 0) {
            if (o + 1 < cap) {
                out[o++] = '%';
            }
        } else if (found) {
            for (v = 0; value[v] != '\0'; v++) {
                if (o + 1 < cap) {
                    out[o++] = value[v];
                }
            }
        } else {
            for (; in < end; in++) {
                if (o + 1 < cap) {
                    out[o++] = *in;
                }
            }
            if (o + 1 < cap) {
                out[o++] = '%';
            }
        }
        in = end + 1;
    }
    out[o] = '\0';
}

/* Field index of value, its %tokens% expanded. */
static int xfield(const char *text, const char *value, int index, char *out,
                  size_t cap)
{
    char raw[INST_LINE_CHARS];

    if (!inst_inf_field(value, index, raw, sizeof(raw))) {
        return 0;
    }
    expand(text, raw, out, cap);
    return 1;
}

/* ---- the services an install section adds ---------------------------------- */

#define EHCI_NEEDS_DEPTH    4   /* Needs= followed this deep             */
#define EHCI_INCLUDES       8   /* Include= INFs kept for one section    */

/* svc takes field where it is the first service or usbehci. */
static void take_service(const char *field, char *svc, size_t cap)
{
    if (field[0] != '\0' && (svc[0] == '\0' || eq_nocase(field, "usbehci"))) {
        copy(svc, cap, field);
    }
}

/* 9x reads driver values on the device key itself. Prefer WDM/port
 * entries to a VxD named by the same install section. */
static int inf_addreg(const char *text, const char *name, char *svc,
                      size_t cap, char *vxd, size_t vxdCap)
{
    SECT_CUR reg;
    char entry[INST_LINE_CHARS];
    char data[INST_LINE_CHARS];
    char key[INST_LINE_CHARS];
    size_t n;
    int i;

    cur_open(&reg, text, name);
    while (cur_line(&reg, entry, sizeof(entry))) {
        if (!xfield(text, entry, 0, data, sizeof(data)) ||
            !eq_nocase(data, "HKR") ||
            !xfield(text, entry, 1, data, sizeof(data)) || data[0] ||
            !xfield(text, entry, 2, key, sizeof(key))) {
            continue;
        }
        if (eq_nocase(key, "NTMPDriver") || eq_nocase(key, "PortDriver")) {
            if (xfield(text, entry, 4, data, sizeof(data))) {
                take_service(data, svc, cap);
            }
        } else if (eq_nocase(key, "DeviceVxDs") || eq_nocase(key, "DevLoader")) {
            for (i = 4; !vxd[0] && xfield(text, entry, i, data, sizeof(data)); i++) {
                n = strlen(data);
                if (n > 4 && n < vxdCap && eq_nocase(data + n - 4, ".vxd")) {
                    copy(vxd, vxdCap, data);
                }
            }
        }
    }
    return reg.Cut != 0;
}

/* The AddService lines of the sections named name in text, and those of
 * the sections their Needs= lines name, in text or in an INF their
 * Include= lines name (Windows' Include and Needs directives of a
 * DDInstall.Services section), each name's first field to svc by
 * take_service. On 9x, read AddReg targets using the same includes.
 * 0, or -1 where an included INF could not be read, load
 * is NULL, or Needs= goes deeper than EHCI_NEEDS_DEPTH: what the section
 * adds is then not wholly read. */
static int inf_services(const char *text, const char *name, int nt,
                        STK_INF_LOAD load, void *ctx, int depth, char *svc,
                         size_t cap)
{
    const char *inc[EHCI_INCLUDES];
    char line[INST_LINE_CHARS];
    char key[INST_LINE_CHARS];
    char value[INST_LINE_CHARS];
    char field[INST_LINE_CHARS];
    SECT_CUR c;
    char vxd[STK_NAME_CHARS] = "";
    int nInc = 0;
    int unread = 0;
    int i;
    int j;

    /* First the services and the INFs included, wherever in the section
     * the Include= line stands; then what Needs= names. */
    cur_open(&c, text, name);
    while (cur_line(&c, line, sizeof(line))) {
        if (!inst_inf_kv(line, key, sizeof(key), value, sizeof(value))) {
            continue;
        }
        if (nt && eq_nocase(key, "AddService")) {
            if (xfield(text, value, 0, field, sizeof(field))) {
                take_service(field, svc, cap);
            }
            continue;
        }
        if (!eq_nocase(key, "Include")) {
            continue;
        }
        for (i = 0; xfield(text, value, i, field, sizeof(field)); i++) {
            const char *t = NULL;
            int r;

            if (field[0] == '\0') {
                continue;
            }
            r = load != NULL ? load(ctx, field, &t) : -1;
            if (r > 0 && t != NULL && nInc < EHCI_INCLUDES) {
                inc[nInc++] = t;
            } else if (r != 0) {
                unread = 1;
            }
        }
    }
    if (c.Cut) {
        unread = 1;         /* a line cut short: not wholly read */
    }
    cur_open(&c, text, name);
    while (cur_line(&c, line, sizeof(line))) {
        if (!inst_inf_kv(line, key, sizeof(key), value, sizeof(value))) {
            continue;
        }
        if (!nt && eq_nocase(key, "AddReg")) {
            for (i = 0; xfield(text, value, i, field, sizeof(field)); i++) {
                if (field[0]) {
                    unread |= inf_addreg(text, field, svc, cap, vxd, sizeof(vxd));
                    for (j = 0; j < nInc; j++) {
                        unread |= inf_addreg(inc[j], field, svc, cap, vxd, sizeof(vxd));
                    }
                }
            }
            continue;
        }
        if (!eq_nocase(key, "Needs")) {
            continue;
        }
        for (i = 0; xfield(text, value, i, field, sizeof(field)); i++) {
            if (field[0] == '\0') {
                continue;
            }
            if (depth + 1 >= EHCI_NEEDS_DEPTH) {
                unread = 1;
                continue;
            }
            if (inst_inf_section(text, field) != NULL &&
                inf_services(text, field, nt, load, ctx, depth + 1, svc,
                              cap) < 0) {
                unread = 1;
            }
            for (j = 0; j < nInc; j++) {
                if (inst_inf_section(inc[j], field) != NULL &&
                    inf_services(inc[j], field, nt, load, ctx, depth + 1, svc,
                                  cap) < 0) {
                    unread = 1;
                }
            }
        }
    }
    take_service(vxd, svc, cap);
    return unread ? -1 : 0;
}

/* The service the install section inst adds on NT, copied to svc ("" for
 * none): the section the system takes (inst.NTx86, inst.NT, inst), its
 * .Services section by inf_services. 0, or -1 as inf_services. */
static int inf_service(const char *text, const char *inst, int arch,
                       STK_INF_LOAD load, void *ctx, char *svc,
                            size_t cap)
{
    const char *deco[3];
    char name[INST_LINE_CHARS];
    int d;

    deco[0] = arch == INST_ARCH_AMD64 ? ".NTamd64" : ".NTx86";
    deco[1] = ".NT";
    deco[2] = "";
    copy(svc, cap, "");
    for (d = 0; d < 3; d++) {
        if (strlen(inst) + strlen(deco[d]) + 10 > sizeof(name)) {
            return 0;
        }
        strcpy(name, inst);
        strcat(name, deco[d]);
        if (inst_inf_section(text, name) != NULL) {
            strcat(name, ".Services");
            return inf_services(text, name, 1, load, ctx, 0, svc, cap);
        }
    }
    return 0;
}

/* A compatible-driver entry's install section, as SetupDiGetDriverInfoDetailA
 * names it (question 171's handback): its service by inf_service. */
int inst_stk_ehci_service(const char *text, const char *inst,
                          STK_INF_LOAD load, void *ctx, char *svc, size_t cap)
{
    return inf_service(text, inst, INST_ARCH_X86, load, ctx, svc, cap);
}

/* Question 171's handback (record 0015, section 6.4): the compatible-driver
 * list Windows built for one controller from the system INF, each entry's
 * service in the list's order. The handback gives the controller to Windows'
 * own EHCI driver, so the entry taken is the one whose service is usbehci -
 * the generic PCI\CC_0C0320 model's - and not a higher-ranked
 * controller-specific model on another service, which would bind the
 * controller to that service while the run says the handback succeeded. Its
 * index, or -1 when none is usbehci: that controller is then not installed,
 * and the run is failed. */
int inst_stk_ehci_choose(const char *const *svc, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        if (svc[i] != NULL && eq_nocase(svc[i], "usbehci")) {
            return i;
        }
    }
    return -1;
}

/* ehci: PCI\CC_0C0320 is one of the ids as well. */
static int inf_ids(const char *text, const struct _INST_ENV *env, int ehci,
                   const char *const *ids, int n, STK_INF_LOAD load,
                   void *ctx, char *svc, size_t cap, int *ours)
{
    char line[INST_LINE_CHARS];
    char key[INST_LINE_CHARS];
    char value[INST_LINE_CHARS];
    char mfg[INST_LINE_CHARS];
    char section[INST_LINE_CHARS];
    char mline[INST_LINE_CHARS];
    char inst[INST_LINE_CHARS];
    char field[INST_LINE_CHARS];
    char got[INST_LINE_CHARS];
    SECT_CUR mc;
    SECT_CUR c;
    int unread = 0;
    int result = STK_INF_NONE;
    int i;
    int k;

    copy(svc, cap, "");
    *ours = 0;
    /* No prefilter on the raw text: an id or a service may be built from
     * %tokens% and appear whole only once expanded, which the loops below
     * do line by line (an INF that names neither costs its [Manufacturer]
     * and models lines). */
    stringsCut = 0;
    for (i = 0; inst_inf_source_file(text, i, field, sizeof(field)); i++) {
        if (eq_nocase(field, "rdcuehci.sys")) {
            *ours = 1;
        }
    }
    cur_open(&mc, text, "Manufacturer");
    while (cur_line(&mc, line, sizeof(line))) {
        size_t used;

        if (!inst_inf_kv(line, key, sizeof(key), value, sizeof(value))) {
            continue;
        }
        /* "Models[,decoration...]", each field's tokens expanded. */
        mfg[0] = '\0';
        used = 0;
        for (i = 0; xfield(text, value, i, field, sizeof(field)); i++) {
            size_t f = strlen(field);

            if (used + f + 2 > sizeof(mfg)) {
                break;
            }
            if (i > 0) {
                mfg[used++] = ',';
            }
            memcpy(mfg + used, field, f + 1);
            used += f;
        }
        inst_models_section(mfg, env, section, sizeof(section));
        cur_open(&c, text, section);
        while (cur_line(&c, mline, sizeof(mline))) {
            int names = 0;

            if (!inst_inf_kv(mline, key, sizeof(key), value, sizeof(value)) ||
                !xfield(text, value, 0, inst, sizeof(inst))) {
                continue;
            }
            for (i = 1; !names && xfield(text, value, i, field,
                                         sizeof(field)); i++) {
                names = ehci && eq_nocase(field, "PCI\\CC_0C0320");
                for (k = 0; !names && k < n; k++) {
                    names = eq_nocase(field, ids[k]);
                }
            }
            if (!names) {
                continue;
            }
            if (ehci && !env->Nt) {
                result = STK_INF_DRIVER;
                continue;
            }
            got[0] = '\0';
            if ((env->Nt ? inf_service(text, inst, env->Arch, load, ctx, got,
                                       sizeof(got)) :
                           inf_services(text, inst, 0, load, ctx, 0, got,
                                        sizeof(got))) < 0) {
                unread = 1;
            }
            if (got[0] == '\0') {
                if (result == STK_INF_NONE) {
                    result = STK_INF_NAMES;
                }
                continue;
            }
            take_service(got, svc, cap);
            result = STK_INF_DRIVER;
        }
        if (c.Cut) {
            unread = 1;     /* a models line cut short: an id may be past it */
        }
    }
    if (mc.Cut || stringsCut) {
        unread = 1;         /* not wholly read: no guess from the part */
    }
    /* A service found is the answer; one that could not be wholly read
     * is not taken for a name-only INF. */
    return result != STK_INF_DRIVER && unread ? STK_INF_UNREAD : result;
}

int inst_stk_ehci_inf(const char *text, const struct _INST_ENV *env,
                      const char *const *ids, int n, STK_INF_LOAD load,
                      void *ctx, char *svc, size_t cap, int *ours)
{
    return inf_ids(text, env, 1, ids, n, load, ctx, svc, cap, ours);
}

int inst_stk_ehci_inf_generic(const char *text, const struct _INST_ENV *env,
                              STK_INF_LOAD load, void *ctx)
{
    char svc[STK_NAME_CHARS];
    int ours;

    return inst_stk_ehci_inf(text, env, NULL, 0, load, ctx, svc,
                             sizeof(svc), &ours) == STK_INF_DRIVER &&
           inst_eq(svc, "usbehci");
}

int inst_stk_inf_ids(const char *text, const struct _INST_ENV *env,
                     const char *const *ids, int n, STK_INF_LOAD load,
                     void *ctx, char *svc, size_t cap, int *ours)
{
    return inf_ids(text, env, 0, ids, n, load, ctx, svc, cap, ours);
}

void inst_stk_inf_expand(const char *text, const char *in, char *out,
                         size_t cap)
{
    expand(text, in, out, cap);
}

void inst_stk_inf_join(char *text)
{
    char *line = text;

    while (*line != '\0') {
        char *end = line;
        char *cut = NULL;
        char *last = NULL;
        int quoted = 0;

        while (*end != '\0' && *end != '\n') {
            if (cut == NULL) {
                if (*end == '"') {
                    quoted = !quoted;
                } else if (*end == ';' && !quoted) {
                    cut = end;
                }
            }
            if (cut == NULL && *end != ' ' && *end != '\t' && *end != '\r') {
                last = end;
            }
            end++;
        }
        if (last != NULL && *last == '\\' && *end == '\n') {
            char *q;

            for (q = last; q <= end; q++) {
                *q = ' ';
            }
        }
        line = *end == '\n' ? end + 1 : end;
    }
}

/* ---- the driver cache (roadmap question 220) ------------------------------- */

int inst_stk_cache_dir(const char *value, const char *windir, char *out,
                       size_t cap)
{
    size_t o = 0;

    if (cap == 0) {
        return 0;
    }
    while (*value != '\0') {
        const char *add;
        size_t n;
        char token[16];

        if (*value == '%') {
            const char *end = strchr(value + 1, '%');

            n = end != NULL ? (size_t)(end - value - 1) : 0;
            if (end == NULL || n == 0 || n >= sizeof(token)) {
                return 0;
            }
            memcpy(token, value + 1, n);
            token[n] = '\0';
            if (!eq_nocase(token, "SystemRoot") && !eq_nocase(token, "windir")) {
                return 0;
            }
            add = windir;
            n = strlen(windir);
            value = end + 1;
        } else {
            add = value;
            n = 1;
            value++;
        }
        if (o + n >= cap) {
            return 0;
        }
        memcpy(out + o, add, n);
        o += n;
    }
    while (o > 0 && out[o - 1] == '\\') {
        o--;
    }
    if (o == 0 || o + 6 >= cap) {
        return 0;
    }
    memcpy(out + o, "\\i386", 6);
    return 1;
}

int inst_stk_cache_cab(const char *name)
{
    const char *p;

    if (eq_nocase(name, "DRIVER.CAB")) {
        return 1;
    }
    if (up((unsigned char)name[0]) != 'S' || up((unsigned char)name[1]) != 'P') {
        return 0;
    }
    for (p = name + 2; *p >= '0' && *p <= '9'; p++) {
    }
    return p > name + 2 && eq_nocase(p, ".CAB");
}

static unsigned long le32(const unsigned char *b)
{
    return (unsigned long)b[0] | ((unsigned long)b[1] << 8) |
           ((unsigned long)b[2] << 16) | ((unsigned long)b[3] << 24);
}

int inst_stk_cab_head(const unsigned char *b, size_t n, unsigned long *coff,
                      unsigned int *count)
{
    /* CFHEADER: signature "MSCF" at 0, coffFiles at 16, versionMajor at
     * 25 (1), cFiles at 28; 36 bytes before the optional fields. */
    if (n < 36 || b[0] != 'M' || b[1] != 'S' || b[2] != 'C' || b[3] != 'F' ||
        b[25] != 1) {
        return 0;
    }
    *coff = le32(b + 16);
    *count = (unsigned int)b[28] | ((unsigned int)b[29] << 8);
    return *coff >= 36UL;
}

int inst_stk_cab_has(const unsigned char *b, size_t n, unsigned int count,
                     const char *name)
{
    size_t off = 0;
    unsigned int i;

    /* CFFILE: cbFile, uoffFolderStart (4 bytes each), iFolder, date, time,
     * attribs (2 each), then szName with its NUL. */
    for (i = 0; i < count; i++) {
        size_t s;
        size_t e;
        size_t part;

        if (off > n || n - off < 17) {
            return -1;
        }
        s = off + 16;
        part = s;
        for (e = s; e < n && b[e] != 0; e++) {
            if (b[e] == '\\' || b[e] == '/') {
                part = e + 1;
            }
        }
        if (e >= n) {
            return -1;
        }
        if (eq_nocase((const char *)b + part, name)) {
            return 1;
        }
        off = e + 1;
    }
    return 0;
}

int inst_stk_cache_answer(const int *each, int n)
{
    int unread = 0;
    int i;

    for (i = 0; i < n; i++) {
        if (each[i] > 0) {
            return 1;
        }
        if (each[i] < 0) {
            unread = 1;
        }
    }
    return unread ? -1 : 0;
}

size_t inst_stk_inf_narrow(char *buf, size_t n, size_t cap)
{
    size_t i;
    size_t o = 0;

    if (n < 2 || (unsigned char)buf[0] != 0xFF ||
        (unsigned char)buf[1] != 0xFE) {
        if (n < cap) {
            buf[n] = '\0';
            inst_stk_inf_join(buf);
        }
        return n;
    }
    for (i = 2; i + 1 < n; i += 2) {
        unsigned int lo = (unsigned char)buf[i];
        unsigned int hi = (unsigned char)buf[i + 1];

        buf[o++] = (char)(hi == 0 && lo < 0x80 ? lo : '?');
    }
    buf[o] = '\0';
    inst_stk_inf_join(buf);
    return o;
}

/* Both labels keep the service as read into the stack record. */
static void stk_label_detail(char *out, size_t head, const STK_BOX *b,
                             const char *obj, int console)
{
    const char *inf = b->Inf;
    int provider = (int)strlen(b->Provider);
    int room = 66 - (int)(head + strlen(b->Driver) + strlen(" runs ") +
                          strlen(obj));

    if (!console) {
        if (provider + (provider > 0) + (int)strlen(inf) + 3 > room) {
            inf = "";
        }
        if (provider > 0 && provider + 1 > room) {
            provider = room > 0 ? room - 1 : 0;
            while (provider > 0 && b->Provider[provider] != ' ' &&
                   b->Provider[provider] != '\t') {
                provider--;
            }
            while (provider > 0 && (b->Provider[provider - 1] == ' ' ||
                                    b->Provider[provider - 1] == '\t')) {
                provider--;
            }
        }
    }
    sprintf(out, "%.*s%s%s%s%s%s runs %s", provider, b->Provider,
            provider > 0 ? " " : "", b->Driver, inf[0] ? " (" : "", inf,
            inf[0] ? ")" : "", obj);
}

static void stk_label(const STK_BOX *b, int console, char *out, size_t cap)
{
    static const char *const head[STK_TYPES] = {
        "USB 1.1 controller%s (UHCI)", "USB 1.1 controller%s (OHCI)",
        "USB 2.0 controller%s (EHCI)", "USB 3 controller%s (xHCI)"
    };
    char t[200];
    char cut[13];
    const char *name = cut;
    const char *obj = b->Count == 1 ? "it" : "them";
    size_t n;

    if (cap == 0) {
        return;
    }
    out[0] = '\0';
    if (b->State == STK_B_NONE || b->Type < 0 || b->Type >= STK_TYPES) {
        return;
    }
    copy(cut, sizeof(cut), b->Driver);
    if (cut[0] == '\0') {
        name = "Another driver";
    }
    sprintf(t, head[b->Type], b->Count == 1 ? "" : "s");
    if (b->State == STK_B_FREE && !console) {
        copy(out, cap, t);
        return;
    }
    strcat(t, ": ");
    n = strlen(t);
    switch (b->State) {
    case STK_B_FREE:
        strcpy(t + n, "no driver");
        break;
    case STK_B_OURS:
        if (b->Free > 0) {
            sprintf(t + n, "RDC driver on %d of %d; the rest have none",
                    b->Ours, b->Count);
        } else {
            sprintf(t + n, "the RDC driver runs %s (it is updated)", obj);
        }
        break;
    case STK_B_WINDOWS:
        if (b->Backport != b->Windows || b->Backport == 0) {
            sprintf(t + n, "Windows' own driver runs %s", obj);
        } else if (b->Driver[0] != '\0') {
            stk_label_detail(t + n, n, b, obj, console);
        } else {
            sprintf(t + n, "%s runs %s", name, obj);
        }
        break;
    case STK_B_NUSB:
        sprintf(t + n, "NUSB's driver runs %s", obj);
        break;
    case STK_B_OTHER:
        if (b->Driver[0] != '\0' &&
            (b->Provider[0] != '\0' || b->Inf[0] != '\0')) {
            stk_label_detail(t + n, n, b, obj, console);
        } else {
            sprintf(t + n, "%s runs %s", name, obj);
        }
        break;
    case STK_B_FAILED:
        if (b->Problem == 0) {
            sprintf(t + n, "%s: its file is missing", name);
        } else {
            sprintf(t + n, "%s: not working (Code %lu)", name,
                    b->Problem % 1000UL);
        }
        break;
    case STK_B_DISABLED:
        strcpy(t + n, "disabled in Device Manager");
        break;
    case STK_B_UNREAD:
        sprintf(t + n, "what runs %s could not be read", obj);
        break;
    case STK_B_MIXED:
        sprintf(t + n, "%d of %d have no other driver", b->Free + b->Ours,
                b->Count);
        break;
    default:
        sprintf(t + n, "other drivers run %s", obj);
        break;
    }
    copy(out, cap, t);
}

void inst_stk_label(const STK_BOX *b, char *out, size_t cap)
{
    stk_label(b, 0, out, cap);
}

void inst_stk_console_label(const STK_BOX *b, char *out, size_t cap)
{
    char label[200];
    char block[200];
    size_t n;

    stk_label(b, 1, label, sizeof(label));
    n = inst_wrap_lines("", label, INST_WARN_COLUMNS, block, sizeof(block));
    if (n > 0) {
        block[n - 1] = '\0';
    }
    copy(out, cap, block);
}

void inst_stk_ctrl_line(const char *id, const STK_CTRL *c, char *out,
                        size_t cap)
{
    static const char *const whose[5] = {
        "", " (this project's)", " (Windows' own)", " (NUSB's)",
        " (another's)"
    };
    char t[400];
    char what[120];
    const char *w = c->Owner >= 0 && c->Owner <= 4 ? whose[c->Owner] : "";

    switch (c->State) {
    case STK_S_ABSENT:
        strcpy(what, "not present");
        break;
    case STK_S_SERVED:
        sprintf(what, "served by %s%s, started", c->Driver, w);
        break;
    case STK_S_FAILED:
        if (c->FileGone) {
            sprintf(what, "bound to %s%s, its file is not there", c->Driver,
                    w);
        } else {
            sprintf(what, "bound to %s%s, not working (problem %lu)",
                    c->Driver, w, c->Problem);
        }
        break;
    case STK_S_DISABLED:
        if (c->Driver[0] == '\0') {
            strcpy(what, "no driver, disabled (problem 22)");
        } else {
            sprintf(what, "bound to %s%s, disabled (problem 22)", c->Driver,
                    w);
        }
        break;
    case STK_S_UNSERVED:
        sprintf(what, "no driver (problem %lu)", c->Problem);
        break;
    default:
        strcpy(what, "could not be read");
        break;
    }
    sprintf(t, "stack: %.200s %s: %s", id != NULL ? id : "",
            inst_stk_type_name(c->Type), what);
    copy(out, cap, t);
}

void inst_stk_box_line(const STK_BOX *b, int acts, char *out, size_t cap)
{
    char t[300];

    sprintf(t, "stack: %s: %d present; no driver %d, this project's %d, "
            "Windows' own %d, NUSB's %d, another's %d, not working %d, "
            "disabled %d, not read %d; box %s%s",
            inst_stk_type_name(b->Type), b->Count, b->Free, b->Ours,
            b->Windows, b->Nusb, b->Other, b->Failed, b->Disabled, b->Unread,
            b->Count == 0 ? "not shown" : b->Ticked ? "ticked" : "unticked",
            acts > 0 ? "" : acts == STK_ACTS_PACKAGE ?
            " (reports only: the package's driver, not installed by Setup)" :
            acts < 0 ? " (reports only)" :
            " (no driver of this project's for the type on this Windows: "
            "logged only)");
    copy(out, cap, t);
}

/* ---- the give-back at an update (design record 0061, section 6.1) ------- */

int inst_stk_gb_asked(int first, int final, int sw)
{
    if (sw == STK_SW_UNTICK) {
        return 1;
    }
    if (sw == STK_SW_TICK) {
        return 0;
    }
    /* Question 1467: the user's own untick in the window. A first state
     * the rule left unticked (a controller not read, another driver beside
     * this project's on 8 to 10) gives nothing back by itself. */
    return first && !final;
}

int inst_stk_gb(const STK_CTRL *c, int recorded, int handback)
{
    if (c->State == STK_S_ABSENT) {
        return STK_GB_NONE;
    }
    if (c->State == STK_S_UNREAD) {
        return STK_GB_STOP;
    }
    if (c->Owner != STK_O_OURS) {
        return STK_GB_NONE;
    }
    if (handback && c->Type == STK_T_EHCI) {
        return STK_GB_WINDOWS;
    }
    if (recorded > 0) {
        return STK_GB_RECORD;
    }
    return recorded == 0 ? STK_GB_REMOVE : STK_GB_STOP;
}

void inst_stk_gb_type(const STK_CTRL *c, const int *rec, int n, int type,
                      int asked, int handback, int *act, STK_GB *s)
{
    int i;

    memset(s, 0, sizeof(*s));
    if (type != STK_T_EHCI) {
        handback = 0;
    }
    for (i = 0; i < n; i++) {
        act[i] = STK_GB_NONE;
        if (c[i].Type != type || (!asked && !handback)) {
            continue;
        }
        act[i] = inst_stk_gb(&c[i], rec[i], handback);
        switch (act[i]) {
        case STK_GB_RECORD:
            s->Record++;
            break;
        case STK_GB_REMOVE:
            s->Remove++;
            break;
        case STK_GB_WINDOWS:
            s->Windows++;
            break;
        case STK_GB_STOP:
            s->Stop++;
            break;
        default:
            break;
        }
    }
    if (s->Stop > 0) {
        /* Question 1469: nothing of the type is given back. */
        for (i = 0; i < n; i++) {
            if (act[i] != STK_GB_STOP) {
                act[i] = STK_GB_NONE;
            }
        }
        s->Record = 0;
        s->Remove = 0;
        s->Windows = 0;
        return;
    }
    s->PartGoes = s->Record + s->Remove + s->Windows > 0;
}

int inst_stk_gb_handback(const STK_EHCI *r, int keep)
{
    return r->State == STK_E_WINDOWS && r->Ours > 0 && !keep;
}

int inst_stk_ehci_handback_acts(const STK_EHCI *r, int keep, int offer,
                                int cmOnly)
{
    return !cmOnly && offer && inst_stk_gb_handback(r, keep);
}

const char *inst_stk_gb_row(int act)
{
    switch (act) {
    case STK_GB_RECORD:
        return "Give back (to the driver it had)";
    case STK_GB_REMOVE:
        return "Give back (it had no driver)";
    case STK_GB_WINDOWS:
        return "Give to Windows' own EHCI driver";
    case STK_GB_STOP:
        return "Cannot be given back (could not be read)";
    default:
        return NULL;
    }
}

void inst_stk_gb_stop_text(int type, char *out, size_t cap)
{
    char t[300];

    sprintf(t, "The %s controllers cannot be given back: what runs one of "
            "them, or the record of the driver one had, could not be read. "
            "Nothing has been changed.\n", inst_stk_type_name(type));
    copy(out, cap, t);
}
