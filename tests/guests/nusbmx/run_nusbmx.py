"""Task 11.27: one Windows 98 SE overlay per matrix leg."""
import argparse
import hashlib
import inspect
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'matrix'))
import run_matrix
import nusbmx_eval as ev

screens = run_matrix.run_e0.screens
q = run_matrix.q
CAPTURE_MODELS = {'uas-fallback': 'usb-uas-storejet', 'composite-storage': 'usb-storage-kbd'}
CAPTURE_DECODER = HERE.parent / 'w2k-stick' / 'run_stick.py'
QEMU_XHCI = 'qemu-xhci,id=xh,p2=4,p3=0'
SS_XHCI = 'qemu-xhci,id=xh,p2=4,p3=4'
TREE = r'%XC%:\PKG\TOOLS\RDCUTREE\RDCUTR32.EXE'
TREE_PATH = 'tools/rdcutree/RDCUTR32.EXE'
EJECT_MODE = 'nusbmx-tree-eject-serial'
KEY_MODE = 'nusbmx-key-ready'
READY_MODE = 'nusbmx-storage-ready'
COMPOSITE_DISPLAY = 'e0vga'
COMPOSITE_BUILD = 'usb-storage-kbd from design record 0098 (build: tests/qemu/README.md)'
POLLER_TITLE_REGION = (1, 13, 3, 53)
POLLER_TITLE = '376ff2c7f84d22f0603331320992a267b599159aaf8f97e6405758c153296a48'

# Text in the Windows 98 SE opening, search choice, and search options
# pages, measured relative to the title bar by the rig98 screen detector.
HID_WIZARD_MARKS = {
    'intro': ((55, 80, 155, 330),
              '4faebebbcfbe49a345a575c75ed96bd02fc884be33702975e3cc170b9f42639e'),
    'choice': ((28, 44, 148, 325),
               '594b0cfe75a37d9aeeb2a03678a6d0419713305f1aa07178de83f6ac07de52e5'),
    'options': ((28, 69, 148, 424),
                'e986149831184382477288b76cc16be4a3f77fd61f892c60df20285c95eb7591'),
}
HID_SEARCH_PREVIOUS = {'choice': ('intro', 'choice'), 'options': ('choice', 'options')}
HID_CD_BOX = 114
HID_LOCATION_BOX = 179
HID_BOX_SIZE = 9
HID_KEY_ATTEMPTS = 2


def hid_wizard_page(screen, title):
    plan = screens.rig98_plan
    if title is None or screens.dialog98(screen, recognize_restart=True,
                                        recognize_insert_disk=True) != 'wizard':
        return None
    y, left, right = title
    left = left if left > 2 else right - 434
    if left < 0 or right - left < 424 or y + HID_LOCATION_BOX + HID_BOX_SIZE > screen.h:
        return None
    first = plan.first_page('98se', screen.px, title)
    if first == 'companion':
        return None
    marks = ('intro',) if first == 'other' else ('choice', 'options')
    for page in marks:
        region, digest = HID_WIZARD_MARKS[page]
        if plan.region_hash(screen.px, y, left, region) == digest:
            return page
    return None


def wizard_box_checked(screen, title, top):
    y, left, right = title
    left = left if left > 2 else right - 434
    # The checkmark is black within the white interior. Exclude the border
    # and the focus rectangle around the label.
    return any(screen.px(left + x, y + top + dy) == (0, 0, 0)
               for dy in range(HID_BOX_SIZE) for x in range(151, 151 + HID_BOX_SIZE))


HASHES = {'nusb33e.exe': 'f1f30a800cf6013eb6f18db775d88e777ddc3924622e6560edd2dcd7b53698d3',
          'nusb36e.exe': '42b13ce440cc6528600a7b085226050d855c50199ecde6cbd6f31cbf83a69621'}


def write(path, text):
    Path(path).write_bytes(text.replace('\r\n', '\n').replace('\n', '\r\n').encode('ascii'))


