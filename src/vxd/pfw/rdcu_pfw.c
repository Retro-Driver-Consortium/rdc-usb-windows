/*
 * rdcu_pfw.c - RDCUPFW.VXD, the Windows 95, 98 SE and ME static VxD that closes
 * every PCI-to-PCI bridge's prefetchable window lying wholly above 4 GB
 * before the configuration manager and the PCI enumerator read the
 * bridges, and logs any xHCI controller whose register BAR lies above
 * 4 GB (design record 0017, section 3.5).
 *
 * Sys_Critical_Init, interrupts disabled: RdcUsbPfwDecodeOnly read; where
 * it is 1 the decode pass alone (PfwDecode, design record 0290), else the
 * step (rdcu_pfw_scan.c's PfwRun), the decode pass, and the interrupt-line
 * pass (PfwLines, section 12.10), its switch RdcUsbPfwNhiLine read first.
 * VMM's _RegOpenKey, _RegQueryValueEx, _RegCloseKey and Get_VMM_Version
 * are the only VMM services this message calls.
 * Device_Init: the result written once to the registry (section 6),
 * the pass's part of it, RdcUsbPfwLines and RdcUsbPfwLineSwitch, included.
 * Every other message: nothing. The VxD returns success to VMM in every
 * case (section 5.1). No file-scope static anywhere (the 98 DDK's LINK
 * 5.12 mislinks Watcom's static-symbol records, record 30 section 6.1);
 * the data lives in rdcu_pfw_data.c.
 *
 * From xHCI98 3.6.0.0 (src/pfw/pfw.c); "record 32" and "record 30"
 * below are that project's design records, and a section with no record
 * named is record 32's.
 */

#include "rdcu_pfw.h"
#include "rdcu_pfw_mbox.h"
#if defined(PFW_DEBUGCON) && !defined(RDCU95_HOST_TEST)
#include <conio.h>
#endif

/* The host suite supplies these services without executing VMM dynalinks. */
/* Get_VMM_Version is VMM service 0 (Windows 95 DDK VMM.H line 1235,
 * Windows 98 DDK VMM.H line 1326). AX gives major in AH and minor in AL.
 * The dynalink may clobber ECX, EDX and flags. */
PFW_U32 PfwGetVmmVersion(void);
#ifndef RDCU95_HOST_TEST
#pragma aux PfwGetVmmVersion = 0xcd 0x20 0x00 0x00 0x01 0x00 \
        parm [] value [eax] modify [eax ecx edx];
#endif

/* VMM's registry services, C-callable (rdcu_pfw_vmm.h): the int 20h call with
 * the service's dword, which VMM patches into a direct call on first use.
 * C cannot emit a dynalink, so these are byte sequences; the parameters
 * are ordinary C ones, removed by the caller. */
PFW_U32 PfwRegCreateKey(PFW_U32 hkey, const char *sub, PFW_U32 *result);
#ifndef RDCU95_HOST_TEST
#pragma aux PfwRegCreateKey = 0xcd 0x20 0x4a 0x01 0x01 0x00 \
        parm caller [] value [eax] modify [eax ecx edx];
#endif

PFW_U32 PfwRegSetValueEx(PFW_U32 hkey, const char *name, PFW_U32 reserved,
                         PFW_U32 type, const void *data, PFW_U32 bytes);
#ifndef RDCU95_HOST_TEST
#pragma aux PfwRegSetValueEx = 0xcd 0x20 0x52 0x01 0x01 0x00 \
        parm caller [] value [eax] modify [eax ecx edx];
#endif

PFW_U32 PfwRegCloseKey(PFW_U32 hkey);
#ifndef RDCU95_HOST_TEST
#pragma aux PfwRegCloseKey = 0xcd 0x20 0x49 0x01 0x01 0x00 \
        parm caller [] value [eax] modify [eax ecx edx];
#endif

PFW_U32 PfwRegOpenKey(PFW_U32 hkey, const char *sub, PFW_U32 *result);
#ifndef RDCU95_HOST_TEST
#pragma aux PfwRegOpenKey = 0xcd 0x20 0x48 0x01 0x01 0x00 \
        parm caller [] value [eax] modify [eax ecx edx];
#endif

PFW_U32 PfwRegQueryValueEx(PFW_U32 hkey, const char *name, PFW_U32 *reserved,
                           PFW_U32 *type, void *data, PFW_U32 *bytes);
#ifndef RDCU95_HOST_TEST
#pragma aux PfwRegQueryValueEx = 0xcd 0x20 0x51 0x01 0x01 0x00 \
        parm caller [] value [eax] modify [eax ecx edx];
#endif

#if defined(PFW_DEBUGCON) && !defined(RDCU95_HOST_TEST)
/* The qemu build's lines to QEMU's debug console (section 6). */
void PfwPut(const char *s)
{
    while (*s) {
        outp(0xE9, *s++);
    }
}

void PfwHex(PFW_U32 v)
{
    const char *d = "0123456789abcdef";
    int i;

    for (i = 28; i >= 0; i -= 4) {
        outp(0xE9, d[(v >> i) & 0xF]);
    }
}

