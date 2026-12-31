"""Compile the xHCI host start paths with synthetic PCI, interrupt and map calls."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess


def function(source, name, optional=False):
    start = re.search(r"^\w[^\n;]*\b" + name + r"\([^;]*?\)\n\{", source, re.M)
    if not start and optional:
        return ""
    if not start:
        raise ValueError("missing function " + name)
    end = source.index("\n}", start.end())
    return source[start.start():end + 2]


def check_pci_assembly(source):
    expected = {
        "hcdPciMask": """
static ULONG hcdPciMask(VOID)
{
    ULONG flags;
    __asm {
        pushfd
        pop eax
        mov flags, eax
        cli
    }
    return flags;
}""",
        "hcdPciUnmask": """
static VOID hcdPciUnmask(ULONG flags)
{
    __asm {
        mov eax, flags
        push eax
        popfd
    }
}""",
        "hcdPciIn32": """
static ULONG hcdPciIn32(USHORT port)
{
    ULONG value;
    __asm {
        mov dx, port
        in eax, dx
        mov value, eax
    }
    return value;
}""",
        "hcdPciOut32": """
static VOID hcdPciOut32(USHORT port, ULONG value)
{
    __asm {
        mov dx, port
        mov eax, value
        out dx, eax
    }
}""",
        "hcdPciOut16": """
