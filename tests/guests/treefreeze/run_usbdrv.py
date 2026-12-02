"""Read USBDRV installer choices in a guestq-owned QEMU overlay."""

import argparse
import json
import os
from pathlib import Path, PurePosixPath, PureWindowsPath
import re
import shutil
import subprocess
import sys
import time
import zipfile

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE / 'rig'), str(HERE / 'rig' / 'settle-flap')]
import run_e0 as e0
from run_settle import SETUP_OFF_ERROR, Wizard98, exit_code
from tree_wizard import GuiWizard98, GuiWizardError

q = e0.q
TARGET = r'C:\USBTEST'
FAMILIES = {'98se': '98-me', 'me': '98-me', 'xp': 'nt-x86', '7x64': 'nt-x64'}
PROFILES = {'98se': '98se', 'xp': 'xp', '7x64': '764'}
e0.PROFILES['764'] = dict(e0.PROFILES['7'], name='Windows 7 x64')
LEGS = ('98se-one', '98se-default', '98se-all', 'xp-one',
        'xp-default', 'xp-all', '7x64-one')
STOCK_98 = '4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9'

# Class and Manufacturer rows from inst_fn_offer/inst_fn_for. The NT floppy
# is Basic and flat. UAC1 is observed separately as a negative control.
OFFERS = {
    '98se': {'rdcuflp9': ('floppy',), 'rdcuas': ('uas', 'rdcuas.sys', 'rdcuasio.inf', 'rdcuasio.pdr'),
             'rdcurtsm': ('storage', 'rdcumsc.sys'),
             'rdcuvdu': ('video', 'rdcuvdu.sys')},
    'xp': {'rdcucdc': ('cdc',), 'rdcurnds': ('network',),
           'rdcuas': ('uas', 'rdcuas.sys'),
           'rdcuvdu': ('video', 'rdcuvdu.sys')},
    '7x64': {'rdcucdc': ('cdc',), 'rdcurnds': ('network',),
             'rdcuas': ('uas', 'rdcuas.sys')},
}
ONE = {'98se': 'rdcuas', 'xp': 'rdcucdc', '7x64': 'rdcucdc'}
ME_ONLY = ('rdcuflpm.inf', 'rdcuprnm.inf', 'rdcuptpm.inf')


def text_file(path, lines):
    path.write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))


def package_tree(package, work):
    root = package
    if package.is_file():
        root = work / 'unpacked'
        with zipfile.ZipFile(package) as archive:
            seen = set()
            for item in archive.infolist():
                path = PurePosixPath(item.filename)
                name = str(path).casefold()
                if (path.is_absolute() or '..' in path.parts or '\\' in item.filename
                        or ':' in item.filename or name in seen):
                    raise ValueError('unsafe or duplicate archive path: ' + item.filename)
                seen.add(name)
            archive.extractall(root)
    if not (root / 'USBDRV').is_dir():
        roots = [p.parent for p in root.glob('*/USBDRV') if p.is_dir()]
        if len(roots) == 1:
            root = roots[0]
    if not (root / 'USBDRV').is_dir():
        raise ValueError('package root must contain USBDRV')
    return root


def inventory(root, guest):
    family = FAMILIES[guest]
    offers = {}
    rows = dict(OFFERS[guest])
    if guest == '98se':
        rows['rdcuuac1'] = ('test/uac1', 'rdcuuac1.sys', 'README.TXT')
    elif not (root / family / 'rdcuflpn.inf').is_file():
        raise ValueError('missing flat Basic NT floppy INF')
    for driver, (kind, *payload) in rows.items():
        folder = PurePosixPath('USBDRV', kind, family)
        inf = folder / (driver + '.inf')
        paths = [inf, *(folder / p for p in payload)]
        optional = ('rdcuview.exe',) if guest == '98se' and driver == 'rdcuvdu' else ()
        paths += [folder / name for name in optional if (root / folder / name).is_file()]
        for path in paths:
            if not (root / path).is_file():
                raise ValueError('missing expected release payload: ' + str(path))
        offers[driver] = paths
    names = {p.name for paths in offers.values() for p in paths}
    if guest == '98se':
        names.update(ME_ONLY)
        # Basic USB storage owns a separate, valid flat copy of this image.
        names.difference_update(('rdcumsc.sys', 'README.TXT'))
    if guest == 'xp':
        names.add('rdcucdcm.inf')  # Windows 2000 only
    flat = sorted(p.name for p in (root / family).iterdir()
                  if p.is_file() and p.name.casefold() in names)
    if guest != '98se':
        flat.extend(str(p.relative_to(root)) for p in (root / 'USBDRV').rglob('rdcuflpn.inf'))
    return offers, flat