def leg_text(a):
    """Generate the existing poller's E0LEG.BAT, with explicit helper paths."""
    w, s = a.windows, a.scratch
    c_filter = a.leg == 'c-filter'
    plug = 'echo E0 WANT plug stick>COM1'
    # Wait for first PnP setup to finish before writing its Enum value.
    plant = ['call %XC%:\\NXPLANT.BAT %XC%:'] if c_filter else []
    pre = ['ver >NUL']
    if a.leg in ('s-left', 's-nusb36') and not a.base_nusb36:
        pre += [a.nusb_uninstall]
    if a.leg == 'p-file':
        cached = w + r'\OPTIONS\CABS\USBSTOR.SYS'
        pre += ['del %s\\SYSTEM32\\DRIVERS\\USBSTOR.SYS' % w,
                'if exist %s del %s' % (cached, cached)]
    if a.leg == 'p-inf':
        pre += ['del %s\\INF\\USBNTMAP.INF' % w]
    if a.leg == 'p-rename':
        pre += ['copy %s\\INF\\USBSTOR.INF %s\\INF\\OEMNUSB.INF' % (w, w)]
    if a.leg == 'c-mix':
        # Deliberately foreign bytes, never a modified third-party binary.
        pre += ['echo foreign>%s\\SYSTEM32\\DRIVERS\\USBSTOR.SYS' % w]
    if a.leg == 's-usb20u':
        pre += [r'start /w regedit.exe /s %XC%:\PLANT.REG']
    phases = [pre + ['call %XC%:\\E0EXIT.BAT prepare']]
    if a.leg == 's-nusb36' and not a.base_nusb36:
        phases += [['echo E0 NUSB SETUP 3.6>COM1', 'start /w %XC%:\\nusb36e.exe',
                    'call %XC%:\\E0EXIT.BAT nusb-setup']]
    def run(name, switches):
        return 'call %XC%:\\NXRUN.BAT %XP% %NS% %XC%: ' + name + ' ' + switches
    def snap(name):
        return 'call %XC%:\\NXSTATE.BAT %NW% %NS% %XC%: ' + name
    if c_filter:
        # The base has no xHCI driver, so it cannot enumerate the stick yet.
        phases += [[run('filter-host', '/yes /notray /nostorage')]]
    install = ([plug] + plant if c_filter else []) + [run('list', '/list'), run('install', '/yes /notray')]
    phases += [install]
    def io(tag, name):
        return ['call %%XC%%:\\E0STICK.BAT %s xxxxxxxxxxxx %s' % (tag, name), snap(tag)]
    def gated_io(tag):
        return [
            r'if exist %NS%\NXVOL.BAT del %NS%\NXVOL.BAT',
            r'%XC%:\E0CM.EXE ' + READY_MODE + ' ' + tag + r' %NS%\NXVOL.BAT >%NS%\NXLIVE.TXT',
            r'call %XC%:\E0EXIT.BAT ' + tag + '-ready save',
            r'call %XC%:\E0SEND.BAT live-' + tag + r' %NS%\NXLIVE.TXT',
            'if not "%XRC%"=="0" goto incomplete',
            r'if not exist %NS%\NXVOL.BAT goto incomplete',
            r'call %NS%\NXVOL.BAT',
            'echo E0 READY %s volume %%XS%%:>COM1' % tag,
            'call %%XC%%:\\E0STICK.BAT %s x RAND1.BIN %%XS%%' % tag,
        ]
    if a.leg == 'nusb-after':
        profile = '3.6' if a.nusb36 else '3.3'
        setup = ['echo E0 NUSB SETUP %s>COM1' % profile]
        if a.nusb36:
            setup += ['start /w %XC%:\\nusb36e.exe', 'call %XC%:\\E0EXIT.BAT nusb-setup']
        else:
            setup += ['start %XC%:\\nusb33e.exe', 'goto done']
        phases += [[plug] + io('before', 'RAND1.BIN') + setup,
                   [plug] + io('after', 'RAND2.BIN') + [run('after', '/list'), 'echo E0 END>COM1']]
    elif a.leg == 'uas-fallback':
        force = [r'start /w regedit.exe /s %XC%:\FORCEBOT.REG', r'call %XC%:\E0EXIT.BAT force-bot']
        report = [r'if exist %NS%\XPORT.TXT del %NS%\XPORT.TXT',
                  'start /w ' + TREE + r' /report %NS%\XPORT.TXT',
                  r'call %XC%:\E0EXIT.BAT transport',
                  r'call %XC%:\E0SEND.BAT transport %NS%\XPORT.TXT']
        phases += [force + [plug] + gated_io('fallback') + report
                   + [run('fallback', '/list'), 'echo E0 END>COM1']]
    elif a.leg == 'composite-storage':
        phases += [[plug] + gated_io('composite') +
                   [r'if exist %NS%\NXKEY.TXT del %NS%\NXKEY.TXT',
                    'echo E0 WANT composite key>COM1',
                    r'%XC%:\E0CM.EXE ' + KEY_MODE + r' %XC%:\NXKEY.VBS %NS%\NXKEY.TXT >COM1',
                    r'call %XC%:\E0EXIT.BAT composite-key',
                    r'if exist %NS%\NXKEY.TXT type %NS%\NXKEY.TXT>COM1',
                    'echo E0 END>COM1']]
    elif a.leg == 'safe-eject':
        serial = run_matrix.dev_args('stick', 'e0stk')['serial']
        phases += [[plug] + io('before', 'RAND1.BIN') +
                   [r'call %XC%:\NXEJECT.BAT %XC%: %NS% ' + serial,
                    'if not "%NXEJ%"=="ok" goto ejectend',
                    snap('stopped'),
                    'echo E0 WANT unplug stick>COM1',
                    'call %XC%:\\E0NAP.BAT xxx', plug] + io('replug', 'RAND2.BIN') +
                   [':ejectend', 'echo E0 END>COM1']]
    elif a.order == 'after':
        # The setup restarts Windows. Release the poller's DOS console and
        # let the restart advance the persisted phase marker.
        phases += [['echo E0 NUSB SETUP 3.3>COM1', 'start %XC%:\\nusb33e.exe', 'goto done'],
                   [run('after', '/list'), 'echo E0 END>COM1']]
    else:
        boot = [plug] + plant + [run('boot', '/list')] if c_filter else [run('boot', '/list'), plug]
        root = boot + [
                'call %XC%:\\E0STICK.BAT new xxxxxxxxxxxx RAND1.BIN', snap('new'),
                'echo E0 WANT unplug stick>COM1', 'call %XC%:\\E0NAP.BAT xxx',
                'echo E0 WANT plug stick>COM1',
                'call %XC%:\\E0STICK.BAT known xxxxxxxxxxxx RAND2.BIN', snap('known'),
                'set XS=',
                'for %%d in (D E F G H I J K L M N) do if exist %%d:\\TESTDATA.BIN set XS=%%d',
                'if "%XS%"=="" goto nocopy',
                'if exist %NS%\\BIG.ON del %NS%\\BIG.ON',
                'start /m %XC%:\\NXCOPY.BAT %XC%:\\E0DATA\\BIG.BIN %XS%: %NS%',
                'choice /c:x /t:x,2 /n >NUL',
                'if exist %NS%\\BIG.ON echo E0 NOTE big-copy at the unplug: ended>COM1',
                'if not exist %NS%\\BIG.ON echo E0 NOTE big-copy at the unplug: running>COM1',
                ':nocopy', 'echo E0 WANT unplug stick>COM1']
        phases += [root,
                   ['echo E0 WANT unplug stick>COM1', 'call %XC%:\\E0NAP.BAT xxx',
                    'echo E0 WANT plug hub>COM1', 'call %XC%:\\E0NAP.BAT xxx',
                    'echo E0 WANT plug hstick>COM1',
                    'call %XC%:\\E0STICK.BAT hub xxxxxxxxxxxx RAND3.BIN', snap('hub')],
                   [plug, 'call %XC%:\\E0STICK.BAT restart xxxxxxxxxxxx RAND4.BIN', snap('restart')]
                   + plant + [run('update', '/yes /notray'), run('updated', '/list'), snap('updated')],
                   [run('uninstall', '/uninstall /yes')],
                   ['echo E0 WANT plug stick>COM1', 'call %XC%:\\E0NAP.BAT xxxxxx',
                    run('final', '/list'), snap('removed'), 'echo E0 END>COM1']]
    out = ['@echo off', 'set XC=%1', 'set NW=' + w, 'set NS=' + s,
           'set XP=%XC%:\\PKG\\TOOLS\\RDCUINST\\RDCUINST.EXE',
           'if not exist %NS%\\NUL md %NS%']
    for i in reversed(range(len(phases) + 1)):
        out += ['if exist %%NS%%\\N%d.ON goto p%d' % (i, i)]
    out += ['goto p0']
    for i, phase in enumerate(phases):
        out += [':p%d' % i, 'echo x>%%NS%%\\N%d.ON' % (i + 1),
                'echo E0 PHASE %d nusbmx>COM1' % (i + 1)] + phase + ['goto off']
    if a.leg in CAPTURE_MODELS:
        out += [':incomplete', 'echo E0 NOTE storage readiness incomplete>COM1']
    out += [':p%d' % len(phases), 'echo E0 END>COM1', ':off',
            'echo E0 POWEROFF>COM1', 'rundll32.exe shell32.dll,SHExitWindowsEx 5', ':done']
    return '\n'.join(out) + '\n'


