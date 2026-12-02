"""Run the pinned x98upg 98 SE source and present-disk upgrade recipe."""
import argparse
from hashlib import file_digest, sha256
import importlib.util
import json
from pathlib import Path
import shutil
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from rig import qemuguest as monitor, stall_capture

# The runner resolves its source relative to the kit, regardless of its name.
BUNDLED_KIT = Path('upgrade/x98upg')
SOURCE = HERE / BUNDLED_KIT / 'stage'
X98_RIG = 'rig/tests/guests/upgrade/x98'
# The local x98upg stage has newer OCR files. Ship the exact runner-pin versions.
GUARD_DIR = Path('upgrade/ocr')
GUARD_FILES = {f'{X98_RIG}/{name}': GUARD_DIR / name
               for name in ('keyguard.py', 'screen_ocr.ps1')}


def digest(path):
    with path.open('rb') as stream:
        return file_digest(stream, 'sha256').hexdigest()


def checked_runner_inputs(stage, *, source_kit=None, guard_only=False):
    if source_kit is None:
        source_kit = stage / BUNDLED_KIT
    manifest = source_kit / 'BOX3-STAGE-SHA256.json'
    if not manifest.is_file():
        raise ValueError(f'x98upg source kit manifest missing: {manifest}')
    pinned = json.loads((stage / 'upgrade/runner-pin.json').read_text(encoding='ascii'))
    live = json.loads(manifest.read_text(encoding='ascii'))
    names = GUARD_FILES if guard_only else dict.fromkeys((*GUARD_FILES, *pinned))
    for name in names:
        expected = pinned.get(name)
        source = stage / GUARD_FILES[name] if name in GUARD_FILES else source_kit / 'stage' / name
        if not expected or live['stage'].get(name) != expected or digest(source) != expected:
            raise ValueError(f'x98upg input differs from the pin: {name}')
    return pinned, live['bases']


def checked_inputs(base):
    pinned, bases = checked_runner_inputs(HERE)
    seed = json.loads((HERE / 'upgrade/seed-reference.json').read_text(encoding='ascii'))
    if (bases.get('win98-clean.qcow2') != seed['base_sha256']
            or digest(base) != seed['base_sha256']
            or digest(HERE / 'upgrade/98se.qcow2') != seed['seed_sha256']):
        raise ValueError('98 SE source base or seed differs from its receipt')
    if pinned['tool/probe86.exe'] != seed['probe_sha256']:
        raise ValueError('X98BOOT differs from the source seed receipt')
    return len(pinned)


def uas_hashes(x98, reading, name):
    written = x98.fat_root(reading.work / 'uas.img').get(name)
    readback = reading.artifacts.get(name)
    return {key: sha256(data).hexdigest() if data is not None else None
            for key, data in (('written', written), ('readback', readback))}


def upgrade_reading(x98):
    """Extend the pinned source runner's live watch without changing its verdict."""
    class Reading(x98.Reading):
        def capture_stall(self, tag, stream, proc, gap, started, timed):
            self.stall_watch = stream, proc, gap[0], started
            try:
                episode = super().capture_stall(tag, stream, proc, gap, started, timed)
                episode.setdefault('number', len(self.result['stall_forensics']['episodes']))
                stall_capture.helper_clock(episode, timed, self.logs, self.work,
                                           gap_start_s=gap[0] - started, resumed=episode['recovered'])
                return episode
            finally:
                self.stall_watch = None

        def diagnose_stall(self, tag):
            details = super().diagnose_stall(tag)
            if details['kind'] == 'MODAL-ERROR':
                return details
            episodes = self.result['stall_forensics']['episodes']
            episode = episodes[-1]
            episode['number'] = len(episodes)
            stream, proc, last_at, started = self.stall_watch
            deadline = last_at + (300 if self.nine else x98.STALL_S)

            def wait(seconds):
                end = min(deadline, time.monotonic() + seconds)
                while proc.poll() is None and stream.resume_at() is None:
                    now = time.monotonic()
                    if now >= end:
                        return now < deadline
                    time.sleep(min(0.2, end - now))
                return False

            if wait(0):
                try:
                    stall_capture.collect(
                        episode, self.logs, self.work,
                        lambda line, end: monitor.hmp_bounded(self.qmp, line, end),
                        clock=time.monotonic, wait=wait, deadline=deadline, origin=started)
                except Exception as exc:  # preserve the pinned runner's classification and recovery
                    episode.setdefault('forensics_errors', []).append(f'extra capture: {type(exc).__name__}')
            return details

    return Reading


