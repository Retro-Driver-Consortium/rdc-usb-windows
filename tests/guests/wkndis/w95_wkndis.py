"""w95_wkndis.py - the Windows 95 OSR2 reading of run_wkndis.py (rdc-winwdm record 0030, section 3.8; task 6.3-R).

The machine is run_wwusbd.py's Windows 95 machine (-machine pc,usb=off, -cpu pentium, -icount shift=2) with
qemu-xhci at 00:05.0 and QEMU's usb-net on its port 1 (user networking: 10.0.2.2 answers pings). Two floppies:
A: the MS-DOS 7.1 boot floppy with this rig's AUTOEXEC.BAT, B: the files and SETUP.REG. The steps:
 1. The set-up start (MS-DOS from A:): WINWDM.386 and WKNDIS.SYS to C:\\WINDOWS\\WINWDM (where WINWDM.386 loads
    WKNDIS.SYS as ndis.sys, record 0030 section 3.2), WKNDIS95.INF and WKNDIS95.SYS to its NDIS folder (where the
    kit's installer puts them, docs/using/ndis.md), rdcuxhci.sys and the miniport to SYSTEM32\\DRIVERS, and
    SETUP.REG imported by the disk's real-mode REGEDIT: WDMKIT's StaticVxD as rdc-winwdm's installer writes it,
    and the controller's, root hub's and USB device's devnodes given their hosted drivers (DevLoader *WDMKIT,
    NTMPDriver), as tests/guests/winwdm-usbd and rdc-usb-class-drivers' class rig give them, so that no wizard
    runs for them. The floppies are then taken out and the machine reset.
 2. Windows starts: WINWDM.386 starts the controller and the miniport; WKNDIS.SYS reports WKNDIS\\ADAPTER; the
    Update Device Driver wizard for "WINWDM network adapter" is driven by keys: Next, Other Locations, the NDIS
    folder, Finish; the computer and workgroup names; TCP/IP added in the Network dialog (OSR2 installs IPX/SPX
    and NetBEUI alone); Close; the network setup's copy asking for the "WINWDM NDIS folder" again (given) and for
    the "Windows 95 CD-ROM" files (C:\\WIN95, the base's source folder); the restart answered Yes, with the test
    floppy in B:.
 3. The next start: the logon box (a name, an empty password, confirmed), then B:\\TEST.BAT from Start, Run:
    export the node's keys and ping 10.0.2.2 100 x 32, 100 x 982, 500 x 1472 and 100 x 8000 bytes. On PLUGOUT.TXT
    the host unplugs the device and waits for native removal before plugging it back in. After the replacement
    appears, BIND.BAT exports its binding and probes connectivity. POST.BAT then runs the 100 x 32-byte test
    and writes DONE.TXT. With --release-replug-check, SNAP.BAT exports before a
    second restart and POST.BAT exports after replug and adds the 8000-byte burst.
"""
import os
import re
import shutil
import subprocess
import time

import floppy
import emuhook

XHCI = "PCI\\VEN_1B36&DEV_000D"
ROOT_HUB = "USB\\RDCUXHCI_ROOT_HUB"
NET = os.environ.get("WKNDIS_HWID", "USB\\VID_0525&PID_A4A2")
NET_REV = os.environ.get("WKNDIS_REV", "0000")
NET_INSTANCE = NET + "\\" + os.environ.get("WKNDIS_INST", "1-0000:00:05.0-1")     # read on 95 OSR2: the device's serial "1", controller, port
W95_ARGS = ["-machine", "pc,usb=off", "-cpu", "pentium", "-m", "64", "-vga", "std", "-rtc", "base=localtime",
            "-icount", "shift=2", "-no-shutdown", "-display", "none"]
NDIS_DIR = "C:\\WINDOWS\\WINWDM\\NDIS"

MACHEX = os.environ.get("WKNDIS_MAC", "52-54-00-12-34-56").replace("-", "")
ADAPTER_CREATED = re.compile(r"^WINWDM PnP: (WKNDIS\\ADAPTER\\[0-9A-F]{8}&" + MACHEX + r"): Create_DevNode 0, devnode \w+$", re.M)
ADAPTER_READY = re.compile(r"^wkndis: adapter ready, number (\d+)$", re.M)
ROOT_REENUMERATED = re.compile(r"^WINWDM PnP: %s\\[^:\n]+: Reenumerate_DevNode 0$" % re.escape(ROOT_HUB), re.M)