class NusbWatch(run_matrix.Watch):
    setup = None
    ejecting = False
    waiting_for_key = False
    composite_setup = False
    composite_ready = False
    wizard_page = None
    hid_page = None
    hid_title = None
    hid_attempts = None

    def clear_hid_wizard(self):
        self.wizard_page = self.hid_page = self.hid_title = self.hid_attempts = None

    def composite_wizard(self, screen, title):
        page = hid_wizard_page(screen, title)
        active = page == 'intro' or (title == self.hid_title and
                                    self.hid_page in HID_SEARCH_PREVIOUS.get(page, ()))
        if not active:
            self.clear_hid_wizard()
            return False
        digest = screen.digest()
        if self.wizard_page != digest:
            self.wizard_page = digest
            self.last = None
            return True
        if page == 'options':
            if not wizard_box_checked(screen, title, HID_CD_BOX):
                key = 'alt-c'
            elif wizard_box_checked(screen, title, HID_LOCATION_BOX):
                key = 'alt-l'
            else:
                self.clear_hid_wizard()
                return False     # The ordinary watcher handles Next and Finish.
        else:
            key = 'ret'
        if (page, title) != (self.hid_page, self.hid_title):
            self.hid_page, self.hid_title = page, title
            self.hid_attempts = {}
        # Give each key another chance after two fresh looks at the page.
        # A checkbox that already reflects the key needs no resend.
        attempts = self.hid_attempts.get(key, 0)
        if attempts >= HID_KEY_ATTEMPTS:
            return True
        self.hid_attempts[key] = attempts + 1
        self.last = self.wizard_page = None
        self.same = self.copy_typed = 0
        self.log('9x HID wizard %s: %s via PS/2 (%s)' %
                 (page, key, self.keep(screen, 'wizard-hid-' + page)))
        q.send_chord(self.port, key, self.layout)
        return True

    def look9x(self, screen):
        # The E0POLL illegal-operation box can look like Copy Files when
        # the search for a white source field reaches the taskbar.
        title = screens.titlebar(screen) if screen is not None else None
        if title is not None:
            y, left, right = title
            if (right - left >= POLLER_TITLE_REGION[3]
                    and screens.rig98_plan.region_hash(screen.px, y, left, POLLER_TITLE_REGION) == POLLER_TITLE
                    and screens.face_share(screen, y, left, right) >= screens.FACE_SHARE_MIN):
                name = self.keep(screen, 'poller-crash')
                raise RuntimeError('E0POLL illegal-operation dialog (%s)' % name)
        if self.waiting_for_key:
            self.check_fatal_exception(screen)
            return
        if self.composite_setup and screen is not None and self.composite_wizard(screen, title):
            return
        return super().look9x(screen)

    @run_matrix.Watch.question_key.getter
    def question_key(self):
        if self.ejecting:
            return 'ret'
        return 'alt-y' if self.setup else super().question_key

    @run_matrix.Watch.restart_key.getter
    def restart_key(self):
        return 'alt-y' if self.setup == '3.3' else super().restart_key


