"""Host-only selftests. Run with python -W error -I selftest.py."""
import base64
from concurrent.futures import ThreadPoolExecutor, TimeoutError as FutureTimeout
from contextlib import contextmanager, redirect_stdout
from dataclasses import asdict, replace
from hashlib import sha1, sha256
from io import StringIO
import json
import os
from pathlib import Path
import socket
import sys
from tempfile import TemporaryDirectory
from threading import Event, Lock
import unittest
from unittest.mock import MagicMock, patch

GUESTS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(GUESTS))

from qemuguest import QmpError, Screen, write_png
from stress.pngread import read_png
from screens_selftest import Canvas, TEALDESK, wizard as wizard_screen
from rigcore import boot, dialogs, gate, judge, pins, result, shutdown, snapbase, templates, volprobe, wizard9x
from rigcore import adopt_shell_templates as shell
from rigcore import capture_sweetlow


class Clock:
    def __init__(self):
        self.at = 0

    def __call__(self):
        return self.at

    def sleep(self, seconds):
        self.at += seconds


class Process:
    code = None

    def poll(self):
        return self.code


def window(title, text, marker=0):
    screen = Screen(2, 2, bytes((marker,)) * 12)
    return dialogs.Window(screen, title, screen, text)


def frame(line):
    return b"\xfe" + bytes(nibble for byte in line for nibble in (0x80 | byte >> 4, 0x80 | byte & 15)) + b"\xff"


class RunTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        fixtures = GUESTS / "stress" / "fixtures" / "keyguard"
        names = ("98-desktop", "98-run", "98-wizard", "xp-desktop", "xp-run",
                 "xp-run-autocomplete", "xp-run-unavailable", "xp-run-cannot-find-e")
        cls.frames = {
            name: read_png(base64.b64decode((fixtures / (name + ".png.b64")).read_bytes()), Screen)
            for name in names
        }

    def test_archived_run_foreground(self):
        for name in ("xp-run", "xp-run-autocomplete"):
            opened = dialogs.observe_run("xp", lambda: self.frames[name])
            self.assertEqual(opened.title, "Run")
            self.assertIsNotNone(opened.body)
        for name in ("xp-run-unavailable", "xp-run-cannot-find-e", "xp-desktop"):
            observed = dialogs.observe_run("xp", lambda: self.frames[name])
            self.assertEqual(observed.title, "")
            self.assertIsNone(observed.body)
        for guest in ("98se", "98se-sl"):
            opened = dialogs.observe_run(guest, lambda: self.frames["98-run"])
            self.assertEqual(opened.title, "Run")
            self.assertIsNotNone(opened.body)
        x, y = opened.position
        shot = opened.screen
        for row, color in ((80, b"\xff\xff\xff"), (81, b"\x00\x00\x00")):
            with self.subTest(row=row):
                pixels = bytearray(shot.rgb)
                offset = ((y + row) * shot.w + x + 180) * 3
                pixels[offset:offset + 3] = color
                covered = Screen(shot.w, shot.h, bytes(pixels))
                self.assertEqual(dialogs.observe_run("98se", lambda: covered).title, "")
        # A list below the edit field should not mask its verified top edge.
        pixels = bytearray(shot.rgb)
        offset = ((y + 99) * shot.w + x + 180) * 3
        pixels[offset:offset + 3] = b"\x00\x00\x00"
        list_below = Screen(shot.w, shot.h, bytes(pixels))
        self.assertEqual(dialogs.observe_run("98se", lambda: list_below).title, "Run")

    def test_open_waits_for_run_and_reuses_a_verified_window(self):
        desktop, run = (self.frames[name] for name in ("98-desktop", "98-run"))
        frames = iter((desktop, desktop, run))
        clock = Clock()
        keys = []
        opened = dialogs.open_run("98se", frames.__next__, keys.append,
                                  monotonic=clock, sleep=clock.sleep)
        self.assertIs(opened.screen, run)
        self.assertEqual(keys, ["meta_l-r"])
        self.assertEqual(clock(), 0.25)
        autocomplete = self.frames["xp-run-autocomplete"]
        opened = dialogs.open_run("xp", lambda: autocomplete, keys.append)
        self.assertIs(opened.screen, autocomplete)
        self.assertEqual(keys, ["meta_l-r"])

    def test_xp_input_rechecks_autocomplete_and_focus(self):
        frames = iter(self.frames[name] for name in (
            "xp-run", "xp-run-autocomplete", "xp-run-unavailable"))
        sent = []
        for char in "De":
            self.assertTrue(dialogs.run_input("xp", frames.__next__, sent.append, char))
        self.assertFalse(dialogs.run_input("xp", frames.__next__, sent.append, "ret"))
        self.assertEqual(sent, ["D", "e"])

    def test_run_retries_unavailable_frames_without_authorizing_input(self):
        desktop, run = (self.frames[name] for name in ("98-desktop", "98-run"))
        grab = MagicMock(side_effect=[QmpError("capture"), desktop, OSError("capture"), run])
        clock = Clock()
        keys = []
        opened = dialogs.open_run("98se", grab, keys.append, timeout=0.5,
                                  monotonic=clock, sleep=clock.sleep)
        self.assertIs(opened.screen, run)
        self.assertEqual(clock(), 0.5)
        self.assertEqual(keys, ["meta_l-r"])
        with patch.object(dialogs.screens, "window_match") as match, \
                patch.object(dialogs, "run_desktop") as desktop_match:
            self.assertFalse(dialogs.run_input("98se", lambda: None, keys.append, "ret"))
            failure = MagicMock(side_effect=OSError("capture"))
            self.assertIsNone(dialogs.open_run("98se", failure, keys.append, timeout=0.5,
                                               monotonic=clock, sleep=clock.sleep))
            self.assertEqual(failure.call_count, 3)
            match.assert_not_called()
            desktop_match.assert_not_called()
        self.assertEqual(keys, ["meta_l-r"])

    def test_run_checks_for_late_window_without_start_menu_fallback(self):
        desktop, run = (self.frames[name] for name in ("98-desktop", "98-run"))
        keys = []
        frames = iter((desktop, desktop, run))
        opened = dialogs.open_run("98se", frames.__next__, keys.append, timeout=0)
        self.assertIs(opened.screen, run)
        self.assertEqual(keys, ["meta_l-r"])

    def test_fallback_checks_menu_and_each_route_is_bounded(self):
        desktop, run, wizard = (self.frames[name] for name in ("98-desktop", "98-run", "98-wizard"))
        # Archived desktop and Run surround a simulated verified Start menu.
        menu = Canvas(640, 480, (0, 0, 0)).screen()
        for menu_frame, expected in (
                (menu, ["meta_l-r", "ctrl-esc", "r"]),
                (wizard, ["meta_l-r", "ctrl-esc"])):
            with self.subTest(keys=expected):
                keys = []
                clock = Clock()

                def grab():
                    if "r" in keys:
                        return run
                    return menu_frame if "ctrl-esc" in keys else desktop

                opened = dialogs.open_run("98se", grab, keys.append, timeout=0.5,
                                          start_menu=lambda frame: frame is menu,
                                          monotonic=clock, sleep=clock.sleep)
                self.assertEqual(keys, expected)
                if menu_frame is menu:
                    self.assertIs(opened.screen, run)
                    self.assertEqual(clock(), 0.5)
                else:
                    self.assertIsNone(opened)
                    self.assertEqual(clock(), 1.0)

    def test_withholds_input_on_unknown_screen_or_focus_loss(self):
        desktop, wizard = (self.frames[name] for name in ("98-desktop", "98-wizard"))
        keys = []
        self.assertIsNone(dialogs.open_run("98se-sl", lambda: desktop, keys.append))
        self.assertIsNone(dialogs.open_run("98se", lambda: wizard, keys.append))
        self.assertIsNone(dialogs.open_run("98se", MagicMock(side_effect=QmpError("capture")),
                                           keys.append, timeout=0))
        self.assertEqual(keys, [])
        frames = iter((desktop, wizard, wizard))
        opened = dialogs.open_run("98se", frames.__next__, keys.append, timeout=0,
                                  start_menu=lambda frame: self.fail("unexpected fallback"))
        self.assertIsNone(opened)
        self.assertEqual(keys, ["meta_l-r"])


