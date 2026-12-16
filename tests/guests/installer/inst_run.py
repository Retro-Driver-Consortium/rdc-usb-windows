"""One install reading of the installer on one Windows 2000 to 10 guest
(README.md): RDCUINST.EXE /yes from a package on the medium (the install),
the controller and its devices read after a cold start (a USB keyboard
typed on, a file written to a High-Speed stick and compared), the install
run again (the update), a restart, the uninstall, a restart, and what is
left. With --two-runs the install is run twice in the first start, without
and then with /xhci (Windows 8 and later, where Windows' own driver runs
the controller). With --short the reading is the install and the
uninstall alone, each followed by its start. With --two-xhci the machine
has a second qemu-xhci at 00:0b.0, which the guest leaves with no driver
before the install. With --other the reading is another one: the
controller with no driver, disabled, bound to a service that takes no
device, and that one disabled, and RDCUINST.EXE /list in each state
(guest/XLEG.CMD). With --take the reading is the takeover's give-back
(design record 0002, section 8.10): the controller bound to that
service, the install with /xhci /takeover, a restart, the uninstall, a
restart. With --mixed the machine has the second qemu-xhci and the
reading is the box's default with this project's driver on one
controller and Windows' own on the other: the install with /xhci, the
first controller given Windows' usbxhci.inf back, a restart, /list.
With --control nothing is installed: three starts of the machine, two
restarts between them, and the System log's unclean-shutdown events.
With --installed-uninstall it is the install and then the uninstall
run from the installed copy, which hands the uninstall to a copy of
itself in a folder under TEMP (guest/ULEG.CMD, guest/UWATCH.CMD).
With --unattended it is design record 0002, section 9.3's reading: the
script installer's /list, the window's unattended install with the
script installer started while it runs (the run's guard), after a cold
start the script installer on the same version and with /force, and the
uninstall by the installed script installer (guest/NLEG.CMD,
guest/NWAIT.CMD).
With --upgrade it is the upgrade from xHCI98 (design record 0002,
section 6.9, items 1 and 2; guest/UPLEG.CMD): xHCI98's release folder
(the argument) installed by its own INSTALL.BAT, a restart, then with
the keyboard and the stick there from power-on the script installer with
/upgrade /yes, a restart, and up to five starts after it, each read
(the finishing program's run, the journal, the bindings); with
--upgrade-how noswitch the script installer without /upgrade instead
(to stop, exit 5, nothing changed), and with --upgrade-how ref xHCI98's
own uninstall and this package's install, the end state's reference.
upg_eval.py judges it; --upgrade-expect says which build (task 11.31
alone, or with task 11.32). With --upgrade-tb xHCI98 is installed with
its Thunderbolt part (INSTALL.BAT /thunderbolt) from a package of
make_pkg.py --cm, and the reading is judged also by design record 0056,
section 8 (the mark service's start and stop, every filter list naming
one of xHCI98's filters, the check after the restart, stage 2's
removals); with --upgrade-mark the machine has the pci-bridge at 00:09.0
and before the upgrade a mark naming xhcicm is planted in its
LowerFilters and in a critical device entry's beside another name.
With --ehci-box it is the acting EHCI box on 2000 SP3 or XP first
release, with ICH9 companions; --ehci-alone uses usb-ehci alone.
--ehci-refuse reads refusal on 2000 SP4 or XP SP3. guest/ELEG.CMD
runs RDCUINST.EXE; ehcibox_eval.py judges the evidence. The short XP
diagnosis reads the first start after the install began. Exit 1 means
the reading did not end. An ended short reading exits 2 for a reported
install exit other than 0 or 3. After those checks, an offline XP artifact
collection error exits 4. An ended reading with a failed or missing check
also exits 2.
With --tb the reading is the Thunderbolt and USB4 parts' (design record
0002, section 9.4; guest/TLEG.CMD), on a package of make_pkg.py --cm or,
on 64-bit Windows, a whole build's package signed by
scripts/sign-test.ps1; the machine has a QEMU pci-bridge at 00:09.0, a
tunnel port rdcucmf.inf has a model line for. --tb pkg is the package
check: /list /thunderbolt, then copies of the package without XHCIPFW's
file, without the mark service and without the connection manager, each
run as an install that is to stop before any change. --tb install is
the install with /yes /thunderbolt, a cold start, the update, the
uninstall, a restart; with --tbnet /tbnet is added and /list
/thunderbolt is run without and with /tbnet first (design record 0032,
section 11.3, E1 and E2). tb_eval.py judges the reading: exit 2 where it
ended and a check failed or was not read.

  python inst_run.py --guest <profile> --base <image> --package <folder>
                     --bin <folder> --work <folder> --port N [--name N]
                     [--bare-setup] [--two-runs] [--short] [--two-xhci]
                     [--move] [--other] [--take] [--mixed] [--control]
                     [--installed-uninstall] [--unattended]
                     [--ehci-box|--ehci-refuse] [--ehci-alone]
                     [--ehci-first-boot-only] [--seven-zip PATH]
                     [--tb pkg|install [--tbnet]] [--qemu exe]
                     [--upgrade <xHCI98 folder> [--upgrade-how switch|
                     noswitch|ref] [--upgrade-expect 1131|1132]
                     [--upgrade-tb [--upgrade-mark]]]

--package is make_pkg.py's folder. --bin is the folder
tests/guests/rdcu-nt's build-rdcudev.cmd built into (x86\\ and amd64\\
RDCUDEV.EXE). The base image is only read. The boots, the poller, the
devices and the host's answers to the dialogs are
tests/guests/rdcu-nt/run_rdcu.py's, imported, not copied.

The machine: the profile's, with one qemu-xhci at 00:0a.0 that has four
USB 2.0 root ports of which two are also SuperSpeed ports (p2=4,p3=2): the
keyboard is on port 1 and the stick on port 4, which has no SuperSpeed
side, so the stick attaches at High Speed.
"""

import argparse
import hashlib
import json
import os
import random
import re
import shutil
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'rdcu-nt'))
sys.path.insert(0, HERE)
sys.path.append(os.path.dirname(HERE))
from usb_qtree import usb_scsi_disk_on_port  # noqa: E402
from rigcore import tree_report  # noqa: E402
import qemuguest as q     # noqa: E402
import run_rdcu           # noqa: E402
import tb_eval            # noqa: E402
import upg_eval           # noqa: E402
import ehcibox_eval
sys.path.insert(0, os.path.join(HERE, '..', 'ehci'))
import run_ehci
from ehcibox_rig import EhciMachine, load_ehci_screens, msgina_failure, xp_boot_artifacts

GUEST = os.path.join(HERE, 'guest')

# The tunnel port of a --tb reading: QEMU's pci-bridge, PCI\VEN_1B36&
# DEV_0001, which rdcucmf.inf lists for the emulator (question 1290).
TB_BRIDGE = ['-device', 'pci-bridge,id=tbbr,chassis_nr=1,addr=0x9']
RDCU_GUEST = os.path.join(HERE, '..', 'rdcu-nt', 'guest')

