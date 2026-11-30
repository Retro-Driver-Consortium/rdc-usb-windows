# Check the installer guard against the expected guard-name inventory.
# The names come from the original merged arrival rename maps.
import argparse
from pathlib import Path
import re


GUARD_FILE = "src/installer/rdcu_inst_x98.c"
GUARD_NOT_READ = {
    "rdcuuas.inf": "the earlier local UAS name in permitted regions, never an xHCI98 guard input",
    "rdcuuas.sys": "the earlier local UAS name in permitted regions, never an xHCI98 guard input",
    "c:\\xhci98": "the folder XHCI98, read under the system drive and the Windows folder (X98_FOLDER)",
    "logfiles\\xhci98": "xHCI98's log folder: neither evidence nor a leftover the guard reads",
}
GUARD_NAMES = {
    '\\xhci98',
    'c:\\xhci98',
    'logfiles\\xhci98',
    'pci\\xhci98_tunnel',
    'rdcuuas.inf',
    'rdcuuas.sys',
    'software\\xhci98',
    'uninstall\\xhci98',
    'usb\\xhci98_',
    'usb\\xhci98_composite',
    'usb\\xhci98_hub',
    'usb\\xhci98_hub30',
    'usb\\xhci98_noxport',
    'usb\\xhci98_root_hub',
    'xhci98',
    'xhci98-amd64.inf',
    'xhci98.inf',
    'xhci98.sys',
    'xhci98_',
    'xhcicm',
    'xhcicm-amd64.inf',
    'xhcicm.inf',
    'xhcicm.sys',
    'xhcicmf-amd64.inf',
    'xhcicmf.inf',
    'xhcidi.exe',
    'xhcihlpr',
    'xhcihlpr.sys',
    'xhciin64.exe',
    'xhciinst',
    'xhciinst.exe',
    'xhciinst.lst',
    'xhcimark',
    'xhcimark.exe',
    'xhcimk64.exe',
    'xhcinet',
    'xhcinet-amd64.inf',
    'xhcinet.inf',
    'xhcinet.sys',
    'xhcinet6',
    'xhcinet6.sys',
    'xhcipf2.sys',
    'xhcipf64.exe',
    'xhcipff',
    'xhcipff.sys',
    'xhcipff2.sys',
    'xhcipfw',
    'xhcipfw.sys',
    'xhcipfw.vxd',
    'xhcitr',
    'xhcitr.exe',
    'xhcitr64.exe',
    'xhciuas',
    'xhciuas.inf',
    'xhciuas.sys',
    'xhciwiz',
    'xhciwiz.exe',
    'xhciwz64.exe',
}


def run_guard(root):
    with (root / GUARD_FILE).open("rb") as f:
        src = f.read().decode("ascii")
    # Skip comments and character constants before collecting C string literals.
    tokens = re.finditer(r'/\*.*?\*/|//[^\r\n]*|"(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)*\'',
                         src, re.DOTALL)
    lits = {m[0][1:-1].replace("\\\\", "\\").lower()
            for m in tokens if m[0].startswith('"')}
    fails = []
    for n in sorted(GUARD_NAMES - GUARD_NOT_READ.keys()):
        if not any(n == l or n in l or (l.endswith("_") and n.startswith(l)) for l in lits):
            fails.append("%s: the expected guard-name inventory names %r, which the guard's table does not read and "
                         "GUARD_NOT_READ does not list" % (GUARD_FILE, n))
    for n in sorted(GUARD_NOT_READ.keys() - GUARD_NAMES):
        fails.append("GUARD_NOT_READ lists %r, which the expected guard-name inventory does not contain" % n)
    for f in fails:
        print("FAIL " + f)
    print("guard table: %d expected names, %d read by %s, %d listed as not read; %d differences"
          % (len(GUARD_NAMES), len(GUARD_NAMES) - len(GUARD_NOT_READ), GUARD_FILE, len(GUARD_NOT_READ), len(fails)))
    return 1 if fails else 0


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Check the installer guard against the expected guard-name inventory.")
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    raise SystemExit(run_guard(parser.parse_args().root))