class RigTests(unittest.TestCase):
    def test_boot(self):
        t = Clock()
        proc = Process()
        calls = []

        def query(remaining):
            calls.append(remaining)
            if len(calls) == 1:
                raise ConnectionRefusedError
            if len(calls) == 2:
                raise json.JSONDecodeError("partial QMP reply", "{", 0)
            return {"running": t() >= 2}

        budgets = []

        def read_new(remaining):
            budgets.append(remaining)
            return ["E0 BOOT 9x", "E0 READY\r\n"]

        ready = boot.ready_record(read_new, "E0 READY")
        value = boot.wait_ready(proc, query, serial_ready=ready, timeout=3, clock=t, sleep=t.sleep)
        self.assertEqual(value, boot.Readiness("SERIAL", 2))
        self.assertEqual(budgets, [1])
        value = boot.wait_ready(proc, query, screen_ready=lambda seconds: True,
                                timeout=3, clock=t, sleep=t.sleep)
        self.assertEqual(value.status, "SCREEN")
        value = boot.wait_ready(proc, query, screen_ready=lambda seconds: False,
                                timeout=2, clock=t, sleep=t.sleep)
        self.assertEqual(value, boot.Readiness("TIMEOUT", 2))
        t = Clock()
        attempts = []

        def transient(remaining):
            attempts.append(remaining)
            if len(attempts) == 1:
                raise BlockingIOError
            return True

        running = lambda remaining: {"running": True}
        self.assertEqual(boot.wait_ready(proc, running, serial_ready=transient, timeout=3,
                                         clock=t, sleep=t.sleep), boot.Readiness("SERIAL", 1))
        byte_ready = boot.ready_record(lambda remaining: [bytes(str(remaining), "ascii") + b"\r\n"], "0")
        self.assertEqual(boot.wait_ready(proc, running, serial_ready=byte_ready, timeout=0,
                                         clock=t, sleep=t.sleep), boot.Readiness("SERIAL", 0))
        with patch.object(boot.qemuguest, "qmp", return_value={"running": True}) as query:
            self.assertEqual(boot.wait_ready(proc, boot.qmp_status(1122), screen_ready=lambda wait: True,
                                             timeout=0, clock=t, sleep=t.sleep).status, "SCREEN")
            self.assertEqual(query.call_args.kwargs["transaction_timeout"], 0.2)
        proc.code = 1
        self.assertEqual(boot.wait_ready(proc, query, serial_ready=ready, clock=t, sleep=t.sleep).status, "EXITED")

    def test_qmp_status_applies_one_budget_to_connect_and_io(self):
        stamp = Clock()
        sock = MagicMock()
        sock.__enter__.return_value = sock

        def connect(address, *, timeout):
            self.assertEqual(timeout, 0.5)
            stamp.sleep(0.125)
            return sock

        with patch.object(boot.qemuguest.socket, "create_connection", side_effect=connect), \
                patch.object(boot.qemuguest.time, "monotonic", stamp):
            sock.recv.side_effect = [b'{"QMP":{}}\n{"return":{}}\n', b'{"return":{"running":true}}\n']
            self.assertEqual(boot.qmp_status(1122)(0.5), {"running": True})
            self.assertEqual(sock.settimeout.call_args.args, (0.375,))

            stamp.at = 0

            def late_greeting(*args):
                stamp.sleep(0.375)
                return b'{"QMP":{}}\n'

            sock.recv.side_effect = late_greeting
            sock.sendall.reset_mock()
            observed = boot.wait_ready(Process(), boot.qmp_status(1122), screen_ready=lambda wait: True,
                                       timeout=0.5, clock=stamp, sleep=stamp.sleep)
            self.assertEqual(observed, boot.Readiness("TIMEOUT", 0.5))
            sock.sendall.assert_not_called()

    def test_dialogs(self):
        bg = window("System Properties", "Ignore Continue anyway OK", 2)
        active = window("Hardware Installation", "Continue anyway", 3)
        keys = []
        gone = lambda observation: observation is bg
        self.assertFalse(dialogs.keyed_close("xp-hardware-install", bg, lambda: active, keys.append, dialog_gone=gone))
        self.assertFalse(dialogs.keyed_close("xp-hardware-install", active, lambda: bg, keys.append, dialog_gone=gone))
        moved_from = replace(active, position=(40, 40))
        moved_to = replace(active, position=(50, 50))
        self.assertFalse(dialogs.keyed_close("xp-hardware-install", moved_from, lambda: moved_to, keys.append, dialog_gone=gone))
        self.assertFalse(dialogs.keyed_close("xp-hardware-install", active, lambda: active, keys.append, dialog_gone=gone))
        self.assertTrue(dialogs.keyed_close("xp-hardware-install", active,
                                            iter((active, bg)).__next__, keys.append, dialog_gone=gone))
        self.assertEqual(keys, ["alt-c", "alt-c"])
        missing = window("D:\\TEST", "Windows cannot find D:\\TEST. OK", 4)
        self.assertFalse(dialogs.keyed_close("xp-run-cannot-find", missing, lambda: missing, keys.append))
        self.assertTrue(dialogs.keyed_close("xp-run-cannot-find", missing, iter((missing, bg)).__next__,
                                            keys.append, missing_name="D:\\TEST", dialog_gone=gone))
        self.assertFalse(dialogs.keyed_close("xp-run-cannot-find", missing, lambda: bg,
                                             keys.append, missing_name="D:\\TEST", dialog_gone=gone))
        self.assertEqual(keys, ["alt-c", "alt-c", "ret"])

        seen = dialogs.observe(lambda: active.screen, lambda s: ("Hardware Installation", s),
                               lambda s: "Continue anyway")
        self.assertEqual(seen, active)
        empty = dialogs.observe(lambda: active.screen, lambda screen: ("short",), lambda body: "unused")
        self.assertEqual((empty.title, empty.body, empty.text), ("", None, ""))
        signing = window("Driver Signing Options", "Ignore. Install the software anyway. OK", 5)
        selected = window(signing.title, signing.text, 6)
        selected_radio = lambda observed: observed is selected
        keys.clear()
        self.assertFalse(dialogs.keyed_close("xp-signing-ignore", signing, lambda: signing, keys.append))
        self.assertFalse(dialogs.keyed_close("xp-signing-ignore", signing, lambda: signing, keys.append,
                                             ignore_selected=selected_radio, dialog_gone=lambda observation: False))
        self.assertEqual(keys, ["alt-i"])
        for final, closed in ((selected, False), (bg, True)):
            self.assertEqual(dialogs.keyed_close("xp-signing-ignore", signing,
                                                  iter((signing, selected, selected, final)).__next__,
                                                  keys.append, ignore_selected=selected_radio,
                                                  dialog_gone=lambda observation: observation is bg), closed)
        self.assertEqual(keys, ["alt-i", "alt-i", "ret", "alt-i", "ret"])
        self.assertFalse(dialogs.keyed_close("xp-signing-ignore", selected,
                                             iter((selected, bg)).__next__, keys.append,
                                             ignore_selected=selected_radio,
                                             dialog_gone=lambda observation: False))
        with TemporaryDirectory() as root:
            evidence = dialogs.capture_unknown(bg, root)
            image, title, body = (Path(root, file) for file in evidence)
            self.assertTrue(image.read_bytes().startswith(b"\x89PNG"))
            self.assertEqual(title.read_text(encoding="utf-8"), bg.title)
            self.assertEqual(body.read_text(encoding="utf-8"), bg.text)

    def test_xp_hardware_keys_defer_for_connection_wizard(self):
        hardware = window("Found New Hardware Wizard", "Cancel", 3)
        welcome = window("New Connection Wizard", "Welcome to the New Connection Wizard. Cancel", 4)
        refresh = MagicMock(return_value=hardware)
        press = MagicMock()
        self.assertEqual(dialogs.xp_fnh_key(welcome, refresh, press, "ret"), "DEFERRED")
        refresh.assert_not_called()

        canvas = Canvas(420, 200, (20, 30, 40))
        canvas.rect(95, 10, 245, 23, (0, 85, 229))
        pixels = bytes((0, 85, 229)) * 150
        template = (((0, 0), pixels[:36].hex(), ((0, 0, 150, 13),),
                     sha256(pixels * 13).hexdigest()),)
        with patch.dict(templates.screens.WINDOW_TEMPLATES, {"xp-new-connection": template}):
            stolen = replace(hardware, screen=canvas.screen())
            refresh.return_value = stolen
            self.assertEqual(dialogs.xp_fnh_key(hardware, refresh, press, "ret"), "DEFERRED")
            self.assertFalse(dialogs.keyed_close("xp-fnh-cancel", hardware, refresh, press,
                                                dialog_gone=lambda active: not active.title))
            self.assertEqual(dialogs.xp_fnh_key(stolen, refresh, press, "ret"), "DEFERRED")

            refresh.return_value = replace(hardware, title="", body=None)
            self.assertEqual(dialogs.xp_fnh_key(hardware, refresh, press, "ret"), "UNCONFIRMED")
            press.assert_not_called()
            refresh.return_value = hardware
            self.assertEqual(dialogs.xp_fnh_key(hardware, refresh, press, "ret"), "SENT")
            press.assert_called_once_with("ret")

    def test_xp_hardware_key_rejects_unavailable_screen(self):
        hardware = window("Found New Hardware Wizard", "Cancel", 3)
        grab = MagicMock(side_effect=OSError("capture failed"))
        unavailable = dialogs.observe_run("xp", grab)
        self.assertIsNone(unavailable.screen)
        self.assertFalse(unavailable.trusted)
        refresh = MagicMock(return_value=unavailable)
        press = MagicMock()

        self.assertEqual(dialogs.xp_fnh_key(unavailable, refresh, press, "ret"), "UNCONFIRMED")
        refresh.assert_not_called()
        self.assertEqual(dialogs.xp_fnh_key(hardware, refresh, press, "ret"), "UNCONFIRMED")
        refresh.assert_called_once_with()
        press.assert_not_called()

    def test_dialog_close_rejects_failed_observations(self):
        active = window("Hardware Installation", "Continue anyway", 3)
        detector = MagicMock()
        unavailable = dialogs.observe(lambda: None, detector, str)
        detector.assert_not_called()
        with TemporaryDirectory() as root:
            self.assertEqual(dialogs.capture_unknown(unavailable, root), [])
            self.assertEqual(list(Path(root).iterdir()), [])

        grab = lambda: active.screen
        ocr_failed = MagicMock(side_effect=OSError("OCR failed"))
        observations = (
            unavailable,
            dialogs.observe(grab, lambda s: None, str),
            dialogs.observe(grab, MagicMock(side_effect=RuntimeError("foreground failed")), str),
            dialogs.observe(grab, lambda s: ("System Properties", s), ocr_failed),
            dialogs.observe(grab, lambda s: ("System Properties", s), lambda body: None),
        )
        for i, observed in enumerate(observations):
            with self.subTest(observation=i):
                press = MagicMock()
                gone = MagicMock(return_value=True)
                self.assertFalse(observed.trusted)
                self.assertFalse(dialogs.keyed_close("xp-hardware-install", active,
                                                     iter((active, observed)).__next__, press,
                                                     dialog_gone=gone))
                press.assert_called_once_with("alt-c")
                gone.assert_not_called()

        desktop = dialogs.observe(grab, lambda s: ("Desktop", None), str)
        press = MagicMock()
        self.assertTrue(dialogs.keyed_close("xp-hardware-install", active,
                                            iter((active, desktop)).__next__, press,
                                            dialog_gone=lambda observed: observed is desktop))
        press.assert_called_once_with("alt-c")

    def test_9x_foreground_crop(self):
        c = Canvas(150, 90, (0, 0, 0))
        c.rect(14, 10, 133, 50, (255, 255, 255))
        c.rect(16, 10, 131, 28, (0, 0, 128))
        c.rect(16, 28, 131, 50, (192, 192, 192))
        c.rect(132, 10, 133, 50, (128, 128, 128))
        c.rect(16, 50, 131, 51, (128, 128, 128))
        shot = c.screen()
        title, body, position = dialogs.foreground9x(shot, lambda s: "Insert Disk")
        self.assertEqual((title, body.w, body.h), ("Insert Disk", 115, 22))
        self.assertEqual(position, (16, 10))
        self.assertIsNone(dialogs.foreground9x(Canvas(150, 90, (0, 0, 128)).screen(), str))
        for value in (None, b"Insert Disk"):
            with self.subTest(caption_ocr=value):
                caption_ocr = MagicMock(return_value=value)
                observed = dialogs.observe(lambda: shot,
                                           lambda s: dialogs.foreground9x(s, caption_ocr), str)
                caption_ocr.assert_called_once()
                self.assertIs(observed.screen, shot)
                self.assertEqual(observed.title, "")
                self.assertFalse(observed.trusted)

    def test_9x_caption_and_crop_bounds(self):
        shot = Canvas(150, 90, (255, 255, 255)).screen()
        band = (80, 16, 131)
        self.assertEqual(dialogs.caption9x(shot, band), "")
        with patch.object(dialogs.screens, "titlebar", return_value=band):
            self.assertIsNone(dialogs.foreground9x(shot, str))
        for box in ((0, 80, 100, 91), (0, 0, 151, 89), (0, -1, 100, 89), (3, 0, 3, 89)):
            with self.subTest(box=box), self.assertRaises(ValueError):
                dialogs.crop(shot, *box)
        pixel = dialogs.crop(shot, 149, 89, 150, 90)
        self.assertEqual((pixel.w, pixel.h, pixel.rgb), (1, 1, b"\xff\xff\xff"))

    def test_focused_path_requires_post_enter_acceptance(self):
        path = "D:\\WIN98"
        field = "Copy files from"
        for next_state in ("Copying Files...", "Path not found", "Insert Disk", None):
            with self.subTest(next_state=next_state):
                keys = []
                entered = []
                identify = lambda: ("Insert Disk", field, "".join(entered))

                def confirm_accepted():
                    self.assertEqual(keys, ["home", "shift-end", "ret"])
                    self.assertEqual("".join(entered), path)
                    return next_state == "Copying Files..."

                self.assertEqual(dialogs.write_focused_path(identify, "Insert Disk", field, path,
                                                            keys.append, entered.append,
                                                            confirm_accepted=confirm_accepted),
                                 next_state == "Copying Files...")
        press = MagicMock()
        confirm_accepted = MagicMock()
        self.assertFalse(dialogs.write_focused_path(identify, "Run", field, path, press,
                                                   entered.append, confirm_accepted=confirm_accepted))
        press.assert_not_called()
        confirm_accepted.assert_not_called()

    def test_9x_caption_guards(self):
        c = Canvas(240, 90, (0, 0, 128))
        c.rect(18, 13, 19, 15, (255, 255, 255))
        c.rect(20, 13, 21, 14, (255, 255, 255))
        mask = sha1(b"101/100").hexdigest()
        band = (10, 16, 231)
        with patch.dict(dialogs.CAPTIONS_9X, {mask: "Insert Disk"}):
            self.assertEqual(dialogs.caption9x(c.screen(), band), "Insert Disk")
        with patch.object(dialogs.screens, "window_match", return_value=(18, 13)):
            self.assertEqual(dialogs.caption9x(c.screen(), band), "Add New Hardware Wizard")
        with patch.object(dialogs.screens, "window_match", return_value=(28, 13)):
            self.assertEqual(dialogs.caption9x(c.screen(), band), "")

    def test_wizard_page_inventory(self):
        pages = [
            ("Copying Files...", "Copy files from", "copy-files"),
            ("Copying Files...", "Source: Destination:", "copy-progress"),
            ("Insert Disk", "Insert the Windows 98 CD-ROM. OK", "insert-disk"),
            ("System Settings Change", "Restart your computer now? Yes No", "restart"),
            ("System Settings Change", "", "restart-progress"),
            ("Install From Disk", "Copy manufacturer's files from", "select-disk"),
            ("Select Device", "Select the device; Manufacturer; Have Disk", "select-driver"),
            ("New Hardware Found", "", "hardware-searching"),
            ("Add New Hardware Wizard", "Windows was unable to locate a driver. Click Next.", "no-driver-next"),
            ("Add New Hardware Wizard", "Unknown Device. Windows has not installed a driver", "finish-no-driver"),
            ("Add New Hardware Wizard", "Windows was unable to locate the software for this device. Click Finish.",
             "finish-no-software"),
            ("Add New Hardware Wizard", "Windows has finished installing the software", "finish"),
            ("Add New Hardware Wizard", "Windows found an updated driver", "updated-driver"),
            ("Add New Hardware Wizard", "Windows is now ready to install", "driver-ready"),
            ("Add New Hardware Wizard", "Windows driver file search", "wizard-progress"),
            ("Add New Hardware Wizard", "Windows encountered an error. Error code", "install-error"),
            ("Add New Hardware Wizard", "Search for driver files. Specify a location", "search-locations"),
            ("Add New Hardware Wizard", "Search for the best driver. Display a list", "search-choice"),
            ("Add New Hardware Wizard", "StoreJet. Automatic search for a better driver. Specify the location", "me-search-choice"),
            ("Add New Hardware Wizard", "Windows searches for new drivers for StoreJet", "welcome"),
        ]
        self.assertEqual({row[2] for row in pages}, {page.name for page in wizard9x.PAGES})
        for title, text, name in pages:
            with self.subTest(name=name):
                self.assertEqual(wizard9x.match(window(title, text)).name, name)
                self.assertIsNone(wizard9x.match(window("Unrelated", text)))

    def test_fuzzy_wizard_copy_and_conflicting_pages(self):
        title = "Add New Hardware Wizard"
        match = lambda text: wizard9x.match(window(title, text))
        self.assertEqual(match('Windows will search for drivers. Specify a Jocatio. CD ROM drive').name,
                         "search-locations")
        self.assertEqual(match("Windows has foond an updatcd driver").name, "updated-driver")
        self.assertIsNone(match("Windows has installed a driver"))
        self.assertIsNone(match("Windows is ready to install. Windows found an updated driver"))
        self.assertIsNone(match("Windows was unable to locate a driver. Click Next or Finish."))

    def test_unknown_wizard_can_recover_but_moved_wizard_expires_ownership(self):
        with TemporaryDirectory() as root:
            walker = wizard9x.Wizard(subject="Audio", directory=root)
            keys = []
            title = "Add New Hardware Wizard"
            welcome = replace(window(title, "This wizard searches for Audio", 1), position=(69, 69))
            ready = replace(window(title, "Windows is now ready to install", 2), position=(69, 69))
            self.assertEqual(walker.step(welcome, lambda: welcome, keys.append).status, "ADVANCED")
            unknown = window(title, "", 3)
            self.assertEqual(walker.step(unknown, lambda: unknown, keys.append).status, "UNKNOWN")
            self.assertEqual(walker.step(ready, lambda: ready, keys.append).status, "ADVANCED")
            moved = replace(ready, position=(70, 69))
            self.assertEqual(walker.step(moved, lambda: moved, keys.append).status, "FOREIGN")
            self.assertEqual(walker.step(ready, lambda: ready, keys.append).status, "FOREIGN")
            self.assertEqual(keys, ["ret", "ret"])

    def test_wizard_progression_and_focus(self):
        title = "Add New Hardware Wizard"
        with TemporaryDirectory() as root:
            walk = wizard9x.Wizard(subject="StoreJet", directory=root, manual=True)
            keys = []

            def step(message, index, active=title, refresh=None, **options):
                observed = window(active, message, index)
                return walk.step(observed, refresh or (lambda: observed), keys.append, **options)

            self.assertEqual(step("This wizard searches for printer", 0).status, "FOREIGN")
            self.assertEqual(step("Searching for drivers", 0, "New Hardware Found").status, "FOREIGN")
            self.assertEqual(step("This wizard searches for StoreJet", 1).key, "ret")
            self.assertEqual(step("This wizard searches for StoreJet", 1).status, "STUCK")
            choice = "Search for the best driver. Display a list"
            self.assertEqual(step(choice, 2).status, "UNKNOWN")
            self.assertEqual(step(choice, 2, manual_selected=False).key, "alt-d")
            self.assertEqual(step(choice, 2, manual_selected=True).key, "ret")
            self.assertEqual(step(choice, 2, manual_selected=True).status, "STUCK")
            self.assertEqual(step("Updated driver found", 3).status, "UNKNOWN")
            self.assertEqual(step("Updated driver found", 3, updated_selected=False).key, "alt-t")
            self.assertEqual(step("Updated driver found", 3, updated_selected=True).key, "ret")
            self.assertEqual(step("Copy files from", 4, "Copying Files...",
                                  set_source=lambda window, refresh: True).key, "source")
            finish = "Windows has finished installing the software that your new hardware device requires."
            self.assertEqual(step(finish, 5, refresh=lambda: window("Insert Disk", "Insert the CD", 5)).status, "CHANGED")
            self.assertEqual(step(finish, 5).status, "FINISHED")
            self.assertEqual(step("Unreadable page", 5).status, "UNKNOWN")
            self.assertEqual(step(finish, 6).status, "WAIT")
            restart = step("Restart your computer? Yes No", 6, "System Settings Change")
            self.assertEqual(restart.key, "alt-n")
            self.assertFalse(restart.restart_pending)
            moved = replace(window("System Settings Change", "Restart your computer? Yes No", 7),
                            position=(50, 60))
            self.assertEqual(walk.step(moved, lambda: moved, keys.append).status, "FOREIGN")
            self.assertEqual(keys, ["ret", "alt-d", "ret", "alt-t", "ret", "ret", "alt-n"])

    def test_update_wizard_uses_literal_subject_and_normalized_media_prompt(self):
        with TemporaryDirectory() as root:
            t = Clock()
            walk = wizard9x.Wizard(subject="USB Audio", directory=root, media_prompt=r"insert the windows 98 cd",
                                   wait_timeout=2, clock=t)
            keys = []

            def step(title, text, position=None, **kwargs):
                observed = replace(window(title, text), position=position)
                return walk.step(observed, lambda: observed, keys.append, **kwargs)

            update = "Update Device Driver Wizard"
            welcome = "This wizard searches for updated drivers for: {} A device driver is software."
            self.assertEqual(step(update, welcome.format("Printer")).status, "FOREIGN")
            self.assertEqual(step(update, welcome.format("USB Audio")).key, "ret")
            choice = ("Search for a better driver than the one your device is using now. "
                      "Display a list of all the drivers in a specific location.")
            self.assertEqual(step(update, choice, manual_selected=False).key, "ret")
            self.assertEqual(step("Insert Disk", "Insert the wrong disk. OK").status, "UNKNOWN")
            self.assertEqual(step("Insert Disk", "Insert the Windows\n98 CD. OK").key, "ret")
            restart = "Restart your computer? Yes No"
            self.assertEqual(step("System Settings Change", restart).status, "FOREIGN")
            self.assertEqual(step(update, "Windows has finished installing the software").key, "ret")
            self.assertEqual(step("System Settings Change", restart).key, "alt-n")
            self.assertEqual(step("System Settings Change", restart).status, "WAIT")
            t.sleep(2)
            self.assertEqual(step("System Settings Change", restart).status, "STUCK")
            self.assertEqual(keys, ["ret", "ret", "ret", "ret", "alt-n"])

    def test_wizard_search_configuration_then_next(self):
        with TemporaryDirectory() as root:
            walk = wizard9x.Wizard(subject="USB Audio", directory=root)
            keys = []
            welcome = replace(window("Add New Hardware Wizard", "This wizard searches for USB Audio", 1),
                              position=(69, 69))
            search = replace(window(welcome.title, "Windows will search for drivers. Specify a location", 2),
                             position=welcome.position)
            walk.step(welcome, lambda: welcome, keys.append)
            locations = []
            self.assertEqual(walk.step(search, lambda: search, keys.append).status, "UNKNOWN")
            self.assertEqual(keys, ["ret"])

            def prepare(window, refresh):
                locations.append(window)
                return True

            self.assertEqual(walk.step(search, lambda: search, keys.append, configure_search=prepare).key,
                             "configure-search")
            unreadable = replace(search, body=None)
            self.assertEqual(walk.step(unreadable, lambda: unreadable, keys.append).status, "UNKNOWN")
            self.assertEqual(walk.step(search, lambda: search, keys.append, configure_search=prepare).key, "ret")
            self.assertEqual(locations, [search])
            self.assertEqual(keys, ["ret", "ret"])

    def test_wizard_ownership_progress_and_capture(self):
        with TemporaryDirectory() as root:
            stamp = Clock()
            walk = wizard9x.Wizard(subject="Audio (Test)+", directory=root, wait_timeout=2, clock=stamp)
            keys = []
            title = "Add New Hardware Wizard"
            prefix = "Windows has found the following new hardware: "
            suffix = (" Windows can automatically search for and install software. "
                      "Automatic search for a better driver. Specify the location.")

            def step(title, text, marker=0, **kw):
                observed = window(title, text, marker)
                return walk.step(observed, lambda: observed, keys.append, **kw)

            self.assertEqual(step("New Hardware Found", "").status, "WAIT")
            foreign = step(title, prefix + "Printer" + suffix + " Audio (Test)+", manual_selected=False)
            self.assertEqual(foreign.status, "FOREIGN")
            self.assertEqual(step("New Hardware Found", "").status, "FOREIGN")
            self.assertEqual(step(title, None).status, "UNKNOWN")
            self.assertEqual(step(title, prefix + "Audio (Test)+" + suffix, manual_selected=False).key, "ret")
            self.assertEqual(step("New Hardware Found", "", 1).status, "WAIT")
            stamp.sleep(2)
            self.assertEqual(step("Other Window", "").status, "UNKNOWN")
            stuck = step("New Hardware Found", "", 2)
            self.assertEqual(stuck.status, "STUCK")
            for failure in (foreign, stuck):
                self.assertEqual(len(failure.evidence), 3)
                self.assertTrue(all((Path(root) / path).is_file() for path in failure.evidence))
            self.assertEqual(keys, ["ret"])

    def test_wizard_bounds_alternating_pages(self):
        with TemporaryDirectory() as root:
            walk = wizard9x.Wizard(subject="Audio", directory=root)
            keys = []
            title = "Add New Hardware Wizard"
            welcome = window(title, "This wizard searches for Audio", 1)
            next_page = window(title, "Windows is now ready to install", 2)
            walk.step(welcome, lambda: welcome, keys.append)
            for marker in range(2, 49):
                for base in (next_page, welcome):
                    screen = window(base.title, base.text, marker)
                    self.assertEqual(walk.step(screen, lambda: screen, keys.append).status, "ADVANCED")
            next_page = window(title, next_page.text, 49)
            self.assertEqual(walk.step(next_page, lambda: next_page, keys.append).status, "ADVANCED")
            next_page = window(title, next_page.text, 50)
            self.assertEqual(walk.step(next_page, lambda: next_page, keys.append).status, "STUCK")
            self.assertEqual(len(keys), 96)

    def test_shutdown(self):
        proc, stamp = Process(), Clock()
        event = {"event": "SHUTDOWN", "data": {"reason": "guest-shutdown"}}

        class Monitor:
            def final_event(self, timeout):
                return shutdown.EventObservation("EVENT", event)

        commands = []

        def shell(command):
            commands.append(command)
            proc.code = 0

        for guest in ("98se", "me", "xp"):
            proc.code = None
            value = shutdown.shutdown(guest, proc, Monitor(), run_command=shell)
            self.assertEqual(value.status, "GUEST-SHUTDOWN")
        self.assertEqual(commands, list(shutdown.COMMANDS.values()))
        proc.code = None
        self.assertEqual(shutdown.shutdown("me", proc, Monitor(), timeout=1, clock=stamp,
                                           sleep=stamp.sleep).status, "TIMEOUT")
        value = shutdown.shutdown("me", proc, Monitor(), timeout=1, clock=stamp, sleep=stamp.sleep,
                                  force=lambda: setattr(proc, "code", 0))
        self.assertEqual(value.status, "FORCED")
        proc.code = 7
        self.assertEqual(shutdown.shutdown("xp", proc, Monitor()).status, "GUEST-SHUTDOWN")
        self.assertFalse(shutdown.clean_guest(proc.code, event))
        proc.code = None

        def request_force():
            def delayed_poll():
                return 9 if stamp() >= 4 else None
            proc.poll = delayed_poll

        value = shutdown.shutdown("me", proc, Monitor(), timeout=0, clock=stamp,
                                  sleep=stamp.sleep, force=request_force)
        self.assertEqual((value.status, value.exit_code), ("FORCED", 9))
        proc = Process()
        value = shutdown.shutdown("me", proc, Monitor(), timeout=0, force_timeout=1,
                                  clock=stamp, sleep=stamp.sleep, force=lambda: None)
        self.assertEqual((value.status, value.event), ("FORCE-FAILED", event))
        value = shutdown.shutdown("me", proc, Monitor(), timeout=0, clock=stamp, sleep=stamp.sleep)
        self.assertEqual((value.status, value.event), ("TIMEOUT", event))
        with self.assertRaises(ValueError):
            shutdown.shutdown("invalid", proc, Monitor())
        with self.assertRaises(ValueError):
            shutdown.shutdown("me", proc, Monitor(), timeout=-1)
        proc.code = 0
        event["data"]["reason"] = "host-qmp-quit"
        self.assertEqual(shutdown.shutdown("xp", proc, Monitor()).status, "UNCONFIRMED")

    def test_requested_guest_reset_is_distinct_from_power_off(self):
        proc = Process()
        proc.code = 0
        monitor = MagicMock()
        reset = {"event": "SHUTDOWN", "data": {"guest": True, "reason": "guest-reset"}}
        monitor.final_event.return_value = shutdown.EventObservation("EVENT", reset)
        self.assertEqual(shutdown.shutdown("98se", proc, monitor, restart=True).status, "GUEST-RESET")
        self.assertEqual(shutdown.shutdown("98se", proc, monitor).status, "UNCONFIRMED")
        self.assertFalse(shutdown.clean_guest(0, reset))
        for code, event in ((1, reset), (0, None), (0, {"event": "RESET", "data": reset["data"]}),
                            (0, {"event": "SHUTDOWN", "data": {"guest": False, "reason": "guest-reset"}}),
                            (0, {"event": "SHUTDOWN", "data": {"guest": True, "reason": "guest-shutdown"}})):
            with self.subTest(code=code, event=event):
                proc.code = code
                monitor.final_event.return_value = shutdown.EventObservation("EVENT", event)
                self.assertEqual(shutdown.shutdown("98se", proc, monitor, restart=True).status, "UNCONFIRMED")

    def test_shutdown_observes_exit_at_the_force_boundary(self):
        proc = Process()
        event = {"event": "SHUTDOWN", "data": {"reason": "guest-shutdown"}}
        monitor = MagicMock()
        monitor.final_event.return_value = shutdown.EventObservation("EVENT", event)
        force = MagicMock()
        with patch.object(proc, "poll", side_effect=[None, 0]):
            observed = shutdown.shutdown("xp", proc, monitor, timeout=0, force=force)
        self.assertEqual((observed.status, observed.exit_code), ("GUEST-SHUTDOWN", 0))
        force.assert_not_called()

        for request in (lambda: False, MagicMock(side_effect=ProcessLookupError)):
            with patch.object(proc, "poll", side_effect=[None, None, 0]):
                observed = shutdown.shutdown("xp", proc, monitor, timeout=0, force=request)
            self.assertEqual((observed.status, observed.exit_code), ("GUEST-SHUTDOWN", 0))

    def test_shutdown_event_reader_reports_failure_and_closes_on_start_error(self):
        client, server = socket.socketpair()
        with client, server:
            server.sendall(b'{"QMP":{}}\n{"return":{}}\n')
            with patch.object(shutdown.socket, "create_connection", return_value=client), \
                    patch.object(shutdown.Thread, "start", side_effect=RuntimeError("cannot start")):
                with self.assertRaisesRegex(RuntimeError, "cannot start"):
                    shutdown.ShutdownEvents(4321)
                self.assertEqual(client.fileno(), -1)

        monitor = shutdown.ShutdownEvents.__new__(shutdown.ShutdownEvents)
        monitor.error = None
        monitor._error_lock = Lock()
        monitor.stop = Event()
        monitor.message = MagicMock(side_effect=RuntimeError("reader failure"))
        monitor.read()
        monitor._record_error(OSError("cleanup failure"))
        self.assertEqual(str(monitor.error), "reader failure")

    def test_shutdown_events_wire(self):
        client, server = socket.socketpair()
        with client, server:
            server.sendall(b'{"QMP":{}}\n{"return":{}}\n'
                           b'{"event":"SHUTDOWN","data":{"reason":"guest-shutdown"}}\n')
            server.shutdown(socket.SHUT_WR)
            with patch.object(shutdown.socket, "create_connection", return_value=client):
                with shutdown.ShutdownEvents(4321) as monitor:
                    self.assertEqual(monitor.final_event(1).event["data"]["reason"], "guest-shutdown")
                    self.assertIsNone(monitor.error)
                    self.assertIn(b"qmp_capabilities", server.recv(256))

    def test_shutdown_pending_absent_and_monitor_failure(self):
        client, server = socket.socketpair()
        with client, server:
            server.sendall(b'{"QMP":{}}\n{"return":{}}\n')
            with patch.object(shutdown.socket, "create_connection", return_value=client):
                with shutdown.ShutdownEvents(4321) as monitor:
                    self.assertEqual(monitor.final_event(0).state, "PENDING")
                self.assertFalse(monitor.thread.is_alive())
                self.assertEqual(monitor.final_event(0).state, "ABSENT")

        client, server = socket.socketpair()
        with client, server:
            server.sendall(b'{"QMP":{}}\n{"return":{}}\ninvalid\n')
            with patch.object(shutdown.socket, "create_connection", return_value=client):
                with shutdown.ShutdownEvents(4321) as monitor:
                    proc = Process()
                    proc.code = 0
                    value = shutdown.shutdown("xp", proc, monitor)
                    self.assertEqual((value.status, value.event_state), ("UNCONFIRMED", "ABSENT"))
                    self.assertIn("Expecting value", value.monitor_error)

    def test_shutdown_close_remains_bounded(self):
        from unittest.mock import Mock

        monitor = shutdown.ShutdownEvents.__new__(shutdown.ShutdownEvents)
        monitor.error = None
        monitor._error_lock = Lock()
        monitor.stop = Event()
        monitor.thread = Mock()
        monitor.thread.is_alive.return_value = True
        monitor.socket = Mock()
        monitor.socket.shutdown.side_effect = OSError("socket refused")
        monitor.__exit__(None, None, None)
        monitor.thread.join.assert_called_once_with(2)
        monitor.socket.close.assert_called_once()
        self.assertEqual(str(monitor.error), "socket refused")

    def test_volume_and_gate(self):
        used = []
        queried = []
        mask = sum(1 << (ord(letter) - ord("A")) for letter in "ABCDEF")

        def kind(root):
            queried.append(root)
            return {"C": 3, "D": 2, "E": 2, "F": 5}[root[0]]

        def probe(root):
            used.append(root)
            return root

        self.assertEqual(volprobe.probe_volumes(mask, kind, probe, ready_media=("E", "A", "Z")),
                         {"C": "C:\\", "E": "E:\\"})
        self.assertEqual(queried, ["C:\\", "D:\\", "E:\\", "F:\\"])
        self.assertEqual(used, ["C:\\", "E:\\"])
        self.assertEqual(volprobe.probe_volumes(mask, kind, probe, start="D"), {})
        for status, changes in ((1, 3), (3, 5), (0, 0), (0, None), (None, 4), (False, 2)):
            self.assertEqual(gate.apply_gate(gate.install_gate(status, changes), "FAIL"), "RIG")
        self.assertEqual(gate.apply_gate(gate.install_gate(0, 1), "PASS"), "PASS")

    def test_volume_probe_isolates_failures_and_drive_types(self):
        mask = sum(1 << (ord(letter) - ord("A")) for letter in "ABCDEGH")
        errors, asked = {}, []

        def kind(root):
            asked.append(root[0])
            if root[0] == "C":
                raise OSError("drive type failed")
            return {"D": 2, "E": 6, "G": 4, "H": 3}[root[0]]

        def probe(root):
            if root[0] == "D":
                raise OSError("media probe failed")
            return root[0]

        self.assertEqual(volprobe.probe_volumes(mask, kind, probe, ready_media="D", errors=errors),
                         {"E": "E", "H": "H"})
        self.assertEqual(asked, list("CDEGH"))
        self.assertEqual({key: str(exc) for key, exc in errors.items()},
                         {"C": "drive type failed", "D": "media probe failed"})

    def test_helper_reader_transports(self):
        with TemporaryDirectory() as root:
            serial, debug, archive = (Path(root, name) for name in ("serial", "debug", "archive"))
            serial.write_bytes(b"E0 BOOT nt\nE0 HB 10 01:00:00\nincomplete")
            framed = frame(b"E0 BOOT 9x\n")
            debug.write_bytes(framed[:9] + b"ASCII driver chatter\n" + framed[9:] +
                              frame(b"E0 SD MARK 1\n") + frame(b"partial"))
            for transport, first, second in (
                ("e9", "E0 BOOT 9x", "E0 SD MARK 1"),
                ("com1", "E0 BOOT nt", "E0 HB 10 01:00:00"),
            ):
                with self.subTest(transport=transport):
                    archive.unlink(missing_ok=True)
                    if transport == "com1":
                        with debug.open("ab") as stream:
                            stream.write(frame(b"E0 HB 10 01:00:00\n"))
                    sampled = Event()
                    reader = judge.helper_reader(serial, debug, archive, transport=transport,
                                                 debug_log=lambda rows, at: sampled.set())
                    reader.start()
                    try:
                        self.assertTrue(sampled.wait(2))
                    finally:
                        reader.close()
                    rows, cutoff = reader.drain()
                    self.assertIsNotNone(cutoff)
                    self.assertEqual([line for _, line in rows], [first, second])
                    self.assertEqual([line for _, line in judge.timed_receipts(archive)], [first, second])
                    self.assertFalse(reader.drain()[0])

    def test_reader_keeps_host_block_out_of_liveness(self):
        with TemporaryDirectory() as root:
            serial, debug, archive = (Path(root, name) for name in ("serial", "debug", "timed"))
            stamp = Clock()
            sampled = Event()
            with serial.open("wb") as log:
                reader = judge.helper_reader(serial, debug, archive, transport="com1",
                                             clock=stamp, debug_log=lambda rows, at: sampled.set())
                reader.start()
                try:
                    for at in range(0, 36, 3):
                        stamp.at = at
                        log.write(f"E0 HB {at * 1000} 01:00:00\n".encode("ascii"))
                        log.flush()
                        sampled.clear()
                        while True:
                            self.assertTrue(sampled.wait(2))
                            if f"E0 HB {at * 1000} " in archive.read_text(encoding="ascii"):
                                break
                            sampled.clear()
                finally:
                    reader.close()
            j = judge.StallJudge("xp", "measured", archive=archive.name)
            self.assertEqual(j.poll(reader, lambda: (1, 2), lambda *a: None), "LIVE")
            self.assertEqual(j.heartbeats, 12)
            self.assertEqual(j.max_host_s, 3)
            self.assertEqual(j.verdict("PASS"), "INCOMPLETE")
            active = True

            def end(at, line):
                nonlocal active
                active = False

            j.advance([(j.last, "end")], j.last, lambda: (0, 0), end, active=lambda: active)
            self.assertEqual(j.verdict("PASS"), "PASS")

    def test_helper_relay_and_receipts(self):
        current_hash = "6997cc438f4a3b484c64a92d85576e2eb092344ba2adfc0d8d6da7a53bce873f"
        self.assertEqual(pins.current_helper_pin(), current_hash)
        current = pins.HELPER_RECEIPT_PREFIX + current_hash
        old = judge.OLD_HELPER_RECEIPT
        self.assertEqual(judge.helper_receipt_status(["E0 SETUP OK XP", current, current]), "CURRENT")
        self.assertEqual(judge.helper_receipt_status(["E0 SETUP OK XP", old]), "OLD")
        self.assertIsNone(judge.helper_receipt_status([old, current]))
        self.assertIsNone(judge.helper_receipt_status([pins.HELPER_RECEIPT_PREFIX + "0" * 64]))
        self.assertIsNone(judge.helper_receipt_status([]))

        rows = [(0, "E0 HB 0 00:00:00"), (2, "E0 SD TL quick"),
                (4, "E0 SD HELPER TREELEG quick exit 0"),
                (6, "E0 SD HELPER TREELEG capture launch failed 2"),
                (8, "E0 SD HELPER TREELEG snapshot status failed 6"),
                (9, "E0 HB 9000 00:00:09")]
        with TemporaryDirectory() as directory:
            archive = Path(directory, "helper.timed.tsv")
            archive.write_bytes("".join(f"{at}\t{line}\n" for at, line in rows).encode("ascii"))
            handled = []
            j = judge.StallJudge("xp", "measured", archive=archive.name)
            status = j.advance(judge.timed_receipts(archive), 9, lambda: (5, 1),
                               lambda at, line: handled.append((at, line)))
            self.assertEqual(status, "LIVE")
            self.assertEqual(handled, rows)
            self.assertEqual((j.heartbeats, j.max_guest_s, j.warnings), (2, 9, 1))

    def test_end_marker_closes_measurement(self):
        j = judge.StallJudge("xp", "measured", archive="helper.timed.tsv")
        markers = []
        records = [(0, "start"), (1, "end"), (60, "shutdown marker")]
        state = j.advance(records, 60, lambda: (1, 2), lambda at, line: markers.append(line),
                          active=lambda: "end" not in markers)
        self.assertEqual(state, "LIVE")
        self.assertEqual(markers, ["start", "end"])
        self.assertFalse(j.episodes)

    def test_judge_recovery_and_terminal(self):
        for name in ("98se", "me", "xp"):
            notes = []
            j = judge.StallJudge(name, "measured", archive="helper.timed.tsv")
            context = lambda: (3 + len(notes), 1)
            handle = lambda at, line: notes.append(line)
            j.advance([(0, "E0 HB 1 01:00:00")], 0, context, handle)
            disposition = j.advance([], 30, context, handle)
            if name == "xp":
                self.assertEqual(disposition, "TERMINAL")
                j.advance([(31, "resumed marker")], 31, context, handle)
                self.assertEqual(len(notes), 1)
                self.assertEqual(j.step_status(4, "PASS"), "STALL")
            else:
                self.assertEqual(disposition, "RECOVERY-WATCH")
                j.diagnose("FREEZE", ["freeze-regs.txt"])
                self.assertEqual(j.advance([(118, "resumed marker")], 118, context, handle), "LIVE")
                self.assertEqual(j.step_status(4, "PASS"), "STALL-RECOVERED")
                self.assertEqual(j.episodes[0]["duration_s"], 118)
                self.assertEqual(len(notes), 2)
            self.assertEqual(j.verdict("PASS"), "FAIL")
            self.assertEqual(j.verdict("RIG"), "RIG")

        j = judge.StallJudge("98se", "measured", archive="helper.timed.tsv")
        j.advance([(0, "start"), (36, "marker"), (37, "next")], 37, lambda: (4, 2), lambda *a: None)
        self.assertEqual(j.step_status(4, "PASS"), "STALL-RECOVERED")
        self.assertEqual(j.episodes[0]["evidence"], ["helper.timed.tsv"])
        self.assertEqual(j.advance([], 367, lambda: (5, 1), lambda *a: None), "TERMINAL")

    def test_heartbeat_bands_and_forensics(self):
        self.assertEqual([judge.band(x) for x in (4.999, 5, 29.999, 30)],
                         ["FINE", "WARNING", "WARNING", "STALL"])
        j = judge.StallJudge("me", "measured", archive="helper.timed.tsv")
        rows = [(1, "E0 HB 4294967000 01:00:00"), (2, "E0 HB 204 01:00:00"),
                (3, "E0 HB 5204 01:00:05"), (4, "E0 HB 35204 01:00:35")]
        j.advance(rows, 4, lambda: (1, 0), lambda *a: None)
        self.assertEqual((j.heartbeats, j.warnings, j.max_warning_s, j.max_guest_s), (4, 1, 5, 30))
        self.assertEqual(j.episodes[0]["source"], "heartbeat")
        j = judge.StallJudge("me", "measured", archive="helper.timed.tsv")
        j.advance([(1, "E0 HB 0 01:00:00"), (37, "E0 HB 42000 01:00:42")],
                  37, lambda: (1, 0), lambda *a: None)
        self.assertEqual(len(j.episodes), 1)
        self.assertEqual(j.episodes[0]["heartbeat_gap_s"], 42)
        self.assertEqual(j.episodes[0]["receipt_gap_s"], 36)
        self.assertEqual(j.episodes[0]["duration_s"], 42)
        samples = [dict(hlt=0, cpl=0, eip=0xc0010000 + i) for i in range(8)]
        self.assertEqual(judge.classify_stall(samples, [False, False], running=True), "FREEZE")
        self.assertEqual(judge.classify_stall(samples, [True, True], running=True), "MODAL-ERROR")
        samples[-1]["hlt"] = 1
        self.assertEqual(judge.classify_stall(samples, [True, False], running=True), "UNKNOWN")

    def test_judge_reconciles_long_heartbeat_gaps(self):
        for at, middle, expected in ((40, [], 1), (40, [(20, "marker")], 1), (10, [], 1)):
            with self.subTest(receipt_gap=at, intermediate=middle):
                j = judge.StallJudge("me", "boot", archive="archive")
                status = j.advance([(0, "E0 HB 0 00:00:00"), *middle,
                                    (at, "E0 HB 400000 00:06:40")], at,
                                   lambda: (0, 0), lambda *args: None)
                self.assertEqual(status, "TERMINAL")
                self.assertEqual(len(j.episodes), expected)
                self.assertEqual(j.episodes[0]["duration_s"], 400)
                self.assertFalse(j.episodes[0]["recovered"])
        j = judge.StallJudge("xp", "boot", archive="archive")
        j.advance([(0, "start")], 0, lambda: (0, 0), lambda *args: None)
        self.assertEqual(j.advance([], 30, lambda: (0, 0), lambda *args: None), "TERMINAL")
        regs = [dict(eip=0x80400000, cpl=0, hlt=0)] * 8
        self.assertEqual(judge.classify_stall(regs, (), running=True, os_name="xp"), "FREEZE")
        self.assertEqual(judge.classify_stall(regs, (), running=True), "UNKNOWN")
        j = judge.StallJudge("me", "boot", archive="archive")
        j.advance([(0, "unmeasured")] * 100, 0, lambda: None, lambda *args: None, active=lambda: False)
        self.assertFalse(j.pending)
        j.advance([(0, "E0 HB 0 00:00:00"), (1, "E0 HB 1000 00:00:01")], 1,
                  lambda: (0, 0), lambda *args: None)
        j.advance([], 1000, lambda: (0, 0), lambda *args: None, active=lambda: False)
        self.assertEqual(j.verdict("PASS"), "INCOMPLETE")

    def test_templates_and_xp_clock(self):
        self.assertFalse(templates.matches(wizard_screen(TEALDESK), "desktop-98se"))
        self.assertFalse(templates.matches(None, "desktop-vista"))
        self.assertIsNone(templates.modal9x(wizard_screen(TEALDESK)))
        names = (Path(__file__).parent / "templates" / "INDEX.txt").read_text(encoding="ascii")
        for name in ("desktop-98se", "desktop-me", "desktop-vista", "desktop-81"):
            self.assertIn(name, names)
        c = Canvas(800, 600, (0, 0, 0))
        for x, y, color in ((80, 576, (68, 155, 68)), (80, 590, (71, 171, 71)),
                            (100, 571, (56, 136, 233)), (100, 596, (37, 97, 222))):
            c.rect(x, y, x + 1, y + 1, color)
        clock = {"text": "11:12 AM", "words": [{"rect": (739, 578, 25, 13)}, {"rect": (768, 578, 20, 13)}]}
        self.assertTrue(judge.xp_desktop(c.screen(), [clock]))
        self.assertFalse(judge.xp_desktop(c.screen(), None))
        self.assertFalse(judge.xp_desktop(c.screen(), []))
        self.assertFalse(judge.xp_desktop(c.screen(), [dict(clock, text="Tooltip")]))
        self.assertFalse(judge.xp_desktop(c.screen(), [dict(clock, text="19:70 AM")]))
        start = {"text": "Start", "words": [{"rect": (14, 578, 34, 13)}]}
        self.assertTrue(judge.xp_desktop(c.screen(), [start]))
        outside = dict(clock, words=clock["words"] + [{"rect": (720, 576, 26, 13)}])
        self.assertFalse(judge.xp_desktop(c.screen(), [outside]))
        skewed = {"text": "12:00", "angle": 90, "words": [{"rect": (681, -76, 9, 12)}]}
        self.assertTrue(judge.xp_clock_row(c.screen(), skewed))
        for y, color in ((101, (61, 149, 255)), (112, (0, 85, 229)), (123, (3, 110, 255))):
            c.rect(100, y, 132, y + 1, color)
        self.assertFalse(judge.xp_desktop(c.screen(), [clock]))

    def test_vista_balloon_expiry_rechecks_desktop(self):
        # RGB cell means from the retained last-0592-800x600.png frame.
        cells = bytes.fromhex(
            "4444444f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4f4e4e4e080808"
            "f0f0f3cabda8f8f7f9e2e4f0e1e9f3dde3f0e3e6f1e3e7f1e0e6f2e7e8f2ebedf5e5e9f3f3f4f9fbfafcedecee3b3b3b"
            "f3f4f8cbc8c8e7dcd3dbd9e4d7d4dfd6d8e4dad8e2d7dae0d3d2dfdcdde5d8d3ddd8dbe6dfdce3e1dde5edecf139393a"
            "b6b7bcc0c1c7c0c1c6b7b6bcb9b9bfbabac1b9b7bfb5b6bcb2b1b7b7b8beb7b7bdb7b8beb8b8bed0ced7cbcad2232425")
        canvas = Canvas(800, 600, (0, 0, 0))
        clean = canvas.screen()
        for index in range(64):
            x, y = 23 + index % 16, 30 + index // 16
            canvas.rect(x * 800 // 48, y * 600 // 36, (x + 1) * 800 // 48, (y + 1) * 600 // 36,
                        tuple(cells[index * 3:index * 3 + 3]))
        balloon = canvas.screen()
        self.assertTrue(dialogs.vista_tray_balloon(balloon))
        self.assertFalse(dialogs.vista_tray_balloon(clean))
        was_clean = lambda frame: frame is clean
        wait = MagicMock()
        refresh = MagicMock(side_effect=[balloon, Screen(800, 600, bytes(800 * 600 * 3)), clean])
        self.assertIsNone(dialogs.wait_vista_tray_balloon(clean, refresh, was_clean, wait))
        wait.assert_not_called()
        refresh.assert_not_called()
        self.assertIsNone(dialogs.wait_vista_tray_balloon(balloon, refresh, was_clean, wait))
        self.assertIsNone(dialogs.wait_vista_tray_balloon(balloon, refresh, was_clean, wait))
        self.assertIs(dialogs.wait_vista_tray_balloon(balloon, refresh, was_clean, wait), clean)

    def test_adopt_shell_capture(self):
        with TemporaryDirectory() as scratch:
            root = Path(scratch)
            index = root / "INDEX.txt"
            index.write_text(shell.VISTA_MISSING + "\n" + shell.WINX_MISSING + "\n", encoding="ascii")
            output = root / "templates"
            menu_profiles = templates.screens.SHELL_MENU_TEMPLATES
            for profile in menu_profiles:
                base, digest = shell.BASES[profile]
                run = root / profile
                run.mkdir()
                width, height = (800, 600) if profile == "vista" else (1024, 768)
                desktop = Screen(width, height, bytes(width * height * 3))
                write_png(run / shell.DESKTOP_FRAME, desktop)
                kind = templates.screens.SHELL_MENU_TEMPLATES[profile]
                w, h = templates.screens.SHELL_MENU_BOXES[kind][2:]
                rgb = bytes(v for i in range(w * h) for v in (i % 9 + 1, 10, 10))
                menu = run / (kind + ".png")
                write_png(menu, Screen(w, h, rgb))
                write_png(run / shell.MENU_FRAME, Screen(w, h, rgb))
                if profile == "vista64":
                    write_png(run / shell.VISTA64_CANDIDATE, desktop)
                    write_png(run / "desktop-vista64.png", desktop)
                    verification = bytearray(desktop.rgb)
                    for x in (10, 850):
                        verification[(744 * width + x) * 3] = 1
                    write_png(run / shell.DESKTOP_FRAME, Screen(width, height, bytes(verification)))
                state = {"sha256": digest}
                (run / "base-state.json").write_text(
                    json.dumps({"backing_file": base, "before": state, "after": state}), encoding="ascii")
                (run / "qemu.log").write_text("synthetic", encoding="ascii")
                hashes = {name: sha256((run / name).read_bytes()).hexdigest()
                          for name in shell.evidence_names(profile)}
                result_path = run / "result.json"
                receipt = dict(schema=shell.SCHEMA, profile=profile, status="FAIL", desktop_gate="matched",
                               menu_reopened=True, shutdown="guest-shutdown", base_sha256=digest,
                               artifacts=hashes)
                if profile == "vista64":
                    receipt["desktop_candidate"] = "UNVERIFIED"
                result_path.write_text(json.dumps(receipt), encoding="ascii")
                with self.assertRaisesRegex(ValueError, "successful guarded capture"):
                    shell.adopt(run, output, index)
                receipt["status"] = "PASS"
                result_path.write_text(json.dumps(receipt), encoding="ascii")
                original = menu.read_bytes()
                menu.write_bytes(original + b"bad")
                with self.assertRaisesRegex(ValueError, "artifact hash mismatch"):
                    shell.adopt(run, output, index)
                self.assertFalse((output / menu.name).exists())
                menu.write_bytes(original)
                if profile == "vista64":
                    frame_path = run / shell.DESKTOP_FRAME
                    accepted = frame_path.read_bytes()
                    accepted_hash = hashes[shell.DESKTOP_FRAME]
                    verification[(744 * width + 100) * 3] = 1
                    write_png(frame_path, Screen(width, height, bytes(verification)))
                    hashes[shell.DESKTOP_FRAME] = sha256(frame_path.read_bytes()).hexdigest()
                    result_path.write_text(json.dumps(receipt), encoding="ascii")
                    with self.assertRaisesRegex(ValueError, "protected regions"):
                        shell.adopt(run, output, index)
                    frame_path.write_bytes(accepted)
                    hashes[shell.DESKTOP_FRAME] = accepted_hash
                    result_path.write_text(json.dumps(receipt), encoding="ascii")
                if profile == "vista":
                    output.mkdir()
                    target = output / menu.name
                    pending = index.with_suffix(".pending")
                    pending.write_bytes(b"stale")
                    target.write_bytes(b"unrelated")
                    untouched = index.read_bytes()
                    with self.assertRaisesRegex(ValueError, "refusing to replace"):
                        shell.adopt(run, output, index)
                    self.assertEqual(target.read_bytes(), b"unrelated")
                    prefix = original[:19]
                    target.write_bytes(prefix)
                    publish_bytes = snapbase._publish_bytes

                    for failed_path, expected in ((target, prefix), (index, original)):
                        def fail_sync(path, data):
                            if path == failed_path:
                                with patch.object(snapbase.os, "fsync", side_effect=OSError("sync failed")):
                                    return publish_bytes(path, data)
                            return publish_bytes(path, data)

                        with patch.object(snapbase, "_publish_bytes", side_effect=fail_sync):
                            with self.assertRaisesRegex(OSError, "sync failed"):
                                shell.adopt(run, output, index)
                        self.assertEqual(target.read_bytes(), expected)
                        self.assertEqual(index.read_bytes(), untouched)
                        self.assertEqual(list(output.iterdir()), [target])
                    self.assertEqual(pending.read_bytes(), b"stale")
                targets = shell.adopt(run, output, index)
                self.assertEqual(targets, shell.adopt(run, output, index))
                self.assertEqual((output / menu.name).read_bytes(), original)
                lines = index.read_text(encoding="ascii").splitlines()
                self.assertIn("Captured " + menu.name + " SHA-256 " + hashes[menu.name], lines)
                self.assertEqual(shell.VISTA_MISSING in lines, profile == "vista")
                self.assertEqual(shell.WINX_MISSING in lines, profile != "8164")

            concurrent = root / "parallel"
            concurrent.mkdir()
            index = concurrent / "INDEX.txt"
            index.write_bytes((shell.VISTA_MISSING + "\r\n" + shell.WINX_MISSING + "\r\n").encode("ascii"))
            output = concurrent / "templates"
            with ThreadPoolExecutor(max_workers=3) as workers:
                jobs = [workers.submit(shell.adopt, root / profile, output, index) for profile in menu_profiles]
                paths = [path for job in jobs for path in job.result(timeout=15)]
            lines = index.read_text(encoding="ascii").splitlines()
            self.assertCountEqual(lines, ["Captured " + path.name + " SHA-256 "
                                          + sha256(path.read_bytes()).hexdigest() for path in paths])

    def test_sweetlow_capture_and_adoption(self):
        from capture_shell_template import screens as capture_screens

        sc = templates.screens
        kind = sc.desktop_kind("98se-sl")
        self.assertEqual(kind, sc.SWEETLOW_DESKTOP)
        desktop = Screen(640, 480, bytes((76, 155, 155)) * (640 * 480))
        rgb = bytearray(desktop.rgb)
        for x, y in ((320, 240), (600, 465)):
            rgb[(y * 640 + x) * 3] = 1
        second = Screen(640, 480, bytes(rgb))
        rgb[0] = 1
        foreign = Screen(640, 480, bytes(rgb))
        masked = sc.captured_patch(desktop, kind)
        with TemporaryDirectory() as directory, \
                patch.object(capture_screens, "SWEETLOW_REFERENCE", masked.digest()), \
                patch.object(sc, "SWEETLOW_REFERENCE", masked.digest()), \
                patch.object(sc, "TEMPLATE_DIR", directory):
            clock = Clock()
            frames = iter((desktop, None, desktop, foreign, second, desktop, second, desktop))
            first, final, crop, elapsed = capture_sweetlow.wait_desktop(
                lambda: next(frames), lambda: True, lambda frame: None, clock=clock, sleep=clock.sleep)
            self.assertIs(first, second)
            self.assertIs(final, desktop)
            self.assertEqual(elapsed, 9000)
            self.assertEqual(crop.rgb, masked.rgb)

            clock = Clock()
            samples = iter(((desktop, 0), (desktop, 0), (second, 3), (desktop, 0)))

            def observe():
                frame, delay = next(samples)
                clock.sleep(delay)
                return frame

            _, delayed_final, _, lower_bound = capture_sweetlow.wait_desktop(
                observe, lambda: True, lambda frame: None, clock=clock, sleep=clock.sleep)
            self.assertIs(delayed_final, desktop)
            self.assertEqual(lower_bound, 12000)

            root = Path(directory)
            run = root / "run"
            run.mkdir()
            index = root / "INDEX.txt"
            index.write_text(shell.SWEETLOW_MISSING + "\n", encoding="ascii")
            profile = shell.SWEETLOW_PROFILE
            base_name, digest = shell.BASES[profile]
            name = shell.crop_names(profile)[0]
            write_png(run / name, crop)
            write_png(run / shell.SWEETLOW_FIRST, first)
            write_png(run / shell.DESKTOP_FRAME, final)
            base = dict(sha256=digest, size_bytes=1024, mtime_ns=42)
            state = dict(placement="remote-tcg", read_only_base=True, elapsed_ms=elapsed, exit_code=0,
                         shutdown_event={"event": "SHUTDOWN", "data": {"reason": "guest-shutdown"}})
            (run / "base-state.json").write_text(
                json.dumps(dict(backing_file=base_name, before=base, after=base)), encoding="ascii")
            (run / "qemu.log").write_text("synthetic", encoding="ascii")

            def receipt():
                (run / shell.SWEETLOW_STATE).write_text(json.dumps(state), encoding="ascii")
                (run / "result.json").write_text(json.dumps(dict(
                    schema=shell.SCHEMA, profile=profile, status="PASS", desktop_gate="matched",
                    desktop_candidate="UNVERIFIED", shutdown="guest-shutdown", base_sha256=digest,
                    artifacts={path: sha256((run / path).read_bytes()).hexdigest()
                               for path in shell.evidence_names(profile)})), encoding="ascii")

            self.assertFalse(templates.run_desktop(desktop, profile))
            state["elapsed_ms"] = 7999
            receipt()
            with self.assertRaisesRegex(ValueError, "lacks settling"):
                shell.adopt(run, root, index)
            state["elapsed_ms"] = elapsed
            state["shutdown_event"]["data"]["reason"] = "host-qmp-quit"
            receipt()
            with self.assertRaisesRegex(ValueError, "shutdown evidence"):
                shell.adopt(run, root, index)
            state["shutdown_event"]["data"]["reason"] = "guest-shutdown"
            write_png(run / shell.DESKTOP_FRAME, foreign)
            receipt()
            with self.assertRaisesRegex(ValueError, "crop differs"):
                shell.adopt(run, root, index)
            write_png(run / shell.DESKTOP_FRAME, final)
            base_path = "/capture/" + base_name
            (run / "base-state.json").write_text(json.dumps(dict(
                backing_file=base_path, overlay_backing_file="/different/" + base_name,
                before=base, after=base)), encoding="ascii")
            receipt()
            with self.assertRaisesRegex(ValueError, "overlay backing evidence"):
                shell.adopt(run, root, index)
            (run / "base-state.json").write_text(json.dumps(dict(
                backing_file=base_path, overlay_backing_file=base_path,
                before=base, after=base)), encoding="ascii")
            receipt()
            self.assertEqual(shell.adopt(run, root, index), [root / name])
            self.assertEqual(index.read_text(encoding="ascii").splitlines(), [
                "Captured " + name + " SHA-256 " + sha256((root / name).read_bytes()).hexdigest()])
            self.assertTrue(templates.run_desktop(second, profile))
            self.assertFalse(templates.run_desktop(foreign, profile))
            write_png(root / name, foreign)
            self.assertFalse(templates.run_desktop(foreign, profile))

    def test_template_pin(self):
        self.assertEqual(Path(templates.screens.__file__), GUESTS / "screens.py")
        with TemporaryDirectory() as directory:
            source = Path(directory, "screens.py")
            original = pins.repo_bytes(templates.SCREEN_SOURCE)
            with patch.object(templates, "SCREEN_SOURCE", source):
                for data in (original, original.replace(b"\n", b"\r\n")):
                    source.write_bytes(data)
                    self.assertEqual(templates._load_screens().__file__, str(source))
                source.write_bytes(original + b"\n# source changed\n")
                with self.assertRaisesRegex(ImportError, "differs from its pin"):
                    templates._load_screens()

    def test_result_and_pins(self):
        with TemporaryDirectory() as root:
            pkg, driver, dest, pins = (Path(root, name) for name in ("pkg", "driver", "result.json", "pins.json"))
            pkg.write_bytes(b"package")
            driver.write_bytes(b"installed driver")
            pins.write_text(json.dumps({"e0help": {"sha256": result.digest(pkg)}}), encoding="ascii")
            self.assertEqual(result.verify_helper(pkg, pins), result.digest(pkg))
            with self.assertRaises(ValueError):
                result.verify_helper(driver, pins)
            old = judge.OLD_HELPER_RECEIPT.split()[-1]
            with patch.object(result, "digest", return_value=old):
                with self.assertRaisesRegex(ValueError, "differs from pin"):
                    result.verify_helper(pkg)
                pins.write_text(json.dumps({"e0help": {"sha256": old}}), encoding="ascii")
                with self.assertRaisesRegex(ValueError, "OLD E0HELP"):
                    result.verify_helper(pkg, pins)
            pin_data = {"package_sha": result.digest(pkg), "driver_shas": {"rdcuxhci.sys": result.digest(driver)}}
            hashes = result.verify_run(pkg, {"rdcuxhci.sys": driver}, pin_data)
            with self.assertRaises(ValueError):
                result.verify_run(pkg, ["rdcuxhci.sys"], pin_data)
            with self.assertRaises(ValueError):
                result.verify_run(pkg, {"rdcuxhci.sys": pkg}, pin_data)
            with self.assertRaises(ValueError):
                result.verify_run(pkg, {"wrong.sys": driver}, pin_data)
            event = {"event": "SHUTDOWN", "data": {"reason": "guest-shutdown"}}
            measured = judge.StallJudge("98se", "boot", archive="helper.timed.tsv")
            handled = []
            measured.advance([(0, "E0 HB 0 00:00:00"), (1, "E0 HB 1000 00:00:01"), (2, "end")], 2,
                             lambda: (1, 1), lambda at, line: handled.append(line),
                             active=lambda: "end" not in handled)
            payload = dict(schema_version=result.VERSION, os="98se", verdict="PASS", **hashes,
                           evidence=["logs/serial.txt", measured.archive], stall_episodes=[],
                           shutdown=asdict(shutdown.Shutdown("GUEST-SHUTDOWN", 0, event)),
                           install=asdict(gate.install_gate(0, 1)))
            with self.assertRaises(ValueError):
                result.validate(payload)
            with self.assertRaises(ValueError):
                result.write_result(dest, payload)
            with self.assertRaises(ValueError):
                result.verify_run(pkg, {"rdcuxhci.sys": driver}, {})
            dest = dest.parent / "new" / dest.name
            result.write_result(dest, payload, judge=measured)
            payload["measurement"] = measured.measurement("PASS")
            self.assertEqual(result.read_result(dest), payload)
            for invalid in (dict(payload, os=""), dict(payload, schema_version=True),
                            dict(payload, verdict="STALL-RECOVERED"), dict(payload, package_sha="bad"),
                            dict(payload, package_sha=None), dict(payload, verdict="FAIL", package_sha=None),
                            dict(payload, evidence="path"), dict(payload, evidence=[]), dict(payload, shutdown=None),
                            dict(payload, shutdown=asdict(shutdown.Shutdown("TIMEOUT", None, None))),
                            dict(payload, install=asdict(gate.install_gate(0, 0))),
                            dict(payload, install={"exit_code": False, "changes": 1}),
                            dict(payload, install={"exit_code": 0, "changes": True}),
                            dict(payload, install=dict(payload["install"], verdict="RIG")),
                            dict(payload, shutdown=asdict(shutdown.Shutdown("FORCED", 0, None)))):
                with self.assertRaises(ValueError):
                    result.write_result(dest, invalid, judge=measured)
                self.assertEqual(result.read_result(dest), payload)
            without_gate = dict(payload)
            del without_gate["install"]
            with self.assertRaises(ValueError):
                result.validate(without_gate)
            self.assertEqual(result.validate(dict(payload, verdict="RIG", driver_shas={},
                                                  install=asdict(gate.install_gate(0, 0))))["verdict"], "RIG")
            j = judge.StallJudge("98se", "measured", archive="helper.timed.tsv")
            j.advance([(0, "start"), (40, "marker")], 40, lambda: (3, 4), lambda *a: None)
            with self.assertRaises(ValueError):
                result.validate(dict(payload, stall_episodes=j.episodes))
            fail = dict(payload, verdict="FAIL", stall_episodes=j.episodes)
            self.assertEqual(result.validate(fail)["verdict"], "FAIL")
            huge = [dict(j.episodes[0], duration_s=10**400)]
            result.write_result(dest, dict(fail, stall_episodes=huge))
            self.assertEqual(result.read_result(dest)["stall_episodes"], huge)
            for bad in (-(10**400), float("inf"), float("nan")):
                with self.assertRaises(ValueError):
                    result.validate(dict(fail, stall_episodes=[dict(huge[0], duration_s=bad)]))

            replace_path = Path.replace

            def publish_then_reuse_temp(path, target):
                renamed = replace_path(path, target)
                path.write_bytes(b"another writer")
                return renamed

            with patch.object(Path, "replace", publish_then_reuse_temp):
                result.write_result(dest, fail)
            other, = dest.parent.glob(dest.name + "-*")
            self.assertEqual(other.read_bytes(), b"another writer")
            helper = json.loads(result.PINS.read_text(encoding="ascii"))["e0help"]
            self.assertTrue((GUESTS.parents[1] / helper["source"]).is_file())
            self.assertEqual(len(result.check_hash(helper["sha256"])), 64)