class NusbMatrix(run_matrix.Matrix):
    def watch_class(self, *args):
        watcher = NusbWatch(*args)
        if self.a.cdrom:
            # The single-partition 98 SE base takes C:, the package disk
            # takes D:, and the CD follows it at E:.
            watcher.setup_media_dir = r'E:\WIN98'
        return watcher

    def prepare(self):
        super().prepare()
        for path in (HERE / 'guest').iterdir():
            if path.suffix.upper() not in ('.BAT', '.VBS'):
                continue
            shutil.copy(path, self.medium)
        write(Path(self.medium) / 'E0LEG.BAT', leg_text(self.a))
        for attr, name in (('nusb33', 'nusb33e.exe'), ('nusb36', 'nusb36e.exe')):
            path = getattr(self.a, attr)
            if path:
                shutil.copy(path, Path(self.medium) / name)
        if self.a.leg == 's-usb20u':
            text = 'REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\USB20U]\n'
            write(Path(self.medium) / 'PLANT.REG', text)
        if self.a.leg == 'uas-fallback':
            write(Path(self.medium) / 'FORCEBOT.REG',
                  'REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\RdcUsb]\n'
                  '"RdcUsbForceBulkOnly"=dword:00000001\n')
        if self.a.leg == 'c-filter':
            text = ('REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\Enum\\%s]\n"UpperFilters"="USBNTMAP.SYS,USBCCGP.SYS"\n'
                    % self.a.filter_key)
            write(Path(self.medium) / 'PLANT.REG', text)

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        if self.a.leg == 'uas-fallback':
            args[args.index(QEMU_XHCI)] = SS_XHCI
        if self.a.leg in CAPTURE_MODELS:
            args += ['-L', self.a.qemu_bios]
        return args

    def start(self, tag):
        # Matrix's fixed phase-3 cold hub belongs to its own four phases.
        # This leg plugs only the devices its COM1 requests name.
        self.cold_hub = False
        run_matrix.Watch.installed = self.install_seen()
        proc = run_matrix.run_e0.Reading.start(self, tag)
        with open(os.path.join(self.dir, 'pids.txt'), 'a') as f:
            f.write('%d\n' % proc.pid)
        return proc

    def install_seen(self):
        return any(l.startswith('E0 PHASE') for l in self.all_lines()) or super().install_seen()

    def on_line(self, line, watcher):
        if line.startswith('E0 PHASE'):
            run_matrix.Watch.installed = True
        if line in ('E0 NUSB SETUP 3.3', 'E0 NUSB SETUP 3.6'):
            watcher.setup = line.split()[-1]
            watcher.box_turn = 0
        elif line.startswith('E0 EXIT nusb-setup '):
            watcher.setup = None
        if self.a.leg == 'safe-eject':
            if line == 'E0 WANT tree eject box':
                watcher.ejecting = True
                watcher.box_turn = 0
            elif line.startswith('E0 EXIT eject '):
                watcher.ejecting = False
        if self.a.leg == 'composite-storage':
            if line == 'E0 WANT plug stick':
                watcher.composite_setup = True
            elif line.startswith('E0 EXIT composite-ready '):
                watcher.composite_setup = False
                watcher.clear_hid_wizard()
            elif re.fullmatch(r'E0 READY composite volume [D-N]:', line):
                watcher.composite_ready = True
            elif line == 'E0 WANT composite key':
                watcher.waiting_for_key = watcher.composite_ready
            elif line.startswith('E0 EXIT composite-key '):
                watcher.waiting_for_key = False
        if (self.a.leg == 'composite-storage' and line == 'E0 READY composite key'
                and watcher.waiting_for_key and 'key-sent-at' not in self.case_evidence):
            self.shot('composite-key')
            self.case_evidence['key-sent-at'] = time.time()
            q.console_keys(self.qmp, COMPOSITE_DISPLAY, ['a'])
            q.send_chord(self.qmp, 'ret', self.layout)
            return
        super().on_line(line, watcher)

    def stick_model(self):
        children = q.qmp(self.qmp, 'qom-list', {'path': '/machine/peripheral'})
        return next((entry['type'] for entry in children if entry['name'] == 'e0stick'), None)

    def capture_path(self):
        return Path(self.dir) / (self.a.leg + '.pcap')

    def plug(self, what):
        model = CAPTURE_MODELS.get(self.a.leg)
        if model is None or what != 'stick':
            return super().plug(what)
        if what in self.plugged:
            return
        q.qmp(self.qmp, 'blockdev-add', {'node-name': 'e0stk', 'driver': 'qcow2',
                                        'file': {'driver': 'file', 'filename': self.stick}},
              allow_error=True)
        args = run_matrix.dev_args('stick', 'e0stk')
        if self.a.leg == 'uas-fallback':
            del args['removable']
        else:
            args['display'] = COMPOSITE_DISPLAY
        args.update(driver=model, pcap=str(self.capture_path()))
        q.qmp(self.qmp, 'device_add', args)
        if self.a.leg == 'uas-fallback':
            # StoreJet creates hotplugged instances with auto_attach off.
            q.qmp(self.qmp, 'qom-set', {'path': '/machine/peripheral/e0stick',
                                      'property': 'attached', 'value': True})
        self.plugged.add(what)
        self.case_evidence['model'] = self.stick_model()
        info = q.hmp(self.qmp, 'info usb')
        self.case_evidence['info-usb'] = info
        self.case_evidence['speed-mbps'] = stick_speed(info)
        self.note('captured device: %s' % self.case_evidence['model'])

    def unplug(self, what):
        if self.a.leg != 'safe-eject' or what != 'stick':
            return super().unplug(what)
        self.case_evidence['attached-after-stop'] = self.stick_model() == 'child<usb-storage>'
        super().unplug(what)
        deadline = time.monotonic() + 10
        while self.stick_model() is not None and time.monotonic() < deadline:
            time.sleep(0.25)
        self.case_evidence['detached-after-stop'] = self.stick_model() is None

    def finish(self):
        super().finish()
        if self.a.leg in CAPTURE_MODELS:
            capture = self.capture_path()
            packets = self.decoder.read_pcap(capture, raw=True)
            if isinstance(packets, list):
                self.case_evidence.update(usb_capture(packets, self.case_evidence.get('key-sent-at')))
            else:
                self.note('USB packet capture unavailable: %s' % packets)
            if self.a.leg == 'uas-fallback':
                trace = self.decoder.commands(self.decoder.read_pcap(capture), None)
                self.case_evidence['bot-completions'] = sorted({
                    command['op'] for command in trace if command.get('csw') == 0})
        path = Path(self.dir) / 'result.json'
        rec = json.loads(path.read_text())
        back = {k: v == rec['rand_sha256'] if v else None
                for k, v in rec['stick_readback_sha256'].items()}
        profile = '3.6' if self.a.leg == 'nusb-after' and self.a.nusb36 else '3.3'
        cs = ev.checks(self.all_lines(), self.logs(), self.a.leg, self.a.order, back,
                       evidence=self.case_evidence, profile=profile)
        self.status = ev.exit_code(self.all_lines(), cs)
        rec.update(nusbmx_checks=cs, nusbmx_verdict=ev.verdict(cs)[0],
                   nusbmx_leg=self.a.leg,
                   nusbmx_case_evidence=self.case_evidence,
                   nusbmx_release2='recorded mode, drift offer and migration not read')
        if self.a.leg in ev.ORDINARY or self.a.leg == 'nusb-after':
            rec['nusbmx_order'] = 'after' if self.a.leg == 'nusb-after' else self.a.order
        path.write_text(json.dumps(rec, indent=1))
        for name, ok, *_ in cs:
            self.note('%s %s' % (name, {True: 'PASS', False: 'FAIL', None: 'NOT READ'}[ok]))