def install_paths(guest, paths):
    if guest == '98se':
        return [PureWindowsPath(p) for p in paths]
    return [PureWindowsPath('CLASS', p.name) for p in paths]


def installer_switches(guest, mode, select_all):
    # As fdset, keep xHCI included and let the installer read a fresh overlay.
    args = ['/yes', '/nopause', '/notray', '/usb', '/to', TARGET, '/log', r'C:\E0\I.LOG']
    if mode == 'one':
        args += ['/uas'] if guest == '98se' else ['/nouas', '/drv:' + ONE[guest]]
    if mode == 'all':
        args.append(select_all)
    return args


def batch(guest, mode, wizard):
    old = guest in ('98se', 'me')
    lines = ['@echo off', 'set FD=%1']
    if old:
        lines += [r'for %%d in (D E F G H I J K L M) do if exist %%d:\WIN98\PRECOPY1.CAB echo E0 CD %%d>COM1']
    if guest == 'me':
        lines[-1] = lines[-1].replace('WIN98', 'WIN9X')
    if old or guest == 'xp':
        lines += ['echo E0 WANT quiet>COM1',
                  'choice /c:x /t:x,45 /n >NUL' if old else 'ping -n 46 127.0.0.1 >NUL']
    runner = r'cscript //nologo %FD%:\USBREAD.VBS '
    send = r'call %FD%:\E0SEND.BAT '
    if mode == 'default':
        lines += ['echo E0 WIZARD BEGIN>COM1',
                  rf'%FD%:\USBWIZ.EXE %FD%:\PKG\TOOLS\RDCUINST\{wizard} >C:\E0\WIZ.TXT',
                  send + r'wizard C:\E0\WIZ.TXT', 'echo E0 WIZARD END>COM1']
    lines += [runner + r'before %FD% >C:\E0\BEFORE.TXT',
              send + r'before C:\E0\BEFORE.TXT']
    if not old:
        lines += [runner + r'setupapi %FD% >C:\E0\SA0.TXT',
                  send + r'before-setupapi C:\E0\SA0.TXT']
    lines += [runner + r'install %FD% >C:\E0\I.OUT',
              *[f'if errorlevel {n} goto rc{n}' for n in (6, 5, 4, 3, 2, 1)],
              'goto rc0']
    # cmd.exe treats a digit adjacent to > as a redirection handle.
    for n in range(7):
        lines += [f':rc{n}', f'echo E0 EXIT install {n} >COM1', 'goto saved']
    lines += [':saved', send + r'install-log C:\E0\I.LOG',
              runner + r'after %FD% >C:\E0\AFTER.TXT',
              send + r'after C:\E0\AFTER.TXT']
    if not old:
        lines += [runner + r'setupapi %FD% >C:\E0\SA1.TXT',
                  send + r'after-setupapi C:\E0\SA1.TXT']
    lines += ['echo E0 USBREAD END>COM1', 'echo E0 POWEROFF>COM1',
              'rundll32.exe shell32.dll,SHExitWindowsEx 5' if old else 'shutdown -s -f -t 0']
    return lines


class InstallPoweroffTimeout(RuntimeError):
    """The install boot requested poweroff and the process stayed alive."""