def read_source(a, x98, reading):
    reading.prepare()
    reading.boot('pnp9x', ['sleep 65', f'say screen {reading.token}-pnp9x', 'sleep 5'], storage=False)
    reading.install_x98()
    reading.boot('prime', ['sleep 75', *reading.snapshot('P0'), *reading.rw('P0')])
    if reading.status('prime', 'P0TREE.TXT') == 0:
        reading.result['tree_reads'] = ['P0TREE.TXT']
    checks = x98.gate_checks(reading.result, reading.text)
    source_hashes = uas_hashes(x98, reading, 'P0U.BIN')
    challenge = digest(reading.challenge)
    source_uas_rw = all(value == challenge for value in source_hashes.values())
    source_live = all(checks[k]['status'] == 'PASS' for k in ('x98-install', 'x98-before'))
    receipt = {'source_live_xhciuas': source_live, 'source_uas_rw': source_uas_rw,
               'challenge_sha256': challenge, 'source_uas_sha256': source_hashes, 'source_checks': {
        key: checks[key] for key in ('x98-install', 'x98-before')}}
    if not source_live or not source_uas_rw:
        receipt['problem'] = ('xHCI98 source boot did not prove a live xhciuas disk' if not source_live
                              else 'xHCI98 source boot did not prove live UAS read/write')
        return receipt
    if not reading.result['heartbeat_liveness_ok']:
        receipt['problem'] = 'xHCI98 source boot liveness failed'
        return receipt
    reading.x98_dir = x98.gate_x98_install_dir(reading.text('P0REG.TXT')) or reading.x98_dir
    command = f"{x98.setup_front('98se')} {x98.setup_args('present', '98se')}"
    reading.boot('setup', ['sleep 75', 'cwd PKG', f'say setup-start {reading.token}-setup',
                           f'exec SETUP.TXT {command}', 'log SETUP.LOG', 'sleep 20',
                           *reading.snapshot('S1')])
    code = reading.status('setup', 'SETUP.TXT')
    log = reading.text('SETUP.LOG')
    receipt.update(setup_exit=code, setup_log=bool(log))
    if code != 3 or 'upgrade: changed' not in log.lower() or 'put back' in log.lower():
        return receipt
    missing_logs = []
    rolled_back = False
    for number in range(1, 6):
        tag = f'F{number}'
        reading.boot(tag, ['sleep 80', *reading.snapshot(tag), f'log {tag}SETUP.LOG'])
        trigger = x98.gate_trigger(reading.text(tag + 'REG.TXT'))
        name = tag + 'SETUP.LOG'
        log = reading.text(name)
        if not log.strip():
            missing_logs.append(name)
        rolled_back |= 'put back' in log.lower()
        receipt.update(finish_boot=tag, finish_trigger=trigger)
        if trigger is not True:
            break
    receipt['finish_rolled_back'] = rolled_back if rolled_back or not missing_logs else None
    if missing_logs:
        receipt['problem'] = 'xHCI98 finish logs missing or empty: ' + ', '.join(missing_logs)
        if rolled_back:
            receipt['problem'] += '. Another finish log records a rollback'
        return receipt
    if trigger is False and receipt['finish_rolled_back'] is False:
        reading.boot('final', ['sleep 75', *reading.snapshot('A1'), 'rw UAS A1'])
        if reading.status('final', 'A1TREE.TXT') == 0:
            reading.result.setdefault('tree_reads', []).append('A1TREE.TXT')
        trace = reading.logs / 'final-uas.log'
        if trace.is_file():
            with trace.open(errors='replace') as stream:
                reading.result['uas_trace'] = next((line for line in stream if 'usb_uas_command ' in line), None)
        receipt['after_uas_bound'] = x98.gate_checks(reading.result, reading.text)['uas-bound']
        receipt['after_uas_sha256'] = uas_hashes(x98, reading, 'A1U.BIN')
    if not reading.result['heartbeat_liveness_ok']:
        receipt['problem'] = 'xHCI98 upgrade boot liveness failed'
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base', required=True, type=Path)
    parser.add_argument('--check', action='store_true')
    for name in ('work', 'package', 'cd'):
        parser.add_argument('--' + name, type=Path)
    parser.add_argument('--qemu')
    parser.add_argument('--port', type=int)
    a = parser.parse_args()
    count = checked_inputs(a.base)
    sys.path.insert(0, str(HERE / GUARD_DIR))
    spec = importlib.util.spec_from_file_location('x98upg_run_leg', SOURCE / X98_RIG / 'run_leg.py')
    x98 = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(x98)

    if a.check:
        print(f'x98upg runner imports, {count} pinned inputs verified, seed and backing base match')
        return 0
    if not all((a.work, a.package, a.cd, a.qemu, a.port)):
        parser.error('source boot needs --work, --package, --cd, --qemu and --port')
    a.leg = '98se-present'
    a.seed = HERE / 'upgrade/98se.qcow2'
    a.x98 = SOURCE / 'x98'
    a.probe = SOURCE / 'tool/probe86.exe'
    a.tree = SOURCE / 'E0CM.EXE'
    a.fixtures = SOURCE / 'fixtures'
    a.work.mkdir()
    # x98upg expects the seed receipt next to its private seed copy.
    shutil.copyfile(a.seed, a.work / '98se.qcow2')
    shutil.copyfile(HERE / 'upgrade/seed-reference.json', a.work / '98se.json')
    a.seed = a.work / '98se.qcow2'
    leg_spec = json.loads((SOURCE / X98_RIG / 'legs.json').read_text(encoding='ascii'))[a.leg]
    reading = upgrade_reading(x98)(a, leg_spec)
    try:
        receipt = read_source(a, x98, reading)
    except (OSError, ValueError, RuntimeError, x98.q.QmpError) as exc:
        receipt = {'problem': f'xHCI98 source or upgrade boot failed ({type(exc).__name__})'}
        reading.note(str(exc))
    receipt['stall_forensics'] = reading.result['stall_forensics']
    (a.work / 'treefreeze-source.json').write_text(json.dumps(receipt, indent=2) + '\n', encoding='ascii')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