def stick_speed(text):
    found = re.findall(r'^\s*Device \d+\.\d+, Port 3, Speed (\d+) Mb/s, Product .+, ID: e0stick\s*$',
                       text, re.M)
    return int(found[0]) if len(found) == 1 else None


def interfaces(config):
    if len(config) < 9 or config[:2] != b'\x09\x02' or len(config) != int.from_bytes(config[2:4], 'little'):
        return None
    out, i = [], 9
    while i + 2 <= len(config):
        size, kind = config[i:i+2]
        if size < 2 or i + size > len(config):
            return None
        if kind == 4:
            if size < 9:
                return None
            iface, alt = config[i+2:i+4]
            out.append([iface, alt, config[i+5:i+8].hex('/')])
        i += size
    return out if i == len(config) else None


def usb_capture(packets, key_at=None):
    """Read descriptors and interrupt input on the same captured USB address."""
    pending, devices = {}, {}
    for packet in packets:
        typ, addr = packet['type'], packet['device']
        if packet['transfer'] == 2:
            key = (addr, packet['urb'])
            if typ == 'S':
                setup = packet['setup']
                if setup[:2] in (b'\x80\x06', b'\x00\x09', b'\x01\x0b'):
                    pending[key] = setup
                else:
                    pending.pop(key, None)
            elif typ == 'C':
                setup = pending.pop(key, None)
                if setup is None or packet['status'] != 0:
                    continue
                data = packet['payload']
                device = devices.setdefault(addr, {'strings': {}})
                request = (setup[3], setup[2])
                if setup[:2] == b'\x00\x09':
                    device['configured'] = setup[2:4] == b'\x01\x00'
                elif setup[:2] == b'\x01\x0b':
                    if setup[4:6] == b'\x00\x00' and setup[2:4] != b'\x00\x00':
                        device['nonzero-alt'] = True
                elif request == (1, 0) and len(data) == 18 and data[:2] == b'\x12\x01':
                    device['serial-index'] = data[16]
                    device['usb-version'] = int.from_bytes(data[2:4], 'little')
                elif request == (2, 0) and (alts := interfaces(data)) is not None:
                    device['interfaces'] = alts
                elif request[0] == 3 and request[1] and len(data) >= 2 and data[:2] == bytes((len(data), 3)):
                    device['strings'][request[1]] = data[2:].decode('utf-16le', errors='replace')
        elif (key_at is not None and packet['t'] >= key_at and typ == 'C'
              and packet['transfer'] == 1 and packet['ep'] == 0x83 and packet['status'] == 0
              and packet['payload'] == bytes.fromhex('00 00 04 00 00 00 00 00')):
            devices.setdefault(addr, {'strings': {}})['hid-key'] = True
    # A device descriptor may first be read at address 0, then again at
    # the assigned address. The full configuration belongs to the latter.
    full = [device for device in devices.values() if 'interfaces' in device]
    if len(full) != 1:
        return {}
    device = full[0]
    return {'usb-interfaces': device['interfaces'],
            'usb-serial': device['strings'].get(device.get('serial-index')),
            'usb-version': device.get('usb-version'), 'hid-key': device.get('hid-key', False),
            'bot-alt-zero': device.get('configured', False) and not device.get('nonzero-alt')}