def old_adapter_retired(debug, adapter_id):
    # WINWDM defers the root hub's native reenumeration until descendant removals are retired.
    child = "WINWDM PnP: %s: REMOVE_DEVICE 00000000\n" % adapter_id
    usb = "WINWDM PnP: %s: REMOVE_DEVICE 00000000\n" % NET_INSTANCE
    child_at = debug.find(child)
    usb_at = debug.find(usb, child_at + len(child))
    return child_at >= 0 and usb_at >= 0 and ROOT_REENUMERATED.search(debug, usb_at + len(usb))


def replacement_adapter(debug, old_number):
    child = ADAPTER_CREATED.search(debug)
    if child and any(m[1] != old_number for m in ADAPTER_READY.finditer(debug)):
        return child[1]


def mstcp_bound(registry, adapter_id):
    section = r"^\[HKEY_LOCAL_MACHINE\\Enum\\%s\\Bindings\]\n" % re.escape(adapter_id)
    return re.search(section + r'[^[]*^"MSTCP\\\\\d{4}"=', registry, re.M | re.I)


def fnv1a(text):
    """WINWDM.386's WkPnpIdHash: the 32-bit FNV-1a of the text in upper case."""
    h = 2166136261
    for ch in text.upper():
        h = ((h ^ ord(ch)) * 16777619) & 0xFFFFFFFF
    return h


def setup_reg(service_image):
    def node(key, desc, hwid, compat, driver_key):
        return ["[HKEY_LOCAL_MACHINE\\Enum\\%s]" % key, "\"Class\"=\"USB\"",
                "\"Driver\"=\"%s\"" % driver_key.replace("\\", "\\\\"), "\"DeviceDesc\"=\"%s\"" % desc,
                "\"Mfg\"=\"QEMU\"", "\"HardwareID\"=\"%s\"" % hwid.replace("\\", "\\\\"),
                "\"CompatibleIDs\"=\"%s\"" % compat.replace("\\", "\\\\"), "\"ConfigFlags\"=hex:00,00,00,00", ""]

    def cls(n, image):
        return ["[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB\\%04d]" % n,
                "\"DriverDesc\"=\"%s hosted by WINWDM (RDC)\"" % image, "\"DevLoader\"=\"*WDMKIT\"",
                "\"NTMPDriver\"=\"%s\"" % image, ""]
    lines = ["REGEDIT4", "", "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT]",
             "\"StaticVxD\"=\"C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386\"", "",
             "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\USB]",
             "@=\"Universal serial bus controller\"", "\"Icon\"=\"-20\"", ""]
    lines += cls(0, "rdcuxhci.sys") + cls(1, "rdcuxhci.sys") + cls(2, service_image)
    parent = XHCI + "\\BUS_00&DEV_05&FUNC_00"
    lines += node(parent, "QEMU xHCI host controller (RDC)",
                  XHCI + "&SUBSYS_11001AF4&REV_01," + XHCI + "&SUBSYS_11001AF4," + XHCI + "&REV_01," + XHCI,
                  XHCI + "&REV_01," + XHCI + ",PCI\\VEN_1B36&CC_0C0330,PCI\\VEN_1B36&CC_0C03,PCI\\VEN_1B36,"
                  "PCI\\CC_0C0330,PCI\\CC_0C03", "USB\\0000")
    for hub in [ROOT_HUB + "\\0", ROOT_HUB + "\\%08X&0" % fnv1a(parent)]:
        lines += node(hub, "USB 3 Root Hub (RDC)", ROOT_HUB, ROOT_HUB, "USB\\0001")
    lines += node(NET_INSTANCE, "QEMU USB network (RDC test)", NET + "&REV_" + NET_REV + "," + NET,
                  "USB\\Class_02&SubClass_06,USB\\Class_02", "USB\\0002")
    return "\n".join(lines) + "\n"


