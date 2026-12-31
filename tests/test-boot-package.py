"""Host fixtures for the release BOOT boundary and Setup media."""

from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile


ROOT = Path(__file__).resolve().parents[1]
BOOT = runpy.run_path(str(ROOT / "scripts/boot-package.py"))
WORK = Path(sys.argv.pop(1))
POWERSHELL = sys.argv.pop(1)
X86 = ROOT / "src/wdm/txtsetup.oem"
X64 = ROOT / "src/wdm/txtsetup-amd64.oem"
NT = ROOT / "src/ntboot/txtsetup.oem"
BOOT_README = ROOT / "src/bootconv/README.TXT"
USING = ROOT / "docs/using"


def find_makecat(*, root=ROOT, wdk=None, cwd=None, env=None):
    def ps_path(path):
        return "'" + str(path).replace("'", "''") + "'"

    module = ps_path(ROOT / "scripts/common.psm1")
    command = (
        "$ErrorActionPreference = 'Stop'; "
        "[Console]::OutputEncoding = [System.Text.Encoding]::UTF8; "
        f"Import-Module -Name {module}; Get-Wdk71MakeCat -Root {ps_path(root)}"
    )
    if wdk is not None:
        command += f" -Wdk {ps_path(wdk)}"
    result = subprocess.run(
        [POWERSHELL, "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command", command],
        encoding="utf-8", capture_output=True, cwd=cwd, env=env,
    )
    path = result.stdout.rstrip("\r\n")
    if result.returncode:
        detail = result.stderr.strip() or f"PowerShell exit {result.returncode}"
        raise RuntimeError(detail)
    if not path:
        raise RuntimeError("the resolver returned no path")
    return Path(path)


def pe(arch="x86", subsystem=1, marker=b"", imports=None, resources=None, version=None):
    # The fixtures never load these images. A single raw section holds
    # the import table, resource directory and other data these checks read.
    opt = 0x98
    x64 = arch == "amd64"
    opt_size = 240 if x64 else 224
    data = bytearray(8192)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 60, 0x80)
    struct.pack_into("<4sHHIIIHH", data, 0x80, b"PE\0\0", 0x8664 if x64 else 0x14c, 1,
                     0, 0, 0, opt_size, 0x22 if x64 else 0x102)
    struct.pack_into("<H", data, opt, 0x20b if x64 else 0x10b)
    struct.pack_into("<II", data, opt + 8, 7680, 0)
    struct.pack_into("<II", data, opt + 32, 4096, 512)
    struct.pack_into("<HH", data, opt + 40, 4, 0)
    struct.pack_into("<HH", data, opt + 48, 4, 0)
    struct.pack_into("<II", data, opt + 56, 0x3000, 512)
    struct.pack_into("<H", data, opt + 68, subsystem)
    count = opt + (108 if x64 else 92)
    struct.pack_into("<I", data, count, 16)
    table = opt + opt_size
    struct.pack_into("<8sIIII12xI", data, table, b".rsrc" if resources else b".rdata",
                     7680, 0x1000, 7680, 512, 0x48000040 if resources else 0x40000040)
    data[7800:7800 + len(marker)] = marker
    if imports:
        struct.pack_into("<II", data, count + 12, 0x1000, 40)
        struct.pack_into("<IIIII", data, 512, 0x1070, 0, 0, 0x1040, 0x1070)
        data[576:589] = b"ntoskrnl.exe\0"
        struct.pack_into("<Q" if x64 else "<I", data, 624, 0x1090)
        name = imports.encode("ascii") + b"\0"
        data[658:658 + len(name)] = name
    if resources or version:
        struct.pack_into("<II", data, count + 20, 0x1200, 6144)
    if resources:
        base = 1024
        struct.pack_into("<HHII", data, base + 12, 0, 1, 10, 0x80000020)
        struct.pack_into("<HH", data, base + 44, len(resources), 0)
        for index, (name, payload) in enumerate(resources.items()):
            off = 128 + index * 64
            struct.pack_into("<II", data, base + 48 + index * 8,
                             0x80000000 | off, 0x80000000 | (off + 32))
            raw = name.encode("utf-16-le")
            struct.pack_into("<H", data, base + off, len(name))
            data[base + off + 2:base + off + 2 + len(raw)] = raw
            struct.pack_into("<HHII", data, base + off + 44, 0, 1, 1033, 640 + index * 16)
            address = 1024 + index * 640
            struct.pack_into("<II", data, base + 640 + index * 16, 0x1200 + address, len(payload))
            data[base + address:base + address + len(payload)] = payload
    if version:
        struct.pack_into("<IIII", data, 1030, 0xfeef04bd, 0x10000, version, 0)
    return data


def ps(script, *args, accept=True, driverver_date=None, cwd=None):
    # Package fixtures pass their own inputs, including cases with no inputs.
    env = os.environ.copy()
    env.pop("RDCU_BOOT_INPUTS", None)
    env.pop("RDCU_DRIVERVER_DATE", None)
    if driverver_date is not None:
        env["RDCU_DRIVERVER_DATE"] = driverver_date
    result = subprocess.run([POWERSHELL, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                             str(ROOT / "scripts" / script), *map(str, args)],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=env, cwd=cwd)
    if accept != (result.returncode == 0):
        raise AssertionError(result.stdout)
    if not accept:
        # PowerShell can wrap diagnostics at a path-dependent column.
        return " ".join(result.stdout.split())
    return result.stdout


def boot_cli(*args):
    return subprocess.run([sys.executable, "-I", str(ROOT / "scripts/boot-package.py"),
                           *map(str, args)], capture_output=True, text=True)


