"""Exercise the NT 3.1/3.5 registry export on a Windows host."""
import argparse
from pathlib import Path
import subprocess
import sys
import uuid
import winreg

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "winwdm-usbd"))
from oldinf import parse_regfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", type=Path)
    exe = parser.parse_args().exe.resolve()
    token = uuid.uuid4().hex
    leaf = "RdcUsbRegdump31Test-" + token
    key = "Software\\" + leaf
    root = "HKEY_CURRENT_USER\\" + key
    outfile = exe.parent / ("regdmp31 " + token + ".reg")
    absent = outfile.with_suffix(".missing")
    name = 'Text "with\\escapes"'
    text = 'C:\\Example "quoted" folder'
    multi = ["one", "two \u00e9"]
    binary = bytes(range(40))
    expand = r"%SystemRoot%\winwdm"
    hkcu = winreg.HKEY_CURRENT_USER

    try:
        with winreg.CreateKey(hkcu, key) as handle:
            for valname, kind, value in (
                (name, winreg.REG_SZ, text),
                ("", winreg.REG_SZ, "default"),
                ("Number", winreg.REG_DWORD, 0x89ABCDEF),
                ("Expand", winreg.REG_EXPAND_SZ, expand),
                ("Multi", winreg.REG_MULTI_SZ, multi),
                ("Bytes", winreg.REG_BINARY, binary),
                ("Other", winreg.REG_NONE, b"\x01\x02"),
            ):
                winreg.SetValueEx(handle, valname, 0, kind, value)
            with winreg.CreateKey(handle, r"Child\Grandchild") as child:
                winreg.SetValueEx(child, "Enabled", 0, winreg.REG_DWORD, 1)

        subprocess.run([str(exe), root.lower(), str(outfile)], check=True)
        raw = outfile.read_bytes()
        exported = raw.decode("mbcs")
        header, blank, section = exported.split("\r\n", 3)[:3]
        assert (header, blank) == ("REGEDIT4", ""), raw
        assert section.upper() == "[" + root.upper() + "]", raw
        assert section.endswith("\\" + leaf + "]"), raw
        assert b',\\\r\n  ' in raw, raw
        assert b'"Other"=hex(0):01,02\r\n' in raw, raw
        assert b'"Enabled"=dword:00000001\r\n' in raw, raw
        assert "\r\n\r\n" + section[:-1] + "\\Child\\Grandchild]\r\n" in exported, raw
        actual = parse_regfile(exported)
        assert actual == {
            root.upper(): {
                name: ("sz", text),
                "@": ("sz", "default"),
                "Number": ("dword", 0x89ABCDEF),
                "Expand": ("expand", expand),
                "Multi": ("multi", multi),
                "Bytes": ("binary", binary),
            },
            root.upper() + "\\CHILD": {},
            root.upper() + "\\CHILD\\GRANDCHILD": {"Enabled": ("dword", 1)},
        }, actual
        result = subprocess.run([str(exe), root + "\\Missing", str(absent)])
        assert result.returncode == 1 and not absent.exists(), result
    finally:
        for suffix in (r"\Child\Grandchild", r"\Child", ""):
            try:
                winreg.DeleteKey(hkcu, key + suffix)
            except FileNotFoundError:
                pass
        outfile.unlink(missing_ok=True)
        absent.unlink(missing_ok=True)
    print("PASS REGEDIT4 registry round trip and missing-key exit")


if __name__ == "__main__":
    main()