# A Windows 10 x86 base installed on the i440FX machine with an IDE disk
# and autologon. The board is named q35 only so that run_rdcu's reading of
# xHCI98's boot menu is not made: this base shows none.
run_rdcu.PROFILES['10pc'] = dict(
    name='Windows 10 (i440FX base)', arch='x86', layout='qwerty', watch='nt6', board='q35',
    elevate='runbox',
    hw=['-machine', 'pc', '-accel', 'tcg,thread=multi', '-cpu', 'qemu64', '-smp', '2',
        '-m', '3072', '-rtc', 'base=localtime'], vga='VGA')

# A Windows 10 x64 base installed on the i440FX machine (its README: -machine
# pc, qemu64, two processors, 4096 MB, an IDE disk, autologon).
run_rdcu.PROFILES['1064pc'] = dict(
    name='Windows 10 x64 (i440FX base)', arch='amd64', layout='qwerty', watch='nt6', board='q35',
    elevate='runbox',
    hw=['-machine', 'pc', '-accel', 'tcg,thread=multi', '-cpu', 'qemu64', '-smp', '2',
        '-m', '4096', '-rtc', 'base=localtime'], vga='VGA')

# The prepared 8.1 x64 image uses the same i440FX IDE layout.
run_rdcu.PROFILES['8164pc'] = dict(run_rdcu.PROFILES['1064pc'],
    name='Windows 8.1 x64 (i440FX base)', elevate='winx')

# XP x64, as xHCI98 ran its XP x64 image: i440FX, qemu64, 2048 MB.
run_rdcu.PROFILES['xp64'] = dict(
    name='Windows XP x64', arch='amd64', layout='dvorak', watch='xp', board='i440', signing_ignore=True,
    hw=run_rdcu.I440 + ['-cpu', 'qemu64', '-smp', '2', '-accel', 'tcg,thread=multi', '-m', '2048',
                        '-rtc', 'base=localtime'], vga='VGA')

RANDS = ('RAND1.BIN', 'RAND2.BIN', 'RAND3.BIN')


PSW_MUX = re.compile(r"\busb_ehci_mux port 0 -> (ehci|partner|none)\b")
PSW_TRACES = ('usb_ehci_mux', 'usb_xhci_psw')


def psw_snapshot(usb, tree, trace):
    # The mux changes which controller sees the connection. The qdev parent
    # remains EHCI, so use the mux trace for ownership and the live USB
    # inventory to establish that the sole stick is still attached.
    routes = PSW_MUX.findall(trace)
    storage = re.findall(r'(?m)^ +dev: usb-(?:storage|uas(?:-storejet)?|bot), id "[^"\r\n]*"\r?$', tree)
    live = re.findall(r'(?m)^ +Device \d+\.\d+, Port 1, Speed 480 Mb/s, Product [^\r\n]+, ID: pswstick\r?$', usb)
    attached = (len(storage) == len(live) == 1 and
                usb_scsi_disk_on_port(tree, 'usb-storage', 'pswstick', 'ehci.0', 1, 'rstk'))
    return dict(route=routes[-1] if routes else None, attached=attached,
                routed='partner' in routes,
                usb=usb, qtree=tree)


def psw_checks(leg, logs, lines, snapshots, driver_trace, readback, boots, model_routes):
    """Evaluate the XP fresh install or the update over an explicit zero."""
    def value(phase):
        match = re.search(r'(?im)^[ \t]*RdcUsbIntelPortSwitch[ \t]+REG_DWORD[ \t]+0x([0-9a-f]+)\s*$',
                          logs.get('psw-' + phase, ''))
        return int(match[1], 16) if match else None

    def on_bus(phase, route):
        s = snapshots.get(phase, {})
        return s.get('route') == route and s.get('attached') is True

    def success(name):
        exits = [line.split()[-1] for line in lines if line.startswith('R EXIT ' + name + ' ')]
        return len(exits) == 1 and exits[0] in ('0', '3')

    expected = 1 if leg == 'fresh' else 0
    checks = {
        'install': success('psw-install'),
        'initial-ehci': on_bus('before', 'ehci'),
        'after-install-value': value('installed') == expected,
        'after-restart-value': value('final') == expected,
        'end': 'R END psw' in lines,
    }
    if leg == 'fresh':
        phase_boots = [snapshots.get(phase, {}).get('boot') for phase in ('before', 'guard', 'final')]
        checks['fresh-boot-order'] = len(boots) == 3 and phase_boots == boots
        report_log = tree_report.xhci_log_text(logs.get('psw-guard-driver', ''))
        verdicts = re.findall(r'\bpsw\.setup\.verdict=([0-9a-fA-F]{8})\b', report_log)
        # The verdict occupies the low byte, with the reason above it.
        checks['first-session-guard'] = any(int(v, 16) & 0xff == 0x0d for v in verdicts)
        checks['guard-value'] = value('guard') == 1
        checks['guard-ehci'] = on_bus('guard', 'ehci') and set(model_routes.get(phase_boots[1], [])) == {'ehci'}
        checks['originally-absent'] = ('unable to find the specified registry key or value'
                                       in logs.get('psw-before', '').lower())
        output = [line.strip() for line in logs.get('out-psw-install', '').splitlines()]
        log = [re.sub(r'^\[\d\d:\d\d:\d\d\.\d{3}\] ', '', line).strip()
               for line in logs.get('log-psw-install', '').splitlines()]
        confirmed = 'RdcUsbIntelPortSwitch set to 1 for all controllers.'
        write = (r'wrote HKLM\System\CurrentControlSet\Services\RdcUsb'
                 r'\RdcUsbIntelPortSwitch = 1 (absent; Setup'
                 "'s proposal, task 49.47)")
        # The engine logs the write only after RegSetValueExA succeeds.
        checks['written-after-results'] = (
            output.count('Results:') == output.count(confirmed) == 1 and
            output.index('Results:') < output.index(confirmed) and
            log.count('Results:') == log.count(write) == 1 and
            log.index('Results:') < log.index(write))
        route = re.findall(r'(?:XUSB2PR now|psw\.xusb2pr)=([0-9a-fA-F]{8})\b', driver_trace)
        checks['driver-route'] = any(int(v, 16) & 1 for v in route)
        checks['final-xhci'] = on_bus('final', 'partner')
        for action in ('write', 'read'):
            prefix = 'R CHECK psw-stick-' + action + ' '
            checks['stick-' + action] = any(l.startswith(prefix + 'PASS') for l in lines) and not any(
                l.startswith(prefix + 'FAIL') for l in lines)
        checks['stick-host-readback'] = readback
    else:
        checks['explicit-zero'] = value('before') == 0 and value('before-update') == 0
        checks['update'] = success('psw-update')
        checks['after-update-value'] = value('updated') == 0
        checks['update-ehci'] = on_bus('before-update', 'ehci')
        checks['final-ehci'] = on_bus('final', 'ehci')
        checks['never-routed'] = not any(s.get('routed') for s in snapshots.values())
        checks['all-starts-ehci'] = bool(boots) and set(boots) == model_routes.keys() and all(
            set(routes) == {'ehci'} for routes in model_routes.values())
    return checks