def capture_prerequisites(p, a):
    if not CAPTURE_DECODER.is_file():
        p.exit(4, '%s: missing packet decoder %s\n' % (a.leg, CAPTURE_DECODER))
    sys.path.insert(0, str(CAPTURE_DECODER.parent))
    try:
        import run_stick
    except ImportError as exc:
        p.exit(4, '%s: cannot load packet decoder: %s\n' % (a.leg, exc))
    try:
        read = inspect.signature(run_stick.read_pcap)
        read.bind('capture.pcap', raw=True)
        if a.leg == 'uas-fallback':
            read.bind('capture.pcap')
            inspect.signature(run_stick.commands).bind([], None)
    except (AttributeError, TypeError, ValueError) as exc:
        p.exit(4, '%s: incompatible packet decoder: %s\n' % (a.leg, exc))
    env = 'NUSBMX_UAS_QEMU' if a.leg == 'uas-fallback' else 'NUSBMX_COMPOSITE_QEMU'
    model = CAPTURE_MODELS[a.leg]
    build = COMPOSITE_BUILD if a.leg == 'composite-storage' else model
    a.qemu = a.qemu or os.environ.get(env)
    if not a.qemu:
        p.exit(4, '%s: set --qemu or %s to a QEMU build with %s\n' % (a.leg, env, build))
    a.qemu = str(Path(shutil.which(a.qemu) or a.qemu).resolve())
    if not Path(a.qemu).is_file():
        p.exit(4, '%s: missing QEMU executable %s; this leg needs %s\n' % (a.leg, a.qemu, build))
    runtime = Path(a.qemu).parent
    a.qemu_bios = str(Path(a.qemu_bios or runtime / 'pc-bios').resolve())
    props = ['drive', 'pcap', 'serial']
    props += ['removable', 'display'] if a.leg == 'composite-storage' else ['attached']
    try:
        probe = subprocess.run([a.qemu, '-device', model + ',help'],
                               capture_output=True, text=True, errors='replace', timeout=15)
    except (OSError, subprocess.TimeoutExpired) as exc:
        p.exit(4, '%s: cannot run QEMU with %s: %s\n' % (a.leg, build, exc))
    if probe.returncode or not all(prop + '=' in probe.stdout for prop in props):
        p.exit(4, '%s: QEMU needs %s with %s\n' % (a.leg, build, ', '.join(props)))
    for path in (runtime / 'qemu-img.exe', *(Path(a.qemu_bios) / name for name in
                 ('bios-256k.bin', 'vgabios-stdvga.bin', 'kvmvapic.bin'))):
        if not path.is_file():
            p.exit(4, '%s: missing QEMU runtime file: %s\n' % (a.leg, path))
    return run_stick