class Reading(e0.Reading):
    def new_disk(self, name):
        self.disk = str(Path(self.dir, name))
        q.new_overlay(self.qimg, self.a.base, self.image_format, self.disk)

    def prepare(self, package, offers, switches):
        Path(self.shots).mkdir()
        self.image_format = q.image_format(self.qimg, self.a.base)
        self.new_disk('disk.qcow2')
        self.medium = str(Path(self.dir, 'medium'))
        medium = Path(self.medium)
        medium.mkdir()
        for script in Path(e0.GUEST_DIR).iterdir():
            shutil.copyfile(script, medium / script.name)
        shutil.copy(e0.HELPER, medium)
        shutil.copytree(package, medium / 'PKG')
        shutil.copyfile(HERE / 'USBREAD.VBS', medium / 'USBREAD.VBS')
        if self.a.wizard_probe:
            shutil.copyfile(self.a.wizard_probe, medium / 'USBWIZ.EXE')
        text_file(medium / 'USB.CFG', [self.a.system, FAMILIES[self.a.system],
                                     self.a.installer, ' '.join(switches)])
        offer_rows = [
            '\t'.join((driver, '|'.join(str(PureWindowsPath(p)) for p in paths),
                       '|'.join(str(p) for p in install_paths(self.a.system, paths))))
            for driver, paths in offers.items()
        ]
        if offer_rows:
            text_file(medium / 'OFFERS.TXT', offer_rows)
        else:
            (medium / 'OFFERS.TXT').touch()

    def setup_boot(self):
        if self.a.system != '98se':
            return super().setup_boot()
        folder, shots = self.dir, self.shots
        for attempt in (1, 2):
            self.dir = str(Path(folder, f'setup-{attempt}'))
            self.shots = str(Path(self.dir, 'screens'))
            Path(self.shots).mkdir(parents=True)
            prior = len(self.boots)
            try:
                return super().setup_boot()
            except RuntimeError as exc:
                if str(exc) != SETUP_OFF_ERROR or attempt == 2:
                    raise
            finally:
                self.dir, self.shots = folder, shots
                del self.boots[prior:]
            self.note('setup shutdown timed out; retrying on a fresh 98 SE overlay')
            self.new_disk('disk-setup-retry.qcow2')

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        args[args.index('-name') + 1] = 'usbdrv-' + self.a.leg
        idx = args.index('qemu-xhci,id=xh,p2=4,p3=0')
        if self.a.system == '7x64':
            # Exercise offer staging without a controller update that could
            # stop Setup before it reaches CLASS on the unsigned release.
            del args[idx - 1:idx + 1]
        else:
            args[idx] = 'qemu-xhci,id=xh,p2=4,p3=4'
        if self.a.cdrom:
            args += ['-drive', 'if=none,id=cd0,media=cdrom,readonly=on,file=' + self.a.cdrom,
                     '-device', 'ide-cd,drive=cd0,bus=ide.1,unit=0']
        return args

    def install_wizard_escape(self):
        return None

    def measured_boot(self):
        old = self.a.system in ('98se', 'me')
        tag = 'install'
        suffix = 'BAT' if old else 'CMD'
        text_file(Path(self.medium, 'E0LEG.' + suffix), batch(self.a.system, self.a.mode, self.a.wizard))
        proc = self.start(tag)
        serial = Path(self.dir, 'serial-install.log')
        try:
            if old:
                watcher = Wizard98(self.qmp, self.layout, self.shots, self.note, tag,
                                   self.copy_dirs_9x() + [TARGET, r'D:\PKG\98-ME'])
            else:
                watcher = e0.screens.Watcher(self.qmp, self.layout, self.p['watch'],
                                             self.shots, self.note, any_size_logo=self.a.system == 'xp')
            watcher.prefix = 'install-'
            escape = self.install_wizard_escape() if old else None
            deadline = time.monotonic() + 1500
            seen, next_look, preview = 0, 0, False
            while time.monotonic() < deadline and proc.poll() is None:
                lines = q.serial_lines(serial)
                for line in lines[seen:]:
                    if old and line.startswith('E0 CD '):
                        watcher.set_cd_drive(line[-1])
                    elif line == 'E0 WANT quiet' and self.a.system == 'xp':
                        self.note('initial wizard: ' + watcher.cancel_fnh(2))
                    elif line in ('E0 WIZARD BEGIN', 'E0 WIZARD END'):
                        preview = line.endswith('BEGIN')
                seen = len(lines)
                if 'E0 POWEROFF' in lines:
                    if not self.wait_off(proc):
                        raise InstallPoweroffTimeout('guest did not power off after install')
                    break
                if not preview and time.monotonic() >= next_look:
                    try:
                        if old and 'E0 BOOT 9x' not in lines:
                            if escape is None:
                                watcher.escape98()
                            else:
                                escape()
                        else:
                            watcher.look()
                    except (OSError, q.QmpError):
                        if proc.poll() is None:
                            raise
                        break
                    next_look = time.monotonic() + 5
                time.sleep(0.5)
            lines = q.serial_lines(serial)
            if 'E0 SD POLICY FAIL' in lines:
                raise RuntimeError('XP StoreJet policy write failed')
            if 'E0 USBREAD END' not in lines or 'E0 POWEROFF' not in lines or proc.poll() != 0:
                raise RuntimeError('guest did not finish evidence capture and switch off')
        finally:
            if proc.poll() is None:
                try:
                    self.shot('install-end')
                except (OSError, q.QmpError):
                    pass
            q.stop_qemu(proc, self.qmp)