class ImageStub:
    """Record command lines and emulate only the image operations under test."""

    def __init__(self):
        self.commands = []
        self.images = {}
        self.fail_check = False

    def __call__(self, args):
        self.commands.append(args)
        command, path = args[1], Path(args[-1])
        if command == "create":
            if path.exists():
                raise AssertionError("image create would overwrite an existing file")
            backing = Path(args[7])
            if args[2:7] != ["-f", "qcow2", "-F", args[5], "-b"] or not backing.is_file():
                raise AssertionError(f"invalid create command: {args[1:]}")
            path.write_bytes(b"fixture-header")
            self.images[path] = {
                "format": "qcow2", "full-backing-filename": str(backing),
                "backing-filename-format": args[5],
            }
        elif command == "info":
            return json.dumps(self.images.get(path, {"format": "qcow2"})).encode("ascii")
        elif command != "check" or self.fail_check:
            raise snapbase.SnapshotError("image check failure")
        return b""


class SweetLowCaptureTests(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.job = capture_sweetlow
        self.enterContext(patch.multiple(self.job, VM=root / "vm", SCRATCH=root))
        self.base = root / self.job.BASE_NAME
        self.base.touch()
        self.enterContext(patch.object(self.job, "BASE", self.base))
        self.pin = dict(sha256=self.job.BASE_SHA, mtime_ns=42, size_bytes=1024)
        self.base_state = self.enterContext(patch.object(self.job, "base_state", return_value=self.pin))
        self.q = self.enterContext(patch.object(self.job, "q"))
        self.q.sha256_file.side_effect = result.digest
        self.overlay_info = {"format": "qcow2", "backing-filename-format": "qcow2",
                             "backing-filename": str(self.base), "full-backing-filename": str(self.base)}

        def image_info(args, **kwargs):
            self.assertEqual(args[:3], [str(self.job.QIMG), "info", "--output=json"])
            self.assertTrue(kwargs["check"])
            self.assertEqual(kwargs["timeout"], 60)
            image = {"format": "qcow2"} if Path(args[-1]) == self.base else self.overlay_info
            return MagicMock(stdout=json.dumps(image))

        self.img = self.enterContext(patch.object(self.job.subprocess, "run", side_effect=image_info))

    def receipt(self, error):
        evidence = self.job.SCRATCH / "evidence"
        existing = set(evidence.glob("*"))
        with redirect_stdout(StringIO()), self.assertRaisesRegex(RuntimeError, error):
            self.job.run(48990)
        dest, = set(evidence.iterdir()) - existing
        receipt = json.loads((dest / "result.json").read_bytes())
        self.assertEqual(receipt["status"], "FAIL")
        self.assertNotIn("desktop_gate", receipt)
        self.assertNotIn("shutdown", receipt)
        self.assertRegex(receipt["error"], error)
        return dest, receipt

    def test_empty_post_capture_base_error_fails_receipt(self):
        self.base_state.side_effect = [self.pin, self.pin, OSError()]
        with patch.object(self.job, "capture") as capture:
            dest, _ = self.receipt("^OSError$")
        capture.assert_called_once()
        base = json.loads((dest / "base-state.json").read_bytes())
        self.assertEqual(base["overlay_backing_file"], self.base.as_posix())
        self.assertIsNone(base["after"])

    def test_overlay_path_and_hash_are_checked_before_start(self):
        self.overlay_info["full-backing-filename"] = str(self.base.with_name("other.qcow2"))
        self.receipt("pinned qcow2 backing path")
        self.q.start_qemu.assert_not_called()
        self.assertEqual(Path(self.img.call_args.args[0][-1]).name, "disk.qcow2")

        self.overlay_info["full-backing-filename"] = str(self.base)
        self.base_state.side_effect = [self.pin, dict(self.pin, sha256="0" * 64), self.pin]
        self.receipt("backing image changed before guest start")
        self.q.start_qemu.assert_not_called()

    def test_temp_creation_failure_writes_receipt(self):
        with patch.object(self.job.tempfile, "TemporaryDirectory", side_effect=OSError("disk full")):
            self.receipt("disk full")
        self.q.start_qemu.assert_not_called()

    def test_cleanup_failure_preserves_capture_error(self):
        self.q.stop_qemu.side_effect = OSError("busy")
        with patch.object(self.job, "capture", side_effect=RuntimeError("capture failed")):
            self.receipt("^capture failed; Guest cleanup failed: busy$")

    def test_monitor_records_shutdown_before_desktop(self):
        proc = Process()
        event = {"event": "SHUTDOWN", "data": {"reason": "guest-reset"}}
        monitor = MagicMock()
        monitor.__enter__.return_value = monitor
        port = 48990

        def command(qmp_port, name, **kwargs):
            self.assertEqual((qmp_port, name), (port, "cont"))
            monitor.__enter__.assert_called_once()
            proc.code = 0
            monitor.final_event.return_value = shutdown.EventObservation("EVENT", event)

        self.q.qmp.side_effect = command
        state = {}
        with patch.object(shutdown, "ShutdownEvents", return_value=monitor) as attach:
            with self.assertRaisesRegex(RuntimeError, "No settled SweetLow desktop"):
                self.job.capture(proc, port, self.base.parent, self.base.parent, state)
        attach.assert_called_once_with(port + 1)
        self.q.qmp.assert_called_once()
        monitor.final_event.assert_called_once_with(2)
        self.assertEqual(state, dict(exit_code=0, shutdown_event=event, event_state="EVENT"))
        self.assertIn("-S", self.job.qemu_args(port, self.base))

    def test_desktop_deadline_bounds_blocked_grab(self):
        entered, released, finished = Event(), Event(), Event()

        def grab():
            entered.set()
            released.wait(5)
            finished.set()

        retain = MagicMock()
        try:
            with patch.object(self.job, "DESKTOP_TIMEOUT", 0.05):
                with self.assertRaisesRegex(RuntimeError, "capture deadline"):
                    self.job.wait_desktop(grab, lambda: True, retain)
            self.assertTrue(entered.wait(1))
            self.assertFalse(finished.is_set())
            retain.assert_not_called()
        finally:
            released.set()
        self.assertTrue(finished.wait(1))


class SnapshotTests(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.os_image = self.root / "os.qcow2"
        self.os_image.write_bytes(b"unchanged OS")
        self.os_image.chmod(0o444)
        self.addCleanup(self.os_image.chmod, 0o644)
        self.img = ImageStub()
        self.cache = self.open_cache()
        self.key = dict(
            os_image_sha256=result.digest(self.os_image), os_format="qcow2", package_sha256="a" * 64,
            driver_sha256={"driver.sys": "b" * 64}, installer_argv=["install.exe", "/quiet"],
            installer_options={"quiet": True}, e0help_pin=pins.current_helper_pin(),
            guest_helper_sha256="c" * 64, builder_sha256="0" * 64,
            guest_hardware=dict(machine_type="pc", cpu="test-cpu", ram_mib=128,
                                display_devices=["std"], net_devices=[],
                                controller_models=["xhci"], qemu_build_id="build-a"),
            answers_sha256={"answers.inf": "d" * 64}, inf_sha256={"driver.inf": "e" * 64},
            install_inputs=dict(locale="en", timezone="UTC", product_key_slot="slot-a"),
            wizard_sha256="1" * 64,
        )
        self.receipt = snapbase.BuildResult(
            boot.Readiness("SERIAL", 1), gate.install_gate(0, 1), wizard9x.Step("FINISHED"),
            shutdown.Shutdown("GUEST-SHUTDOWN", 0, {
                "event": "SHUTDOWN", "data": {"reason": "guest-shutdown"},
            }),
        )
        self.builds = []

    def open_cache(self, **options):
        return snapbase.SnapshotCache(self.root / "cache", os_image=self.os_image,
                                      run_img=self.img, image_tool_sha256="9" * 64, **options)

    def build(self, image):
        self.builds.append(image)
        self.assertTrue(image.stat().st_mode & snapbase.WRITE_BITS)
        with image.open("ab") as stream:
            stream.write(b"x" * 70000)
        return self.receipt

    def ensure(self, key=None, builder=None, *, cache=None, **options):
        return (cache or self.cache).ensure_base(key or self.key, builder or self.build,
                                                full_path=False, **options)

    def damage_tail(self, path, *, restore_time=False):
        info = path.stat()
        path.chmod(0o644)
        with path.open("r+b") as stream:
            stream.seek(-1, 2)
            stream.write(b"y")
        path.chmod(0o444)
        modified = info.st_mtime_ns if restore_time else info.st_mtime_ns + 2_000_000_000
        os.utime(path, ns=(info.st_atime_ns, modified))

    def test_key_is_canonical_and_sensitive_to_all_categories(self):
        bound = self.cache.bind_inputs(self.key)
        key = snapbase.cache_key(bound)
        shuffled = dict(reversed(tuple(bound.items())))
        self.assertEqual(key, snapbase.cache_key(shuffled))
        changes = dict(os_image_sha256="1" * 64, os_format="raw", package_sha256="2" * 64,
                       driver_sha256={"driver.sys": "3" * 64}, installer_argv=["install.exe"],
                       installer_options={}, e0help_pin="4" * 64, guest_helper_sha256="5" * 64,
                       builder_sha256="6" * 64,
                       guest_hardware=dict(self.key["guest_hardware"], qemu_build_id="build-b"),
                       answers_sha256={}, inf_sha256={}, wizard_sha256="7" * 64,
                       install_inputs=dict(self.key["install_inputs"], product_key_slot="slot-b"))
        changes.update({name: "8" * 64 for name in snapbase.BOUND_FIELDS})
        self.assertEqual(set(changes), set(bound))
        for field, value in changes.items():
            with self.subTest(field=field):
                self.assertNotEqual(key, snapbase.cache_key(dict(bound, **{field: value})))
                with self.assertRaises(ValueError):
                    snapbase.cache_key({name: val for name, val in bound.items() if name != field})
        keys = ("-".join(["X" * 5] * 5), "1" * 5 + "-OEM-" + "2" * 7 + "-" + "3" * 5,
                "1" * 5 + "-" + "2" * 7 + "-" + "3" * 5, "1" * 3 + "-" + "2" * 7,
                "1" * 5 + " " + "2" * 5, "X" * 5 + "-AB123", "Z" * 25,
                ".".join(["Z" * 5] * 5), "_".join(["Z" * 5] * 5),
                "1" * 5 + "OEM" + "2" * 12)
        for key_like in keys:
            with self.subTest(shape=list(map(len, key_like.split("-")))):
                for changes in (dict(installer_argv=["/id=" + key_like]),
                                dict(installer_options={key_like: "value"})):
                    with self.assertRaisesRegex(ValueError, "product-key slot"):
                        self.ensure(dict(self.key, **changes))
        for changes in (dict(installer_options={"product_key": "redacted"}),
                        dict(installer_options={"pid": "redacted"}),
                        dict(installer_options={"serial": int("1" * 17)}),
                        dict(installer_argv=["install.exe", "/key", "redacted"])):
            with self.assertRaisesRegex(ValueError, "product-key slot"):
                self.ensure(dict(self.key, **changes))

        class HostileDict(dict):
            def items(self):
                return []

        with self.assertRaisesRegex(ValueError, "JSON values"):
            self.ensure(dict(self.key, installer_options={"nested": HostileDict(pid="value")}))
        self.assertFalse(self.cache.root.exists())

    def test_old_helper_pin_cannot_start_snapshot_legs(self):
        old_hash = judge.OLD_HELPER_RECEIPT.split()[-1]
        archived = dict(self.key, e0help_pin=old_hash)
        with self.assertRaisesRegex(snapbase.SnapshotError, "different E0HELP pin"):
            self.cache.bind_inputs(archived)
        with self.assertRaisesRegex(snapbase.SnapshotError, "different E0HELP pin"):
            self.ensure(archived)
        self.assertFalse(self.builds)

        with patch.object(snapbase, "current_helper_pin", return_value=old_hash):
            base = self.ensure(archived)
        leg = self.cache.legs / "old-helper"
        with self.assertRaisesRegex(snapbase.SnapshotError, "different E0HELP pin"):
            self.cache.make_leg_overlay(base, leg, full_path=False)
        self.assertFalse(leg.exists())

    def test_identities_cover_backing_contents_and_tools(self):
        bound = self.cache.bind_inputs(self.key)
        self.assertNotIn(str(self.os_image), snapbase.key_bytes(bound).decode("ascii"))
        with patch.object(snapbase, "_library_identity", return_value="0" * 64):
            self.assertNotEqual(bound["library_sha256"], self.cache.bind_inputs(self.key)["library_sha256"])
        manifest = self.root / "pins.json"
        original = pins.repo_bytes(snapbase.PINS)
        with patch.object(snapbase, "PINS", manifest):
            manifest.write_bytes(original.replace(b"\n", b"\r\n"))
            self.assertEqual(bound["pins_sha256"], self.cache.bind_inputs(self.key)["pins_sha256"])
            manifest.write_bytes(original + b"\n")
            self.assertNotEqual(bound["pins_sha256"], self.cache.bind_inputs(self.key)["pins_sha256"])
        with patch.object(self.cache, "image_tool_sha256", "1" * 64):
            self.assertNotEqual(bound["image_tool_sha256"], self.cache.bind_inputs(self.key)["image_tool_sha256"])
        other_image = self.root / "same-bytes.qcow2"
        other_image.write_bytes(self.os_image.read_bytes())
        other_image.chmod(0o444)
        self.addCleanup(other_image.chmod, 0o644)
        other = snapbase.SnapshotCache(self.cache.root, os_image=other_image,
                                       run_img=self.img, image_tool_sha256="9" * 64)
        self.assertNotEqual(bound["os_path_sha256"], other.bind_inputs(self.key)["os_path_sha256"])
        first = self.ensure()
        second = self.ensure(cache=other)
        self.assertNotEqual(first, second)
        self.ensure(dict(self.key, package_sha256="f" * 64), cache=other)
        self.assertTrue(first.exists())
        self.assertFalse(second.exists())

    def test_default_full_path_never_touches_cache(self):
        self.assertIsNone(self.cache.ensure_base({}, self.build))
        self.assertIsNone(self.cache.make_leg_overlay(None, None, full_path=True))
        with self.assertRaisesRegex(snapbase.SnapshotError, "install-verdict"):
            self.ensure(install_verdict=True)
        with self.assertRaisesRegex(snapbase.SnapshotError, "install-verdict"):
            self.cache.make_leg_overlay(None, None, install_verdict=True)
        self.assertFalse(self.cache.root.exists())
        self.assertFalse(self.img.commands)

    def test_build_once_and_create_two_thin_legs(self):
        base = self.ensure()
        self.assertEqual(base, self.ensure())
        self.assertEqual(len(self.builds), 1)
        self.assertFalse(base.stat().st_mode & snapbase.WRITE_BITS)
        key = base.with_name("key.json")
        manifest = json.loads(base.with_name("manifest.json").read_bytes())
        self.assertEqual(key.read_bytes(), snapbase.key_bytes(self.cache.bind_inputs(self.key)))
        self.assertEqual(manifest["key_sha256"], result.digest(key))
        self.assertEqual(manifest["image_sha256"], result.digest(base))
        self.assertEqual([args[1] for args in self.img.commands], ["info", "create", "info", "check"])
        self.assertEqual(self.img.commands[1][7], str(self.os_image))
        for name in ("first", "second"):
            leg_dir = self.cache.legs / name
            image = self.cache.make_leg_overlay(base, leg_dir)
            self.assertEqual(self.img.commands[-1][5:8], ["qcow2", "-b", str(base)])
            self.assertTrue(image.stat().st_mode & snapbase.WRITE_BITS)
            with self.assertRaises(FileExistsError):
                self.cache.make_leg_overlay(base, leg_dir)
        with self.assertRaises(ValueError):
            self.cache.make_leg_overlay(base, self.root / "outside")
        self.assertEqual(result.digest(base), manifest["image_sha256"])
        self.assertEqual(result.digest(self.os_image), self.key["os_image_sha256"])

    def test_refuses_unclean_publication_and_recovers_staging(self):
        cases = (
            dict(gate=gate.install_gate(1, 0)),
            dict(gate=gate.install_gate(0, 0)),
            dict(readiness=boot.Readiness("TIMEOUT", 10)),
            dict(wizard=wizard9x.Step("NO-DRIVER")),
            dict(wizard=wizard9x.Step("FINISHED", restart_pending=True)),
            dict(gate=gate.InstallGate(None, 0, 0, "claimed clean")),
            dict(shutdown=replace(self.receipt.shutdown, status="FORCED")),
            dict(shutdown=replace(self.receipt.shutdown, exit_code=1)),
            dict(shutdown=replace(self.receipt.shutdown, event=None)),
        )
        for change in cases:
            with self.subTest(change=change):
                with self.assertRaises(snapbase.SnapshotError):
                    self.ensure(builder=lambda image: replace(self.receipt, **change))
                self.assertFalse(list(self.cache.bases.iterdir()))
        crashed = self.cache.bases / ".build-interrupted"
        crashed.mkdir()
        (crashed / "base.qcow2").write_bytes(b"incomplete")

        def failed(image):
            raise RuntimeError("interrupted builder")

        with self.assertRaisesRegex(RuntimeError, "interrupted builder"):
            self.ensure(builder=failed)
        self.assertFalse(list(self.cache.bases.iterdir()))
        self.img.fail_check = True
        with self.assertRaisesRegex(snapbase.SnapshotError, "image check"):
            self.ensure()
        self.assertFalse(list(self.cache.bases.iterdir()))
        self.img.fail_check = False
        self.assertTrue(self.ensure().exists())

    def test_checks_os_and_backing_chain(self):
        self.os_image.chmod(0o644)
        with self.assertRaisesRegex(snapbase.SnapshotError, "read-only"):
            self.ensure()
        self.os_image.chmod(0o444)
        with self.assertRaisesRegex(snapbase.SnapshotError, "differs"):
            self.ensure(dict(self.key, os_image_sha256="1" * 64))
        self.img.images[self.os_image] = {"format": "qcow2", "backing-filename": "parent.qcow2"}
        with self.assertRaisesRegex(snapbase.SnapshotError, "no backing"):
            self.ensure()
        del self.img.images[self.os_image]

        def wrong_backing(image):
            self.img.images[image]["backing-filename-format"] = "raw"
            return self.build(image)

        with self.assertRaisesRegex(snapbase.SnapshotError, "unexpected image backing"):
            self.ensure(builder=wrong_backing)
        self.assertFalse(list(self.cache.bases.iterdir()))

    def test_verification_quarantines_corruption_and_preserves_live_backing(self):
        base = self.ensure()
        overlay = self.cache.make_leg_overlay(base, self.cache.legs / "active")
        self.damage_tail(base)
        with self.assertRaisesRegex(snapbase.SnapshotError, "failed verification"):
            self.cache.make_leg_overlay(base, self.cache.legs / "next")
        self.assertTrue(base.with_name("quarantined").exists())
        rebuilt = self.ensure()
        self.assertNotEqual(base, rebuilt)
        self.assertTrue(base.exists())
        pruned = self.cache.prune(0)
        self.assertFalse(pruned["within_budget"])
        self.assertFalse(rebuilt.exists())
        overlay.unlink()
        self.assertTrue(self.cache.prune(0)["within_budget"])
        self.assertFalse(base.exists())

    def test_temporary_read_failure_preserves_valid_snapshot(self):
        base = self.ensure()
        digest = snapbase.digest

        def locked(path):
            if path == base:
                raise PermissionError("sharing violation")
            return digest(path)

        with patch.object(snapbase, "digest", locked):
            with self.assertRaisesRegex(PermissionError, "sharing violation"):
                self.ensure()
            row, = self.cache.list(verify=True)
            self.assertEqual(row["status"], "unavailable")
            self.assertIn("sharing violation", row["error"])
        self.assertFalse(base.with_name("quarantined").exists())
        self.assertEqual(self.ensure(), base)

    def test_timed_and_explicit_hash_and_key_verification(self):
        base, manifest = self.ensure(with_manifest=True)
        self.assertEqual(manifest["image_sha256"], result.digest(base))
        self.assertEqual(manifest["key_sha256"], snapbase.cache_key(self.cache.bind_inputs(self.key)))
        hit, checked = self.ensure(with_manifest=True)
        self.assertEqual(hit, base)
        self.assertEqual(checked["image_sha256"], manifest["image_sha256"])
        self.damage_tail(base, restore_time=True)
        self.assertEqual(self.ensure(full_verify=False), base)
        fresh, checked = self.ensure(with_manifest=True)
        self.assertNotEqual(fresh, base)
        self.assertEqual(checked["image_sha256"], result.digest(fresh))
        self.damage_tail(fresh, restore_time=True)
        timed = self.open_cache(verify_interval=0)
        third = self.ensure(cache=timed)
        self.assertNotEqual(third, fresh)
        third.with_name("key.json").write_bytes(b"{}")
        self.assertNotEqual(self.ensure(), third)
        self.assertEqual(len(self.builds), 4)

    def test_rejects_oversized_base_and_evicts_lru_and_old_packages(self):
        reject = self.open_cache(budget=100000, per_base_max=69999)
        with self.assertRaisesRegex(snapbase.SnapshotError, "size limit"):
            self.ensure(cache=reject)
        self.assertEqual(reject.list(), [])

        cache = self.open_cache(budget=225000, per_base_max=80000)
        first = self.ensure(cache=cache)
        second = self.ensure(dict(self.key, wizard_sha256="2" * 64), cache=cache)
        third = self.ensure(dict(self.key, wizard_sha256="3" * 64), cache=cache)
        self.assertEqual(self.ensure(cache=cache), first)
        self.ensure(dict(self.key, wizard_sha256="4" * 64), cache=cache)
        self.assertFalse(second.exists())
        self.assertTrue(first.exists() and third.exists())
        updated = self.ensure(dict(self.key, package_sha256="f" * 64), cache=cache)
        self.assertEqual([row["entry"] for row in cache.list()], [updated.parent.name])

    def test_pruning_uses_live_leg_identity_and_reports_budget(self):
        cache = self.open_cache(budget=80000, per_base_max=80000)
        base = self.ensure(cache=cache)
        overlay = cache.make_leg_overlay(base, cache.legs / "active")
        ref, = base.parent.glob("leg-*.json")
        data = json.loads(ref.read_bytes())
        self.assertEqual(data["inode"], overlay.stat().st_ino)
        ref.write_bytes(b"{")
        with self.assertRaisesRegex(snapbase.SnapshotError, "plus reserve"):
            self.ensure(dict(self.key, wizard_sha256="2" * 64), cache=cache)
        usage = cache.prune(0)
        self.assertFalse(usage["within_budget"])
        self.assertEqual(usage["size"], base.stat().st_size)
        overlay.unlink()
        self.assertTrue(cache.prune(0)["within_budget"])
        self.assertFalse(base.exists())

    def test_legacy_leg_path_never_makes_a_replaced_disk_safe_to_prune(self):
        first = self.ensure()
        second = self.ensure(dict(self.key, wizard_sha256="2" * 64))
        leg_dir = self.cache.legs / "reused"
        old_disk = self.cache.make_leg_overlay(first, leg_dir)
        old_ref, = first.parent.glob("leg-*.json")
        old_ref.write_text(json.dumps(old_disk.relative_to(self.cache.legs).as_posix()), encoding="ascii")
        old_disk.unlink()
        replacement = self.cache.make_leg_overlay(second, leg_dir)
        new_ref, = second.parent.glob("leg-*.json")
        new_ref.unlink()
        self.assertFalse(self.cache.prune(0)["within_budget"])
        self.assertTrue(first.exists() and second.exists())
        replacement.unlink()
        self.assertTrue(self.cache.prune(0)["within_budget"])

    def test_prune_skips_disappeared_candidate_without_counting_it(self):
        base = self.ensure()
        checked_entry = self.cache._checked_entry

        def disappears(entry):
            checked = checked_entry(entry)
            self.cache._remove(entry)
            return checked

        with patch.object(self.cache, "_checked_entry", side_effect=disappears):
            self.assertEqual(self.cache.prune(0), dict(size=0, removed=[], within_budget=True))
        self.assertFalse(base.exists())

    def test_cache_rejects_linked_lock_and_redirected_build_directory(self):
        self.cache.root.mkdir()
        outside_lock = self.root / "outside-lock"
        outside_lock.write_bytes(b"outside")
        lock = self.cache.root / "cache.lock"
        os.link(outside_lock, lock)
        with self.assertRaisesRegex(ValueError, "singly linked"):
            self.ensure()
        lock.unlink()
        self.assertEqual(outside_lock.read_bytes(), b"outside")

        def build(image):
            receipt = self.build(image)
            redirected = image.parent
            original = redirected.lstat()

            def lstat(path, *args, **kwargs):
                if path == redirected:
                    info = MagicMock(st_mode=original.st_mode)
                    info.st_file_attributes = snapbase.stat.FILE_ATTRIBUTE_REPARSE_POINT
                    return info
                return lstat_path(path, *args, **kwargs)

            lstat_path = Path.lstat
            patcher = patch.object(Path, "lstat", lstat)
            patcher.start()
            self.addCleanup(patcher.stop)
            return receipt

        with patch.object(snapbase.shutil, "rmtree") as remove:
            with self.assertRaisesRegex(ValueError, "local cache directory"):
                self.ensure(builder=build)
            remove.assert_not_called()

    def test_cache_measures_hit_key_after_acquiring_lock(self):
        old = self.ensure()
        locked = self.cache._locked

        @contextmanager
        def changed_while_waiting():
            with locked():
                self.cache.image_tool_sha256 = "8" * 64
                yield

        with patch.object(self.cache, "_locked", changed_while_waiting):
            new = self.ensure()
        self.assertNotEqual(old, new)
        self.assertEqual(json.loads(new.with_name("key.json").read_bytes())["image_tool_sha256"], "8" * 64)

    def test_leg_rename_failure_leaves_no_live_reference(self):
        base = self.ensure()
        rename = Path.rename

        def failing_rename(path, target):
            if path.name == "disk.qcow2":
                raise PermissionError("fixture rename failure")
            return rename(path, target)

        with patch.object(Path, "rename", failing_rename):
            with self.assertRaisesRegex(PermissionError, "fixture rename failure"):
                self.cache.make_leg_overlay(base, self.cache.legs / "failed")
        self.assertFalse(list(base.parent.glob("leg-*.json")))
        self.assertTrue(self.cache.prune(0)["within_budget"])

    def test_full_os_recheck_and_full_post_publish_check(self):
        baseline = self.cache._os_fingerprint()

        def change_os(image):
            receipt = self.build(image)
            self.os_image.chmod(0o644)
            self.os_image.write_bytes(b"changed OS!!")
            self.os_image.chmod(0o444)
            return receipt

        with patch.object(self.cache, "_os_fingerprint", return_value=baseline):
            with self.assertRaisesRegex(snapbase.SnapshotError, "OS image differs"):
                self.ensure(builder=change_os)
        self.assertEqual(self.cache.list(), [])
        self.os_image.chmod(0o644)
        self.os_image.write_bytes(b"unchanged OS")
        self.os_image.chmod(0o444)
        rename = Path.rename

        def damage_after_publication(path, target):
            result = rename(path, target)
            self.damage_tail(result / "base.qcow2", restore_time=True)
            return result

        with patch.object(Path, "rename", damage_after_publication):
            with self.assertRaisesRegex(snapbase.SnapshotError, "published snapshot failed"):
                self.ensure()
        self.assertEqual(self.cache.list(), [])

    def test_cache_cleanup_tolerates_locked_debris(self):
        self.cache.bases.mkdir(parents=True)
        debris = self.cache.bases / ".build-blocked"
        debris.mkdir()
        remove = self.cache._remove

        def blocked(path):
            if path == debris or path.name.startswith(".build-"):
                raise PermissionError("locked")
            return remove(path)

        with patch.object(self.cache, "_remove", blocked):
            base = self.ensure()
            with self.assertRaisesRegex(RuntimeError, "builder failed"):
                def fail(image):
                    raise RuntimeError("builder failed")
                self.ensure(dict(self.key, wizard_sha256="2" * 64), builder=fail)
            leg = self.cache.make_leg_overlay(base, self.cache.legs / "new")
            self.assertTrue(leg.exists())
        self.assertTrue(self.cache.list()[0]["active"])
        self.assertFalse(debris.exists())

    def test_same_key_waits_for_one_builder(self):
        entered, release = Event(), Event()

        def delayed(image):
            entered.set()
            if not release.wait(5):
                raise RuntimeError("test did not release builder")
            return self.build(image)

        other = self.open_cache(lock_timeout=5)
        with ThreadPoolExecutor(max_workers=2) as executor:
            first = executor.submit(self.ensure, builder=delayed)
            try:
                self.assertTrue(entered.wait(5))
                second = executor.submit(self.ensure, cache=other)
                with self.assertRaises(FutureTimeout):
                    second.result(timeout=0.2)
            finally:
                release.set()
            self.assertEqual(first.result(timeout=5), second.result(timeout=5))
        self.assertEqual(len(self.builds), 1)

    def test_cli_key_list_verify_prune(self):
        base = self.ensure()
        output = StringIO()
        with redirect_stdout(output):
            self.assertEqual(snapbase.main(["key", str(base.with_name("key.json"))]), 0)
        self.assertEqual(output.getvalue().strip(), snapbase.cache_key(self.cache.bind_inputs(self.key)))
        root = ["--root", str(self.cache.root)]
        with redirect_stdout(StringIO()):
            self.assertEqual(snapbase.main(root + ["list"]), 0)
            self.assertEqual(snapbase.main(root + ["verify"]), 0)
            self.damage_tail(base, restore_time=True)
            self.assertEqual(snapbase.main(root + ["verify", snapbase.cache_key(self.cache.bind_inputs(self.key))]), 1)
            self.assertEqual(snapbase.main(root + ["prune", "--budget", "0"]), 0)
        self.assertFalse(base.exists())
        with redirect_stdout(StringIO()):
            self.assertEqual(snapbase.main(root + ["verify"]), 1)


if __name__ == "__main__":
    unittest.main(verbosity=2)