class Install(EhciMachine, run_rdcu.Reading):
    # The upgrade reading: the install's restart, the script installer's,
    # and five starts after stage 1 (the reading's own six, one more).
    max_boots = 7

    def __init__(self, a):
        super().__init__(a)
        self.psw_snapshots = {}
        self.psw_final_tag = None
        if getattr(a, 'ehci_box', False):
            # SP3 and first-release bases have different HALs from refusal bases.
            self.p.update(run_ehci.PROFILES[a.guest])
            self.layout = self.p['layout']
        if getattr(a, 'signing_ignore', False):
            # The unsigned-driver policy set to Ignore in the set-up boot, as the XP profiles do.
            self.p['signing_ignore'] = True

    def wait_desktop(self, proc, minimum, maximum):
        if not getattr(self.a, 'ehci_box', False):
            return super().wait_desktop(proc, minimum, maximum)
        return run_ehci.Rig.desktop(self, proc, 'desktop-%d' % len(self.boots), minimum, maximum)

    def enter_logon(self, tag):
        name = tag + '-logon'
        restart = msgina_failure(self.shot(name))
        q.send_chord(self.qmp, 'ret')
        if restart:
            self.note('%s: msgina.dll failed to load; Enter sent for Restart (%s.png)' % (tag, name))
        else:
            self.note('%s: Enter sent for the 2000 logon or an unrecognised dialog' % tag)
        return restart

    def boot_watcher(self, tag):
        if not self.a.ehci_box:
            return super().boot_watcher(tag)
        w = load_ehci_screens().Watcher(self.qmp, self.layout, 'xp', self.shots, self.note,
                                        any_size_logo=self.xp_ehci())
        w.prefix = tag + '-'
        return w

    def before_poller(self, w, tag, elapsed):
        if self.a.ehci_box:
            w.fnh = False
            if w.look():
                return
            if (self.a.guest == '2000' and not self.logon_sent and elapsed >= 120
                    and q.settled(self.qmp, os.path.join(self.dir, 'g.ppm'), 8)):
                self.enter_logon(tag)
                self.logon_sent = True
                return
        super().before_poller(w, tag, elapsed)

    def xp_ehci(self):
        return self.a.ehci_box and self.a.guest == 'xp'

    def install_seen(self):
        if getattr(self.a, 'psw', None):
            return any(line.startswith('R EXIT psw-install ') for line in self.all_lines())
        return super().install_seen()

    def on_line(self, line, watcher):
        if getattr(self.a, 'uas_copy', False) and line == 'R WANT install-uas':
            from install import uas_copy
            uas_copy.attach(self)
            return
        if getattr(self.a, 'psw', None) and line.startswith('R WANT psw '):
            self.note('guest: ' + line)
            phase = line.split()[-1]
            tag = self.boots[-1]
            usb = q.hmp(self.qmp, 'info usb')
            tree = q.hmp(self.qmp, 'info qtree')
            with open(os.path.join(self.dir, 'psw-%s.log' % tag), encoding='ascii', errors='replace') as f:
                self.psw_snapshots[phase] = dict(psw_snapshot(usb, tree, f.read()), boot=tag)
            if phase == 'final':
                self.psw_final_tag = tag
            return
        if line == 'R WANT finish-pnp' and self.a.ehci_box:
            self.note('guest: ' + line)
            watcher.fnh = True
            watcher.look()
            return
        super().on_line(line, watcher)

    def leg(self):
        if not self.xp_ehci():
            return super().leg()
        stop = threading.Event()
        capture = threading.Thread(target=self.capture_xp_screens, args=(stop,))
        capture.start()
        try:
            return super().leg()
        finally:
            stop.set()
            capture.join()

    def capture_xp_screens(self, stop):
        # Poll COM1 independently of the device operations and power-off
        # waits, which can block the leg's main loop for several minutes.
        scratch = os.path.join(self.dir, 'xp-boot.ppm')
        tag = None
        number = 0
        due = 0
        phase_one = False
        while not stop.is_set():
            if not phase_one:
                phase_one = self.phase_seen(1)
            if phase_one and self.boots:
                current = self.boots[-1]
                if current != tag:
                    tag = current
                    number = 0
                    due = 0
                now = time.monotonic()
                if now >= due:
                    number += 1
                    path = os.path.join(self.shots, '%s-xp-boot-%04d.png' % (tag, number))
                    q.shot(self.qmp, path, scratch)
                    due = now + 10
            stop.wait(1)

    def setup_boot(self):
        if not getattr(self.a, 'ehci_box', False):
            return super().setup_boot()
        for tag in run_ehci.start_names('setup', getattr(self.a, 'starts', 16)):
            if self.ehci_setup_start(tag):
                return
            self.note('%s: set-up did not log on or say OK; trying another cold start' % tag)
        raise RuntimeError('EHCI set-up exhausted its start budget without SETUP OK')

    def ehci_setup_start(self, tag):
        proc = self.start(tag)
        serial = os.path.join(self.dir, 'serial-%s.log' % tag)
        try:
            if not self.wait_desktop(proc, 120, 1200):
                return False
            w = run_rdcu.screens.Watcher(self.qmp, self.layout, 'xp', self.shots, self.note)
            w.prefix = tag + '-'
            self.note('%s: %s' % (tag, w.cancel_fnh()))
            self.shot(tag + '-desktop')
            # Issue 0033: XP RTM took QWERTY even with the Dvorak profile.
            # The layout affects Win+R as well as the command it opens.
            first = 'qwerty' if self.a.guest == 'xp' else self.p['layout']
            second = 'dvorak' if first == 'qwerty' else 'qwerty'
            for layout in (first, second):
                self.layout = layout
                for letter in ('D', 'E', 'F'):
                    if proc.poll() is not None:
                        return False
                    self.note('%s: trying RSETUP on %s: (layout %s)' % (tag, letter, layout))
                    self.run_box('%s:\\RSETUP.CMD %s' % (letter, letter))
                    deadline = time.time() + 120
                    while time.time() < deadline:
                        lines = q.serial_lines(serial, 'R ')
                        if 'R SETUP OK' in lines:
                            self.note('%s: poller set up on %s: (layout %s)' % (tag, letter, layout))
                            # 2000 RSETUP powers itself off; XP needs shutdown.
                            if self.a.guest != '2000':
                                self.run_box('shutdown -s -f -t 0')
                            if not self.wait_off(proc):
                                raise RuntimeError('the guest did not switch off after the set-up')
                            return True
                        if 'R SETUP FAIL' in lines:
                            raise RuntimeError('%s: RSETUP reported FAIL on %s:' % (tag, letter))
                        if proc.poll() is not None:
                            return False
                        time.sleep(3)
                    self.shot('%s-try-%s-%s' % (tag, layout, letter))
            return False
        except (OSError, RuntimeError, q.QmpError) as error:
            if proc.poll() is not None:
                return False
            # A guest restart can close QMP before QEMU reports its exit.
            if isinstance(error, (OSError, q.QmpError)):
                for _ in range(15):
                    time.sleep(1)
                    if proc.poll() is not None:
                        return False
            raise
        finally:
            q.stop_qemu(proc, self.qmp)

    def prepare(self):
        if os.path.exists(self.dir):
            raise SystemExit('%s exists already: a reading starts from a new folder' % self.dir)
        os.makedirs(self.shots)
        fmt = q.image_format(self.qimg, self.a.base)
        self.disk = os.path.join(self.dir, 'disk.qcow2')
        q.new_overlay(self.qimg, self.a.base, fmt, self.disk)
        self.note('overlay %s over %s (%s)' % (self.disk, self.a.base, fmt))
        m = os.path.join(self.dir, 'medium')
        os.makedirs(os.path.join(m, 'RDATA'))
        for f in os.listdir(RDCU_GUEST):
            if f.upper().endswith(('.CMD', '.VBS', '.REG')):
                shutil.copy(os.path.join(RDCU_GUEST, f), m)
        tb = getattr(self.a, 'tb', None)
        if self.ehci_mode():
            shutil.copy(os.path.join(GUEST, 'ELEG.CMD'), os.path.join(m, 'RLEG.CMD'))
            if self.a.ehci_box:
                shutil.copy(os.path.join(HERE, '..', 'tray', 'guest', 'YSAVER.VBS'), m)
            for flag, on in (('EREFUSE.TXT', self.a.ehci_refuse), ('EALONE.TXT', self.a.ehci_alone),
                             ('EXPBOOT.TXT', self.xp_ehci()), ('EFIRST.TXT', self.a.ehci_first_boot_only)):
                if on:
                    with open(os.path.join(m, flag), 'w') as f:
                        f.write('x\n')
        elif getattr(self.a, 'upgrade', None):
            shutil.copy(os.path.join(GUEST, 'UPLEG.CMD'), os.path.join(m, 'RLEG.CMD'))
            shutil.copytree(self.a.upgrade, os.path.join(m, 'X98'))
            with open(os.path.join(m, 'HOW.TXT'), 'w') as f:
                f.write(self.a.upgrade_how + chr(10))
            for flag, on in (('X98TB.TXT', self.a.upgrade_tb), ('X98MARK.TXT', self.a.upgrade_mark)):
                if on:
                    with open(os.path.join(m, flag), 'w') as f:
                        f.write('x' + chr(10))
        elif tb:
            shutil.copy(os.path.join(GUEST, 'TLEG.CMD'), os.path.join(m, 'RLEG.CMD'))
            for flag, on in (('TBPKG.TXT', tb == 'pkg'), ('TB.TXT', tb == 'install'),
                             ('TBNET.TXT', bool(getattr(self.a, 'tbnet', False)))):
                if on:
                    with open(os.path.join(m, flag), 'w') as f:
                        f.write('x' + chr(10))
        elif getattr(self.a, 'installed_uninstall', False):
            shutil.copy(os.path.join(GUEST, 'ULEG.CMD'), os.path.join(m, 'RLEG.CMD'))
            shutil.copy(os.path.join(GUEST, 'UWATCH.CMD'), m)
        elif getattr(self.a, 'unattended', False):
            shutil.copy(os.path.join(GUEST, 'NLEG.CMD'), os.path.join(m, 'RLEG.CMD'))
            shutil.copy(os.path.join(GUEST, 'NWAIT.CMD'), m)
        else:
            shutil.copy(os.path.join(GUEST, 'XLEG.CMD'), os.path.join(m, 'RLEG.CMD'))
        if getattr(self.a, 'psw', None):
            with open(os.path.join(m, 'PSW.TXT'), 'w') as f:
                f.write(self.a.psw + '\n')
        shutil.copy(os.path.join(GUEST, 'OTHERHC.INF'), m)
        shutil.copy(os.path.join(self.a.bin, self.p['arch'], 'RDCUDEV.EXE'), os.path.join(m, 'RDCUDEV.EXE'))
        # RSETUP.CMD adds PKG\rdcutest.cer to the certificate stores on
        # Vista and later; a package without nt-x64 has none, and certutil
        # then reports the file missing.
        shutil.copytree(self.a.package, os.path.join(m, 'PKG'))
        if self.a.two_runs:
            with open(os.path.join(m, 'XHCI.TXT'), 'w') as f:
                f.write('x' + chr(10))
        if self.a.other:
            with open(os.path.join(m, 'OTHER.TXT'), 'w') as f:
                f.write('x' + chr(10))
        if self.a.short or self.a.two_xhci:
            with open(os.path.join(m, 'SHORT.TXT'), 'w') as f:
                f.write('x' + chr(10))
        if getattr(self.a, 'move', False):
            with open(os.path.join(m, 'MOVE.TXT'), 'w') as f:
                f.write('x' + chr(10))
        if self.a.two_xhci:
            with open(os.path.join(m, 'TWO.TXT'), 'w') as f:
                f.write('x' + chr(10))
        if self.a.take:
            with open(os.path.join(m, 'TAKE.TXT'), 'w') as f:
                f.write('x' + chr(10))
        if getattr(self.a, 'native_restore', False) or getattr(self.a, 'missing_restore_source', False):
            mode_flag = 'NATIVE.TXT' if getattr(self.a, 'native_restore', False) else 'MISSING.TXT'
            for flag in ('TAKE.TXT', mode_flag):
                with open(os.path.join(m, flag), 'w') as f:
                    f.write('x\n')
        if getattr(self.a, 'manual_rollback', False):
            with open(os.path.join(m, 'NATUI.TXT'), 'w') as f:
                f.write('x\n')
            shutil.copy(os.path.join(GUEST, 'DEVUI.PS1'), m)
        if self.a.mixed:
            with open(os.path.join(m, 'MIXED.TXT'), 'w') as f:
                f.write('x' + chr(10))
        if self.a.control:
            with open(os.path.join(m, 'CONTROL.TXT'), 'w') as f:
                f.write('x' + chr(10))
        rnd = random.Random()
        with open(os.path.join(m, 'RDATA', 'RAND.BIN'), 'wb') as f:
            f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
        src = os.path.join(self.dir, 'stick-src')
        os.makedirs(src)
        with open(os.path.join(src, 'TESTDATA.BIN'), 'wb') as f:
            f.write(bytes(rnd.getrandbits(8) for _ in range(1 << 20)))
        shutil.copy(os.path.join(src, 'TESTDATA.BIN'), os.path.join(m, 'RDATA'))
        self.medium = m
        if getattr(self.a, 'uas_copy', False):
            from install import uas_copy
            uas_copy.prepare(self, 'RDATA')
        self.stick = os.path.join(self.dir, 'stick.qcow2')
        q.make_fat_image(self.qimg, src, self.stick)
        self.pkg_hashes = {}
        for root, _, files in os.walk(os.path.join(m, 'PKG')):
            for f in files:
                p = os.path.join(root, f)
                self.pkg_hashes[os.path.relpath(p, m).replace(os.sep, '/')] = q.sha256_file(p)
        self.note('medium %s; stick %s' % (m, self.stick))

    def qemu_args(self, tag):
        a = list(self.p['hw'])
        a += ['-name', 'rdinst-' + (self.a.name or self.a.guest), '-nic', 'none',
              '-vga', 'none', '-device', '%s,id=rvga,addr=0x2' % self.p['vga'],
              '-display', 'none', '-vnc', '127.0.0.1:%d' % self.vnc,
              '-qmp', 'tcp:127.0.0.1:%d,server=on,wait=off' % self.qmp,
              '-monitor', 'none', '-parallel', 'none',
              '-serial', 'file:' + os.path.join(self.dir, 'serial-%s.log' % tag),
              '-chardev', 'file,id=dbg,path=' + os.path.join(self.dir, 'debugcon-%s.log' % tag),
              '-device', 'isa-debugcon,iobase=0xe9,chardev=dbg',
              '-action', 'reboot=shutdown',
              '-drive', 'if=none,id=hd0,format=qcow2,file=' + self.disk,
              '-drive', 'if=none,id=md0,format=raw,snapshot=on,file=fat:16:' + self.medium,
              '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0',
              '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1', '-boot', 'order=c']
        if getattr(self.a, 'psw', None):
            a += ['-device', 'ich9-usb-ehci1,id=ehci,addr=0x1d',
                  '-device', 'qemu-xhci,id=xh,p2=4,p3=2,addr=0xa,x-intel-psw=on,x-psw-ehci=ehci,'
                             'x-pci-vendor-id=0x8086,x-pci-device-id=0x1e31',
                  '-blockdev', 'node-name=rstk,driver=qcow2,file.driver=file,file.filename=' + self.stick,
                  '-device', 'usb-storage,id=pswstick,bus=ehci.0,port=1,drive=rstk,removable=on,serial=RDCUPSW001',
                  '-D', os.path.join(self.dir, 'psw-%s.log' % tag)]
            for event in PSW_TRACES:
                a += ['-trace', event]
        elif not (tag == 'setup' and self.a.bare_setup):
            a += ['-device', 'qemu-xhci,id=xh,p2=4,p3=2,addr=0xa']
            if self.a.two_xhci or self.a.mixed:
                a += ['-device', 'qemu-xhci,id=xh2,p2=4,p3=2,addr=0xb']
        if self.upgrade_devices(tag):
            # The upgrade: from the start after xHCI98's install the
            # keyboard and the stick are there from power-on, so that
            # stage 1 keeps them as devices beneath the controller and the
            # finishing program's check, which runs before the logon, finds
            # them again (design record 0056, section 2.5, Check).
            k, s = run_rdcu.DEVICES['kbd'], run_rdcu.DEVICES['stick']
            a += ['-device', 'usb-kbd,id=%s,bus=xh.0,port=%s,display=rvga' % (k['id'], k['port']),
                  '-blockdev', 'node-name=rstk,driver=qcow2,file.driver=file,file.filename=' + self.stick,
                  '-device', 'usb-storage,id=%s,bus=xh.0,port=%s,drive=rstk,removable=on,serial=RDCUSTICK001'
                  % (s['id'], s['port'])]
        if getattr(self.a, 'tb', None) or getattr(self.a, 'upgrade_mark', False):
            # Every start, the set-up start too, so that Windows has its
            # own driver on the bridge before the install (with
            # --upgrade-mark, the PCI device the mark is planted on).
            a += TB_BRIDGE
        return self.ehci_args(a)

    def upgrade_devices(self, tag):
        return (bool(getattr(self.a, 'upgrade', None)) and tag not in ('setup', '<tag>')
                and self.phase_seen(1))

    def start(self, tag):
        self.logon_sent = False
        self.first_post_install = (self.a.ehci_first_boot_only and
                                   'R NOTE ehci-install-started' in self.all_lines())
        p = super().start(tag)
        if self.upgrade_devices(tag):
            self.plugged = set(['kbd', 'stick'])
            self.note('boot %s: keyboard and stick plugged from power-on' % tag)
        return p

    def stop_after_boot(self):
        return self.first_post_install

    def first_boot_evidence(self, lines):
        install_exit = next((line.split()[-1] for line in lines
                             if line.startswith('R EXIT install ')), None)
        read = False
        if getattr(self, 'first_post_install', False):
            path = os.path.join(self.dir, 'serial-%s.log' % self.boots[-1])
            boot = q.serial_lines(path, 'R ')
            read = all(line in boot for line in (
                'R PHASE 2 ehci-devices', 'R NOTE ehci-first-boot', 'R EXIT ctrl-boot 0',
                'R LOG-BEGIN ctrl-boot', 'R LOG-END ctrl-boot'))
        return read, int(install_exit) if install_exit is not None else None

    def finish(self):
        logs = self.logs()
        d = os.path.join(self.dir, 'logs')
        os.makedirs(d, exist_ok=True)
        for k, v in logs.items():
            with open(os.path.join(d, k.replace('#', '_') + '.txt'), 'w', encoding='latin-1') as f:
                f.write(v)
        want = q.sha256_file(os.path.join(self.medium, 'RDATA', 'RAND.BIN'))
        back = {}
        for n in RANDS:
            try:
                b = q.fat_read_file(self.qimg, self.stick, n, self.dir)
            except Exception as e:
                b = None
                self.note('stick read-back of %s failed: %s' % (n, e))
            back[n] = None if b is None else hashlib.sha256(b).hexdigest()
        rec = {
            'guest': self.a.guest, 'name': self.a.name or self.a.guest, 'system': self.p['name'],
            'base': os.path.basename(self.a.base), 'qemu': q.qemu_version(self.qemu),
            'package_files': self.pkg_hashes, 'boots': self.boots, 'boot_to_poller_s': self.boot_times,
            'seconds': round(time.time() - self.t0), 'lines': self.all_lines(),
            'kbd_tokens': self.tokens, 'rand_sha256': want, 'stick_readback_sha256': back,
            'logs': sorted(logs), 'qemu_args': self.qemu_args('<tag>'),
            'snap_diff': run_rdcu.snap_diff(logs),
        }
        if getattr(self.a, 'uas_copy', False):
            from install import uas_copy
            rec['uas_copy'] = uas_copy.readback(self)
        if getattr(self.a, 'psw', None):
            model_routes = {}
            for tag in self.boots:
                path = os.path.join(self.dir, 'psw-%s.log' % tag)
                if os.path.isfile(path):
                    with open(path, encoding='ascii', errors='replace') as f:
                        model_routes[tag] = PSW_MUX.findall(f.read())
            driver_trace = logs.get('psw-driver', '')
            if self.psw_final_tag:
                path = os.path.join(self.dir, 'debugcon-%s.log' % self.psw_final_tag)
                if os.path.exists(path):
                    with open(path, encoding='ascii', errors='replace') as f:
                        driver_trace += '\n' + f.read()
            checks = psw_checks(self.a.psw, logs, rec['lines'], self.psw_snapshots,
                                driver_trace, back['RAND1.BIN'] == want, self.boots, model_routes)
            self.psw_pass = all(checks.values())
            rec.update(psw=self.a.psw, psw_checks=checks, psw_snapshots=self.psw_snapshots, psw_routes=model_routes,
                       psw_verdict='PASS' if self.psw_pass else 'FAIL')
            self.note('PSW verdict %s (failed checks: %s)' %
                      (rec['psw_verdict'], ', '.join(k for k, v in checks.items() if not v) or 'none'))
        if getattr(self.a, 'native_restore', False):
            checks = {}
            controller = upg_eval.binding_ctrl(logs.get('ctrl-native-before'))
            for phase, service in (('native-before', 'usbxhci'), ('take-boot', 'rdcuxhci'),
                                   ('take-afterrestart', 'usbxhci')):
                state = logs.get('ctrl-' + phase)
                checks[phase] = (len(controller) == 1 and
                                 upg_eval.binding_ctrl(state) == dict.fromkeys(controller, service) and
                                 upg_eval.started(state) is True)
            lines = self.all_lines()
            if getattr(self.a, 'manual_rollback', False):
                checks.update(manual_driver_checks(lines, logs))
            else:
                checks['install'] = any('R EXIT take %s' % code in lines for code in (0, 3))
                checks['restoration-record'] = 'restoration:' in logs.get('log-take', '').lower()
                checks['uninstall'] = any('R EXIT take-uninstall %s' % code in lines for code in (0, 3))
            checks['restored-stick'] = ('R CHECK restored-write PASS' in '\n'.join(lines) and
                                        'R CHECK restored-read PASS' in lines and back['RAND1.BIN'] == want)
            self.native_restore_pass = all(checks.values())
            rec['native_restore_checks'] = checks
            for name, passed in checks.items():
                self.note('native restoration %s: %s' % (name, 'PASS' if passed else 'FAIL'))
        if getattr(self.a, 'missing_restore_source', False):
            checks = missing_source_checks(logs, rec['lines'])
            self.missing_source_pass = all(checks.values())
            rec['missing_restore_source_checks'] = checks
            for name, passed in checks.items():
                self.note('missing source %s: %s' % (name, 'PASS' if passed else 'FAIL'))
        if getattr(self.a, 'upgrade', None):
            cs = upg_eval.checks(self.all_lines(), logs, self.a.upgrade_how, 'nt', self.a.upgrade_expect,
                                 dict((n, back[n] == want) for n in RANDS), self.a.upgrade_tb,
                                 self.a.upgrade_mark)
            v, bad = upg_eval.verdict(cs)
            rec.update({'upgrade_how': self.a.upgrade_how, 'upgrade_expect': self.a.upgrade_expect,
                        'upgrade_tb': self.a.upgrade_tb, 'upgrade_mark': self.a.upgrade_mark,
                        'x98_files': dict((os.path.relpath(os.path.join(r, f), self.a.upgrade).replace(os.sep, '/'),
                                           q.sha256_file(os.path.join(r, f)))
                                          for r, _, fs in os.walk(self.a.upgrade) for f in fs),
                        'upgrade_checks': cs, 'upgrade_verdict': v})
            self.upgrade_verdict = v
            for c in cs:
                self.note('upgrade check %-32s %s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[c[1]],
                                                         c[2]))
            self.note('upgrade verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))
        tb = getattr(self.a, 'tb', None)
        if tb:
            cs = tb_eval.checks(self.all_lines(), logs, tb, 'nt', bool(getattr(self.a, 'tbnet', False)))
            v, bad = tb_eval.verdict(cs)
            rec.update({'tb_mode': tb, 'tbnet': bool(getattr(self.a, 'tbnet', False)),
                        'tb_checks': cs, 'tb_verdict': v})
            self.tb_verdict = v
            for c in cs:
                self.note('tb check %-40s %s %s' % (c[0], {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[c[1]],
                                                     c[2]))
            self.note('tb verdict %s%s' % (v, (': ' + ', '.join(bad)) if bad else ''))
        if self.ehci_mode():
            if self.a.ehci_first_boot_only:
                self.ehci_first_boot_read, self.ehci_install_exit = self.first_boot_evidence(rec['lines'])
                rec.update(ehci_first_boot_only=True, ehci_first_boot_read=self.ehci_first_boot_read,
                           ehci_install_exit=self.ehci_install_exit)
                self.note('EHCI install exit: %s' % ('not seen' if self.ehci_install_exit is None
                                                      else self.ehci_install_exit))
            else:
                cs = ehcibox_eval.checks(self.all_lines(), logs, 'nt', self.a.ehci_refuse,
                                         self.a.ehci_alone, dict((n, back[n] == want) for n in RANDS))
                v, bad = ehcibox_eval.verdict(cs)
                rec.update(ehcibox_checks=cs, ehcibox_verdict=v,
                           storage_checks=ehcibox_eval.storage_checks(self.all_lines(),
                               dict((n, back[n] == want) for n in RANDS), 'nt'))
                self.ehcibox_verdict = v
                self.note('EHCI box verdict %s%s' % (v, ': ' + ', '.join(bad) if bad else ''))
        if self.xp_ehci():
            try:
                found = xp_boot_artifacts(self.qimg, self.a.seven_zip, self.disk, os.path.join(d, 'xp-boot'))
                rec['xp_boot_artifacts'] = found
                self.note('XP boot artifacts under logs/xp-boot: %s' % (', '.join(found) or 'none'))
            except (OSError, RuntimeError) as e:
                self.xp_collection_error = rec['xp_boot_artifact_error'] = str(e)
                self.note('XP boot artifact collection failed (host tool or file error): %s' % e)
        with open(os.path.join(self.dir, 'result.json'), 'w') as f:
            json.dump(rec, f, indent=1)
        self.note('record written: %s' % os.path.join(self.dir, 'result.json'))


def missing_source_checks(logs, lines):
    original = upg_eval.binding_ctrl(logs.get('ctrl-other'))
    boot = logs.get('ctrl-take-boot')
    final = logs.get('ctrl-take-afterrestart', '')
    output = ' '.join(logs.get('out-take-uninstall', '').lower().split())
    source = next((m.group(1) for line in lines
                   if (m := re.fullmatch(r'R NOTE removed restore source (oem[0-9]+[.]inf)',
                                         line, re.I))), None)
    ids = [name.casefold() for name in original]
    kept = []
    if len(ids) == 1 and source:
        value = re.compile(r'^\s*' + re.escape(ids[0]) + r'\s+REG_SZ\s+(\S+)\s*$',
                           re.I | re.M)
        for phase in ('take-boot', 'take-uninstalled', 'take-afterrestart'):
            match = value.search(logs.get('rec-' + phase, ''))
            kept.append(match.group(1).lower() if match else '')
    valid_record = (len(kept) == 3 and kept[0] == kept[1] == kept[2] and
                    kept[0].split(';')[1:3] == ['rdtother', source.lower()])
    devices = re.findall(r'^device (\S+)\s*$', final, re.M | re.I)
    service = list(upg_eval.binding_ctrl(final).values())
    started = upg_eval.started(final)
    final_state = ([name.casefold() for name in devices] == ids and len(ids) == 1 and
                   ((service == ['usbxhci'] and started is True) or
                    (service in ([], ['usbxhci'], ['rdcuxhci']) and started is False)))
    return {
        'alternate-binding': list(original.values()) == ['rdtother'],
        'rdc-before-uninstall': bool(original) and
            upg_eval.binding_ctrl(boot) == dict.fromkeys(original, 'rdcuxhci') and
            upg_eval.started(boot) is True,
        'missing-source-diagnosed': bool(source and
            ('no driver of %s matches it' % source.lower()) in output),
        'resulting-state-reported': 'setup keeps its record' in output and
            any(msg in output for msg in ('has no driver', 'not rdtother as before', 'does not work')),
        'restoration-record-kept': valid_record,
        'final-binding': final_state,
    }


def manual_driver_checks(lines, logs):
    """Use the linked class key and the visible wizard's own evidence."""
    def inf_path(phase):
        text = logs.get('ctrl-' + phase, '')
        values = re.findall(r'^\s*InfPath\s*=\s*"([^"]+)"', text, re.I | re.M)
        return values[0].lower() if len(values) == 1 else ''

    source = inf_path('native-before')
    updated = inf_path('take-boot')
    restored = inf_path('take-afterrestart')
    have_disk = logs.get('manual-install', '')
    rollback = logs.get('manual-rollback', '')
    return {
        'have-disk': ('R EXIT manual-install 0' in lines and 'UI invoke Have Disk' in have_disk and
                      'UI completed Windows has successfully updated your drivers' in have_disk),
        'roll-back-driver': ('R EXIT manual-rollback 0' in lines and 'UI invoke Roll Back Driver' in rollback and
                             'UI completed Roll Back Driver confirmation' in rollback),
        'active-infs': (source == 'usbxhci.inf' and bool(re.fullmatch(r'oem[0-9]+\.inf', updated)) and
                        restored == source),
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--guest', required=True, choices=sorted(run_rdcu.PROFILES))
    ap.add_argument('--base', required=True, help='the installed system image, only read')
    ap.add_argument('--package', required=True, help="make_pkg.py's folder")
    ap.add_argument('--bin', required=True, help='x86\\ and amd64\\ RDCUDEV.EXE')
    ap.add_argument('--work', required=True, help='the working folder; <work>/<name> must not exist')
    ap.add_argument('--name')
    ap.add_argument('--qemu', default=shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64')
    ap.add_argument('--port', type=int, required=True, help='QMP port (VNC on the next one)')
    ap.add_argument('--elevate', choices=['start-alt-c', 'start-alt-y', 'winx', 'runas', 'vbs', 'runbox'])
    ap.add_argument('--bare-setup', action='store_true', help='no USB controller at the set-up start')
    ap.add_argument('--two-runs', action='store_true', help='the install run without and then with /xhci')
    ap.add_argument('--uas-copy', action='store_true', help='install-gate SuperSpeed copy after cold boot')
    ap.add_argument('--short', action='store_true', help='the install and the uninstall alone, each with its start')
    ap.add_argument('--move', action='store_true',
                    help="with --short: after the install, the class drivers' CLASS folder moved, updated and as a junction")
    ap.add_argument('--two-xhci', action='store_true',
                    help='a second qemu-xhci at 00:0b.0, left with no driver before the install (implies --short)')
    ap.add_argument('--other', action='store_true', help='the bound-and-not-working and disabled states, /list alone')
    ap.add_argument('--take', action='store_true', help="the takeover's give-back (record 0002, section 8.10)")
    ap.add_argument('--native-restore', action='store_true',
                    help="take over Windows' USBXHCI with /xhci, then uninstall and check give-back")
    ap.add_argument('--missing-restore-source', action='store_true',
                    help='remove the previous stand-in OEM package before uninstall on Windows 10 x86')
    ap.add_argument('--manual-rollback', action='store_true',
                    help='use Device Manager Have Disk and Roll Back Driver on the Windows 10 x64 base')
    ap.add_argument('--signing-ignore', action='store_true',
                    help='the driver signing policy set to Ignore in the set-up boot (Windows 2000: no signature prompts)')
    ap.add_argument('--control', action='store_true',
                    help='nothing installed: three starts and the System log (with --two-xhci, the machine of that reading)')
    ap.add_argument('--mixed', action='store_true',
                    help="two qemu-xhci, this project's driver on one and Windows' own on the other: the box's default")
    ap.add_argument('--installed-uninstall', action='store_true',
                    help='the install, then the uninstall run from the installed copy (guest/ULEG.CMD)')
    ap.add_argument('--unattended', action='store_true',
                    help="the window's unattended install, the run's guard, the script installer (guest/NLEG.CMD)")
    ap.add_argument('--tb', choices=['pkg', 'install'],
                    help='the Thunderbolt and USB4 parts (guest/TLEG.CMD): the package check, or the install, '
                         'update and uninstall with /thunderbolt; judged by tb_eval.py')
    ap.add_argument('--tbnet', action='store_true',
                    help='with --tb install: /tbnet added, and /list /thunderbolt without and with it first')
    ap.add_argument('--upgrade', metavar='X98DIR',
                    help="the upgrade from xHCI98: its release folder, INSTALL.BAT at its top (guest/UPLEG.CMD)")
    ap.add_argument('--upgrade-how', default='switch', choices=['switch', 'noswitch', 'ref'],
                    help='with --upgrade: the script installer with /upgrade, without it, or the reference')
    ap.add_argument('--upgrade-expect', default='1132', choices=['1131', '1132'],
                    help='with --upgrade: the build judged, task 11.31 alone or with task 11.32')
    ap.add_argument('--upgrade-tb', action='store_true',
                    help="with --upgrade: xHCI98 installed with its Thunderbolt part (INSTALL.BAT /thunderbolt), "
                         "the package one of make_pkg.py --cm; judged also by record 0056, section 8")
    ap.add_argument('--upgrade-mark', action='store_true',
                    help='with --upgrade-tb: a pci-bridge at 00:09.0, and before the upgrade a mark naming xhcicm '
                         'planted on it and on a critical device entry beside another name')
    em = ap.add_mutually_exclusive_group()
    em.add_argument('--ehci-box', action='store_true', help='EHCI install, devices and uninstall')
    em.add_argument('--ehci-refuse', action='store_true', help='EHCI refusal on a base with an EHCI stack')
    ap.add_argument('--starts', type=int, default=16, help='acting EHCI set-up start budget (1 to 26)')
    ap.add_argument('--ehci-alone', action='store_true', help='usb-ehci without companions')
    ap.add_argument('--ehci-first-boot-only', action='store_true',
                    help='XP RTM diagnosis: stop after the first start following /ehci /yes')
    ap.add_argument('--seven-zip', metavar='PATH', help='7-Zip executable for offline XP RTM artifact collection')
    ap.add_argument('--psw', nargs='?', const='fresh', choices=('fresh', 'update'),
                    help='XP Intel port switch, fresh install or update over a machine-wide zero')
    a = ap.parse_args()
    if a.psw and (a.guest != 'xp' or any((
            a.bare_setup, a.two_runs, a.short, a.move, a.two_xhci, a.other, a.take,
            a.native_restore, a.manual_rollback, a.missing_restore_source, a.control,
            a.mixed, a.installed_uninstall, a.unattended, a.tb, a.tbnet, a.upgrade,
            a.upgrade_tb, a.upgrade_mark, a.ehci_box, a.ehci_refuse))):
        ap.error('--psw is a standalone --guest xp reading')
    if a.manual_rollback:
        if a.native_restore or a.guest != '1064pc':
            ap.error('--manual-rollback is a separate reading on --guest 1064pc')
        a.native_restore = True
    run_ehci.start_names('setup', a.starts)
    if a.ehci_first_boot_only and not (a.ehci_box and a.guest == 'xp'):
        ap.error('--ehci-first-boot-only needs --guest xp --ehci-box')
    if a.ehci_box and a.guest == 'xp':
        a.seven_zip = (shutil.which(a.seven_zip) if a.seven_zip else
                       shutil.which('7z') or shutil.which('7zz') or
                       shutil.which(os.path.join(os.environ.get('ProgramFiles', ''), '7-Zip', '7z.exe')))
        if not a.seven_zip:
            ap.error('XP RTM EHCI needs 7-Zip on PATH or --seven-zip PATH')
    if a.ehci_alone and not (a.ehci_box or a.ehci_refuse):
        ap.error('--ehci-alone needs --ehci-box or --ehci-refuse')
    if a.ehci_box or a.ehci_refuse:
        if a.guest not in ('2000', 'xp'):
            ap.error('the EHCI reading takes 32-bit 2000 or XP')
        if any((a.two_runs, a.short, a.two_xhci, a.other, a.take, a.mixed, a.control,
                a.installed_uninstall, a.unattended, a.upgrade, a.tb, a.move, a.tbnet)):
            ap.error('the EHCI reading is a reading of its own')
    if a.upgrade_mark:
        a.upgrade_tb = True
    if a.upgrade_tb and not a.upgrade:
        ap.error('--upgrade-tb and --upgrade-mark go with --upgrade')
    if a.upgrade_tb and not os.path.exists(os.path.join(a.package, 'nt-x86', 'cm', 'rdcucm.inf')) \
            and not os.path.exists(os.path.join(a.package, 'nt-x64', 'cm', 'rdcucm.inf')):
        # Without the connection manager the package replaces none of
        # xHCI98's Thunderbolt part, and the upgrade stops, exit 5 (Q1296).
        ap.error('--upgrade-tb needs a package with the connection manager (make_pkg.py --cm)')
    if a.upgrade and not os.path.exists(os.path.join(a.upgrade, 'INSTALL.BAT')):
        raise SystemExit('no INSTALL.BAT in ' + a.upgrade)
    if a.upgrade and a.guest == '2000':
        # guest/UPLEG.CMD reads the registry and the services with reg.exe
        # and sc.exe, which 2000 does not have.
        raise SystemExit('--upgrade reads XP and later; 2000 has no reg.exe or sc.exe')
    if a.tbnet and a.tb != 'install':
        ap.error('--tbnet goes with --tb install')
    if a.tb and (a.two_runs or a.short or a.two_xhci or a.other or a.take or a.mixed or a.control or
                 a.installed_uninstall or a.unattended or a.upgrade):
        ap.error('--tb is a reading of its own')
    if a.native_restore and (a.guest not in ('8', '81', '8164', '8164pc', '864', '10', '1064', '10pc', '1064pc') or
                             any((a.two_runs, a.short, a.move, a.two_xhci, a.other, a.take, a.mixed,
                                  a.control, a.installed_uninstall, a.unattended, a.tb, a.upgrade, a.ehci_box, a.ehci_refuse))):
        ap.error('--native-restore is a standalone Windows 8 or later reading')
    if a.missing_restore_source and (a.guest != '10pc' or
            any((a.native_restore, a.two_runs, a.short, a.move, a.two_xhci, a.other,
                 a.take, a.mixed, a.control, a.installed_uninstall, a.unattended,
                 a.tb, a.upgrade, a.ehci_box, a.ehci_refuse))):
        ap.error('--missing-restore-source is a standalone Windows 10 x86 reading')
    r = Install(a)
    r.prepare()
    ok = False
    try:
        r.setup_boot()
        ok = r.leg()
    except Exception as e:
        r.note('stopped: %s' % e)
    finally:
        r.finish()
    r.note('reading %s' % ('ended (END seen)' if ok else 'did not reach its end'))
    if a.ehci_first_boot_only:
        r.note('XP first post-install controller snapshot: %s' %
               ('read' if r.ehci_first_boot_read else 'not read'))
    if not ok:
        return 1
    if a.ehci_first_boot_only and r.ehci_install_exit not in (None, 0, 3):
        return 2
    if getattr(r, 'xp_collection_error', None):
        return 4
    if a.ehci_first_boot_only and not r.ehci_first_boot_read:
        return 2
    if a.native_restore and not r.native_restore_pass:
        return 2
    if a.missing_restore_source and not r.missing_source_pass:
        return 2
    # The upgrade or the Thunderbolt reading: ended, and a check failed or
    # was not read: 2.
    if a.psw and not r.psw_pass:
        return 2
    if getattr(r, 'ehcibox_verdict', 'PASS') != 'PASS':
        return 2
    if getattr(r, 'upgrade_verdict', 'PASS') != 'PASS' or getattr(r, 'tb_verdict', 'PASS') != 'PASS':
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