def autoexec(miniport):
    m = os.path.basename(miniport).upper()
    return "\n".join([
        "@ECHO OFF", "C:", "ECHO ##SETUP wkndis## > COM1",
        "MD C:\\WINDOWS\\SYSTEM32", "MD C:\\WINDOWS\\SYSTEM32\\DRIVERS", "MD C:\\WINDOWS\\WINWDM", "MD " + NDIS_DIR,
        "COPY B:\\WINWDM.386 C:\\WINDOWS\\WINWDM\\WINWDM.386",
        "COPY B:\\WKNDIS.SYS C:\\WINDOWS\\WINWDM\\WKNDIS.SYS",
        "COPY B:\\WKNDIS95.INF %s\\WKNDIS95.INF" % NDIS_DIR,
        "COPY B:\\WKNDIS95.SYS %s\\WKNDIS95.SYS" % NDIS_DIR,
        "COPY B:\\RDCUXHCI.SYS C:\\WINDOWS\\SYSTEM32\\DRIVERS\\RDCUXHCI.SYS",
        "COPY B:\\%s C:\\WINDOWS\\SYSTEM32\\DRIVERS\\%s" % (m, m),
        "C:\\WINDOWS\\REGEDIT.EXE /L:C:\\WINDOWS\\SYSTEM.DAT /R:C:\\WINDOWS\\USER.DAT B:\\SETUP.REG",
        "DIR C:\\WINDOWS\\WINWDM > COM1", "DIR %s > COM1" % NDIS_DIR, "DIR C:\\WINDOWS\\SYSTEM32\\DRIVERS > COM1",
        "ECHO ##DONE## > COM1"]) + "\n"


def export_identity(prefix):
    return [
        "START /W REGEDIT /E B:\\%sENUM.REG HKEY_LOCAL_MACHINE\\Enum\\WKNDIS" % prefix,
        "START /W REGEDIT /E B:\\%sNET.REG HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\Net" % prefix,
    ]


def snapshot_bat():
    return "\n".join(["@ECHO OFF"] + export_identity("SNAP") + ["ECHO DONE > B:\\SNAP.OK", ""])


def test_bat(peer):
    return "\n".join([
        "@ECHO OFF",
        "START /W REGEDIT /E B:\\ENUMWKN.REG HKEY_LOCAL_MACHINE\\Enum\\WKNDIS",
        "START /W REGEDIT /E B:\\CLSNET.REG HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\Net",
        "PING -n 100 -w 1000 -l 32 %s > B:\\T3PING1.TXT" % peer,
        "PING -n 100 -w 1000 -l 982 %s > B:\\T3PING2.TXT" % peer,
        "PING -n 500 -w 1000 -l 1472 %s > B:\\T3PING3.TXT" % peer,
        "PING -n 100 -w 1000 -l 8000 %s > B:\\T3PING4.TXT" % peer,
        "ECHO OUT > B:\\PLUGOUT.TXT", ""])


def bind_bat(peer):
    return "\n".join([
        "@ECHO OFF",
        "START /W REGEDIT /E B:\\BIND%1.REG HKEY_LOCAL_MACHINE\\Enum\\WKNDIS",
        "PING -n 1 -w 1000 -l 32 %s > B:\\BIND%%1.TXT" % peer,
        "ECHO DONE > B:\\BIND%1.OK", ""])


def post_bat(peer, large_replug=False):
    lines = ["@ECHO OFF", "PING -n 100 -w 1000 -l 32 %s > B:\\T4PING.TXT" % peer]
    if large_replug:
        lines += export_identity("POST")
        lines.append("PING -n 100 -w 1000 -l 8000 %s > B:\\T4LARGE.TXT" % peer)
    return "\n".join(lines + ["ECHO DONE > B:\\DONE.TXT", ""])