class GuestPackage(unittest.TestCase):
    def prepare(self, root, installer, flavour="release"):
        script = root / "tests/guests/installer/make_pkg.py"
        script.parent.mkdir(parents=True)
        shutil.copyfile(ROOT / script.relative_to(root), script)
        source = root / "src/installer"
        source.mkdir(parents=True)
        (source / "rdcu_inst_parts.c").write_bytes(b"#define INST_CARRIES_UAS 0\r\n")
        for name in ("INSTALL.BAT", "README.TXT"):
            shutil.copyfile(ROOT / "src/installer" / name, source / name)
        out = root / "out"
        cls = root / "class"
        for folder, names in (
            (out / "wdm/x86" / flavour, "rdcuxhci.inf rdcuxhci.sys rdcuhlpr.sys"),
            (out / installer / "x86", "SETUP.EXE RDCUINST.EXE RDCUWIZ.EXE RDCUSCR.EXE RDCUFIN.EXE"),
            (out / installer / "win16", "RDCUDI.EXE"),
            (out / installer / "amd64", "RDCUIN64.EXE RDCUWZ64.EXE RDCUSC64.EXE RDCUFN64.EXE"),
            (out / "class/uac1", "rdcuuac1.inf rdcuuac1.sys README.TXT"),
            (cls / "src/class/inf", "rdcuflp9.inf rdcuflpm.inf rdcuprnm.inf rdcuptpm.inf "
             "rdcuflpn.inf rdcucdc.inf rdcurnds.inf"),
            (cls / "src/manufacturer/inf", "rdcucdcm.inf"),
        ):
            folder.mkdir(parents=True)
            for name in names.split():
                (folder / name).write_bytes(b"fixture\r\n")
        return script, out, cls

    def test_full_guest_installer_text(self):
        with BOOT["private_dir"](WORK) as root:
            script, out, cls = self.prepare(root, "installer")
            package = root / "pkg"
            result = subprocess.run([sys.executable, "-I", str(script), "--out", str(out),
                                     "--to", str(package), "--class", str(cls)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            readme = (package / "tools/rdcuinst/README.TXT").read_bytes()
            batch = (package / "INSTALL.BAT").read_bytes()
            self.assertNotIn(b"@SCOPE:", readme + batch)
            self.assertIn(b"On Windows 95", readme)
            self.assertIn(b"nt31", batch)
            self.assertIn(b"F6 floppy", batch)
            self.assertNotIn(b"Windows 98 First Edition", readme)

    def test_scoped_guest_installer_text(self):
        with BOOT["private_dir"](WORK) as root:
            script, out, cls = self.prepare(root, "installer-98-up", flavour="qemu")
            staged = out / "pkg/qemu"
            texts = {
                "INSTALL.BAT": b"@echo off\r\nrem staged 98-up launcher\r\n",
                "tools/rdcuinst/README.TXT": b"Staged 98-up installer readme.\r\n",
            }
            for rel, data in texts.items():
                path = staged / rel
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)

            command = [sys.executable, "-I", str(script), "--out", str(out),
                       "--class", str(cls), "--flavour", "qemu", "--release-scope", "98-up"]
            package = root / "pkg"
            result = subprocess.run([*command, "--to", str(package)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            for rel, data in texts.items():
                self.assertEqual((package / rel).read_bytes(), data)

            for rel, data in texts.items():
                with self.subTest(missing=rel):
                    path = staged / rel
                    path.unlink()
                    missing_package = root / "missing-pkg"
                    result = subprocess.run([*command, "--to", str(missing_package)],
                                            capture_output=True, text=True)
                    path.write_bytes(data)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(f"not found: {path}", result.stderr)
                    self.assertFalse(missing_package.exists())


class InstallerBuild(unittest.TestCase):
    def test_relative_output_is_resolved_from_root(self):
        with BOOT["private_dir"](WORK) as work:
            root = work / "tree"
            core = work / "core"
            for folder in ("installer", "tree", "include", "bootconv", "wdm"):
                (root / "src" / folder).mkdir(parents=True)
            for folder in ("xhci", "include", "usb4"):
                (core / "src" / folder).mkdir(parents=True)
            for rel in ("include/rdcutypes.h", "usb4/cm_status.h",
                        "usb4/cm_oscs.c", "usb4/cm_oscs.h"):
                (core / "src" / rel).write_bytes(b"/* fixture */\r\n")
            template = b"OEM fixture\r\n"
            (root / "src/wdm/txtsetup.oem").write_bytes(template)
            package_table = "src/installer/rdcu_inst_core.c"
            shutil.copyfile(ROOT / package_table, root / package_table)

            # Stage the inputs with no selected program for this architecture.
            output = "custom installer"
            result = subprocess.run(
                [POWERSHELL, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                 str(ROOT / "scripts/build-installer.ps1"), "-Root", str(root),
                 "-CoreDir", str(core), "-ReleaseScope", "98-up", "-Arch", "x86",
                 "-Programs", "RDCUDI.EXE", "-Out", output],
                cwd=work, capture_output=True, text=True,
            )
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual((root / output / "stage/wdm/txtsetup.oem").read_bytes(), template)
            self.assertFalse((work / output).exists())


class CmLayout(unittest.TestCase):
    """Roadmap task 18.10: the connection manager and Thunderbolt networking
    of 95/ and nt3-4/ across earlier releases and the current layout."""

    def test_cm_layout(self):
        v = runpy.run_path(str(ROOT / "scripts/verify-downloads.py"))
        check, cm, net = v["check_cm_layout"], v["CM_OLDER"], v["NET_OLDER"]
        cm_old, net_old = v["CM_EARLIER"], v["NET_EARLIER"]
        base = {f"{family}/{name}" for family in ("95", "nt3-4") for name in v["OLDER_BASE"]}
        native = {"98-me/cm/rdcucm.sys"}
        native_net = native | {"98-me/cm/tbnet/rdcunet.sys"}
        check(base, True)
        check(base | cm, True)
        check(base | cm | net, True, hosted_net=True)
        check(base | cm_old | net_old, False, hosted_net=True)
        check(base | cm_old | net_old, None, hosted_net=True)
        check(base | cm_old | net_old | native_net, None, older=True, hosted_net=True)
        check(base | cm | net, None, hosted_net=True)
        check(base | native, True)
        check(base | cm | native_net, True, older=True)
        with self.assertRaisesRegex(ValueError, "Unexpected connection manager or networking files"):
            check(base | cm | net | native_net, True, older=True)
        check(base | cm | net | native_net, True, older=True, hosted_net=True)
        # The PCI port filter alone is no connection manager (carried on its own).
        check(base | {"98-me/cm/rdcupfw.vxd", "nt-x86/cm/rdcupfw.sys"}, True, older=True)
        for names, folder, message in (
            (base | cm | {"95/rdcucm.sys"}, True, "earlier places"),
            (base | cm | {"usbdrv/network/nt3-4/rdcunetw.inf"}, True, "earlier places"),
            (base | (cm - {"nt3-4/cm/rdcucmf.inx"}), True, "Incomplete connection manager"),
            (base | cm | (net - {"95/cm/tbnet/rdcunet.sys"}), True, "Incomplete Thunderbolt networking"),
            (base | net, True, "without the connection manager"),
            (base | cm | {"95/cm/extra.sys"}, True, "Unexpected"),
            (base | cm | {"95/cm/rdcucmf.inx"}, True, "Unexpected"),
            (base | cm | {"95/spare/rdcucmw.inf"}, True, "Unexpected"),
            (base | cm | net | {"nt3-4/spare/rdcunet.sys"}, True, "Unexpected"),
            (base | cm_old | net_old | {"95/spare/rdcunetw.inf"}, None, "Unexpected"),
            (base | cm, False, "earlier download"),
            (base | cm | cm_old, None, "Both layouts"),
            (base | net_old, None, "without the connection manager"),
            (base | (cm_old - {"95/rdcucmw.inf"}), None, "Incomplete connection manager"),
            (base | cm_old | (net_old - {"usbdrv/network/nt3-4/rdcunet.sys"}), None,
             "Incomplete Thunderbolt networking"),
            (base | cm_old | {"95/rdcucmf.inx"}, None, "Unexpected"),
            (base | native, True, "not whole for 95"),
            (base | native, None, "not whole for 95"),
            (base | cm | native_net, True, "Thunderbolt networking is carried"),
            (base | cm_old | native_net, None, "Thunderbolt networking is carried"),
            (native_net, True, "Incomplete Windows 95 and NT 3.1 to 4.0 base"),
            (base | cm | (native - {"98-me/cm/rdcucm.sys"}) | {"98-me/cm/rdcucm.inf", "nt-x86/cm/tbnet/rdcunet.inf"},
             True, "Thunderbolt networking is carried"),
            (base | {"nt-x64/cm/rdcucmf.inx"}, True, "connection manager is carried"),
            (base | {"nt-x64/cm/rdcucm.cat"}, True, "connection manager is carried"),
            ((base - {"nt3-4/rdcuehci.sys"}) | cm, True, "Incomplete Windows 95 and NT 3.1 to 4.0 base"),
        ):
            with self.subTest(message=message, names=sorted(names - base)):
                with self.assertRaisesRegex(ValueError, message):
                    check(names, folder, older=True, hosted_net=True)

    def test_native_older_network_pairs(self):
        v = runpy.run_path(str(ROOT / "scripts/verify-downloads.py"))
        check, cm = v["check_cm_layout"], v["CM_OLDER"]
        pairs = v["NATIVE_NET_OLDER"]
        check(cm | set().union(*pairs), True)
        for pair in pairs:
            check(cm | pair, True)
            with self.assertRaisesRegex(ValueError, "Incomplete native Thunderbolt networking pair"):
                check(cm | {min(pair)}, True)
            with self.assertRaisesRegex(ValueError, "without the connection manager"):
                check(pair, True)
            with self.assertRaisesRegex(ValueError, "Unexpected"):
                check(cm | pair | v["NET_OLDER"], True)

    def test_storage_layout(self):
        # Design record 0072, section 2.5 (task 18.7): the storage set of 95/
        # and nt3-4/ in the family folders from 0.1.6.0 on, in
        # usbdrv/storage/<95|nt3-4>/ in 0.1.5.0 (check_storage_layout).
        v = runpy.run_path(str(ROOT / "scripts/verify-downloads.py"))
        check = v["check_storage_layout"]
        new95, new34 = v["STORAGE_OLDER"]
        old95, old34 = v["STORAGE_EARLIER"]
        other = {"95/rdcuxhci.sys", "98-me/rdcumsc.sys", "usbdrv/storage/98-me/rdcumsc.sys"}
        check(other, True)
        check(other | new95 | new34, True)
        check(other | new95 | new34, None)
        check(other | old95 | old34, False)
        check(other | old95 | old34, None)
        for names, folder, message in (
            (other | (new95 - {"95/rdcumsio.pdr"}) | new34, True, "Incomplete storage set"),
            (other | new95 | (new34 - {"nt3-4/rdcumsc.sys"}), True, "Incomplete storage set"),
            (other | new95 | new34 | {"nt3-4/rdcumsiw.inf"}, True, "Unexpected storage files"),
            (other | {"95/backup/" + n.split("/")[-1] for n in new95}, True, "Unexpected storage files"),
            (other | new95 | new34 | {"usbdrv/storage/95/rdcumsc.sys"}, True, "earlier places"),
            (other | new95 | new34, False, "earlier download"),
            (other | {"backup/" + n for n in new95} | new34, True, "Unexpected storage files"),
            (other | {"backup/95/rdcumscw.inf"} | old95 | old34, None, "Both layouts"),
            (other | new95 | new34 | {"backup/rdcumscw.inf"}, True, "Unexpected storage files"),
            (other | new95 | new34 | {"95/RDCUMSIW.INF"}, True, "Unexpected storage files"),
            (other | old95 | old34 | {"backup/95/rdcumscw.inf"}, False, "earlier download"),
            (other | new95 | old34, None, "Both layouts"),
            (other | (old95 - {"usbdrv/storage/95/rdcumsiw.inf"}), None, "Incomplete storage set"),
            (other | old95 | old34 | {"usbdrv/storage/95/extra.sys"}, None, "Unexpected storage files"),
        ):
            with self.subTest(message=message, names=sorted(names - other)):
                with self.assertRaisesRegex(ValueError, message):
                    check(names, folder)

    def test_cli_scope_reaches_the_layout_check(self):
        # The command line's scope, not the module default, decides whether
        # the 95 and nt3-4 sets are required (a full or noboot release).
        v = runpy.run_path(str(ROOT / "scripts/verify-downloads.py"))
        main = v["main"]
        seen = []

        def stub(*args, **kw):
            seen.append(kw)
            raise RuntimeError("stop")

        main.__globals__["extract"] = stub
        with BOOT["private_dir"](WORK) as root:
            for scope, version, want in (("full", None, True), ("noboot", None, True),
                                         ("98-up", None, False), ("noboot", "0.1.5.0", True),
                                         ("full", "0.1.4.0", False)):
                out = root / ("out-" + scope + str(version))
                out.mkdir()
                argv = ["verify-downloads.py", str(out), str(root / ("dest-" + scope + str(version))),
                        "--release-scope", scope] + (["--version", version] if version else
                                                     ["--build-version", "0.1.9.0"])
                with patch.object(sys, "argv", argv), self.assertRaises(RuntimeError):
                    main()
                self.assertEqual(seen[-1]["older"], want, (scope, version))


class Structure(unittest.TestCase):
    def test_preflight_requires_nonempty_inf_source(self):
        with BOOT["private_dir"](WORK) as root:
            inputs = root / "inputs"
            for rel in (*BOOT["INPUTS"], "WDMHOST.SYS", "OWN.JSON", BOOT["W9X_INF"]):
                path = inputs / rel
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(b"input fixture\r\n")
            source = root / BOOT["W9X_INF_SOURCE"]
            with self.assertRaisesRegex(ValueError, "missing BOOT INF source"):
                BOOT["preflight"](inputs, root)
            source.parent.mkdir(parents=True)
            source.touch()
            with self.assertRaisesRegex(ValueError, "missing BOOT INF source"):
                BOOT["preflight"](inputs, root)
            shutil.copyfile(ROOT / BOOT["W9X_INF_SOURCE"], source)
            BOOT["preflight"](inputs, root)

    def test_missing_cli_options_and_bad_own_pins(self):
        result = boot_cli("media", "--boot", WORK, "--family", "X86")
        self.assertEqual(result.returncode, 2, result.stderr)
        self.assertIn("media requires --root", result.stderr)
        for command in ("images", "inventory"):
            with self.subTest(command=command):
                result = boot_cli(command)
                self.assertEqual(result.returncode, 2, result.stderr)
                self.assertIn(f"{command} requires --boot", result.stderr)
                result = boot_cli(command, "--boot", WORK)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertIn("missing or linked Setup folder", result.stderr)
                self.assertIn("SETUP-NT", result.stderr)
        with BOOT["private_dir"](WORK) as root:
            pins = root / "src/wdm"
            pins.mkdir(parents=True)
            (pins / "core.commit").write_bytes(b"# no commit\r\n")
            with self.assertRaisesRegex(ValueError, "core.commit: expected one full commit"):
                BOOT["own_check"](root, root / "OWN.JSON", root)

    def test_own_builder_manifest(self):
        with BOOT["private_dir"](WORK) as root:
            pins = root / "src/wdm"
            pins.mkdir(parents=True)
            core, classes = "1" * 40, "2" * 40
            for name, pin in (("core", core), ("class", classes)):
                (pins / (name + ".commit")).write_bytes(f"# pinned input\r\n\r\n{pin}\r\n".encode("ascii"))
            (root / "RDCUMSBV.VXD").write_bytes(b"Own fixture")
            harness = root / "own-manifest.ps1"
            BOOT["write_text"](harness, r"""param($Builder, $Root, $Core, $Class)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$tokens = $null
$errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile(
    $Builder, [ref]$tokens, [ref]$errors)
if ($errors) { throw ($errors -join " ") }
foreach ($name in @("Fail", "Check-Checkout")) {
    $definition = $ast.Find({
        param($node)
        $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name
    }, $false)
    . ([scriptblock]::Create($definition.Extent.Text))
}
function git {
    $global:LASTEXITCODE = 0
    if ($args[0] -eq "-C" -and $args[2] -eq "rev-parse") {
        if ($args[1] -eq "core") { return $Core }
        if ($args[1] -eq "class") { return $Class }
    }
    if ($args[0] -ne "--no-optional-locks" -or $args[3] -ne "status") {
        throw "unexpected git command: $args"
    }
}
$Dir = $Root
$vxd = Join-Path $Dir "RDCUMSBV.VXD"
$CoreDir = "core"
$ClassDir = "class"
$explicitCore = $explicitClass = $false
$corePaths = $classPaths = @("src")
$corePin = Check-Checkout $CoreDir "src/wdm/core.commit" "-CoreDir" $explicitCore $corePaths
$classPin = Check-Checkout $ClassDir "src/wdm/class.commit" "-ClassDir" $explicitClass $classPaths
$manifestWriter = $ast.EndBlock.Statements | Where-Object {
    $_ -is [System.Management.Automation.Language.IfStatementAst] -and $_.Extent.Text.Contains('"OWN.JSON"')
}
$sha = (Get-FileHash -Algorithm SHA256 -LiteralPath $vxd).Hash.ToLowerInvariant()
. ([scriptblock]::Create($manifestWriter.Extent.Text))
""")
            ps(harness, ROOT / "scripts/build-msbv-own.ps1", root, core, classes)
            with patch.dict(BOOT["own_check"].__globals__, vxd_check=lambda path: None):
                BOOT["own_check"](root, root / "OWN.JSON", root)

    def test_own_builder_name_tables(self):
        def name(text, ordinal):
            return bytes([len(text)]) + text + struct.pack("<H", ordinal)

        module = name(b"RDCUMSBV", 0)
        description = name(b"X", 0)
        ddb = name(b"_RDCUMSBV_DDB", 1)
        end = b"\0"
        cases = (
            ("valid", module + end, description + ddb + end, None),
            ("resident DDB", module + ddb + end, description + end, "missing LE name terminator"),
            ("extra name", module + end, description + ddb + name(b"Y", 2) + end,
             "missing LE name terminator"),
            ("missing terminator", module + end, description + ddb, "missing LE name terminator"),
        )
        with BOOT["private_dir"](WORK) as root:
            harness = root / "own-names.ps1"
            BOOT["write_text"](harness, r"""param($Builder, $Image)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$tokens = $null
$errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile(
    $Builder, [ref]$tokens, [ref]$errors)
if ($errors) { throw ($errors -join " ") }
$definition = $ast.Find({
    param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
    $node.Name -eq "Check-OwnNameTables"
}, $false)
. ([scriptblock]::Create($definition.Extent.Text))
Check-OwnNameTables ([IO.File]::ReadAllBytes($Image)) 64 "RDCUMSBV"
""")
            for label, resident, nonresident, error in cases:
                with self.subTest(label=label):
                    image = bytearray(256)
                    entry = 0x90 + len(resident)
                    struct.pack_into("<II", image, 64 + 0x58, 0x90, entry)
                    struct.pack_into("<II", image, 64 + 0x88, 236, len(nonresident))
                    image[208:208 + len(resident)] = resident
                    image[236:236 + len(nonresident)] = nonresident
                    fixture = root / "RDCUMSBV.VXD"
                    fixture.write_bytes(image)
                    result = ps(harness, ROOT / "scripts/build-msbv-own.ps1", fixture,
                                accept=error is None)
                    if error:
                        self.assertIn(error, result)

    def test_standalone_missing_setup_files(self):
        with BOOT["private_dir"](WORK) as root:
            result = ps("make-nt-setup-disk.ps1", "-Package", root, "-Out", root / "disk", accept=False)
            self.assertIn(r"output folder of scripts\build-ntboot.ps1", result)
            result = ps("make-f6-floppy.ps1", "-Package", root, "-Out", root / "disk.img", accept=False)
            self.assertIn("give a prepared Setup folder", result)

    def test_inventory(self):
        with BOOT["private_dir"](WORK) as base:
            for family in BOOT["NT_SETUP"]:
                folder = base / "SETUP-NT" / family
                folder.mkdir(parents=True)
                for name in BOOT["media_names"](family):
                    (folder / name).touch()
            want = BOOT["inventory"](base)
            self.assertEqual(len(want), 63)
            self.assertEqual(len([n for n in want if n.endswith(".IMG")]), 10)
            for name in want:
                path = base / name
                path.parent.mkdir(exist_ok=True, parents=True)
                path.touch()
            BOOT["exact_tree"](base, want)
            for extra in ("BOOT-TOO-LONG.TXT", "RDCUDISK.SYS", "USBD.SY_", "PRIVATE.PFX", "EXTRA"):
                (base / extra).touch()
                with self.assertRaises(ValueError, msg=extra):
                    BOOT["exact_tree"](base, want)
                (base / extra).unlink()
            with patch("os.walk", return_value=[(base, [], ["README.TXT", "readme.txt"])]):
                with self.assertRaisesRegex(ValueError, "case collision"):
                    BOOT["exact_tree"](base, want)
            (base / "CONVERT/RDCUBOOT.EXE").unlink()
            with self.assertRaisesRegex(ValueError, "CONVERT/RDCUBOOT.EXE"):
                BOOT["exact_tree"](base, want)
            with self.assertRaisesRegex(ValueError, "missing BOOT input"):
                BOOT["preflight"](base, ROOT)

    def test_98_up_inventory_and_cut_refusals(self):
        with BOOT["private_dir"](WORK) as base:
            for command in ("inventory", "images"):
                result = boot_cli(command, "--release-scope", "98-up")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stdout, "")
            for scope in ("full", "98-up"):
                with self.subTest(scope=scope):
                    result = boot_cli("inventory", "--boot", base,
                                      "--release-scope", scope, "--frontends", base)
                    self.assertEqual(result.returncode, 2)
                    self.assertIn("--frontends is no longer supported", result.stderr)
            for family, template in (("nt-x86", X86), ("nt-x64", X64)):
                folder = base / family
                folder.mkdir()
                shutil.copyfile(template, folder / "txtsetup.oem")
                (folder / "rdcuxhci.sys").write_bytes(b"driver")
                inf = b"[Version]\r\n"
                if family == "nt-x64":
                    inf += b"CatalogFile.NTamd64=rdcuxhci.cat\r\n"
                    (folder / "rdcuxhci.cat").write_bytes(b"fixture catalog")
                    (folder / "rdcutest.cer").write_bytes(b"fixture certificate")
                (folder / "rdcuxhci.inf").write_bytes(inf)
            (base / "nt-x86/rdcuhlpr.sys").write_bytes(b"helper")
            for script in ("boot-package.py", "check-ntboot.py", "check-f6-oem.py"):
                args = [sys.executable, "-I", str(ROOT / "scripts" / script)]
                if script == "boot-package.py":
                    args.append("check")
                args.extend(("--release-scope", "98-up", "--package", str(base)))
                result = subprocess.run(args, capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                if script != "boot-package.py":
                    with self.subTest(script=script, option="--self-test"):
                        result = subprocess.run(args + ["--self-test"], capture_output=True, text=True)
                        self.assertEqual(result.returncode, 2)
                        self.assertIn("--self-test cannot be combined", result.stderr)
                for rel in ("BOOT", "tools/rdcuboot.exe", "setup-nt/x86/txtsetup.oem", "RDCUXP.IMG"):
                    with self.subTest(script=script, payload=rel):
                        leak = base / rel
                        if rel == "BOOT":
                            leak.mkdir()
                        else:
                            leak.parent.mkdir(parents=True, exist_ok=True)
                            leak.touch()
                        result = subprocess.run(args, capture_output=True, text=True)
                        self.assertNotEqual(result.returncode, 0)
                        self.assertIn(rel.split("/")[0] if rel.startswith("setup-nt/") else rel,
                                      result.stdout + result.stderr)
                        if leak.is_dir():
                            leak.rmdir()
                        else:
                            leak.unlink()
                            if leak.parent != base:
                                leak.parent.rmdir()
                            if rel.startswith("setup-nt/"):
                                (base / "setup-nt").rmdir()

            scripts = ROOT / "scripts"
            verifier = runpy.run_path(str(scripts / "verify-downloads.py"))
            rule = re.compile((scripts / "release-scope-deny.txt").read_text().strip(), re.I)
            fixtures = (
                ("rdc-usb-windows-0.1.1.0.zip", "98-me/W98FE/driver.sys"),
                ("rdc-usb-windows-0.1.1.0.zip", "BOOT/CONVERT/NT/RDCUBOOT.TAG"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/SOURCES.TXT"),
                ("rdc-usb-windows-0.1.1.0.zip", "winwdm/rdcuxhci.inf"),
                ("rdc-usb-windows-0.1.1.0.zip", "95/rdcuxhci.inf"),
                ("rdc-usb-windows-0.1.1.0.zip", "nt3-4/rdcuxhci.inf"),
                ("rdc-usb-windows-0.1.1.0.zip", "USBDRV/storage/95/rdcumsc.sys"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/NT3.5/driver.inf"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/W95/driver.inf"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/WPA/reader.txt"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/WDM120/driver.sys"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/WKNDIS.SYS"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/SETUP.EXE"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/IMAGES/RDCU2K.IMG"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/W9X/RDCUMSBV.VXD"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/SETUP-NT/TXTSETUP.OEM"),
                ("rdc-usb-windows-0.1.1.0.zip", "tools/RDCUBOOT64.EXE"),
            )
            for archive, name in fixtures:
                with self.subTest(name=name):
                    with zipfile.ZipFile(base / archive, "w") as z:
                        z.writestr(name, b"legacy")
                    with self.assertRaisesRegex(ValueError, "Legacy payload under 98-up"):
                        verifier["extract"](base / archive, base / "new",
                                            deny=rule)
                    (base / archive).unlink()
            scoped_leaks = (
                ("tools/W9X/RDCUMSBV.VXD", b"legacy"),
                ("tools/RDCUMSBV.INF", b"legacy"),
                ("tools/amd64/RDCUBOOT64.EXE", b"legacy"),
                ("tools/SETUP.EXE", b"legacy"),
                ("backup/rdcumsiw.inf", b"legacy"),
                ("SETUP.EXE", b"MZ\0\\BOOT\\W9X\\SETUP.EXE\0"),
            )
            for name, data in scoped_leaks:
                with self.subTest(name=name):
                    path = base / name
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_bytes(data)
                    with self.assertRaisesRegex(ValueError, "Legacy payload under 98-up"):
                        verifier["check_scoped_tree"](base)
                    path.unlink()
                    for parent in path.parents:
                        if parent == base:
                            break
                        parent.rmdir()
                    archive = base / "rdc-usb-windows-0.1.1.0.zip"
                    with zipfile.ZipFile(archive, "w") as z:
                        z.writestr(name, data)
                    with self.assertRaisesRegex(ValueError, "Legacy payload under 98-up"):
                        verifier["extract"](archive, base / "new", deny=rule)
                    archive.unlink()

            (base / "RDCUBOOT.EXE").touch()
            with self.assertRaisesRegex(ValueError, "Legacy payload under 98-up"):
                verifier["check_tree"](base, {}, rule)

    def test_98_up_complete_downloads(self):
        def manifest(files):
            return "".join(f"{hashlib.sha256(data).hexdigest()}  {name}\r\n"
                           for name, data in sorted(files.items())).encode("ascii")

        def archive(path, files):
            with zipfile.ZipFile(path, "w") as out:
                for name, data in files.items():
                    out.writestr(name, data)
                out.writestr("SHA256.TXT", manifest(files))

        native = {
            "SETUP.EXE", "INSTALL.BAT", "98-me/rdcuehci.sys", "nt-x86/rdcuehci.sys",
            "98-me/rdcumsc.sys", "98-me/rdcuas.sys", "USBDRV/printer/98-me/rdcuprnm.inf",
            "nt-x86/rdcuas.sys", "USBDRV/cdc/nt-x86/rdcucdc.inf", "USBDRV/cdc/nt-x64/rdcucdc.inf",
            "98-me/rdcuxhci.sys", "98-me/rdcuxhci.inf", "98-me/rdcumsio.pdr",
            "98-me/fe/rdcuxhci.inf",
            "98-me/rdcuasio.pdr", "nt-x86/rdcuxhci.sys", "nt-x86/rdcuxhci.inf",
            "nt-x86/rdcuhlpr.sys", "nt-x64/rdcuxhci.sys", "nt-x64/rdcuxhci.inf",
            "nt-x64/rdcuas.sys", "nt-x86/rdcuflpn.inf", "nt-x64/rdcuflpn.inf",
            "98-me/rdcuas.inf", "98-me/rdcuasio.inf", "nt-x86/rdcuas.inf",
            "nt-x64/rdcuas.inf", "nt-x64/rdcuas.cat",
        }
        native.update(f"tools/rdcuinst/{name}.exe" for name in
                      ("rdcuinst", "rdcudi", "rdcuwiz", "rdcuscr", "rdcufin",
                       "rdcuin64", "rdcuwz64", "rdcusc64", "rdcufn64"))
        native.update(f"tools/rdcutree/{name}" for name in
                      ("RDCUTR32.EXE", "RDCUTR64.EXE", "README.TXT"))
        base_files = {name: name.encode("ascii") for name in native}
        with BOOT["private_dir"](WORK) as root:
            base = root / "rdcu-release.zip"
            ordinary = {**base_files, "nt-x86/txtsetup.oem": X86.read_bytes(),
                        "nt-x64/txtsetup.oem": X64.read_bytes()}
            images = root / "f6/release"
            images.mkdir(parents=True)
            version = "0.1.9.0"
            pack = runpy.run_path(str(ROOT / "scripts/repack-release.py"))
            for family, name in pack["f6_image_names"](version).items():
                payload = {name.split("/")[1]: data for name, data in ordinary.items()
                           if name.startswith(family + "/")
                           and name.split("/")[1] in ("txtsetup.oem", "rdcuxhci.sys",
                                                       "rdcuxhci.inf", "rdcuhlpr.sys")}
                image = images / name
                image.write_bytes(BOOT["f6"].fixture_floppy(payload))
                BOOT["f6"].hash_path(image).write_bytes(BOOT["f6"].image_manifest(image))
            archive(base, ordinary)
            verifier = ROOT / "scripts/verify-downloads.py"

            def verify(destination, *, build=True):
                version_args = ["--build-version", version, "--allow-unsigned"] if build else []
                downloads = root if build else root / "published-downloads"
                return subprocess.run([sys.executable, "-I", str(verifier), str(downloads),
                                       str(root / destination), "--release-scope", "98-up", *version_args],
                                      capture_output=True, text=True)

            result = verify("valid")
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("payload files verified", result.stdout)
            extracted = root / "valid" / "base"
            self.assertFalse((extracted / "BOOT").exists())
            self.assertEqual((extracted / "SETUP.EXE").read_bytes(), base_files["SETUP.EXE"])
            archive(base, dict(ordinary, **{"BOOT/IMAGES/RDCU2003.IMG": b"leak"}))
            result = verify("leaked")
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("Legacy payload under 98-up", result.stderr)
            for name, message in (
                ("SETUP.EXE", "Incomplete release base"),
                ("tools/rdcuinst/rdcudi.exe", "Incomplete 98-up base"),
                ("tools/rdcutree/RDCUTR32.EXE", "tools/rdcutree/rdcutr32.exe"),
                ("tools/rdcutree/RDCUTR64.EXE", "tools/rdcutree/rdcutr64.exe"),
                ("tools/rdcutree/README.TXT", "tools/rdcutree/readme.txt"),
            ):
                with self.subTest(name=name):
                    archive(base, {key: val for key, val in ordinary.items() if key != name})
                    result = verify("missing-" + Path(name).stem)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(message, result.stderr)

            base_files.update({name: b"fixture" for name in ("readme.txt", "LICENSE", "LICENSE-docs.md")})
            # The published 0.1.1.0 download has the UAS set under USBDRV/uas/.
            uas_family = runpy.run_path(str(verifier))["UAS_FAMILY"]
            base_files = {("USBDRV/uas/" + name if name.lower() in uas_family else name): data
                          for name, data in base_files.items()}
            published_downloads = root / "published-downloads"
            published_downloads.mkdir()
            published_base = published_downloads / "rdc-usb-windows-0.1.1.0.zip"
            archive(published_base, base_files)
            result = verify("published", build=False)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("payload files verified", result.stdout)
            self.assertEqual((root / "published/base/SHA256.TXT").read_bytes(),
                             manifest(base_files))

            extract = runpy.run_path(str(verifier))["extract"]
            without_tree = {name: data for name, data in base_files.items()
                            if not name.startswith("tools/rdcutree/")}
            for name in ("rdc-usb-windows-0.1.0.0.zip", "rdc-usb-windows-0.1.1.0.zip",
                         "another-name.zip"):
                with self.subTest(published_base=name):
                    candidate = root / name
                    archive(candidate, without_tree | {"BOOT/README.TXT": b"fixture"})
                    with self.assertRaisesRegex(ValueError, "tools/rdcutree/"):
                        extract(candidate, root / (name + "-out"), published=True, uas_family=False)
                    archive(candidate, base_files | {"BOOT/README.TXT": b"fixture"})
                    extract(candidate, root / (name + "-out"), published=True, uas_family=False)

    def test_oems(self):
        make, check = BOOT["make_oem"], BOOT["check_f6_oem"]
        ready, full, x64 = make(X86, "X86"), make(X86, "X86", True), make(X64, "X64")
        self.assertIn("scsi = RDCUXHCI", ready)
        self.assertNotIn("d2", ready)
        self.assertEqual(full.count("catalog = d1, rdcuxhci.cat"), 2)
        self.assertIn("scsi = RDCUXW2K", full)
        for text, family, local, old, new in (
            (ready, "X86", False, "scsi = RDCUXHCI", "scsi = RDCUXW2K"),
            (ready, "X86", False, "[disks]", "[disks]\nd2 = another disk"),
            (ready, "X86", False, "catalog = d1, rdcuxhci.cat\n", ""),
            (x64, "X64", False, "catalog = d1, rdcuxhci.cat", "catalog = d2, rdcuxhci.cat"),
            (full, "X86", True, "driver = d2, usbstor.sys, usbstor\n", ""),
            (full, "X86", True, "catalog = d1, rdcuxhci.cat", "catalog = d1, rdcuxhci.cat\n"
             "catalog = d1, rdcuxhci.cat"),
        ):
            with self.subTest(family=family, old=old, new=new):
                with self.assertRaises(ValueError):
                    check(text.replace(old, new), family, local)
        with self.assertRaises(ValueError):
            BOOT["inf_catalog"]("[Version]\nCatalogFile.NTamd64=RDCUXHCI.CAT")

    def test_documented_media_and_setup_labels(self):
        labels = set()
        for oem in (X86, X64):
            scsi = oem.read_text(encoding="ascii").split("[scsi]", 1)[1]
            labels.update(re.findall(r'^RDCUX(?:HCI|W2K)\s*=\s*"([^"]+)"', scsi, re.M))
        self.assertEqual(len(labels), 3)
        families = BOOT["FAMILIES"]
        media = [(family, image) for family, images in families.items() for image in images]
        image_names = {image for _, image in media}
        guide_media = media
        for path in (BOOT_README, USING / "boot-usb.md", USING / "integration.md"):
            with self.subTest(document=path.name):
                doc = path.read_text(encoding="ascii")
                self.assertEqual(set(re.findall(r"RDC USB 3 Controller \([^\n)]+\)", doc)),
                                 labels)
                self.assertLessEqual(set(re.findall(r"\b\w+\.IMG\b", doc)), image_names)
                self.assertLessEqual(set(re.findall(r"BOOT\\SETUP-NT\\(\w+)", doc)),
                                     families.keys())
                if path.name != "integration.md":
                    rows = re.findall(r"(NT\d+X?|X86|X64)`?\s+(?:\|\s+`)?(RDCU\w+\.IMG)", doc)
                    if path == BOOT_README:
                        self.assertCountEqual(rows, media)
                    else:
                        # Require every supported guide row exactly once.
                        self.assertCountEqual(rows, guide_media)

    def test_packaged_readme_documents_installer_media_creation(self):
        for path in (BOOT_README, BOOT_README.with_name("README-98UP.TXT")):
            with self.subTest(document=path.name):
                doc = path.read_text(encoding="ascii")
                self.assertIn("Extract the release download, including SHA256.TXT.", doc)
        doc = BOOT_README.read_text(encoding="ascii")
        section = doc.split("Creating a Setup driver disk", 1)[1]
        section = section.split("Preparing an installed Windows", 1)[0]
        instructions = " ".join(section.split())
        self.assertIn("Boot from USB", instructions)
        self.assertIn("Create a Setup driver disk", instructions)
        self.assertIn("/boot:disk", instructions)
        self.assertNotIn("installer has no Boot from USB", instructions)

    def test_documented_converter_switches_and_exits(self):
        doc = (USING / "install-unattended.md").read_text(encoding="ascii")
        direct = doc.split("### Direct converter", 1)[1].split("### Boot exits", 1)[0]
        windows = (ROOT / "src/bootconv/rdcuboot.c").read_text(encoding="ascii")
        parser = windows.split("static int parse(", 1)[1].split("static int sourceRoot(", 1)[0]
        self.assertEqual(set(re.findall(r"/[a-z][a-z0-9]*", direct)),
                         set(re.findall(r'eq\(arg, "(/\w+)"\)', parser)))
        header = (ROOT / "src/bootconv/rdcubcp.h").read_text(encoding="ascii")
        exits = re.search(r"enum\s*\{\s*(RDCUB_OK\b[^}]+)\}", header)[1]
        meanings = {
            "RDCUB_OK": r"Preview.*restore.*no change",
            "RDCUB_SYNTAX": r"Invalid syntax",
            "RDCUB_ROLLED_BACK": r"rollback completed",
            "RDCUB_RESTART": r"Restart",
            "RDCUB_DECLINED": r"Consent declined",
            "RDCUB_REFUSED": r"refusal",
            "RDCUB_RECOVERY": r"Recovery incomplete",
        }
        rows = re.findall(r"^\| (\d+) \| ([^|]+) \|$", doc, re.M)
        self.assertEqual(list(map(int, (code for code, _ in rows))), list(range(len(meanings))))
        for enum, (_, meaning) in zip(exits.replace("\n", "").split(","), rows, strict=True):
            self.assertRegex(meaning, meanings[enum.strip()])

    def test_documented_boot_registry_literals(self):
        doc = (USING / "settings-ntboot.md").read_text(encoding="ascii")
        planner = (ROOT / "src/bootconv/rdcubcp.c").read_text(encoding="ascii")
        adapter = (ROOT / "src/bootconv/rdcubio.c").read_text(encoding="ascii")
        hosted = doc.split("## Native NT 3.1 to 4.0", 1)[1].split("## Native 2000", 1)[0]
        old_plan = planner.split("static int oldNtPlan(", 1)[1].split("static int cddbPlan(", 1)[0]
        names = re.findall(r'dword\(b, set, "[^"]+", "(\w+)", (\w+)\)', old_plan)
        self.assertTrue(names)
        for name, value in names:
            if not value.isdecimal():
                value = re.search(rf"^#define {value}\s+(\d+)u?\b", planner, re.M)[1]
            row = next(line for line in hosted.splitlines() if f"`{name}=" in line)
            self.assertIn(f"`{name}={value}`", row)
            self.assertIn("DWORD", row)

        native_plan = planner.split("static int nativeService(", 1)[1].split("static int rowValid(", 1)[0]
        for name, value in re.findall(r'dword\(b, set, key, "(Type|Start)", (\d+)\)', native_plan):
            self.assertRegex(doc, rf"`{name}={value}`[^.]*\bDWORDs?\b")
        self.assertIn('textValue(b, 0, RDCUB_MSBV_KEY, "StaticVxD", RDCUB_SZ, "RDCUMSBV.VXD")', planner)
        self.assertRegex(doc, r"`StaticVxD` \(the string `RDCUMSBV\.VXD`\)")
        start = re.search(r'start = number\(RDCUB_BINARY, (\d+)\);', planner)[1]
        size = re.search(r's\.Size = type == RDCUB_BINARY \? (\d+) : \d+;', planner)[1]
        self.assertIn('value(b, 0, RDCUB_MSBV_KEY, "Start", &start)', planner)
        self.assertRegex(doc, rf"`Start`\s+\(a binary value of {size} bytes?, set to {start}\)")
        self.assertRegex(adapter, r'RegSetValueExA\(key, "Record", 0, REG_BINARY,')
        self.assertRegex(doc, r'`Record` value\n\(`REG_BINARY`\)')

    def test_w9x_refusal_drafts_match_bit_order(self):
        front = (ROOT / "src/bootconv/rdcuboot.c").read_text(encoding="ascii")
        table = re.search(r"if \(!o->Restore && w->W9xMissing\) \{\s*"
                          r"static const struct \{[^}]+\} missing\[\] = \{(.*?)\};",
                          front, re.S)
        self.assertIsNotNone(table, "Windows 9x refusal table is missing")
        row = re.compile(r'\{\s*(RDCUB9X_\w+),\s*"([^"\\\n]*)"\s*\},')
        self.assertEqual(row.sub("", table[1]).strip(), "", "Unexpected Windows 9x refusal row")
        entries = row.findall(table[1])
        self.assertTrue(entries, "Windows 9x refusal table is empty")

        header = (ROOT / "src/bootconv/rdcubwin.h").read_text(encoding="ascii")
        flags = re.findall(r"\b(RDCUB9X_\w+)\s*(?:=\s*([^,}]+))?(?=[,}])", header)
        self.assertCountEqual([name for name, _ in flags], [name for name, _ in entries])
        bits = dict(flags)
        self.assertEqual([(name, bits[name].strip()) for name, _ in entries],
                         [(name, str(1 << i)) for i, (name, _) in enumerate(entries)])

        path = ROOT / "scripts/arrival-installer/drafts.json"
        drafts = json.loads(path.read_text(encoding="ascii"))["drafts"]
        self.assertEqual([message for _, message in entries],
                         [d["text"] for d in drafts if d["set"] == "11.37"
                          and d["where"] == "src/bootconv/rdcuboot.c execute (Windows 9x refusal table)"])

    def test_w9x_inf_matches_static_vxd_registration(self):
        planner = (ROOT / "src/bootconv/rdcubcp.c").read_text(encoding="ascii")
        plan = planner.split("static int w9xPlan(", 1)[1]
        header = (ROOT / "src/bootconv/rdcubcp.h").read_text(encoding="ascii")
        key = re.search(r'^#define RDCUB_MSBV_KEY "([^"]+)"$', header, re.M)[1].replace(r"\\", "\\")
        static_vxd = re.search(r'textValue\(b, 0, RDCUB_MSBV_KEY, "StaticVxD", RDCUB_SZ, "([^"]+)"\)', plan)[1]
        self.assertIn('value(b, 0, RDCUB_MSBV_KEY, "Start", &start)', plan)
        start = int(re.search(r'start = number\(RDCUB_BINARY, (\d+)\);', plan)[1])
        size = int(re.search(r's\.Size = type == RDCUB_BINARY \? (\d+) : \d+;', planner)[1])

        installer = (ROOT / "src/installer/rdcu_inst_eng.c").read_text(encoding="ascii")
        pfw = installer.split("static int pfw_key_write(void)\n{", 1)[1].split("\n}", 1)[0]
        self.assertRegex(pfw, rf'BYTE zero = {start};')
        self.assertRegex(pfw, r'RegSetValueExA\(k, "StaticVxD", 0, REG_SZ,')
        self.assertIn(f'RegSetValueExA(k, "Start", 0, REG_BINARY, &zero, {size})', pfw)

        inf = (ROOT / BOOT["W9X_INF_SOURCE"]).read_text(encoding="ascii")
        self.assertRegex(inf, r'(?m)^\[Msbv\.Settings\]\nCopyFiles=Msbv\.Files\nAddReg=Msbv\.Reg$')
        self.assertNotRegex(inf, r'(?im)^\[DefaultInstall(?:\.[^\]]+)?\]')
        reg = inf.split("[Msbv.Reg]\n", 1)[1].split("[", 1)[0].splitlines()
        binary = ",".join(f"{byte:02x}" for byte in start.to_bytes(size, "little"))
        self.assertEqual([line for line in reg if line], [
            f'HKLM,"{key}",StaticVxD,0,"{static_vxd}"',
            f'HKLM,"{key}",Start,0x00000001,{binary}',
        ])

    def test_nt_order_waits_and_catalog(self):
        oem = NT.read_text(encoding="ascii")
        header = (ROOT / "src/ntboot/rdcukeys.h").read_text(encoding="ascii")
        check = BOOT["nt"].check_oem
        last = "driver = d1, rdcuboot.sys, rdcuboot"
        self.assertEqual(check(oem.replace(last, last + "\ndll = d1, wdmhost.sys"), header), [])
        for family in BOOT["NT"]:
            for changed in (
                oem.replace(last, last + "\ndriver = d1, other.sys, other"),
                oem.replace(last, last + "\ncatalog = d1, rdcuboot.cat"),
                oem.replace("wdmhost.sys, wdmhost", "other.sys, other"),
                oem.replace("REG_DWORD, fa0", "REG_DWORD, fa1"),
                oem.replace("REG_DWORD, 2710", "REG_DWORD, 2711"),
            ):
                with self.subTest(family=family):
                    self.assertTrue(check(changed, header))
            self.assertIn("RDCUBOOT.CAT", BOOT["media_names"](family))
            self.assertNotIn("RDCUDISK.SYS", BOOT["media_names"](family))
            self.assertIn("RDCUDISK.SYS", BOOT["media_names"](family, "local"))


class UasPackage(unittest.TestCase):
    def test_download_rejects_unexpected_uas_even_when_inventory_matches(self):
        with BOOT["private_dir"](WORK) as root:
            header = root / "src/include/rdcu_version.h"
            header.parent.mkdir(parents=True)
            shutil.copyfile(ROOT / header.relative_to(root), header)
            parts = root / "src/installer/rdcu_inst_parts.c"
            parts.parent.mkdir(parents=True)
            parts.write_bytes(b"#define INST_CARRIES_UAS 0\r\n")
            cls = root / "class"
            cls.mkdir()
            git = ["git", "-C", str(cls)]
            subprocess.run(git + ["init", "-q"], check=True)
            subprocess.run(git + ["-c", "user.name=fixture", "-c", "user.email=fixture@invalid",
                                  "commit", "-qm", "fixture", "--allow-empty"], check=True)
            pin = root / "src/wdm/class.commit"
            pin.parent.mkdir()
            pin.write_bytes(subprocess.check_output(git + ["rev-parse", "HEAD"]).strip() + b"\r\n")
            # Loose Git objects are read-only on Windows.
            for obj in (cls / ".git/objects").glob("*/*"):
                if obj.is_file():
                    obj.chmod(0o600)
            args = ("make-packages.ps1", "-Root", root, "-Flavour", "release", "-NoFloppy",
                    "-ClassDir", cls)
            pkg = root / "out/pkg/release"
            rel = "98-me/rdcuxhci.sys"
            (pkg / rel).parent.mkdir(parents=True)
            (pkg / rel).touch()
            for family, template in (("nt-x86", X86), ("nt-x64", X64)):
                folder = pkg / family
                folder.mkdir()
                shutil.copyfile(template, pin.parent / template.name)
                shutil.copyfile(template, folder / "txtsetup.oem")
                (folder / "rdcuxhci.sys").write_bytes(b"driver")
                (folder / "rdcuxhci.inf").write_bytes(b"[Version]\r\n")
            (pkg / "nt-x86/rdcuhlpr.sys").touch()
            ps(*args, "-DownloadsOnly")
            ps(*args, "-CheckDownloads")

            bad = "98-me/rdcuasio.pdr"
            (pkg / bad).parent.mkdir(parents=True, exist_ok=True)
            (pkg / bad).touch()
            dl = root / "out/dl/base/release"
            (dl / bad).parent.mkdir(parents=True, exist_ok=True)
            (dl / bad).touch()
            sums = dl / "SHA256.TXT"
            members = sorted(path.relative_to(dl).as_posix() for path in dl.rglob("*")
                             if path.is_file() and path != sums)
            sums.write_bytes("".join(f"{BOOT['digest'](dl / name)}  {name}\r\n"
                                     for name in members).encode("ascii"))
            archive = root / "out/dl/rdcu-release-partial.zip"
            with zipfile.ZipFile(archive, "w") as z:
                for name in sorted((*members, sums.name)):
                    z.write(dl / name, name)
            error = f"unexpected UAS part file for this installer build: {bad}"
            self.assertIn(error, ps(*args, "-CheckDownloads", accept=False))
            self.assertIn(error, ps(*args, "-DownloadsOnly", accept=False))

    def test_guest_packager_stages_uas_only_for_enabled_installer(self):
        with BOOT["private_dir"](WORK) as root:
            script = ROOT / "tests/guests/installer/make_pkg.py"
            fixture = root / script.relative_to(ROOT)
            fixture.parent.mkdir(parents=True)
            shutil.copyfile(script, fixture)
            source = root / "src/installer"
            source.mkdir(parents=True)
            parts = source / "rdcu_inst_parts.c"
            for name in ("INSTALL.BAT", "README.TXT"):
                shutil.copyfile(ROOT / "src/installer" / name, source / name)
            files = {
                "out/wdm/x86/release": ("rdcuxhci.inf", "rdcuxhci.sys", "rdcuhlpr.sys"),
                "out/installer/x86": ("SETUP.EXE", "RDCUINST.EXE", "RDCUWIZ.EXE", "RDCUSCR.EXE", "RDCUFIN.EXE"),
                "out/installer/amd64": ("RDCUIN64.EXE", "RDCUWZ64.EXE", "RDCUSC64.EXE", "RDCUFN64.EXE"),
                "out/installer/win16": ("RDCUDI.EXE",),
                "out/class/uac1": ("rdcuuac1.inf", "rdcuuac1.sys", "README.TXT"),
                "out/basic/uas": ("rdcuas.inf", "rdcuas.sys", "rdcuasio.inf", "rdcuasio.pdr"),
                "class/src/class/inf": ("rdcuflp9.inf", "rdcuflpm.inf", "rdcuprnm.inf", "rdcuptpm.inf",
                                        "rdcuflpn.inf", "rdcucdc.inf", "rdcurnds.inf"),
                "class/src/manufacturer/inf": ("rdcucdcm.inf",),
                "signed": ("rdcutest.cer",),
                "signed/amd64": ("rdcuxhci.inf", "rdcuxhci.sys", "rdcuxhci.cat",
                                 "rdcuas.inf", "rdcuas.sys", "rdcuas.cat"),
            }
            for folder, names in files.items():
                (root / folder).mkdir(parents=True, exist_ok=True)
                for name in names:
                    (root / folder / name).write_bytes(f"{folder}/{name}".encode("ascii"))

            uas = root / "out/basic/uas"
            expected = {
                "98-me/rdcuas.inf": uas / "rdcuas.inf",
                "98-me/rdcuas.sys": uas / "rdcuas.sys",
                "98-me/rdcuasio.inf": uas / "rdcuasio.inf",
                "98-me/rdcuasio.pdr": uas / "rdcuasio.pdr",
                "nt-x86/rdcuas.inf": uas / "rdcuas.inf",
                "nt-x86/rdcuas.sys": uas / "rdcuas.sys",
            }
            signed = ["--signed", str(root / "signed")]
            for label, carries_uas, options in (("signed", 1, signed),
                                                ("unsigned", 1, ["--uas"]),
                                                ("disabled", 0, signed)):
                with self.subTest(package=label):
                    parts.write_bytes(f"#define INST_CARRIES_UAS {carries_uas}\r\n".encode("ascii"))
                    package = root / f"package-{label}"
                    result = subprocess.run([sys.executable, "-I", str(fixture), "--out", str(root / "out"),
                                             "--to", str(package), "--class", str(root / "class"), *options],
                                            capture_output=True, text=True)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    wanted = expected.copy() if carries_uas else {}
                    if label == "signed":
                        for name in ("rdcuas.inf", "rdcuas.sys", "rdcuas.cat"):
                            wanted[f"nt-x64/{name}"] = root / "signed/amd64" / name
                    actual = {p.relative_to(package).as_posix(): p.read_bytes()
                              for p in package.rglob("rdcuas*") if p.is_file()}
                    self.assertEqual(actual, {rel: src.read_bytes() for rel, src in wanted.items()})

            with self.subTest(package="storage receipt"):
                msc = root / "out/class/msc"
                msc.mkdir()
                cls = root / "class"
                git = ["git", "-C", str(cls)]
                subprocess.run(git + ["init", "-q"], check=True)
                commit = git + ["-c", "user.name=fixture", "-c", "user.email=fixture@invalid",
                                "commit", "-qm", "fixture"]
                subprocess.run(commit + ["--allow-empty"], check=True)
                old_pin = subprocess.check_output(git + ["rev-parse", "HEAD"]).strip().decode("ascii")
                validator = cls / "scripts/msboot-receipt.ps1"
                validator.parent.mkdir()
                validator.write_bytes(b"# fixture")
                subprocess.run(git + ["add", "--", "scripts/msboot-receipt.ps1"], check=True)
                subprocess.run(commit, check=True)
                pin = subprocess.check_output(git + ["rev-parse", "HEAD"]).strip().decode("ascii")
                # Git makes loose objects read-only. The fixture's cleanup
                # needs writable files on Windows.
                for obj in (cls / ".git/objects").glob("*/*"):
                    if obj.is_file():
                        obj.chmod(0o600)
                pin_path = root / "src/wdm/class.commit"
                pin_path.parent.mkdir()
                rows = ["RDCU9XFD 1", "FD " + pin, "BRIDGE 1", "HANDOFF 0"]
                for role, name in enumerate(("rdcumsc.sys", "rdcumsio.pdr", "rdcumsc.inf", "rdcumsio.inf"), 1):
                    data = name.encode("ascii")
                    if role <= 2:
                        data += struct.pack("<8s5I", b"RDCU9XFD", 28, 1, role, 1, 0)
                    (msc / name).write_bytes(data)
                    rows.append(name.upper() + " " + hashlib.sha256(data).hexdigest())
                receipt = msc / "RDCUMSBT.TXT"
                receipt.write_bytes(("\r\n".join(rows) + "\r\n").encode("ascii"))
                ehci = root / "out/ehci/x86/release"
                ehci.mkdir(parents=True)
                for name in ("rdcuehci.sys", "rdcuehci.inf"):
                    (ehci / name).write_bytes(name.encode("ascii"))
                package = root / "package-storage"
                cmd = [sys.executable, "-I", str(fixture), "--out", str(root / "out"), "--to",
                       str(package), "--class", str(root / "class"), "--inst-dir",
                       str(root / "out/installer")]
                pin_path.write_text(old_pin + "\n", encoding="ascii")
                result = subprocess.run(cmd, capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertFalse((package / "98-me/RDCUMSBT.TXT").exists())

                pin_path.write_text(pin + "\n", encoding="ascii")
                validator.unlink()
                package = root / "package-storage-with-receipt"
                cmd[cmd.index("--to") + 1] = str(package)
                result = subprocess.run(cmd, capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr)
                sha_rows = (package / "SHA256.TXT").read_text(encoding="ascii").splitlines()
                for path in msc.iterdir():
                    rel = "98-me/" + path.name
                    self.assertEqual((package / rel).read_bytes(), path.read_bytes())
                    self.assertIn(hashlib.sha256(path.read_bytes()).hexdigest() + "  " + rel,
                                  sha_rows)
                self.assertFalse((package / "nt-x86/RDCUMSBT.TXT").exists())
                saved = receipt.read_bytes()
                rejected = root / "package-storage-rejected"
                cmd[cmd.index("--to") + 1] = str(rejected)
                for data in (saved.replace(pin.encode("ascii"), old_pin.encode("ascii")),
                             saved.replace(b"BRIDGE 1", b"BRIDGE 0"),
                             saved.replace(b"HANDOFF 0", b"HANDOFF 1")):
                    receipt.write_bytes(data)
                    result = subprocess.run(cmd, capture_output=True, text=True)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("receipt differs from the staged storage artifacts", result.stderr)
                    self.assertFalse(rejected.exists())
                with self.subTest(descriptors="SYS and PDR handoff claims disagree"):
                    pdr = msc / "rdcumsio.pdr"
                    original_pdr = pdr.read_bytes()
                    changed_pdr = original_pdr[:-4] + struct.pack("<I", 1)
                    pdr.write_bytes(changed_pdr)
                    # Keep the PDR digest valid so the refusal tests the claims.
                    receipt.write_bytes(saved.replace(
                        hashlib.sha256(original_pdr).hexdigest().encode("ascii"),
                        hashlib.sha256(changed_pdr).hexdigest().encode("ascii")))
                    result = subprocess.run(cmd, capture_output=True, text=True)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("SYS and PDR boot descriptor claims disagree", result.stderr)
                    self.assertFalse(rejected.exists())
                    pdr.write_bytes(original_pdr)
                receipt.unlink()
                result = subprocess.run(cmd, capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("RDCUMSBT.TXT", result.stderr)
                self.assertFalse(rejected.exists())
                receipt.write_bytes(saved)
                (msc / "rdcumsc.inf").write_bytes(b"changed INF\r\n")
                result = subprocess.run(cmd, capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("receipt differs from the staged storage artifacts", result.stderr)
                self.assertFalse(rejected.exists())

    def test_guest_packager_rejects_requested_uas(self):
        with BOOT["private_dir"](WORK) as root:
            script = ROOT / "tests/guests/installer/make_pkg.py"
            parts = root / "src/installer/rdcu_inst_parts.c"
            parts.parent.mkdir(parents=True)
            parts.write_bytes(b"#define INST_CARRIES_UAS 0\r\n")
            fixture = root / script.relative_to(ROOT)
            fixture.parent.mkdir(parents=True)
            shutil.copyfile(script, fixture)
            package = root / "package"
            result = subprocess.run([sys.executable, "-I", str(fixture), "--out", str(root / "out"),
                                     "--to", str(package), "--uas"], capture_output=True, text=True)
            self.assertEqual(result.returncode, 2, result.stderr)
            self.assertIn("--uas requires an installer build that carries the UAS part", result.stderr)
            self.assertFalse(package.exists())


class CatalogResolver(unittest.TestCase):
    def test_kit_selection(self):
        with BOOT["private_dir"](WORK) as root:
            caller = root / "caller"
            repo = root / "repo"
            tool = Path("bin/x86/makecat.exe")
            default = repo / "tools/WinDDK71" / tool
            from_env = caller / "kits/env" / tool
            explicit = caller / "kits/explicit" / tool
            for makecat in (default, from_env, explicit):
                makecat.parent.mkdir(parents=True)
                makecat.touch()

            env = os.environ.copy()
            absent = Path("RdcAbsentKit:/missing/WinDDK71") / tool
            for name, kit, wdk, expected in (
                ("default kit", None, None, default),
                ("relative environment kit", "kits/env", None, from_env),
                ("explicit kit takes precedence", "kits/env", "kits/explicit", explicit),
                ("missing drive", str(absent.parents[2]), None, absent),
            ):
                with self.subTest(name=name):
                    if kit is None:
                        env.pop("RDCU_WDK71", None)
                    else:
                        env["RDCU_WDK71"] = kit
                    resolved = find_makecat(root=repo, wdk=wdk, cwd=caller, env=env)
                    self.assertEqual(resolved, expected)


class Package(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = ("RDCU_WDK71" if os.environ.get("RDCU_WDK71")
                  else "default kit; set RDCU_WDK71 to use another kit")
        try:
            cls.makecat = find_makecat()
        except (OSError, RuntimeError, UnicodeError) as exc:
            raise unittest.SkipTest(f"catalog builder lookup failed ({source}): {exc}") from exc
        if not cls.makecat.is_file():
            raise unittest.SkipTest(f"the catalog builder is unavailable at {cls.makecat} ({source})")
        cls.root = cls.enterClassContext(BOOT["private_dir"](WORK))
        cls.inputs = cls.root / "inputs"
        cls.pkg = cls.root / "out/pkg/release"
        cls.boot = cls.root / "out/dl/base/release/BOOT"
        cls.zip = cls.root / "out/dl/rdcu-release.zip"
        for rel in ("scripts/imports", "src/wdm", "src/ntboot", "docs/gap-analysis"):
            (cls.root / rel).mkdir(parents=True)
        for p in (
            BOOT["W9X_INF_SOURCE"], "src/wdm/txtsetup.oem", "src/wdm/txtsetup-amd64.oem", "src/ntboot/rdcukeys.h",
            "docs/gap-analysis/usbnt-exports.csv", "scripts/imports/rdcuboot.sys-x86.allow",
            "scripts/imports/rdcuxhci.sys-x86.allow", "scripts/imports/rdcuxhci.sys-amd64.allow",
            "scripts/imports/rdcuhlpr.sys-x86.allow", "src/wdm/core.commit",
            "scripts/make-packages.ps1", "scripts/make-f6-floppy.ps1", "scripts/driverver.ps1",
            "scripts/common.psm1", "scripts/boot-package.py", "scripts/check-keys.ps1", "scripts/check-98me.ps1",
            "scripts/release-scope-deny.txt", "src/bootconv/README-98UP.TXT",
            "src/installer/rdcu_inst_parts.c",
            "scripts/check-ntboot.py", "scripts/check-f6-oem.py", "scripts/gap/pe.py",
            "scripts/repack-release.py", "scripts/verify-downloads.py", "src/include/rdcu_version.h",
        ):
            (cls.root / p).parent.mkdir(exist_ok=True, parents=True)
            shutil.copyfile(ROOT / p, cls.root / p)
        # This synthetic BOOT fixture invents its function-driver bytes.
        BOOT["write_text"](cls.root / "src/wdm/class.commit", "f" * 40 + "\n")
        hosted = cls.pkg / "nt3-4"
        hosted.mkdir(parents=True)
        nt = BOOT["nt"]
        for name in nt.CARRIED:
            (hosted / name).write_bytes(name.encode("ascii"))
        for _, inf in nt.DRIVERS:
            (hosted / inf).touch()
        for set_name, payload in (("Full", nt.CARRIED), ("Ehci", BOOT["setup_payload"]("NT4")),
                                  ("Xhci", BOOT["setup_payload"]("NT4X"))):
            provider = cls.root / "provider" / set_name
            provider.mkdir(parents=True)
            drivers = "".join(f"K WDMHOST\\Drivers\\{name}\r\n" for name, _ in nt.DRIVERS
                              if name + ".sys" in payload)
            keys = (drivers + "K WDMHOST\r\nD BootQuietMs fa0\r\nD BootWaitMs 2710\r\n").encode("ascii")
            resources = {Path(name).stem.upper(): (hosted / name).read_bytes() for name in payload}
            resources["RDCUKEYS"] = keys
            (provider / "rdcukeys.txt").write_bytes(keys)
            (provider / "rdcuboot.sys").write_bytes(pe(resources=resources))
            shutil.copyfile(NT, provider / "txtsetup.oem")
            (provider / "rdcuboot.tag").write_bytes(b"tag")
        BOOT["write_text"](cls.root / "scripts/build-ntboot.ps1",
                           "param($Winwdm, $Out, $Root, $ProviderSet)\n"
                           'New-Item -Type Directory -Path $Out -Force | Out-Null\n'
                           'Copy-Item -Path (Join-Path $Root "provider\\$ProviderSet\\*") -Destination $Out\n')
        for fam, arch, template in (("nt-x86", "x86", X86), ("nt-x64", "amd64", X64)):
            folder = cls.pkg / fam
            folder.mkdir()
            shutil.copyfile(template, folder / "txtsetup.oem")
            (folder / "rdcuxhci.sys").write_bytes(pe(arch, marker=arch.encode()))
            BOOT["write_text"](folder / "rdcuxhci.inf", "[Version]\nSignature=\"$Windows NT$\"\n"
                                                       "[SourceDisksFiles]\nrdcuxhci.sys=1\n")
        (cls.pkg / "nt-x86/rdcuhlpr.sys").write_bytes(pe(marker=b"helper"))
        (cls.pkg / "98-me").mkdir()
        notice = "; SPDX-License-Identifier: GPL-2.0-or-later\n; Copyright (c) fixture\n"
        for family in ("98-me", "nt-x86", "nt-x64"):
            offer = cls.pkg / family
            offer.mkdir(parents=True, exist_ok=True)
            catalog = "CatalogFile.NTamd64=rdcuas.cat\n" if family == "nt-x64" else ""
            signature = 'Signature="$Chicago$"\n' if family == "98-me" else ""
            BOOT["write_text"](offer / "rdcuas.inf", notice + "[Version]\n" +
                               signature + catalog + "[SourceDisksFiles]\nrdcuas.sys=1\n")
            (offer / "rdcuas.sys").write_bytes(b"rdcuas.sys")
        offer_9x = cls.pkg / "98-me"
        BOOT["write_text"](offer_9x / "rdcuasio.inf", notice + '[Version]\nSignature="$Chicago$"\n'
                           "[SourceDisksFiles]\nrdcuasio.pdr=1\n")
        (offer_9x / "rdcuasio.pdr").write_bytes(b"rdcuasio.pdr")
        for rel, arch in BOOT["FRONTENDS"].items():
            path = cls.inputs / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(pe(arch, 3))
        shutil.copyfile(BOOT_README, cls.inputs / "README.TXT")
        (cls.inputs / "NOTICE.TXT").write_bytes(b"WDMHOST release notice fixture\r\n")
        (cls.inputs / BOOT["W9X_INF"]).write_bytes(b"external INF\r\n")
        image = bytearray(512)
        image[:2] = b"MZ"
        struct.pack_into("<I", image, 60, 128)
        image[128:130] = b"LE"
        image[300:314] = b"_RDCUMSBV_DDB\0"
        image[350:363] = b"unknown edge\0"
        (cls.inputs / "W9X/RDCUMSBV.VXD").write_bytes(image)
        pins = {name: next(line for line in (cls.root / "src/wdm" / (name + ".commit")).read_text().splitlines()
                           if len(line) == 40 and not line.startswith("#")) for name in ("core", "class")}
        own_hash = BOOT["digest"](cls.inputs / "W9X/RDCUMSBV.VXD")
        BOOT["write_text"](cls.inputs / "OWN.JSON", BOOT["json"].dumps(
            {"format": "RDCU-OWN-1", "sha256": own_hash, **pins}))
        host = cls.inputs / "WDMHOST.SYS"
        host.write_bytes(pe(marker=BOOT["nt"].PROVIDER, imports="KeBugCheckEx"))
        commit = "1234567890abcdef" * 2 + "12345678"
        BOOT["write_text"](cls.root / "docs/legal-provenance.md",
                           f"| BOOT WDMHOST | https://example.invalid/rdc-winwdm | `{commit}` | `WDMHOST.SYS` | "
                           f"`{BOOT['digest'](host)}` | `NOTICE.TXT` | `{BOOT['digest'](cls.inputs / 'NOTICE.TXT')}` | "
                           "`GPL-2.0-or-later` |\n")

    def packaging(self, *args, accept=True, flavour="release"):
        # The download writer and release checker must use the same ZIP date.
        return ps(self.root / "scripts/make-packages.ps1", "-Root", self.root, "-Flavour", flavour,
                  "-Wdk", self.makecat.parents[2], *args, accept=accept, driverver_date="11/29/2026")

    @contextmanager
    def release_pin(self):
        pin_path = self.root / "src/wdm/class.commit"
        inventory = self.root / "scripts/class-release-files.sha256"
        old_pin = pin_path.read_bytes()
        old_inventory = inventory.read_bytes() if inventory.is_file() else None
        cert = self.pkg / "USBDRV/rdc-usb-function-drivers.cer"
        cert.parent.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=self.root) as folder:
            repo = Path(folder)
            releases = repo / "releases"
            releases.mkdir()
            for rel in ("LICENSE", "LICENSE-docs.md", "MANIFEST.md", "README.md",
                        "README.TXT", "release-notes.md"):
                (releases / rel).write_bytes(b"fixture omission")
            source = releases / cert.name
            source.write_bytes(b"fixture certificate")
            for args in (("init", "-q"), ("add", "releases"),
                         ("-c", "user.name=fixture", "-c", "user.email=fixture@invalid",
                          "commit", "-qm", "Pin the release fixture")):
                subprocess.run(["git", *args], cwd=repo, check=True)
            pin = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=repo, text=True).strip()
            try:
                BOOT["write_text"](pin_path, pin + "\n")
                BOOT["write_text"](inventory, f"# Fixture release\n# Pin {pin}, releases/MANIFEST.md.\n"
                                   f"{BOOT['digest'](source)}  USBDRV/{cert.name}  {cert.name}\n")
                shutil.copyfile(source, cert)
                yield repo
            finally:
                pin_path.write_bytes(old_pin)
                if old_inventory is None:
                    inventory.unlink(missing_ok=True)
                else:
                    inventory.write_bytes(old_inventory)
                cert.unlink(missing_ok=True)

    def test_98_up_ignores_boot_inputs(self):
        with BOOT["private_dir"](self.root) as work:
            hosted = self.pkg / "nt3-4"
            private = work / "nt3-4"
            hosted.rename(private)
            installer = work / "scoped installer"
            native_inputs = work / "inputs"
            scoped = work / "scoped converter"
            staged = []

            def stage(path, data):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
                staged.append(path)

            try:
                for rel in ("98-me/rdcuxhci.sys", "98-me/rdcuehci.inf",
                            "98-me/rdcuehci.sys", "nt-x86/rdcuehci.inf", "nt-x86/rdcuehci.sys"):
                    stage(self.pkg / rel, b"[Version]\r\nDriverVer=11/29/2026,0.1.1.0\r\n"
                          if rel.endswith(".inf") else b"fixture")
                host_inf = (ROOT / "src/wdm/rdcuxhci.inf").read_bytes()
                host_inf = host_inf.replace(b"@DRIVERVER_DATE@", b"11/29/2026")
                host_inf = host_inf.replace(b"@RDCU_WINDOWS_VERSION@", b"0.1.1.0")
                original_inf = self.pkg / "98-me/rdcuxhci.inf"
                first_edition_inf = self.pkg / "98-me/fe/rdcuxhci.inf"
                stage(original_inf, host_inf)
                stage(first_edition_inf, b"")
                # Stage the generated INF alongside the stamped source in this
                # preassembled fixture. test-checks.ps1 checks the edit itself.
                helper = work / "stage-fe-inf.ps1"
                BOOT["write_text"](helper, r'''
param($Script, $Original, $Variant)
$ErrorActionPreference = "Stop"
$tokens = $null
$errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile($Script, [ref]$tokens, [ref]$errors)
$definition = $ast.Find({param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq "Get-FirstEditionInf"
}, $false)
. ([scriptblock]::Create($definition.Extent.Text))
$firstEditionInf = "98-me/fe/rdcuxhci.inf"
$text = Get-FirstEditionInf ([IO.File]::ReadAllText($Original))
[IO.File]::WriteAllText($Variant, $text, [Text.Encoding]::ASCII)
''')
                ps(helper, self.root / "scripts/make-packages.ps1", original_inf, first_edition_inf)
                silent_list = (ROOT / "src/installer/rdcusil.reg").read_bytes()
                stage(self.root / "src/installer/rdcusil.reg", silent_list)
                for arch, names in (
                    ("x86", ("SETUP", "RDCUINST", "RDCUWIZ", "RDCUSCR", "RDCUFIN")),
                    ("amd64", ("RDCUIN64", "RDCUWZ64", "RDCUSC64", "RDCUFN64")),
                    ("win16", ("RDCUDI",)),
                ):
                    for name in names:
                        data = name.encode("ascii") + b" This system is supported from release 2" + silent_list
                        image = name + ".EXE"
                        stage(installer / arch / image, data)
                        stage(self.pkg / ("SETUP.EXE" if name == "SETUP" else "tools/rdcuinst/" + image),
                              data)
                for name, target, prefix, sections in (
                    ("README.TXT", "tools/rdcuinst/README.TXT", "", ("legacy", "helper")),
                    ("INSTALL.BAT", "INSTALL.BAT", "rem ", ("console", "boot-systems")),
                ):
                    template = "".join(f"{prefix}@SCOPE:{key}:full@\r\nfull\r\n"
                                       f"{prefix}@SCOPE:{key}:98-up@\r\nscoped\r\n"
                                       f"{prefix}@SCOPE:{key}:end@\r\n" for key in sections)
                    stage(self.root / "src/installer" / name, template.encode("ascii"))
                    stage(self.pkg / target, b"scoped\r\n" * len(sections))
                (native_inputs / "W9X").mkdir(parents=True)
                for rel in ("OWN.JSON", "W9X/RDCUMSBV.VXD"):
                    shutil.copyfile(self.inputs / rel, native_inputs / rel)
                for rel in BOOT["FRONTENDS"]:
                    path = scoped / rel
                    path.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(self.inputs / rel, path)
                build = ("-ReleaseScope", "98-up", "-ScopedInstallerOut",
                         installer.relative_to(self.root), "-ScopedBootconvOut",
                         scoped.relative_to(self.root))
                with self.release_pin() as repo:
                    # Even supplied converter outputs stay out of the 98-up ZIP.
                    output = self.packaging(*build, "-BootInputs", native_inputs, "-NoFloppy",
                                            "-CdI386", native_inputs, "-BootSignedX64", native_inputs,
                                            "-DownloadsOnly", "-Release", "-ClassDir", repo)
                    for option in ("-BootInputs", "-NoFloppy", "-CdI386", "-BootSignedX64",
                                   "-ScopedBootconvOut"):
                        self.assertIn(f"{option} is ignored", output)
                    self.assertIn("complete name rdcu-<flavour>.zip", output)
                    with zipfile.ZipFile(self.root / "out/dl/rdcu-release.zip") as archive:
                        self.assertFalse(any(name.upper().startswith(("BOOT/", "WINWDM/", "95/", "NT3-4/"))
                                             for name in archive.namelist()))
                        self.assertNotIn(b"usbui.dll", archive.read("98-me/fe/rdcuxhci.inf").lower())
                    self.assertFalse((self.root / "out/dl/rdcu-release-partial.zip").exists())
                    (native_inputs / "W9X/RDCUMSBV.VXD").write_bytes(b"stale")
                    self.packaging(*build, "-CheckDownloads", "-Release", "-ClassDir", repo)
                self.assertFalse(self.boot.exists())
                self.assertTrue((self.boot.parent / "SETUP.EXE").is_file())
            finally:
                for path in staged:
                    path.unlink()
                private.rename(hosted)

    def test_filtered_provider_refusals(self):
        nt = BOOT["nt"]
        setup = self.boot / "SETUP-NT/NT4"
        hosted = self.pkg / "nt3-4"
        built = self.root / "provider/Ehci"
        image = built / "rdcuboot.sys"
        keys = built / "rdcukeys.txt"
        payload = BOOT["setup_payload"]("NT4")
        allow = (self.root / "scripts/imports/rdcuboot.sys-x86.allow").read_text(encoding="ascii")
        waits = (4000, 10000)

        self.packaging("-DownloadsOnly", "-BootInputs", self.inputs)
        self.assertEqual(nt.check_built(built, hosted, allow, waits, payload), [])
        saved_image, saved_keys = image.read_bytes(), keys.read_bytes()
        setup_image = setup / "RDCUBOOT.SYS"
        resources = nt.resources(nt.pe.Pe(image))
        full = (self.root / "provider/Full/rdcuboot.sys").read_bytes()
        extra_resource = dict(resources, RDCUSER=(hosted / "rdcuser.sys").read_bytes())
        try:
            for name, data in (("full provider", full), ("serial resource", pe(resources=extra_resource))):
                with self.subTest(name=name):
                    setup_image.write_bytes(data)
                    with self.assertRaisesRegex(ValueError, "incorrect Setup provider set"):
                        BOOT["check_boot"](self.boot, self.root, False, self.pkg)
                    image.write_bytes(data)
                    self.assertTrue(any("a resource RDCUSER it should not carry" in fault for fault in
                                        nt.check_built(built, hosted, allow, waits, payload)))
            extra_keys = b"K WDMHOST\\Drivers\\rdcuser\\Parameters\r\n" + saved_keys
            altered = pe(resources=dict(resources, RDCUKEYS=extra_keys))
            keys.write_bytes(extra_keys)
            image.write_bytes(altered)
            self.assertIn("rdcukeys.txt: hosted keys differ from the Setup payload",
                          nt.check_built(built, hosted, allow, waits, payload))

            # Keep the catalog valid so the full check reaches the provider's hosted keys.
            setup_image.write_bytes(altered)
            (setup / "RDCUBOOT.CAT").unlink()
            BOOT["make_catalog"](setup, "NT4", self.makecat)
            with self.assertRaisesRegex(ValueError, "hosted keys differ from the Setup payload"):
                BOOT["check_boot"](self.boot, self.root, False, self.pkg)
        finally:
            image.write_bytes(saved_image)
            keys.write_bytes(saved_keys)
            self.packaging("-DownloadsOnly", "-BootInputs", self.inputs)

    def test_qemu_download_inventory(self):
        package = self.pkg.with_name("qemu")
        shutil.copytree(self.pkg / "nt3-4", package / "nt3-4")
        shutil.copytree(self.pkg / "USBDRV", package / "USBDRV")
        for family in ("98-me", "nt-x86", "nt-x64"):
            shutil.copytree(self.pkg / family, package / family,
                            ignore=shutil.ignore_patterns("SHA256.TXT"))
        provider = self.root / "provider/Xhci/rdcuboot.sys"
        saved = provider.read_bytes()
        try:
            with provider.open("ab") as driver:
                driver.truncate(1474560)
            self.packaging("-DownloadsOnly", "-BootInputs", self.inputs, flavour="qemu")
        finally:
            provider.write_bytes(saved)
        boot = self.boot.parent.parent / "qemu/BOOT"
        status = (boot / BOOT["NT_INVENTORY"]).read_text(encoding="ascii")
        self.assertTrue(status.startswith("NT Setup floppy inventory (qemu)\n"))
        self.assertEqual(status.count("left out: does not fit 1.44 MB"), 3)
        for command in ("images", "inventory"):
            result = boot_cli(command, "--boot", boot)
            self.assertEqual(result.returncode, 0, result.stderr)
            for family in BOOT["NT"]:
                self.assertIn(BOOT["FAMILIES"][family][0], result.stdout)
            for family in BOOT["NT_XHCI"]:
                self.assertNotIn(BOOT["FAMILIES"][family][0], result.stdout)
        self.packaging("-CheckDownloads", flavour="qemu")
        result = boot_cli("check", "--boot", boot, "--root", self.root, "--package", package,
                          "--flavour", "release")
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn("NTSETUP.TXT differs", result.stderr)

    def test_download_media_and_refusals(self):
        build = ("-DownloadsOnly", "-BootInputs", self.inputs)
        self.packaging(*build)
        with zipfile.ZipFile(self.zip) as archive:
            readme = archive.read("BOOT/README.TXT")
            self.assertEqual(readme, BOOT_README.read_bytes() +
                             b"\r\nWDMHOST.SYS release notice\r\n\r\n" +
                             (self.inputs / "NOTICE.TXT").read_bytes())
            self.assertNotIn(b"draft", readme.lower())
            self.assertEqual(archive.read("BOOT/" + BOOT["W9X_INF"]),
                             (ROOT / BOOT["W9X_INF_SOURCE"]).read_bytes())
            names = archive.namelist()
            want = ["BOOT/" + name for name in BOOT["inventory"](self.boot)]
            self.assertEqual([name for name in names if name.startswith("BOOT/")], want)
            self.assertFalse(any(name.endswith(".SY_") or name.endswith("RDCUDISK.SYS") for name in names))
            self.assertTrue(all(archive.read("SHA256.TXT").find(name.encode()) >= 0 for name in want))
            manifest = archive.read("BOOT/CONVERT/SOURCES.TXT").decode("ascii").replace("\r\n", "\n")
            for family in BOOT["NT"]:
                path = "CONVERT/NT/RDCUBOOT.CAT"
                row = f"file RDCUBOOT.CAT {BOOT['digest'](self.boot / path)} BOOT/{path}"
                section = manifest.split(f"[{family}]\n", 1)[1].split("\n[", 1)[0]
                self.assertIn(row, section.splitlines())
        self.packaging("-CheckDownloads")
        for set_name in ("Xhci", "Ehci"):
            provider = self.root / "provider" / set_name / "rdcuboot.sys"
            saved = provider.read_bytes()
            try:
                with provider.open("ab") as driver:
                    driver.truncate(1474560)
                if set_name == "Ehci":
                    self.assertIn("EHCI image needs", self.packaging(*build, accept=False))
                    self.assertFalse(self.zip.exists())
                else:
                    self.packaging(*build)
                    self.packaging("-CheckDownloads")
                    status = self.boot / BOOT["NT_INVENTORY"]
                    self.assertEqual(status.read_text().count("left out: does not fit 1.44 MB"), 3)
                    for family in BOOT["NT_XHCI"]:
                        self.assertFalse((self.boot / "IMAGES" / BOOT["FAMILIES"][family][0]).exists())
                    saved_status = status.read_bytes()
                    status.write_bytes(saved_status.replace(b"left out: does not fit 1.44 MB", b"present"))
                    with self.assertRaisesRegex(ValueError, "NTSETUP.TXT differs"):
                        BOOT["check_boot"](self.boot, self.root, False, self.pkg)
            finally:
                provider.write_bytes(saved)
        self.packaging(*build)
        boot_inf = self.boot / BOOT["W9X_INF"]
        saved = boot_inf.read_bytes()
        try:
            shutil.copyfile(self.inputs / BOOT["W9X_INF"], boot_inf)
            with self.assertRaisesRegex(ValueError, "W9X: BOOT INF differs from its source"):
                BOOT["check_boot"](self.boot, self.root, False, self.pkg)
        finally:
            boot_inf.write_bytes(saved)
        sources = self.boot / "CONVERT/SOURCES.TXT"
        saved = sources.read_bytes()
        try:
            sources.write_bytes(b"".join(line for line in saved.splitlines(keepends=True)
                                         if b"BOOT/CONVERT/NT/RDCUBOOT.CAT" not in line))
            with self.assertRaisesRegex(ValueError, "SOURCES.TXT differs"):
                BOOT["check_boot"](self.boot, self.root, False, self.pkg)
        finally:
            sources.write_bytes(saved)
        ordinary_cat = self.pkg / "nt-x64/rdcuxhci.cat"
        shutil.copyfile(self.boot / "SETUP-NT/X64/RDCUXHCI.CAT", ordinary_cat)
        self.assertIn("BOOT catalog in ordinary staging", self.packaging(*build, accept=False))
        ordinary_cat.unlink()
        self.packaging(*build)
        all_images = {path.name: BOOT["digest"](path) for path in (self.boot / "IMAGES").iterdir()}
        self.packaging(*build)
        self.assertEqual(all_images, {path.name: BOOT["digest"](path) for path in (self.boot / "IMAGES").iterdir()})

        x86 = self.boot / "SETUP-NT/X86"
        ready = self.boot / "IMAGES/RDCU2K.IMG"
        damaged = self.root / "bad.img"
        data = bytearray(ready.read_bytes())
        data[16896] ^= 1
        damaged.write_bytes(data)
        with self.assertRaisesRegex(ValueError, "FAT12 bytes differ"):
            BOOT["fat_check"](damaged, x86, BOOT["media_names"]("X86"))
        inf = x86 / "RDCUXHCI.INF"
        saved = inf.read_bytes()
        inf.write_bytes(saved + b"; extra")
        with self.assertRaisesRegex(ValueError, "membership"):
            BOOT["check_catalog"](x86, "X86")
        inf.write_bytes(saved)
        with self.assertRaisesRegex(ValueError, "signing state"):
            BOOT["check_catalog"](x86, "X86", signed=True)
        missing_cat = x86 / "RDCUXHCI.CAT"
        saved = missing_cat.read_bytes()
        missing_cat.unlink()
        self.assertIn("RDCUXHCI.CAT", ps("make-f6-floppy.ps1", "-Root", self.root,
                                         "-Package", x86, "-BootFamily", "X86",
                                         "-Out", self.root / "missing.img", accept=False))
        missing_cat.write_bytes(saved)
        bad_pe = self.root / "RDCUXHCI.SYS"
        bad_pe.write_bytes(pe("amd64"))
        with self.assertRaisesRegex(ValueError, "architecture"):
            BOOT["imports"](bad_pe, self.root, "x86", True)
        bad_pe.write_bytes(pe(imports="UnexpectedImport"))
        with self.assertRaisesRegex(ValueError, "imports outside"):
            BOOT["imports"](bad_pe, self.root, "x86", True)
        allow = self.root / "scripts/imports/rdcuxhci.sys-x86.allow"
        text = allow.read_text(encoding="ascii")
        BOOT["write_text"](allow, text + "ntoskrnl.exe!KeBugCheckEx all\n")
        bad_pe.write_bytes(pe(imports="KeBugCheckEx"))
        BOOT["imports"](bad_pe, self.root, "x86", True)
        bad_pe.write_bytes(pe(imports="kebugcheckex"))
        with self.assertRaisesRegex(ValueError, "imports outside"):
            BOOT["imports"](bad_pe, self.root, "x86", True)
        BOOT["write_text"](allow, text)
        ordinary = self.pkg / "nt3-4/rdcuxhci.sys"
        saved = ordinary.read_bytes()
        ordinary.write_bytes(b"stale")
        self.assertIn("is not the bytes of its file", self.packaging(*build, accept=False))
        self.assertFalse(self.zip.exists())
        ordinary.write_bytes(saved)

        builder = self.root / "scripts/make-f6-floppy.ps1"
        saved = builder.read_bytes()
        try:
            source = builder.read_text(encoding="ascii")
            anchor = 'if ($BootSigned -and $BootFamily -ne "X64")'
            self.assertEqual(source.count(anchor), 1)
            BOOT["write_text"](builder, source.replace(
                anchor, 'if ($BootFamily -eq "NT31") { Fail "NT catalog fixture mismatch" }\n' + anchor))
            output = self.packaging(*build, accept=False)
            self.assertIn("BOOT NT31 image failed (1): ERROR: NT catalog fixture mismatch", output)
            self.assertNotIn("folder-copy route", output)
        finally:
            builder.write_bytes(saved)
        self.packaging(*build)
        cd = self.local_media()
        with patch.dict(os.environ, RDCU_WDK71=str(self.makecat.parents[2])):
            ps(self.root / "scripts/make-packages.ps1", "-Root", self.root, "-Flavour", "release",
               *build, "-CdI386", cd)
        self.assertTrue((self.root / "out/local/f6/release/RDCUX86.IMG").is_file())
        with zipfile.ZipFile(self.zip) as archive:
            self.assertFalse(any(name.endswith(".SY_") or name.endswith("RDCUDISK.SYS")
                                 for name in archive.namelist()))
        own = self.inputs / "W9X/RDCUMSBV.VXD"
        saved = own.read_bytes()
        own.write_bytes(b"probe fixture")
        self.assertIn("Own build manifest", self.packaging(*build, accept=False))
        self.assertFalse(self.zip.exists())
        own.write_bytes(saved)
        probe = self.root / "RDCUMSBV.VXD"
        probe.write_bytes(saved.replace(b"unknown edge\0", bytes(13)))
        with self.assertRaisesRegex(ValueError, "lacks the Windows Own body"):
            BOOT["vxd_check"](probe)
        bad_host = self.root / "WDMHOST.SYS"
        bad_host.write_bytes((self.inputs / "WDMHOST.SYS").read_bytes() + b"changed")
        with self.assertRaisesRegex(ValueError, "differs from its pinned release"):
            BOOT["host_check"](bad_host, self.root)
        installer = self.root / "src/installer/rdcu_inst_core.c"
        installer.parent.mkdir(exist_ok=True)
        BOOT["write_text"](installer, 'const INST_PKG_FILE instPkgFiles[] = {\n'
                           '    { "txtsetup.oem", { NULL, "txtsetup.oem", NULL } },\n};\n')
        self.assertIn("instPkgFiles holds boot-only path", self.packaging(*build, accept=False))
        installer.unlink()
        alias = self.pkg / "rdcu-f6-x64.img"
        alias.touch()
        self.assertIn("boot-only path", self.packaging(*build, accept=False))
        alias.unlink()
        key = self.pkg / "PRIVATE.PFX"
        key.touch()
        self.assertIn("private-key check failed", self.packaging(*build, accept=False))
        self.assertFalse(self.zip.exists())
        key.unlink()
        self.zip.touch()
        self.assertIn("does not match the function-driver release inventory pin",
                      self.packaging("-DownloadsOnly", "-NoFloppy", "-Release", accept=False))
        self.assertFalse(self.zip.exists())
        with self.release_pin() as repo:
            self.zip.touch()
            self.assertIn("complete release base zip",
                          self.packaging("-DownloadsOnly", "-NoFloppy", "-Release",
                                         "-ClassDir", repo, accept=False))
            self.assertFalse(self.zip.exists())
        self.assertIn("requires -BootInputs", self.packaging("-DownloadsOnly", accept=False))
        self.zip.touch()
        self.packaging("-DownloadsOnly", "-NoFloppy")
        self.assertFalse(self.zip.exists())
        self.assertTrue(self.zip.with_name("rdcu-release-partial.zip").is_file())

    def test_pinned_notice(self):
        notice = self.inputs / "NOTICE.TXT"
        saved = notice.read_bytes()
        try:
            notice.unlink()
            result = boot_cli("preflight", "--root", self.root, "--inputs", self.inputs)
            self.assertIn("BOOT: missing or linked WDMHOST release notice: NOTICE.TXT", result.stderr)
            notice.write_bytes(b"changed")
            result = boot_cli("preflight", "--root", self.root, "--inputs", self.inputs)
            self.assertIn("BOOT: changed WDMHOST release notice: NOTICE.TXT", result.stderr)
        finally:
            notice.write_bytes(saved)
        with patch.object(Path, "read_bytes", side_effect=PermissionError):
            with self.assertRaisesRegex(ValueError, "unreadable WDMHOST release notice: NOTICE.TXT"):
                # WDMHOST is checked separately before reading the notice.
                with patch.dict(BOOT["release_notice"].__globals__, {"host_check": lambda *_: ("NOTICE.TXT", "")}):
                    BOOT["release_notice"](self.inputs, self.root)

    def simulate_signing(self, signer, image, ready):
        # Run the actual catalog builder and output checks. Stand in for
        # the key store and SignTool's writes on the synthetic files.
        tools = signer.parent
        (tools / "signed-image.fixture").write_bytes(image)
        BOOT["write_text"](tools / "sign-fixture.py", """from hashlib import sha256
from pathlib import Path
import sys
import tempfile

path = Path(sys.argv[1])
fixture = Path(__file__).parent
if path.suffix.lower() == ".sys":
    path.write_bytes((fixture / "signed-image.fixture").read_bytes())
else:
    with (fixture / "signed-catalog.fixture").open("a", encoding="ascii") as signed:
        signed.write(sha256(path.read_bytes()).hexdigest() + chr(10))
""")
        script = signer.read_text(encoding="ascii")
        original = "& $signtool sign /q /s My /sha1 $thumb /fd sha1 $Path"
        self.assertEqual(script.count(original), 1)
        python = sys.executable.replace("'", "''")
        BOOT["write_text"](signer, script.replace(
            original, f"& '{python}' -I (Join-Path $PSScriptRoot 'sign-fixture.py') $Path"))
        wrapper = tools / "sign-wrapper.ps1"
        BOOT["write_text"](wrapper, """param($Package, $Wdk, $Pfx, $PasswordFile, [switch]$BootX64)
$fixtureCert = [pscustomobject]@{ Thumbprint = ('0' * 40); HasPrivateKey = $true; Subject = 'CN=fixture' }
function Get-PfxData { param($FilePath, $Password) @{ EndEntityCertificates = @($fixtureCert); OtherCertificates = @() } }
function Import-PfxCertificate { param($FilePath, $CertStoreLocation, $Password) $fixtureCert }
function Get-AuthenticodeSignature { param($LiteralPath) @{ SignerCertificate = $fixtureCert } }
function Export-Certificate { param($Cert, $FilePath, $Type) [IO.File]::WriteAllBytes($FilePath, [byte[]]@(0)) }
& (Join-Path $PSScriptRoot 'sign-test.ps1') @PSBoundParameters
exit $LASTEXITCODE
""")
        with BOOT["private_dir"](WORK) as outside:
            key = outside / "invalid.fixture"
            password = outside / "password.fixture"
            key.write_bytes(b"not a key")
            password.write_bytes(b"fixture\n")
            args = ("-Wdk", self.makecat.parents[2], "-Pfx", key, "-PasswordFile", password)
            ps(wrapper, *args, "-Package", ready, "-BootX64")
            self.assertFalse((ready / "rdcutest.cer").exists())
            alias = self.pkg / "rdcu-f6-x64.img"
            alias.write_bytes(b"stale image")
            try:
                output = ps(wrapper, *args, "-Package", self.pkg.name + "\\",
                            cwd=self.pkg.parent)
                self.assertIn(r"nt-x64\rdcuas.sys", output)
                self.assertNotIn(r"USBDRV\uas", output)
                self.assertTrue((self.pkg / "nt-x64/rdcuas.cat").is_file())
                self.assertFalse((self.pkg / "USBDRV/uas").exists())
                self.assertEqual(alias.read_bytes(), b"stale image")
            finally:
                alias.unlink()
                (self.pkg / "nt-x64/rdcutest.cer").unlink(missing_ok=True)

    def test_signed_x64_download(self):
        build = ("-DownloadsOnly", "-BootInputs", self.inputs)
        self.packaging(*build)
        ready = self.root / "signed-ready"
        shutil.copytree(self.boot / "SETUP-NT/X64", ready)
        signer = self.root / "scripts/sign-test.ps1"
        shutil.copyfile(ROOT / "scripts/sign-test.ps1", signer)
        with BOOT["private_dir"](WORK) as outside:
            key = outside / "invalid.fixture"
            password = outside / "password.fixture"
            key.write_bytes(b"not a key")
            password.write_bytes(b"fixture\n")
            sign = (signer, "-Package", ready, "-BootX64",
                    "-Wdk", self.makecat.parents[2], "-Pfx", key, "-PasswordFile", password)
            output = ps(*sign, accept=False).upper()
            self.assertIn("OVER RDCUXHCI.INF, RDCUXHCI.SYS, TXTSETUP.OEM", output)
            self.assertIn("COULD NOT BE OPENED", output)
            (ready / "EXTRA").touch()
            self.assertIn("requires a separate copy", ps(*sign, accept=False))
            (ready / "EXTRA").unlink()

        driver = ready / "RDCUXHCI.SYS"
        ordinary = self.pkg / "nt-x64/rdcuxhci.sys"
        unsigned = ordinary.read_bytes()
        image = bytearray(unsigned)
        struct.pack_into("<II", image, 0x98 + 112 + 8 * 4, len(image), 16)
        image.extend(struct.pack("<IHH8s", 16, 0x200, 2, b"fixture"))
        driver.write_bytes(image)
        self.assertEqual(BOOT["sip_hash"](driver), BOOT["sip_hash"](ordinary))
        driver.write_bytes(unsigned)

        # Exercise real SIP digests and catalog membership. The fixture
        # stands in for the Windows signer-count query alone.
        helper = self.root / "scripts/boot-package.py"
        saved = helper.read_bytes()
        shim = (
            "_actual_signer_count = signer_count\n"
            "def signer_count(path, embedded=False):\n"
            "    if embedded:\n"
            "        return int(path.read_bytes().endswith(b'fixture\\0'))\n"
            "    marker = Path(__file__).with_name('signed-catalog.fixture')\n"
            "    if marker.is_file() and digest(path) in marker.read_text(encoding='ascii').splitlines():\n"
            "        return 1\n"
            "    return _actual_signer_count(path)\n\n"
        )
        marker = helper.with_name("signed-catalog.fixture")
        signed = ("-BootSignedX64", ready)
        try:
            BOOT["write_text"](helper, saved.decode("ascii").replace("\r\n", "\n").replace(
                'if __name__ == "__main__":', shim + 'if __name__ == "__main__":'))
            # The signer reads the release inventory. Packaging here uses
            # a synthetic pin and deliberately has no release inventory.
            inventory = signer.with_name("class-release-files.sha256")
            shutil.copyfile(ROOT / "scripts" / inventory.name, inventory)
            try:
                self.simulate_signing(signer, image, ready)
            finally:
                inventory.unlink()
            self.assertIn("requires -BootSignedX64", self.packaging(*build, accept=False))
            catalog_digest = marker.read_text(encoding="ascii")
            marker.unlink()
            self.assertIn("unexpected catalog signing state", self.packaging(*build, *signed, accept=False))
            marker.write_text(catalog_digest, encoding="ascii")
            self.packaging(*build, *signed)
            self.packaging("-CheckDownloads", *signed)
            self.assertIn("unexpected RDCUXHCI.SYS signing state",
                          self.packaging("-CheckDownloads", accept=False))
            ordinary.write_bytes(unsigned)
            self.packaging(*build, *signed)
            ordinary.write_bytes(pe("amd64", marker=b"different"))
            self.assertIn("signed X64 driver differs from the build",
                          self.packaging(*build, *signed, accept=False))
            ordinary.write_bytes(unsigned)
            driver.write_bytes(image[:-8] + b"no sig!!")
            self.assertIn("has no embedded signer", self.packaging(*build, *signed, accept=False))
        finally:
            ordinary.write_bytes(unsigned)
            helper.write_bytes(saved)
            if marker.exists():
                marker.unlink()

    def local_media(self):
        cd = self.root / "cd"
        cd.mkdir()
        folder = self.boot / "SETUP-NT/NT31"
        image = self.root / "local.img"
        local = self.root / "local"
        (cd / "DISK.SYS").write_bytes(pe("amd64"))
        args = ("-Root", self.root, "-Package", folder, "-BootFamily", "NT31", "-CdI386", cd)
        self.assertIn("not an x86 native PE", ps("make-nt-setup-disk.ps1", *args, "-Out", local, accept=False))
        self.assertFalse(local.exists())
        (cd / "DISK.SYS").write_bytes(pe())
        ps("make-nt-setup-disk.ps1", *args, "-Out", local, "-Image", image)
        self.assertEqual((local / "RDCUDISK.SYS").read_bytes(), (cd / "DISK.SYS").read_bytes())
        self.assertEqual((local / "RDCUBOOT.CAT").read_bytes(), (folder / "RDCUBOOT.CAT").read_bytes())
        self.assertNotIn(b"RDCUDISK", (local / "TXTSETUP.OEM").read_bytes().upper())
        self.assertFalse((folder / "RDCUDISK.SYS").exists())
        legacy = self.root / "legacy"
        ps("make-nt-setup-disk.ps1", "-Package", folder, "-Winwdm", self.inputs, "-Out", legacy)
        self.assertTrue((legacy / "WDMHOST.SYS").is_file())
        with (cd / "DISK.SYS").open("ab") as disk:
            disk.truncate(1474560)
        self.assertIn("the folder", ps("make-nt-setup-disk.ps1", *args, "-Out", self.root / "large",
                                       "-Image", self.root / "large.img", accept=False))
        self.assertFalse((self.root / "large.img").exists())

        x86 = self.boot / "SETUP-NT/X86"
        args = ("-Root", self.root, "-Package", x86, "-BootFamily", "X86", "-CdI386", cd,
                "-LocalFolder", self.root / "new/full", "-Wdk", self.makecat.parents[2])
        self.assertIn("no USBD.SY_", ps("make-f6-floppy.ps1", *args, accept=False))
        for name in BOOT["CD"]:
            (cd / name).write_bytes(pe(version=0x50001, marker=name.encode()))
        self.assertIn("selected X86", ps("make-f6-floppy.ps1", *args, "-BootTarget", "w2k", accept=False))
        ps("make-f6-floppy.ps1", *args, "-BootTarget", "xp", "-Out", self.root / "full.img")
        full = self.root / "new/full"
        self.assertEqual((full / "TXTSETUP.OEM").read_bytes().count(b"catalog = d1, rdcuxhci.cat"), 2)
        self.assertNotEqual((full / "RDCUXHCI.CAT").read_bytes(), (x86 / "RDCUXHCI.CAT").read_bytes())
        self.assertFalse(any((x86 / name).exists() for name in BOOT["CD"]))
        members = BOOT["catalog_members"]
        local_members = members(full / "RDCUXHCI.CAT")
        ready_members = members(x86 / "RDCUXHCI.CAT")
        for name in BOOT["CD"]:
            key = name + ":" + BOOT["digest"](full / name)
            self.assertIn(key, local_members)
            self.assertNotIn(key, ready_members)
        legacy_args = ("-Package", full, "-Out", self.root / "legacy-f6.img")
        self.assertIn("default choice RDCUXW2K", ps("make-f6-floppy.ps1", *legacy_args, accept=False))
        ps("make-f6-floppy.ps1", *legacy_args, "-CdI386", cd)
        return cd


class OwnLinkTests(unittest.TestCase):
    """The Own boot VxD's link carries no suppression (design record 0223)."""

    def setUp(self):
        self.script = (ROOT / "scripts/build-msbv-own.ps1").read_text(encoding="ascii")

    def test_no_ignore_flag(self):
        self.assertNotRegex(self.script, r"(?i)[/-]ignore")

    def test_sections_flags_given(self):
        self.assertIn('"/SECTION:LDATA_vxdpn,ERW"', self.script)
        self.assertIn('"/SECTION:LCONST_vxdpn,ER"', self.script)

    def test_linker_output_and_object_flags_checked(self):
        self.assertIn("LINK.EXE printed a diagnostic", self.script)
        self.assertIn("$wantFlags = @(0x2045, 0x2047, 0x2045)", self.script)

    def test_pfw_link_has_no_ignore(self):
        text = (ROOT / "scripts/build-pfw.ps1").read_text(encoding="ascii")
        self.assertNotRegex(text, r"(?i)[/-]ignore")


if __name__ == "__main__":
    unittest.main(verbosity=2)