static VOID hcdPciOut16(USHORT port, USHORT value)
{
    __asm {
        mov dx, port
        mov ax, value
        out dx, ax
    }
}""",
    }
    for name, definition in expected.items():
        actual = function(source, name)
        prefix = source[:source.index(actual)]
        branches = []
        for directive in re.finditer(
                r"^[ \t]*#[ \t]*(ifn?def|if|elif|else|endif)\b[^\n]*", prefix, re.M):
            kind = directive[1]
            if kind in ("if", "ifdef", "ifndef"):
                branches.append(directive[0].split())
            elif kind == "endif":
                branches.pop()
            else:
                branches[-1].extend(directive[0].split())
        if branches != [["#if", "defined(_M_IX86)"]]:
            raise ValueError(name + " has an unexpected preprocessor branch")
        lines = [[" ".join(line.split()) for line in text.splitlines() if line.strip()]
                 for text in (actual, definition)]
        if lines[0] != lines[1]:
            raise ValueError(name + " has an unexpected function body")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    compiler = parser.add_mutually_exclusive_group()
    compiler.add_argument("--zig", type=Path)
    compiler.add_argument("--msvc", type=Path, help="cl.exe with INCLUDE and LIB set")
    parser.add_argument("--core", type=Path)
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--baseline", help="read driver sources from this Git revision")
    parser.add_argument("--stage-only", action="store_true")
    parser.add_argument("--qemu", action="store_true")
    parser.add_argument("--ctl-source", type=Path, help="read an alternate copy of the controller source")
    args = parser.parse_args()
    if not args.stage_only and (not (args.zig or args.msvc) or args.core is None):
        parser.error("compiling requires --core and either --zig or --msvc")
    root = Path(__file__).resolve().parents[2]

    def read(path):
        if args.baseline:
            return subprocess.check_output(
                ["git", "show", f"{args.baseline}:{path}"], cwd=root, text=True
            )
        return (root / path).read_text(encoding="ascii")

    ctl = (args.ctl_source.read_text(encoding="ascii") if args.ctl_source else
           read("src/wdm/rdcu_hcd_ctl.c"))
    power = read("src/wdm/rdcu_hcd_power.c")
    body = function(ctl, "hcdStartBody")
    premap = body[body.index("    status = hcdParseResources"):
                  body.index("    hcdReadEventRing")]
    start = """static NTSTATUS startMap(PHCD_CONTROLLER hc, PIRP irp)
{
    NTSTATUS status;
    PXHCI_EXTENSION ext = &hc->Core->Hc;
""" + premap + "    (void)ext;\n    return STATUS_SUCCESS;\n}"
    repair = bool(function(ctl, "hcdBridgeMaster", optional=True))
    if repair:
        try:
            check_pci_assembly(ctl)
        except ValueError as exc:
            parser.error(str(exc))
    helpers = ["hcdBmeHost", "hcdPciSelect", "hcdBridgeIdentity", "hcdBridgeMaster",
               "hcdOneProcessor", "hcdBridgeCommand", "hcdBmeBridges",
               "hcdBmeRepair", "hcdBmeFence", "HcdBmeCheck", "hcdBmeNotesPending",
               "HcdBmeNotes",
               "hcdBmeStart", "hcdBmeEarlyNotes",
               "hcdLogLineFallback", "hcdIntxEnable"]
    paths = [function(ctl, name, optional=True) for name in helpers]
    paths += [function(ctl, name) for name in (
        "hcdConnect", "RdcuSvcCtlStep", "hcdStartContract"
    )]
    paths += [function(ctl, name, optional=True) for name in (
        "hcdStartLostDma", "hcdRecordContractFailure"
    )]
    paths.append("""static NTSTATUS startContractResult(PHCD_CONTROLLER hc)
{
    PXHCI_EXTENSION ext = &hc->Core->Hc;
    RDCU_STATUS started;
    NTSTATUS status;

""" + body[body.index("    HcdPowerGateEnter(hc);\n    started ="):
            body.index("    /* After the core's start,")] +
                 "    return STATUS_SUCCESS;\n}")
    worker = power.replace("HCD_WORK_ROUTINE(hcdPowerWork)",
                           "VOID hcdPowerWork(PVOID context)")
    if not repair:
        # A saved controller source can predate the power caller's new API.
        worker = re.sub(r"HcdBmeCheck\(hc, &bridge, [^\n)]*\)",
                        "HcdBmeCheck(hc, &bridge)", worker)
        worker = worker.replace("    HcdBmeNotes(hc);", """    if (hc->BmeNote != NULL) {
        XhciLogNote(&hc->Core->Hc, hc->BmeNote, hc->BmeNoteValue);
    }""")
    paths += [start]
    if function(worker, "hcdResumeOnContract").startswith("static VOID "):
        paths.append("#define resumeContract(hc) (hcdResumeOnContract(hc), STATUS_SUCCESS)")
    else:
        paths.append("#define resumeContract(hc) hcdResumeOnContract(hc)")
    paths += [function(worker, name) for name in (
        "hcdShutClear", "hcdD0Refused", "hcdResumeOnContract", "hcdD0Finish",
        "hcdDirectTransitionGated", "hcdDirectTransition", "hcdPowerWork"
    )]
    paths.append("""static NTSTATUS startConnect(PHCD_CONTROLLER hc)
{
    NTSTATUS status;
    PXHCI_EXTENSION ext = &hc->Core->Hc;
""" + body[body.index("    status = hcdConnect"):
            body.index("    /* 36.38:")] + "    return STATUS_SUCCESS;\n}")
    paths.append("""static void recordWindow(PHCD_CONTROLLER hc, RDCU_SFR_IN *record)
{
    RDCU_SFR_IN in;
    int res = 1;

    in = *record;
""" + ctl[ctl.index("    if (res && hc->HaveMemory)"):
          ctl.index("    /* The grant as the raw descriptor gave it")] +
                 "    *record = in;\n}")
    args.work.mkdir(parents=True, exist_ok=True)
    generated = args.work / "xhci-start-paths.h"
    generated.write_bytes(("\n\n".join(paths) + "\n").replace("\n", "\r\n").encode("ascii"))
    if args.stage_only:
        return 0
    tree_stage = args.work / "tree"
    tree_stage.mkdir(exist_ok=True)
    include_stage = args.work / "include"
    include_stage.mkdir(exist_ok=True)
    shutil.copyfile(args.core / "src/usb4/cm_status.h", include_stage / "cm_status.h")
    decoder = tree_stage / "rdcu_tr_lgx.c"
    decoder.write_bytes(read("src/tree/rdcu_tr_lgx.c").replace("\n", "\r\n").encode("ascii"))
    exe = args.work / "xhci-start.exe"
    includes = [root / "src/include", root / "src/tree", tree_stage, root / "src/wdm",
                args.core / "src/include", args.work]
    sources = [root / "tests/host/test_xhci_start.c", decoder,
               root / "src/wdm/rdcu_s5hb.c", root / "src/tree/rdcu_tr_log.c", root / "src/tree/rdcu_tr_core.c",
               root / "src/installer/rdcu_inst_core.c"]
    env = dict(os.environ)
    if args.msvc:
        command = [str(args.msvc), "/nologo", "/W3", "/WX", "/Za"]
        define, include = "/D", "/I"
        output = ["/Fe" + str(exe)]
    else:
        env.update(ZIG_LOCAL_CACHE_DIR=str(args.work / "local"),
                   ZIG_GLOBAL_CACHE_DIR=str(args.work / "global"))
        command = [
            str(args.zig), "cc", "-std=c89", "-pedantic", "-Wall", "-Wextra",
            "-Wno-unused-function", "-Wno-long-long", "-Werror",
            "-Wno-overlength-strings", "-Wno-missing-field-initializers",
            "-Wno-unused-local-typedef"
        ]
        define, include = "-D", "-I"
        output = ["-o", str(exe)]
    if args.qemu:
        command += [define + "XHCI_FLAVOUR_QEMU"]
    command += [include + str(path) for path in includes]
    command += [str(path) for path in sources] + output
    subprocess.run(command, cwd=args.work, env=env, check=True)
    return subprocess.run([str(exe)], cwd=args.work).returncode


if __name__ == "__main__":
    raise SystemExit(main())