void PfwLine(const char *what, PFW_U32 a, PFW_U32 b, PFW_U32 c)
{
    PfwPut("rdcupfw ");
    PfwPut(what);
    PfwPut(" ");
    PfwHex(a);
    PfwPut(" ");
    PfwHex(b);
    PfwPut(" ");
    PfwHex(c);
    PfwPut("\r\n");
}

void PfwTrace(void)
{
    PFW_U32 i;
    PFW_BRIDGE_REC *b;
    PFW_BAR_REC *m;
    PFW_XHCI_REC *x;

    PfwLine("scan result/functions/subjects", PfwRes.Result,
            PfwRes.Functions, PfwRes.NSubj);
    for (i = 0; i < PfwRes.NBridges; i++) {
        b = &PfwRes.Bridges[i];
        PfwLine("bridge bus/devfn/action", b->Bus, b->DevFn, b->Action);
        PfwLine(" before 24/28/2c", b->Before[0], b->Before[1], b->Before[2]);
        PfwLine(" after 24/28/2c", b->After[0], b->After[1], b->After[2]);
    }
    for (i = 0; i < PfwRes.NBars; i++) {
        m = &PfwRes.Bars[i];
        PfwLine("bar bus/devfn/offset", m->Bus, m->DevFn, m->Offset);
        PfwLine(" bar upper", m->Upper, 0, 0);
    }
    for (i = 0; i < PfwRes.NXhci; i++) {
        x = &PfwRes.Xhci[i];
        PfwLine("xhci bus/devfn/offset", x->Bus, x->DevFn, x->Offset);
        PfwLine(" xhci id/hi/lo", x->Id, x->Hi, x->Lo);
    }
    PfwLine("closed/refused/parked", PfwRes.Closed, PfwRes.Refused,
            PfwRes.Parked);
    PfwLine("switch open/query/type", PfwRes.Switch.OpenRc,
            PfwRes.Switch.QueryRc, PfwRes.Switch.Type);
    PfwLine("switch length/raw/setting", PfwRes.Switch.Length,
            PfwRes.Switch.Raw, PfwRes.Switch.Setting);
    for (i = 0; i < PfwRes.NDec; i++) {
        PfwLine("decode bus/devfn/outcome", PfwRes.Dec[i].Bus,
                PfwRes.Dec[i].DevFn, PfwRes.Dec[i].Outcome);
        PfwLine(" decode bar", PfwRes.Dec[i].Bar, 0, 0);
    }
    for (i = 0; i < PfwRes.NLines; i++) {
        PfwLine("line bus/devfn/role", PfwRes.Lines[i].Bus,
                PfwRes.Lines[i].DevFn, PfwRes.Lines[i].Role);
        PfwLine(" line outcome/before/after", PfwRes.Lines[i].Outcome,
                PfwRes.Lines[i].Before, PfwRes.Lines[i].After);
    }
    PfwLine("across/barsinside/xhcihigh", PfwRes.Across, PfwRes.BarsInside,
            PfwRes.XhciHigh);
}
#define PFW_TRACE()             PfwTrace()
#define PFW_LINE(w, a, b, c)    PfwLine((w), (PFW_U32)(a), (PFW_U32)(b), (PFW_U32)(c))
#else
#define PFW_TRACE()             ((void)0)
#define PFW_LINE(w, a, b, c)    ((void)0)
#endif

void PfwDword(PFW_U32 key, const char *name, PFW_U32 v)
{
    PFW_U32 rc;

    rc = PfwRegSetValueEx(key, name, 0, PFW_REG_DWORD, &v, 4);
    if (rc != 0 && PfwLogRc == 0) {
        PfwLogRc = rc;
    }
}

void PfwBinary(PFW_U32 key, const char *name, const void *data, PFW_U32 bytes)
{
    PFW_U32 rc;

    rc = PfwRegSetValueEx(key, name, 0, PFW_REG_BINARY, data, bytes);
    if (rc != 0 && PfwLogRc == 0) {
        PfwLogRc = rc;
    }
}

/* Device_Init: the result as section 6's values, under the key the
 * installer registers the VxD in. */
