
"""Host-only checks for the cold/snapshot adapter."""
from argparse import Namespace
from base64 import b64decode
from contextlib import redirect_stderr
from io import StringIO
import json
from pathlib import Path
import re
import struct
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import MagicMock, patch
import zipfile
from zlib import crc32

sys.path.insert(0, str(Path(__file__).resolve().parent))
import leg_shake as leg

STRESS = leg.HERE.parent / "stress"
sys.path.insert(0, str(STRESS))
from pngread import read_png


def captured(name):
    path = STRESS / "fixtures" / "keyguard" / (name + ".png.b64")
    return read_png(b64decode(path.read_bytes()), leg.q.Screen)


def write_package(path, *, altered=None):
    members = {leg.INSTALLER_MEMBER: b"installer", "98-me/rdcuxhci.inf": b"inf",
               "98-me/rdcuxhci.sys": b"driver"}
    inventory = "".join(f"{leg.sha256(data).hexdigest()}  {name}\n" for name, data in members.items())
    with zipfile.ZipFile(path, "w") as archive:
        for name, data in members.items():
            archive.writestr(name, b"wrong" if name == altered else data)
        archive.writestr("SHA256.TXT", inventory)


class LegTests(unittest.TestCase):
    def test_restart_transaction_and_strict_gate(self):
        lines = ["SHAKE BEFORE 1", "SHAKE INSTALL BEGIN", "SHAKE INSTALL LOG 1",
                 "SHAKE INSTALL EXIT 3"]
        code, changed = leg.install_receipt(lines)
        self.assertEqual((code, changed), (3, True))
        for cycle, binding in ((False, True), (True, False), (False, False)):
            with self.subTest(cycle=cycle, binding=binding):
                self.assertEqual(leg.completed_install(code, changed, power_cycle=cycle,
                                                       binding=binding).verdict, "RIG")
        self.assertIsNone(leg.completed_install(code, changed, power_cycle=True, binding=True).verdict)
        self.assertEqual(leg.completed_install(2, True, power_cycle=True, binding=True).verdict, "RIG")
        self.assertEqual(leg.completed_install(0, False, binding=True).verdict, "RIG")
        self.assertIsNone(leg.completed_install(0, True, binding=True).verdict)
        with self.assertRaises(leg.RigError):
            leg.install_receipt(lines + [lines[-1]])
        with self.assertRaises(leg.RigError):
            leg.install_receipt([lines[0], *lines[2:]])

    def test_98se_archived_script_failure_and_compatible_medium(self):
        # The box3 cold log had a clean before probe, then this WSH error.
        error = (r"D:\INSTALL.VBS: Microsoft VBScript runtime error: "
                 "Object doesn't support this property or method: 'CurrentDirectory'")
        lines = ["SHAKE BEFORE 1", error]
        self.assertIsNone(re.fullmatch(leg.INSTALL_END, lines[0]))
        self.assertIsNotNone(re.fullmatch(leg.INSTALL_END, lines[1]))
        with self.assertRaisesRegex(leg.RigError, "install script failed: .*CurrentDirectory"):
            leg.install_receipt(lines)
        launch_error = "SHAKE INSTALL SCRIPT ERROR -2147024894 The system cannot find the file specified."
        self.assertIsNotNone(re.fullmatch(leg.INSTALL_END, launch_error))
        with self.assertRaisesRegex(leg.RigError, "install script failed: .*cannot find the file"):
            leg.install_receipt(["SHAKE BEFORE 1", "SHAKE INSTALL BEGIN", launch_error])
        # Some Shell.Run failures leave Err.Description empty.
        self.assertIsNotNone(re.fullmatch(leg.INSTALL_END, "SHAKE INSTALL SCRIPT ERROR -2147024881"))

        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(os="98se", package=root / "pkg.zip", helper=root / "E0HELP.EXE",
                             probe=root / "PROBE.EXE")
            driver = b"driver"
            write_package(args.package)
            for path in (args.helper, args.probe):
                path.write_bytes(b"helper")
            expected = root / leg.DRIVER
            expected.write_bytes(driver)
            pins = dict(package_sha=leg.result.digest(args.package),
                        probe_sha=leg.result.digest(args.probe),
                        drivers={"98se": leg.result.digest(expected)})
            medium = root / "medium"
            with patch.object(leg.result, "verify_helper", side_effect=leg.result.digest):
                prepared = leg.prepare_medium(args, pins, medium)
            self.assertEqual(prepared[-1], pins["probe_sha"])
            self.assertEqual((medium / "SDRUN.VBS").read_bytes(),
                             b'WScript.Echo "E0 SD SHAKE END"\r\n')
            script = (medium / "INSTALL.VBS").read_text(encoding="ascii")
            self.assertNotIn("CurrentDirectory", script)
            launch = (r'code = shell.Run("D:\PKG\TOOLS\RDCUINST\RDCUINST.EXE '
                      + " ".join(leg.SWITCHES) + '", 0, True)')
            self.assertLess(script.index('WScript.Echo "SHAKE INSTALL BEGIN"'), script.index(launch))
            self.assertLess(script.index("On Error Resume Next"), script.index(launch))
            self.assertLess(script.index(launch), script.index('WScript.Echo "SHAKE INSTALL SCRIPT ERROR "'))
            self.assertLess(script.index("On Error GoTo 0"), script.index('WScript.Echo "SHAKE INSTALL EXIT "'))

    def test_98se_search_locations_with_misread_checkbox_label(self):
        # Foreground position and OCR from the box3 first-boot timeout.
        text = ('Windows "ill search for new drivers in its driver database on your hard drive. '
                'and in any of the following selected locations. Click Next to start the search. '
                'Eloppy disk drives CD-ROM drive Microsoft Windows Update Specify a Jocatio '
                'Browse... Cancel')
        frame = leg.q.Screen(1, 1, b"\x00\x00\x00")
        body = leg.q.Screen(1, 1, b"\xc0\xc0\xc0")
        title = "Add New Hardware Wizard"
        search = leg.dialogs.Window(frame, title, body, text, (69, 69))
        welcome = leg.dialogs.Window(
            frame, title, frame,
            f"This wizard searches for new drivers for: {leg.SUBJECTS[0]} A device driver",
            (69, 69))
        with TemporaryDirectory() as tmp:
            guest = leg.Guest.__new__(leg.Guest)
            guest.work = Path(tmp)
            guest.wizards = {}
            guest.selected_wizard = None
            guest.press = MagicMock()
            guest.ocr = MagicMock()
            guest.observe = MagicMock(return_value=search)
            guest.wizard_98(search, "first")
            guest.press.assert_not_called()

            guest.observe.return_value = welcome
            guest.wizard_98(welcome, "first")
            guest.press.assert_called_once_with("ret")
            guest.press.reset_mock()

            guest.observe.return_value = search
            unknown = leg.dialogs.Window(frame, title, body, "", (69, 69))
            self.assertFalse(guest.wizard_98(unknown, "first"))
            self.assertFalse(guest.selected_wizard.owned)
            guest.wizard_98(search, "first")
            self.assertTrue(guest.selected_wizard.owned)
            guest.press.assert_not_called()

            with patch.object(leg.wizard9x, "default_search", return_value=True):
                guest.wizard_98(search, "first")
            self.assertEqual(guest.selected_wizard.configured, search.identity)
            guest.press.assert_not_called()

            for changed in (leg.dialogs.Window(frame, "", None, ""),
                            leg.dialogs.Window(frame, title, body, text, (70, 69))):
                guest.observe.return_value = changed
                guest.wizard_98(search, "first")
                guest.press.assert_not_called()

            guest.observe.return_value = search
            guest.wizard_98(search, "first")
            guest.press.assert_called_once_with("ret")

    def test_98se_updated_driver_with_label_also_in_prose(self):
        # The updated-driver wording also appears in the explanatory copy.
        text = ("Windows has found an updated driver for this device. "
                "What do you want to install? updated driver One of the other drivers.")
        palette = {"G": (192, 199, 200), "S": (135, 136, 143), "B": (0, 0, 0), "W": (255, 255, 255)}
        ring = ("GGGSSSSGGGGG", "GSSBBBBSSGGG", "SBBWWWWBBWGG", "SBWWWWWWGWGG",
                "BWWWWWWWWGWG", "BWWWWWWWWGWG", "BWWWWWWWWGWG", "BWWWWWWWWGWG",
                "SBWWWWWWGWGG", "SGGWWWWGGWGG", "GWWGGGGWWGGG", "GGGWWWWGGGGG")
        frame = leg.q.Screen(1, 1, bytes(palette["G"]))
        title = "Add New Hardware Wizard"
        position = (69, 69)

        def page(updated, other, *, other_left=144):
            width, height = 435, 300
            pixels = bytearray(bytes(palette["G"]) * (width * height))

            def paint(left, top, rows):
                for dy, colors in enumerate(rows):
                    start = ((top + dy) * width + left) * 3
                    pixels[start:start + len(colors) * 3] = bytes(
                        value for color in colors for value in palette[color])

            for left, top, selected in ((144, 113, updated), (other_left, 174, other)):
                paint(left, top, ring)
                if selected:
                    paint(left + 3, top + 4, ("WBBW", "BBBB", "BBBB", "WBBW"))
            body = leg.q.Screen(width, height, bytes(pixels))
            return leg.dialogs.Window(frame, title, body, text, position)

        chosen = page(True, False)
        other = page(False, True)
        def selected(window):
            return leg.wizard9x.radio_choice(window, "updated-driver")

        self.assertIs(selected(chosen), True)
        self.assertIs(selected(other), False)
        for bad in (page(True, True), page(False, False), page(True, False, other_left=145)):
            self.assertIsNone(selected(bad))

        def welcome(subject):
            return leg.dialogs.Window(
                frame, title, frame, f"This wizard searches for new drivers for: {subject} A device driver",
                position)

        with (TemporaryDirectory() as tmp,
              patch.object(leg.wizard9x, "navigation_ready", return_value=True)):
            guest = leg.Guest.__new__(leg.Guest)
            guest.work = Path(tmp)
            guest.wizards = {}
            guest.selected_wizard = None
            guest.press = MagicMock()
            guest.ocr = MagicMock()
            guest.observe = MagicMock(return_value=chosen)
            guest.wizard_98(chosen, "first")
            guest.press.assert_not_called()

            with self.assertRaisesRegex(leg.RigError, "unrecognized 98 SE wizard device"):
                guest.wizard_98(welcome("Foreign adapter"), "first")
            guest.press.assert_not_called()

            own = welcome(leg.SUBJECTS[0])
            guest.observe.return_value = own
            guest.wizard_98(own, "first")
            guest.press.assert_called_once_with("ret")
            guest.press.reset_mock()

            # If the selection changes between observation and refresh,
            # withhold Enter and handle the next observation on its own.
            guest.observe.return_value = other
            guest.wizard_98(chosen, "first")
            guest.press.assert_not_called()
            guest.wizard_98(other, "first")
            guest.press.assert_called_once_with("alt-t")

            guest.observe.return_value = chosen
            guest.wizard_98(chosen, "first")
            self.assertEqual([action.args for action in guest.press.call_args_list],
                             [("alt-t",), ("ret",)])

    def test_98se_delayed_restart_after_desktop(self):
        title = "Add New Hardware Wizard"
        screens = [leg.q.Screen(1, 1, bytes((n, 0, 0))) for n in range(4)]
        welcome = leg.dialogs.Window(screens[0], title, screens[0],
                                     f"This wizard searches for {leg.SUBJECTS[0]}", (69, 69))
        finish = leg.dialogs.Window(screens[1], title, screens[1],
                                    "Windows has finished installing the software", (69, 69))
        restart = leg.dialogs.Window(screens[2], "System Settings Change", screens[2],
                                     "Restart your computer now? Yes No", (147, 195))
        foreign = leg.dialogs.Window(screens[3], title, screens[3], "", (69, 69))
        with TemporaryDirectory() as tmp:
            guest = leg.Guest.__new__(leg.Guest)
            guest.work = Path(tmp)
            guest.wizards = {}
            guest.selected_wizard = guest.completed_wizard = None
            guest.tag = "install"
            guest.wizard = leg.wizard9x.Step("NOT-REQUIRED")
            guest.ocr = MagicMock()
            guest.press = MagicMock()
            guest.observe = MagicMock(return_value=restart)
            guest.wizard_98(restart, "first")
            guest.press.assert_not_called()
            for current in (welcome, finish):
                guest.observe.return_value = current
                guest.wizard_98(current, "first")
            self.assertEqual(guest.wizard, leg.wizard9x.Step("FINISHED"))
            guest.selected_wizard = None  # The desktop observation clears focus ownership.
            guest.observe.return_value = restart
            guest.wizard_98(restart, "first")
            self.assertFalse(guest.wizard.restart_pending)
            self.assertIsNone(guest.completed_wizard)
            guest.wizard_98(foreign, "first")
            guest.wizard_98(restart, "first")
            self.assertEqual([call.args for call in guest.press.call_args_list],
                             [("ret",), ("ret",), ("alt-n",)])

    def test_xp_cold_desktop_with_misread_clock(self):
        # Screen samples and OCR geometry from the local cold timeout.
        frame = leg.q.Screen(1024, 768, bytearray(1024 * 768 * 3))

        def pixel(x, y, rgb):
            at = (y * frame.w + x) * 3
            frame.rgb[at:at + 3] = bytes(rgb)

        for x, y, rgb in ((80, 744, (68, 155, 68)), (80, 758, (71, 171, 71)),
                          (100, 739, (56, 136, 233)), (100, 764, (37, 97, 222)),
                          (990, 751, (255, 255, 255))):
            pixel(x, y, rgb)

        def row(text, rect):
            return {"text": text, "angle": 4.3, "words": [{"text": text, "rect": rect}]}

        rows = [row("Cornput\u00e5", (0, 74, 46, 13)),
                row("Recycle Bin", (722, 514, 56, 12)),
                row("10:12'", (992, 711.5, 32, 10.5))]
        dialog = row("Error", (350, 300, 50, 10))
        guest = leg.Guest.__new__(leg.Guest)
        guest.a = Namespace(os="xp")
        real_ocr = lambda masked: rows[:-1] if masked.px(990, 751) == (0, 0, 0) else rows
        guest.ocr_rows = real_ocr
        self.assertFalse(leg.judge.xp_desktop(frame, rows))
        self.assertTrue(guest.desktop(frame))
        self.assertEqual(frame.px(990, 751), (255, 255, 255))
        guest.ocr_rows = lambda masked: real_ocr(masked) + [dialog]
        self.assertFalse(guest.desktop(frame))
        guest.ocr_rows = MagicMock()
        for dy, rgb in ((1, (61, 149, 255)), (12, (0, 85, 229)), (23, (3, 110, 255))):
            for x in range(320, 352):
                pixel(x, 280 + dy, rgb)
        self.assertFalse(guest.desktop(frame))
        guest.ocr_rows.assert_not_called()

    def test_volume_and_live_binding_receipts(self):
        lines = ["SHAKE BIND 1 1 1", "SHAKE VOLUMES 29", "SHAKE VOL C 3 1",
                 "SHAKE VOL D 2 0", "SHAKE VOL E 5 0", "SHAKE PROBE END"]
        self.assertEqual(leg.probe_receipt(lines), {"C": True})
        for bad in (["SHAKE BIND 1 0 1", *lines[1:]],
                    ["SHAKE BIND 1 1 0", *lines[1:]],
                    [*lines, "SHAKE VOL C 3 1"],
                    lines[:3]):
            with self.subTest(bad=bad), self.assertRaises(leg.RigError):
                leg.probe_receipt(bad)

    def test_helper_order_and_stall(self):
        def measure(rows, os_name="xp"):
            measurement = leg.Measurement(os_name, "fixture")
            reader = MagicMock()
            reader.drain.return_value = rows, rows[-1][0]
            measurement.advance(reader)
            return measurement

        rows = [(0, "SHAKE PROBE END"), (80, "E0 BOOT nt"),
                (81, "E0 HB 1000 00:00:01"), (82, "E0 HB 2000 00:00:02"),
                (83, "E0 SD SHAKE END"), (84, "E0 POWEROFF")]
        self.assertEqual(measure(rows).verdict(), "PASS")
        self.assertEqual(measure(rows[:4] + rows[-1:]).verdict(), "INCOMPLETE")
        self.assertEqual(measure(rows[:3] + [(81.5, "E0 SD HELPER worker exit 2")] + rows[3:]).verdict(), "RIG")
        stalled = list(rows)
        stalled[1] = (80, "E0 BOOT 9x")
        stalled[3:] = [(at + 34, line) for at, line in rows[3:]]
        recovered = measure(stalled, "98se")
        self.assertEqual(recovered.verdict(), "FAIL")
        self.assertTrue(recovered.judge.episodes[0]["recovered"])

    def test_zip_checks_all_members_before_extraction(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(os="98se", package=root / "p.zip", probe=root / "probe",
                             helper=root / "helper")
            args.probe.write_bytes(b"probe")
            args.helper.write_bytes(b"helper")
            for i, name in enumerate(("../outside", "/rooted", "C:/drive", r"folder\file",
                                      "dir/../up", "dir/./normal", "dir/NUL.txt", "DIR/normal", "dir/normal.",
                                      "dir/normal/sub")):
                with self.subTest(name=name):
                    with zipfile.ZipFile(args.package, "w") as archive:
                        archive.writestr("dir/normal", b"fixture")
                        info = zipfile.ZipInfo(name)
                        info.filename = name  # Preserve the raw central directory spelling.
                        archive.writestr(info, b"fixture")
                    pins = {"package_sha": leg.result.digest(args.package),
                            "probe_sha": leg.result.digest(args.probe)}
                    medium = root / str(i)
                    with (patch.object(leg.result, "verify_helper", side_effect=leg.result.digest),
                          patch.object(zipfile.ZipFile, "extractall") as extraction,
                          self.assertRaisesRegex(leg.RigError, "ZIP member")):
                        leg.prepare_medium(args, pins, medium)
                    extraction.assert_not_called()

    def test_zip_refuses_rewritten_member_filename(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            package = root / "rewrite.zip"
            info = zipfile.ZipInfo("dir/original.txt")
            path_extra = struct.pack("<BI", 1, crc32(info.filename.encode("ascii"))) + b"dir/alternate.txt"
            info.extra = struct.pack("<HH", 0x7075, len(path_extra)) + path_extra
            with zipfile.ZipFile(package, "w") as archive:
                archive.writestr(info, b"fixture")
            with zipfile.ZipFile(package) as archive:
                member = archive.infolist()[0]
                # Older zipfile versions ignore Unicode Path fields.
                # Emulate the same filename split there to exercise the guard.
                member.filename = "dir/alternate.txt"
                with self.assertRaisesRegex(leg.RigError, "rewritten unsafe ZIP member"):
                    leg.validate_zip_members(archive, root / "medium")

    def test_cache_identity_matches_launch_and_uses_verified_probe(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(os="xp", accel=leg.q.placement_accel("local", "xp", "xp-cold"),
                             base=root / "base", probe=root / "probe", ocr=root / "ocr",
                             qemu=root / "qemu", bios=root / "share", work=root / "work",
                             port=46000, cdrom=None)
            self.assertEqual(leg.q.placement_accel("remote-tcg", "xp", "xp-cold"), "tcg")
            self.assertEqual(leg.q.placement_accel("local", "98se", "98se-cold"), "tcg")
            for path in (args.base, args.ocr, args.qemu):
                path.write_bytes(b"input")
            (args.bios / "keymaps").mkdir(parents=True)
            for name in ("bios.bin", "vgabios.bin", "keymaps/en-us"):
                (args.bios / name).write_bytes(name.encode("ascii"))
            verified = {"package_sha": "a" * 64, "driver_shas": {leg.DRIVER: "b" * 64}}

            def inputs():
                return leg.build_inputs(args, verified, "c" * 64, "d" * 64, "e" * 64)

            initial = inputs()
            self.assertEqual(initial["installer_options"]["probe_sha256"], "e" * 64)
            args.probe.write_bytes(b"replaced since medium preparation")
            self.assertEqual(initial, inputs())
            hw = initial["guest_hardware"]
            self.assertIn("x-pci-vendor-id=0x8086,x-pci-device-id=0x02ed", hw["controller_models"][0])
            guest = leg.Guest(args, root / "medium", root / "disk", "first", {})
            self.assertEqual(guest.argv[-len(hw["argv"]):],
                             [item.replace("{disk}", str(root / "disk")).replace("{medium}", str(root / "medium"))
                              for item in hw["argv"]])
            original = leg.machine_args

            def changed(*a, **kw):
                return [item.replace("x-pci-device-id=0x02ed", "x-pci-device-id=0x02ee")
                        .replace("ide.0,unit=1", "ide.1,unit=1") for item in original(*a, **kw)]

            with patch.object(leg, "machine_args", side_effect=changed):
                self.assertNotEqual(hw["argv"], inputs()["guest_hardware"]["argv"])
            for name in ("vgabios.bin", "keymaps/en-us"):
                path = args.bios / name
                path.write_bytes(b"changed")
                self.assertNotEqual(hw["qemu_data_sha256"], inputs()["guest_hardware"]["qemu_data_sha256"])
                path.write_bytes(name.encode("ascii"))

    def test_shutdown_evidence_is_per_guest_and_first_receipt_is_retained(self):
        with TemporaryDirectory() as tmp:
            args = Namespace(os="xp", accel="whpx", bios=Path(tmp), work=Path(tmp), port=46000, cdrom=None)
            reading = {}
            first = leg.Guest(args, Path("medium"), Path("disk"), "first", reading)
            installer = leg.Guest(args, Path("medium"), Path("disk"), "install", reading)
            first.proc, first.event = MagicMock(), MagicMock()
            first.proc.poll.return_value = None
            clean = leg.shutdown.Shutdown("GUEST-SHUTDOWN", 0, {"event": "SHUTDOWN"})
            forced = leg.shutdown.Shutdown("FORCED", 0, None)
            with patch.object(leg.shutdown, "shutdown", side_effect=(clean, clean, forced)):
                installer.shutdown()
                first.shutdown()
                first.__exit__(None, None, None)
            for tag in ("install", "first"):
                primary = json.loads((args.work / f"shutdown-{tag}.json").read_text(encoding="ascii"))
                self.assertEqual(primary["status"], "GUEST-SHUTDOWN")
            cleanup = json.loads((args.work / "shutdown-first-cleanup-1.json").read_text(encoding="ascii"))
            self.assertEqual(cleanup["status"], "FORCED")
            self.assertEqual(reading["guest_shutdowns"]["first"]["cleanup-1"], cleanup)
            self.assertNotIn("shutdown", reading)

    def test_reader_final_scan_keeps_late_receipts(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            guest = MagicMock()
            guest.a.os, guest.tag, guest.work = "xp", "first", root
            guest.serial, guest.debug = root / "serial", root / "debug"
            guest.serial.write_bytes(b"E0 BOOT nt\r\nE0 SD SHAKE END\r\n")
            guest.proc.poll.return_value = 0
            stop = leg.shutdown.Shutdown("GUEST-SHUTDOWN", 0,
                                         {"event": "SHUTDOWN", "data": {"reason": "guest-shutdown"}})

            def stop_guest(**_):
                with guest.serial.open("ab") as stream:
                    stream.write(b"E0 POWEROFF\r\nE0 NOTE exitwindows failed late\r\n")
                return stop

            guest.shutdown.side_effect = stop_guest
            reading = {}
            leg.measure(guest, reading)
            self.assertEqual(reading["verdict"], "RIG")
            self.assertEqual(reading["reason"], "E0 NOTE exitwindows failed late")
            self.assertIn("E0 POWEROFF", (root / "helper-first.tsv").read_text(encoding="ascii"))

    def test_measurement_cleanup_precedes_reader_and_keeps_original_failure(self):
        guest = MagicMock()
        guest.a.os, guest.tag, guest.work = "xp", "first", Path("work")
        guest.proc.poll.return_value = None
        guest.run_medium.side_effect = leg.RigError("original failure")
        with patch.object(leg.judge, "helper_reader") as factory:
            reader = factory.return_value
            reader.drain.side_effect = RuntimeError("reader failure")

            def close():
                guest.shutdown.assert_called_once_with(timeout=0, cleanup=True)

            reader.close.side_effect = close
            with self.assertRaisesRegex(leg.RigError, "original failure"):
                leg.measure(guest, {})
            guest.record_cleanup_error.assert_called_once()

    def test_run_focus_replay_on_captured_layouts(self):
        for os_name, name in (("98se", "98-run"), ("xp", "xp-run")):
            with self.subTest(os_name=os_name):
                guest = leg.Guest.__new__(leg.Guest)
                guest.a = Namespace(os=os_name)
                guest.grab = MagicMock(return_value=captured(name))
                _, at, selected, popup = guest.focused_run_edit()
                self.assertFalse(popup)
                self.assertEqual(at, leg.screens.window_match(guest.grab.return_value, "run"))
                left, top, right, bottom = (1, 1, 207, 14) if os_name == "98se" else (5, 2, 95, 15)
                ink = leg.dialogs.crop(selected, left, top, right, bottom)
                plain = leg.q.Screen(ink.w, ink.h, bytes(
                    0 if value else 255 for y in range(ink.h) for x in range(ink.w)
                    for value in (min(ink.px(x, y)) > 160,) * 3))
                self.assertEqual(leg.run_text_digest(plain),
                                 leg.RUN_MASKS[os_name][leg.shutdown.COMMANDS[os_name]])
        self.assertTrue(leg.run_edit(captured("xp-run-autocomplete"), "xp")[2])
        self.assertIsNone(leg.run_edit(captured("xp-run-unavailable"), "xp"))
        solid = leg.q.Screen(4, 16, b"\xff" * (4 * 16 * 3))
        pixels = bytearray(solid.rgb)
        for y in range(2, 14):
            pixels[(y * 4 + 1) * 3:(y * 4 + 2) * 3] = b"\0" * 3
        self.assertIs(leg.without_caret(solid, leg.q.Screen(4, 16, pixels)), solid)
        self.assertIsNone(leg.without_caret(solid, solid))
        # The existing glyph is black in both frames at the caret column.
        covered = bytearray(solid.rgb)
        for y in (6, 7, 8):
            covered[(y * 4 + 1) * 3:(y * 4 + 2) * 3] = b"\0" * 3
        with_glyph = leg.q.Screen(4, 16, covered)
        self.assertIs(leg.without_caret(with_glyph, leg.q.Screen(4, 16, pixels)), with_glyph)

    def test_run_checks_focus_and_text_before_return(self):
        guest = leg.Guest.__new__(leg.Guest)
        guest.a, guest.qmp, guest.layout = Namespace(os="xp"), 46001, "dvorak"
        desktop, run = captured("xp-desktop"), captured("xp-run")
        guest.desktop = lambda frame: frame is desktop
        guest.press = MagicMock()
        guest.work, guest.tag = Path("work"), "first"
        blank = leg.q.Screen(4, 17, b"\xff" * 12 * 17)
        typed = leg.q.Screen(4, 17, bytes.fromhex("ffffff000000ffffffffffff") + blank.rgb[12:])
        other = leg.q.Screen(4, 17, bytes.fromhex("ffffff000000000000ffffff") + blank.rgb[12:])
        at = leg.dialogs.observe_run("xp", lambda: run).position
        initial = (run, at, blank, False)
        observations = [initial] * 7  # Open, three clearing keys, blank, two chars.
        entered = (run, at, typed, False)
        wrong = (run, at, other, False)
        for first, latest, allowed in ((entered, entered, True), (wrong, entered, False),
                                       (entered, wrong, False), (entered, leg.RigError("focus lost"), False)):
            with self.subTest(first=first, latest=latest):
                guest.press.reset_mock()
                guest.grab = MagicMock(side_effect=[desktop, desktop, run])
                guest.focused_run_edit = MagicMock(side_effect=[*observations, first, latest])
                with (patch.object(leg.q, "send_text") as send,
                      patch.object(leg.q, "write_png"),
                      patch.dict(leg.RUN_MASKS["xp"], {"go": leg.run_text_digest(typed)})):
                    if allowed:
                        guest.run_command("go")
                    else:
                        with self.assertRaises(leg.RigError):
                            guest.run_command("go")
                    self.assertEqual([call.args[1] for call in send.call_args_list], ["g", "o"])
                self.assertEqual(any(call.args == ("ret",) for call in guest.press.call_args_list), allowed)

    def test_xp_run_replays_input_and_withholds_keys_when_foreground_changes(self):
        desktop, run, popup, other = (captured("xp-" + suffix) for suffix in
                                      ("desktop", "run", "run-autocomplete", "run-unavailable"))
        guest = leg.Guest.__new__(leg.Guest)
        guest.a, guest.qmp, guest.layout = Namespace(os="xp"), 46001, "dvorak"
        guest.desktop = lambda frame: frame is desktop
        guest.press = MagicMock()
        guest.grab = MagicMock(side_effect=[desktop, other])
        with self.assertRaisesRegex(leg.RigError, "did not open"):
            guest.enter_run_command("shutdown -s -f -t 0")
        guest.press.assert_not_called()

        at = leg.dialogs.observe_run("xp", lambda: run).position
        blank = leg.q.Screen(4, 17, b"\xff" * 12 * 17)
        typed = leg.q.Screen(4, 17, bytes.fromhex("ffffff000000ffffffffffff") + blank.rgb[12:])
        empty, entered = (run, at, blank, False), (run, at, typed, False)
        observations = [empty] * 6 + [(popup, at, typed, True), entered, entered]
        for blocked, expected in ((None, ["meta_l-r", "end", "shift-home", "backspace", "g", "esc", "ret"]),
                                  (1, ["meta_l-r"]), (5, ["meta_l-r", "end", "shift-home", "backspace"]),
                                  (6, ["meta_l-r", "end", "shift-home", "backspace", "g"]),
                                  (8, ["meta_l-r", "end", "shift-home", "backspace", "g", "esc"])):
            with self.subTest(blocked=blocked):
                sent = []
                guest.grab = MagicMock(side_effect=[desktop, desktop, run])
                guest.press = sent.append
                frames = list(observations)
                if blocked is not None:
                    _, pos, field, autocomplete = frames[blocked]
                    frames[blocked] = other, pos, field, autocomplete
                guest.focused_run_edit = MagicMock(side_effect=frames)
                with (patch.object(leg.q, "send_text", side_effect=lambda _, key, __: sent.append(key)),
                      patch.dict(leg.RUN_MASKS["xp"], {"g": leg.run_text_digest(typed)})):
                    if blocked is None:
                        guest.enter_run_command("g")
                    else:
                        with self.assertRaisesRegex(leg.RigError, "foreground changed"):
                            guest.enter_run_command("g")
                self.assertEqual(sent, expected)

    def test_98se_run_retries_only_from_the_desktop_and_rechecks_each_key(self):
        fixtures = STRESS / "fixtures" / "keyguard"
        desktop, run, wizard = (read_png(b64decode((fixtures / (name + ".png.b64")).read_bytes()),
                                         leg.q.Screen)
                                for name in ("98-desktop", "98-run", "98-wizard"))
        x, y = leg.screens.window_match(run, "run")
        pixels = bytearray(run.rgb)
        offset = ((y + 80) * run.w + x + 180) * 3
        pixels[offset:offset + 3] = b"\xff" * 3
        obscured = leg.q.Screen(run.w, run.h, bytes(pixels))
        self.assertIsNotNone(leg.run_edit(obscured, "98se"))
        guest = leg.Guest.__new__(leg.Guest)
        guest.a, guest.tag, guest.work = Namespace(os="98se"), "install", Path("work")
        guest.desktop = lambda frame: frame is desktop
        opener = leg.dialogs.open_run

        for frames, keys, reason in (
                ([desktop, desktop, desktop, desktop, run, run, obscured],
                 ["meta_l-r", "meta_l-r"], "foreground changed"),
                ([desktop, wizard, wizard, wizard],
                 ["meta_l-r"], "did not open"),
                ([desktop, run, run, run, wizard],
                 ["meta_l-r", "end"], "foreground changed")):
            with self.subTest(keys=keys):
                pending = iter(frames)
                guest.last_frame = None

                def grab():
                    guest.last_frame = next(pending)
                    return guest.last_frame

                guest.grab, guest.press = grab, MagicMock()
                with (patch.object(leg.dialogs, "open_run",
                                   side_effect=lambda *a, **kw: opener(*a, **kw, timeout=0)),
                      patch.object(leg.q, "write_png") as write):
                    with self.assertRaisesRegex(leg.RigError, reason):
                        guest.run_command(leg.shutdown.COMMANDS["98se"])
                    write.assert_called_once_with(guest.work / "run-foreground-install.png", frames[-1])
                self.assertEqual([call.args[0] for call in guest.press.call_args_list], keys)

    def test_snap_never_builds_and_emits_result(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(os="xp", mode="snap", package=root / "p.zip",
                             work=root / "run", cache=root / "cache",
                             cold_result=root / "cold.json", base=root / "os.qcow2",
                             qemu_img=root / "qemu-img.exe")
            args.package.write_bytes(b"p")
            digest = leg.result.digest(args.package)
            verified = dict(package_sha=digest, driver_shas={leg.DRIVER: "1" * 64})

            def miss(key, builder, **options):
                self.assertEqual(options, {"full_path": False, "full_verify": True, "with_manifest": True})
                return builder(args.base)

            with (patch.object(leg, "prepare_medium", return_value=(verified, "2" * 64, "3" * 64, "4" * 64)),
                  patch.object(leg, "build_inputs", return_value={}),
                  patch.object(leg, "snapshot_receipt", return_value={"os": "xp"}),
                  patch.object(leg.snapbase.SnapshotCache, "ensure_base", side_effect=miss),
                  patch.object(leg, "Guest") as guest):
                self.assertEqual(leg.run(args, {"package_sha": digest}), 4)
                guest.assert_not_called()
            receipt = leg.result.read_result(args.work / "result.json")
            self.assertEqual(receipt["verdict"], "RIG")
            self.assertIn("cache miss", receipt["reason"])
            self.assertGreaterEqual(receipt["wall_seconds"], 0)

    def test_98se_timeout_receipts_survive_cleanup(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(os="98se", mode="cold", package=root / "p.zip",
                             work=root / "run", cache=root / "cache", base=root / "os.qcow2",
                             qemu_img=root / "qemu-img.exe", cdrom=None, bios=root, port=46000, accel="tcg")
            args.package.write_bytes(b"p")
            digest = leg.result.digest(args.package)
            frame = leg.q.Screen(1, 1, b"\x01\x02\x03")

            def build(_args, medium, disk, reading, _verified):
                guest = leg.Guest(args, medium, disk, "install", reading)
                guest.proc = MagicMock()
                guest.proc.poll.return_value = 0
                guest.last_frame = frame
                try:
                    with leg.stage(reading, "install.readiness", leg.INITIAL_98_READY_S):
                        raise leg.RigError("install readiness TIMEOUT")
                finally:
                    with leg.stage(reading, "install.cleanup", 0):
                        guest.archive_end_frame()

            with (patch.object(leg, "prepare_medium", return_value=({}, "2" * 64, "3" * 64, "4" * 64)),
                  patch.object(leg, "build_inputs", return_value={}),
                  patch.object(leg.snapbase.SnapshotCache, "ensure_base",
                               side_effect=lambda key, builder, **kw: builder(args.base)),
                  patch.object(leg, "cold_build", side_effect=build), patch("builtins.print") as output):
                self.assertEqual(leg.run(args, {"package_sha": digest}), 4)
            receipt = leg.result.read_result(args.work / "result.json")
            self.assertEqual(receipt["reason"], "install readiness TIMEOUT")
            self.assertEqual(receipt["failed_stage"], "install.readiness")
            self.assertEqual(receipt["end_frame"], {"path": "end-install.png", "phase": "install",
                                                   "source": "last-observation"})
            self.assertEqual(leg.q.read_rig_png(args.work / "end-install.png").rgb, frame.rgb)
            self.assertIn("end-install.png", receipt["evidence"])
            self.assertEqual([(row["stage"], row["deadline_s"], row["outcome"]) for row in receipt["stages"]],
                             [("prepare-inputs", None, "DONE"), ("cold-cache-build", None, "ERROR"),
                              ("install.readiness", 900, "ERROR"), ("install.cleanup", 0, "DONE")])
            progress = (args.work / "progress.log").read_text(encoding="ascii").splitlines()
            self.assertEqual(progress, [call.args[0] for call in output.call_args_list[:-1]])
            self.assertTrue(progress[-1].startswith("RIG-END "))
            self.assertEqual(json.loads(progress[-1].split(" ", 1)[1])["stage"], "install.readiness")

    def test_snapshot_overlay_cleanup_does_not_hide_guest_error(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(os="xp", mode="snap", package=root / "p.zip",
                             work=root / "run", cache=root / "cache", base=root / "os.qcow2",
                             cold_result=root / "cold.json", qemu_img=root / "qemu-img.exe")
            args.package.write_bytes(b"p")
            digest = leg.result.digest(args.package)
            verified = dict(package_sha=digest, driver_shas={leg.DRIVER: "1" * 64})
            identity = {"key": "2" * 64, "sha256": "3" * 64}
            cold = {"os": "xp", "base": dict(identity, cache="built"), "wall_seconds": 1,
                    "install": {"exit_code": 0, "changes": 1}, "package_installer": {}}
            disk = MagicMock()
            disk.unlink.side_effect = PermissionError("overlay locked")
            def prepare(_args, _pins, _medium, *, reading):
                reading["package_sha"] = verified["package_sha"]
                return verified, "4" * 64, "5" * 64, "6" * 64

            def incomplete(guest, reading):
                reading.update(verdict="INCOMPLETE", reason="measurement incomplete")

            with (patch.object(leg, "prepare_medium", side_effect=prepare),
                  patch.object(leg, "build_inputs", return_value={}),
                  patch.object(leg, "snapshot_receipt", return_value=cold),
                  patch.object(leg, "base_identity", return_value=identity),
                  patch.object(leg.snapbase.SnapshotCache, "ensure_base", return_value=(args.base, {})),
                  patch.object(leg.snapbase.SnapshotCache, "make_leg_overlay", return_value=disk),
                  patch.object(leg, "Guest") as guest,
                  patch.object(leg, "asdict", return_value={}),
                  patch.object(leg, "read_binding"),
                  patch.object(leg, "measure", side_effect=incomplete)):
                for reason, verdict in (("guest start failed", "RIG"), ("measurement incomplete", "INCOMPLETE")):
                    with self.subTest(reason=reason):
                        args.work = root / verdict
                        guest.side_effect = leg.RigError(reason) if verdict == "RIG" else None
                        self.assertEqual(leg.run(args, {"package_sha": digest}), 4)
                        receipt = leg.result.read_result(args.work / "result.json")
                        self.assertEqual(receipt["verdict"], verdict)
                        self.assertEqual(receipt["reason"], reason)
                        self.assertEqual(receipt["cleanup_errors"], [{"phase": "snap", "reason": "overlay locked"}])

    def test_pin_mismatch_precedes_zip_extraction(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            package = root / "fake.zip"
            package.write_bytes(b"wrong")
            args = Namespace(os="98se", package=package)
            with self.assertRaisesRegex(ValueError, "differs from pin"):
                leg.prepare_medium(args, {"package_sha": "0" * 64}, root / "medium")
            self.assertFalse((root / "medium").exists())

    def test_package_uses_pinned_bytes_and_checks_extracted_installer_and_inf(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(os="98se", package=root / "p.zip", helper=root / "helper", probe=root / "probe")
            args.probe.write_bytes(b"probe")
            args.helper.write_bytes(b"helper")
            write_package(args.package)
            pins = {"package_sha": leg.result.digest(args.package),
                    "probe_sha": leg.result.digest(args.probe),
                    "drivers": {"98se": leg.sha256(b"driver").hexdigest()}}
            def replace_path_when_checking_helper(path):
                if path == args.helper:
                    args.package.write_bytes(b"replacement")
                return leg.result.digest(path)

            with patch.object(leg.result, "verify_helper", side_effect=replace_path_when_checking_helper):
                verified, _, inf, _ = leg.prepare_medium(args, pins, root / "medium")
            self.assertEqual(args.package.read_bytes(), b"replacement")
            self.assertEqual(verified["package_sha"], pins["package_sha"])
            self.assertEqual(inf, leg.sha256(b"inf").hexdigest())

            for case, member in enumerate((leg.INSTALLER_MEMBER, "98-me/rdcuxhci.inf")):
                with self.subTest(member=member):
                    write_package(args.package, altered=member)
                    pins["package_sha"] = leg.result.digest(args.package)
                    with (patch.object(leg.result, "verify_helper", side_effect=leg.result.digest),
                          self.assertRaisesRegex(ValueError, re.escape(Path(member).name) + ".*differs from pin")):
                        leg.prepare_medium(args, pins, root / f"medium-{case}")

    def test_cold_base_receipt_compares_verified_fields(self):
        manifest = {"key_sha256": "2" * 64, "image_sha256": "3" * 64}
        identity = leg.base_identity(manifest)
        base = dict(identity, cache="built", extra=("future",))
        cold = json.loads(json.dumps({"base": base}))
        leg.check_cold_base(cold, identity)
        for damaged in (None, [], {}, dict(base, cache="hit"), dict(base, key="4" * 64),
                        dict(base, sha256="4" * 64)):
            with self.subTest(damaged=damaged), self.assertRaisesRegex(leg.RigError, "cached backing"):
                leg.check_cold_base({"base": damaged}, identity)

    def test_pins_read_errors_publish_rig_receipts(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(os="xp", mode="cold", package=root / "p.zip", pins=root / "pins.json")
            args.package.write_bytes(b"package")
            digest = leg.result.digest(args.package)
            for i, payload in enumerate((None, b"\xff", b"{", b"[]")):
                with self.subTest(payload=payload), patch.object(leg, "Guest") as guest:
                    args.work = root / str(i)
                    if payload is not None:
                        args.pins.write_bytes(payload)
                    self.assertEqual(leg.run(args), 4)
                    receipt = leg.result.read_result(args.work / "result.json")
                    self.assertEqual(receipt["verdict"], "RIG")
                    self.assertEqual(receipt["package_sha"], digest)
                    self.assertIn("cannot read run pins", receipt["reason"])
                    guest.assert_not_called()
            args.work = root / "missing-package"
            args.package.unlink()
            self.assertEqual(leg.run(args), 4)
            self.assertIsNone(leg.result.read_result(args.work / "result.json")["package_sha"])

    def test_late_serial_receipt_after_guest_exit(self):
        with TemporaryDirectory() as tmp:
            guest = leg.Guest.__new__(leg.Guest)
            guest.serial, guest.tag = Path(tmp) / "serial.log", "install"
            guest.proc = MagicMock()
            guest.proc.poll.return_value = 0
            guest.act_on_dialog = MagicMock()
            guest.serial.write_bytes(b"SHAKE PROBE END\r\n")
            self.assertEqual(guest.serial_until("SHAKE PROBE END", 1, wizard=True), ["SHAKE PROBE END"])
            guest.act_on_dialog.assert_not_called()
            with self.assertRaisesRegex(leg.RigError, "missing serial receipt"):
                guest.serial_until("SHAKE INSTALL END", 1, wizard=True)

    def test_publish_error_preserves_measured_failure_and_reason(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            args = Namespace(mode="cold", cache=root / "cache", base=root / "os.qcow2",
                             qemu_img=root / "qemu-img.exe")
            verified = dict(package_sha="1" * 64, driver_shas={leg.DRIVER: "2" * 64})

            def fail(_args, medium, disk, reading, _verified):
                reading.update(verdict="FAIL", reason="terminal stall")
                raise leg.RigError("late run error")

            for os_name, failure in (("98se", PermissionError("receipt locked")),
                                     ("xp", TypeError("receipt is not JSON"))):
                with self.subTest(os_name=os_name):
                    args.os, args.work = os_name, root / os_name
                    stderr = StringIO()
                    with (patch.object(leg, "prepare_medium", return_value=(verified, "", "", "")),
                          patch.object(leg, "build_inputs", return_value={}),
                          patch.object(leg.snapbase.SnapshotCache, "ensure_base",
                                       side_effect=lambda key, builder, **kw: builder(args.base)),
                          patch.object(leg, "cold_build", side_effect=fail),
                          patch.object(leg.result, "write_result", side_effect=failure) as publish,
                          redirect_stderr(stderr)):
                        self.assertEqual(leg.run(args, {}), 4)
                    reading = publish.call_args.args[1]
                    self.assertEqual(reading["verdict"], "FAIL")
                    self.assertEqual(reading["reason"], "terminal stall")
                    self.assertEqual(reading["run_error"], "late run error")
                    self.assertEqual(reading["publish_error"], str(failure))
                    self.assertIn("FAIL: terminal stall", stderr.getvalue())
                    self.assertIn(str(failure), stderr.getvalue())
                    if os_name == "98se":
                        end = (args.work / "progress.log").read_text(encoding="ascii").splitlines()[-1]
                        details = json.loads(end.removeprefix("RIG-END "))
                        self.assertEqual(details["verdict"], "FAIL")
                        self.assertEqual(details["publish_error"], str(failure))


if __name__ == "__main__":
    unittest.main(verbosity=2)