def media(a, work, crlf, w):
    """A: the boot floppy with this rig's AUTOEXEC.BAT; B: the files; T: the test floppy put in B: later."""
    fs = w.Fat12(open(a.boot, "rb").read())
    for n in w.BOOT_DROP:
        fs.delete(n)
    fs.add("AUTOEXEC.BAT", crlf(autoexec(a.miniport)))
    fs.add("CONFIG.SYS", crlf("FILES=30\n"))
    boot = os.path.join(work, "boot-a.img")
    with open(boot, "wb") as f:
        f.write(fs.img)
    stage = os.path.join(work, "floppy-files")
    os.makedirs(stage, exist_ok=True)
    files = []
    for src in [os.path.join(a.winwdm, n) for n in ("WINWDM.386", "WKNDIS.SYS", "WKNDIS95.INF", "WKNDIS95.SYS")] + \
            [os.path.join(a.usb, "rdcuxhci.sys"), a.miniport]:
        d = os.path.join(stage, os.path.basename(src).upper())
        shutil.copyfile(src, d)
        files.append(d)
    p = os.path.join(stage, "SETUP.REG")
    with open(p, "wb") as f:
        f.write(crlf(setup_reg(os.path.basename(a.miniport).lower())))
    files.append(p)
    data = os.path.join(work, "data-b.img")
    floppy.make(data, files, label="WKNDIS")
    tstage = os.path.join(work, "test-files")
    os.makedirs(tstage, exist_ok=True)
    files = []
    peer = a.peer or "10.0.2.2"
    large_replug = getattr(a, "release_replug_check", False)
    batches = [("TEST.BAT", test_bat(peer)), ("BIND.BAT", bind_bat(peer)),
               ("POST.BAT", post_bat(peer, large_replug))]
    if large_replug:
        batches.append(("SNAP.BAT", snapshot_bat()))
    for name, batch in batches:
        path = os.path.join(tstage, name)
        with open(path, "wb") as f:
            f.write(crlf(batch))
        files.append(path)
    test = os.path.join(work, "test-b.img")
    floppy.make(test, files, label="WKNTEST")
    return boot, data, test


def registry_identity(enum, net):
    nodes = re.findall(
        r"^\[HKEY_LOCAL_MACHINE\\Enum\\(WKNDIS\\ADAPTER\\[0-9A-F]{8}&[0-9A-F]{12})\]\r?\n([^[]*)",
        enum, re.M | re.I)
    matches = []
    for node, body in nodes:
        driver = re.search(r'^"Driver"="Net\\\\(\d{4})"', body, re.M | re.I)
        if not driver:
            continue
        section = re.search(r"^\[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\Net\\"
                            + driver[1] + r"\]\r?\n([^[]*)", net, re.M | re.I)
        if section:
            address = re.search(r'^"WkNdisAddress"="([0-9A-F]{12})"', section[1], re.M | re.I)
            if address and address[1].upper() == node.split("&")[-1].upper():
                matches.append((node.upper(), address[1].upper()))
    # This fixture installs one adapter. Multiple linked identities make the
    # snapshot ambiguous and cannot prove that the original adapter survived.
    return matches[0] if len(matches) == 1 else None