def parser():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--leg', required=True, choices=ev.LEGS)
    for name in ('base', 'base-nusb36', 'package', 'e0cm', 'work', 'cdrom',
                 'nusb33', 'nusb36', 'nusb-uninstall', 'filter-key'):
        p.add_argument('--' + name, required=name in ('base', 'package', 'e0cm', 'work'))
    for name in ('windows', 'scratch'):
        p.add_argument('--' + name, required=True, help='guest absolute DOS path, no spaces')
    p.add_argument('--port', type=int, required=True)
    p.add_argument('--order', choices=('before', 'after'), default='before')
    p.add_argument('--qemu', help='QEMU executable; see the model overrides in the README')
    p.add_argument('--qemu-bios', help='firmware directory for the model build (default: beside QEMU)')
    p.add_argument('--layout', choices=('qwerty', 'dvorak'))
    return p


def check_package(folder):
    """Require the 98 SE storage pair as well as the inherited host files."""
    run_matrix.check_package(folder)
    need = ('rdcumsc.sys', 'rdcumsc.inf', 'rdcumsio.pdr', 'rdcumsio.inf')
    gone = [n for n in need if not (Path(folder) / '98-me' / n).is_file()]
    if gone:
        raise SystemExit('%s: missing 98-me storage files: %s' % (folder, ', '.join(gone)))


