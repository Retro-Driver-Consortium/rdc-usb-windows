"""Execute the actual helper and HCD resolver bodies with NT service doubles."""
import argparse
import os
from pathlib import Path
import subprocess


def function(text, marker):
    start = text.index(marker)
    brace = text.index("{", start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--scratch", required=True)
    parser.add_argument("--msvc6", required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    out = Path(args.scratch).resolve()
    out.mkdir(parents=True, exist_ok=True)
    helper = (root / "src/wdm/hlpr/rdcu_hlpr_entry.c").read_text()
    hcd = (root / "src/wdm/rdcu_hcd_msi86.c").read_text()
    msgnt = (root / "src/wdm/rdcu_hcd_msgnt.c").read_text()
    assert "XhcihlprFindRoutine != NULL ? (PVOID)xhcihlprFindRoutine : NULL," in helper
    source = r"""
#include "rdcu_nodialog.h"
#include <stdio.h>
#include <stddef.h>
#include <wchar.h>
#include <string.h>
#define NTAPI __stdcall
#define UNREFERENCED_PARAMETER(x) ((void)(x))
#define NULLPTR ((void *)0)
typedef void *PVOID;
typedef wchar_t WCHAR;
typedef const WCHAR *PCWSTR;
typedef unsigned long ULONG;
typedef struct { unsigned short Length; WCHAR *Buffer; } UNICODE_STRING;
typedef UNICODE_STRING *PUNICODE_STRING;
static int nt = 1, checks, failures;
static int RdcuPlatIsNt(void) { return nt; }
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
 return (PVOID)23;
}
static PVOID (NTAPI *HcdMsiFindPtr)(PUNICODE_STRING);
#define CHECK(x) do { checks++; if (!(x)) { failures++; printf("failed line %d\n", __LINE__); } } while (0)
"""
    for marker in ("static ULONG xhcihlprNameIs(", "static PVOID NTAPI xhcihlprFindRoutine("):
        source += function(helper, marker) + "\n"
    source += function(hcd, "PVOID HcdMsiResolve(") + "\n"
    source += function(msgnt, "static PVOID __stdcall hcdMsgNtResolve(") + "\n"
    source += r"""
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
 CHECK(hcdMsgNtResolve(NULLPTR, L"IoReportResourceUsage") == NULLPTR);
 CHECK(hcdMsgNtResolve(NULLPTR, L"IoReportResourceForDetection") == (PVOID)23);
 CHECK(hcdMsgNtResolve(NULLPTR, L"IoReportResourceUsageExtra") == (PVOID)23);
 CHECK(hcdMsgNtResolve(NULLPTR, L"IoReportResourceUsag") == (PVOID)23);
 CHECK(hcdMsgNtResolve(NULLPTR, L"ZwOpenKey") == (PVOID)hostOpen);
 CHECK(hcdMsgNtResolve(NULLPTR, L"ZwClose") == (PVOID)hostClose);
 nt = 0;
 CHECK(HcdMsiResolve(L"ZwOpenKey") == NULLPTR);
 CHECK(HcdMsiResolve(L"ZwClose") == NULLPTR);
 CHECK(HcdMsiResolve(L"Other") == NULLPTR);
 nt = 1; HcdMsiFindPtr = NULLPTR;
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
    subprocess.run([str(kit / "VC98/Bin/cl.exe"), "/nologo", "/W3", "/WX", "/Za", "/I" + str(root / "tests/host"), str(c),
                    "/Fo" + str(out / "resolver.obj"), "/Fe" + str(out / "resolver.exe")],
                   cwd=out, env=env, check=True)
    return subprocess.call([str(out / "resolver.exe")], cwd=out)


if __name__ == "__main__":
    raise SystemExit(main())