def snapshot(log, mode):
    data = {'offers': {}, 'oem': []}
    for line in log.splitlines():
        key, *values = line.split('\t')
        if key == 'offer' and len(values) == 8:
            driver, same, device_path, copies, win_inf, oem, source, dest = values
            data['offers'][driver] = dict(
                exact_copy=same == 'True', device_path=device_path == 'True',
                install_copies=[p for p in copies.split(';') if p], windows_inf=win_inf == 'True',
                oem_matches=re.findall(r'oem\d+\.inf', oem, re.I),
                package_inf=source, install_inf=dest)
        elif key == 'oem' and len(values) == 1:
            data['oem'].append(values[0].lower())
        elif key == 'os' and len(values) == 4:
            data[key] = values
        elif len(values) == 1:
            data[key] = values[0]
    if data.get('complete') != mode:
        raise ValueError(f'{mode} snapshot incomplete')
    return data


def setupapi_receipts(logs, rel, existing):
    """Find fresh publications attributed to a specific source INF path."""
    before = re.search(r'^lines\t(\d+)$', logs.get('before-setupapi', ''), re.M)
    if not before:
        return []
    last = int(before[1])
    recent = []
    for line in logs.get('after-setupapi', '').splitlines():
        number, _, text = line.partition('\t')
        if number.isdigit() and int(number) > last:
            recent.append((int(number), text.lower().replace('/', '\\')))
    source = re.compile(r'(?<![\w\\])' + re.escape(str(PureWindowsPath(rel)).lower()) + r'(?![\w.\\])')
    result = set()
    for i, (number, text) in enumerate(recent):
        if not source.search(text):
            continue
        for n, candidate in recent[i:i + 18]:
            if n > number + 17 or (n > number and 'setupcopyoeminf:' in candidate):
                break
            if re.search(r'published inf path:|^\s*#i\d+.*\b(?:published|copied|installed)\b', candidate):
                result.update(set(re.findall(r'oem\d+\.inf', candidate)) & set(existing))
            if 'setupcopyoeminf exit' in candidate:
                break
    return sorted(result)


def publication_sources(log, driver, sources, oem_matches):
    """Match Setup's published name to its recorded call with the source path."""
    source = None
    receipts = {}
    for line in log.casefold().splitlines():
        attempt = re.fullmatch(r'\s*(?:stage attempt:|setupcopyoeminf\()\s*"([^"]+)".*', line)
        if attempt:
            source = attempt[1]
        published = re.fullmatch(r'\s*staged ' + re.escape(driver) + r'\.inf as (.+)\.', line)
        if published and source in sources:
            name = PureWindowsPath(published[1]).name
            if name in oem_matches:
                receipts[name] = source
        if published:
            source = None
    return receipts


def installer_exit(lines, install_log):
    # The old NT batch lost the serial marker because cmd.exe took the
    # adjacent digit as the redirection handle. Its completed log still
    # carries both final exit lines. A present serial marker must agree.
    markers = [line for line in lines if line.startswith('E0 EXIT install ')]
    rc = exit_code(markers, 'install')
    summary = re.search(r'^Exit code (\d+)\. The log is .+\.\nexit \1\s*\Z',
                        install_log, re.M)
    logged = int(summary[1]) if summary else None
    if markers:
        return rc if logged is None or rc == logged else None
    return logged


def uas_mirror_sources(log):
    # stage_nt flattens the NT local copy under %windir%\RDCUSB\<package tag>.
    return {m[1].casefold() for m in re.finditer(
        r'^Stage attempt: "(([a-z]:\\[^"\r\n]+\\RDCUSB\\[0-9a-f]{8})\\rdcuas\.inf)"'
        r' from "\2"$', log, re.I | re.M)}