void PfwLog(void)
{
    PFW_U32 key;
    PFW_U32 rc;
    PFW_U32 n;

    key = 0;
    rc = PfwRegCreateKey(PFW_HKEY_LOCAL_MACHINE,
                         "System\\CurrentControlSet\\Services\\VxD\\RDCUPFW",
                         &key);
    if (rc != 0) {
        PfwLogRc = rc;
        PFW_LINE("log create rc", rc, 0, 0);
        return;
    }
    PfwDword(key, "RdcUsbPfwResult", PfwRes.Result);
    PfwDword(key, "RdcUsbPfwClosed", PfwRes.Closed);
    PfwDword(key, "RdcUsbPfwRefused", PfwRes.Refused);
    PfwDword(key, "RdcUsbPfwParked", PfwRes.Parked);
    PfwDword(key, "RdcUsbPfwAcross", PfwRes.Across);
    PfwDword(key, "RdcUsbPfwBarsInside", PfwRes.BarsInside);
    PfwDword(key, "RdcUsbPfwFunctions", PfwRes.Functions);
    PfwDword(key, "RdcUsbPfwXhciHigh", PfwRes.XhciHigh);
    PfwBinary(key, "RdcUsbPfwBridges", PfwRes.Bridges,
              PfwRes.NBridges * sizeof(PFW_BRIDGE_REC));
    PfwBinary(key, "RdcUsbPfwBars", PfwRes.Bars,
              PfwRes.NBars * sizeof(PFW_BAR_REC));
    PfwBinary(key, "RdcUsbPfwXhci", PfwRes.Xhci,
              PfwRes.NXhci * sizeof(PFW_XHCI_REC));
    PfwBinary(key, "RdcUsbPfwLines", PfwRes.Lines,
              PfwRes.NLines * sizeof(PFW_LINE_REC));
    PfwBinary(key, "RdcUsbPfwLineSwitch", &PfwRes.Switch, sizeof(PFW_SWITCH));
    PfwBinary(key, "RdcUsbPfwDecode", PfwRes.Dec,
              PfwRes.NDec * sizeof(PFW_DEC_REC));
    for (n = 0; PfwStamp[n] != 0; n++) {
        ;
    }
    rc = PfwRegSetValueEx(key, "RdcUsbPfwVersion", 0, PFW_REG_SZ, PfwStamp,
                          n + 1);
    if (rc != 0 && PfwLogRc == 0) {
        PfwLogRc = rc;
    }
    PfwRegCloseKey(key);
    PFW_LINE("log rc/result/closed", PfwLogRc, PfwRes.Result, PfwRes.Closed);
}

/* The dword `name` from the VxD's own key, every result code kept. */
void PfwReadValue(const char *name, PFW_SWITCH *s)
{
    PFW_U32 key;
    PFW_U32 type;
    PFW_U32 bytes;
    PFW_U32 raw;

    key = 0;
    type = 0;
    bytes = 4;
    raw = 0;
    s->QueryRc = 0;
    s->Type = 0;
    s->Length = 0;
    s->Raw = 0;
    s->OpenRc = PfwRegOpenKey(PFW_HKEY_LOCAL_MACHINE,
                       "System\\CurrentControlSet\\Services\\VxD\\RDCUPFW",
                       &key);
    if (s->OpenRc == 0) {
        /* The reserved argument NULL, as the DDK's own callers pass it. */
        s->QueryRc = PfwRegQueryValueEx(key, name, 0, &type, &raw, &bytes);
        PfwRegCloseKey(key);
        s->Type = type;
        s->Length = bytes;
        s->Raw = raw;
    }
}

/* Record 32 section 12.10 step 1: RdcUsbPfwNhiLine; PfwSwitchSetting
 * decides. */
void PfwReadSwitch(void)
{
    PfwReadValue("RdcUsbPfwNhiLine", &PfwRes.Switch);
    PfwRes.Switch.Setting = PfwSwitchSetting(PfwRes.Switch.OpenRc,
                                             PfwRes.Switch.QueryRc,
                                             PfwRes.Switch.Type,
                                             PfwRes.Switch.Length,
                                             PfwRes.Switch.Raw);
}

/* VMM passes the message in EAX; the C result 0 is success. */
int PfwCtrl(PFW_U32 msg);
#ifndef RDCU95_HOST_TEST
#pragma aux PfwCtrl parm [eax] value [eax];
#endif
int PfwCtrl(PFW_U32 msg)
{
    if (msg == PFW_SYS_CRITICAL_INIT) {
        PFW_U32 vmmVersion;
        PFW_SWITCH only;

        PFW_LINE("sys_critical_init order", PFW_INIT_ORDER, 0, 0);
        PfwMboxPublish(&RDCUPFW_DDB, &PfwMailbox);
        vmmVersion = PfwGetVmmVersion() & 0xFFFFUL;
        PFW_LINE("vmm version", vmmVersion, 0, 0);
        PfwReadValue("RdcUsbPfwDecodeOnly", &only);
        if (PfwDecodeOnly(&only)) {
            PfwRes.Result |= PFW_RES_DECODE_ONLY;
            PfwDecode(&PfwRes);
        } else {
            PfwRun(&PfwRes);
            PfwDecode(&PfwRes);
            PfwReadSwitch();
            PfwLines(&PfwRes, vmmVersion);
        }
        PFW_TRACE();
    } else if (msg == PFW_DEVICE_INIT) {
        PFW_LINE("device_init", 0, 0, 0);
        PfwLog();
    }
    return 0;
}

#ifndef RDCU95_HOST_TEST
void __declspec(naked) PfwControl(void)
{
    __asm {
        call PfwCtrl    ; the C handler: VMM's message in EAX, the result back in EAX
        neg  eax        ; carry = (EAX != 0), VMM's failure flag: C cannot set a flag
        ret             ; a naked function gets no epilogue from the compiler
    }
}
#endif
