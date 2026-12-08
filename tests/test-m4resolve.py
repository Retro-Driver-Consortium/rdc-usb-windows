"""Execute the HCD resolver and ISA claim with NT service doubles."""
import argparse
import os
import re
from pathlib import Path
import subprocess


def function(text, marker):
    matches = list(re.finditer(r"^" + re.escape(marker) + r"[^;{}]*\{", text, re.M))
    if len(matches) != 1:
        raise ValueError(f"expected one definition of {marker}")
    start, brace = matches[0].start(), matches[0].end() - 1
    depth = 1
    end = brace + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


# The source fragment must occur exactly once. A copy counts only when its
# compiled program reports the named failed assertion.
ALTERATIONS = {
    "filter-always-on": ("resolver", "? HcdMsiResolve(name) : NULL",
                         "? NULL : NULL", "hosted-nt3"),
    "filter-always-off": ("resolver", "? HcdMsiResolve(name) : NULL",
                          "? HcdMsiResolve(name) : HcdMsiResolve(name)", "nt5"),
    "allow-major-5": ("gate", "(major == 3 || major == 4)",
                      "(major == 3 || major == 4 || major == 5)", "nt5"),
    "ignore-names": ("gate", "names == RDCU_M4_NAMES_ALL",
                     "(names & RDCU_M4_NAMES_ALL) == names", "missing-affinity"),
    "ignore-version": ("gate", "found && (major",
                       "((VOID)found, 1) && (major", "version-required"),
    "ignore-affinity": ("gate", "names == RDCU_M4_NAMES_ALL",
                        "(names | RDCU_M4_NAME_AFFINITY) == RDCU_M4_NAMES_ALL",
                        "missing-affinity"),
    "ignore-active": ("gate", "names == RDCU_M4_NAMES_ALL",
                      "(names | RDCU_M4_NAME_ACTIVE) == RDCU_M4_NAMES_ALL",
                      "missing-active"),
    "ignore-processor": ("gate", "names == RDCU_M4_NAMES_ALL",
                         "(names | RDCU_M4_NAME_PROCESSOR) == RDCU_M4_NAMES_ALL",
                         "missing-processor"),
    "always-share": ("gate", "return hosted ? 0UL : share;",
                     "return hosted ? 1UL : share;", "hosted-claim-exclusive"),
    "never-exclusive": ("gate", "return hosted ? 0UL : share;",
                        "return ((VOID)hosted, share);", "exclusive-setting"),
    "exclusive-major-5": ("gate", "(major == 3 || major == 4)",
                          "(major == 3 || major == 4 || major == 5)",
                          "nt5-claim-sharing"),
    "flags-always-set": ("options", "if (share != 0)", "if (1)",
                         "hosted-options-flags"),
    "literal-cap": ("options", "XhciMsg4MaxMembers(share)", "(XhciMsg4MaxMembers(share), 1UL)",
                    "hosted-options-cap"),
    "bypass-options": ("claim", "hcdMsgNtClaimOptions(hc, &opt);",
                       "if (hc->Msg4Share == 0) hcdMsgNtClaimOptions(hc, &opt);"
                       " else memset(&opt, 0, sizeof(opt));",
                       "claim-options-size"),
    "ignore-system-class": ("gate", "hosted && systemClass == XHCI_MSG4_SYS_NT5",
                            "((VOID)systemClass, hosted)", "wrong-class"),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scratch", required=True)
    parser.add_argument("--msvc6", required=True)
    parser.add_argument("--core", required=True)
    parser.add_argument("--altered", choices=ALTERATIONS)
    args = parser.parse_args()
    core = Path(args.core).resolve()
    root = Path(__file__).resolve().parents[1]
    out = Path(args.scratch).resolve()
    out.mkdir(parents=True, exist_ok=True)
    helper = (root / "src/wdm/hlpr/rdcu_hlpr_entry.c").read_text()
    hcd = (root / "src/wdm/rdcu_hcd_msi86.c").read_text()
    msgnt = (root / "src/wdm/rdcu_hcd_msgnt.c").read_text()
    msg4 = (root / "src/wdm/rdcu_hcd_msg4.c").read_text()
    coex = (root / "src/wdm/rdcu_coex.c").read_text()
    gate = (root / "src/wdm/rdcu_m4gate.c").read_text()
    library = (root / "src/wdm/msi4nt.h").read_text()
    core_msg4 = (core / "src/xhci/xhci_msg4.c").read_text()
    units = {
        "gate": gate,
        "resolver": function(msgnt, "static PVOID __stdcall hcdMsgNtResolve("),
        "options": function(msgnt, "static VOID hcdMsgNtClaimOptions("),
        "claim": function(msgnt, "static ULONG hcdMsgNtClaim("),
    }
    if args.altered:
        unit, old, new, expected = ALTERATIONS[args.altered]
        original = units[unit]
        if original.count(old) != 1:
            raise SystemExit(f"{args.altered}: expected one source fragment in {unit}")
        units[unit] = original.replace(old, new)
    assert "XhcihlprFindRoutine != NULL ? (PVOID)xhcihlprFindRoutine : NULL," in helper
    source = r"""
#include "rdcu_nodialog.h"
#include "rdcu_m4gate.h"
#include "xhci_poll.h"
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <wchar.h>
#include <string.h>
/* The NT lookup returns a routine address as PVOID. Match the driver ABI. */
#pragma warning(disable:4054 4055)
#define NULLPTR ((void *)0)
typedef struct { unsigned short Length; WCHAR *Buffer; } UNICODE_STRING;
typedef UNICODE_STRING *PUNICODE_STRING;
static int nt = 1, wdm60, legacyNt, checks, failures;
static int versionFound = 1;
static ULONG hostMajor = 3, hostNames = RDCU_M4_NAMES_ALL;
static int RdcuPlatIsNt(void) { return nt; }
static int IoIsWdmVersionAvailable(int major, int minor)
{ return major == 6 && minor == 0 && wdm60; }
/* HcdPoolInit's cached NT 3.1 to 4.0 fact (rdcu_hcd_pool.c). */
static ULONG HcdPoolLegacyNt(void) { return (ULONG)legacyNt; }
typedef BOOLEAN (NTAPI *HCD_PS_GET_VERSION)(PULONG, PULONG, PULONG, PUNICODE_STRING);
static BOOLEAN NTAPI hostVersion(PULONG major, PULONG minor, PULONG build,
                                 PUNICODE_STRING csd)
{
    (void)build;
    (void)csd;
    *major = hostMajor;
    *minor = 0;
    return 0; /* PsGetVersion returns the checked-build flag. */
}
static void RtlInitUnicodeString(PUNICODE_STRING s, PCWSTR n)
{ s->Length = (unsigned short)(wcslen(n) * sizeof(WCHAR)); s->Buffer = (WCHAR *)n; }
static int openToken;
#define ZwOpenKey (&openToken)
static int closeToken;
#define ZwClose (&closeToken)
static int hostOpenToken;
#define hostOpen (&hostOpenToken)
static int hostCloseToken;
#define hostClose (&hostCloseToken)
static PVOID NTAPI MmGetSystemRoutineAddress(PUNICODE_STRING s)
{ (void)s; return (PVOID)17; }
static PVOID NTAPI hostLookup(PUNICODE_STRING s)
{
 if (wcscmp(s->Buffer, L"ZwOpenKey") == 0) return (PVOID)hostOpen;
 if (wcscmp(s->Buffer, L"ZwClose") == 0) return (PVOID)hostClose;
 if (wcscmp(s->Buffer, L"PsGetVersion") == 0)
     return versionFound ? (PVOID)hostVersion : NULLPTR;
 if (wcscmp(s->Buffer, L"KeSetSystemAffinityThread") == 0)
     return hostNames & RDCU_M4_NAME_AFFINITY ? (PVOID)23 : NULLPTR;
 if (wcscmp(s->Buffer, L"KeQueryActiveProcessors") == 0)
     return hostNames & RDCU_M4_NAME_ACTIVE ? (PVOID)23 : NULLPTR;
 if (wcscmp(s->Buffer, L"KeGetCurrentProcessorNumber") == 0)
     return hostNames & RDCU_M4_NAME_PROCESSOR ? (PVOID)23 : NULLPTR;
 return (PVOID)23;
}
static PVOID (NTAPI *HcdMsiFindPtr)(PUNICODE_STRING);
#define NAMED_CHECK(label, x) do { checks++; if (!(x)) { failures++; puts("FAIL: " label); } } while (0)
#define CHECK(x) NAMED_CHECK(#x, x)
#define LEGACY(label, answer) \
    NAMED_CHECK(label, hcdMsgNtResolve(NULLPTR, L"IoReportResourceUsage") == (answer))
"""
    for marker in ("static ULONG xhcihlprNameIs(", "static PVOID NTAPI xhcihlprFindRoutine("):
        source += function(helper, marker) + "\n"
    source += function(hcd, "PVOID HcdMsiResolve(") + "\n"
    source += units["gate"] + "\n"
    source += function(coex, "unsigned int RdcuCoexNt6(") + "\n"
    source += function(msg4, "ULONG HcdMsg4SystemClass(") + "\n"
    source += function(msgnt, "static ULONG hcdMsgNtKernelNames(") + "\n"
    source += function(msgnt, "static ULONG hcdMsgNtHosted(") + "\n"
    source += units["resolver"] + "\n"
    source += function(core_msg4, "ULONG XhciMsg4MaxMembers(") + "\n"
    source += "typedef void *PDRIVER_OBJECT;\n"
    start = library.index("#define MSGIRQ_ISA_MAX_CANDIDATES ")
    end = library.index("} MSGIRQ_ISA_PARAMS;", start)
    source += library[start:end] + "} MSGIRQ_ISA_PARAMS;\n"
    for name in ("MSGIRQP_ISA_MAX_MEMBERS", "MSGIRQ_STATUS_OK",
                 "MSGIRQ_STATUS_NO_MEMORY", "MSGIRQ_STATUS_NO_VECTORS",
                 "MSGIRQ_STATUS_NO_INPUTS", "MSGIRQ_STATUS_CLAIM_KEPT"):
        source += re.search(r"^#define " + name + r" .*$", library, re.M)[0] + "\n"
    source += r"""
#define HCD_MSGNT_QUIET_MS 500UL
#define HCD_MSGNT_BRAKE_ENTRIES 256UL
typedef unsigned char *PUCHAR;
typedef struct { ULONG Size; } MSGIRQ_ISA_RESULT;
typedef struct { ULONG Size; } MSGIRQ_CONNECT_PARAMS;
typedef struct { PDRIVER_OBJECT DriverObject; } DEVICE_DOUBLE;
typedef struct { int Hc; } CORE_DOUBLE;
typedef struct {
    struct { DEVICE_DOUBLE *Self; } Common;
    struct { ULONG Irq, LibPools, HighFirst, HighLast, Budget; } Msg4Claim;
    ULONG Msg4Share, Msg4ClaimHeld;
    CORE_DOUBLE *Core;
} HCD_CONTROLLER, *PHCD_CONTROLLER;

static UNICODE_STRING HcdMsgNtRegistryPath;
static MSGIRQ_ISA_PARAMS submitted;
static ULONG claims;
static void *HcdPoolAlloc(size_t size) { return malloc(size); }
static void HcdPoolFree(void *p) { free(p); }
static void XhciLogNote(int *hc, const char *name, ULONG value)
{ (void)hc; (void)name; (void)value; }
static void hcdMsgNtResult(PHCD_CONTROLLER hc, ULONG status,
                           const MSGIRQ_ISA_RESULT *res)
{ (void)hc; (void)status; (void)res; }
static void HcdMsg4EnterRefusal(PHCD_CONTROLLER hc) { (void)hc; }
static ULONG MsgIrqIsaClaim(const MSGIRQ_CONNECT_PARAMS *params,
                            const MSGIRQ_ISA_PARAMS *opt, MSGIRQ_ISA_RESULT *res)
{
    (void)params;
    (void)res;
    submitted = *opt;
    ++claims;
    return MSGIRQ_STATUS_OK;
}
"""
    source += units["options"] + "\n" + units["claim"] + "\n"
    source += r"""
static void test_claim(void)
{
    HCD_CONTROLLER hc;
    DEVICE_DOUBLE device;
    CORE_DOUBLE core;
    MSGIRQ_CONNECT_PARAMS params = {0};
    ULONG reason = 0;

    memset(&hc, 0, sizeof(hc));
    device.DriverObject = &device;
    hc.Common.Self = &device;
    hc.Core = &core;
    hc.Msg4Claim.LibPools = MSGIRQ_POOL_ISA;
    hc.Msg4Share = 8;

    hostMajor = 3;
    CHECK(hcdMsgNtClaim(&hc, &params, &reason) == MSGIRQ_STATUS_OK);
    CHECK(claims == 1 && hc.Msg4ClaimHeld);
    NAMED_CHECK("claim-options-size", submitted.Size == sizeof(submitted));
    CHECK(submitted.DriverObject == device.DriverObject);
    NAMED_CHECK("hosted-options-flags", submitted.Flags == 0);
    NAMED_CHECK("hosted-options-cap", submitted.MaxMembers == 0);
    CHECK(submitted.CandidateCount == 0);
    CHECK(submitted.Pools == MSGIRQ_POOL_ISA && submitted.RegistryPath == NULLPTR);

    hostMajor = 5;
    CHECK(hcdMsgNtClaim(&hc, &params, &reason) == MSGIRQ_STATUS_OK);
    NAMED_CHECK("nt5-options-flags",
                submitted.Flags == (MSGIRQ_ISA_FLAG_SHARE | MSGIRQ_ISA_FLAG_JOIN_FIRST));
    NAMED_CHECK("nt5-options-cap", submitted.MaxMembers == 8);
    hc.Msg4Share = MSGIRQP_ISA_MAX_MEMBERS + 1;
    CHECK(hcdMsgNtClaim(&hc, &params, &reason) == MSGIRQ_STATUS_OK);
    NAMED_CHECK("nt5-options-cap-clamped", submitted.MaxMembers == MSGIRQP_ISA_MAX_MEMBERS);

    hc.Msg4Share = 0;
    CHECK(hcdMsgNtClaim(&hc, &params, &reason) == MSGIRQ_STATUS_OK);
    NAMED_CHECK("nt5-options-exclusive", submitted.Flags == 0 && submitted.MaxMembers == 0);

    hostMajor = 4;
    hc.Msg4Share = 8;
    hc.Msg4Claim.Irq = 25;
    hc.Msg4Claim.LibPools = MSGIRQ_POOL_ISA | MSGIRQ_POOL_HIGH;
    hc.Msg4Claim.HighFirst = 24;
    hc.Msg4Claim.HighLast = 31;
    hc.Msg4Claim.Budget = 4;
    CHECK(hcdMsgNtClaim(&hc, &params, &reason) == MSGIRQ_STATUS_OK);
    NAMED_CHECK("configured-irq-flags", submitted.Flags == MSGIRQ_ISA_FLAG_OVERRIDE);
    NAMED_CHECK("configured-irq-candidate", submitted.CandidateCount == 1 &&
                submitted.Candidates[0] == 25);
    CHECK(submitted.MaxMembers == 0);
    CHECK(submitted.Pools == (MSGIRQ_POOL_ISA | MSGIRQ_POOL_HIGH));
    CHECK(submitted.HighFirst == 24 && submitted.HighLast == 31 &&
          submitted.HighBudget == 4 && submitted.RegistryPath == &HcdMsgNtRegistryPath);
}

int main(void)
{
 RdcuHostNoDialogs();
 {
 UNICODE_STRING s;
 RtlInitUnicodeString(&s, L"ZwOpenKey");
 CHECK(xhcihlprFindRoutine(&s) == (PVOID)ZwOpenKey);
 RtlInitUnicodeString(&s, L"ZwClose");
 CHECK(xhcihlprFindRoutine(&s) == (PVOID)ZwClose);
 RtlInitUnicodeString(&s, L"ZwOpenKeyExtra");
 CHECK(xhcihlprFindRoutine(&s) == (PVOID)17);
 RtlInitUnicodeString(&s, L"ZwOpenKe");
 CHECK(xhcihlprFindRoutine(&s) == (PVOID)17);
 RtlInitUnicodeString(&s, L"zwOpenKey");
 CHECK(xhcihlprFindRoutine(&s) == (PVOID)17);
 RtlInitUnicodeString(&s, L"");
 CHECK(xhcihlprFindRoutine(&s) == (PVOID)17);
 RtlInitUnicodeString(&s, L"ZwClose"); s.Length--;
 CHECK(xhcihlprFindRoutine(&s) == (PVOID)17);
 HcdMsiFindPtr = xhcihlprFindRoutine;
 CHECK(HcdMsiResolve(L"ZwOpenKey") == (PVOID)ZwOpenKey);
 CHECK(HcdMsiResolve(L"ZwClose") == (PVOID)ZwClose);
 CHECK(HcdMsiResolve(L"Other") == (PVOID)17);
 HcdMsiFindPtr = hostLookup;
 CHECK(HcdMsiResolve(L"ZwOpenKey") == (PVOID)hostOpen);
 CHECK(HcdMsiResolve(L"ZwClose") == (PVOID)hostClose);
 CHECK(HcdMsiResolve(L"Other") == (PVOID)23);
 CHECK(HcdMsiResolve(L"IoReportResourceUsage") == (PVOID)23);
 LEGACY("hosted-nt3", (PVOID)23);
 NAMED_CHECK("hosted-claim-exclusive", RdcuM4ClaimShare(hcdMsgNtHosted(), 8) == 0);
 NAMED_CHECK("exclusive-setting", RdcuM4ClaimShare(hcdMsgNtHosted(), 2) == 0);
 hostMajor = 4;
 LEGACY("hosted-nt4", (PVOID)23);
 hostMajor = 5;
 LEGACY("nt5", NULLPTR);
 NAMED_CHECK("nt5-claim-sharing", RdcuM4ClaimShare(hcdMsgNtHosted(), 8) == 8);
 hostMajor = 3;
 hostNames = RDCU_M4_NAMES_ALL & ~RDCU_M4_NAME_AFFINITY;
 LEGACY("missing-affinity", NULLPTR);
 hostNames = RDCU_M4_NAMES_ALL & ~RDCU_M4_NAME_ACTIVE;
 LEGACY("missing-active", NULLPTR);
 hostNames = RDCU_M4_NAMES_ALL & ~RDCU_M4_NAME_PROCESSOR;
 LEGACY("missing-processor", NULLPTR);
 hostNames = RDCU_M4_NAMES_ALL;
 versionFound = 0;
 LEGACY("missing-version", NULLPTR);
 /* The resolver also clears major when the lookup is absent. Hold it at a
    qualifying value here to isolate the gate's version-found predicate. */
 NAMED_CHECK("version-required", RdcuM4Hosted(0, 3, RDCU_M4_NAMES_ALL) == 0);
 versionFound = 1;
 wdm60 = 1;
 LEGACY("wrong-class", NULLPTR);
 /* NT 3.1 to 4.0 under the host's 6.00 option: the cached legacy fact
    keeps the NT 5 class, so the hosted path stays (issue 0088). */
 legacyNt = 1;
 NAMED_CHECK("hosted-600-class", HcdMsg4SystemClass() == XHCI_MSG4_SYS_NT5);
 LEGACY("hosted-600", (PVOID)23);
 hostMajor = 4;
 LEGACY("hosted-600-nt4", (PVOID)23);
 hostMajor = 3;
 legacyNt = 0;
 NAMED_CHECK("native-600-class", HcdMsg4SystemClass() == XHCI_MSG4_SYS_NT6);
 wdm60 = 0;
 hostMajor = 5;
 CHECK(hcdMsgNtResolve(NULLPTR, L"IoReportResourceForDetection") == (PVOID)23);
 CHECK(hcdMsgNtResolve(NULLPTR, L"IoReportResourceUsageExtra") == (PVOID)23);
 CHECK(hcdMsgNtResolve(NULLPTR, L"IoReportResourceUsag") == (PVOID)23);
 CHECK(hcdMsgNtResolve(NULLPTR, L"ioReportResourceUsage") == (PVOID)23);
 CHECK(hcdMsgNtResolve(NULLPTR, L"ZwOpenKey") == (PVOID)hostOpen);
 CHECK(hcdMsgNtResolve(NULLPTR, L"ZwClose") == (PVOID)hostClose);
 nt = 0;
 hostMajor = 3;
 LEGACY("not-nt", NULLPTR);
 CHECK(HcdMsiResolve(L"ZwOpenKey") == NULLPTR);
 CHECK(HcdMsiResolve(L"ZwClose") == NULLPTR);
 CHECK(HcdMsiResolve(L"Other") == NULLPTR);
 nt = 1;
 test_claim();
 HcdMsiFindPtr = NULLPTR;
 CHECK(HcdMsiResolve(L"ZwOpenKey") == NULLPTR);
 CHECK(HcdMsiResolve(L"ZwClose") == NULLPTR);
 printf("test_m4resolve: %d checks, %d failures\n", checks, failures);
 return failures != 0;
 }
}
"""
    c = out / "test_m4resolve.c"
    c.write_bytes(source.replace("\n", "\r\n").encode("ascii"))
    kit = Path(args.msvc6).resolve()
    env = dict(os.environ)
    env["PATH"] = str(kit / "VC98/Bin") + os.pathsep + str(kit / "Common/MSDev98/Bin") + os.pathsep + env["PATH"]
    env["INCLUDE"] = str(kit / "VC98/Include")
    env["LIB"] = str(kit / "VC98/Lib")
    includes = [root / "tests/host", root / "src/wdm", core / "src/xhci", core / "src/include"]
    subprocess.run([str(kit / "VC98/Bin/cl.exe"), "/nologo", "/W3", "/WX", "/Za",
                    *["/I" + str(path) for path in includes], str(c),
                    "/Fo" + str(out / "resolver.obj"), "/Fe" + str(out / "resolver.exe")],
                   cwd=out, env=env, check=True)
    result = subprocess.run([str(out / "resolver.exe")], cwd=out, text=True,
                            stdout=subprocess.PIPE)
    print(result.stdout, end="")
    if not args.altered:
        return result.returncode
    if result.returncode == 1 and f"FAIL: {expected}" in result.stdout.splitlines():
        print(f"altered copy {args.altered}: caught by {expected}")
        return 0
    print(f"altered copy {args.altered}: expected {expected} to fail (exit {result.returncode})")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