def evaluate(args, offers, flat, logs, lines):
    before = snapshot(logs.get('before', ''), 'before')
    after = snapshot(logs.get('after', ''), 'after')
    if set(before['offers']) != set(offers) or set(after['offers']) != set(offers):
        raise ValueError('snapshot offer inventory mismatch')
    os_read = before.get('os', [])
    correct_os = {
        '98se': lambda a, v, b: a == 'x86' and v == '4.10.2222',
        'xp': lambda a, v, b: a == 'x86' and v == '5.1' and b == '2600',
        '7x64': lambda a, v, b: a == 'amd64' and v == '6.1' and b in ('7600', '7601'),
    }[args.system]
    install_log = re.sub(r'^\[\d\d:\d\d:\d\d\.\d+\] ', '', logs.get('install-log', ''), flags=re.M)
    rc = installer_exit(lines, install_log)
    usb = re.search(r'^usb drivers: kind \d+, offered \d+, include ([01]), uas ([01])\s*$',
                    install_log, re.M)
    uas_selection = args.mode != 'one' or args.system == '98se'
    checks = {
        'guest-os': len(os_read) == 4 and correct_os(*(s.lower() for s in os_read[1:])),
        'fresh-install-target': before.get('fresh-target') == 'True' and not before.get('installdir'),
        'install-target': after.get('installdir', '').rstrip('\\').casefold() == TARGET.casefold(),
        'installer-exit': rc in (0, 3, 4),
        'installer-log': bool(install_log.strip()),
        'no-flat-package-offers': not flat,
        'usb-and-xhci-selected': usb is not None and usb[1] == '1',
        'installer-uas-selection': usb is not None and usb[2] == str(int(uas_selection)),
    }
    wizard = dict(re.findall(r'^(xhci|uas|select-all)=([0-2])$', logs.get('wizard', ''), re.M))
    if args.mode == 'default':
        checks['wizard-read-and-cancelled'] = 'wizard-cancelled' in logs.get('wizard', '')
        checks['wizard-select-all-unticked'] = wizard.get('select-all') == '0'
        checks['wizard-xhci-and-uas-selected'] = wizard.get('xhci') == wizard.get('uas') == '1'
    skipped = {}
    wanted = {'rdcuas'} if args.mode == 'default' else {ONE[args.system]}
    if args.mode == 'all':
        wanted = set(OFFERS[args.system])
        if args.system == '98se' and re.search(
                r'^class: rdcuflp9\.inf: left out, no USB storage driver for it here\b', install_log, re.M):
            skipped['rdcuflp9'] = 'storage pack or floppy child binding absent'
        if args.system == 'xp' and re.search(
                r'^webcam: way [23] \(served 1,', install_log, re.M):
            skipped['rdcuvdu'] = 'native webcam driver serves the class'
        wanted.difference_update(skipped)
    fresh_oem = set(after['oem']) - set(before['oem'])
    for driver, paths in offers.items():
        old, new = before['offers'][driver], after['offers'][driver]
        rel = str(PureWindowsPath(paths[0])).casefold()
        source = re.fullmatch(r'[a-z]:\\pkg\\' + re.escape(rel), new['package_inf'].casefold())
        checks[driver + '-package-source'] = source is not None
        dest = str(PureWindowsPath(TARGET) / install_paths(args.system, paths)[0]).casefold()
        checks[driver + '-copy-location'] = new['install_inf'].casefold() == dest
        checks[driver + '-baseline-clean'] = not any((
            old['device_path'], old['install_copies'], old['windows_inf'], old['oem_matches']))
        matches = {name.lower() for name in new['oem_matches']} & fresh_oem
        receipts = {}
        api_names = set()
        if args.system != '98se':
            # Webcam publishes the verified CLASS copy.
            sources = {new['package_inf'].casefold(), dest}
            if driver == 'rdcuas':
                sources = {new['package_inf'].casefold(), *uas_mirror_sources(install_log)}
            receipts = publication_sources(install_log, driver, sources, matches)
            for path in sources:
                api_names.update(setupapi_receipts(logs, path, fresh_oem))
        new['fresh_oem_matches'] = sorted(matches)
        new['installer_publications'] = receipts
        new['setupapi_publications'] = sorted(api_names)
        if driver in wanted and args.system == '98se':
            checks[driver + '-payload-and-devicepath'] = new['exact_copy'] and new['device_path']
        elif driver in wanted:
            checks[driver + '-class-copy'] = new['exact_copy']
            if driver in ('rdcuas', 'rdcuvdu'):
                checks[driver + '-published'] = bool(receipts or (matches & api_names))
            else:
                checks[driver + '-copy-only'] = not (matches or api_names)
        else:
            checks[driver + '-absent'] = not any((
                new['device_path'], new['install_copies'], new['windows_inf'],
                new['oem_matches'], receipts, api_names))
    return dict(checks=checks, before=before, after=after, wizard=wizard,
                unattended_xhci_selected=usb[1] == '1' if usb else None,
                unattended_uas_selected=usb[2] == '1' if usb else None,
                installer_exit=rc, expected_staged=sorted(wanted), unstaged_reasons=skipped)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--leg', choices=LEGS, required=True)
    for key in ('base', 'package', 'qemu', 'work'):
        parser.add_argument('--' + key, required=True)
    parser.add_argument('--port', type=int, required=True)
    parser.add_argument('--cdrom')
    parser.add_argument('--wizard-probe')
    parser.add_argument('--select-all', default='/allclass')
    args = parser.parse_args()
    args.system, args.mode = args.leg.split('-', 1)
    args.guest, args.layout = PROFILES[args.system], None
    args.installer = 'RDCUIN64.EXE' if args.system == '7x64' else 'RDCUINST.EXE'
    args.wizard = 'RDCUWIZ.EXE'
    if not re.fullmatch(r'[/\-][a-zA-Z][a-zA-Z0-9_-]*', args.select_all):
        parser.error('--select-all must be a single installer switch')
    if not 5900 <= args.port <= 65534:
        parser.error('--port must leave space for QMP and VNC')
    if args.system == '98se' and not args.cdrom:
        parser.error('98 SE needs the Windows 98 SE CD')
    if args.mode == 'default' and not args.wizard_probe:
        parser.error('default legs need the staged USBWIZ.EXE')
    for key in ('base', 'qemu', 'cdrom', 'wizard_probe'):
        value = getattr(args, key)
        if value:
            path = Path(value).resolve()
            if not path.is_file():
                parser.error('missing input: ' + str(path))
            setattr(args, key, str(path))
    package = Path(args.package).resolve()
    if not package.exists():
        parser.error('missing package: ' + str(package))
    work = Path(args.work).resolve()
    work.mkdir(parents=True, exist_ok=False)
    switches = installer_switches(args.system, args.mode, args.select_all)
    result = dict(leg=args.leg, base=args.base, package=str(package), switches=switches,
                  verdict='incomplete')
    reading = None
    try:
        root = package_tree(package, work)
        offers, flat = inventory(root, args.system)
        result['flat_package_offers'] = flat
        result['package_offers'] = {k: {str(p): q.sha256_file(root / p) for p in v}
                                    for k, v in offers.items()}
        if flat:
            raise ValueError('offered payload present in flat package folder: ' + ', '.join(flat))
        for exe in (args.installer, args.wizard) if args.mode == 'default' else (args.installer,):
            path = root / 'tools' / 'rdcuinst' / exe
            if not path.is_file():
                raise ValueError('missing installer: ' + str(path))
        result['installer_sha256'] = q.sha256_file(root / 'tools' / 'rdcuinst' / args.installer)
        if args.system == '98se' and q.sha256_file(args.base) != STOCK_98:
            raise ValueError('98 SE stock base SHA-256 mismatch')
        reading = Reading(args)
        Path(reading.dir).mkdir()
        reading.prepare(root, offers, switches)
        reading.setup_boot()
        reading.measured_boot()
        result.update(evaluate(args, offers, flat, reading.logs(), reading.all_lines()))
        result['verdict'] = 'pass' if all(result['checks'].values()) else 'fail'
    except (OSError, RuntimeError, ValueError, zipfile.BadZipFile, subprocess.SubprocessError) as exc:
        result['error'] = f'{type(exc).__name__}: {exc}'
        print(result['error'], flush=True)
    finally:
        if reading:
            result['boots'] = reading.boots
            logs = work / 'logs'
            logs.mkdir()
            for name, body in reading.logs().items():
                (logs / (name + '.txt')).write_text(body, encoding='latin-1')
        (work / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
    print(f"{args.leg}: {result['verdict']}", flush=True)
    for name, passed in result.get('checks', {}).items():
        if not passed:
            print('FAIL ' + name, flush=True)
    return {'pass': 0, 'fail': 1, 'incomplete': 4}[result['verdict']]


if __name__ == '__main__':
    sys.exit(main())