def checks(run, add, text, ping_replies, peer, large_replug=False, accept_pre_loss=False):
    d = (text(os.path.join(run, "debugcon.log")) or "").replace(chr(13), "")
    fl = lambda n: text(os.path.join(run, "floppy", n))   # noqa: E731
    add("6.2-R", "WINWDM.386 loads WKNDIS.SYS as ndis.sys (WINWDM loader: library wkndis.sys loaded, DllInitialize succeeded)",
        re.search(r"^WINWDM loader: library wkndis\.sys loaded, DllInitialize succeeded$", d, re.M))
    m = re.search(r"^WINWDM PnP: %s: START_DEVICE 00000000$" % re.escape(NET_INSTANCE), d, re.M)
    add("6.2-R", "the miniport's device started (%s: START_DEVICE 00000000)" % NET_INSTANCE, m)
    add("6.2-R", "the hosted adapter ready (wkndis: adapter ready, number N)",
        re.search(r"^wkndis: adapter ready, number \d+$", d, re.M))
    m = re.search(r"^WINWDM PnP: child (WKNDIS\\ADAPTER\\[0-9A-F]{8}&" + MACHEX + r") of .*$", d, re.M)
    add("6.3-R", "the host's node WKNDIS\\ADAPTER\\<parent hash>&MAC made (record 0030 s3.8)", m,
        m.group(1) if m else "")
    enum = fl("ENUMWKN.REG") or ""
    add("6.3-R", "the node installed from WKNDIS95.INF by the wizard (its Driver is a Net class key)",
        re.search(r'"Driver"="Net\\\\\d{4}"', enum), enum.replace("\r\n", " | ")[:300])
    net = fl("CLSNET.REG") or ""
    add("6.3-R", "the node's software key: DevLoader *ndis, DeviceVxDs wkndis95.sys",
        '"DevLoader"="*ndis"' in net and '"DeviceVxDs"="wkndis95.sys"' in net)
    add("6.3-R", "TCP/IP bound to the node (its Bindings hold MSTCP)", "MSTCP\\\\" in enum)
    for n, count, what in (("T3PING1.TXT", 100, "100 x 32 bytes"), ("T3PING2.TXT", 100, "100 x 982 bytes"),
                           ("T3PING3.TXT", 500, "500 x 1472 bytes (full frames)"),
                           ("T3PING4.TXT", 100, "100 x 8000 bytes (six fragments each)")):
        t = fl(n)
        r = ping_replies(t)
        allowed_loss = accept_pre_loss and n == "T3PING4.TXT"
        add("6.3-R", "the guest pings %s %s: %s" %
            (peer, what, "at least 99 replies" if allowed_loss else "every reply"),
            r == (count, 0) or (allowed_loss and r == (99, 1)),
            ("replies %s, failures %s" % r if r else "not read") + (" | " + t.strip().splitlines()[-1] if t and t.strip() else ""))
    gone = re.search(r"^WINWDM PnP: %s: gone$" % re.escape(NET_INSTANCE), d, re.M)
    after = d[gone.end():] if gone else ""
    add("6.3-R", "the unplug reached WINWDM (the device gone) and the adapter came back (a later wkndis: adapter ready)",
        after and re.search(r"^wkndis: adapter ready, number \d+$", after, re.M))
    r = ping_replies(fl("T4PING.TXT"))
    add("6.3-R", "after the unplug and plug: 100 x 32-byte pings, every reply (the node kept, record 0030 s3.8)",
        r and r[0] == 100 and r[1] == 0, "replies %s, failures %s" % r if r else "not read")
    if large_replug:
        identities = [registry_identity(fl(en) or "", fl(net) or "") for en, net in (
            ("SNAPENUM.REG", "SNAPNET.REG"), ("ENUMWKN.REG", "CLSNET.REG"),
            ("POSTENUM.REG", "POSTNET.REG"))]
        add("6.3-R", "same installed node and WkNdisAddress before restart, after restart and after replug",
            identities[0] is not None and identities[0] == identities[1] == identities[2],
            "; ".join("%s: %s" % (phase, identity or "missing, mismatched or ambiguous identity")
                      for phase, identity in zip(("before restart", "after restart", "after replug"), identities)))
        t4 = fl("T4LARGE.TXT")
        r = ping_replies(t4)
        # the same known early-burst loss as issue 0002 (credited before the replug above): exactly one reply lost
        # and it is the FIRST request of the burst; a loss anywhere later stays a failure
        first_lost = False
        if t4:
            body = [l for l in t4.replace(chr(13), "").split(chr(10)) if l.strip() and not l.startswith("Pinging")]
            first_lost = bool(body) and body[0].startswith("Request timed out")
        credit = accept_pre_loss and r == (99, 1) and first_lost
        add("6.3-R", "after replug: 100 x 8000-byte pings" + (" (99 of 100, the first lost: issue 0002's early-burst loss, credited as before the replug)" if credit else ""),
            r == (100, 0) or credit,
            "replies %s, failures %s" % r if r else "not read")


