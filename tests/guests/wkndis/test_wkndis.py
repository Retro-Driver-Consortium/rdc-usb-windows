# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.
"""Host controls for the USB-net restart and replug readings."""
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import run_wkndis as r
import w95_wkndis as w95

PEER = "10.0.2.2"
ADDRESS = "525400123456"
NODE = r"WKNDIS\ADAPTER\8A74049E&" + ADDRESS
ENUM = '[HKEY_LOCAL_MACHINE\\Enum\\%s]\r\n"Driver"="Net\\\\0000"\r\n' % NODE
NET = ('[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\Net\\0000]\r\n'
       '"WkNdisAddress"="%s"\r\n' % ADDRESS)


class Replug(unittest.TestCase):
    def test_batches(self):
        nt = r.nt_test_cmd(PEER, False, large_replug=True).splitlines()
        small = r"ping -n 100 -l 32 %s > a:\t4ping.txt" % PEER
        large = r"ping -n 100 -l 8000 %s > a:\t4large.txt" % PEER
        self.assertLess(nt.index(small), nt.index(large))
        self.assertLess(nt.index(large), nt.index(r"ipconfig /all > a:\t4ipc.txt"))
        self.assertIn(r"echo OUT > a:\plugout.txt", nt)
        self.assertFalse(any("ftp" in line.lower() for line in nt))

        snapshot = w95.snapshot_bat().splitlines()
        post = w95.post_bat(PEER, True).splitlines()
        for prefix, lines, end in (("SNAP", snapshot, "SNAP.OK"), ("POST", post, "DONE.TXT")):
            first = (r"START /W REGEDIT /E B:\%sENUM.REG HKEY_LOCAL_MACHINE\Enum\WKNDIS" % prefix)
            second = (r"START /W REGEDIT /E B:\%sNET.REG "
                      r"HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\Net" % prefix)
            self.assertLess(lines.index(first), lines.index(second))
            self.assertLess(lines.index(second), lines.index(r"ECHO DONE > B:\%s" % end))
        self.assertIn(r"PING -n 100 -w 1000 -l 8000 %s > B:\T4LARGE.TXT" % PEER, post)

    def test_identity(self):
        self.assertEqual(w95.registry_identity(ENUM, NET), (NODE, ADDRESS))
        self.assertEqual(w95.registry_identity(ENUM.lower(), NET.lower()), (NODE, ADDRESS))
        for enum, net in ((ENUM, NET.replace(ADDRESS, "A" + ADDRESS[1:])),
                          (ENUM.replace(ADDRESS, "A" + ADDRESS[1:]), NET),
                          (ENUM, NET.splitlines()[0]),
                          (ENUM.splitlines()[0], NET),
                          (ENUM, NET.replace(ADDRESS, ADDRESS[:-1])),
                          (ENUM, NET.replace(ADDRESS, ADDRESS + "0")),
                          (ENUM + ENUM.replace("8A74049E", "8B74049E"), NET)):
            self.assertIsNone(w95.registry_identity(enum, net))

    def test_only_pre_replug_large_can_lose_one(self):
        reads = {"T3PING1.TXT": "99/1", "T3PING4.TXT": "99/1", "T4LARGE.TXT": "99/1"}
        for lenient in (False, True):
            rows = {}
            w95.checks("fixture", lambda task, name, ok, seen="": rows.update({name: bool(ok)}),
                       lambda path: reads.get(Path(path).name),
                       lambda text: tuple(map(int, text.split("/"))) if text else None,
                       PEER, True, lenient)
            suffix = "at least 99 replies" if lenient else "every reply"
            self.assertEqual(rows["the guest pings %s 100 x 8000 bytes (six fragments each): %s"
                                  % (PEER, suffix)], lenient)
            self.assertFalse(rows["the guest pings %s 100 x 32 bytes: every reply" % PEER])
            self.assertFalse(rows["after replug: 100 x 8000-byte pings"])

    def test_flags_and_saved_reading(self):
        flags = ["--release-replug-check", "--accept-osr2-pre-loss"]
        a = r.parse_args(["w95"] + flags)
        self.assertTrue(a.release_replug_check and a.accept_osr2_pre_loss)
        for args in (["nt"] + flags, ["w95", flags[1]],
                     ["nt", "--dev", "rtl8157", flags[0]]):
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                r.parse_args(args)
        with tempfile.TemporaryDirectory() as root:
            Path(root, "args.json").write_text(json.dumps(dict(
                peer=PEER, release_replug_check=a.release_replug_check,
                accept_osr2_pre_loss=a.accept_osr2_pre_loss)), encoding="ascii")
            Path(root, "result.json").write_text('{"exit": 0, "hashes": {}}', encoding="ascii")
            with patch.object(sys, "argv", ["run_wkndis.py", "check", "w95", root]), \
                    patch.object(r, "w95_checks", return_value=[]) as evaluate, patch.object(r, "finish"):
                r.main()
            evaluate.assert_called_once_with(root, PEER, True, True)


if __name__ == "__main__":
    unittest.main()