def main():
    p = parser()
    a = p.parse_args()
    if a.leg in ev.BLOCKED:
        p.exit(4, '%s: %s\n' % (a.leg, ev.BLOCKED[a.leg]))
    if a.leg == 'composite-storage' and (not a.cdrom or not Path(a.cdrom).is_file()):
        p.exit(4, 'composite-storage: supply the Windows 98 SE installation CD with --cdrom\n')
    if a.leg == 'nusb-after' and bool(a.nusb33) == bool(a.nusb36):
        p.error('nusb-after needs exactly one of --nusb33 and --nusb36')
    if a.order == 'after' and (a.leg != 's-clean' or not a.nusb33):
        p.error('--order after requires s-clean and --nusb33')
    if a.leg in ('s-left', 's-nusb36') and not a.base_nusb36 and not a.nusb_uninstall:
        p.error('give NUSB 3.3 own uninstall command with --nusb-uninstall')
    if a.leg == 's-nusb36':
        if a.base_nusb36:
            a.base = a.base_nusb36
        elif not a.nusb36:
            p.error('give --nusb36 or a prepared --base-nusb36')
    elif a.base_nusb36:
        p.error('--base-nusb36 is only for s-nusb36')
    if a.leg == 'c-filter' and not a.filter_key:
        p.error('--filter-key must name the USB Enum instance for the stick')
    for path, name in ((a.nusb33, 'nusb33e.exe'), (a.nusb36, 'nusb36e.exe')):
        if path and hashlib.sha256(Path(path).read_bytes()).hexdigest() != HASHES[name]:
            p.error(name + ': SHA-256 does not match record 0002 s7.5')
    for path in (a.windows, a.scratch):
        if not __import__('re').fullmatch(r'[A-Za-z]:\\[A-Za-z0-9_\\.-]+', path):
            p.error('guest paths must be absolute DOS paths without spaces')
    check_package(a.package)
    if a.leg in ('safe-eject', 'uas-fallback'):
        tree = Path(a.package) / TREE_PATH
        if not tree.is_file():
            p.exit(4, '%s: missing %s\n' % (a.leg, tree))
    if a.leg == 'uas-fallback':
        package = Path(a.package) / '98-me'
        uas_files = {'rdcuas.sys', 'rdcuas.inf', 'rdcuasio.pdr', 'rdcuasio.inf'}
        offers = Path(a.package) / 'USBDRV' / 'uas'
        candidates = list(package.iterdir()) + list(offers.rglob('*'))
        present = sorted(str(path.relative_to(a.package)) for path in candidates
                         if path.is_file() and path.name.lower() in uas_files)
        if present:
            p.exit(4, 'uas-fallback: unexpected UAS package files: %s; use a plain release package\n'
                   % ', '.join(present))
        host = package / 'rdcuxhci.sys'
        # inst_flavour_marker counts each tag followed by a run of uppercase ASCII.
        markers = re.findall(rb'RDCUXHCI_FLAVOUR_([A-Z]+)', host.read_bytes())
        if markers != [b'RELEASE']:
            p.exit(4, 'uas-fallback: rdcuxhci.sys needs exactly one RELEASE build marker; '
                   'use make_pkg.py --flavour release\n')
    if a.leg in CAPTURE_MODELS:
        decoder = capture_prerequisites(p, a)
    modes = {'safe-eject': (EJECT_MODE,), 'composite-storage': (KEY_MODE, READY_MODE),
             'uas-fallback': (READY_MODE,)}.get(a.leg)
    if modes:
        e0cm = Path(a.e0cm)
        binary = e0cm.read_bytes() if e0cm.is_file() else b''
        if not all(mode.encode('ascii') + b'\0' in binary for mode in modes):
            p.exit(4, '%s: rebuild E0CM.EXE with tests/guests/build-e0cm.cmd\n' % a.leg)
    a.qemu = a.qemu or shutil.which('qemu-system-x86_64') or 'qemu-system-x86_64'
    a.guest = '98se'
    a.flavour = 'release'
    for key in ('legs', 'legs_only', 'rdcudev', 'ftdi', 'dbgview', 'ctllen'):
        setattr(a, key, None)
    r = NusbMatrix(a)
    r.case_evidence = {}
    if a.leg in CAPTURE_MODELS:
        r.decoder = decoder
    r.prepare()
    try:
        r.setup_boot()
        r.leg()
    except run_matrix.run_e0.screens.GuestFault as exc:
        r.note(str(exc))
        return 1
    except Exception as exc:
        r.note('stopped: %s' % exc)
    finally:
        r.finish()
    return r.status


if __name__ == '__main__':
    sys.exit(main())