class W95Reading:
    def __init__(self, a, say, guest_cls, crlf, w):
        self.a, self.say, self.Guest, self.crlf, self.w = a, say, guest_cls, crlf, w
        self.run = os.path.abspath(a.run)
        self.n = 0

    def shot(self, label):
        self.n += 1
        try:
            self.g.q.shot(os.path.join(self.run, "%02d-%s.png" % (self.n, label)))
        except Exception as e:
            self.say(self.run, "screen %s not taken: %s" % (label, e))

    def k(self, *keys, wait=1.0):
        for key in keys:
            self.g.q.key(key, wait)

    def t(self, text):
        self.g.q.type(text)

    def step(self, label, wait):
        time.sleep(wait)
        self.shot(label)

    def dbg(self):
        try:
            return open(os.path.join(self.run, "debugcon.log"), "rb").read().replace(b"\0", b"").decode("latin-1")
        except OSError:
            return ""

    def wait_for(self, pred, limit, what):
        deadline = time.monotonic() + limit
        while time.monotonic() < deadline:
            if self.g.p.poll() is not None:
                self.say(self.run, "QEMU ended while waiting for %s" % what)
                return None
            result = pred()
            if result:
                return result
            time.sleep(5)
        self.say(self.run, "TIMEOUT: %s after %d s" % (what, limit))
        self.shot("timeout")
        return False

    def launch_batch(self, name, args=""):
        # a Run box left open by an earlier command (stale text) takes the keys of this one: close any box first
        self.k("esc", wait=1)
        self.k("esc", wait=1)
        self.k("ctrl-esc", wait=2)
        self.k("r", wait=3)
        # START: the Run box closes at once instead of holding its hourglass while the batch file runs, so the next
        # Run command (the probe after the replug) finds a free box (wwlan4, docs/testing/ndis-lan-readings.md section 6)
        self.t("START B:\\%s.BAT%s\n" % (name, args))

    def floppy_has(self, name):
        return any(entry[0] == name for entry in floppy.entries(self.test)[1])

    def wait_for_binding(self, adapter_id):
        peer = self.a.peer or "10.0.2.2"
        reply = re.compile(r"^Reply from %s: bytes=32\b" % re.escape(peer), re.M | re.I)
        # A pre-bind transmit failure can return immediately. Use fresh files for each attempt.
        for attempt in range(1, 7):
            stem = "BIND%d" % attempt
            # the guest is busy with the new device after the replug: a typed command can lose all but its first key
            # (24-timeout.png of wwlan5-w95-usbnet-large-1 showed "S" in the Run box). Settle, then type, and type
            # again when no output file shows within 30 s.
            time.sleep(30 if attempt == 1 else 5)
            done = False
            for tries in range(4):
                self.launch_batch("BIND", " %d" % attempt)
                for _ in range(6):
                    time.sleep(5)
                    if self.floppy_has(stem + ".OK") or self.floppy_has(stem + ".TXT"):
                        break
                else:
                    self.say(self.run, "%s: the command was not taken (try %d), typing it again" % (stem, tries + 1))
                    self.shot("bind-retype-%d" % (tries + 1))
                    continue
                break
            done = self.wait_for(lambda: self.floppy_has(stem + ".OK"), 120, stem + " probe completion")
            if not done:
                return done
            output = floppy.get(self.test, stem + ".TXT").decode("latin-1")
            if self.floppy_has(stem + ".REG"):
                registry = floppy.get(self.test, stem + ".REG").decode("latin-1").replace("\r", "")
                if mstcp_bound(registry, adapter_id) and reply.search(output):
                    self.say(self.run, "%s: MSTCP binding exported and gateway probe answered" % adapter_id)
                    return True
            self.say(self.run, "%s: replacement MSTCP binding or gateway reply pending" % stem)
        self.say(self.run, "TIMEOUT: replacement MSTCP readiness after six probes")
        self.shot("binding-timeout")
        return False

    def go(self):
        a = self.a
        os.makedirs(self.run, exist_ok=True)
        work = self.run
        boot, data, self.test = media(a, work, self.crlf, self.w)
        disk = os.path.join(self.run, "disk.qcow2")
        qimg = os.path.join(os.path.dirname(a.qemu), "qemu-img.exe")
        subprocess.run([qimg if os.path.exists(qimg) else "qemu-img", "create", "-q", "-f", "qcow2", "-b",
                        os.path.abspath(a.base), "-F", "raw" if not a.base.lower().endswith(".qcow2") else "qcow2", disk],
                       check=True)
        self.say(self.run, "overlay on %s" % a.base)
        args = W95_ARGS + ["-drive", "file=%s,format=qcow2,if=ide,index=0" % disk, "-boot", "a",
                           "-drive", "file=%s,format=raw,if=floppy,index=0" % boot,
                           "-drive", "file=%s,format=raw,if=floppy,index=1" % data,
                           "-device", "qemu-xhci,id=xh,addr=0x5",
                           ] + (emuhook.hub_args() if emuhook.active() else ["-netdev", "user,id=n0"]) + ["-device", usbnet(),
                           "-serial", "file:" + os.path.join(self.run, "com1.log"),
                           "-debugcon", "file:" + os.path.join(self.run, "debugcon.log")]
        self.g = self.Guest(a.qemu, args, self.run, a.port)
        rc = 2
        try:
            rc = self.steps()
        except Exception as e:
            self.say(self.run, "rig error: %r" % e)
        finally:
            self.shot("end")
            self.g.quit()
            self.say(self.run, "QEMU ended")
            out = os.path.join(self.run, "floppy")
            os.makedirs(out, exist_ok=True)
            try:
                for name, _, _, _ in floppy.entries(self.test)[1]:
                    if name.upper().endswith((".TXT", ".REG")):
                        with open(os.path.join(out, name), "wb") as f:
                            f.write(floppy.get(self.test, name))
            except Exception as e:
                self.say(self.run, "test floppy unreadable: %s" % e)
            for f in (disk,):
                try:
                    os.remove(f)
                except OSError:
                    pass
        return rc

    def steps(self):
        q = self.g.q
        com1 = os.path.join(self.run, "com1.log")
        ok = self.wait_for(lambda: b"##DONE##" in open(com1, "rb").read(), 900, "the set-up start's ##DONE##")
        if not ok:
            return 3 if ok is None else 2
        self.shot("setup-done")
        q.hmp("eject -f floppy0")
        q.hmp("eject -f floppy1")
        q.hmp("system_reset")
        self.say(self.run, "set-up start done; floppies out, reset")
        if getattr(self.a, "expect_refusal", False):
            return self.refusal_wait()
        ok = self.wait_for(lambda: re.search(r"WKNDIS\\ADAPTER\\[0-9A-F]{8}&\w+: Create_DevNode", self.dbg()), 1500,
                           "the WKNDIS\\ADAPTER node")
        if not ok:
            return 3 if ok is None else 2
        rtm = getattr(self.a, "rtm", False)
        if getattr(self.a, "rtm_explore", False):
            return self.rtm_dialogs()
        if rtm:
            # first release: New Hardware Found (a driver from disk is the default choice), Install From Disk, then the names box
            self.step("rtm-hw-found", 60)
            self.k("ret")
            self.step("rtm-install-from-disk", 20)
            self.t(NDIS_DIR)
            self.k("ret")
            self.step("names-ask", 60)
            self.k("ret")
        else:
            self.step("wizard", 60)                 # Update Device Driver Wizard: WINWDM network adapter
            self.k("ret")
            self.step("wizard-not-found", 50)       # unable to locate a driver: Other Locations
            self.k("alt-o")
            self.step("other-location", 10)
            self.t(NDIS_DIR)
            self.k("ret")
            self.step("wizard-found", 45)           # found WINWDM network adapter in Ndis: Finish
            self.k("ret")
            self.step("names-ask", 60)              # you must provide computer and workgroup names: OK
            self.k("ret")
        self.step("network-identification", 20)
        self.t("WKNDIS95")
        self.k("tab")
        self.t("WORKGROUP")
        self.k("ctrl-shift-tab")
        self.step("network-configuration", 5)
        self.k("alt-a")
        self.step("component-type", 6)
        self.k("p", "ret")
        self.step("protocols", 20)
        self.k("m", wait=2)
        self.k("tab", "t")
        self.step("tcpip-chosen", 4)
        self.k("ret")
        self.step("tcpip-added", 15)
        self.k("ret")                           # Close
        self.step("insert-winwdm", 40)          # Insert Disk: WINWDM NDIS folder
        self.k("ret")
        self.step("copy-from-winwdm", 10)
        self.t(NDIS_DIR)
        self.k("ret")
        self.step("insert-win95", 40)           # Insert Disk: Windows 95 CD-ROM
        self.k("ret")
        self.step("copy-from-win95", 10)
        self.t("C:\\WIN95")
        self.k("ret")
        self.step("restart-ask", 150)           # System Settings Change: restart now? Yes
        q.hmp("change floppy1 %s raw" % self.test.replace("\\", "/"))
        self.k("alt-y")
        n0 = self.dbg().count("wkndis: adapter ready")
        ok = self.wait_for(lambda: self.dbg().count("wkndis: adapter ready") > n0, 1500, "the next start's adapter")
        if not ok:
            return 3 if ok is None else 2
        self.step("logon", 120)                 # Enter Windows Password
        self.t("rdc")
        self.k("ret")
        self.step("password-confirm", 20)
        self.k("ret")
        self.step("desktop", 90)
        if getattr(self.a, "release_replug_check", False):
            self.launch_batch("SNAP")
            ok = self.wait_for(lambda: self.floppy_has("SNAP.OK"), 120, "the pre-restart registry snapshot")
            if not ok:
                return 3 if ok is None else 2
            n0 = self.dbg().count("wkndis: adapter ready")
            self.k("ctrl-esc", "u", "alt-r", "ret", wait=3)
            ok = self.wait_for(lambda: self.dbg().count("wkndis: adapter ready") > n0, 1500,
                               "the adapter after a second Windows restart")
            if not ok:
                return 3 if ok is None else 2
            self.step("restart-logon", 120)
            self.k("ret")
            self.step("restart-desktop", 90)
        self.launch_batch("TEST")
        self.step("test-started", 10)
        ok = self.wait_for(lambda: self.floppy_has("PLUGOUT.TXT"), 3600, "PLUGOUT.TXT")
        if not ok:
            return 3 if ok is None else 2
        return self.replug(q)

    def refusal_wait(self):
        """A KMDF build: no adapter node appears; the hosted loader refuses the image by name and the system keeps running."""
        seen = self.wait_for(lambda: re.search(r"wdfldr", self.dbg(), re.I), 900, "the loader's line naming wdfldr")
        if not seen:
            return 3 if seen is None else 2
        self.say(self.run, "refusal line seen; watching the system for 120 s")
        time.sleep(120)
        self.shot("after-refusal")
        if self.g.p.poll() is not None:
            self.say(self.run, "QEMU ended after the refusal")
            return 3
        return 0

    def rtm_dialogs(self):
        """Windows 95 first release: the hardware dialogs for the WKNDIS node. Explore mode: screens only."""
        if getattr(self.a, "rtm_explore", False):
            # first look: New Hardware Found, "Driver from disk provided by hardware manufacturer" is the default; OK
            self.step("rtm-hw-found", 90)
            self.k("ret")
            self.step("rtm-install-from-disk", 40)
            self.t(NDIS_DIR)
            self.k("ret")
            for i in range(30):
                self.step("rtm-explore-%02d" % i, 30)
            return 2
        return 2

    def replug(self, q):
        before = self.dbg()
        normalized = before.replace("\r", "")
        children = ADAPTER_CREATED.findall(normalized)
        numbers = ADAPTER_READY.findall(normalized)
        if not children or not numbers:
            self.say(self.run, "old WKNDIS adapter was not recorded")
            return 2

        q.cmd("device_del", id="dev1")
        self.say(self.run, "QMP unplug requested")
        detached = self.wait_for(lambda: all(entry["name"] != "dev1" for entry in
                                             q.cmd("qom-list", path="/machine/peripheral")),
                                 20, "QEMU device removal")
        if not detached:
            return 3 if detached is None else 2
        hold = getattr(self.a, "hold", False)
        retired = self.wait_for(lambda: old_adapter_retired(self.dbg()[len(before):].replace("\r", ""), children[-1]),
                                1800 if hold else 180, "old adapter and USB native retirement")
        if not retired:
            return 3 if retired is None else 2
        self.say(self.run, "old adapter and USB native retirement observed: " + retired[0])
        if hold:
            time.sleep(60)

        replug_at = len(self.dbg())
        if emuhook.active():
            emuhook.replug_prepare(q)
        dev = usbnet().split(",")
        q.cmd("device_add", driver=dev[0], **dict(p.split("=", 1) for p in dev[1:]))
        self.say(self.run, "QMP replug complete")
        adapter = self.wait_for(lambda: replacement_adapter(self.dbg()[replug_at:].replace("\r", ""), numbers[-1]),
                                600 if hold else 240, "replacement adapter and devnode")
        if not adapter:
            return 3 if adapter is None else 2
        bound = self.wait_for_binding(adapter)
        if not bound:
            return 3 if bound is None else 2

        self.launch_batch("POST")
        ok = self.wait_for(lambda: self.floppy_has("DONE.TXT"), 1800, "POST.BAT's DONE.TXT")
        self.step("test-done", 5)
        return 0 if ok else 3 if ok is None else 2


def usbnet():
    if emuhook.active():
        return emuhook.device()
    return "usb-net,id=dev1,netdev=n0,bus=xh.0,port=1,mac=52:54:00:12:34:56"
