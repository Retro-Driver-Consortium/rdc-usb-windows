"""Lane treefreeze, Windows 98 SE (TCG): the USB Tree's Action >
Safely Remove from the DISK node and the USB device node (leg set A), the
Tree window's answers while a stop runs (leg B), and two disks stopped one
after the other around a host unplug (leg D), on this project's xHCI driver.
One leg per run, on a fresh overlay of the stock 98 SE base.

  python -I -B run_treefreeze.py --leg LEG --package ZIP --base QCOW2 --cdrom ISO
                                 --qemu EXE --work DIR --port N

Boots: setup (rig2 E0SETUP: E0HELP.EXE as the Run value), install (the
candidate's RDCUINST, rig2 run_usbdrv), gui after a confirmed install with
changes (the stress medium: E0STRESS.FLG,
E0E9.FLG, SDRUN.VBS -> GUIRUN.VBS -> GUIEJ.EXE). Disks are hot-plugged over
QMP 10 s after SeaBIOS hands off to the boot sector (lane x98upg's 98 SE
pattern), so the BIOS never maps them. Markers and liveness come from the
helper's records only (E9 frames, or COM1 lines starting "E0 "); the receipt
gap is checked before each batch is handled, POWEROFF included. Screenshots
are taken at each SHOT marker and acknowledged with F11 (leg D's "detach"
first unplugs the first disk); a held leg's E9 rendezvous line is
acknowledged with F12. The package must equal the leg's package pin. Leg C starts
from the pinned xHCI98 3.6.0.0 source and keeps its StoreJet UAS disk.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
from threading import Event, Thread
import time
import uuid
import zipfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import run_usbdrv as rig      # noqa: E402
import helper_stream          # noqa: E402
import stage                  # noqa: E402
import stuck                  # noqa: E402
import verdict                # noqa: E402
from rig import stall_capture  # noqa: E402

q = rig.q
e0 = rig.e0
stuck.install(e0.screens)

MARK = 'E0 GUIEJ '
GUI_LIMIT = 2700          # s, gui boot start to the helper's POWEROFF
HELPER_FIRST = 900        # s, gui boot start to the first helper record
WIZARD_POLL = 5
WIZARD_RESTART = 90
SHUTDOWN_JOIN = 5
STALL_S = helper_stream.STALL_S
RECOVERY_S = 300
WARN_MS, FAIL_MS = 5000, helper_stream.STALL_MS
RIG_EXIT = 5
ATTACH_DELAY = 10
SETTLE_SHOT_S, SETTLE_WATCH_S = 120, 300


def optional_screen(port, png, *, limit=None):
    """Take a diagnostic screenshot with a bounded QMP call and no guest ACK."""
    ppm = png.with_suffix('.ppm')
    try:
        ppm.unlink(missing_ok=True)
        q.hmp_bounded(port, f'screendump "{ppm.as_posix()}"', time.monotonic() + 1.5)
        screen = q.read_ppm(ppm)
        while True:
            q.write_png(png, screen)
            size = png.stat().st_size
            if limit is None or size <= limit:
                return dict(file=png.name, bytes=size, width=screen.w, height=screen.h,
                            sha256=q.sha256_file(png))
            w, h = screen.w // 2, screen.h // 2
            if not w or not h:
                raise ValueError('screenshot exceeds budget')
            rgb = screen.rgb
            screen = q.Screen(w, h, bytes(rgb[(2 * y * screen.w + 2 * x) * 3 + c]
                                          for y in range(h) for x in range(w) for c in range(3)))
    except (OSError, ValueError, IndexError, q.QmpError) as exc:
        png.unlink(missing_ok=True)
        return dict(error=type(exc).__name__)
    finally:
        ppm.unlink(missing_ok=True)


class SettleCapture:
    """Supplementary evidence for a GUI boot with an active heartbeat and stalled SD."""
    def __init__(self, result, folder, tag, port, origin):
        self.result, self.folder, self.tag = result, folder / f'settle-{tag}', tag
        self.port, self.origin = port, origin
        self.start = self.go = self.heartbeat = None
        self.due = self.data = self.watch = None
        self.cancel = Event()
        self.guest = []

    def receipt(self, at, line, driver):
        if driver:
            if line.startswith('TFSETTLE ') and len(self.guest) < 425:
                self.guest.append(line[:512])
        elif line == 'E0 SD SETTLE' and self.start is None:
            self.start, self.due = at, at + SETTLE_SHOT_S
            self.data = self.result.setdefault('gui_settle', {})[self.tag] = dict(
                settle_s=round(at - self.origin, 3), go_s=None, screens=[])
        elif line == 'E0 SD GO' and self.data is not None:
            self.go = at
            self.data['go_s'] = round(at - self.origin, 3)
            self.cancel.set()
        elif helper_stream.HEARTBEAT.fullmatch(line):
            self.heartbeat = at

    def poll(self, now, deadline):
        if self.start is None or self.go is not None or now >= deadline:
            return
        if now >= self.due:
            self.due = now + SETTLE_SHOT_S
            screens = self.data['screens']
            if len(screens) < 23:
                self.folder.mkdir(exist_ok=True)
                screen = optional_screen(self.port, self.folder / f'screen-{len(screens) + 1:02d}.png', limit=14000)
                screens.append(dict(host_s=round(now - self.origin, 3), **screen))
        if (self.watch is None and now - self.start >= SETTLE_WATCH_S
                and self.heartbeat is not None and self.heartbeat > self.start
                and now - self.heartbeat < 5):
            self.folder.mkdir(exist_ok=True)
            evidence = self.data['watch'] = dict(number=1, forensics=[], detected_s=round(now - self.origin, 3),
                                                 heartbeat_s=round(self.heartbeat - self.origin, 3))
            ready = any(row.startswith('TFSETTLE READY ') for row in self.guest)
            evidence['probe_request'] = 'guest hotkey unavailable'
            if ready:
                try:
                    reply = q.hmp_bounded(self.port, 'sendkey ctrl-alt-shift-f10', time.monotonic() + 0.75)
                    evidence['probe_request'] = 'sent' if not reply.strip() else reply.strip()[:160]
                except (OSError, ValueError, q.QmpError) as exc:
                    evidence['probe_request'] = type(exc).__name__

            def collect():
                try:
                    stall_capture.collect(
                        evidence, self.folder, self.folder.parent,
                        lambda line, end: q.hmp_bounded(self.port, line, end),
                        clock=time.monotonic, wait=lambda seconds: not self.cancel.wait(seconds),
                        deadline=deadline, origin=self.origin, registers_only=True)
                except Exception as exc:  # this watch is separate from the verdict
                    evidence.setdefault('forensics_errors', []).append(type(exc).__name__)

            self.watch = Thread(target=collect, daemon=True)
            self.watch.start()

    def close(self):
        self.cancel.set()
        if self.watch:
            self.watch.join(timeout=2)
        if self.data is not None and (self.guest or self.watch):
            self.folder.mkdir(exist_ok=True)
            path = self.folder / 'guest.txt'
            path.write_text('\n'.join(self.guest) + '\n' if self.guest else '', encoding='ascii', errors='replace')
            self.data['guest'] = path.relative_to(self.folder.parent).as_posix()


BIOS_HANDOFF = b'Booting from 0000:7c00'
RENDEZVOUS = 'qemu inject: rendezvous reached'
# These fixtures use the unsplit xHCI root ports, which support SuperSpeed for BOT too.
SPEED = {'bot': '5000', 'uas': '5000'}
PORT = stage.GUI_PORT
E_PORT = stage.E_PORT
E_HUB = dict(driver='usb3-hub', id='h3', bus='xh.0', port='1', tt='single', ports=4,
             **{'container-id': 'bc366062-e070-470a-8ca0-cc4f0cdfa33c'})


def devices(disk, slot, *, late_cli=False):
    """QMP arguments for one disk, using split ports for leg E."""
    drive = f'fixture{slot}'
    port = E_PORT[disk][0] if late_cli else PORT[slot]
    if disk != 'uas':
        return [dict(driver='usb-storage', id=disk, bus='xh.0', port=port, drive=drive,
                     serial=stage.SERIAL[disk], removable=True)]
    return [dict(driver='usb-uas', id='uas', bus='xh.0', port=port, serial=stage.SERIAL['uas']),
            dict(driver='scsi-hd', id='disk', bus='uas.0', drive=drive,
                 serial=stage.SERIAL['uas'], **{'scsi-id': 0, 'lun': 0})]


def usb_topology(usb, specs):
    evidence = []
    for disk, (port, speed) in specs.items():
        lines = [line.strip() for line in usb.splitlines() if line.rstrip().endswith('ID: ' + disk)]
        ok = len(lines) == 1 and stage.usb_port_matches(lines[0], disk, port, speed)
        evidence.append(dict(disk=disk, line='\n'.join(lines), ok=ok))
    return evidence


def heartbeat_gaps(ticks):
    gaps = [(b - a) & 0xffffffff for a, b in zip(ticks, ticks[1:])]
    warnings = [g for g in gaps if WARN_MS <= g < FAIL_MS]
    return dict(count=len(ticks), max_gap_ms=max(gaps, default=None),
                warnings=len(warnings), warning_max_gap_ms=max(warnings, default=None),
                ok=len(ticks) >= 2 and all(g < FAIL_MS for g in gaps))


def rendezvous_value(text):
    """(point, count) of 'qemu inject: rendezvous reached, point/count <v>' (v = point << 16 | count)."""
    m = re.search(r'(?:0x)?([0-9A-Fa-f]{1,8})\s*$', text)
    return (int(m[1], 16) >> 16, int(m[1], 16) & 0xFFFF) if m else (None, None)


def rendezvous_point(text):
    return rendezvous_value(text)[0]


class Reading(rig.Reading):
    def install_wizard_escape(self):
        wizard = rig.GuiWizard98(self.qmp, self.layout, self.shots, self.note, 'install', leg=self.a.leg)
        return wizard.escape_install

    def qemu_args(self, tag):
        args = super().qemu_args(tag)
        bios = Path(self.qemu).parent / 'pc-bios'
        if bios.is_dir():
            args = ['-L', str(bios), *args]
        args[args.index('-name') + 1] = 'treefreeze-' + self.a.leg
        if '-smp' in args:
            args[args.index('-smp') + 1] = '1'
        if tag in ('gui', 'gui-retry'):
            if self.a.leg in stage.LATER:
                idx = args.index('qemu-xhci,id=xh,p2=4,p3=4')
                args[idx] += ',x-split-ports=on'
            args += ['-chardev', 'file,id=bios,path=' + str(Path(self.dir, f'bios-{tag}.log')),
                     '-device', 'isa-debugcon,iobase=0x402,chardev=bios',
                     '-qmp', f'tcp:127.0.0.1:{self.qmp + 2},server=on,wait=off']
            for slot, path in enumerate(self.fixtures):
                driver = 'qcow2' if str(path).endswith('.qcow2') else 'raw'
                args += ['-blockdev', json.dumps({'driver': driver, 'node-name': f'fixture{slot}',
                                                  'file': {'driver': 'file', 'filename': str(path)}})]
            if self.a.leg in stage.UPGRADE:
                args += ['-drive', f'if=none,id=x98out,format=raw,file={self.source / "evidence.img"}',
                         '-device', 'ide-hd,drive=x98out,bus=ide.1,unit=1']
        return args

    def prepare_upgrade(self, package, result):
        stage.assets(HERE)
        self.source = Path(self.dir, 'x98upg')
        try:
            subprocess.run([sys.executable, '-I', '-B', '-u', str(HERE / 'upgrade_source.py'),
                            '--base', self.a.base, '--cd', self.a.cdrom, '--qemu', self.qemu,
                            '--port', str(self.qmp), '--package', str(package),
                            '--work', str(self.source)], check=True)
        except subprocess.CalledProcessError:
            return {'problem': 'xHCI98 source runner could not start or record its receipt'}
        source = json.loads((self.source / 'treefreeze-source.json').read_text(encoding='ascii'))
        result['upgrade_source'] = source
        if 'problem' in source:
            return {'problem': source['problem']}
        if source.get('source_live_xhciuas') is not True:
            return {'problem': 'xHCI98 source boot did not prove a live xhciuas disk'}
        if source.get('source_uas_rw') is not True:
            return {'problem': 'xHCI98 source boot did not prove live UAS read/write'}
        if not source['setup_log']:
            return {'problem': 'installer log missing from the xHCI98 upgrade boot'}
        install_log = self.source / 'logs/SETUP.LOG'
        try:
            log = install_log.read_text(encoding='ascii', errors='replace')
        except OSError as exc:
            return {'problem': f'install log unreadable ({type(exc).__name__})'}
        receipt = verdict.upgrade_summary(source['setup_exit'], log)
        if verdict.install_problem(receipt):
            return receipt
        if source.get('finish_trigger') is not False:
            return dict(receipt, problem='xHCI98 upgrade finish trigger was not observed to clear')
        if source.get('finish_rolled_back') is not False:
            return dict(receipt, problem='xHCI98 finish logs are missing or record a rollback')
        bound = source.get('after_uas_bound') or {}
        if bound.get('status') == 'FAIL':
            evidence = bound.get('evidence')
            if not isinstance(evidence, str) or not evidence.strip():
                return dict(receipt, problem='post-upgrade live rdcuas binding failed without evidence')
            result['upgrade_failure'] = evidence
            return receipt
        if bound.get('status') != 'PASS':
            return dict(receipt, problem='post-upgrade live rdcuas binding was not proven')
        wanted = source.get('challenge_sha256')
        hashes = [source.get(key, {}).get(copy) for key in ('source_uas_sha256', 'after_uas_sha256')
                  for copy in ('written', 'readback')]
        if not all(isinstance(value, str) and verdict.HEX.fullmatch(value) for value in [wanted, *hashes]):
            return dict(receipt, problem='source or post-upgrade UAS SHA-256 reading is missing')
        if any(value != wanted for value in hashes):
            result['upgrade_failure'] = 'source or post-upgrade UAS SHA-256 differs from the challenge'
            return receipt
        self.disk = str(self.source / 'disk.qcow2')
        self.medium = str(Path(self.dir, 'medium'))
        Path(self.shots).mkdir()
        Path(self.medium).mkdir()
        # The seed's startup waits for X98OUT.TAG, then releases COM1 when
        # the asynchronous startup command exits. E0HELP owns the GUI run.
        stage.text_crlf(Path(self.medium, 'X98LEG.INI'), [
            r'exec BOOTSTRP.TXT !start /m @:\E0HELP.EXE',
            r'exec SETTWAT.TXT !start /m @:\GUIEJ.EXE settle-watch',
        ])
        return receipt

    # -- the GUI boot ---------------------------------------------------------------
    def stage_gui(self, run_id):
        if self.a.leg in stage.UPGRADE:
            self.fixtures = [self.source / 'uas.img']
            return stage.guest_media(self.medium, self.a.leg, HERE, run_id)
        receipts = stage.assets(HERE)
        self.fixtures = []
        if self.a.leg in stage.LATER:
            # Leg E has four FAT disks, each with a unique tag.
            for disk in [*stage.disks(self.a.leg), *stage.LATER[self.a.leg]]:
                src = Path(self.dir, 'src-' + disk)
                src.mkdir()
                (src / (disk.upper() + '.TAG')).write_bytes(disk.upper().encode('ascii') + b'\r\n')
                target = Path(self.dir, disk + '.qcow2')
                q.make_fat_image(self.qimg, str(src), str(target))
                self.fixtures.append(target)
            medium = Path(self.medium)
            for old in ('E0LEG.BAT', 'E0LEG.CMD'):
                (medium / old).unlink(missing_ok=True)
            return stage.guest_media(medium, self.a.leg, HERE, run_id)
        for disk in stage.disks(self.a.leg):
            target = Path(self.dir, disk + '.img')
            target.write_bytes((HERE / 'fixtures' / (disk + '.img')).read_bytes())
            if stage.sha(target) != receipts[f'fixtures/{disk}.img']:
                raise RuntimeError('fixture copy differs from the x98upg receipt')
            self.fixtures.append(target)
        medium = Path(self.medium)
        for old in ('E0LEG.BAT', 'E0LEG.CMD'):
            (medium / old).unlink(missing_ok=True)
        return stage.guest_media(medium, self.a.leg, HERE, run_id)

    def attach(self, result, logs):
        result.update(usb_topology=[], topology_ok=False)
        usb = ''
        late_cli = self.a.leg in stage.LATER
        disks = stage.disks(self.a.leg)
        specs = ({disk: E_PORT[disk] for disk in ['h3', *disks]} if late_cli else
                 {disk: (PORT[slot], SPEED[disk]) for slot, disk in enumerate(disks)})
        if late_cli:
            q.qmp(self.qmp, 'device_add', E_HUB)
        for slot, disk in enumerate(disks):
            if self.a.leg in stage.UPGRADE:
                q.qmp(self.qmp, 'device_add',
                      dict(driver='usb-uas-storejet', id='uas', bus='xh.0', port=PORT[slot], drive=f'fixture{slot}'))
            else:
                for dev in devices(disk, slot, late_cli=late_cli):
                    q.qmp(self.qmp, 'device_add', dev)
            if disk == 'uas':
                # Hot-plug leaves UAS detached. Attach after the SCSI backing disk exists.
                q.qmp(self.qmp, 'qom-set', {'path': '/machine/peripheral/uas', 'property': 'attached', 'value': True})
        self.note('fixture disks hot-plugged after the SeaBIOS handoff')
        for _ in range(10):
            usb = q.hmp(self.qmp, 'info usb', timeout=10)
            topology = usb_topology(usb, specs)
            if all(item['ok'] for item in topology):
                break
            time.sleep(1)
        (logs / 'usb-gui.txt').write_text(usb, encoding='utf-8')
        (logs / 'qtree-gui.txt').write_text(q.hmp(self.qmp, 'info qtree', timeout=15), encoding='utf-8')
        result['usb_topology'] = topology
        result['topology_ok'] = all(t['ok'] for t in topology)

    def detach_first(self, result, tick, t0):
        """Leg D: (the detach screenshot is already taken) unplug the first disk,
        poll QEMU every 50 ms until it no longer lists it, and press F11 at once.
        Host times (s since the GUI boot) and the guest tick of the SHOT are
        recorded; the verdict bounds the host receipt times of DISPATCH and
        ANSWER2 from del_host_s, one clock, an upper bound."""
        ident = devices(stage.disks(self.a.leg)[0], 0)[0]['id']
        started = time.monotonic()
        q.qmp(self.qmp, 'device_del', {'id': ident})
        gone_at = None
        while time.monotonic() - started < 15:
            members = q.qmp(self.qmp, 'qom-list', {'path': '/machine/peripheral'})
            if not any(m.get('name') == ident for m in members):
                gone_at = time.monotonic()
                break
            time.sleep(0.05)
        f11_at = None
        if gone_at is not None:
            f11_at = time.monotonic()
            q.send_chord(self.qmp, 'f11')
        result['detach'] = dict(id=ident, shot_tick=tick, done=gone_at is not None,
                                del_host_s=started - t0,
                                gone_host_s=gone_at - t0 if gone_at is not None else None,
                                f11_host_s=f11_at - t0 if f11_at is not None else None)
        self.note(f'leg D: {ident} unplugged ({gone_at is not None}), F11 sent')
        return f11_at is not None

    def unplug_s1(self, result, tick, t0):
        """Leg E: unplug S1, wait until QEMU no longer lists it, F11."""
        started = time.monotonic()
        q.qmp(self.qmp, 'device_del', {'id': 's1'})
        gone = None
        while time.monotonic() - started < 15:
            if not any(m.get('name') == 's1' for m in q.qmp(self.qmp, 'qom-list', {'path': '/machine/peripheral'})):
                gone = time.monotonic()
                break
            time.sleep(0.05)
        if gone is not None:
            q.send_chord(self.qmp, 'f11')
        result['unplug'] = dict(shot_tick=tick, done=gone is not None, del_host_s=round(started - t0, 3),
                                gone_host_s=round(gone - t0, 3) if gone else None)
        return gone is not None

    def plug_all(self, result, tick, t0):
        """Re-add S1, S2, S3 in shake3 ENSURE order and acknowledge immediately."""
        started = time.monotonic()
        fixtures = [*stage.disks(self.a.leg), *stage.LATER[self.a.leg]]
        arrivals = ['s1', *stage.LATER[self.a.leg]]
        added = []
        for disk in arrivals:
            for dev in devices(disk, fixtures.index(disk), late_cli=True):
                q.qmp(self.qmp, 'device_add', dev)
            added.append(disk)
        done = time.monotonic()
        q.send_chord(self.qmp, 'f11')
        # Read the topology after F11 so the guest need not wait for this query.
        usb = q.hmp(self.qmp, 'info usb', timeout=10)
        result['plug'] = dict(shot_tick=tick, done=True, order=added, first_host_s=started - t0,
                              last_host_s=done - t0, topology=usb_topology(usb, E_PORT))
        return True

    def screenshot(self, name, tick, result):
        index = len(result['screenshots']) + 1
        file = f'{index:02d}-{name}'
        self.shot(file)
        result['screenshots'][name] = q.sha256_file(Path(self.shots, file + '.png'))
        result['screenshot_ticks'][name] = tick

    def freeze(self, episode, wait):
        """Take live evidence while the reader still sees silence."""
        try:
            episode['hmp_status'] = q.hmp(self.qmp, 'info status', timeout=8).strip()
        except Exception as exc:  # noqa: BLE001 - recorded as evidence
            episode['hmp_status'] = f'HMP did not answer: {exc}'
        prefix = f'stall-{episode["number"]:02d}'
        blue = 0
        for i in range(2):
            if not wait(0):
                break
            name = f'{prefix}-{i}'
            try:
                screen = self.shot(name)
                path = Path(self.shots, name + '.png')
                episode['forensics'].append(path.relative_to(self.dir).as_posix())
                if wait(0):
                    blue += bool(e0.screens.blue_message(screen))
            except Exception as exc:  # noqa: BLE001 - continue gathering evidence
                episode.setdefault('forensics_errors', []).append(f'{name}: {exc}')
            if i == 0 and not wait(5):
                break
        episode['modal_screens'] = blue
        samples, text = [], []
        for i in range(8):
            if not wait(0):
                break
            try:
                regs = q.hmp(self.qmp, 'info registers', timeout=8)
            except Exception as exc:  # noqa: BLE001 - incomplete samples cannot prove FREEZE
                episode.setdefault('forensics_errors', []).append(f'registers: {exc}')
                break
            text.append(f'--- sample {i}\n{regs}')
            if not wait(0):
                break
            fields = stall_capture.registers(regs)
            if all(name in fields for name in ('eip', 'cpl', 'hlt')):
                samples.append({name: fields[name] for name in ('eip', 'cpl', 'hlt')})
            if i < 7 and not wait(0.5):
                break
        path = Path(self.dir, f'{prefix}-regs.txt')
        path.write_text('\n'.join(text), encoding='utf-8')
        episode['forensics'].append(path.name)
        episode['register_samples'] = samples
        if blue == 2:
            episode['classification'] = 'MODAL-ERROR'
        elif verdict.freeze(episode):
            episode['classification'] = 'FREEZE'

    def capture_stall(self, proc, stream, result, gap, cutoff, t0, timeline, tag, *, boot_end=None):
        """Record the gap and return the first resumed receipt within the watch."""
        episodes = result['stall_forensics']['episodes']
        detected = gap.start + STALL_S if gap.host else gap.resumed
        deadline = detected + RECOVERY_S
        episode = dict(number=len(episodes) + 1, boot=tag, leg=self.a.leg,
                       step=result['markers'][-1] if result['markers'] else None,
                       source='host-receipt' if gap.host else 'guest-heartbeat',
                       detected_host_s=round(detected - t0, 3),
                       duration_s=round(cutoff - gap.start, 3), classification='UNKNOWN',
                       forensics=[timeline.name], recovered=False, recovered_after_s=None)
        if gap.guest_ms >= FAIL_MS:
            episode['guest_gap_ms'] = gap.guest_ms
        if not gap.host:
            episode['duration_s'] = gap.guest_ms / 1000
        episodes.append(episode)
        result['heartbeat_liveness_ok'] = False
        resumed = gap.resumed

        def wait(seconds):
            nonlocal resumed, cutoff
            until = time.monotonic() + seconds
            while True:
                exited = proc.poll() is not None
                if exited:
                    stream.reader.close()
                resumed, cutoff = stream.recovery()
                if resumed is not None or exited or cutoff >= deadline:
                    return False
                remaining = until - time.monotonic()
                if remaining <= 0:
                    return True
                time.sleep(min(0.2, remaining))

        if resumed is None and wait(0):
            try:
                self.freeze(episode, wait)
            except (OSError, RuntimeError, q.QmpError) as exc:
                episode.setdefault('forensics_errors', []).append(str(exc))
            if episode['classification'] in ('FREEZE', 'UNKNOWN') and wait(0):
                try:
                    folder = Path(self.dir)
                    stall_capture.collect(
                        episode, folder, folder, lambda line, end: q.hmp_bounded(self.qmp, line, end),
                        clock=time.monotonic, wait=wait, deadline=deadline, origin=t0)
                except Exception as exc:  # supplemental evidence cannot replace the original outcome
                    episode.setdefault('forensics_errors', []).append(f'extra capture: {type(exc).__name__}')
            while wait(0.2):
                pass
        if gap.host:
            best_end = resumed if resumed is not None else min(cutoff, deadline)
            if boot_end is not None:
                best_end = min(best_end, boot_end)
            episode['duration_s'] = round(best_end - gap.start, 3)
        folder = Path(self.dir)
        recovered = resumed is not None and resumed <= deadline
        stall_capture.helper_clock(episode, timeline, folder, folder,
                                   gap_start_s=gap.start - t0, resumed=recovered)
        if recovered:
            episode.update(recovered=True, recovered_after_s=round(resumed - detected, 3))
            return resumed
        result['capture_issue'] = f'helper stream silent for {episode["duration_s"]} s ({episode["classification"]})'
        return None

    def capture(self, result, logs):
        if self.capture_gui_boot(result, logs, 'gui'):
            self.note('hardware wizard restart confirmed; restarting the GUI boot once')
            self.capture_gui_boot(result, logs, 'gui-retry')

    def capture_gui_boot(self, result, logs, tag):
        bios = Path(self.dir, f'bios-{tag}.log')
        serial = Path(self.dir, f'serial-{tag}.log')
        debug = Path(self.dir, f'debugcon-{tag}.log')
        timed = Path(self.dir, f'helper-{tag}.timed.tsv')
        markers, raw, host_s = [], [], []
        episodes = result.setdefault('stall_forensics', {'episodes': []})['episodes']
        episode_count = len(episodes)
        result.update(markers=markers, marker_host_s=host_s, screenshots={}, screenshot_ticks={},
                      rendezvous=[], heartbeat_liveness_ok=False,
                      helper_timeline=timed.name)
        held = stage.LEGS[self.a.leg][3]
        t0 = time.monotonic()
        reader = helper_stream.Reader(serial, debug, timed, t0)
        stream = helper_stream.Dispatch(reader)
        reader.start()
        handoff = proc = shutdown = None
        attached = poweroff = f12_sent = terminal_stall = False
        reset_confirmed = False
        reset_at = None
        exited_before_poweroff = False
        peer_close = None
        gui_deadline = t0 + GUI_LIMIT
        next_wizard_poll = t0
        wizard = rig.GuiWizard98(self.qmp, self.layout, self.shots, self.note, tag, leg=self.a.leg)
        settle = (SettleCapture(result, Path(self.dir), tag, self.qmp, t0)
                  if self.a.leg in stage.UPGRADE else None)

        def handle(receipt, *, live=True):
            nonlocal poweroff, f12_sent
            at, line, driver = receipt
            if settle is not None:
                settle.receipt(at, line, driver)
            if driver:
                if RENDEZVOUS in line:
                    line = line.strip()
                    point, number = rendezvous_value(line)
                    result['rendezvous'].append(dict(host_s=at - t0, line=line, point=point, count=number))
                    if live and held and not f12_sent and point == 1:
                        f12_sent = True
                        q.send_chord(self.qmp, 'f12')
                        self.note('rendezvous reached on E9; F12 sent')
                return
            raw.append(line)
            if line.startswith(MARK):
                row = line[len(MARK):]
                markers.append(row)
                host_s.append(at - t0)
                shot = re.fullmatch(r'SHOT (\d+) (\S+)', row)
                if live and shot:
                    tick, name = int(shot[1]), shot[2]
                    self.screenshot(name, tick, result)
                    if name == 'detach':
                        if not self.detach_first(result, tick, t0):
                            result['capture_issue'] = 'leg D: QEMU still lists the first disk'
                    elif name == 'unplug-s1':
                        if not self.unplug_s1(result, tick, t0):
                            result['capture_issue'] = 'leg E: QEMU still lists S1'
                    elif name == 'plug-all':
                        self.plug_all(result, tick, t0)
                    else:
                        q.send_chord(self.qmp, 'f11')
                cli_shot = re.fullmatch(r'CLI_SHOT([12]) (\d+) sample=(\d+)', row)
                if live and cli_shot and self.a.leg in stage.DISK_CLI:
                    n, tick, sample = map(int, cli_shot.groups())
                    path = Path(self.shots, f'{tag}-cli{n}-poll-{sample:02d}.png')
                    image = optional_screen(self.qmp, path)
                    result.setdefault('cli_poll_screens', []).append(
                        dict(child=n, tick=tick, sample=sample, host_s=round(time.monotonic() - t0, 3), **image))
            elif line == 'E0 POWEROFF':
                poweroff = True

        def active():
            return not (poweroff or terminal_stall)

        def on_gap(gap, cutoff):
            nonlocal gui_deadline, terminal_stall
            started = time.monotonic()
            resumed = self.capture_stall(proc, stream, result, gap, cutoff, t0, timed, tag, boot_end=reset_at)
            gui_deadline += time.monotonic() - started
            terminal_stall = resumed is None
            return resumed

        def on_peer_close(detail):
            nonlocal peer_close
            # Capture the prompt state in the reader, even if the runner joins after Yes.
            peer_close = detail, wizard.restart_requested

        def shutdown_problem(detail):
            result.setdefault('gui_shutdown_problem', detail)

        def join_shutdown():
            if not shutdown.join(timeout=SHUTDOWN_JOIN):
                shutdown_problem(f'QMP shutdown listener timed out after {SHUTDOWN_JOIN} s on {tag}')
            elif shutdown.error:
                shutdown_problem(f'QMP shutdown listener failed on {tag}: {shutdown.error}')
            return not result.get('gui_shutdown_problem')

        def confirm_shutdown(code, expected_reason):
            reason = shutdown.reason
            if expected_reason == 'guest-reset' and peer_close and not peer_close[1]:
                shutdown_problem(f'{tag}: QMP disconnected before the restart answer: {peer_close[0]}')
            elif code != 0:
                detail = f'{tag}: QEMU exited with code {code} during {expected_reason}'
                shutdown_problem(f'{detail} ({peer_close[0]})' if peer_close else detail)
            elif reason != expected_reason and (reason is not None or peer_close is None):
                shutdown_problem(f'{tag}: expected {expected_reason}, got {reason or "no QMP shutdown event"}')
            return not result.get('gui_shutdown_problem')

        try:
            proc = self.start(tag)
            try:
                shutdown = q.ShutdownEvents(self.qmp + 2, on_peer_close=on_peer_close)
            except (OSError, ValueError, q.QmpError) as exc:
                result['gui_shutdown_problem'] = f'QMP shutdown listener could not start on {tag}: {exc}'
                return False
            while stream.advance(handle, on_gap, active=active, allow_open=proc.poll() is None):
                now = time.monotonic()
                if poweroff:
                    self.wait_off(proc, seconds=305)
                    break
                if proc.poll() is not None:
                    if stream.last_at is None:
                        if join_shutdown():
                            if peer_close:
                                shutdown_problem(f'{tag}: QMP disconnected before helper startup: {peer_close[0]}')
                                break
                            detail = f' with {wizard.pending} pending' if wizard.pending else ''
                            raise rig.GuiWizardError(f'QEMU exited before helper startup{detail}')
                        break
                    exited_before_poweroff = True
                    break
                if handoff is None and bios.is_file() and BIOS_HANDOFF in bios.read_bytes():
                    handoff = now
                if handoff is not None and not attached and now - handoff >= ATTACH_DELAY:
                    self.attach(result, logs)
                    attached = True
                if stream.last_at is None and now - t0 > HELPER_FIRST:
                    if wizard.pending:
                        raise rig.GuiWizardError(f'{wizard.pending} still pending at the helper startup deadline')
                    result['capture_issue'] = f'no helper record in {HELPER_FIRST} s'
                    break
                if (stream.last_at is None or wizard.pending) and now >= next_wizard_poll:
                    try:
                        wizard.poll(now, allow_restart=tag == 'gui')
                    except (OSError, ValueError, q.QmpError) as exc:
                        # QEMU may close the keyboard monitor as it handles Yes.
                        if not wizard.restart_requested:
                            raise rig.GuiWizardError(f'{wizard.pending or "hardware wizard"}: {exc}') from exc
                    if wizard.restart_requested:
                        deadline = wizard.restart_sent_at + WIZARD_RESTART
                        problem = f'hardware wizard restart did not finish within {WIZARD_RESTART} s of Yes'
                        try:
                            code = proc.wait(timeout=max(0, deadline - time.monotonic()))
                        except subprocess.TimeoutExpired as exc:
                            raise rig.GuiWizardError(problem) from exc
                        reset_at = time.monotonic()
                        if reset_at > deadline:
                            raise rig.GuiWizardError(problem)
                        if not join_shutdown() or not confirm_shutdown(code, 'guest-reset'):
                            break
                        result['gui_wizard_restart'] = 'guest-reset'
                        reset_confirmed = True
                        break
                    next_wizard_poll = time.monotonic() + WIZARD_POLL
                if now > gui_deadline:
                    result['capture_issue'] = f'gui boot passed {GUI_LIMIT} s'
                    break
                if settle is not None:
                    try:
                        settle.poll(now, gui_deadline)
                    except OSError as exc:
                        errors = result.setdefault('gui_settle_errors', [])
                        if type(exc).__name__ not in errors:
                            errors.append(type(exc).__name__)
                time.sleep(0.2)
        except rig.GuiWizardError as exc:
            self.note(f'GUI hardware wizard: {exc}')
            result['gui_wizard_problem'] = str(exc)
            if wizard.evidence:
                result['gui_wizard_screen'] = wizard.evidence
        finally:
            original_error = sys.exc_info()[1]
            if settle is not None:
                settle.cancel.set()
            boot_liveness_ok = False
            exit_code = proc.poll() if proc is not None else None
            final_shutdown = shutdown is not None and (poweroff or exited_before_poweroff)
            final_joined = False
            try:
                try:
                    if final_shutdown and exit_code is not None:
                        final_joined = join_shutdown()
                    if proc is not None and proc.poll() is None:
                        self.shot(tag + '-end')
                except Exception as exc:  # noqa: BLE001 - recorded, cleanup goes on
                    self.note(f'end evidence not read: {exc}')
                finally:
                    close_before_cleanup = peer_close
                    try:
                        if proc is not None:
                            q.stop_qemu(proc, self.qmp)
                    finally:
                        if shutdown is not None:
                            try:
                                if not shutdown.close(timeout=SHUTDOWN_JOIN):
                                    result.setdefault('gui_shutdown_problem',
                                                      f'QMP shutdown listener did not close on {tag}')
                                if shutdown.error:
                                    shutdown_problem(f'QMP shutdown listener failed on {tag}: {shutdown.error}')
                            except Exception as exc:
                                result.setdefault('gui_shutdown_problem',
                                                  f'QMP shutdown listener teardown failed on {tag}: {exc}')
                            result['shutdown_reason'] = shutdown.reason
            finally:
                try:
                    reader.close()
                except RuntimeError as exc:
                    result['helper_cleanup_error'] = str(exc)
                    if original_error is None:
                        raise
            try:
                # Process the EOF tail once, without issuing guest actions during cleanup.
                tail = lambda row: handle(row, live=False)
                if not stream.advance(tail, on_gap, active=active, allow_open=False):
                    stream.advance(tail, on_gap, active=active, allow_open=False)
                if final_shutdown and poweroff:
                    result['powered_off'] = final_joined and confirm_shutdown(exit_code, 'guest-shutdown')
                elif exited_before_poweroff:
                    result['capture_issue'] = 'QEMU exited before the helper powered off'
                if close_before_cleanup and reset_at is None and not (poweroff and final_joined):
                    shutdown_problem(f'{tag}: unexpected QMP disconnect: {close_before_cleanup[0]}')
                # A helper may start while waiting for the requested reset.
                # Measure a terminal gap through VM exit, before the retry.
                if (reset_at is not None and active() and stream.last_at is not None
                        and reset_at - stream.last_at >= STALL_S):
                    on_gap(helper_stream.Gap(stream.last_at, None), reset_at)
            except RuntimeError as exc:
                if original_error is None:
                    raise
                result['helper_cleanup_error'] = str(exc)
            else:
                boot_liveness_ok = (original_error is None and len(stream.heartbeats) >= 2
                                    and len(episodes) == episode_count)
                result['heartbeat_liveness_ok'] = boot_liveness_ok and not episodes
            finally:
                if settle is not None:
                    try:
                        settle.close()
                    except OSError as exc:
                        result.setdefault('gui_settle_errors', []).append(type(exc).__name__)
                result['helper_lines'] = len(raw)
                result['receipt_max_gap_s'] = stream.max_gap
                result['heartbeat'] = heartbeat_gaps(stream.heartbeats)
                result['heartbeat_ok'] = result['heartbeat_liveness_ok']
                result['hold_trace_ok'] = bool(held and any(r['point'] == 1 for r in result['rendezvous']))
                serial_records = q.serial_lines(serial, prefix='')
                script_error = verdict.guest_script_error(raw) or verdict.guest_script_error(serial_records)
                if script_error:
                    result.setdefault('guest_script_error', script_error)
                result['helper_records'] = [l for l in raw if not helper_stream.HEARTBEAT.fullmatch(l)][-600:]
                if wizard.restart_requested:
                    result['gui_pre_reset'] = dict(
                        boot=tag, serial_log=serial.name, serial_records=serial_records,
                        debugcon_log=debug.name, helper_timeline=timed.name, helper_lines=len(raw),
                        heartbeat=result['heartbeat'], receipt_max_gap_s=stream.max_gap,
                        heartbeat_liveness_ok=boot_liveness_ok,
                        exit_host_s=None if reset_at is None else round(reset_at - t0, 3),
                        restart_screen=wizard.evidence, shutdown_reason=result.get('shutdown_reason'))
        return reset_confirmed and not result.get('gui_shutdown_problem')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--leg', required=True, choices=tuple(stage.LEGS))
    for key in ('package', 'base', 'cdrom', 'qemu', 'work'):
        parser.add_argument('--' + key, required=True)
    parser.add_argument('--port', required=True, type=int)
    a = parser.parse_args()
    if not 5900 <= a.port <= 65516:
        parser.error('--port must leave room for QMP, VNC and the event QMP')
    work = Path(a.work).resolve()
    work.mkdir(parents=True)
    logs = work / 'logs'
    disk, row, operation, held, upgrade, responsive = stage.LEGS[a.leg]
    result = dict(leg=a.leg, transport=disk, target=row, operation=operation, held=held,
                  upgrade=upgrade, responsiveness=responsive, model=stage.model(a.leg),
                  serial=stage.SERIAL[disk], package=str(Path(a.package).resolve()),
                  run_id=uuid.uuid4().hex[:12], stall_forensics={'episodes': []}, heartbeat_liveness_ok=False)
    if a.leg in stage.SECOND:
        disk2, row2 = stage.SECOND[a.leg]
        result.update(transport2=disk2, target2=row2, serial2=stage.SERIAL[disk2])
    reading = None
    try:
        logs.mkdir()
        pin_file = stage.package_pin_path(a.leg)
        result['package_pin'] = stage.read_package_pin(pin_file)
        base_sha = stage.BASE_SHA256
        if upgrade:
            seed = json.loads((HERE / 'upgrade/seed-reference.json').read_text(encoding='ascii'))
            base_sha = seed['base_sha256']
        for name, path, wanted in (('base', a.base, base_sha), ('cdrom', a.cdrom, stage.CD_SHA256)):
            result[name + '_sha256'] = q.sha256_file(path)
            if result[name + '_sha256'] != wanted:
                raise RuntimeError(f'{name} SHA-256 differs from the pin')
        root, digests, kind, _ = stage.payload(Path(a.package), work, HERE, pin_file)
        result.update(sha256=digests, flavour=kind)
        if held and kind != 'qemu':
            raise RuntimeError('held leg needs the QEMU-flavour rdcuxhci.sys (RdcUsbQemuInject)')
        a.system = a.guest = '98se'
        a.mode, a.layout, a.wizard, a.wizard_probe = 'one', None, None, None
        a.installer = 'RDCUINST.EXE'
        reading = Reading(a)
        Path(reading.dir).mkdir()
        if upgrade:
            try:
                result['install'] = reading.prepare_upgrade(root, result)
            except (OSError, ValueError, RuntimeError) as exc:
                result['install'] = {'problem': f'xHCI98 upgrade boot failed ({type(exc).__name__})'}
                raise
        else:
            install_log = Path(reading.dir, 'serial-install.log')
            try:
                reading.prepare(root, {}, rig.installer_switches('98se', 'one', '/allclass'))
                reading.setup_boot()
                reading.measured_boot()
            except rig.InstallPoweroffTimeout:
                result['install'] = verdict.install_receipt(install_log)
                result['install_shutdown'] = {'eip_samples': reading.poweroff_eip_samples}
            except (Exception, KeyboardInterrupt):
                result['install'] = verdict.install_receipt(install_log, boot_failed=True)
                raise
            else:
                result['install'] = verdict.install_receipt(install_log)
        if (not verdict.install_problem(result['install']) and not result.get('upgrade_failure')
                and not result.get('install_shutdown')):
            result['phase'] = reading.stage_gui(result['run_id'])
            reading.capture(result, logs)
    except (OSError, RuntimeError, ValueError, zipfile.BadZipFile, q.QmpError) as exc:
        result['error'] = f'{type(exc).__name__}: {exc}'
    except (Exception, KeyboardInterrupt) as exc:
        result['error'] = f'{type(exc).__name__}: {exc}'
    finally:
        try:
            if reading:
                result['events'] = reading.events
            if upgrade:
                verdict.record_upgrade_tree(result)
            verdict.record_cli_outputs(result)
            verdict.record_gui_diagnostics(result)
            result['verdict'], result['reason'] = verdict.evaluate(result)
            result['hold_verdict'] = verdict.hold_status(result)
        except (Exception, KeyboardInterrupt) as exc:
            result['verdict'] = 'FAIL'
            result['reason'] = f'result evaluation failed: {type(exc).__name__}: {exc}'
            result['heartbeat_liveness_ok'] = False
        finally:
            (work / 'result.json').write_text(json.dumps(result, indent=2) + '\n', encoding='ascii')
    if result['verdict'] == 'RIG':
        detail = result['reason'].removeprefix('RIG: ')
        print(f'RIG: {detail} ({a.leg})', flush=True)
        return RIG_EXIT
    print(f'{a.leg} {result["verdict"]} {result["reason"]}', flush=True)
    return 0 if result['verdict'] == 'PASS' else 4


if __name__ == '__main__':
    raise SystemExit(main())
