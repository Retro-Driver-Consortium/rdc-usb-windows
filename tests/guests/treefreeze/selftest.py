"""Host self-tests of the treefreeze rig's verdict, staging and runner logic.

  python -I -B -Werror selftest.py

Replays every archived treeeject 98 SE result: none may PASS, the rc 92 ones
must read "helper read failure / no answer". Synthetic transcripts in the
round-4 GUIEJ format check each review finding (rounds 1-3): explicit pins
and hashes tied to their sources in this run, the window owner's image, the
job identity in ATTACH/BEGIN, one terminal run, the contiguous confirmation
naming the drive in its heading with non-blank members, the live Action
popup rechecked at dispatch, the independent hold status bound to the stop,
numbered probes with an in-interval answer, fresh target-specific
descriptors, receipt-gap liveness, staging pins, and leg D's timing, node and
race evidence. Does not launch QEMU or submit guest jobs.
"""
import base64
import copy
from contextlib import ExitStack
import hashlib
import io
import itertools
import importlib.util
import json
import os
from pathlib import Path
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
from threading import Condition, Event, Thread
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch
import zipfile
import zlib

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import run_treefreeze  # noqa: E402
import helper_stream  # noqa: E402
import stage  # noqa: E402
import upgrade_source  # noqa: E402
import verdict  # noqa: E402
from rig import stall_capture  # noqa: E402
import tree_wizard  # noqa: E402

# Retain the historical visual-gate regression tests against their archived
# code. The production wizard is replayed separately against the OCR fixture.
legacy_spec = importlib.util.spec_from_file_location(
    'archived_wizard', HERE / 'archive/round30/run_usbdrv.py')
legacy_wizard = importlib.util.module_from_spec(legacy_spec)
legacy_path = sys.path[:]
try:
    legacy_spec.loader.exec_module(legacy_wizard)
finally:
    sys.path[:] = legacy_path

SYSTEM_TEMP = Path(tempfile.gettempdir()).resolve()


def require_system_temp(event, args):
    if event in ('tempfile.mkdtemp', 'tempfile.mkstemp'):
        target = Path(args[0]).resolve()
        if SYSTEM_TEMP not in target.parents or HERE in target.parents or target == HERE:
            raise AssertionError(f'selftest temporary path outside system temp: {target}')


sys.addaudithook(require_system_temp)

OLD = sorted(Path('E:/rdc-usb-scratch/treeeject').glob('*/box3/*/result.json'))
NAMES = ('package', *stage.PAYLOAD)
PIN = {n: hashlib.sha256(n.encode()).hexdigest() for n in NAMES}
HOST = dict(PIN, **{'guiej.exe': stage.pin(HERE / 'guiej.sha256'), 'e0help.exe': stage.pin()})
SHOT = hashlib.sha256(b'png').hexdigest()
PID = {'bot': '0001', 'uas': '0002', 's1': '0001'}
CHILD = {'bot': 'RDCUMS\\GENDISK\\{s}', 'uas': 'RDCUUAS\\IOSDISK\\{s}', 's1': 'RDCUMS\\GENDISK\\{s}'}
CLASS_SYS = {'bot': 'rdcumsc.sys', 'uas': 'rdcuas.sys', 's1': 'rdcumsc.sys'}
DRV = 'C:\\WINDOWS\\SYSTEM32\\DRIVERS\\'
IOS = 'C:\\WINDOWS\\SYSTEM\\IOSUBSYS\\'
RUN = 'r1a2b3c4d5e6'
XHCI = 'PCI\\VEN_1B36&DEV_000D\\3&1'
TF4_SCREENS = HERE / '../tf-fail/tf4/box3/runs/tf4.treefreeze.a-bot-disk/98se/screens'
TF5_SCREENS = HERE / '../tf-fail/tf5/box3/runs/tf5.treefreeze.a-bot-disk/98se/screens'
TF6_BOX3 = HERE / '../tf-fail/tf6/box3/runs'
TF10_BOT = HERE / '../tf-fail/tf10/box2/runs/tf10.treefreeze.a-bot-device/98se'
TF6_LOCAL = HERE / '../tf-fail/tf10/box2/runs/tf10.treefreeze.e-late-cli/98se'
SHAKE3_SCREENS = HERE / '../../stall120/D/box3/stall120-shake3.stall120.98se-uas/98se/screens'
ROOTHUB = 'USB\\ROOT_HUB30\\4&1'


def write_test_pin(path, digests):
    path.write_text(''.join(f'{digest}  {name}\n' for name, digest in digests.items()), encoding='ascii')


def setUpModule():
    # Tests use independent pin files in system temp, including for leg C.
    stack = ExitStack()
    unittest.addModuleCleanup(stack.close)
    tmp = Path(stack.enter_context(tempfile.TemporaryDirectory()))
    for attr in ('PACKAGE_PIN_FILE', 'PACKAGE_PIN_C_FILE'):
        path = tmp / getattr(stage, attr).name
        write_test_pin(path, PIN)
        stack.enter_context(patch.object(stage, attr, path))


def usb_id(disk):
    return f'USB\\VID_46F4&PID_{PID[disk]}\\{stage.SERIAL[disk]}'


class Transcript:
    def __init__(self):
        self.t = 1000
        self.rows = []
        self.seq = 0

    def add(self, fmt, step=10):
        self.t += step
        self.rows.append(fmt.replace('{t}', str(self.t)))

    def shot(self, name):
        self.add('SHOT {t} ' + name, 50)
        self.add('SHOTACK {t} ' + name, 400)

    def probes(self, kind, until, ms=12, ok=1, usb=None):
        step = 250
        while self.t + step <= until:
            self.seq += 1
            self.add(f'PROBE {kind} {self.seq} {{t}} {ok} {ms} 0', step)
            if usb:
                self.add(f'STOP_PENDING {{t}} seq={self.seq} id={usb}', ms + 4)
                step = 250 - ms - 4

    def probe(self, kind, flag, step=5, ms=3):
        self.seq += 1
        self.add(f'PROBE {kind} {self.seq} {{t}} 1 {ms} {flag}', step)


def ancestry(tr, which):
    tr.add(f'ANCESTRY {{t}} {which} {ROOTHUB}>{XHCI}>ACPI\\PNP0A03\\0>HTREE\\ROOT\\0')


def chain(tr, which, disk):
    usb = usb_id(disk)
    child = CHILD[disk].format(s=stage.SERIAL[disk])
    tr.add(f'USBID {{t}} {which} {usb}')
    tr.add(f'LIVE {{t}} id={usb} | class=USB | driver=USB\\0001 | owner={CLASS_SYS[disk]} | loader=*ntkern | '
           f'parent= | status=0000000A problem=0 | QEMU USB disk')
    tr.add(f'ACTIVE {{t}} role=ntmp id={usb} path={DRV}{CLASS_SYS[disk]}')
    tr.add(f'AHASH {{t}} {PIN[CLASS_SYS[disk]]} {DRV}{CLASS_SYS[disk]}')
    tr.add(f'LIVE {{t}} id={child} | class=DiskDrive | driver=DiskDrive\\0001 | owner= | loader=*IOS | '
           f'parent= | status=0000000A problem=0 | QEMU HARDDISK')
    ancestry(tr, which)
    return child


def stop_block(tr, letter, model, serial, member, held=False, node='', owner='00000C2C', responsive=False,
               pid=4294, disk_port=False):
    tr.add(f'CONFIRMDLG {{t}} hwnd=00000D40 owner={owner} pid={pid} id={node}')
    tr.add(f'CONFIRM_LINE {{t}} 1 Stop {model} ({letter})?')
    tr.add('CONFIRM_LINE {t} 2 ', 0)
    tr.add('CONFIRM_LINE {t} 3 These devices will stop:', 0)
    tr.add(f'CONFIRM_LINE {{t}} 4     {member}', 0)
    if disk_port:
        tr.add('CONFIRM_LINE {t} 5     USB disk (RDC)', 0)
        tr.add(f'CONFIRM_LINE {{t}} 6     {model}', 0)
    else:
        tr.add(f'CONFIRM_LINE {{t}} 5     {model} ({serial})', 0)
    tr.add(f'CONFIRM {{t}} Stop {model} ({letter})?  These devices will stop:     {member}')
    tr.shot('confirm')
    if held:
        tr.add('HOLD_ARM {t} point=1 rc=0 key=System\\CurrentControlSet\\Services\\Class\\USB\\0000', 1500)
    tr.add('ANSWER {t}')
    answer = tr.t
    tr.probe('stop', 2)
    tr.probes('stop', tr.t + 260)
    tr.add('STOP_BEGIN {t}', 5)
    if responsive:
        usb = usb_id('uas')
        tr.add(f'STOP_STARTED {{t}} id={usb}')
        tr.probes('stop', tr.t + (23000 if held else 1600), usb=usb)
        tr.add(f'STOP_COMPLETE {{t}} cr=0000000D status=00000000 problem=0 id={usb}', 30)
    else:
        tr.probes('stop', tr.t + 1600)
    tr.add('RESULT_SEEN {t}', 30)
    tr.add(f'RESULT_LINE {{t}} 1 Windows has stopped {model} ({letter}).')
    tr.add(f'RESULT {{t}} Windows has stopped {model} ({letter}).')
    tr.shot('result')
    if disk_port:
        tr.add('RESULT_CLOSED {t} 1')
        tr.add(f'DRIVE_MAP {{t}} {letter} type=1 mask=0000000F')
    tr.add(f'DRIVE_GONE {{t}} {letter}', 800)
    tr.shot('drive-gone')
    return answer


NODES = 0xFFFFFFFF
# The default broadcast ledger of leg D: (wp, type, mask, flags). DBT_DEVNODES_CHANGED
# (7) carries no header; 0x8004 is DBT_DEVICEREMOVECOMPLETE for a volume (type 2).
LEDGER = [(7, NODES, 0, 0), (0x8004, 2, 1 << 5, 0), (7, NODES, 0, 0), (7, NODES, 0, 0),
          (7, NODES, 0, 0), (7, NODES, 0, 0), (0x8004, 2, 1 << 6, 0)]


def dbt_rows(marks, ledger):
    """DBT rows consistent with the DEVCHANGE marks (tick, any_count): entry k
    is stamped at the last mark whose count is below k."""
    out = []
    for k, (wp, kind, mask, flags) in enumerate(ledger, 1):
        before = [tick for tick, any_count in marks if any_count < k]
        tick = before[-1] if before else marks[0][0] - 5
        out.append(f'DBT {tick} seq={k} wp={wp:04X} type={kind:08X} mask={mask:08X} flags={flags:04X}')
    return out


def second_block(tr, letter, model, serial, member, node, ledger=None, counts=None):
    ledger = LEDGER if ledger is None else ledger
    nodes = lambda n: sum(e[0] == 7 for e in ledger[:n])             # noqa: E731
    removes = lambda n: sum(e[0] == 0x8004 for e in ledger[:n])      # noqa: E731
    counts = counts or dict(before=4, ack=4, dispatch=5, preanswer=6, answer=7, result=7)
    marks = []

    def mark(name, step):
        n = counts[name]
        tr.add(f'DEVCHANGE {{t}} {name} n={nodes(n) + removes(n)} devnodes={nodes(n)} '
               f'removecomplete={removes(n)} any={n}', step)
        marks.append((tr.t, n))

    mark('before', 10)
    tr.add('FIRST_GONE {t} before state=absent cr=0000000D id=' + usb_id('bot'), 0)
    tr.add('SHOT {t} detach', 50)
    tr.add('SHOTACK {t} detach', 900)
    mark('ack', 5)
    tr.add(f'DISPATCH {{t}} after=40 via=del id={node}', 35)
    mark('dispatch', 5)
    mark('preanswer', 300)
    capture = tr.t + 1             # the live dialog is read before the click
    tr.add('ANSWER2 {t}', 100)
    tr.probe('stop', 2)
    mark('answer', 5)
    tr.add('FIRST_GONE {t} answer state=absent cr=0000000D id=' + usb_id('bot'), 5)
    tr.rows.append(f'CONFIRMDLG2 {capture} hwnd=00000D60 owner=00000C2C pid=4294 id={node}')
    tr.add(f'CONFIRM_LINE2 {{t}} 1 Stop {model} ({letter})?')
    tr.add('CONFIRM_LINE2 {t} 2 ', 0)
    tr.add('CONFIRM_LINE2 {t} 3 These devices will stop:', 0)
    tr.add(f'CONFIRM_LINE2 {{t}} 4     {member}', 0)
    tr.add(f'CONFIRM_LINE2 {{t}} 5     {model} ({serial})', 0)
    tr.add(f'CONFIRM2 {{t}} Stop {model} ({letter})?  These devices will stop:     {member}')
    tr.probes('stop', tr.t + 260)
    tr.add('STOP_BEGIN2 {t}', 5)
    tr.probes('stop', tr.t + 1600)
    tr.add('RESULT_SEEN2 {t}', 30)
    mark('result', 5)
    tr.add('FIRST_GONE {t} result state=absent cr=0000000D id=' + usb_id('bot'), 5)
    tr.rows.extend(dbt_rows(marks, ledger))
    tr.add(f'RESULT_LINE2 {{t}} 1 Windows has stopped {model} ({letter}).')
    tr.add(f'RESULT2 {{t}} Windows has stopped {model} ({letter}).')
    tr.shot('result2')
    tr.add(f'DRIVE_GONE2 {{t}} {letter}', 800)
    tr.shot('drive-gone2')


def host_times(rows):
    shots, host = {}, []
    for row_ in rows:
        parts = row_.split()
        if parts[0] == 'SHOT':
            shots[parts[2]] = int(parts[1])
        tick = next((int(p) for p in parts[1:2] if p.isdigit()), None)
        value = (tick or (host[-1] * 1000 if host else 1000)) / 1000
        host.append(max(value, host[-1]) if host else value)   # receipts arrive in order
    return shots, host


def delay(result, index, when):
    """Host receipt of row `index` at `when`; later receipts no earlier."""
    out = copy.deepcopy(result)
    times = out['marker_host_s']
    times[index] = when
    for j in range(index + 1, len(times)):
        times[j] = max(times[j], when)
    return out


STOPPED = 'Windows has stopped QEMU HARDDISK ({letter}).'
REFUSAL = 'The device list changed; nothing was stopped. Look at the tree again.'


def cli_run(tr, n, node, letter, out, code=0, gone=1, pid=None, dlg_pid=None, raw=None, size=None,
            digest=None, answer_pid=None, exit_pid=None, gone_letter=None, answer=True, disk_members=False):
    """One RDCUTR32 /eject in the round-7 format: its process, the confirmation
    of that process, its answer, the complete output (hex, hashed) and its exit."""
    pid = pid or 5000 + int(n)
    cmd = f'"C:\\USBTEST\\RDCUTR32.EXE" /eject "id={node}"'
    tr.add(f'CLI_BEGIN{n} {{t}} pid={pid} id={node} cmd={cmd}')
    tr.add(f'CONFIRMDLG{n} {{t}} hwnd=00000F{n}0 owner=00000000 pid={dlg_pid or pid} id={node}', 300)
    tr.add(f'CONFIRM_LINE{n} {{t}} 1 Stop QEMU HARDDISK ({letter})?')
    tr.add(f'CONFIRM_LINE{n} {{t}} 2 ', 0)
    tr.add(f'CONFIRM_LINE{n} {{t}} 3 These devices will stop:', 0)
    tr.add(f'CONFIRM_LINE{n} {{t}} 4     USB Mass Storage Device', 0)
    if disk_members:
        tr.add(f'CONFIRM_LINE{n} {{t}} 5     USB disk (RDC)', 0)
        tr.add(f'CONFIRM_LINE{n} {{t}} 6     QEMU HARDDISK', 0)
    tr.add(f'CONFIRM{n} {{t}} Stop QEMU HARDDISK ({letter})?  These devices will stop:     USB Mass Storage Device')
    if answer:
        tr.add(f'CLI_ANSWER{n} {{t}} pid={answer_pid or pid} hwnd=00000F{n}0')
    data = raw if raw is not None else ('\r\n'.join(out) + '\r\n').encode('ascii') if out else b''
    for offset in range(0, len(data), 240):
        tr.add(f'CLI_RAW{n} {{t}} offset={offset} {data[offset:offset + 240].hex()}', 1500 if offset == 0 else 0)
    tr.add(f'CLI_HASH{n} {{t}} {digest or hashlib.sha256(data).hexdigest()} C:\\E0\\CLI{n}.TXT', 0)
    tr.add(f'CLI_EXIT{n} {{t}} pid={exit_pid or pid} code={code} bytes={len(data) if size is None else size}')
    tr.add(f'CLI_GONE{n} {{t}} {gone_letter or letter} gone={gone}', 400)


def receipt_cli(leg, letters=('F:', 'H:'), out2=None, code2=0, gone2=1, uas='G:', s2='J:', s3='I:', **kw):
    """Leg E in the round-7 GUIEJ format: UAS disk mounted throughout."""
    tr = Transcript()
    s1_serial, s2_serial, s3_serial = (stage.SERIAL[d] for d in ('s1', 's2', 's3'))
    first, new = letters
    tr.rows += [f'ATTACH gui leg={leg} run={RUN} transport=s1 serial={s1_serial}', f'MOUNTED {first}',
                'TREE_PATH C:\\USBTEST\\RDCUTR32.EXE', 'HELPER']
    tr.add(f'BEGIN {{t}} leg={leg} run={RUN} cli {first} transport=bot serial={s1_serial} '
           f'serial2={s2_serial} serial3={s3_serial}')
    chain(tr, 1, 's1')
    chain(tr, 2, 'uas')
    tr.add(f'CONTROLLER {{t}} id={XHCI} | class=USB | driver=USB\\0000 | owner=rdcuxhci.sys | '
           'loader=*NTKERN | parent= | status=0000000A problem=0 | xHCI')
    tr.add(f'ACTIVE {{t}} role=ntmp id={XHCI} path={DRV}rdcuxhci.sys')
    tr.add(f'AHASH {{t}} {PIN["rdcuxhci.sys"]} {DRV}rdcuxhci.sys')
    for pdr in ('rdcumsio.pdr', 'rdcuasio.pdr'):
        tr.add(f'ACTIVE {{t}} role=ios id=IOSUBSYS path={IOS}{pdr}')
        tr.add(f'AHASH {{t}} {PIN[pdr]} {IOS}{pdr}')
    tr.add('HELPER_IMAGE {t} pid=77 path=C:\\E0\\E0HELP.EXE count=1')
    tr.add(f'RUNHELP {{t}} {HOST["e0help.exe"]} C:\\E0\\E0HELP.EXE')
    tr.add(f'SELF {{t}} {HOST["guiej.exe"]} D:\\GUIEJ.EXE')
    tr.add(f'IMAGE {{t}} {PIN["rdcutr32.exe"]} C:\\USBTEST\\RDCUTR32.EXE')
    usb = usb_id('s1')
    tr.add(f'CLI_INITIAL {{t}} S1={first} UAS={uas}')
    cli_run(tr, '1', usb, first, [STOPPED.format(letter=first)])
    tr.shot('unplug-s1')
    tr.shot('plug-all')
    tr.add(f'REMOUNT {{t}} S1 {new}', 4000)
    tr.add(f'REMOUNT {{t}} S2 {s2}', 0)
    tr.add(f'REMOUNT {{t}} S3 {s3}', 0)
    tr.add(f'REMOUNT {{t}} UAS {uas}', 0)
    chain(tr, 1, 's1')
    tr.add(f'CONTROLLER {{t}} id={XHCI} | class=USB | driver=USB\\0000 | owner=rdcuxhci.sys | '
           'loader=*NTKERN | parent= | status=0000000A problem=0 | xHCI')
    tr.add(f'ACTIVE {{t}} role=ntmp id={XHCI} path={DRV}rdcuxhci.sys')
    tr.add(f'AHASH {{t}} {PIN["rdcuxhci.sys"]} {DRV}rdcuxhci.sys')
    tr.add(f'LETTERS {{t}} first={first} now={new} changed={int(first != new)}')
    if first != new:
        cli_run(tr, '2', usb, new, out2 if out2 is not None else [STOPPED.format(letter=new)], code2, gone2, **kw)
    tr.add('RETURN {t} 0')
    shots, host = host_times(tr.rows)
    return dict(leg=leg, transport='s1', target='device', operation='cli', held=False, upgrade=False,
                responsiveness=False, model=stage.MODEL, serial=s1_serial, run_id=RUN, markers=tr.rows,
                marker_host_s=host, sha256=dict(HOST), package_pin=dict(PIN),
                screenshots={k: SHOT for k in shots}, screenshot_ticks=shots, topology_ok=True,
                powered_off=True, heartbeat_ok=True, receipt_max_gap_s=4.2, rendezvous=[], hold_trace_ok=False,
                stall_forensics={'episodes': []}, heartbeat_liveness_ok=True,
                unplug=dict(shot_tick=shots['unplug-s1'], done=True), plug=dict(shot_tick=shots['plug-all'], done=True, order=['s1', 's2', 's3'],
                          topology=[dict(disk=disk, ok=True,
                                         line=f'Device 0.0, Port {port}, Speed {speed} Mb/s, Product QEMU, ID: {disk}')
                                    for disk, (port, speed) in stage.E_PORT.items()]))


def receipt(leg, ledger=None, counts=None, *, uas_disk_row=False):
    if stage.LEGS[leg][2] == 'cli':
        return receipt_cli(leg)
    disk, row, op, held, upgrade, responsive = stage.LEGS[leg]
    pair = leg in stage.SECOND
    tr = Transcript()
    model = stage.model(leg)
    ident = f'leg={leg} run={RUN} transport={disk} serial={stage.SERIAL[disk]}'
    phase = 'upgrade-gui' if upgrade else 'gui'
    tr.rows += [f'ATTACH {phase} {ident}', 'MOUNTED F:'] + (['MOUNTED2 G:'] if pair else [])
    tr.rows += ['TREE_PATH C:\\USBTEST\\RDCUTR32.EXE', 'HELPER']
    begin = (f'BEGIN {{t}} leg={leg} run={RUN} target={row} F: {op} {"held" if held else "unheld"} '
             f'transport={disk} serial={stage.SERIAL[disk]}')
    if pair:
        d2, r2 = stage.SECOND[leg]
        begin += f' second={r2} G: transport2={d2} serial2={stage.SERIAL[d2]}'
    tr.add(begin)
    if pair:
        tr.add('DEVWATCH {t} window=00000E44')
    child1 = chain(tr, 1, disk)
    proof = leg in (*stage.DISK_GUI, *stage.DISK_CLI)
    port = leg in stage.DISK_GUI and not uas_disk_row
    if proof:
        esdi = f'ESDI\\QEMU_HARDDISK\\{disk.upper()}00'
        ancestor = tr.rows.pop()
        tr.rows[-1] = tr.rows[-1].replace('class=DiskDrive', 'class=Storage').replace('QEMU HARDDISK', 'USB disk (RDC)')
        tr.add(f'LIVE {{t}} id={esdi} | class=DiskDrive | driver=DiskDrive\\0004 | owner= | loader= | '
               f'parent= | status=0000000A problem=0 | {model}')
        tr.rows.append(ancestor)
    tr.add(f'CONTROLLER {{t}} id={XHCI} | class=USB | driver=USB\\0000 | owner=rdcuxhci.sys | '
           'loader=*NTKERN | parent= | status=0000000A problem=0 | xHCI')
    tr.add(f'ACTIVE {{t}} role=ntmp id={XHCI} path={DRV}rdcuxhci.sys')
    tr.add(f'AHASH {{t}} {PIN["rdcuxhci.sys"]} {DRV}rdcuxhci.sys')
    for pdr in ('rdcumsio.pdr', 'rdcuasio.pdr'):
        tr.add(f'ACTIVE {{t}} role=ios id=IOSUBSYS path={IOS}{pdr}')
        tr.add(f'AHASH {{t}} {PIN[pdr]} {IOS}{pdr}')
    tr.add(f'HASH {{t}} {PIN["rdcuxhci.sys"]} C:\\WINDOWS\\SYSTEM\\rdcuxhci.sys')
    tr.add('HELPER_IMAGE {t} pid=77 path=C:\\E0\\E0HELP.EXE count=1')
    tr.add(f'RUNHELP {{t}} {HOST["e0help.exe"]} C:\\E0\\E0HELP.EXE')
    tr.add(f'SELF {{t}} {HOST["guiej.exe"]} D:\\GUIEJ.EXE')
    if proof:
        tr.add(f'DISK_LINK {{t}} id={esdi} bridge={child1} usb={usb_id(disk)}')
        tr.add(f'DISK_BIND {{t}} F: id={esdi} bridge={child1} usb={usb_id(disk)}')
    if leg in stage.DISK_CLI:
        tr.add(f'IMAGE {{t}} {PIN["rdcutr32.exe"]} C:\\USBTEST\\RDCUTR32.EXE')
        cli_run(tr, '1', esdi, 'F:', [f'Windows has stopped {model} (F:).'], disk_members=True)
        tr.add('DRIVE_MAP1 {t} F: type=1 mask=0000000F')
        for node in (usb_id(disk), child1, esdi):
            tr.add(f'CLI_TREE1 {{t}} cr=0000000D id={node}')
        tr.add('RETURN {t} 0')
        return dict(leg=leg, transport=disk, target=row, operation=op, held=False, upgrade=False,
                    responsiveness=False, model=model, serial=stage.SERIAL[disk], run_id=RUN,
                    markers=tr.rows, marker_host_s=host_times(tr.rows)[1], sha256=dict(HOST), package_pin=dict(PIN),
                    topology_ok=True, powered_off=True, heartbeat_ok=True, receipt_max_gap_s=1.4,
                    stall_forensics={'episodes': []}, heartbeat_liveness_ok=True)
    node2 = chain(tr, 2, stage.SECOND[leg][0]) if pair else None
    tr.add('LAUNCH {t} pid=4294')
    tr.add('WINDOW {t} pid=4294 hwnd=00000C2C class=RdcuTrMain launched=4294 phase=ready')
    tr.add('TREE_IMAGE {t} pid=4294 launched=4294 path=C:\\USBTEST\\RDCUTR32.EXE match=1')
    tr.add(f'IMAGE {{t}} {PIN["rdcutr32.exe"]} C:\\USBTEST\\RDCUTR32.EXE')
    tr.add('CONTROLS {t} pid=4294 tree=00000C30 edit=00000C34')
    target1 = esdi if proof and not port else child1 if row == 'disk' and not port else usb_id(disk)
    tr.add('ITEM {t} 1 1 Root hub | SR: none')
    tr.add(f'ITEMID {{t}} 1 1 {ROOTHUB}')
    heading = 'USB port 2 on xHCI' if port else 'QEMU HARDDISK'
    tr.add(f'ITEM {{t}} 1 2 {heading} | SR: can be stopped here')
    tr.add(f'ITEMID {{t}} 1 2 {target1}')
    tr.add('SCAN {t} 1 2')
    if port:
        tr.add(f'ROW_LABEL {{t}} 1 2 [Port 2, USB 3] {model}')
    tr.add(f'TARGET {{t}} 1 2 {"disk-port" if port else row} id={target1}')
    tr.add('FOREGROUND {t} phase=selected was=00000000 pid=0 attached=0 set=1 now=00000C2C ok=1')
    tr.shot('selected')
    tr.add('FOREGROUND {t} phase=menu was=00000C2C pid=0 attached=0 set=1 now=00000C2C ok=1')
    popup = ('{tag} {{t}} pos=1 popup=00000D10 mn=00000000 sub=00000D14 bi=1 barpopup=00000D10 focused=1 '
             'front=1 live=1 state=0000 getinfo=1 info=0000 err=0/0')
    tr.add(popup.format(tag='MENUPOPUP'))
    tr.add('MENU {t} ENABLED via=popup popup=00000D10')
    tr.shot('menu')
    answer = None
    if op == 'descriptors':
        tr.add('DESC_POST {t}', 200)
        tr.probe('desc', 2)
        tr.add('DESC_BEGIN {t} before=320 source=pane', 300)
        tr.add('DESC_SEEN {t}', 0)
        tr.add('DESCRIPTORS {t} 1 Device descriptor')
        tr.add('DESCRIPTORS {t} 2   bcdUSB               3.00', 0)
        tr.add('DESCRIPTORS {t} 3   idVendor             0x46F4', 0)
        tr.add(f'DESCRIPTORS {{t}} 4   idProduct            0x{PID[disk]}', 0)
        tr.add('DESC_FRESH {t} changed=1 length=900')
        tr.add('DESC_END {t}')
        tr.shot('descriptors')
    else:
        tr.add(popup.format(tag='MENUCHECK'))
        tr.add('INVOKE {t} via=popup-key')
        answer = stop_block(tr, 'F:', model, stage.SERIAL[disk], 'USB Mass Storage Device', held, target1,
                            responsive=responsive, disk_port=proof)
    if pair:
        tr.add('ITEM {t} 2 1 Root hub | SR: none')
        tr.add(f'ITEMID {{t}} 2 1 {node2}')
        tr.add('SCAN {t} 2 1')
        tr.add(f'TARGET {{t}} 2 1 {stage.SECOND[leg][1]} id={node2}')
        tr.add('FOREGROUND {t} phase=second was=00000C2C pid=0 attached=0 set=1 now=00000C2C ok=1')
        second_block(tr, 'G:', model, stage.SERIAL[stage.SECOND[leg][0]], 'USB Attached SCSI device', node2,
                     ledger, counts)
    if held:
        tr.rows.append(f'HOLD_ENTER {answer + 1500}')
        tr.rows.append(f'HOLD_RELEASE {answer + 21500} rc=0')
    tr.add('TREE_STATE {t} launched=4294 exit=259 main=00000C2C alive=1')
    tr.add('RETURN {t} 0')
    shots, host = host_times(tr.rows)
    result = dict(leg=leg, transport=disk, target=row, operation=op, held=held, upgrade=upgrade,
                  responsiveness=responsive, model=model, serial=stage.SERIAL[disk], run_id=RUN,
                  markers=tr.rows, marker_host_s=host, sha256=dict(HOST), package_pin=dict(PIN),
                  screenshots={k: SHOT for k in shots}, screenshot_ticks=shots, topology_ok=True,
                  powered_off=True, heartbeat_ok=True, receipt_max_gap_s=1.4, rendezvous=[],
                  hold_trace_ok=held, stall_forensics={'episodes': []}, heartbeat_liveness_ok=True)
    if held:
        result['rendezvous'] = [dict(point=1, count=1, host_s=(answer + 1200) / 1000,
                                     line='qemu inject: rendezvous reached, point/count 0x00010001')]
    if pair:
        d2, r2 = stage.SECOND[leg]
        ack = next(int(r.split()[1]) for r in tr.rows if r.startswith('SHOTACK') and r.endswith('detach'))
        shot = shots['detach']
        result.update(transport2=d2, target2=r2, serial2=stage.SERIAL[d2],
                      detach=dict(id='bot', shot_tick=shot, done=True, del_host_s=ack / 1000 - 0.4,
                                  gone_host_s=ack / 1000 - 0.2, f11_host_s=ack / 1000 - 0.15))
    return result


def edit(result, old, new, count=1):
    out = copy.deepcopy(result)
    text = '\n'.join(out['markers'])
    assert old in text, old
    out['markers'] = text.replace(old, new, count).split('\n')
    return out


def rows_where(result, prefix, change):
    out = copy.deepcopy(result)
    out['markers'] = [change(r) if r.startswith(prefix) else r for r in out['markers']]
    return out


def drop(result, prefix):
    out = copy.deepcopy(result)
    keep = [i for i, r in enumerate(out['markers']) if not r.startswith(prefix)]
    out['markers'] = [out['markers'][i] for i in keep]
    out['marker_host_s'] = [out['marker_host_s'][i] for i in keep]
    return out


def insert(result, index, row):
    out = copy.deepcopy(result)
    out['markers'].insert(index, row)
    out['marker_host_s'].insert(index, out['marker_host_s'][max(index - 1, 0)])
    return out


def freeze_samples(hlt=0, spread=0x100, cpl=0):
    return [dict(eip=f'{0xC0012000 + i * spread // 8:08x}', cpl=cpl, hlt=hlt) for i in range(8)]


class Check(unittest.TestCase):
    def verdict(self, result, status, text=''):
        got = verdict.evaluate(result)
        self.assertEqual(got[0], status, got[1])
        self.assertIn(text, got[1])
        return got


class Replays(Check):
    def test_old_results_never_pass(self):
        self.assertGreaterEqual(len(OLD), 9, 'treeeject 98 SE results not found')
        for path in OLD:
            result = json.loads(path.read_text())
            status, reason = verdict.evaluate(result)
            with self.subTest(path=str(path)):
                self.assertEqual((status, reason), ('FAIL', 'no stall ledger'))
                status, reason = verdict.evaluate_rest(result)  # historical diagnostics
                if 'RETURN 92' in result.get('markers', []):
                    self.assertEqual((status, reason), ('FAIL', 'helper read failure / no answer'))
                else:
                    self.assertEqual(status, 'FAIL')
                    self.assertTrue(reason.startswith('no answer'), reason)
                print(f'  expected fail-closed replay {path.parent.parent.parent.name:9} {path.parent.name.split(".")[-1]:9}'
                      f' -> {status}: {reason}')


class Legs(Check):
    def test_runnable_leg_verdicts(self):
        for leg in [l for l in stage.LEGS if l not in stage.UPGRADE]:
            with self.subTest(leg=leg):
                self.verdict(receipt(leg), 'COMPLETED-BEFORE-SAMPLING' if leg == 'b-descriptors' else 'PASS')
        self.assertEqual(verdict.hold_status(receipt('b-held-stop'))[0], 'HELD')

    def test_each_required_receipt(self):
        base = receipt('b-stop')
        for prefix in ('ATTACH', 'MOUNTED', 'TREE_PATH', 'HELPER', 'BEGIN', 'TREE_IMAGE', 'CONTROLS',
                       'SCAN', 'TARGET', 'MENUPOPUP', 'MENU ', 'MENUCHECK', 'INVOKE', 'CONFIRM ', 'ANSWER',
                       'STOP_BEGIN', 'RESULT_SEEN', 'RESULT ', 'DRIVE_GONE', 'SHOTACK', 'RETURN', 'IMAGE',
                       'AHASH', 'SELF', 'RUNHELP', 'HELPER_IMAGE', 'ACTIVE', 'PROBE', 'LIVE'):
            with self.subTest(prefix=prefix):
                self.assertNotEqual(verdict.evaluate(drop(base, prefix))[0], 'PASS')


class R1Pins(Check):
    def test_upgrade_pin_scope(self):
        with tempfile.TemporaryDirectory() as tmp:
            normal = Path(tmp) / 'package.pin'
            upgrade = Path(tmp) / 'package.pin.c'
            other = dict(PIN, package='2' * 64)
            write_test_pin(normal, PIN)
            write_test_pin(upgrade, other)
            with patch.multiple(stage, PACKAGE_PIN_FILE=normal, PACKAGE_PIN_C_FILE=upgrade):
                for leg in stage.LEGS:
                    wanted, wrong = (other, PIN) if leg in stage.UPGRADE else (PIN, other)
                    path = stage.package_pin_path(leg)
                    with self.subTest(leg=leg):
                        self.assertEqual(path, upgrade if leg in stage.UPGRADE else normal)
                        result = receipt(leg)
                        result['sha256']['package'] = wanted['package']
                        result.update(source_live_xhciuas=True, uas_owner='rdcuas', package_pin=wanted)
                        self.verdict(result, 'COMPLETED-BEFORE-SAMPLING' if leg == 'b-descriptors' else 'PASS')
                        self.verdict(dict(result, package_pin=wrong), 'FAIL', f"differs from the rig's {path.name}")
                        path.unlink()
                        self.verdict(result, 'FAIL', f'rig {path.name} unreadable')
                        write_test_pin(path, wanted)
                normal.unlink()
                upgrade.unlink()
                self.verdict(receipt('a-uas-disk'), 'FAIL', 'rig package.pin unreadable')
                self.verdict(receipt('c-uas-disk'), 'FAIL', 'rig package.pin.c unreadable')

    def test_pin_creation_requires_matching_explicit_destination(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            normal, upgrade = root / 'package.pin', root / 'package.pin.c'
            write_test_pin(normal, PIN)
            write_test_pin(upgrade, PIN)
            package = root / 'p.zip'
            with zipfile.ZipFile(package, 'w') as archive:
                for name, rel in stage.PAYLOAD.items():
                    archive.writestr(rel, name)
                archive.writestr('USBDRV/readme.txt', 'x')
            base = ['stage.py', '--make-package-pin', str(package)]
            with patch.multiple(stage, HERE=root, PACKAGE_PIN_FILE=normal, PACKAGE_PIN_C_FILE=upgrade), \
                    patch('sys.stderr', new_callable=io.StringIO), patch('builtins.print'):
                for selector in ('c', *stage.UPGRADE):
                    with self.subTest(selector=selector), \
                            patch.object(sys, 'argv', [*base, '--leg', selector, '--package-pin', str(normal)]):
                        with self.assertRaisesRegex(SystemExit, '^2$'):
                            stage.main()
                for opts in ([], ['--leg', 'c'], ['--package-pin', str(upgrade)],
                             ['--leg', 'e-late-cli', '--package-pin', str(upgrade)]):
                    with self.subTest(opts=opts), patch.object(sys, 'argv', [*base, *opts]):
                        with self.assertRaisesRegex(SystemExit, '^2$'):
                            stage.main()
                self.assertEqual(stage.read_package_pin(normal), PIN)
                self.assertEqual(stage.read_package_pin(upgrade), PIN)
                for path, other, opts in ((normal, upgrade, []), (upgrade, normal, ['--leg', 'c-uas-device'])):
                    before = other.read_bytes()
                    with patch.object(sys, 'argv', [*base, *opts, '--package-pin', str(path)]):
                        self.assertEqual(stage.main(), 0)
                    self.assertEqual(stage.read_package_pin(path)['package'], stage.sha(package))
                    self.assertEqual(other.read_bytes(), before)

    def test_stage_cli_selects_matching_pin_and_layouts(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            package = root / 'p.zip'
            package.touch()
            for leg, wanted in ((None, [key for key in stage.LEGS if key not in stage.UPGRADE]),
                                ('e-late-cli', ['e-late-cli']), ('c', list(stage.UPGRADE)),
                                *((leg, [leg]) for leg in stage.UPGRADE)):
                with self.subTest(leg=leg), patch.object(stage, 'HERE', root), \
                        patch.multiple(stage, staging_files=Mock(return_value={}), guest_media=Mock(),
                                       helper=Mock(return_value=HOST['e0help.exe']),
                                       rigcore_files=Mock(return_value={}),
                                       payload=Mock(return_value=(None, HOST, 'qemu', PIN))), patch('builtins.print'):
                    expected_pin = stage.PACKAGE_PIN_C_FILE if leg in ('c', *stage.UPGRADE) else stage.PACKAGE_PIN_FILE
                    out = root / (leg or 'all')
                    argv = ['stage.py', '--package', str(package), '--out', str(out),
                            '--dry-run', '--package-pin', str(expected_pin)]
                    with patch.object(sys, 'argv', argv + (['--leg', leg] if leg else [])):
                        self.assertEqual(stage.main(), 0)
                    self.assertEqual(stage.payload.call_args_list[0].args[3], expected_pin)
                    self.assertEqual(stage.payload.call_args_list[1].args[3].name, expected_pin.name)
                    self.assertFalse(out.exists())
                    self.assertEqual([call.args[1] for call in stage.guest_media.call_args_list], wanted)

    def test_explicit_pins_and_sources(self):
        base = receipt('a-uas-disk')
        other = '0' * 64
        for label, change, text in (
                ('host differs', lambda r: r['sha256'].update({'rdcuas.sys': other}), 'host hash of rdcuas.sys'),
                ('package differs', lambda r: r['sha256'].update({'package': other}), 'package'),
                ('pin entry missing', lambda r: r['package_pin'].pop('rdcuas.sys'), 'package pin differs'),
                ('pin entry blank', lambda r: r['package_pin'].update({'rdcutr32.exe': ''}), 'package pin differs'),
                ('helper host', lambda r: r['sha256'].update({'e0help.exe': other}), 'e0help.exe'),
                ('guiej host', lambda r: r['sha256'].update({'guiej.exe': other}), 'guiej.exe')):
            result = copy.deepcopy(base)
            change(result)
            with self.subTest(label=label):
                self.verdict(result, 'FAIL', text)
        stale = insert(base, 12, f'HASH 1105 {other} C:\\WINDOWS\\SYSTEM\\rdcuas.sys')
        self.verdict(stale, 'FAIL', 'guest copy of rdcuas.sys')
        unbound = rows_where(base, 'ACTIVE', lambda r: r.replace('id=USB', 'id=XUSB'))
        self.verdict(unbound, 'FAIL', 'not a started')
        wrongdir = rows_where(base, 'AHASH', lambda r: r.replace('SYSTEM32\\DRIVERS\\rdcuas', 'TEMP\\rdcuas'))
        self.verdict(wrongdir, 'FAIL', 'no matching source')
        image = rows_where(base, 'IMAGE', lambda r: r.replace('C:\\USBTEST\\RDCUTR32.EXE', 'C:\\OLD\\RDCUTR32.EXE'))
        self.verdict(image, 'FAIL', 'no matching source')
        helper = rows_where(base, 'RUNHELP', lambda r: r.replace('C:\\E0\\E0HELP.EXE', 'C:\\X\\E0HELP.EXE'))
        self.verdict(helper, 'FAIL', 'no matching source')
        self_row = rows_where(base, 'SELF', lambda r: r.replace('D:\\GUIEJ.EXE', 'C:\\TEMP\\GUIEJ.EXE'))
        self.verdict(self_row, 'FAIL', 'no matching source')
        before = insert(base, 0, f'AHASH 900 {PIN["rdcuas.sys"]} {DRV}rdcuas.sys')
        self.verdict(before, 'FAIL', 'outside this helper run')

    def test_staging_pin(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            pkg = tmp / 'p.zip'
            with zipfile.ZipFile(pkg, 'w') as z:
                for name, rel in stage.PAYLOAD.items():
                    z.writestr(rel, name)
                z.writestr('USBDRV/readme.txt', 'x')
            stage.make_package_pin(pkg, tmp / 'package.pin', tmp / 'u1')
            pinned = stage.read_package_pin(tmp / 'package.pin')
            _, digests, _ = stage.package_digests(pkg, tmp / 'u2')
            self.assertEqual({k: digests[k] for k in pinned}, pinned)
            (tmp / 'bad.pin').write_text((tmp / 'package.pin').read_text().replace(pinned['rdcuas.sys'], '1' * 64))
            with self.assertRaises(ValueError):
                stage.payload(pkg, tmp / 'u3', HERE, tmp / 'bad.pin')
            (tmp / 'badzip.pin').write_text((tmp / 'package.pin').read_text().replace(pinned['package'], '2' * 64))
            with self.assertRaisesRegex(ValueError, 'before extraction'):
                stage.payload(pkg, tmp / 'u4', HERE, tmp / 'badzip.pin')
            self.assertFalse((tmp / 'u4').exists(), 'extracted before the ZIP hash check')
            with self.assertRaises(ValueError):
                stage.read_package_pin(tmp / 'none.pin')
            # --helper: the NEW EXE is the one checked against helper.pin
            new = tmp / 'NEW.EXE'
            new.write_bytes((HERE / 'E0HELP.EXE').read_bytes())
            self.assertEqual(stage.helper(HERE, exe=new), stage.pin())
            new.write_bytes(b'other')
            with self.assertRaises(ValueError):
                stage.helper(HERE, exe=new)

    def test_previous_helper_receipts_are_rejected(self):
        old = '7e17892c629111e71251bab59337fc267b9d314be89b4e80f8cc1cfa881735ff'
        base = receipt('a-bot-disk')
        self.verdict(base, 'PASS')
        host = copy.deepcopy(base)
        host['sha256']['e0help.exe'] = old
        self.verdict(host, 'FAIL', 'host hash of e0help.exe')
        guest = rows_where(base, 'RUNHELP', lambda row: row.replace(HOST['e0help.exe'], old))
        self.verdict(guest, 'FAIL', 'guest copy of e0help.exe')


class R2Image(Check):
    def test_image_must_match(self):
        base = receipt('a-bot-device')
        self.verdict(edit(base, 'match=1', 'match=0'), 'FAIL', 'IMAGE')
        out = copy.deepcopy(base)
        out['markers'] = out['markers'][:20] + ['ERROR 5000 phase=tree-image rc=88 failedMessage=0',
                                                'RETURN 5001 88']
        self.verdict(out, 'RIG', 'image')


class R3Binding(Check):
    def test_job_identity(self):
        base = receipt('b-stop')
        relabeled = dict(copy.deepcopy(base), leg='a-uas-device', responsiveness=False)
        self.verdict(relabeled, 'FAIL', 'attach')
        self.verdict(dict(copy.deepcopy(base), run_id='other'), 'FAIL', 'attach')
        self.verdict(edit(base, 'serial=X98UAS01', 'serial=X98BOT01'), 'FAIL', 'attach')
        self.verdict(edit(base, 'transport=uas serial=X98UAS01', 'transport=bot serial=X98UAS01', 2), 'FAIL')
        self.verdict(dict(copy.deepcopy(base), leg='x-y'), 'FAIL', 'unknown leg')
        self.verdict(dict(copy.deepcopy(base), operation='descriptors'), 'FAIL', 'specification')
        nohost = copy.deepcopy(base)
        nohost['marker_host_s'] = nohost['marker_host_s'][:-1]
        self.verdict(nohost, 'FAIL', 'host receipt times')
        two = copy.deepcopy(base)
        two['markers'].insert(1, two['markers'][0])
        two['marker_host_s'].insert(1, 1.0)
        self.verdict(two, 'FAIL', 'repeated')

    def test_single_terminal_run(self):
        base = receipt('a-bot-disk')
        two = insert(base, len(base['markers']), 'RETURN 99999 3')
        self.assertNotEqual(verdict.evaluate(two)[0], 'PASS')
        self.verdict(insert(base, len(base['markers']), 'WORKER_EXIT 0'), 'FAIL', 'one helper run')
        self.verdict(insert(base, 30, 'TORN'), 'FAIL', 'TORN')


class R4Confirmation(Check):
    def test_block(self):
        base = receipt('a-bot-disk')
        launch = next(i for i, r in enumerate(base['markers']) if r.startswith('LAUNCH '))
        self.verdict(insert(base, launch, 'CONFIRM_LINE 1001 1     QEMU HARDDISK'), 'FAIL', 'confirmation')
        self.verdict(rows_where(base, 'CONFIRM_LINE', lambda r: r.replace(' 1 Stop ', ' 1 Halt ')),
                     'FAIL', 'heading')
        self.verdict(rows_where(base, 'CONFIRM_LINE', lambda r: r.replace('(F:)?', '(Q:)?')),
                     'FAIL', 'instead of only F:')
        blank = rows_where(base, 'CONFIRM_LINE ', lambda r: r.replace('     USB Mass Storage Device', '     '))
        self.verdict(blank, 'FAIL', 'blank member')
        nomember = rows_where(base, 'CONFIRM_LINE', lambda r: r.replace('     ', ' '))
        self.verdict(nomember, 'FAIL', 'member')
        noident = rows_where(base, 'CONFIRM_LINE', lambda r: r.replace('QEMU HARDDISK', 'DISK').replace('X98BOT01', 'X'))
        self.verdict(noident, 'FAIL', 'model or serial')
        other = rows_where(base, ('RESULT ', 'RESULT_LINE '), lambda r: r.replace('QEMU HARDDISK (F:)', 'USB Hub (H:)'))
        self.verdict(other, 'FAIL', 'does not name the confirmed device')
        gone = rows_where(base, 'DRIVE_GONE', lambda r: r.replace(' F:', ' H:'))
        self.verdict(gone, 'FAIL', 'different drive letter')

    def test_screenshot_ticks_and_order(self):
        base = receipt('a-bot-disk')
        wrong = copy.deepcopy(base)
        wrong['screenshot_ticks']['confirm'] += 1
        self.verdict(wrong, 'FAIL', 'not tied')
        i = next(i for i, r in enumerate(base['markers']) if r.startswith('ANSWER '))
        back = copy.deepcopy(base)
        back['markers'][i] = 'ANSWER 1'
        self.verdict(back, 'FAIL', 'backwards')


class R5Menu(Check):
    def test_live_popup_and_dispatch(self):
        base = receipt('a-bot-disk')
        self.verdict(rows_where(base, 'MENUPOPUP', lambda r: r.replace('live=1', 'live=0')), 'FAIL', 'popup')
        self.verdict(rows_where(base, 'MENUCHECK', lambda r: r.replace('live=1', 'live=0')), 'FAIL', 'menucheck')
        self.verdict(rows_where(base, 'MENUCHECK', lambda r: r.replace('state=0000', 'state=0001')),
                     'FAIL', 'no longer enabled')
        self.verdict(rows_where(base, 'MENUCHECK', lambda r: r.replace('popup=00000D10', 'popup=00000E20')),
                     'FAIL', 'popup changed')
        self.verdict(rows_where(base, 'MENU ', lambda r: r.replace('popup=00000D10', 'popup=00000E20')),
                     'FAIL', 'live Action popup')
        self.assertNotEqual(verdict.evaluate(edit(base, 'ENABLED via=popup', 'GRAYED via=popup'))[0], 'PASS')


class R6Hold(Check):
    def test_independent_not_held(self):
        base = receipt('b-held-stop')
        missed = drop(base, 'HOLD_ENTER')
        self.verdict(missed, 'NOT-HELD', 'unheld reading: PASS')
        broken = rows_where(missed, 'PROBE', lambda r: r.replace(' 1 12', ' 0 12'))
        self.verdict(broken, 'NOT-HELD', 'unheld reading: FAIL')
        self.verdict(dict(copy.deepcopy(base), rendezvous=[], hold_trace_ok=False), 'NOT-HELD', 'point 1')
        second = copy.deepcopy(base)
        second['rendezvous'][0]['count'] = 2
        self.verdict(second, 'NOT-HELD', 'first since the arm')
        early = copy.deepcopy(base)
        early['rendezvous'][0]['host_s'] = 1.0
        self.verdict(early, 'NOT-HELD', 'inside the stop')
        self.verdict(drop(base, 'HOLD_ARM'), 'NOT-HELD', 'arm')

    def test_overlap(self):
        base = receipt('b-held-stop')
        answer = int(next(r for r in base['markers'] if r.startswith('ANSWER ')).split()[1])
        self.verdict(rows_where(base, 'HOLD_ENTER', lambda r: f'HOLD_ENTER {answer - 500}'),
                     'NOT-HELD', 'did not lie inside')
        self.verdict(rows_where(base, 'HOLD_ENTER', lambda r: f'HOLD_ENTER {answer + 5}'),
                     'PASS')  # entry before STOP_BEGIN is kept
        self.verdict(rows_where(base, 'HOLD_RELEASE', lambda r: f'HOLD_RELEASE {answer + 9000} rc=0'),
                     'NOT-HELD', 'under')
        self.verdict(rows_where(base, 'HOLD_RELEASE', lambda r: f'HOLD_RELEASE {answer + 900000} rc=0'),
                     'NOT-HELD', 'did not lie inside')
        self.assertEqual(verdict.hold_status(receipt('a-bot-disk'))[0], 'n/a')


class R7Probes(Check):
    def test_numbering_timing_in_interval(self):
        base = receipt('b-stop')
        probes = [i for i, r in enumerate(base['markers']) if r.startswith('PROBE')]
        lost = copy.deepcopy(base)
        del lost['markers'][probes[3]]
        del lost['marker_host_s'][probes[3]]
        self.verdict(lost, 'FAIL', 'witness does not follow its probe')
        slow = copy.deepcopy(base)
        parts = slow['markers'][probes[4]].split()
        parts[5] = '180'
        slow['markers'][probes[4]] = ' '.join(parts)
        i = probes[4] + 1
        slow['markers'][i] = re.sub(r'(?<=STOP_PENDING )\d+', str(int(parts[3]) + 181), slow['markers'][i])
        self.verdict(slow, 'FAIL', 'slower')
        gap = copy.deepcopy(base)
        for k in probes[3:]:
            parts = gap['markers'][k].split()
            parts[3] = str(int(parts[3]) + 600)
            gap['markers'][k] = ' '.join(parts)
        self.verdict(gap, 'FAIL', 'cadence')
        # only a pre-start sample: no answered probe inside the interval
        begin = int(next(r for r in base['markers'] if r.startswith('STOP_BEGIN ')).split()[1])
        short = copy.deepcopy(base)
        keep = [i for i, r in enumerate(short['markers'])
                if not (r.startswith('PROBE') and int(r.split()[3]) >= begin)]
        short['markers'] = [short['markers'][i] for i in keep]
        short['marker_host_s'] = [short['marker_host_s'][i] for i in keep]
        short['markers'] = [r if not r.startswith('RESULT_SEEN ') else f'RESULT_SEEN {begin + 100}'
                            for r in short['markers']]
        self.assertNotEqual(verdict.evaluate(short)[0], 'PASS')

    def test_fresh_descriptors(self):
        base = receipt('b-descriptors')
        self.verdict(edit(base, 'changed=1', 'changed=0'), 'FAIL', 'desc-fresh')
        self.verdict(edit(base, '0x46F4', '0x1234'), 'FAIL', 'idVendor')
        self.verdict(edit(base, 'idProduct            0x0002', 'idProduct            0x0009'),
                     'FAIL', 'idProduct')
        moved = copy.deepcopy(base)
        rows = moved['markers']
        desc = [r for r in rows if r.startswith('DESCRIPTORS')]
        rows = [r for r in rows if not r.startswith('DESCRIPTORS')]
        i = next(i for i, r in enumerate(rows) if r.startswith('DESC_END'))
        moved['markers'] = rows[:i + 1] + desc + rows[i + 1:]
        self.assertNotEqual(verdict.evaluate(moved)[0], 'PASS')

    def test_descriptor_gate_in_source(self):
        """The guest gate is the Details text, never the View check mark."""
        src = (HERE / 'guiej.c').read_text()
        body = src[src.index('static int read_descriptors(void)'):src.index('/* ---- the legs')]
        self.assertNotIn('GetMenuState', body)
        self.assertIn('"Device descriptor"', body)


class R8Liveness(Check):
    def test_receipt_gap(self):
        base = receipt('a-bot-disk')
        self.verdict(dict(copy.deepcopy(base), receipt_max_gap_s=31.0), 'FAIL', 'receipt gap')
        missing = copy.deepcopy(base)
        del missing['receipt_max_gap_s']
        self.verdict(missing, 'FAIL', 'receipt gap')

    def test_receipts_class(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            serial, debug = root / 's.log', root / 'd.log'
            serial.write_bytes(b'garbage line\nE0 HB 5 10:00:00\nnot helper\n')
            debug.write_bytes(b'qemu inject: rendezvous reached, point/count 0x00010001\n')
            reader = helper_stream.Reader(serial, debug, root / 'timed.tsv', 100, clock=lambda: 101)
            reader.start()
            reader.close()
            rows, cutoff = reader.drain()
            self.assertEqual(cutoff, 101)
            self.assertEqual([row.line for row in rows if not row.driver], ['E0 HB 5 10:00:00'])
            self.assertEqual([row.line for row in rows if row.driver],
                             ['qemu inject: rendezvous reached, point/count 0x00010001'])
            self.assertEqual((root / 'timed.tsv').read_text(), '1\tE0 HB 5 10:00:00\n')
        self.assertEqual(run_treefreeze.rendezvous_value(
            'qemu inject: rendezvous reached, point/count 0x00010002'), (1, 2))

    def test_freeze_rule(self):
        stalled = drop(receipt('a-bot-disk'), 'RETURN')
        stalled.update(stream_stalled=True, hmp_status='VM status: running', register_samples=freeze_samples())
        self.verdict(stalled, 'FREEZE')
        for label, samples in (('one HLT=1', freeze_samples()[:7] + [dict(eip='c0012000', cpl=0, hlt=1)]),
                               ('ring 3', freeze_samples(cpl=3)), ('wide', freeze_samples(spread=0x400000)),
                               ('seven', freeze_samples()[:7]), ('none', [])):
            with self.subTest(label=label):
                self.verdict(dict(copy.deepcopy(stalled), register_samples=samples), 'FAIL', 'no answer')
        self.verdict(dict(copy.deepcopy(stalled), modal_screens=2), 'MODAL-ERROR')

    def test_heartbeat_bands(self):
        band = run_treefreeze.heartbeat_gaps([0, 400, 800, 6000])
        self.assertTrue(band['ok'])
        self.assertEqual((band['warnings'], band['warning_max_gap_ms']), (1, 5200))
        self.assertFalse(run_treefreeze.heartbeat_gaps([0, 31000])['ok'])


class R9Low(Check):
    def test_rc_reasons(self):
        base = receipt('a-bot-disk')
        out = copy.deepcopy(base)
        out['markers'] = out['markers'][:25] + ['ERROR 7000 phase=scan-count rc=92 failedMessage=0 expand=3 scan=2',
                                                'RETURN 7001 92']
        self.verdict(out, 'FAIL', 'helper read failure / no answer (phase=scan-count)')
        for rc, status in ((89, 'RIG'), (90, 'RIG'), (88, 'RIG'), (94, 'FAIL'), (96, 'FAIL')):
            out['markers'] = out['markers'][:25] + [f'RETURN 7001 {rc}']
            with self.subTest(rc=rc):
                self.verdict(out, status)
        self.verdict(insert(base, 8, 'LOST 1200 2'), 'FAIL', 'LOST')

    def test_scan_count_phase_in_source(self):
        src = (HERE / 'guiej.c').read_text()
        self.assertIn('phase=scan-count rc=92', src)

    def test_job_limits_and_draft(self):
        text = (HERE / 'GUESTJOBS-draft.txt').read_text()
        jobs = [json.loads(line[7:]) for line in text.splitlines() if line.startswith('GUESTQ ')]
        self.assertIn('ROUND tf13\n', text)
        self.assertIn('GUESTJOBS-C-draft.txt', text)
        self.assertEqual([job['id'] for job in jobs],
                         [leg for leg in stage.runnable_legs('qemu') if leg not in stage.UPGRADE])
        self.assertEqual(stage.LOCAL_STAGE, HERE / 'stage-local/stage')
        destinations = stage.remote_destinations('rig12')
        machines = ['box3', 'remote'] * 5 + ['remote']
        self.assertEqual([job['machine'] for job in jobs], machines)
        for job in jobs:
            with self.subTest(leg=job['id']):
                command = f'{destinations[job["machine"]]}/leg.ps1'
                self.assertGreaterEqual(job['max_minutes'], 125)
                self.assertEqual(job['command'], command)
                self.assertEqual(job['args'], [job['id']])
                self.assertEqual(job['bases'], [stage.BASE, stage.CD])
                self.assertEqual((job['owner'], job['release_blocking']), ('treefreeze', False))

    def test_remote_stage_destinations(self):
        self.assertEqual(stage.remote_destinations('rig8'), {
            'box3': 'C:/remote-usage/scratch/treefreeze/rig8/stage',
            'remote': 'D:/remote-usage/scratch/treefreeze/rig8/stage',
        })
        for name in ('', '..', 'rig8/stage', r'rig8\stage', 'D:rig8', 'rig 8', 'rig8.'):
            with self.subTest(name=name), self.assertRaises(ValueError):
                stage.remote_destinations(name)

    @unittest.skipUnless(shutil.which('powershell'), 'requires Windows PowerShell')
    def test_remote_leg_root_guard(self):
        # Parse the full wrapper and run its path selection without booting.
        script = r"""
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$tokens = $null
$errors = $null
$path = (Get-Item -LiteralPath 'leg.ps1').FullName
$ast = [System.Management.Automation.Language.Parser]::ParseFile($path, [ref]$tokens, [ref]$errors)
if ($errors) { throw ($errors | Out-String) }
$branch = $ast.EndBlock.Statements | Where-Object {
    $_ -is [System.Management.Automation.Language.IfStatementAst] -and $_.ElseClause
}
$route = [scriptblock]::Create($branch.Extent.Text)
$c = 'C:/remote-usage'
$d = 'D:/remote-usage'
$rel = '/scratch/treefreeze/rig8/stage'
$cases = @(
    @('box3', $c, "$d$rel", $null),
    @('box3', $d, "$d$rel", $null),
    @('remote', $c, "$c$rel", $null),
    @('remote', $d, "$c$rel", $null),
    @('box3', 'C:/remote-usage/droot', "$d$rel", $null),
    @('remote', '', "$d$rel", $null),
    @('local', $d, "$d$rel", $null),
    @('box3', $c, "$c/scratch/other/rig8/stage", $null),
    @('remote', $d, "$d/scratch/treefreeze/rig8/nested/stage", $null),
    @('remote', $d, "$d/scratch/treefreeze/../stage", $null),
    @('remote', $d, "$d/scratch/treefreeze/rig9/stage", $d, 'e-late-cli'),
    @('remote', $d, "$d/scratch/treefreeze/rig9c/stage", $d, 'c-uas-device'),
    @('box3', $c, "$c/scratch/treefreeze/rig9c/stage", $null, 'c-uas-disk'),
    @('box3', $c, "$c/scratch/treefreeze/rig9/stage", $null, 'e-late-cli'),
    @('remote', $c, "$c/scratch/treefreeze/rig9/stage", $null, 'e-late-cli')
)
foreach ($leg in 'a-bot-disk', 'a-bot-disk-cli', 'a-uas-disk-cli', 'b-held-stop', 'd-bot-uas') {
    $cases += ,@('box3', $c, "$c/scratch/treefreeze/rig9/stage", $c, $leg)
    $cases += ,@('remote', 'D:\remote-usage\', "$d/scratch/treefreeze/rig9/stage", $d, $leg)
    $cases += ,@('local', '', 'E:/rdc-usb-scratch/treefreeze/rig/rig9/stage', $null, $leg)
}
foreach ($case in $cases) {
    $env:GUESTQ_MACHINE, $env:GUESTQ_RROOT, $stage, $expected, $leg = $case
    $late = $leg -eq 'e-late-cli'
    $upgrade = $leg -like 'c-uas-*'
    try {
        . $route
    } catch {
        if ($expected) { throw }
        continue
    }
    $baseName = if ($upgrade) { 'win98-clean.qcow2' } else { 'w98se-nonusb.qcow2' }
    $model = if ($upgrade) { 'scratch/treefreeze/rdc-models2/bin' }
             elseif ($late) { 'scratch/stall120/qhub2/bin' } else { 'tools/qemu' }
    if (!$expected -or $root -ne $expected -or $vm -ne "$expected/vm/treefreeze" -or
        $base -ne "$expected/bases/$baseName" -or $cdrom -ne "$expected/bases/win98se-4.10.2222.iso" -or
        $python -ne "$expected/tools/python/python.exe" -or $qemuDir -ne "$expected/$model") {
        throw "Unexpected route for $env:GUESTQ_MACHINE ($env:GUESTQ_RROOT) at $stage"
    }
}
$env:GUESTQ_MACHINE = 'local'
$env:GUESTQ_RROOT = $d
Remove-Variable root -ErrorAction SilentlyContinue
$local = 'E:/rdc-usb-vm'
$localPython = [IO.Path]::Combine($env:USERPROFILE, 'scoop/apps/python/current/python.exe')
foreach ($case in @(@('stage-local', 'qhub2'), @('rig9', 'qhub2'),
                   @('stage-local-c', 'rdc-models2'), @('rig9c', 'rdc-models2'))) {
    $name, $model = $case
    $stage = "E:/rdc-usb-scratch/treefreeze/rig/$name/stage"
    $late = $model -eq 'qhub2'
    $upgrade = !$late
    . $route
    $localBase = if ($upgrade) { "$local/nvme34t/cxG2-remote-qa/bases/win98-clean.qcow2" }
                 else { "$local/bases/w98se-nonusb.qcow2" }
    if ((Get-Variable root -ErrorAction SilentlyContinue) -or $vm -ne "$local/treefreeze" -or
        $base -ne $localBase -or $cdrom -ne "$local/9x/media/win98se-4.10.2222.iso" -or
        $python.Replace('\','/') -ne $localPython.Replace('\','/') -or
        $qemuDir -ne "$local/qemu-models/$model/bin") {
        throw "Bad local route: $name"
    }
}
exit 0
"""
        encoded = base64.b64encode(script.encode('utf-16-le')).decode('ascii')
        result = subprocess.run(['powershell', '-NoProfile', '-NonInteractive', '-EncodedCommand', encoded],
                                cwd=HERE, capture_output=True, timeout=30)
        self.assertEqual(result.returncode, 0, (result.stdout + result.stderr).decode(errors='replace'))
        self.assertIn("$env:RDCU_QEMU_ACCEL = 'tcg'", (HERE / 'leg.ps1').read_text())
        args = run_treefreeze.e0.PROFILES['98se']['hw']
        effective, reason = run_treefreeze.q.accel_args('qemu-system-x86_64.exe', args,
                                                       env={'RDCU_QEMU_ACCEL': 'tcg'}, guest='98se')
        self.assertEqual(reason, 'tcg forced')
        self.assertEqual(effective, args)
        self.assertFalse(any('whpx' in arg for arg in effective))

    def test_manifest_current(self):
        stage.assets(HERE)


class LegD(Check):
    def test_second_stop(self):
        base = receipt('d-bot-uas')
        refused = rows_where(base, ('RESULT2 ', 'RESULT_LINE2 '), lambda r: r.replace(
            'Windows has stopped QEMU HARDDISK (G:).',
            'The device list changed; nothing was stopped. Look at the tree again.'))
        self.verdict(refused, 'FAIL', 'refused')
        self.verdict(dict(copy.deepcopy(base), detach=dict(base['detach'], done=False)), 'FAIL', 'unplug')
        self.verdict(dict(copy.deepcopy(base), detach=dict(base['detach'], shot_tick=1)), 'FAIL', 'checkpoint')
        self.verdict(dict(copy.deepcopy(base), detach=dict(base['detach'], id='uas')), 'FAIL', 'unplug')
        self.assertNotEqual(verdict.evaluate(edit(base, 'MOUNTED2 G:', 'MOUNTED2 F:'))[0], 'PASS')
        self.verdict(drop(base, 'DISPATCH'), 'FAIL', 'dispatch')
        self.verdict(drop(base, 'DRIVE_GONE2'), 'FAIL', 'gone2')
        self.verdict(drop(base, 'DEVCHANGE'), 'FAIL', 'dev-before')
        # FIRST_GONE is context only on 98 SE now; dropping it changes nothing
        self.verdict(drop(base, 'FIRST_GONE'), 'PASS')
        self.assertNotIn('confirm2', base['screenshots'])

    def test_timing_one_clock(self):
        base = receipt('d-bot-uas')
        i = next(i for i, r in enumerate(base['markers']) if r.startswith('ANSWER2 '))
        self.verdict(delay(base, i, base['detach']['del_host_s'] + 1.6), 'FAIL', 'over 1.5 s')
        j = next(i for i, r in enumerate(base['markers']) if r.startswith('DISPATCH '))
        self.verdict(delay(base, j, base['detach']['del_host_s'] + 1.51), 'FAIL', 'over 1.5 s')
        self.verdict(dict(copy.deepcopy(base), detach=dict(base['detach'], f11_host_s=None)), 'FAIL', 'F11 time')

    def test_node_and_race(self):
        base = receipt('d-bot-uas')
        child = 'RDCUUAS\\IOSDISK\\X98UAS01'
        parent = rows_where(base, 'DISPATCH', lambda r: r.replace('id=' + child, 'id=' + usb_id('uas')))
        self.verdict(parent, 'FAIL', 'TARGET2')
        t2 = rows_where(base, 'TARGET', lambda r: r.replace(' 2 1 disk ', ' 2 9 disk '))
        self.verdict(t2, 'FAIL', 'beyond its scan')
        quiet = receipt('d-bot-uas', counts=dict(before=4, ack=4, dispatch=4, preanswer=4, answer=7, result=7))
        self.verdict(quiet, 'RACE-NOT-REACHED', 'second click')
        self.verdict(rows_where(base, 'DEVWATCH', lambda r: r.replace('00000E44', '00000001')),
                     'RACE-NOT-REACHED', 'not observable')

    def test_guest_media(self):
        with tempfile.TemporaryDirectory() as tmp:
            for leg in stage.LEGS:
                folder = Path(tmp) / leg
                phase = stage.guest_media(folder, leg, HERE, 'abc123')
                cfg = (folder / 'GUICFG.TXT').read_bytes().decode('ascii').split('\r\n')
                disk, row, operation, held, upgrade, _ = stage.LEGS[leg]
                self.assertEqual(cfg[:9], [disk, row, stage.model(leg), stage.SERIAL[disk], operation,
                                           'held' if held else 'unheld', phase, leg, 'abc123'])
                if leg in stage.SECOND:
                    d2, r2 = stage.SECOND[leg]
                    self.assertEqual(cfg[9:12], [d2, r2, stage.SERIAL[d2]])
                else:
                    self.assertEqual(cfg[9:12], [stage.SERIAL[d] for d in stage.LATER[leg]] + ['-']
                                     if leg in stage.LATER else ['-', '-', '-'])
            with self.assertRaises(ValueError):
                stage.guest_media(Path(tmp) / 'x', 'a-bot-disk', HERE, 'bad id!')
        self.assertEqual([d['id'] for d in run_treefreeze.devices('uas', 1)], ['uas', 'disk'])


class Round4(Check):
    def test_target_joined_to_chain(self):
        disk = receipt('a-bot-disk')
        child = 'RDCUMS\\GENDISK\\X98BOT01'
        both = ('TARGET', 'ITEMID')
        child_row = rows_where(disk, both, lambda r: r.replace(usb_id('bot'), child))
        self.verdict(child_row, 'FAIL', 'zero separate disk rows')
        dev = receipt('a-bot-device')
        wrong = rows_where(dev, both, lambda r: r.replace(usb_id('bot'), child))
        self.verdict(wrong, 'FAIL', 'not the USB device')
        other = rows_where(disk, both, lambda r: r.replace('X98BOT01', 'X98OTHER'))
        self.verdict(other, 'FAIL', 'one owning USB port')

    def test_ntmp_owner_and_started(self):
        base = receipt('a-bot-disk')
        owner = rows_where(base, 'LIVE', lambda r: r.replace('owner=rdcumsc.sys', 'owner=usbstor.sys'))
        self.verdict(owner, 'FAIL', 'owned by rdcumsc.sys')
        stopped = rows_where(base, 'CONTROLLER', lambda r: r.replace('status=0000000A', 'status=00000002'))
        self.verdict(stopped, 'FAIL', 'started')
        problem = rows_where(base, 'CONTROLLER', lambda r: r.replace('problem=0', 'problem=10'))
        self.verdict(problem, 'FAIL', 'problem-free')

    def test_rig_package_pin_preferred(self):
        base = receipt('a-bot-disk')
        with tempfile.TemporaryDirectory() as tmp:
            pin = Path(tmp) / 'package.pin'
            with patch.object(stage, 'PACKAGE_PIN_FILE', pin):
                write_test_pin(pin, PIN)
                self.verdict(base, 'PASS')
                write_test_pin(pin, dict(PIN, **{'rdcuxhci.sys': '3' * 64}))
                self.verdict(base, 'FAIL', "differs from the rig's package.pin")

    def test_heading_only_selected_letter(self):
        base = receipt('a-bot-disk')
        both = rows_where(base, 'CONFIRM_LINE ', lambda r: r.replace('(F:)?', '(F:, G:)?'))
        self.verdict(both, 'FAIL', 'instead of only F:')

    def test_result_line_block(self):
        base = receipt('a-bot-disk')
        i = next(i for i, r in enumerate(base['markers']) if r.startswith('RESULT_LINE '))
        moved = copy.deepcopy(base)
        row = moved['markers'].pop(i)
        moved['markers'].insert(5, row)
        self.verdict(moved, 'FAIL', 'result lines')
        mismatch = rows_where(base, 'RESULT_LINE ', lambda r: r.replace('(F:).', '(F:). Extra.'))
        self.verdict(mismatch, 'FAIL', 'does not match its RESULT_LINE')

    def test_hold_hit_after_answer_only(self):
        base = receipt('b-held-stop')
        i = next(i for i, r in enumerate(base['markers']) if r.startswith('ANSWER '))
        early = copy.deepcopy(base)
        early['rendezvous'][0]['host_s'] = early['marker_host_s'][i] - 0.5
        self.verdict(early, 'NOT-HELD', 'after the answer')

    def test_runentry_and_case(self):
        base = receipt('a-bot-disk')
        stale = insert(base, 12, 'RUNENTRY 1105 ' + '4' * 64 + ' C:\\E0\\E0HELP.EXE')
        self.verdict(stale, 'PASS')
        case = rows_where(base, 'RUNHELP', lambda r: r.replace('C:\\E0\\E0HELP.EXE', 'c:\\e0\\e0help.exe'))
        self.verdict(case, 'PASS')
        case = rows_where(base, 'IMAGE ', lambda r: r.replace('C:\\USBTEST\\RDCUTR32.EXE', 'c:\\usbtest\\rdcutr32.exe'))
        self.verdict(case, 'PASS')

    def test_probe_reply_inside_and_dialog(self):
        base = receipt('b-stop')
        seen = int(next(r for r in base['markers'] if r.startswith('RESULT_SEEN ')).split()[1])
        begin = int(next(r for r in base['markers'] if r.startswith('STOP_BEGIN ')).split()[1])
        out = copy.deepcopy(base)
        rows = []
        for r in out['markers']:
            if r.startswith('PROBE stop'):
                parts = r.split()
                if int(parts[3]) >= begin:
                    parts[5] = str(seen - int(parts[3]) + 5)   # every reply after RESULT_SEEN
                r = ' '.join(parts)
            rows.append(r)
        out['markers'] = rows
        self.assertNotEqual(verdict.evaluate(out)[0], 'PASS')
        dlg = rows_where(drop(base, 'STOP_PENDING '), 'PROBE stop', lambda r: r[:-1] + '1')
        self.verdict(dlg, 'COMPLETED-BEFORE-SAMPLING', 'in-flight reply')

    def test_guest_source_rules(self):
        src = (HERE / 'guiej.c').read_text()
        cp = src[src.index('static int checkpoint('):src.index('static int has_token(')]
        self.assertIn('0x8000', cp)          # waits for F11 key-up
        rd = src[src.index('static int read_descriptors(void)'):src.index('/* ---- the legs')]
        self.assertNotIn('GetMenuState', rd)
        self.assertNotIn('strlen(previous) &&', rd)
        post = rd.index('IDM_DESCRIPTORS, 0)')
        self.assertLess(rd.index('probe("desc", 2)', post), rd.index('soft_text(details', post))
        rs = src[src.index('static int run_stop('):src.index('static int soft_text(char *out, DWORD cap)' + chr(10) + '{')]
        # first stop: ANSWER journaled before the click is posted; second: preanswer count first
        self.assertLess(rs.index('ANSWER%s'), rs.index('click_default(confirmation, 1)'))
        second = rs.index('} else {')
        self.assertLess(rs.index('dev_mark("preanswer")', second), rs.index('click_default(confirmation, 1)', second))
        self.assertIn('WM_DEVICECHANGE', src)
        hold = (HERE / 'guest_hold.h').read_text()
        self.assertLess(hold.index('set_inject(0x02230000UL));'), hold.index('hold_release_tick = GetTickCount();'))


def index_of(result, prefix):
    return next(i for i, r in enumerate(result['markers']) if r.startswith(prefix))


def devn(result, when, n):
    return rows_where(result, 'DEVCHANGE', lambda r: (' '.join(r.split()[:3] + [f'n={n}'] + r.split()[4:])
                                                       if r.split()[2] == when else r))


class Round5(Check):
    """Round-5 review items (rigrev4 / VERIFY-RIG-4) and the additions."""

    def test_1_race_bound_to_unplug(self):
        base = receipt('d-bot-uas')
        got = self.verdict(base, 'PASS', 'unattributed device-change broadcast')
        self.assertIn('does not prove', got[1])
        # no broadcast between the acknowledgement and the second click
        none = receipt('d-bot-uas', counts=dict(before=4, ack=4, dispatch=4, preanswer=4, answer=7, result=7))
        self.verdict(none, 'RACE-NOT-REACHED', 'second click')
        # a broadcast before the acknowledgement: 98 SE handled it before the second stop
        early = receipt('d-bot-uas', counts=dict(before=4, ack=5, dispatch=5, preanswer=6, answer=7, result=7))
        self.verdict(early, 'RACE-NOT-REACHED', 'before the detach acknowledgement')
        # host QOM must see the BOT device gone before the acknowledgement arrives
        ack = base['marker_host_s'][next(i for i, r in enumerate(base['markers'])
                                         if r.startswith('SHOTACK') and r.endswith('detach'))]
        late = dict(copy.deepcopy(base), detach=dict(base['detach'], gone_host_s=ack + 0.1, f11_host_s=ack + 0.1))
        self.verdict(late, 'FAIL', 'impossible host receipt order')
        self.verdict(dict(copy.deepcopy(base), detach=dict(base['detach'], gone_host_s=None)), 'FAIL', 'F11 time')

    def test_2_chain_binding(self):
        base = receipt('d-bot-uas')
        noanc = rows_where(base, 'ANCESTRY 1', lambda r: r.replace(XHCI, 'PCI\\VEN_8086&DEV_1E31\\3&9'))
        self.verdict(noanc, 'FAIL', 'chain 1: not under the xHCI controller')
        self.verdict(drop(base, 'ANCESTRY'), 'FAIL', 'not under the xHCI controller')
        owner = rows_where(base, 'LIVE', lambda r: r.replace('owner=rdcuas.sys', 'owner=xhciuas.sys'))
        self.verdict(owner, 'FAIL', 'owned by')
        # the class driver image hashed must be the one bound to that chain's device
        unbound = rows_where(base, 'ACTIVE', lambda r: r.replace(f'id={usb_id("uas")}', 'id=' + XHCI))
        self.assertNotEqual(verdict.evaluate(unbound)[0], 'PASS')
        other = rows_where(base, 'ACTIVE', lambda r: r.replace(f'{DRV}rdcuas.sys', f'{DRV}rdcumsc.sys'))
        self.assertNotEqual(verdict.evaluate(other)[0], 'PASS')

    def test_3_hold_stamps(self):
        base = receipt('b-held-stop')
        i = index_of(base, 'ANSWER ')
        self.assertLess(i, index_of(base, 'STOP_BEGIN '))
        late_arm = rows_where(base, 'HOLD_ARM', lambda r: r.replace(r.split()[1], str(int(r.split()[1]) + 99999)))
        self.verdict(late_arm, 'NOT-HELD')

    def test_4_identity(self):
        base = receipt('a-bot-disk')
        item = rows_where(base, 'ITEMID', lambda r: r.replace('X98BOT01', 'X98OTHER')
                          if r.split()[2:4] == ['1', '2'] else r)
        self.verdict(item, 'FAIL', 'one owning USB port')
        longer = rows_where(base, ('USBID', 'LIVE', 'ACTIVE'), lambda r: r.replace(
            usb_id('bot'), usb_id('bot') + 'X'))
        self.verdict(longer, 'FAIL', 'does not carry the serial X98BOT01')
        pair = receipt('d-bot-uas')
        same = rows_where(pair, 'USBID', lambda r: r.replace(usb_id('uas'), usb_id('bot'))
                          if r.split()[2] == '2' else r)
        self.verdict(same, 'FAIL', 'chain 2')

    def test_5_short_and_prehandler(self):
        base = receipt('b-stop')
        begin = int(next(r for r in base['markers'] if r.startswith('STOP_BEGIN ')).split()[1])
        keep = [i for i, r in enumerate(base['markers'])
                if not (r.startswith('PROBE stop') and int(r.split()[3]) >= begin)]
        short = copy.deepcopy(base)
        short['markers'] = [base['markers'][i] for i in keep]
        short['marker_host_s'] = [base['marker_host_s'][i] for i in keep]
        short['markers'] = [f'RESULT_SEEN {begin + 300}' if r.startswith('RESULT_SEEN ') else
                            f'WORK_SEEN stop {begin + 300}' if r.startswith('WORK_SEEN ') else r
                            for r in short['markers']]
        # renumber the remaining probes
        n = 0
        for k, r in enumerate(short['markers']):
            if r.startswith('PROBE '):
                n += 1
                parts = r.split()
                parts[2] = str(n)
                short['markers'][k] = ' '.join(parts)
        short = drop(short, ('STOP_PENDING ', 'STOP_COMPLETE '))
        self.verdict(short, 'COMPLETED-BEFORE-SAMPLING', 'devnode completion')
        # a pre-handler answer (flag 2) is never counted, slow or not
        desc = receipt('b-descriptors')
        slow2 = rows_where(desc, 'PROBE desc', lambda r: ' '.join(r.split()[:4] + ['0', '900', '2'])
                           if r.endswith(' 2') else r)
        self.verdict(slow2, 'COMPLETED-BEFORE-SAMPLING', 'No independent in-flight observation')
        only2 = rows_where(desc, 'PROBE desc', lambda r: r[:-1] + '2')
        self.verdict(only2, 'COMPLETED-BEFORE-SAMPLING', 'No independent in-flight observation')

    def test_6_lows(self):
        src = (HERE / 'guiej.c').read_text()
        self.assertIn('phase=f11-stuck-before rc=89', src)
        self.assertIn('phase=f11-stuck-after rc=89', src)
        sd = src[src.index('quietLog = 1;'):src.index('dev_mark("preanswer")')]
        self.assertNotIn('checkpoint(', sd)
        base = receipt('a-bot-disk')
        back = copy.deepcopy(base)
        back['marker_host_s'][20] = back['marker_host_s'][19] - 0.5
        self.verdict(back, 'FAIL', 'go backwards')
        self.verdict(rows_where(base, 'HELPER_IMAGE', lambda r: r.replace('count=1', 'count=2')),
                     'FAIL', 'not single')
        self.verdict(rows_where(base, 'HELPER_IMAGE', lambda r: r.replace(' count=1', '')), 'FAIL', 'not single')

    def test_confirm_text_records(self):
        base = receipt('d-bot-uas')
        self.assertNotIn('confirm2', base['screenshots'])
        self.verdict(drop(base, 'CONFIRMDLG2'), 'FAIL', 'dlg2')
        self.verdict(drop(base, 'CONFIRMDLG '), 'FAIL', 'dlg')
        wrong = rows_where(base, 'CONFIRMDLG2', lambda r: r.replace('IOSDISK\\X98UAS01', 'IOSDISK\\X98OTHER'))
        self.verdict(wrong, 'FAIL', 'not the stopped node')
        first = rows_where(base, 'CONFIRMDLG ', lambda r: r.replace('GENDISK\\X98BOT01', 'GENDISK\\X98UAS01'))
        self.verdict(first, 'FAIL', 'not the stopped node')
        owner = rows_where(base, 'CONFIRMDLG ', lambda r: r.replace('owner=00000C2C', 'owner=00000000'))
        self.verdict(owner, 'FAIL', 'not owned by the Tree window')
        same = rows_where(base, 'CONFIRMDLG2', lambda r: r.replace('hwnd=00000D60', 'hwnd=00000D40'))
        self.verdict(same, 'FAIL', 'two dialogs in order')
        i = index_of(base, 'CONFIRMDLG2')
        moved = copy.deepcopy(base)
        row = moved['markers'].pop(i)
        moved['markers'].insert(index_of(base, 'ANSWER2 '), row)
        self.verdict(moved, 'FAIL', 'out-of-order')
        apart = insert(base, index_of(base, 'CONFIRMDLG ') + 1, 'FOREGROUND 1 phase=x ok=1')
        self.verdict(apart, 'FAIL', 'not with its text')
        src = (HERE / 'guiej.c').read_text()
        cr = src[src.index('static int capture_confirmation('):src.index('static void confirm_record(')]
        self.assertIn('GetWindowText', src)          # read from the live dialog, never OCR
        self.assertIn('GW_OWNER', cr)


class LegE(Check):
    def test_pass(self):
        got = self.verdict(receipt('e-late-cli'), 'PASS', 'exit 0')
        self.assertIn('refusal not reproduced', got[1])
        self.assertIn('never prove', got[1])        # E5: the historical exit 1 is only supported or not

    def test_not_reached(self):
        self.verdict(receipt_cli('e-late-cli', letters=('F:', 'F:')), 'SCENARIO-NOT-REACHED', 'kept its letter')

    def test_refusal_and_other_failure(self):
        # the product wraps at 79 columns: the stored lines join to the product's sentence
        lines = ['The device list changed; nothing was stopped. Look at the', 'tree again.']
        got = self.verdict(receipt_cli('e-late-cli', out2=lines, code2=1, gone2=0), 'FAIL', 'refusal: yes')
        self.assertIn('refusal reproduced on the candidate', got[1])
        self.assertIn('exit 1', got[1])
        self.assertIn('product finding', got[1])
        got = self.verdict(receipt_cli('e-late-cli', out2=['Access is denied.'], code2=2, gone2=0),
                           'FAIL', 'refusal: no')
        self.assertIn('Access is denied.', got[1])
        self.verdict(receipt_cli('e-late-cli', gone2=0), 'FAIL', 'gone=0')

    def test_setup_and_binding(self):
        base = receipt('e-late-cli')
        self.verdict(rows_where(base, 'CLI_EXIT1', lambda r: r.replace('code=0', 'code=1')), 'FAIL', 'setup stop')
        self.verdict(rows_where(base, 'CLI_GONE1', lambda r: r.replace('gone=1', 'gone=0')), 'FAIL', 'setup stop')
        self.verdict(rows_where(base, 'CLI_BEGIN2', lambda r: r.replace('id=USB', 'id=XUSB')), 'FAIL',
                     'names XUSB')
        wrong = rows_where(base, 'CONFIRMDLG2', lambda r: r.replace('SDS1', 'SDS2'))
        self.verdict(wrong, 'FAIL', 'not the stopped node')
        self.verdict(dict(copy.deepcopy(base), unplug=None), 'FAIL', 'host unplug')
        self.verdict(dict(copy.deepcopy(base), plug=dict(done=False)), 'FAIL', 'host plug')
        self.verdict(drop(base, 'CLI_EXIT2'), 'FAIL', 'exit2')
        self.verdict(drop(base, 'LETTERS'), 'FAIL', 'letters')
        shot = copy.deepcopy(base)
        del shot['screenshots']['plug-all']
        self.verdict(shot, 'FAIL', 'screenshot missing: plug-all')
        self.verdict(rows_where(base, 'HELPER_IMAGE', lambda r: r.replace('count=1', 'count=2')),
                     'FAIL', 'not single')

    def test_media_and_runner(self):
        self.assertEqual([d['id'] for d in run_treefreeze.devices('s2', 2, late_cli=True)], ['s2'])
        self.assertEqual(run_treefreeze.devices('s3', 3, late_cli=True)[0]['port'], '6')
        self.assertEqual(run_treefreeze.devices('s1', 0, late_cli=True)[0]['port'], '1.1')
        self.assertEqual(run_treefreeze.devices('uas', 1, late_cli=True)[0]['port'], '1.3')
        self.assertEqual(run_treefreeze.devices('s1', 0, late_cli=True)[0]['serial'], 'SDS1')
        src = (HERE / 'GUIRUN.VBS').read_text()
        self.assertIn('" cli "', src)


def last_index(result, prefix):
    return max(i for i, r in enumerate(result['markers']) if re.match(prefix, r))


def change_row(result, index, change):
    out = copy.deepcopy(result)
    out['markers'][index] = change(out['markers'][index])
    return out


def guiej_slice(first, last):
    src = (HERE / 'guiej.c').read_text()
    return src[src.index(first):src.index(last, src.index(first))]


def compile_guest_test(source):
    msvc = os.environ.get('RDCU_MSVC6')
    if not msvc:
        settings = (HERE.parent.parent / 'postsplit' / 'build-env.txt').read_text().splitlines()
        msvc = next(line.split('=', 1)[1] for line in settings if line.startswith('RDCU_MSVC6='))
    kit = Path(msvc)
    vc = kit / 'VC98'
    env = dict(os.environ, INCLUDE=str(vc / 'Include'), LIB=str(vc / 'Lib'))
    env['PATH'] = os.pathsep.join((str(vc / 'Bin'), str(kit / 'Common' / 'MSDev98' / 'Bin'), env['PATH']))
    with tempfile.TemporaryDirectory() as tmp:
        Path(tmp, 'test.c').write_text(source)
        built = subprocess.run([str(vc / 'Bin' / 'cl.exe'), '/nologo', '/W3', '/WX', '/MT', '/Fetest.exe',
                                'test.c', 'user32.lib', '/link', '/incremental:no'],
                               cwd=tmp, env=env, capture_output=True, text=True, timeout=20)
        if built.returncode:
            raise AssertionError(built.stdout + built.stderr)
        subprocess.run([str(Path(tmp, 'test.exe'))], cwd=tmp, check=True, timeout=10)


def tick_of(result, prefix):
    return int(result['markers'][index_of(result, prefix)].split()[1])


class Round7(Check):
    """Round-7 items D1, D2, E1-E5, B1, B2 and L (rigrev5-REVIEW, VERIFY-RIG-5)."""

    # ---- D1: the confirmation record is the live dialog's -----------------------------------
    def test_d1_confirmation_record_is_live_capture(self):
        base = receipt('d-bot-uas')
        self.verdict(base, 'PASS')
        closed = rows_where(base, 'CONFIRMDLG2', lambda r: r.replace('owner=00000C2C', 'owner=00000000')
                            .replace('pid=4294', 'pid=0'))
        self.verdict(closed, 'FAIL', 'PID is zero')          # a closed dialog read after the click
        self.verdict(rows_where(base, 'CONFIRMDLG2', lambda r: r.replace('pid=4294', 'pid=0')),
                     'FAIL', 'PID is zero')
        self.verdict(rows_where(base, 'CONFIRMDLG2', lambda r: r.replace('hwnd=00000D60', 'hwnd=00000000')),
                     'FAIL', 'HWND is zero')
        self.verdict(rows_where(base, 'CONFIRMDLG2', lambda r: r.replace('pid=4294', 'pid=4295')),
                     'FAIL', 'differs from Tree PID')
        self.verdict(rows_where(base, 'CONFIRMDLG2', lambda r: r.replace('owner=00000C2C', 'owner=00000000')),
                     'FAIL', 'not owned by the Tree window')
        self.verdict(rows_where(base, 'CONFIRMDLG2', lambda r: r.replace('owner=00000C2C', 'owner=00000C30')),
                     'FAIL', 'not owned by the Tree window')
        first = rows_where(base, 'CONFIRMDLG ', lambda r: r.replace('pid=4294', 'pid=0'))
        self.verdict(first, 'FAIL', 'PID is zero')
        # the tick is the live capture's, not the emission time after ANSWER2
        answer2, dispatch = tick_of(base, 'ANSWER2 '), tick_of(base, 'DISPATCH ')
        late = rows_where(base, 'CONFIRMDLG2', lambda r: ' '.join([r.split()[0], str(answer2 + 700)] + r.split()[2:]))
        self.verdict(late, 'FAIL', 'outside its invoke-to-answer stage')
        early = rows_where(base, 'CONFIRMDLG2', lambda r: ' '.join([r.split()[0], str(dispatch - 1)] + r.split()[2:]))
        self.verdict(early, 'FAIL', 'outside its invoke-to-answer stage')

    def test_d1_guest_snapshots_before_the_click(self):
        rs = guiej_slice('static int run_stop(', 'static int soft_text(char *out, DWORD cap)' + chr(10) + '{')
        self.assertLess(rs.index('capture_confirmation(confirmation, &saved)'), rs.index('click_default(confirmation, 1)'))
        second = rs.index('} else {')
        self.assertLess(rs.index('click_default(confirmation, 1)', second), rs.index('confirm_record(suffix, &saved, id)', second))
        self.assertLess(rs.index('ANSWER%s', second), rs.index('confirm_record(suffix, &saved, id)', second))
        record = guiej_slice('static void confirm_record(', 'static void dev_receipts(void);')
        for live_query in ('GetWindow(', 'GetWindowThreadProcessId', 'GetTickCount() - ', 'read_dialog'):
            self.assertNotIn(live_query, record)       # nothing of the live (maybe closed) dialog is read
        capture = guiej_slice('static int capture_confirmation(', 'static void confirm_record(')
        for field in ('record->tick', 'record->dialog', 'record->owner', 'record->pid', 'record->body'):
            self.assertIn(field, capture)
        self.assertIn('saved.pid != treePid || saved.owner != mainWindow', rs)

    # ---- D2: the unplug broadcast, keyed as far as 98 SE allows --------------------------------
    def test_d2_broadcasts_are_keyed_or_ambiguous(self):
        bot, uas = (0x8004, 2, 1 << 5, 0), (0x8004, 2, 1 << 6, 0)

        def ledger(*window):
            return LEDGER[:4] + list(window) + LEDGER[6:]
        node = (7, NODES, 0, 0)
        keyed = self.verdict(receipt('d-bot-uas', ledger=ledger(node, bot)), 'PASS', 'volume-removal broadcast')
        self.assertNotIn('unattributed', keyed[1])
        self.verdict(receipt('d-bot-uas', ledger=ledger(node, node)), 'PASS', 'unattributed device-change')
        for label, entry in (('UAS stop volume removal', uas), ('arrival', (0x8000, 2, 1 << 6, 0)),
                             ('BOT and UAS together', (0x8004, 2, (1 << 5) | (1 << 6), 0)),
                             ('device interface', (0x8004, 5, 0, 0)), ('media flag', (0x8004, 2, 1 << 5, 2))):
            with self.subTest(label=label):
                got = self.verdict(receipt('d-bot-uas', ledger=ledger(node, entry)), 'RACE-NOT-REACHED', 'ambiguous')
                self.assertIn('otherwise every receipt is present', got[1])
        self.verdict(receipt('d-bot-uas', ledger=ledger(bot, bot), counts=dict(before=4, ack=5, dispatch=5, preanswer=6,
                                                                              answer=7, result=7)),
                     'RACE-NOT-REACHED', 'before the detach acknowledgement')
        base = receipt('d-bot-uas')
        self.assertNotEqual(verdict.evaluate(drop(base, 'DBT '))[0], 'PASS')
        k = index_of(base, 'DBT ')
        tampered = change_row(base, k, lambda r: ' '.join([r.split()[0], str(int(r.split()[1]) + 900)] + r.split()[2:]))
        self.assertNotEqual(verdict.evaluate(tampered)[0], 'PASS')
        proc = guiej_slice('static LRESULT CALLBACK dev_proc', 'static void dev_receipts(void)')
        for needed in ('item.event = wp', 'hdr[1]', 'hdr[3]', '0x8004'):
            self.assertIn(needed, proc)

    # ---- E1: leg E verdict binding ---------------------------------------------------------------
    def test_e1_letters_compared_directly(self):
        base = receipt('e-late-cli')
        same = receipt_cli('e-late-cli', letters=('F:', 'F:'))
        self.verdict(rows_where(same, 'LETTERS', lambda r: r.replace('changed=0', 'changed=1')), 'FAIL', 'LETTERS')
        self.verdict(rows_where(base, 'LETTERS', lambda r: r.replace('changed=1', 'changed=0')), 'FAIL', 'LETTERS')
        self.verdict(rows_where(base, 'LETTERS', lambda r: r.replace('now=H:', 'now=K:')), 'FAIL', 'LETTERS')
        self.verdict(rows_where(base, 'REMOUNT', lambda r: r.replace('S3 I:', 'S3 J:')), 'FAIL', 'distinct letters')
        self.verdict(rows_where(base, 'REMOUNT', lambda r: r.replace('UAS G:', 'UAS K:')), 'FAIL', 'UAS disk unmoved')
        self.verdict(rows_where(base, 'CLI_GONE1', lambda r: r.replace(' F:', ' H:')), 'FAIL', 'CLI_GONE1 names')
        self.verdict(rows_where(base, 'CLI_GONE2', lambda r: r.replace(' H:', ' F:')), 'FAIL', 'CLI_GONE2 names')
        self.verdict(rows_where(base, 'CLI_INITIAL', lambda r: r.replace('S1=F:', 'S1=K:')), 'FAIL', 'mounted letter')

    def test_e1_answer_confirmation_and_exit_bound_to_the_launched_process(self):
        base = receipt('e-late-cli')
        self.verdict(rows_where(base, 'CLI_ANSWER2', lambda r: r.replace('pid=5002', 'pid=5999')), 'FAIL', 'answer')
        self.verdict(rows_where(base, 'CLI_ANSWER2', lambda r: r.replace('hwnd=00000F20', 'hwnd=00000F21')),
                     'FAIL', 'answer')
        self.verdict(drop(base, 'CLI_ANSWER2'), 'FAIL', 'answer2')
        self.verdict(drop(base, 'CLI_ANSWER1'), 'FAIL', 'answer1')
        self.verdict(receipt_cli('e-late-cli', dlg_pid=4242), 'FAIL', 'belongs to process 4242')
        self.verdict(receipt_cli('e-late-cli', exit_pid=999), 'FAIL', 'exit record is for process 999')
        self.verdict(rows_where(base, 'CONFIRMDLG1', lambda r: r.replace('pid=5001', 'pid=5002')), 'FAIL',
                     'setup stop of S1 failed')
        begin = tick_of(base, 'CLI_BEGIN2 ')
        self.verdict(rows_where(base, 'CONFIRMDLG2', lambda r: ' '.join([r.split()[0], str(begin - 5)] + r.split()[2:])),
                     'FAIL', 'outside begin-to-answer')
        self.verdict(rows_where(base, 'CLI_BEGIN2', lambda r: r.replace('/eject', '/stop')), 'FAIL', 'command line')

    def test_e1_post_remount_scan_joined_and_phases_kept_apart(self):
        base = receipt('e-late-cli')
        i = last_index(base, r'ANCESTRY \d+ 1 ')
        self.verdict(change_row(base, i, lambda r: r.replace(XHCI, 'PCI\\X')), 'FAIL', 'not under the xHCI controller')
        self.verdict(insert(base, i + 1, 'ANCESTRY 9000 1 ' + ROOTHUB), 'FAIL', 'not under the xHCI controller')
        j = last_index(base, r'LIVE \d+ id=' + re.escape(usb_id('s1')) + r' \| class=USB')
        self.verdict(change_row(base, j, lambda r: r.replace('owner=rdcumsc.sys', 'owner=xhciuas.sys')),
                     'FAIL', 'owned by rdcumsc.sys')
        self.verdict(change_row(base, j, lambda r: r.replace('problem=0', 'problem=10')), 'FAIL', 'problem-free')
        # a good later receipt for the same instance must not hide a bad first-phase one
        first = next(k for k, r in enumerate(base['markers']) if r.startswith('LIVE ') and usb_id('s1') in r)
        self.verdict(change_row(base, first, lambda r: r.replace('owner=rdcumsc.sys', 'owner=xhciuas.sys')),
                     'FAIL', 'owned by')

    # ---- E2: exact, complete output and three-way classification ------------------------------------
    def test_e2_complete_output_and_classification(self):
        lines = ['line %02d %s' % (k, 'x' * 60) for k in range(8)]            # several 240-byte chunks
        got = self.verdict(receipt_cli('e-late-cli', out2=lines, code2=2, gone2=0), 'FAIL', 'refusal: no')
        self.assertIn('line 07', got[1])
        self.assertGreater(sum(r.startswith('CLI_RAW2') for r in receipt_cli('e-late-cli', out2=lines)['markers']), 1)
        self.verdict(receipt_cli('e-late-cli', size=5), 'FAIL', 'bytes')
        self.verdict(receipt_cli('e-late-cli', digest='0' * 64), 'FAIL', 'differs from the guest')
        long = receipt_cli('e-late-cli', out2=lines, code2=2, gone2=0)
        second = next(k for k, r in enumerate(long['markers']) if r.startswith('CLI_RAW2 ') and 'offset=240' in r)
        lost = copy.deepcopy(long)
        del lost['markers'][second], lost['marker_host_s'][second]
        self.verdict(lost, 'FAIL', 'not contiguous')
        self.verdict(drop(receipt('e-late-cli'), 'CLI_HASH2'), 'FAIL', 'CLI_HASH2 missing')
        empty = self.verdict(receipt_cli('e-late-cli', out2=[], code2=1, gone2=0), 'FAIL', 'evidence missing')
        self.assertNotIn('refusal: no', empty[1])
        self.verdict(receipt_cli('e-late-cli', out2=['Something else.'], code2=1, gone2=0), 'FAIL', 'refusal: no')
        self.verdict(receipt_cli('e-late-cli', out2=['The device list changed; nothing was stopped. Look at the '
                                                     'tree again.'], code2=2, gone2=0), 'FAIL', 'refusal: no')
        raw = receipt_cli('e-late-cli', out2=['bad \x07 byte'], code2=2, gone2=0)
        verdict.record_cli_outputs(raw)
        record = raw['cli_outputs']['2']
        self.assertEqual(base64.b64decode(record['raw_base64']), b'bad \x07 byte\r\n')
        self.assertEqual(record['sha256'], hashlib.sha256(b'bad \x07 byte\r\n').hexdigest())
        self.assertEqual(record['sanitized'], 'bad ? byte')
        self.assertEqual(record['code'], 2)
        broken = receipt_cli('e-late-cli', size=1)
        verdict.record_cli_outputs(broken)
        self.assertIn('error', broken['cli_outputs']['2'])
        run = guiej_slice('static int cli_eject(', '/* 0: absent. -1: ambiguous.')
        self.assertIn('if (!GetExitCodeProcess(pi.hProcess, &code))', run)
        self.assertLess(run.index('GetExitCodeProcess'), run.index('cli_output('))
        self.assertNotIn('sizeof(text) - 1', run)
        out = guiej_slice('static int cli_output(', 'static int cli_eject(')
        for needed in ('GetFileSize', 'offset == size', 'hash_tag(', 'bytes=%lu'):
            self.assertIn(needed, out)

    # ---- E3: an unchanged letter runs no second /eject -----------------------------------------------------
    def test_e3_unchanged_letter(self):
        same = receipt_cli('e-late-cli', letters=('F:', 'F:'))
        got = self.verdict(same, 'SCENARIO-NOT-REACHED', 'kept its letter')
        self.assertIn('no second /eject was run', got[1])
        self.assertFalse(any(r.startswith('CLI_BEGIN2') for r in same['markers']))
        ran = receipt('e-late-cli')
        ran = rows_where(ran, 'REMOUNT', lambda r: r.replace('S1 H:', 'S1 F:'))
        ran = rows_where(ran, 'LETTERS', lambda r: r.replace('now=H:', 'now=F:').replace('changed=1', 'changed=0'))
        self.verdict(ran, 'FAIL', 'a second /eject ran although S1 kept its letter')
        self.verdict(rows_where(same, 'CLI_EXIT1', lambda r: r.replace('code=0', 'code=1')), 'FAIL', 'setup stop')
        self.verdict(rows_where(same, 'REMOUNT', lambda r: r.replace('S3 I:', 'S3 J:')), 'FAIL', 'distinct letters')
        i = last_index(same, r'ANCESTRY \d+ 1 ')
        self.verdict(change_row(same, i, lambda r: r.replace(XHCI, 'PCI\\X')), 'FAIL', 'not under the xHCI controller')
        leg = guiej_slice('static int leg_e(', '/* Leg D: is the first disk')
        self.assertLess(leg.index('if (l1[0] == letter1[0])'), leg.index('cli_eject("2"'))

    # ---- E4: the 98 SE redirection fallback is evidence, not the confirmation --------------------------------
    def test_e4_fallback_modal(self):
        base = receipt('e-late-cli')
        cut = index_of(base, 'CONFIRMDLG1')
        for kind, title, text in (('FALLBACK', 'RDC USB Tree', 'Windows has stopped QEMU HARDDISK (F:).'),
                                  ('UNEXPECTED', 'Something', 'Other box')):
            modal = copy.deepcopy(base)
            modal['markers'] = base['markers'][:cut] + [
                f'CLI_{kind}_LINE1 5000 1 {text}', f'CLI_{kind}1 5001 pid=5001 hwnd=00000F10 title={title}',
                'ERROR 5002 phase=cli-output-fallback rc=96 failedMessage=0', 'RETURN 5003 96']
            modal['marker_host_s'] = base['marker_host_s'][:cut + 4]
            got = self.verdict(modal, 'FAIL', 'separate evidence')
            self.assertIn(text, got[1])
            self.assertIn('not taken as the confirmation', got[1])
        src = guiej_slice('static int cli_confirmation(', 'static int cli_output(')
        for needed in ('"Stop a USB device"', '"Stop "', 'These devices will stop:', 'IDOK', 'IDCANCEL', '!GetDlgItem(record->dialog, IDYES)'):
            self.assertIn(needed, src)
        run = guiej_slice('static int cli_eject(', '/* 0: absent. -1: ambiguous.')
        self.assertIn('"RDC USB Tree"', run)                    # the product's fallback box title (say_titled)
        self.assertIn('cli-output-fallback', run)
        self.assertLess(run.index('cli_confirmation(title'), run.index('click_default(dialog, 1)'))

    # ---- E5: shake3 reproduction and the stated scope --------------------------------------------------------
    def test_e5_shake3_like_sequence_and_scope(self):
        self.assertEqual(stage.disks('e-late-cli'), ['s1', 'uas'])
        self.assertEqual(stage.LATER['e-late-cli'], ('s2', 's3'))
        evidence = HERE / 'fixtures' / 'shake3-98se-plugs.jsonl'
        # host-evidence.jsonl lines 2, 17, 23-25 of the 98 SE stress retry.
        historical = [json.loads(line) for line in evidence.read_text().splitlines()]
        seen = {}
        for item in historical:
            m = re.search(r'Port ([\d.]+), Speed (\d+) Mb/s, .*ID: (\S+)$', item['line'])
            self.assertEqual(item['event'], 'plug')
            self.assertIsNotNone(m)
            seen[m[3]] = (m[1], m[2])
        self.assertEqual(run_treefreeze.E_PORT, seen)
        self.assertEqual(list(seen)[2:], ['s1', 's2', 's3'])
        usb = 'Device 0.0, Port 1.1, Speed 5000 Mb/s, Product QEMU USB MSD, ID: s1'
        self.assertTrue(run_treefreeze.usb_topology(usb, {'s1': ('1.1', '5000')})[0]['ok'])
        self.assertFalse(run_treefreeze.usb_topology(usb.replace('5000', '480'), {'s1': ('1.1', '5000')})[0]['ok'])
        self.assertFalse(run_treefreeze.usb_topology(usb, {'s2': ('5.2', '480')})[0]['ok'])
        src = (HERE / 'run_treefreeze.py').read_text()
        self.assertIn('x-split-ports=on', src)
        self.assertIn("driver='usb3-hub'", src)
        # the second /eject follows the letters at once, as shake3's did: no settle step after REMOUNT
        leg = guiej_slice('static int leg_e(', '/* Leg D: is the first disk')
        self.assertNotIn('Sleep(1000', leg[leg.index('LETTERS'):])
        refusal = self.verdict(receipt_cli('e-late-cli', out2=['The device list changed; nothing was stopped.'],
                                           code2=1, gone2=0), 'FAIL', 'refusal reproduced on the candidate')
        self.assertIn('never prove', refusal[1])
        self.assertIn('shake3', refusal[1])
        ok = verdict.evaluate(receipt('e-late-cli'))
        self.assertIn('refusal not reproduced in the shake3-like sequence', ok[1])
        self.assertIn('never prove', ok[1])

    # ---- B1: the work was in flight during a counted sample -------------------------------------------------
    def test_b1_legacy_post_is_not_descriptor_handler_start(self):
        base = receipt('b-descriptors')
        begin = tick_of(base, 'DESC_BEGIN ')
        legacy = drop(base, ('DESC_POST ', 'PROBE desc '))
        legacy = rows_where(legacy, 'DESC_BEGIN ', lambda r: f'DESC_BEGIN {begin - 300} before=320')
        i = index_of(legacy, 'DESC_SEEN ')
        legacy = insert(legacy, i, f'WORK_SEEN desc {begin}')
        legacy = insert(legacy, i, f'PROBE desc 1 {begin - 150} 1 12 0')
        self.verdict(legacy, 'COMPLETED-BEFORE-SAMPLING')
        self.verdict(base, 'COMPLETED-BEFORE-SAMPLING', 'No independent in-flight observation')
        bad = rows_where(base, 'DESC_POST ', lambda r: f'DESC_POST {begin + 5}')
        self.verdict(bad, 'FAIL', 'pane observation is inconsistent')
        rd = guiej_slice('static int read_descriptors(void)', '/* ---- the legs')
        self.assertLess(rd.index('soft_text(details'), rd.index('DESC_BEGIN'))

    def test_b1_result_box_cannot_credit_post_completion_replies(self):
        base = receipt('b-stop')
        # Legacy replies all came after the worker completed, while its result
        # box was still hidden. The old box-timed receipt would credit them.
        late = drop(base, ('STOP_COMPLETE ', 'STOP_PENDING '))
        seen = tick_of(late, 'RESULT_SEEN ')
        late = insert(late, index_of(late, 'RESULT_SEEN '), f'WORK_SEEN stop {seen}')
        self.verdict(late, 'COMPLETED-BEFORE-SAMPLING', 'devnode completion')
        self.verdict(base, 'PASS')
        for tag in ('STOP_STARTED ', 'STOP_COMPLETE '):
            self.verdict(drop(base, tag), 'COMPLETED-BEFORE-SAMPLING', 'worker start or devnode completion')
        # A new receipt places removal before any credited reply.
        i = index_of(late, 'STOP_STARTED ') + 1
        began = tick_of(late, 'STOP_STARTED ')
        node = usb_id('uas')
        late = insert(late, i, f'STOP_COMPLETE {began + 1} cr=0000000D status=00000000 problem=0 id={node}')
        self.verdict(late, 'COMPLETED-BEFORE-SAMPLING', 'in-flight reply')
        # A delayed completion poll alone must not credit a reply for which
        # the target was never subsequently observed started.
        self.verdict(drop(base, 'STOP_PENDING '), 'COMPLETED-BEFORE-SAMPLING', 'in-flight reply')

    def test_e1_remount_requires_fresh_class_driver_hash(self):
        base = receipt('e-late-cli')
        self.verdict(base, 'PASS')
        cut = last_index(base, r'AHASH .*rdcumsc\.sys')
        bad = change_row(base, cut, lambda r: r.replace(PIN['rdcumsc.sys'], '0' * 64))
        self.verdict(bad, 'FAIL', 'rdcumsc.sys AHASH differs from the pin')
        self.verdict(change_row(base, cut, lambda r: 'NOTE ' + r), 'FAIL', 'no pinned rdcumsc.sys')
        active = last_index(base, r'ACTIVE .*rdcumsc\.sys')
        self.verdict(change_row(base, active, lambda r: 'NOTE ' + r), 'FAIL', 'no matching ACTIVE source')
        controller = last_index(base, r'AHASH .*rdcuxhci\.sys')
        self.verdict(change_row(base, controller, lambda r: 'NOTE ' + r), 'FAIL', 'not under the xHCI controller')

    def test_e5_remount_topology_and_order_required(self):
        base = receipt('e-late-cli')
        self.verdict(base, 'PASS')
        plug = base['plug']
        self.verdict(dict(base, plug=dict(plug, topology=[])), 'FAIL', 'post-replug topology')
        self.verdict(dict(base, plug=dict(plug, order=['s2', 's1', 's3'])), 'FAIL', 'post-replug order')
        for disk in ('s1', 's2', 's3'):
            for field, wrong in (('Port', '9'), ('Speed', '12')):
                with self.subTest(disk=disk, field=field):
                    bad = copy.deepcopy(base)
                    row = next(r for r in bad['plug']['topology'] if r['disk'] == disk)
                    row['line'] = re.sub(field + r' [\d.]+', f'{field} {wrong}', row['line'])
                    self.verdict(bad, 'FAIL', f'post-replug topology for {disk}')

    def test_l_cli_sets_startup_show_value(self):
        src = guiej_slice('static int cli_eject(', '/* 0: absent. -1: ambiguous.')
        self.assertRegex(src, r'STARTF_USESTDHANDLES \| STARTF_USESHOWWINDOW;\s+'
                              r'si\.wShowWindow = disk_cli \? SW_SHOWNORMAL : SW_HIDE;')
        self.assertLess(src.index('si.wShowWindow'), src.index('CreateProcessA('))

    def test_l_missing_historical_fixture_fails(self):
        read = Path.read_text
        is_file = Path.is_file
        fixture_names = ('shake3-98se-plugs.jsonl', 'host-evidence.jsonl')

        def missing(path, *args, **kwargs):
            if path.name in fixture_names:
                raise FileNotFoundError(path)
            return read(path, *args, **kwargs)

        def exists(path):
            return path.name not in fixture_names and is_file(path)

        with patch.object(Path, 'read_text', missing), patch.object(Path, 'is_file', exists):
            with self.assertRaises(FileNotFoundError):
                self.test_e5_shake3_like_sequence_and_scope()

    # ---- B2: the held stop has an upper bound ----------------------------------------------------------------
    def test_b2_hold_upper_bound(self):
        base = receipt('b-held-stop')
        status, detail = verdict.hold_status(base)
        self.assertEqual(status, 'HELD')
        self.assertIn('release consumption inferred', detail)
        answer = tick_of(base, 'ANSWER ')
        entered = int(base['markers'][index_of(base, 'HOLD_ENTER')].split()[1])
        ia = index_of(base, 'ANSWER ')
        late = rows_where(base, 'RESULT_SEEN', lambda r: f'RESULT_SEEN {entered + 61000}')
        late = delay(late, index_of(late, 'RESULT_SEEN '), late['marker_host_s'][ia] + 62.5)
        got = verdict.hold_status(late)
        self.assertEqual(got[0], 'NOT-HELD')
        self.assertIn('60 s', got[1])
        within = rows_where(base, 'RESULT_SEEN', lambda r: f'RESULT_SEEN {entered + 45000}')
        within = delay(within, index_of(within, 'RESULT_SEEN '), within['marker_host_s'][ia] + 46.5)
        self.assertEqual(verdict.hold_status(within)[0], 'HELD')
        self.assertGreater(answer, 0)

    # ---- L: LOW items of VERIFY-RIG-5 ------------------------------------------------------------------------
    def test_l_selftest_temporaries_outside_the_rig(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp).resolve()
            self.assertIn(SYSTEM_TEMP, path.parents)
            self.assertNotIn(HERE, path.parents)
            self.assertTrue(path.is_dir())
        self.assertFalse(path.exists())
        # The audit event occurs before creation. Exercise both allocation
        # guards without opening a file or creating a directory in the rig.
        for event in ('tempfile.mkdtemp', 'tempfile.mkstemp'):
            with self.assertRaisesRegex(AssertionError, 'outside system temp'):
                sys.audit(event, str(HERE / 'selftest-forbidden-temp'))

    def test_l_main_writes_result_on_any_exception(self):
        real = verdict.evaluate
        for label in ('KeyError', 'evaluation'):
            with self.subTest(label=label), tempfile.TemporaryDirectory() as tmp, ExitStack() as stack:
                work = Path(tmp) / 'work'
                argv = ['x', '--leg', 'b-stop', '--package', tmp, '--base', tmp, '--cdrom', tmp, '--qemu', tmp,
                        '--work', str(work), '--port', '6000']
                stack.enter_context(patch.object(sys, 'argv', argv))
                stack.enter_context(patch('builtins.print'))
                if label == 'KeyError':
                    stack.enter_context(patch.object(stage, 'read_package_pin', side_effect=KeyError('boom')))
                else:
                    stack.enter_context(patch.object(stage, 'read_package_pin', side_effect=ValueError('stop')))
                    calls = []

                    def flaky(result):
                        calls.append(1)
                        if len(calls) == 1:
                            raise OSError('late')
                        return real(result)
                    stack.enter_context(patch.object(verdict, 'evaluate', side_effect=flaky))
                code = run_treefreeze.main()
                self.assertNotEqual(code, 0)
                result = json.loads((work / 'result.json').read_text())
                self.assertEqual(result['verdict'], 'FAIL')
                self.assertEqual(result['stall_forensics'], {'episodes': []})
                self.assertIs(result['heartbeat_liveness_ok'], False)
                self.assertIn('KeyError' if label == 'KeyError' else 'result evaluation failed',
                              result.get('error', '') + result['reason'])

    def replay_install(self, log, leg, boot_error=None, read_error=None, gui_problem=None, shutdown_regs=None):
        with tempfile.TemporaryDirectory() as tmp, ExitStack() as stack:
            work = Path(tmp) / 'work'
            reading = Mock(dir=work / '98se', events=[], stage_gui=Mock(return_value='gui'))

            def measured_boot():
                if log is not None:
                    (reading.dir / 'serial-install.log').write_bytes(log)
                if boot_error:
                    raise boot_error
                if shutdown_regs is not None:
                    reading.a = SimpleNamespace(system='98se', mode='one', wizard=None)
                    reading.medium = reading.shots = reading.dir
                    reading.qmp, reading.layout = 1, 'qwerty'
                    reading.p, reading.boots = {'family': '9x'}, ['install']
                    reading.copy_dirs_9x.return_value = []
                    reading.start.return_value.poll.return_value = None
                    reading.wait_off.side_effect = lambda proc: run_treefreeze.e0.Reading.wait_off(reading, proc)
                    reading.poweroff_regs.side_effect = lambda s: run_treefreeze.e0.Reading.poweroff_regs(reading, s)
                    clock = SimpleNamespace(now=0)

                    def sleep(seconds):
                        clock.now += seconds

                    with patch.object(run_treefreeze.e0, 'time',
                                      SimpleNamespace(time=lambda: clock.now, sleep=sleep)), \
                            patch.multiple(run_treefreeze.q, hmp=Mock(side_effect=shutdown_regs), stop_qemu=Mock()):
                        run_treefreeze.rig.Reading.measured_boot(reading)

            reading.measured_boot.side_effect = measured_boot
            if gui_problem:
                reading.capture.side_effect = lambda result, logs: result.update(gui_wizard_problem=gui_problem)
            argv = ['run_treefreeze.py', '--leg', leg, '--package', tmp, '--base', tmp,
                    '--cdrom', tmp, '--qemu', tmp, '--work', str(work), '--port', '6000']
            stack.enter_context(patch.object(sys, 'argv', argv))
            stack.enter_context(patch.object(run_treefreeze, 'Reading', return_value=reading))
            stack.enter_context(patch.object(stage, 'read_package_pin', return_value=PIN))
            stack.enter_context(patch.object(stage, 'payload', return_value=(Path(tmp), HOST, 'qemu', PIN)))
            stack.enter_context(patch.object(run_treefreeze.q, 'sha256_file',
                                             side_effect=[stage.BASE_SHA256, stage.CD_SHA256]))
            if read_error:
                original_read = Path.read_text

                def read_text(path, *args, **kwargs):
                    if path.name == 'serial-install.log':
                        raise read_error
                    return original_read(path, *args, **kwargs)

                stack.enter_context(patch.object(Path, 'read_text', read_text))
            output = stack.enter_context(patch('builtins.print'))
            code = run_treefreeze.main()
            result = json.loads((work / 'result.json').read_text(encoding='ascii'))
            return code, result, reading, output.call_args.args[0]

    def assert_rig_install(self, log, leg, exit_code, boot_error=None):
        code, result, reading, output = self.replay_install(log, leg, boot_error)
        self.assertEqual(code, 5)
        self.assertEqual(result['verdict'], 'RIG')
        self.assertEqual(result['install'], {'exit_code': exit_code, 'changed': False})
        self.assertTrue(result['reason'].startswith('RIG:'))
        self.assertIn('zero changes', result['reason'])
        self.assertTrue(output.startswith('RIG:'))
        reading.stage_gui.assert_not_called()
        reading.capture.assert_not_called()
        return result

    def test_install_b_stop_refusal_ends_before_gui(self):
        log = (HERE / '../tf-fail/box3/runs/tf3b.treefreeze.b-stop/98se/serial-install.log').read_bytes()
        result = self.assert_rig_install(log, 'b-stop', 1)
        self.assertIn('exit 1', result['reason'])

    def test_install_a_uas_disk_refusal_survives_shutdown_timeout(self):
        log = (HERE / '../tf-fail/box3/runs/tf2a.treefreeze.a-uas-disk/98se/serial-install.log').read_bytes()
        result = self.assert_rig_install(log, 'a-uas-disk', 1, RuntimeError('shutdown timeout'))
        self.assertIn('exit 1', result['reason'])
        self.assertIn('shutdown timeout', result['error'])

    def test_tf6_install_completed_but_guest_stayed_on(self):
        for leg, expected in (
            ('a-bot-disk', {'60': ['C000A881', 'C000A6E7', 'C000A881'],
                            '300': ['C000A9A0', 'C00036D0', 'C000A882']}),
            ('a-uas-device', {'60': ['C005335E', 'C00036FF', 'C000A882'],
                              '300': ['C000A882', 'C005335E', 'C0003621']}),
        ):
            with self.subTest(leg=leg):
                boot = TF6_BOX3 / f'tf6.treefreeze.{leg}/98se'
                regs = [block for after in (60, 300)
                        for block in re.split(r'(?m)^--- reading \d+\n',
                                              (boot / f'poweroff-regs-install-{after}.txt').read_text())[1:]]
                code, result, reading, output = self.replay_install(
                    (boot / 'serial-install.log').read_bytes(), leg, shutdown_regs=regs)
                self.assertEqual(code, 5)
                self.assertEqual(result['install'], {'exit_code': 3, 'changed': True})
                self.assertEqual(result['install_shutdown']['eip_samples'], expected)
                self.assertEqual(result['reason'], 'RIG: installer completed; guest did not power off')
                self.assertIn(result['reason'], output)
                reading.stage_gui.assert_not_called()
                reading.capture.assert_not_called()
                self.assertEqual(result['stall_forensics']['episodes'], [])
                # A contradictory saved receipt still preserves the stall as primary.
                result['stall_forensics']['episodes'].append(dict(boot='gui', recovered=False))
                status, reason = verdict.evaluate(result)
                self.assertEqual(status, 'FAIL')
                self.assertTrue(reason.startswith('stall ledger FAIL: gui episode 1'))
                self.assertIn('RIG: installer completed; guest did not power off', reason)

    def test_install_exit_zero_with_zero_changes_ends_before_gui(self):
        log = (HERE / '../tf-fail/box3/runs/tf3b.treefreeze.b-stop/98se/serial-install.log').read_bytes()
        log = log.replace(b'EXIT install 1', b'EXIT install 0').replace(b'Exit code 1.', b'Exit code 0.')
        self.assert_rig_install(log.replace(b'exit 1', b'exit 0'), 'b-stop', 0)

    def successful_install_log(self):
        return (HERE / '../../stall120/D/box3/stall120-shake3.stall120.98se-uas/98se/serial-install.log').read_bytes()

    def assert_install_reaches_gui(self, log):
        code, result, reading, _ = self.replay_install(log, 'a-uas-disk')
        self.assertEqual(result['install'], {'exit_code': 3, 'changed': True})
        self.assertIsNone(verdict.install_problem(result['install']))
        self.assertNotEqual(code, run_treefreeze.RIG_EXIT)
        reading.stage_gui.assert_called_once()
        reading.capture.assert_called_once()

    def test_install_shake3_completed_restart_reaches_gui(self):
        self.assert_install_reaches_gui(self.successful_install_log())

    def test_gui_wizard_failure_returns_exit_5(self):
        code, result, reading, output = self.replay_install(
            self.successful_install_log(), 'a-bot-disk', gui_problem='wizard did not advance')
        self.assertEqual((code, result['verdict']), (5, 'RIG'))
        self.assertIn('RIG: GUI hardware wizard: wizard did not advance', output)
        reading.capture.assert_called_once()

    def test_rig_status_returns_exit_5_without_reason_prefix(self):
        with patch.object(verdict, 'evaluate', return_value=('RIG', 'helper image could not be verified')):
            code, result, _, output = self.replay_install(self.successful_install_log(), 'b-held-stop')
        self.assertEqual((code, result['verdict']), (run_treefreeze.RIG_EXIT, 'RIG'))
        self.assertEqual(result['reason'], 'helper image could not be verified')
        self.assertTrue(output.startswith('RIG: helper image could not be verified'))

    def test_install_exit_zero_with_changes_is_rig(self):
        log = self.successful_install_log()
        log = log.replace(b'EXIT install 3', b'EXIT install 0').replace(b'Exit code 3.', b'Exit code 0.')
        log = log.replace(b'exit 3', b'exit 0')
        log = log.replace(b'Done. Please restart Windows now.', b'Done. No restart is needed.')
        replay = self.replay_install(log, 'a-uas-disk')
        self.assertEqual(replay[1]['install'], {'exit_code': 0, 'changed': True})
        self.assert_install_infrastructure_rig(replay, 'RIG: installer exit 0')

    def assert_install_infrastructure_rig(self, receipt, reason):
        code, result, reading, output = receipt
        self.assertEqual((code, result['verdict']), (5, 'RIG'))
        self.assertTrue(result['reason'].startswith(reason))
        self.assertTrue(output.startswith(reason))
        reading.stage_gui.assert_not_called()
        reading.capture.assert_not_called()

    def test_install_boot_failure_without_log(self):
        for serial in (None, b'', b'E0 BOOT 9x\n'):
            with self.subTest(serial=serial):
                self.assert_install_infrastructure_rig(
                    self.replay_install(serial, 'b-stop', RuntimeError('QEMU launch failed')),
                    'RIG: install boot failed')

    def test_install_last_complete_block_wins_after_rollover(self):
        success = self.successful_install_log()
        refusal = (HERE / '../tf-fail/box3/runs/tf3b.treefreeze.b-stop/98se/serial-install.log').read_bytes()
        for serial in (refusal + success, success + success,
                       refusal + b'E0 LOG-BEGIN install-log\n' + success):
            with self.subTest(length=len(serial)):
                self.assert_install_reaches_gui(serial)

    def test_install_trailing_open_block_overrides_complete_success(self):
        refusal = (HERE / '../tf-fail/box3/runs/tf3b.treefreeze.b-stop/98se/serial-install.log').read_bytes()
        serial = self.successful_install_log() + refusal.split(b'E0 LOG-END install-log')[0]
        self.assert_install_infrastructure_rig(
            self.replay_install(serial, 'b-stop'), 'RIG: install log truncated')

    def test_install_real_refusal_serial_cut_mid_block(self):
        refusal = (HERE / '../tf-fail/box3/runs/tf3b.treefreeze.b-stop/98se/serial-install.log').read_bytes()
        start = refusal.index(b'E0 LOG-BEGIN install-log')
        end = refusal.index(b'E0 LOG-END install-log', start)
        serial = refusal[:start + (end - start) // 2]
        self.assert_install_infrastructure_rig(
            self.replay_install(serial, 'b-stop'), 'RIG: install log truncated')

    def test_install_contradictory_exit_is_rig(self):
        log = self.successful_install_log()
        for changed in (log.replace(b'EXIT install 3', b'EXIT install 0'),
                        log.replace(b'exit 3', b'exit 0')):
            self.assert_install_infrastructure_rig(
                self.replay_install(changed, 'a-uas-disk'), 'RIG: installer exit disagreement')

    def test_install_unreadable_serial_log_is_rig(self):
        for error in (PermissionError('denied'), OSError('read failed')):
            self.assert_install_infrastructure_rig(
                self.replay_install(self.successful_install_log(), 'a-uas-disk', read_error=error),
                'RIG: install log unreadable')

    def test_upgrade_requires_both_live_source_proofs(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            reading = SimpleNamespace(
                dir=root, a=SimpleNamespace(base='base', cdrom='cdrom'), qemu='qemu', qmp=6000,
                shots=root / 'shots')
            source = root / 'x98upg'
            (source / 'logs').mkdir(parents=True)
            log = source / 'logs/SETUP.LOG'
            summary = 'Done. Please restart Windows now.\nExit code 3. The log is SETUP.LOG.\nexit 3\n'
            log.write_text('upgrade: changed: UAS\n' + summary, encoding='ascii')
            receipt_file = source / 'treefreeze-source.json'
            proof = {'source_live_xhciuas': True, 'source_uas_rw': True,
                     'setup_log': True, 'setup_exit': 3, 'finish_trigger': False, 'finish_rolled_back': False,
                     'after_uas_bound': {'status': 'PASS'}, 'challenge_sha256': SHOT,
                     'source_uas_sha256': {'written': SHOT, 'readback': SHOT},
                     'after_uas_sha256': {'written': SHOT, 'readback': SHOT}}
            with patch.object(stage, 'assets'), patch.object(run_treefreeze.subprocess, 'run'):
                for key, reason in (('source_live_xhciuas', 'a live xhciuas disk'),
                                    ('source_uas_rw', 'live UAS read/write')):
                    for value in (False, None, 1):
                        with self.subTest(key=key, value=value):
                            receipt = dict(proof, **{key: value})
                            if value is None:
                                del receipt[key]
                            receipt_file.write_text(json.dumps(receipt), encoding='ascii')
                            result = {}
                            install = run_treefreeze.Reading.prepare_upgrade(reading, root, result)
                            self.assertEqual(verdict.install_problem(install),
                                             f'RIG: xHCI98 source boot did not prove {reason}')
                            self.assertEqual(result['upgrade_source'], receipt)
                            self.assertFalse((root / 'medium').exists())
                receipt_file.write_text(json.dumps(proof), encoding='ascii')
                for evidence, reason in (('', 'no upgrade: changed'), ('upgrade: changed\nput back\n', 'rolled back')):
                    log.write_text(evidence + summary, encoding='ascii')
                    install = run_treefreeze.Reading.prepare_upgrade(reading, root, {})
                    self.assertIn(reason, verdict.install_problem(install))
                    self.assertFalse((root / 'medium').exists())
                log.write_text('upgrade: changed: UAS\n' + summary, encoding='ascii')
                for key, value, status, reason in (
                        ('finish_rolled_back', True, 'RIG', 'rollback'),
                        ('after_uas_bound', {'status': 'FAIL', 'evidence': 'rdcuas absent'}, 'FAIL', 'rdcuas absent'),
                        ('after_uas_bound', {'status': 'FAIL', 'evidence': ''}, 'RIG', 'failed without evidence'),
                        ('after_uas_bound', {'status': 'FAIL'}, 'RIG', 'failed without evidence'),
                        ('after_uas_sha256', {'written': SHOT}, 'RIG', 'SHA-256 reading is missing'),
                        ('after_uas_sha256', {'written': SHOT, 'readback': '0' * 64}, 'FAIL', 'SHA-256 differs')):
                    receipt_file.write_text(json.dumps(dict(proof, **{key: value})), encoding='ascii')
                    result = {'leg': 'c-uas-disk'}
                    result['install'] = run_treefreeze.Reading.prepare_upgrade(reading, root, result)
                    self.verdict(result, status, reason)
                    self.assertFalse((root / 'medium').exists())
                receipt_file.write_text(json.dumps(proof), encoding='ascii')
                install = run_treefreeze.Reading.prepare_upgrade(reading, root, {})
                self.assertIsNone(verdict.install_problem(install))
                self.assertTrue((root / 'medium/X98LEG.INI').is_file())

    def test_upgrade_finish_logs_require_complete_evidence_and_preserve_rollback(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(stage, 'assets'), \
                patch.object(run_treefreeze.subprocess, 'run'):
            root = Path(tmp)
            runner = SimpleNamespace(dir=root, a=SimpleNamespace(base='base', cdrom='cdrom'),
                                     qemu='qemu', qmp=6000, shots=root / 'shots')
            source = root / 'x98upg'
            (source / 'logs').mkdir(parents=True)
            summary = 'upgrade: changed: UAS\nExit code 3. The log is SETUP.LOG.\nexit 3\n'
            (source / 'logs/SETUP.LOG').write_text(summary, encoding='ascii')
            challenge = root / 'challenge'
            challenge.write_bytes(b'challenge')
            for logs, rollback, missing in (
                    ({'F1SETUP.LOG': 'put back', 'F2SETUP.LOG': ''}, True, 'F2SETUP.LOG'),
                    ({'F2SETUP.LOG': 'put back'}, True, 'F1SETUP.LOG'),
                    ({'F1SETUP.LOG': 'completed', 'F2SETUP.LOG': '  \n'}, None, 'F2SETUP.LOG'),
                    ({'F1SETUP.LOG': 'completed', 'F2SETUP.LOG': 'completed'}, False, None)):
                with self.subTest(logs=logs):
                    x98 = Mock()
                    x98.gate_trigger.side_effect = [True, False]
                    x98.gate_checks.return_value = {key: {'status': 'PASS'} for key in
                                                    ('x98-install', 'x98-before', 'uas-bound')}
                    artifacts = dict.fromkeys(('P0U.BIN', 'A1U.BIN'), b'challenge')
                    reading = Mock(challenge=challenge, logs=root, work=root,
                                   result={'heartbeat_liveness_ok': True}, artifacts=artifacts,
                                   snapshot=Mock(return_value=[]), rw=Mock(return_value=[]))
                    texts = {**logs, 'SETUP.LOG': summary}
                    reading.text.side_effect = lambda name: texts.get(name, '')
                    reading.status.side_effect = lambda boot, name: 3 if boot == 'setup' else 0
                    x98.fat_root.return_value = artifacts
                    receipt = upgrade_source.read_source(None, x98, reading)
                    self.assertIs(receipt['finish_rolled_back'], rollback)
                    if missing:
                        self.assertNotIn('final', [call.args[0] for call in reading.boot.call_args_list])
                        self.assertNotIn('after_uas_bound', receipt)
                        self.assertNotIn('after_uas_sha256', receipt)
                        (source / 'treefreeze-source.json').write_text(json.dumps(receipt), encoding='ascii')
                        result = {'leg': 'c-uas-disk'}
                        result['install'] = run_treefreeze.Reading.prepare_upgrade(runner, root, result)
                        _, reason = self.verdict(result, 'RIG', missing)
                        self.assertEqual('records a rollback' in reason, rollback is True)
                    else:
                        self.assertEqual(reading.boot.call_args.args[0], 'final')
                        self.assertEqual(receipt['after_uas_bound'], {'status': 'PASS'})
                        self.assertEqual(receipt['after_uas_sha256']['readback'], stage.sha(challenge))

    def test_upgrade_tree_records_live_owner_and_gray_details(self):
        usb = r'USB\VID_174C&PID_5106\X98UAS01'
        for owner, mapper, reason in (
            ('xhciuas', r'XHCIUAS\DISK\X98UAS01', 'foreign xhciuas stack'),
            ('rdcuas', r'RDCUUAS\IOSDISK\X98UAS01', 'resolved tr_eject_target'),
        ):
            with self.subTest(owner=owner):
                result = {'upgrade_source': {'source_live_xhciuas': True}, 'markers': [
                    f'USBID 100 1 {usb}',
                    f'LIVE 100 id={usb} | class=USB | driver= | owner={owner}.sys | loader=*ntkern | '
                    'parent= | status=00000008 problem=0 | StoreJet',
                    f'LIVE 100 id={mapper} | class=DiskDrive | driver= | owner= | loader=*IOS | '
                    f'parent={usb} | status=00000008 problem=0 | StoreJet',
                    f'TARGET 101 1 5 disk id={mapper}',
                    'DETAIL 101 1 5 03   Safely Remove: not offered - test reason',
                    'MENU 105 GRAYED via=popup popup=00000001',
                ]}
                verdict.record_upgrade_tree(result)
                self.assertEqual(result['uas_owner'], owner)
                self.assertEqual(result['upgrade_tree']['target'], mapper)
                self.assertIn(reason, result['upgrade_tree']['gray_reason'])

    def test_l_reader_close_timeout_recorded(self):
        class Stuck(helper_stream.Reader):
            def run(self):
                self.gate.wait()

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 's.log').write_bytes(b'')
            (root / 'd.log').write_bytes(b'')
            reader = Stuck(root / 's.log', root / 'd.log', root / 't.tsv', 0)
            reader.gate = Event()
            reader.start()
            with self.assertRaisesRegex(RuntimeError, 'join timed out'):
                reader.close(timeout=0.2)
            with self.assertRaisesRegex(RuntimeError, 'helper reader failed'):
                reader.drain()
            reader.gate.set()
            reader.thread.join(2)
        src = (HERE / 'run_treefreeze.py').read_text()
        self.assertIn("result['helper_cleanup_error'] = str(exc)", src)

    def test_l_episode_classification_rechecked(self):
        base = receipt('a-bot-disk')
        episode = dict(boot='gui', number=1, step='BEGIN', detected_host_s=30, classification='FREEZE',
                       duration_s=35, forensics=['x'], recovered=True, recovered_after_s=5,
                       hmp_status='VM status: running', register_samples=freeze_samples()[:3])
        got = self.verdict(dict(base, stall_forensics={'episodes': [episode]}), 'FAIL', 'disagrees with samples')
        self.assertIn('UNKNOWN', got[1])
        honest = dict(episode, classification='FREEZE', register_samples=freeze_samples())
        self.verdict(dict(base, stall_forensics={'episodes': [honest]}), 'STALL-RECOVERED', 'FREEZE')
        modal = dict(episode, classification='UNKNOWN', modal_screens=2)
        self.verdict(dict(base, stall_forensics={'episodes': [modal]}), 'FAIL', 'MODAL-ERROR')


class Pins(Check):
    def test_current_candidate_matches_both_stage_pins(self):
        package = HERE.parent / 'pkg5/candidate.zip'
        for name in ('package.pin', 'package.pin.c'):
            with self.subTest(pin=name), tempfile.TemporaryDirectory() as tmp:
                _, _, kind, _ = stage.payload(package, Path(tmp), HERE, HERE / name)
                self.assertEqual(kind, 'qemu')

    def test_helper_and_guiej(self):
        self.assertEqual(stage.helper(HERE), stage.pin())
        self.assertEqual(stage.guiej(HERE), stage.sha(HERE / 'GUIEJ.EXE'))

    def test_flavour_and_legs(self):
        self.assertNotIn('b-held-stop', stage.runnable_legs('release'))
        self.assertIn('b-held-stop', stage.runnable_legs('qemu'))
        self.assertIn('d-bot-uas', stage.runnable_legs('release'))
        self.assertTrue(set(stage.UPGRADE) <= set(stage.runnable_legs('qemu')))
        cli_legs = {'a-bot-disk-cli', 'a-uas-disk-cli'}
        self.assertEqual(set(stage.DISK_CLI), cli_legs)
        for flavour in ('qemu', 'release'):
            self.assertTrue(cli_legs <= set(stage.runnable_legs(flavour)))
        wrapper = re.search(r'ValidateSet\(([^)]*)\)', (HERE / 'leg.ps1').read_text())
        self.assertIsNotNone(wrapper)
        self.assertEqual(set(re.findall(r"'([^']+)'", wrapper[1])), set(stage.LEGS))



class SampledReader(helper_stream.Reader):
    """Let the fixture advance virtual time only after a real reader scan."""
    def __init__(self, *args, **kwargs):
        super().__init__(*args, interval=0, **kwargs)
        self.sampled = Condition()
        self.scans = 0

    def scan(self, out):
        caught_up = super().scan(out)
        with self.sampled:
            self.scans += 1
            self.sampled.notify_all()
        return caught_up

    def sample(self):
        with self.sampled:
            target = self.scans + 2  # the first pass may already be in flight
            if not self.sampled.wait_for(lambda: self.scans >= target, timeout=5):
                raise AssertionError('reader did not complete its scan')


def e9_frame(line):
    return b'\xfe' + bytes(n | 0x80 for b in line + b'\n' for n in (b >> 4, b & 15)) + b'\xff'


class Round6(Check):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.serial = self.root / 'serial-gui.log'
        self.debug = self.root / 'debugcon-gui.log'
        self.timed = self.root / 'helper-gui.timed.tsv'
        self.now = 0

    @staticmethod
    def append(path, data):
        with path.open('ab') as out:
            out.write(data)

    def reader(self, clock=None):
        reader = SampledReader(self.serial, self.debug, self.timed, self.now,
                               clock=clock or (lambda: self.now))
        reader.start()
        self.addCleanup(reader.close)
        return reader

    def advance(self, dispatch, received, gaps):
        def stall(gap, cutoff):
            gaps.append((gap, cutoff))
            return gap.resumed

        return dispatch.advance(received.append, stall, active=lambda: True)

    def test_host_block_35s_both_transports(self):
        for path, encode in ((self.serial, lambda b: b + b'\n'), (self.debug, e9_frame)):
            with self.subTest(path=path.name):
                self.now = 0
                path.write_bytes(encode(b'E0 HB 0 00:00:00'))
                reader = self.reader()
                dispatch = helper_stream.Dispatch(reader)
                reader.sample()
                seen, gaps = [], []
                self.advance(dispatch, seen, gaps)
                for tick in range(1, 71):
                    self.now = tick / 2
                    self.append(path, encode(f'E0 HB {tick * 500} 00:00:00'.encode()))
                    reader.sample()
                self.advance(dispatch, seen, gaps)
                self.assertEqual(gaps, [])
                self.assertEqual(len(seen), 71)
                self.assertEqual(seen[-1].at - seen[0].at, 35)
                self.assertLess(dispatch.max_gap, 5)
                reader.close()
                path.unlink()

    def test_concurrent_partial_markers_and_eof_drain(self):
        reader = self.reader()
        dispatch = helper_stream.Dispatch(reader)
        lines = [f'E0 GUIEJ PHASE {i}' for i in range(100)]
        ready, advance = Event(), Event()

        def produce():
            for line in lines:
                frame = e9_frame(line.encode())
                self.append(self.debug, frame[:5] + b'driver trace\n' + frame[5:-1])
                ready.set()
                if not advance.wait(5):
                    return
                advance.clear()
                self.append(self.debug, frame[-1:])

        producer = Thread(target=produce)
        producer.start()
        seen, gaps = [], []
        try:
            for count in range(len(lines)):
                self.assertTrue(ready.wait(5))
                ready.clear()
                reader.sample()
                self.advance(dispatch, seen, gaps)
                self.assertEqual([r.line for r in seen if not r.driver], lines[:count])
                advance.set()
        finally:
            advance.set()
            producer.join(5)
        self.assertFalse(producer.is_alive())
        self.append(self.serial, b'E0 POWEROFF\nE0 partial')
        reader.close()
        self.advance(dispatch, seen, gaps)
        expected = lines + ['E0 POWEROFF']
        self.assertFalse(reader.thread.is_alive())
        self.assertEqual(gaps, [])
        self.assertEqual([r.line for r in seen if not r.driver], expected)
        self.assertEqual([s.split('\t', 1)[1] for s in self.timed.read_text().splitlines()], expected)

    def test_treeleg_relay_and_heartbeats(self):
        lines = [b'E0 SD TL snapshot', b'E0 TREE BEGIN snapshot', b'E0 HB 237875 20:41:41',
                 b'E0 TREE RETURN 0 1594', b'E0 TREE END', b'E0 SD HELPER TREELEG snapshot exit 0',
                 b'E0 HB 239500 20:41:42']
        for path, encode in ((self.serial, lambda row: row + b'\n'), (self.debug, e9_frame)):
            with self.subTest(path=path.name):
                self.now = 0
                reader = self.reader()
                try:
                    self.append(path, b''.join(map(encode, lines)))
                    reader.sample()
                    dispatch = helper_stream.Dispatch(reader)
                    seen, gaps = [], []
                    self.assertTrue(self.advance(dispatch, seen, gaps))
                    self.assertEqual([row.line for row in seen], [row.decode('ascii') for row in lines])
                    self.assertEqual(dispatch.heartbeats, [237875, 239500])
                    self.assertEqual(gaps, [])
                finally:
                    reader.close()
                    path.unlink()

    def test_delayed_reader_needs_both_files_checked(self):
        self.serial.write_bytes(b'E0 HB 0 00:00:00\n')
        reader = self.reader()
        dispatch = helper_stream.Dispatch(reader)
        seen, gaps = [], []
        reader.sample()
        self.advance(dispatch, seen, gaps)
        in_read, release = Event(), Event()
        original = reader.serial.read

        def delayed(*args):
            in_read.set()
            if not release.wait(5):
                raise AssertionError('fixture did not release reader')
            return original(*args)

        with patch.object(reader.serial, 'read', delayed):
            try:
                self.assertTrue(in_read.wait(5))
                self.now = 35
                self.assertTrue(self.advance(dispatch, seen, gaps))
                self.assertEqual(gaps, [])
            finally:
                release.set()
            reader.sample()
        self.assertFalse(self.advance(dispatch, seen, gaps))
        self.assertEqual(gaps, [(helper_stream.Gap(0, None), 35)])

    def test_rendezvous_stamp_after_same_scan_answer(self):
        line = b'qemu inject: rendezvous reached, point/count 0x00010001'
        frame = e9_frame(b'E0 GUIEJ ANSWER 1234')
        self.debug.write_bytes(frame[:5] + line + b'\n' + frame[5:])
        reader = self.reader(clock=itertools.count().__next__)
        reader.close()
        rows, _ = reader.drain()
        answer, rendezvous = rows
        self.assertFalse(answer.driver)
        self.assertTrue(rendezvous.driver)
        self.assertGreaterEqual(rendezvous.at, answer.at)
        self.assertEqual(rendezvous.line.encode(), line)
        self.assertEqual(float(self.timed.read_text().split('\t')[0]), answer.at)

    def capture_fixture(self, result, initial, *, resume_at=None, on_sleep=None, chord=None, blue=False,
                        grab=None, restart=False, send_text=None, reset_rows=(), reset_delay=0,
                        listener_hangs=False, listener_close_hangs_at=None, listener_start_error=None,
                        extra_hmp=None, listener_factory=None, reset_code=0, poweroff_code=0,
                        reset_wait=None, reset_timeout=False):
        self.now = 100
        proc = Mock()
        proc.poll.return_value = None
        shutdown = Mock(reason='guest-shutdown', error=None)
        shutdown.join.return_value = not listener_hangs
        stopped = False
        boot = None
        runner = run_treefreeze.Reading.__new__(run_treefreeze.Reading)
        runner.dir = runner.shots = self.root
        runner.qmp = 1
        runner.layout = 'qwerty'
        runner.a = SimpleNamespace(leg=result['leg'])
        runner.note = Mock()

        def emit(rows):
            payload = ''.join(f'{row}\n' for row in rows).encode('latin-1')
            self.append(reader.serial.path, payload)
            reader.sample()

        def start(tag):
            nonlocal stopped, boot
            stopped, boot = False, tag
            proc.poll.return_value = None
            shutdown.reason = 'guest-reset' if restart and tag == 'gui' else 'guest-shutdown'
            emit([] if restart and tag == 'gui' else initial)
            return proc

        def stop_qemu(_proc, _port):
            nonlocal stopped
            stopped = True

        def close_listener(timeout):
            self.assertEqual(timeout, run_treefreeze.SHUTDOWN_JOIN)
            self.assertTrue(stopped)
            return boot != listener_close_hangs_at

        shutdown.close.side_effect = close_listener

        def start_listener(port, *, on_peer_close):
            if listener_start_error:
                raise listener_start_error
            if listener_factory:
                return listener_factory(boot, port, on_peer_close)
            return shutdown

        def wait_for_reset(timeout):
            self.assertEqual(timeout, run_treefreeze.WIZARD_RESTART if reset_wait is None else reset_wait)
            if reset_timeout:
                sleep(timeout)
                raise subprocess.TimeoutExpired('qemu', timeout)
            emit(reset_rows)
            if reset_delay:
                sleep(reset_delay)
            proc.poll.return_value = reset_code
            return reset_code

        proc.wait.side_effect = wait_for_reset

        def sleep(seconds):
            next_time = round(self.now + max(0.000001, seconds), 6)
            if resume_at is not None and self.now < 100 + resume_at < next_time:
                next_time = 100 + resume_at
            self.now = next_time
            if on_sleep:
                on_sleep(self.now - 100, emit)
            reader.sample()

        def shot(name):
            (self.root / f'{name}.png').touch()

        def screenshot(name, tick, result):
            result['screenshots'][name] = SHOT
            result['screenshot_ticks'][name] = tick

        def wait_off(proc, seconds):
            proc.poll.return_value = poweroff_code
            return True

        def send_chord(port, key, layout=None):
            if chord:
                chord(key, emit)

        def hmp(port, command, **kwargs):
            if command == 'info status':
                return 'VM status: running'
            if command == 'info usb':
                return '\n'.join(row['line'] for row in result['plug']['topology'])
            return 'EIP=c0012000 CPL=0 HLT=0'

        readers = []

        def new_reader(serial, debug, timed, origin):
            nonlocal reader
            reader = SampledReader(serial, debug, timed, origin, clock=lambda: self.now)
            readers.append(reader)
            return reader

        reader = None
        runner.start, runner.shot, runner.screenshot, runner.wait_off = start, shot, screenshot, wait_off
        clock = SimpleNamespace(monotonic=lambda: self.now, sleep=sleep)
        with patch.object(run_treefreeze, 'time', clock), patch.object(helper_stream, 'Reader', side_effect=new_reader), \
                patch.object(run_treefreeze.e0.screens, 'time', clock), \
                patch.object(legacy_wizard, 'time', clock), \
                patch.multiple(run_treefreeze.rig, GuiWizardError=legacy_wizard.GuiWizardError,
                               GuiWizard98=lambda *args, **opts: legacy_wizard.GuiWizard98(*args)), \
                patch.multiple(run_treefreeze.q,
                               ShutdownEvents=start_listener, hmp=hmp,
                               hmp_bounded=extra_hmp or Mock(return_value=''),
                               stop_qemu=stop_qemu, send_chord=send_chord, qmp=Mock(return_value=[]),
                               grab=grab or Mock(return_value=None), send_text=send_text or Mock()), \
                patch.object(run_treefreeze.e0.screens, 'blue_message', return_value=blue):
            runner.capture(result, self.root)
        self.assertTrue(all(not r.thread.is_alive() for r in readers))
        self.assertTrue(stopped)
        for call in shutdown.join.call_args_list:
            self.assertEqual(call.kwargs, {'timeout': run_treefreeze.SHUTDOWN_JOIN})
        return result

    @staticmethod
    def wizard_frame(path):
        # These are RGB screenshots from qemuguest.write_png, with filter 0.
        data = path.read_bytes()
        width, height = struct.unpack_from('>II', data, 16)
        size, kind = struct.unpack_from('>I4s', data, 33)
        assert kind == b'IDAT'
        pixels = zlib.decompress(data[41:41 + size])
        stride = width * 3 + 1
        assert pixels[::stride] == b'\0' * height
        rgb = b''.join(pixels[i + 1:i + stride] for i in range(0, len(pixels), stride))
        return run_treefreeze.q.Screen(width, height, rgb)

    def overlay_wizard(self, target, source, region, *, dy=0, dx=0):
        """Copy a rectangle at title-relative coordinates between captured pages."""
        titlebar = run_treefreeze.e0.screens.titlebar
        ty, tx, _ = titlebar(target)
        sy, sx, _ = titlebar(source)
        y0, y1, x0, x1 = region
        data = bytearray(target.rgb)
        width = (x1 - x0 + 1) * 3
        for y in range(y0, y1 + 1):
            out = ((ty + y + dy) * target.w + tx + x0 + dx) * 3
            start = ((sy + y) * source.w + sx + x0) * 3
            data[out:out + width] = source.rgb[start:start + width]
        return run_treefreeze.q.Screen(target.w, target.h, bytes(data))

    def bot_wizard_frames(self):
        intro = self.wizard_frame(TF10_BOT / 'screens/gui-retry-w005-wizard-seen.png')
        shake = lambda i: self.wizard_frame(SHAKE3_SCREENS / f'hubs-retry-w{i:03d}-wizard.png')
        search, locations, hid, uas, finish = (shake(i) for i in (2, 3, 4, 9, 10))
        controller = self.wizard_frame(SHAKE3_SCREENS / 'hubs-w002-wizard.png')
        recommendation = self.wizard_frame(TF5_SCREENS / 'gui-w009-wizard-seen.png')
        label = legacy_wizard.GuiWizard98.BOT_DEVICE[0]
        recommended = self.overlay_wizard(recommendation, intro, label, dy=86, dx=1)
        bot_finish = self.overlay_wizard(finish, intro, label, dy=-31, dx=33)
        wrong_inf = self.overlay_wizard(uas, intro, label)

        # tf6 stopped on welcome. Compose the unseen pages from the real BOT
        # label and same-font wizard captures, including the RDCUMSC.INF glyphs.
        inf_pages = []
        for prefix, parts, name_at, visible_end in (
                (hid, [(182, 283, 182)], 284, 411),                        # C:\WINDOWS\INF\
                (uas, [(182, 305, 182), (333, 368, 306)], 342, 403)):      # C:\USBTEST\USBDRV\98-ME\
            bot_inf = self.overlay_wizard(wrong_inf, uas, (209, 228, 182, 411), dy=-21)
            for x0, x1, dest in parts:
                bot_inf = self.overlay_wizard(bot_inf, prefix, (188, 207, x0, x1), dx=dest - x0)
            for source, x0, x1, offset in (
                (controller, 256, 285, 0),  # RDCU
                (uas, 348, 356, 30),        # M
                (controller, 209, 215, 39), # S
                (controller, 272, 278, 46), # C
                (hid, 325, 343, 53),        # .INF, clipped by the Win98 field when needed
            ):
                dest = name_at + offset
                bot_inf = self.overlay_wizard(bot_inf, source, (188, 207, x0, min(x1, x0 + visible_end - dest)),
                                              dx=dest - x0)
            inf_pages.append(bot_inf)
        return intro, search, locations, inf_pages, bot_finish, recommended, wrong_inf, finish, recommendation

    def test_tf6_progress_timeout_and_unknown_box_keep_evidence(self):
        base = TF6_BOX3 / 'tf6.treefreeze.a-bot-device/98se/screens'
        frame = self.wizard_frame(base / 'gui-retry-w001-box-seen.png')
        later = self.wizard_frame(base / 'gui-retry-end.png')
        unknown = self.overlay_wizard(later, frame, (20, 32, 58, 182), dx=1)
        for final, gap, reason, suffix in (
                (later, 120, 'PnP progress did not complete', 'pnp-progress-timeout'),
                (unknown, 10, 'unknown foreground dialog', 'box-seen')):
            with self.subTest(reason=reason):
                wizard = legacy_wizard.GuiWizard98(1, 'qwerty', self.root, Mock(), 'wait')
                with patch.multiple(run_treefreeze.q, grab=Mock(side_effect=[frame, later, final, final]),
                                    send_chord=Mock(), send_text=Mock()):
                    wizard.poll(0, allow_restart=False)
                    wizard.poll(5, allow_restart=False)
                    with self.assertRaisesRegex(legacy_wizard.GuiWizardError, reason):
                        wizard.poll(gap, allow_restart=False)
                        wizard.poll(gap + 5, allow_restart=False)
                    run_treefreeze.q.send_chord.assert_not_called()
                    run_treefreeze.q.send_text.assert_not_called()
                self.assertTrue(wizard.evidence.endswith(suffix + '.png'))
                self.assertEqual(self.wizard_frame(self.root / wizard.evidence).digest(), final.digest())

    def controller_frames(self):
        frames = [self.wizard_frame(SHAKE3_SCREENS / 'hubs-w001-controller.png')]
        frames += [self.wizard_frame(SHAKE3_SCREENS / f'hubs-w00{i}-{kind}.png')
                   for i, kind in ((2, 'wizard'), (3, 'wizard'), (4, 'restart'))]
        choice = self.wizard_frame(SHAKE3_SCREENS / 'hubs-retry-w002-wizard.png')
        locations = self.wizard_frame(SHAKE3_SCREENS / 'hubs-retry-w003-wizard.png')
        search = [frames[0], frames[0], choice, *([locations] * 4)]
        return search, *frames[1:]

    def controller_grabs(self, prompt=None):
        search, inf, finish, restart = self.controller_frames()
        return Mock(side_effect=search + [inf, inf, finish, finish, prompt or restart, prompt or restart])

    def test_shake3_controller_wizard_finishes_and_retries(self):
        keys = []
        typed = Mock()
        base = receipt('a-bot-disk')
        helper = ['E0 HB 0 00:00:00', *['E0 GUIEJ ' + row for row in base['markers']],
                  'E0 HB 1500 00:00:01', 'E0 POWEROFF']
        result = self.capture_fixture(base, helper, restart=True, grab=self.controller_grabs(), send_text=typed,
                                      chord=lambda key, emit: keys.append(key))
        self.assertEqual([key for key in keys if key != 'f11'],
                         ['ret', 'ret', 'alt-l', 'tab', 'ret', 'ret', 'ret', 'ret'])
        typed.assert_called_once_with(1, run_treefreeze.rig.TARGET, 'qwerty')
        self.assertEqual(result['gui_wizard_restart'], 'guest-reset')
        self.assertEqual(result['helper_timeline'], 'helper-gui-retry.timed.tsv')
        pre_reset = result['gui_pre_reset']
        self.assertEqual(pre_reset['serial_log'], 'serial-gui.log')
        self.assertEqual(pre_reset['helper_timeline'], 'helper-gui.timed.tsv')
        self.assertEqual(pre_reset['serial_records'], [])
        self.assertEqual(pre_reset['heartbeat']['count'], 0)
        self.assertTrue((self.root / pre_reset['restart_screen']).is_file())
        self.assertEqual(len(list(self.root.glob('gui-w*.png'))), 13)
        self.verdict(result, 'PASS')
        self.verdict(rows_where(result, 'ACTIVE', lambda row: row.replace('rdcuxhci.sys', 'other.sys')), 'FAIL')

    def tf5_source_frames(self):
        intro = self.wizard_frame(TF5_SCREENS / 'gui-w002-wizard-seen.png')
        return [intro, intro] + [
            self.wizard_frame(TF5_SCREENS / f'gui-w{i:03d}-controller-source.png')
            for i in range(4, 9)]

    def test_tf5_recommended_rdc_driver_advances_to_finish_and_restart(self):
        updated = self.wizard_frame(TF5_SCREENS / 'gui-w009-wizard-seen.png')
        _, inf, finish, restart = self.controller_frames()
        base = receipt('a-bot-disk')
        helper = ['E0 HB 0 00:00:00', *['E0 GUIEJ ' + row for row in base['markers']],
                  'E0 HB 1500 00:00:01', 'E0 POWEROFF']
        for ready_page in ([], [inf, inf]):
            with self.subTest(ready_page=bool(ready_page)):
                frames = self.tf5_source_frames() + [updated, updated] + ready_page
                frames += [finish, finish, restart, restart]
                keys, typed = [], Mock()
                run_dir = self.root / ('with-inf' if ready_page else 'direct-finish')
                run_dir.mkdir()
                with patch.object(self, 'root', run_dir):
                    result = self.capture_fixture(copy.deepcopy(base), helper, restart=True,
                                                  grab=Mock(side_effect=frames), send_text=typed,
                                                  chord=lambda key, emit: keys.append(key))
                self.assertEqual([key for key in keys if key != 'f11'],
                                 ['ret', 'ret', 'alt-l', 'tab', 'ret', 'ret', 'ret', 'ret']
                                 + ['ret'] * bool(ready_page))
                typed.assert_called_once_with(1, run_treefreeze.rig.TARGET, 'qwerty')
                self.assertEqual(result['gui_wizard_restart'], 'guest-reset')
                self.verdict(result, 'PASS')

    def test_tf5_rejects_other_driver_wrong_device_and_unsequenced_result(self):
        updated = self.wizard_frame(TF5_SCREENS / 'gui-w009-wizard-seen.png')
        y, x, _ = run_treefreeze.e0.screens.titlebar(updated)
        rgb = bytearray(updated.rgb)
        # Move the selected dot to "One of the other drivers".
        for row in range(131, 143):
            a = 3 * ((y + row) * updated.w + x + 143)
            b = a + 3 * 61 * updated.w
            rgb[a:a + 36], rgb[b:b + 36] = rgb[b:b + 36], rgb[a:a + 36]
        other = run_treefreeze.q.Screen(updated.w, updated.h, bytes(rgb))
        rgb = bytearray(updated.rgb)
        for row in range(148, 165):
            start = 3 * ((y + row) * updated.w + x + 158)
            rgb[start:start + 3 * 232] = bytes(updated.px(x + 391, y + row)) * 232
        wrong_name = run_treefreeze.q.Screen(updated.w, updated.h, bytes(rgb))
        for name, frame, after_search in (('other drivers', other, True),
                                           ('wrong device', wrong_name, True),
                                           ('no source', updated, False)):
            with self.subTest(name=name):
                keys = []
                frames = self.tf5_source_frames() if after_search else []
                result = self.capture_fixture(receipt('a-bot-disk'), [],
                                              grab=Mock(side_effect=frames + [frame, frame]),
                                              chord=lambda key, emit: keys.append(key))
                self.verdict(result, 'RIG', 'unknown or out-of-sequence')
                self.assertEqual(keys, ['ret', 'ret', 'alt-l', 'tab', 'ret'] if after_search else [])
                self.assertTrue((self.root / result['gui_wizard_screen']).is_file())

    def test_controller_search_rechecks_button_and_page_before_dispatch(self):
        search, _, _, restart = self.controller_frames()
        intro, _, choice, *_ = search
        wrong_focus = self.overlay_wizard(intro, choice, legacy_wizard.GuiWizard98.NEXT_FOCUS[0])
        for frames, expected, problem in (
                ([wrong_focus, wrong_focus], [], 'unexpected Next button'),
                (search[:3] + [restart] * 3, ['ret', 'ret'], 'unexpected restart dialog')):
            with self.subTest(keys=expected):
                keys, typed = Mock(), Mock()
                result = self.capture_fixture(receipt('b-held-stop'), [],
                                              grab=Mock(side_effect=frames), chord=keys, send_text=typed)
                self.verdict(result, 'RIG', problem)
                self.assertEqual([call.args[0] for call in keys.call_args_list], expected)
                typed.assert_not_called()

    def test_shake3_retry_hid_and_uas_wizard_pages(self):
        wizard = legacy_wizard.GuiWizard98(1, 'qwerty', self.root, Mock(), 'gui-retry')
        pages = ('intro', 'search', 'locations', 'INF', 'Finish')
        actions = [f'{device} {page}' for device in ('HID', 'UAS') for page in pages]
        _, _, _, restart = self.controller_frames()
        with patch.multiple(run_treefreeze.q, grab=Mock(), send_chord=Mock()):
            for i, action in enumerate(actions, 1):
                with self.subTest(page=action):
                    frame = self.wizard_frame(SHAKE3_SCREENS / f'hubs-retry-w{i:03d}-wizard.png')
                    run_treefreeze.q.grab.return_value = frame
                    wizard.poll(i * 10, allow_restart=False)
                    self.assertEqual(run_treefreeze.q.send_chord.call_count, i - 1)
                    wizard.poll(i * 10 + 5, allow_restart=False)
                    self.assertEqual(run_treefreeze.q.send_chord.call_count, i)
                    run_treefreeze.q.send_chord.assert_called_with(1, 'ret', 'qwerty')
                    self.assertIn(f'peripheral wizard: {action} (', wizard.log.call_args.args[0])
            run_treefreeze.q.grab.return_value = restart
            wizard.poll(110, allow_restart=True)
            with self.assertRaisesRegex(legacy_wizard.GuiWizardError, 'unexpected restart'):
                wizard.poll(115, allow_restart=True)
            self.assertEqual(run_treefreeze.q.send_chord.call_count, len(actions))

    def test_tf4_wizard_stuck_is_rig_with_screens(self):
        frame = self.wizard_frame(TF4_SCREENS / 'gui-end.png')
        result = self.capture_fixture(receipt('b-stop'), [], grab=Mock(return_value=frame))
        self.verdict(result, 'RIG', 'keyboard retry limit')
        self.assertEqual(result['helper_lines'], 0)
        self.assertEqual((self.root / 'gui-w001-wizard-seen.png').read_bytes(),
                         (TF4_SCREENS / 'gui-end.png').read_bytes())
        self.assertTrue((self.root / 'gui-end.png').is_file())
        self.assertFalse(result['heartbeat_liveness_ok'])

    def test_restart_requires_completed_sequence_and_matching_prompt(self):
        search, inf, finish, restart = self.controller_frames()
        y, x, _ = run_treefreeze.e0.screens.titlebar(restart)

        def change_pixel(dy, dx):
            row, col = y + dy, x + dx
            self.assertTrue(0 <= row < restart.h and 0 <= col < restart.w)
            rgb = bytearray(restart.rgb)
            rgb[3 * (row * restart.w + col)] ^= 1
            return run_treefreeze.q.Screen(restart.w, restart.h, bytes(rgb))

        other_prompt = change_pixel(30, 58)
        other_question = change_pixel(72, 59)
        other_completion = change_pixel(-87, 116)
        other_focus = change_pixel(105, 110)
        for frames, key_count in (([restart, restart], 0),
                                  (search + [restart, restart], 5),
                                  (search + [inf, inf, other_completion, other_completion], 6),
                                  *((search + [inf, inf, finish, finish, frame, frame], 7)
                                    for frame in (other_prompt, other_question, other_focus))):
            with self.subTest(keys=key_count, screen=frames[-1].digest()):
                keys = []
                result = self.capture_fixture(receipt('b-stop'), [], grab=Mock(side_effect=frames),
                                              chord=lambda key, emit: keys.append(key))
                self.verdict(result, 'RIG', 'unexpected restart dialog')
                self.assertEqual(len(keys), key_count)
                self.assertNotIn('gui_pre_reset', result)
                self.assertTrue((self.root / result['gui_wizard_screen']).is_file())

    def test_same_restart_prompt_without_controller_completion_is_rig(self):
        ehci = HERE / '../../postsplit/ehcileg2-evidence/ehci-s5-stock/screens/b1-w001-restart.png'
        other = self.wizard_frame(ehci)
        self.assertEqual(run_treefreeze.e0.screens.dialog98(other, recognize_restart=True), 'restart')
        search, inf, finish, shake3 = self.controller_frames()
        tf6 = self.wizard_frame(TF6_BOX3 / 'tf6.treefreeze.b-stop/98se/screens/gui-w027-restart.png')
        updated = self.wizard_frame(TF5_SCREENS / 'gui-w009-wizard-seen.png')
        for name, prefix, modal, key_count in (
                ('standalone EHCI restart', search + [inf, inf, finish, finish], other, 7),
                ('shake3 without staged driver', search, shake3, 5),
                ('tf6 without staged driver', search, tf6, 5),
                ('recommendation without Finish', self.tf5_source_frames() + [updated, updated], tf6, 6)):
            with self.subTest(case=name):
                keys = Mock()
                result = self.capture_fixture(receipt('b-held-stop'), [],
                                              grab=Mock(side_effect=prefix + [modal, modal]), chord=keys)
                self.verdict(result, 'RIG', 'unexpected restart dialog')
                self.assertEqual(keys.call_count, key_count)
                self.assertNotIn('gui_pre_reset', result)

    def test_yes_uses_remaining_restart_budget_and_timeout_is_rig(self):
        keys = []
        key_delay = 3

        def chord(key, emit):
            keys.append(key)
            if len(keys) == 8:
                self.assertEqual(key, 'ret')
                run_treefreeze.time.sleep(key_delay)

        result = self.capture_fixture(receipt('b-held-stop'), [], restart=True,
                                      grab=self.controller_grabs(), chord=chord,
                                      reset_wait=run_treefreeze.WIZARD_RESTART - key_delay,
                                      reset_timeout=True)
        self.verdict(result, 'RIG', 'within 90 s of Yes')
        self.assertEqual(len(keys), 8)
        self.assertNotIn('gui_wizard_restart', result)
        self.assertEqual(result['gui_pre_reset']['boot'], 'gui')
        self.assertEqual(result['helper_timeline'], 'helper-gui.timed.tsv')
        self.assertTrue((self.root / result['gui_pre_reset']['restart_screen']).is_file())

    def test_unprefixed_script_error_survives_gui_retry(self):
        error = r'D:\GUIRUN.VBS(47, 5)'
        result = self.capture_fixture(receipt('b-held-stop'), ['E0 POWEROFF'], restart=True,
                                      grab=self.controller_grabs(), reset_rows=[error, 'Expected statement'])
        self.assertEqual(result['gui_wizard_restart'], 'guest-reset')
        self.assertEqual(result['gui_pre_reset']['helper_lines'], 0)
        self.assertNotIn(error, result['helper_records'])
        self.assertEqual(result['guest_script_error'], error)
        self.verdict(result, 'RIG', 'guest script')

    def test_unknown_wizard_and_crash_screens_send_no_keys(self):
        unknown = self.wizard_frame(SHAKE3_SCREENS / 'hubs-retry-w004-wizard.png')
        for blue, reason in ((False, 'unknown or out-of-sequence'), (True, 'text-mode error')):
            with self.subTest(blue=blue):
                keys = Mock()
                result = self.capture_fixture(receipt('b-stop'), [], grab=Mock(return_value=unknown),
                                              chord=keys, blue=blue)
                self.verdict(result, 'RIG', reason)
                keys.assert_not_called()
                self.assertTrue((self.root / result['gui_wizard_screen']).is_file())

    def test_second_completed_wizard_cannot_restart(self):
        search, inf, finish, restart = self.controller_frames()
        frames = search + [inf, inf, finish, finish, restart, restart]
        keys = []
        result = self.capture_fixture(receipt('b-stop'), [], restart=True,
                                      grab=Mock(side_effect=frames * 2),
                                      chord=lambda key, emit: keys.append(key))
        self.verdict(result, 'RIG', 'second restart')
        self.assertEqual(keys, ['ret', 'ret', 'alt-l', 'tab', 'ret', 'ret', 'ret', 'ret',
                                'ret', 'ret', 'alt-l', 'tab', 'ret', 'ret', 'ret'])
        self.assertEqual(result['gui_pre_reset']['boot'], 'gui')
        self.assertTrue((self.root / result['gui_wizard_screen']).is_file())

    def test_media_dialog_as_first_screen_is_driven(self):
        shots = HERE / '../../postsplit/hubleg/results/hubleg-98se-release-r4/98se/screens'
        for name, kind, keys in (('hubs-w003-insert-disk.png', 'insert-disk', ['ret']),
                                  ('hubs-w004-copy-files.png', 'copy-files', ['home', 'shift-end', 'ret'])):
            with self.subTest(kind=kind):
                frame = self.wizard_frame(shots / name)
                wizard = legacy_wizard.GuiWizard98(1, 'qwerty', self.root, Mock(), kind)
                with patch.multiple(run_treefreeze.q, grab=Mock(return_value=frame), send_chord=Mock(),
                                    send_text=Mock()), patch.object(run_treefreeze.e0.screens.time, 'sleep'):
                    wizard.poll(0, allow_restart=True)
                    self.assertEqual(wizard.pending, kind)
                    wizard.poll(5, allow_restart=True)
                    self.assertEqual([call.args[1] for call in run_treefreeze.q.send_chord.call_args_list], keys)
                    if kind == 'copy-files':
                        run_treefreeze.q.send_text.assert_called_once_with(1, run_treefreeze.rig.TARGET, 'qwerty')
                self.assertTrue((self.root / wizard.evidence).is_file())

    def test_shutdown_listener_construction_failure_still_tears_down(self):
        result = self.capture_fixture(receipt('b-stop'), [], listener_start_error=OSError('QMP unavailable'))
        self.verdict(result, 'RIG', 'QMP shutdown listener could not start on gui: QMP unavailable')
        self.assertNotIn('shutdown_reason', result)
        self.assertNotIn('helper_cleanup_error', result)

    def test_shutdown_listener_timeout_is_rig(self):
        for restart in (False, True):
            with self.subTest(restart=restart):
                result = self.capture_fixture(receipt('b-stop'), ['E0 POWEROFF'], restart=restart,
                                              grab=self.controller_grabs() if restart else None,
                                              listener_hangs=True)
                self.verdict(result, 'RIG', 'QMP shutdown listener timed out after 5 s')
                self.assertEqual(result['helper_timeline'], 'helper-gui.timed.tsv')
                self.assertNotIn('gui_wizard_restart', result)
                self.assertFalse(result.get('powered_off', False))

    def test_shutdown_listener_close_unblocks_open_socket(self):
        listener_socket, peer = socket.socketpair()
        self.addCleanup(listener_socket.close)
        self.addCleanup(peer.close)
        peer.sendall(b'{"QMP":{}}\n{"return":{}}\n')
        with patch.object(run_treefreeze.q.socket, 'create_connection', return_value=listener_socket):
            listener = run_treefreeze.q.ShutdownEvents(1)
        self.assertTrue(listener.thread.is_alive())
        self.assertTrue(listener.close(timeout=run_treefreeze.SHUTDOWN_JOIN))
        self.assertIsNone(listener.error)

    def test_shutdown_listener_keeps_event_through_qmp_eof(self):
        listener_socket, peer = socket.socketpair()
        self.addCleanup(listener_socket.close)
        self.addCleanup(peer.close)
        peer.sendall(b'{"QMP":{}}\r\n{"return":{}}\r\n{"event":"SHUT')
        with patch.object(run_treefreeze.q.socket, 'create_connection', return_value=listener_socket):
            listener = run_treefreeze.q.ShutdownEvents(1)
        self.addCleanup(listener.close)
        peer.sendall(b'DOWN","data":{"reason":"guest-reset"}}\r\n')
        peer.shutdown(socket.SHUT_WR)
        self.assertTrue(listener.join(timeout=run_treefreeze.SHUTDOWN_JOIN))
        self.assertEqual(listener.reason, 'guest-reset')
        self.assertIsNone(listener.error)

    def test_tf6_retry_stall_remains_primary_when_listener_does_not_close(self):
        result = self.capture_fixture(receipt('b-stop'), ['E0 HB 0 00:00:00'], restart=True,
                                      grab=self.controller_grabs(), listener_close_hangs_at='gui-retry')
        self.assertEqual(result['gui_shutdown_problem'], 'QMP shutdown listener did not close on gui-retry')
        self.assertFalse(result['stall_forensics']['episodes'][0]['recovered'])
        self.verdict(result, 'FAIL', 'stall ledger FAIL: gui-retry episode 1')
        for leg in ('a-uas-disk', 'b-stop', 'b-descriptors'):
            with self.subTest(leg=leg):
                archive = TF6_BOX3 / f'tf6.treefreeze.{leg}/result.json'
                recorded = json.loads(archive.read_text())
                status, reason = self.verdict(recorded, 'FAIL', 'stall ledger FAIL: gui-retry episode 1')
                self.assertIn('unrecovered', reason)
                self.assertIn('RIG: ' + recorded['gui_shutdown_problem'], reason)

    def test_reset_preserves_pre_reset_terminal_stall_and_serial(self):
        base = receipt('a-bot-disk')
        helper = ['E0 HB 0 00:00:00', *['E0 GUIEJ ' + row for row in base['markers']],
                  'E0 HB 1500 00:00:01', 'E0 POWEROFF']
        first_boot = ['E0 HB 0 00:00:00', 'E0 GUIEJ MOUNTED F:']
        result = self.capture_fixture(base, helper, restart=True, grab=self.controller_grabs(),
                                      reset_rows=first_boot, reset_delay=35)
        episode, = result['stall_forensics']['episodes']
        self.assertEqual(episode['boot'], 'gui')
        self.assertEqual(episode['duration_s'], 35)
        self.assertEqual(result['gui_pre_reset']['serial_records'], first_boot)
        self.assertEqual(result['gui_pre_reset']['heartbeat']['count'], 1)
        self.assertEqual(result['heartbeat']['count'], 2)
        self.assertEqual(verdict.evaluate_rest(result, check_liveness=False)[0], 'PASS')
        self.verdict(result, 'FAIL', 'unrecovered')

    def test_gui_retry_stall_fails_the_leg(self):
        result = self.capture_fixture(receipt('a-bot-disk'), ['E0 HB 0 00:00:00'], restart=True,
                                      grab=self.controller_grabs())
        episode, = result['stall_forensics']['episodes']
        self.assertEqual(episode['boot'], 'gui-retry')
        self.assertIn('helper-gui-retry.timed.tsv', episode['forensics'])
        self.verdict(result, 'FAIL', 'gui-retry episode 1 FREEZE')
        episode['boot'] = 'gui'
        self.verdict(result, 'FAIL', 'gui episode 1 FREEZE')

    def test_tf6_held_stop_register_and_clock_replay(self):
        archived = TF6_BOX3 / 'tf6.treefreeze.b-held-stop'
        boot = archived / '98se'
        raw = (boot / 'stall-01-regs.txt').read_text(encoding='utf-8')
        fields = [stall_capture.registers(row) for row in re.split(r'(?m)^--- sample \d+', raw)[1:]]
        legacy, = json.loads((archived / 'result.json').read_text())['stall_forensics']['episodes']
        self.assertEqual([{key: row[key] for key in ('eip', 'cpl', 'hlt')} for row in fields],
                         legacy['register_samples'])
        self.assertEqual(fields[0], dict(eip='c00339a5', cpl=0, hlt=0, esp='d37d1c14', ebp='d37d1cb4',
                                         cr3='0079e000', eflags='00000246', cs_base='00000000',
                                         ss_base='00000000'))
        self.assertEqual(sum(row['eip'] == 'c00339a5' for row in fields), 3)
        self.assertFalse(verdict.freeze(legacy))
        self.assertEqual(legacy['classification'], 'UNKNOWN')
        stall_capture.helper_clock(legacy, boot / 'helper-gui-retry.timed.tsv', self.root, self.root,
                                   gap_start_s=40.8980251, resumed=False)
        clock = legacy['extra_capture']['helper_clock']
        self.assertEqual((clock['before']['tick_ms'], clock['before']['wall']), (32266, '10:21:55'))
        self.assertIsNone(clock['advanced'])

    def test_long_stall_capture_uses_pinned_monitor_capabilities(self):
        boot = TF6_BOX3 / 'tf6.treefreeze.b-held-stop' / '98se'
        register_dump = re.split(r'(?m)^--- sample \d+', (boot / 'stall-01-regs.txt').read_text())[1]
        calls = []

        def hmp(port, command, deadline):
            self.assertEqual(port, 1)
            self.assertLessEqual(deadline - self.now, 0.751)
            calls.append((command, self.now))
            if command == 'help info':
                return '\n'.join(f'info {item} -- description' for item in ('irq', 'pic', 'lapic', 'registers'))
            if command == 'info pic':
                return 'ioapic0: ver=0x20\npic0: irr=00'
            if command == 'info lapic':
                return 'local apic state not available'
            if command == 'info irq':
                return f'IRQ statistics for isa-i8259:\n 0: {2 * int(self.now)}'
            if command == 'info registers':
                return register_dump
            if command.startswith('x/256bx '):
                return 'readable memory'
            self.fail(f'unexpected monitor command {command}')

        result = self.capture_fixture(receipt('b-held-stop'), ['E0 HB 32266 10:21:55'], extra_hmp=hmp)
        episode, = result['stall_forensics']['episodes']
        extra = episode['extra_capture']
        self.assertEqual((extra['sample_attempts'], extra['register_samples']), (24, 24))
        self.assertGreaterEqual(extra['register_span_s'], 60)
        self.assertEqual(extra['irq_interval_s'], 5)
        self.assertEqual(episode['duration_s'], 330)
        self.assertEqual(len(episode['register_samples']), 8)
        self.verdict(result, 'FAIL', 'unrecovered')
        self.assertEqual(set(extra['skipped']), {'info ioapic', 'info lapic', 'info rtc', 'info pit'})
        self.assertIn('included in info pic', extra['skipped']['info ioapic'])
        self.assertEqual([command for command, _ in calls if command.startswith('x/')],
                         ['x/256bx 0xc0033925', 'x/256bx 0xd37d1b94'] * 24)
        text = (self.root / 'stall-01-watch-registers.txt').read_text()
        self.assertEqual(text.count('CS =0028'), 24)
        self.assertIn('EFLAGS=00000246', text)
        irq = (self.root / 'stall-01-watch-interrupts.txt').read_text()
        self.assertIn('IRQ/s by controller: {"isa-i8259": {"0": 2.0}}', irq)
        self.assertLess(sum((self.root / name).stat().st_size for name in episode['forensics']), 1_000_000)
        self.assertLess(calls[-1][1] - calls[0][1], 90)

    def test_upgrade_stall_extends_original_episode_with_available_rtc(self):
        class PinnedReading:
            def capture_stall(self, tag, stream, proc, gap, started, timed):
                episode = dict(boot=tag, classification='UNKNOWN', recovered=False, forensics=[timed.name])
                self.result['stall_forensics']['episodes'].append(episode)
                details = self.diagnose_stall(tag)
                episode.update(classification=details['kind'], modal=details['modal'])
                return episode

            def diagnose_stall(self, tag):
                return dict(kind='RIG', modal=[])

        self.timed.write_text('0.000\tE0 HB 10 23:59:59\n61.000\tE0 HB 61010 00:01:00\n')
        reading = upgrade_source.upgrade_reading(SimpleNamespace(Reading=PinnedReading))()
        reading.result = {'stall_forensics': {'episodes': []}}
        reading.logs = reading.work = self.root
        reading.qmp, reading.nine = 1, True
        rtc = iter(('2000-12-01 23:59:59', '2000-12-02T00:01:00'))

        def hmp(port, command, deadline):
            if command == 'help info':
                return '\n'.join(f'info {item} -- description' for item in ('rtc', 'pit', 'ioapic', 'lapic'))
            if command == 'info rtc':
                return next(rtc)
            if command == 'info registers':
                self.now = deadline
                raise TimeoutError()
            return 'monitor data'

        clock = SimpleNamespace(monotonic=lambda: self.now,
                                sleep=lambda seconds: setattr(self, 'now', self.now + max(seconds, 0.000001)))
        with patch.object(upgrade_source, 'time', clock), \
                patch.object(upgrade_source.monitor, 'hmp_bounded', side_effect=hmp) as query:
            episode = reading.capture_stall('F2', Mock(resume_at=Mock(return_value=None)),
                                            Mock(poll=Mock(return_value=None)), (0, None), 0, self.timed)
        self.assertIs(episode, reading.result['stall_forensics']['episodes'][0])
        self.assertEqual((episode['classification'], episode['modal'], episode['recovered']), ('RIG', [], False))
        self.assertEqual(episode['extra_capture']['rtc_delta_s'], 61)
        self.assertTrue(episode['extra_capture']['rtc_advanced'])
        self.assertIsNone(episode['extra_capture']['helper_clock']['advanced'])
        self.assertTrue(all((self.root / name).is_file() for name in episode['forensics']))
        commands = [call.args[1] for call in query.call_args_list]
        self.assertEqual(commands.count('info pit'), 1)
        self.assertEqual(commands.count('info ioapic'), 1)
        self.assertEqual(commands.count('info lapic'), 1)
        self.assertIn('info registers: TimeoutError', episode['forensics_errors'])
        self.assertLess(self.now, 90)

    def test_bounded_hmp_reads_qmp_reply_and_ignores_events(self):
        client, peer = socket.socketpair()
        with client, peer:
            peer.sendall(b'{"QMP":{}}\n{"return":{}}\n{"event":"STOP"}\n{"return":"VM status: running"}\n')
            q = run_treefreeze.q
            with patch.object(q.socket, 'create_connection', return_value=client):
                self.assertEqual(q.hmp_bounded(1, 'info status', q.time.monotonic() + 1), 'VM status: running')
            request = peer.recv(4096)
            self.assertIn(b'"execute": "qmp_capabilities"', request)
            self.assertIn(b'"command-line": "info status"', request)

    def test_live_stall_recovery_preserves_leg_e_verdict(self):
        for duration, classification, blue in ((35, 'UNKNOWN', False), (55, 'FREEZE', False),
                                               (118, 'FREEZE', False),
                                               (118, 'MODAL-ERROR', True)):
            with self.subTest(duration=duration, classification=classification):
                self.serial.unlink(missing_ok=True)
                base = receipt('e-late-cli')
                rows = ['E0 GUIEJ ' + row for row in base['markers']]
                pivot = next(i for i, row in enumerate(base['markers'])
                             if row.startswith('SHOTACK ') and row.endswith('unplug-s1'))
                last_marker = base['markers'][pivot]
                sent = False

                def resume(at, emit):
                    nonlocal sent
                    if not sent and at >= duration:
                        sent = True
                        emit([f'E0 HB {duration * 1000} 00:01:58', *rows[pivot + 1:], 'E0 POWEROFF'])

                result = self.capture_fixture(base, ['E0 HB 0 00:00:00', *rows[:pivot + 1]],
                                              resume_at=duration, on_sleep=resume, blue=blue)
                self.assertTrue(result['unplug']['done'])
                self.assertTrue(result['plug']['done'])
                self.assertTrue(result['powered_off'])
                self.assertFalse(result['heartbeat_liveness_ok'])
                episode, = result['stall_forensics']['episodes']
                self.assertEqual(episode['step'], last_marker)
                self.assertEqual(episode['classification'], classification)
                self.assertEqual(episode['detected_host_s'], 30)
                self.assertEqual(episode['duration_s'], duration)
                self.assertEqual(episode['recovered_after_s'], duration - 30)
                clock = episode['extra_capture']['helper_clock']
                self.assertTrue(clock['advanced'])
                self.assertEqual(clock['tick_delta_ms'], duration * 1000)
                if duration == 55:
                    self.assertTrue(0 < episode['extra_capture']['sample_attempts'] < 24)
                self.assertTrue(all((self.root / p).is_file() for p in episode['forensics']))
                self.assertEqual(verdict.evaluate_rest(result, check_liveness=False)[0], 'PASS')
                self.verdict(result, 'STALL-RECOVERED', f'episode 1 {classification}')

    def test_unrecovered_uses_full_watch_and_fails_closed(self):
        base = receipt('a-bot-disk')
        result = self.capture_fixture(base, ['E0 HB 0 00:00:00', 'E0 GUIEJ MOUNTED F:'])
        episode, = result['stall_forensics']['episodes']
        self.assertEqual(episode['duration_s'], 330)
        self.assertFalse(episode['recovered'])
        self.assertIsNone(episode['recovered_after_s'])
        self.verdict(result, 'FAIL', 'unrecovered')

    def test_queued_host_and_guest_gaps_before_dispatch(self):
        self.serial.write_bytes(b'E0 HB 0 00:00:00\nE0 GUIEJ BEGIN 1\n')
        reader = self.reader()
        reader.sample()
        dispatch = helper_stream.Dispatch(reader)
        self.now = 35
        self.append(self.serial, b'E0 HB 35000 00:00:35\nE0 GUIEJ ANSWER 35001\n')
        reader.sample()
        self.now = 36
        self.append(self.serial, b'E0 HB 65000 00:01:05\nE0 GUIEJ RETURN 65001 0\n')
        reader.sample()
        seen, found = [], []

        def before_resume(gap, cutoff):
            found.append((gap, seen[-1].line))
            return gap.resumed

        self.assertTrue(dispatch.advance(seen.append, before_resume, active=lambda: True))
        self.assertEqual(found, [(helper_stream.Gap(0, 35, 35000), 'E0 GUIEJ BEGIN 1'),
                                 (helper_stream.Gap(35, 36, 30000, host=False), 'E0 GUIEJ ANSWER 35001')])

    def test_leg_d_uses_receipts_during_detach_handler(self):
        base = receipt('d-bot-uas')
        rows = ['E0 GUIEJ ' + row for row in base['markers']]
        pivot = next(i for i, row in enumerate(base['markers']) if row.startswith('SHOT ') and row.endswith('detach'))
        dispatch = index_of(base, 'DISPATCH ')
        answer = index_of(base, 'ANSWER2 ')

        for delay_s in (1.49, 1.51):
            with self.subTest(delay_s=delay_s):
                self.serial.unlink(missing_ok=True)
                fed = False

                def second_stop(key, emit):
                    nonlocal fed
                    if key == 'f11' and not fed and self.now == 100:
                        # Earlier checkpoints are also in the first batch.
                        second_stop.keys -= 1
                        if second_stop.keys:
                            return
                        fed = True
                        self.now = 100.25
                        emit(rows[pivot + 1:dispatch + 1])
                        self.now = 100 + delay_s
                        emit([*rows[dispatch + 1:], 'E0 HB 1500 00:00:01', 'E0 POWEROFF'])
                        self.now = 103  # the synchronous F11 handler returns later

                second_stop.keys = sum(row.startswith('E0 GUIEJ SHOT ') for row in rows[:pivot + 1])
                result = self.capture_fixture(copy.deepcopy(base), ['E0 HB 0 00:00:00', *rows[:pivot + 1]],
                                              chord=second_stop)
                self.assertEqual(result['detach']['del_host_s'], 0)
                self.assertAlmostEqual(result['marker_host_s'][dispatch], 0.25)
                self.assertAlmostEqual(result['marker_host_s'][answer], delay_s)
                if delay_s < 1.5:
                    self.verdict(result, 'PASS')
                else:
                    self.verdict(result, 'FAIL', 'over 1.5 s')

    def test_ledger_guards_every_verdict(self):
        for leg in ('a-bot-disk', 'b-held-stop', 'e-late-cli'):
            with self.subTest(leg=leg):
                base = receipt(leg)
                for key in ('stall_forensics', 'heartbeat_liveness_ok'):
                    missing = {k: v for k, v in base.items() if k != key}
                    self.verdict(missing, 'FAIL', 'no stall ledger')
                self.verdict(dict(base, heartbeat_liveness_ok=False), 'FAIL', 'heartbeat liveness')
                episode = dict(boot='gui', number=1, step='BEGIN', detected_host_s=30,
                               classification='UNKNOWN', duration_s=35, forensics=['helper-gui.timed.tsv'],
                               recovered=True, recovered_after_s=5)
                self.verdict(dict(base, stall_forensics={'episodes': [episode]}), 'STALL-RECOVERED', 'episode 1')
                episode['recovered'] = False
                self.verdict(dict(base, stall_forensics={'episodes': [episode]}), 'FAIL', 'unrecovered')


    def replay_qmp_close(self, reset_reads, *, early=False, reset_code=0, final_code=0,
                         final_reads=(b'{"event":"SHUTDOWN","data":{"reason":"guest-shutdown"}}\n', b'')):
        listener_type = run_treefreeze.q.ShutdownEvents
        answer = Event()
        listeners = {}
        keys = []

        def listener_factory(boot, port, on_peer_close):
            first = boot == 'gui'
            reads = iter(reset_reads if first else final_reads)
            sock = Mock()
            sock.makefile.return_value = io.BytesIO(b'{"QMP":{}}\n{"return":{}}\n')

            def recv(_size):
                if first and not answer.wait(0.02):
                    raise TimeoutError
                item = next(reads)
                if isinstance(item, OSError):
                    raise item
                return item

            sock.recv.side_effect = recv
            with patch.object(run_treefreeze.q.socket, 'create_connection', return_value=sock):
                listener = listener_type(port, on_peer_close=on_peer_close)
            self.addCleanup(listener.close)
            listeners[boot] = listener
            if not first or early:
                if early:
                    answer.set()
                self.assertTrue(listener.join(timeout=run_treefreeze.SHUTDOWN_JOIN))
            return listener

        def chord(key, _emit):
            if key != 'f11':
                keys.append(key)
                if len(keys) == 8:  # Yes on the verified restart prompt.
                    answer.set()

        base = receipt('a-bot-disk')
        helper = ['E0 HB 0 00:00:00', *['E0 GUIEJ ' + row for row in base['markers']],
                  'E0 HB 1500 00:00:01', 'E0 POWEROFF']
        result = self.capture_fixture(base, helper, restart=True, grab=self.controller_grabs(),
                                      chord=chord, listener_factory=listener_factory,
                                      reset_code=reset_code, poweroff_code=final_code)
        self.assertEqual(len(keys), 8)
        self.assertTrue(all(not listener.thread.is_alive() for listener in listeners.values()))
        return result

    def test_tf8_shutdown_event_before_windows_connection_reset(self):
        reset = OSError('connection forcibly closed')
        reset.winerror = 10054
        result = self.replay_qmp_close((
            b'{"event":"SHUTDOWN","data":{"reason":"guest-reset"}}\n', reset))
        self.assertEqual(result['gui_pre_reset']['shutdown_reason'], 'guest-reset')
        self.assertEqual(result['gui_pre_reset']['heartbeat']['count'], 0)
        self.assertEqual(result['gui_wizard_restart'], 'guest-reset')
        self.verdict(result, 'PASS')

    def test_tf8_connection_reset_before_shutdown_event_is_read(self):
        result = self.replay_qmp_close((ConnectionResetError('reset before event'),))
        self.assertIsNone(result['gui_pre_reset']['shutdown_reason'])
        self.assertEqual(result['gui_wizard_restart'], 'guest-reset')
        self.verdict(result, 'PASS')

    def test_restart_qmp_disconnect_with_nonzero_exit_is_rig(self):
        result = self.replay_qmp_close((ConnectionResetError('reset before event'),), reset_code=7)
        self.assertNotIn('gui_wizard_restart', result)
        self.verdict(result, 'RIG', 'QEMU exited with code 7 during guest-reset (reset before event)')

    def test_qmp_disconnect_before_restart_answer_is_rig_even_with_event_and_zero_exit(self):
        result = self.replay_qmp_close((
            b'{"event":"RESET","data":{"guest":true}}\n', ConnectionAbortedError('aborted early')),
            early=True)
        self.assertEqual(result['gui_pre_reset']['shutdown_reason'], 'guest-reset')
        self.assertNotIn('gui_wizard_restart', result)
        self.verdict(result, 'RIG', 'QMP disconnected before the restart answer: aborted early')

    def test_retry_poweroff_event_before_connection_abort(self):
        result = self.replay_qmp_close((
            b'{"event":"RESET","data":{"guest":true}}\n', b''),
            final_reads=(b'{"event":"SHUTDOWN","data":{"reason":"guest-shutdown"}}\n',
                         ConnectionAbortedError('aborted after shutdown')))
        self.assertEqual(result['shutdown_reason'], 'guest-shutdown')
        self.assertTrue(result['powered_off'])
        self.verdict(result, 'PASS')

    def test_retry_poweroff_eof_before_event_is_read(self):
        result = self.replay_qmp_close((b'',), final_reads=(b'',))
        self.assertIsNone(result['shutdown_reason'])
        self.assertTrue(result['powered_off'])
        self.verdict(result, 'PASS')

    def test_retry_poweroff_event_does_not_exempt_nonzero_exit(self):
        result = self.replay_qmp_close((b'',), final_code=7)
        self.assertEqual(result['shutdown_reason'], 'guest-shutdown')
        self.assertFalse(result['powered_off'])
        self.verdict(result, 'RIG', 'QEMU exited with code 7 during guest-shutdown')


class Round24aWizard(Check):
    tf8b = HERE.parent / 'tf-fail' / 'tf8b'
    setUp = Round6.setUp
    append = staticmethod(Round6.append)
    capture_fixture = Round6.capture_fixture
    wizard_frame = staticmethod(Round6.wizard_frame)
    overlay_wizard = Round6.overlay_wizard

    def screens(self, box, leg):
        return self.tf8b / box / 'runs' / f'tf8b.treefreeze.{leg}' / '98se' / 'screens'

    def test_tf8b_controller_progress_sends_no_keys_and_stays_bounded(self):
        shots = self.screens('box3', 'a-uas-disk')
        wizard = legacy_wizard.GuiWizard98(1, 'qwerty', self.root, Mock(), 'progress')
        with patch.multiple(run_treefreeze.q, grab=Mock(), send_chord=Mock(), send_text=Mock()), \
                patch.object(run_treefreeze.e0.screens.time, 'sleep'):
            for i, name in enumerate(('gui-w013-copy-files-seen.png', 'gui-w014-copy-files-seen.png',
                                      'gui-w017-copy-files-seen.png', 'gui-w035-copy-files-seen.png')):
                run_treefreeze.q.grab.return_value = self.wizard_frame(shots / name)
                wizard.poll(i * 10, allow_restart=True)
                wizard.poll(i * 10 + 5, allow_restart=True)
                self.assertEqual((self.root / wizard.evidence).read_bytes(), (shots / name).read_bytes())
            self.assertEqual(wizard.pending, 'driver database progress')
            self.assertEqual(wizard.actions, 0)
            self.assertEqual(wizard.copy_typed, 0)
            run_treefreeze.q.send_text.assert_not_called()
            run_treefreeze.q.send_chord.assert_not_called()
            with self.assertRaisesRegex(legacy_wizard.GuiWizardError, 'did not complete'):
                wizard.poll(wizard.MAX_SECONDS, allow_restart=True)

    def test_tf8b_controller_confirms_reset_with_or_without_standalone_finish(self):
        shots = self.screens('box3', 'a-uas-disk')
        bot = self.screens('box3', 'a-bot-disk')

        def load(name):
            return self.wizard_frame(shots / name)

        intro = load('gui-w002-wizard-seen.png')
        source = [intro, intro] + [load(f'gui-w{i:03d}-controller-source.png') for i in range(4, 9)]
        ready = [load(f'gui-w{i:03d}-wizard.png') for i in (10, 12)]
        progress = [load(f'gui-w{i:03d}-copy-files-seen.png') for i in (13, 14, 17, 35)]
        transient, restart = [load(f'gui-w{i:03d}-restart-seen.png') for i in (36, 37)]
        finish = self.wizard_frame(bot / 'gui-w034-wizard.png')
        for finish_frames in ([], [finish, finish]):
            with self.subTest(standalone_finish=bool(finish_frames)):
                run_dir = self.root / ('finish' if finish_frames else 'modal-first')
                run_dir.mkdir()
                frames = source + [frame for frame in ready + progress for _ in range(2)]
                frames += finish_frames + [transient, restart, restart]
                base = receipt('a-bot-disk')
                helper = ['E0 HB 0 00:00:00', *['E0 GUIEJ ' + row for row in base['markers']],
                          'E0 HB 1500 00:00:01', 'E0 POWEROFF']
                keys, typed = [], Mock()
                with patch.object(self, 'root', run_dir):
                    result = self.capture_fixture(base, helper, restart=True, grab=Mock(side_effect=frames),
                                                  send_text=typed, chord=lambda key, emit: keys.append(key))
                self.verdict(result, 'PASS')
                self.assertEqual([key for key in keys if key != 'f11'],
                                 ['ret', 'ret', 'alt-l', 'tab'] + ['ret'] * (4 + bool(finish_frames)))
                typed.assert_called_once_with(1, run_treefreeze.rig.TARGET, 'qwerty')
                self.assertEqual(result['gui_wizard_restart'], 'guest-reset')
                self.assertEqual(result['helper_timeline'], 'helper-gui-retry.timed.tsv')
                self.assertEqual(result['gui_pre_reset']['shutdown_reason'], 'guest-reset')
                evidence = run_dir / result['gui_pre_reset']['restart_screen']
                self.assertEqual(evidence.read_bytes(), (shots / 'gui-w037-restart-seen.png').read_bytes())

    def test_unrelated_edit_field_is_rig_without_keys(self):
        path = (HERE / '../../postsplit/hubleg/results/hubleg-98se-release-r3/98se/screens'
                / 'hubs-w002-copy-files.png')
        keys, typed = Mock(), Mock()
        result = self.capture_fixture(receipt('b-stop'), [], grab=Mock(return_value=self.wizard_frame(path)),
                                      chord=keys, send_text=typed)
        self.verdict(result, 'RIG', 'unverified copy-files prompt')
        keys.assert_not_called()
        typed.assert_not_called()
        self.assertEqual((self.root / result['gui_wizard_screen']).read_bytes(), path.read_bytes())


class Rig24bGuestScriptTopologyTests(unittest.TestCase):
    def test_98se_scripts_do_not_call_wscript_sleep(self):
        for script in ('GUIRUN.VBS', 'USBREAD.VBS'):
            with self.subTest(script=script):
                source = Path(__file__).with_name(script).read_text(encoding='ascii')
                self.assertNotRegex(source, r'(?i)\bWScript\s*\.\s*Sleep\b')

    def test_guest_script_error_is_rig_even_without_return_or_hold(self):
        for box, leg in (('box2', 'a-uas-device'), ('box2', 'b-descriptors'),
                         ('box3', 'b-stop'), ('box3', 'b-held-stop')):
            with self.subTest(leg=leg):
                path = Round24aWizard.tf8b / box / 'runs' / f'tf8b.treefreeze.{leg}' / 'result.json'
                result = json.loads(path.read_text(encoding='utf-8'))
                self.assertIn(r"D:\GUIRUN.VBS: Microsoft VBScript runtime error: Object doesn't support"
                              " this property or method: 'WScript.Sleep'", result['helper_records'])
                status, reason = verdict.evaluate(result)
                self.assertEqual(status, 'RIG')
                self.assertIn("Object doesn't support this property or method", reason)

        held = dict(receipt('b-held-stop'), rendezvous=[], hold_trace_ok=False)
        for records, error in (
                (['Windows Script Host', 'Microsoft', 'VBScript runtime error'], 'Microsoft\nVBScript runtime error'),
                (["Error: Object doesn't support this method"], "Error: Object doesn't support this method"),
                ([r'Script: D:\USBREAD.VBS(47, 5)'], r'Script: D:\USBREAD.VBS(47, 5)'),
                ([r'D:\GUIRUN.VBS(47, 5) Microsoft VBScript compilation error: Expected statement'],
                 r'D:\GUIRUN.VBS(47, 5) Microsoft VBScript compilation error: Expected statement')):
            with self.subTest(records=records):
                result = dict(held, helper_records=['E0 SD VBSEND', *records, 'E0 POWEROFF'])
                self.assertEqual(verdict.evaluate(result), ('RIG', 'RIG: guest script: ' + error))
        self.assertIsNone(verdict.guest_script_error([r'E0 SD run D:\GUIRUN.VBS', 'E0 SD VBSEND']))
        self.assertEqual(verdict.evaluate(dict(held, gui_wizard_problem='unexpected restart dialog')),
                         ('RIG', 'RIG: GUI hardware wizard: unexpected restart dialog'))
        held['markers'] = ['RETURN 5001 88']
        self.assertEqual(verdict.evaluate(held), ('RIG', 'helper returned 88: ' + verdict.RIG_RC[88]))

    def test_choice_timer_delay_model(self):
        source = (HERE / 'GUIRUN.VBS').read_text(encoding='ascii')
        elapsed = re.search(r'Function Elapsed\(t0\)\s+Elapsed = Timer - t0\s+'
                            r'If Elapsed < 0 Then Elapsed = Elapsed \+ (\d+)\s+End Function', source)
        pause = re.search(r'Sub Pause\(seconds\)\s+Dim t0\s+t0 = Timer\s+'
                          r"(?:'[^\n]+\s+)?If seconds >= (\d+) Then\s+"
                          r'sh\.Run "command\.com /c choice /c:x /t:x," & Int\(seconds\) & " /n >nul", 0, True\s+'
                          r'End If\s+Do While Elapsed\(t0\) < seconds\s+Loop\s+End Sub', source)
        self.assertIsNotNone(elapsed)
        self.assertIsNotNone(pause)
        day, choice_threshold = int(elapsed[1]), int(pause[1])
        self.assertEqual((day, choice_threshold), (86400, 1))

        def model(seconds, start, choice_works, samples):
            choice = int(seconds) if seconds >= choice_threshold else 0
            for offset in samples:
                if choice_works and offset < choice:
                    continue
                delta = (start + offset) % day - start
                if delta < 0:
                    delta += day
                if delta >= seconds:
                    return choice, offset
            self.fail('Timer samples did not reach the requested delay')

        for seconds, start, choice_works, expected in (
                (0.025, 100, True, (0, 0.025)),
                (1.0, 100, True, (1, 1.0)),
                (5.5, 100, True, (5, 5.5)),
                (5.5, 100, False, (5, 5.5)),
                (5.5, 86399, True, (5, 5.5)),
                (5.5, 86399, False, (5, 5.5))):
            with self.subTest(seconds=seconds, start=start, choice_works=choice_works):
                self.assertEqual(model(seconds, start, choice_works, [0, seconds / 2, seconds]), expected)

    def test_unsplit_fixtures_attach_uas_after_its_scsi_disk(self):
        bot = 'Device 0.1, Port 2, Speed 5000 Mb/s, Product QEMU USB MSD, ID: bot'
        uas = 'Device 0.0, Port 3, Speed 5000 Mb/s, Product USB Attached SCSI HBA, ID: uas'
        runner = SimpleNamespace(a=SimpleNamespace(leg='d-bot-uas'), qmp=1, note=Mock())
        qmp = Mock()

        def hmp(port, command, **kwargs):
            if command == 'info usb':
                self.assertEqual([(name, args.get('driver')) for _, name, args in
                                  (call.args for call in qmp.call_args_list)],
                                 [('device_add', 'usb-storage'), ('device_add', 'usb-uas'),
                                  ('device_add', 'scsi-hd'), ('qom-set', None)])
                qmp.assert_called_with(port, 'qom-set', {
                    'path': '/machine/peripheral/uas', 'property': 'attached', 'value': True})
                return bot + '\n' + uas
            return ''

        with tempfile.TemporaryDirectory() as logs, patch.multiple(run_treefreeze.q, qmp=qmp, hmp=hmp):
            result = {}
            run_treefreeze.Reading.attach(runner, result, Path(logs))
        self.assertTrue(result['topology_ok'])

    def test_wrong_missing_and_duplicate_topology_stay_closed(self):
        uas = 'Device 0.0, Port 2, Speed 5000 Mb/s, Product USB Attached SCSI HBA, ID: uas'
        runner = SimpleNamespace(a=SimpleNamespace(leg='b-held-stop'), qmp=1, note=Mock())
        for usb in ('', uas.replace('5000', '12'), uas.replace('Port 2', 'Port 3'),
                    uas.replace('ID: uas', 'ID: bot'), uas + '\n' + uas):
            with self.subTest(usb=usb), tempfile.TemporaryDirectory() as logs, \
                    patch.multiple(run_treefreeze.q, qmp=Mock(), hmp=Mock(return_value=usb)), \
                    patch.object(run_treefreeze.time, 'sleep'):
                result = receipt('b-held-stop')
                run_treefreeze.Reading.attach(runner, result, Path(logs))
                self.assertIs(result['topology_ok'], False)
                self.assertFalse(result['usb_topology'][0]['ok'])
                self.assertEqual((Path(logs) / 'usb-gui.txt').read_text(), usb)
                self.assertEqual(run_treefreeze.q.hmp.call_args_list.count(
                    unittest.mock.call(1, 'info usb', timeout=10)), 10)
                self.assertEqual(verdict.evaluate(result), ('RIG', 'RIG: ' + verdict.TOPOLOGY_PROBLEM))
        for value in (None, False, 'true'):
            with self.subTest(value=value):
                result = receipt('b-held-stop')
                result['topology_ok'] = value
                result['rendezvous'] = []
                self.assertEqual(verdict.evaluate(result),
                                 ('RIG', 'RIG: QEMU USB topology receipt missing or wrong'))


class Round24cBox2(unittest.TestCase):
    def test_upgrade_draft_and_destinations(self):
        draft = (HERE / 'GUESTJOBS-C-draft.txt').read_text()
        self.assertIn('ROUND tf13\n', draft)
        jobs = [json.loads(line[7:]) for line in draft.splitlines() if line.startswith('GUESTQ ')]
        self.assertEqual([job['id'] for job in jobs], list(stage.UPGRADE))
        for job in jobs:
            with self.subTest(leg=job['id']):
                self.assertEqual(job['machine'], 'remote')
                self.assertEqual(job['args'], [job['id']])
                self.assertEqual(job['bases'], ['win98-clean.qcow2', stage.CD])
                self.assertEqual(job['command'], 'D:/remote-usage/scratch/treefreeze/rig12c/stage/leg.ps1')
                self.assertEqual(stage.stage_destinations('preview', job['id']),
                                 {'remote': job['command'].removesuffix('/leg.ps1')})
        self.assertEqual(stage.stage_destinations('preview', 'e-late-cli'),
                         {'remote': 'D:/remote-usage/scratch/treefreeze/rig12/stage'})
        with self.assertRaises(ValueError):
            stage.stage_destinations('rig9', 'a-bot-disk')

    def test_upgrade_kit_carries_every_pinned_source(self):
        pinned = json.loads((HERE / 'upgrade/runner-pin.json').read_text())
        ordinary = stage.staging_files()
        upgraded = stage.staging_files(upgrade=True)
        self.assertEqual(len(pinned), 112)
        self.assertLess(ordinary.keys(), upgraded.keys())
        self.assertIn('upgrade/98se.qcow2', upgraded)
        self.assertIn('upgrade/x98upg/BOX3-STAGE-SHA256.json', upgraded)
        for name, digest in pinned.items():
            target = upgrade_source.GUARD_FILES.get(name, Path('upgrade/x98upg/stage') / name)
            with self.subTest(target=target):
                self.assertEqual(stage.sha(upgraded[target.as_posix()]), digest)

    def test_renamed_upgrade_kit_uses_its_own_pinned_source_or_fails(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work) / 'renamed-kit'
            with self.assertRaisesRegex(ValueError, 'source kit manifest missing'):
                upgrade_source.checked_runner_inputs(root)
            files = stage.staging_files(upgrade=True)
            for name, source in files.items():
                if name.startswith('upgrade/'):
                    target = root / name
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(source, target)
            pinned, _ = upgrade_source.checked_runner_inputs(root)
            self.assertEqual(len(pinned), 112)
            with patch.object(upgrade_source, 'HERE', root):
                self.assertEqual(upgrade_source.checked_inputs(
                    Path('E:/rdc-usb-vm/nvme34t/cxG2-remote-qa/bases/win98-clean.qcow2')), 112)
            (root / 'upgrade/x98upg/BOX3-STAGE-SHA256.json').unlink()
            with self.assertRaisesRegex(ValueError, 'source kit manifest missing'):
                upgrade_source.checked_runner_inputs(root)


class Round26(Check):
    setUp = Round6.setUp
    wizard_frame = staticmethod(Round6.wizard_frame)

    def test_all_rejected_uas_pages_continue_to_captured_finish(self):
        tf10 = HERE.parent / 'tf-fail' / 'tf10'
        runs = [(tf10 / box / 'runs', batch, leg, prefix, ready) for box, batch, leg, prefix, ready in (
            ('box3', 'tf10', 'a-uas-disk', 'gui-retry', 10),
            ('box2', 'tf10', 'a-uas-device', 'gui-retry', 9),
            ('box3', 'tf10', 'b-stop', 'gui-retry', 9),
            ('box2', 'tf10', 'b-descriptors', 'gui-retry', 9),
            ('box3', 'tf10', 'b-held-stop', 'gui-retry', 10),
            ('box2', 'tf10', 'd-bot-uas', 'gui-retry', 9),
            ('box2', 'tf10', 'e-late-cli', 'gui-retry', 12),
            ('box2', 'tf10c', 'c-uas-disk', 'gui', 10),
            ('box2', 'tf10c', 'c-uas-device', 'gui', 11),
        )]
        finish = self.wizard_frame(SHAKE3_SCREENS / 'hubs-retry-w010-wizard.png')
        for root, batch, leg, prefix, ready in runs:
            with self.subTest(batch=batch, leg=leg):
                shots = root / f'{batch}.treefreeze.{leg}' / '98se' / 'screens'
                names = [f'{prefix}-w{i:03d}-wizard.png' for i in range(ready - 5, ready, 2)]
                names.append(f'{prefix}-w{ready:03d}-wizard-seen.png')
                wizard = legacy_wizard.GuiWizard98(1, 'qwerty', self.root, Mock(), f'{batch}-{leg}')
                with patch.multiple(run_treefreeze.q, grab=Mock(), send_chord=Mock(), send_text=Mock()):
                    for i, (frame, page) in enumerate(zip(
                            [self.wizard_frame(shots / n) for n in names] + [finish],
                            ('intro', 'search', 'locations', 'INF', 'Finish'))):
                        run_treefreeze.q.grab.return_value = frame
                        wizard.poll(10 * i, allow_restart=False)
                        wizard.poll(10 * i + 5, allow_restart=False)
                        self.assertIn(f'peripheral wizard: UAS {page} (', wizard.log.call_args.args[0])
                    self.assertFalse(wizard.peripheral_pages)
                    self.assertEqual([call.args[1] for call in run_treefreeze.q.send_chord.call_args_list],
                                     ['ret'] * 5)
                    run_treefreeze.q.send_text.assert_not_called()

    def test_uas_ready_still_checks_order_title_body_focus_and_inf(self):
        shots = (HERE.parent / 'tf-fail/tf10/box3/runs/tf10.treefreeze.a-uas-disk/98se/screens')
        ready = self.wizard_frame(shots / 'gui-retry-w010-wizard-seen.png')
        W = legacy_wizard.GuiWizard98
        y, x, _ = run_treefreeze.e0.screens.titlebar(ready)

        def changed(region):
            dy, _, dx, _ = region
            pixel = ((y + dy) * ready.w + x + dx) * 3
            rgb = bytearray(ready.rgb)
            rgb[pixel] ^= 1
            return run_treefreeze.q.Screen(ready.w, ready.h, bytes(rgb))

        for name, frame in [('order', ready), ('title', changed(W.TITLE[0])),
                            ('body', changed(W.UAS_FOUND[0])), ('focus', changed(W.NEXT_FOCUS[0])),
                            ('INF', changed(W.UAS_INF[0][0]))]:
            with self.subTest(check=name):
                wizard = W(1, 'qwerty', self.root, Mock(), 'uas-' + name)
                if name != 'order':
                    for i in range(6, 9):
                        earlier = self.wizard_frame(SHAKE3_SCREENS / f'hubs-retry-w{i:03d}-wizard.png')
                        self.assertIsNotNone(wizard.peripheral_action(
                            earlier, run_treefreeze.e0.screens.titlebar(earlier)))
                with patch.multiple(run_treefreeze.q, grab=Mock(return_value=frame), send_chord=Mock()):
                    wizard.poll(10, allow_restart=False)
                    with self.assertRaises(legacy_wizard.GuiWizardError):
                        wizard.poll(15, allow_restart=False)
                    run_treefreeze.q.send_chord.assert_not_called()

    def test_uas_locating_box_is_passive(self):
        frame = self.wizard_frame(SHAKE3_SCREENS / 'plug-uas-5.png')
        wizard = legacy_wizard.GuiWizard98(1, 'qwerty', self.root, Mock(), 'uas-locating')
        with patch.multiple(run_treefreeze.q, grab=Mock(return_value=frame), send_chord=Mock()):
            wizard.poll(10, allow_restart=False)
            wizard.poll(15, allow_restart=False)
            self.assertEqual(wizard.pending, 'PnP progress')
            self.assertTrue(wizard.evidence.endswith('-pnp-progress.png'))
            run_treefreeze.q.send_chord.assert_not_called()

    def test_disk_zero_match_journal_keeps_rig_with_port_readings(self):
        result = receipt('a-bot-disk')
        markers = result['markers']
        del markers[next(i for i, row in enumerate(markers) if row.startswith('ITEM ')):]
        usb = usb_id('bot')
        markers.extend([
            'ITEM 1000 1 1 Root hub | SR: none', f'ITEMID 1001 1 1 {ROOTHUB}',
            'ITEM 1002 1 2 USB port 2 on xHCI | SR: can be stopped here', f'ITEMID 1003 1 2 {usb}',
            'SCAN 1004 1 2', 'ERROR 1005 target matches=0', 'NO_MATCH 1006 1 disk ports=1',
            'ROW_LABEL 1007 1 1 Root hub', 'ROW_LABEL 1008 1 2 Port 2: QEMU HARDDISK',
            'ROW_LABELS 1009 1 2/2', f'PORT_ROW 1010 1 2 id={usb}',
            'PORT_DETAIL 1011 1   Status: 0x0000000A (started)', 'PORT_DETAIL 1012 2   Problem code: 0',
            'PORT_DETAIL 1013 3   Safely Remove: can be stopped here (Action > Safely Remove)',
            'SHOT 1014 no-match', 'SHOTACK 1015 no-match',
            'MENU_PORT 1016 GRAYED via=popup popup=00000D10',
            'PORT_MENU_CLOSED 1017 sent=1 visible=0', 'RETURN 1018 94',
        ])
        result['screenshots']['no-match'] = SHOT
        result['screenshot_ticks']['no-match'] = 1014
        verdict.record_gui_diagnostics(result)
        scan = result['disk_scan']
        self.assertEqual(scan['screenshot'], SHOT)
        self.assertEqual([(row['text'], row['instance_id']) for row in scan['rows']],
                         [('Root hub', ROOTHUB), ('Port 2: QEMU HARDDISK', usb)])
        self.assertEqual(scan['port']['menu'], 'grayed')
        self.assertEqual(scan['port']['devnode_state'], '0x0000000A (started)')
        self.assertIsNone(scan['port']['removal_policy'])
        self.verdict(result, 'RIG', 'disk node was not rendered separately on this topology (port-only layout)')
        menu = next(i for i, row in enumerate(markers) if row.startswith('MENU_PORT '))
        markers[menu] = markers[menu].replace('GRAYED', 'ENABLED')
        markers.insert(menu - 2, 'PORT_DETAIL 1013 4   Removal policy: Expect orderly removal')
        verdict.record_gui_diagnostics(result)
        self.assertEqual(result['disk_scan']['port']['menu'], 'enabled')
        self.verdict(result, 'RIG', 'removal policy Expect orderly removal')
        for replacement, reason in (
            ('PORT_MENU_CLOSED 1017 sent=0 visible=1', 'popup cleanup was not verified'),
            ('POST 1017 pid=4294 hwnd=00000C2C msg=0111 wp=00000001 lp=00000000', 'read-only'),
        ):
            bad = edit(result, 'PORT_MENU_CLOSED 1017 sent=1 visible=0', replacement)
            self.verdict(bad, 'FAIL' if reason == 'read-only' else 'RIG',
                         reason)
        focus_lost = edit(drop(result, 'MENU_PORT '), 'PORT_MENU_CLOSED 1017 sent=1 visible=0',
                          'PORT_MENU_CLOSED 1017 sent=0 visible=1')
        self.verdict(focus_lost, 'RIG', 'popup cleanup was not verified')
        self.verdict(edit(result, 'SHOTACK 1015 no-match', 'ERROR 1015 phase=shot-no-match rc=89 failedMessage=0'),
                     'RIG', 'screenshot capture')
        self.verdict(dict(result, screenshots={}), 'RIG', 'screenshot capture')
        self.verdict(edit(result, 'NO_MATCH 1006 1 disk ports=1', 'NO_MATCH 1006 1 disk ports=0'),
                     'FAIL', 'owning USB port row is absent')
        self.verdict(edit(result, f'ITEMID 1003 1 2 {usb}', 'ITEMID 1003 1 2 -'),
                     'FAIL', 'owning USB port row is absent')


    def test_result_child_failure_journal_keeps_drive_evidence_and_result_gate(self):
        result = receipt('a-bot-device')
        markers = result['markers']
        i = next(i for i, row in enumerate(markers) if row.startswith('DRIVE_GONE '))
        tick = int(markers[i].split()[1]) - 30
        markers[i:i] = [
            f'RET {tick} pid=4294 hwnd=00000D50 msg=0400 ok=1 reply=534B0001 err=0 elapsed=3',
            f'RESULT_OK {tick + 1} hwnd=00000000 class=- visible=0 enabled=0 valid=0',
            f'RESULT_ENTER {tick + 2} hwnd=00000D50', f'RESULT_CLOSED {tick + 3} 1',
            f'DRIVE_MAP {tick + 4} F: type=1 mask=0000000F',
        ]
        result['marker_host_s'] = host_times(markers)[1]
        verdict.record_gui_diagnostics(result)
        self.assertTrue(result['drive_map']['gone'])
        self.verdict(result, 'PASS')
        with patch.dict(result, markers=[row.replace('mask=0000000F', 'mask=0000002F') for row in markers]):
            self.verdict(result, 'FAIL', 'drive-map reading disagrees')
        markers[i + 3] = markers[i + 3][:-1] + '0'
        markers.insert(i + 4, f'ERROR {tick + 4} phase=result-click rc=96 failedMessage=0')
        markers[-1] = markers[-1][:-1] + '96'
        self.verdict(result, 'RIG', 'F: disappearance verified')
        for index, row in enumerate(markers):
            if row.startswith(('RESULT ', 'RESULT_LINE ')):
                markers[index] = re.sub(r'Windows has stopped .*', 'The device list changed; nothing was stopped', row)
        self.verdict(result, 'FAIL', 'the Tree refused')

    def test_no_match_and_dismissal_source_paths(self):
        scan = guiej_slice('static int scan(', '/* ---- foreground')
        self.assertRegex(scan, r'(?s)if \(!matches\).*zero_match_evidence\(.*return 94;')
        read_rows = guiej_slice('static int row_labels(int pass, const HTREEITEM *items, int first, int end, int verify_disk)\n{',
                                '/* ---- dialogs')
        self.assertRegex(read_rows, r'(?s)MapViewOfFile.*0x80000000UL.*send_ms\(tree, TVM_GETITEMA,.*500,')
        self.assertRegex(read_rows, r'(?s)live_target\(id, 0,.*PORT_DETAIL.*!checkpoint\(.*fail\(89, "shot-no-match"\).*open_action\(.*if \(opened\).*cancel_inspection\(popup\)')
        self.assertNotRegex(read_rows, r"key\(|\bpost\(|IDM_EJECT|VK_DELETE")
        cancel = guiej_slice('static void cancel_inspection(', 'static void close_menu(')
        self.assertIn('SendMessageTimeoutA(mainWindow, WM_CANCELMODE', cancel)
        self.assertNotIn('GetForegroundWindow', cancel)
        opened = guiej_slice('static int open_action(', '/* Is `popup`')
        inspection = opened[opened.index('if (opened)'):opened.index('} else {')]
        self.assertIn("post(mainWindow, WM_SYSCOMMAND, SC_KEYMENU, 'a')", inspection)
        self.assertNotRegex(inspection + cancel, r'WM_COMMAND|VK_RETURN|VK_DELETE|\bkey(?:bd_event)?\(')
        dismiss = guiej_slice('static int result_in_front(', 'static void first_gone(')
        self.assertRegex(dismiss, r'(?s)GetForegroundWindow\(\).*pid == treePid.*owner == mainWindow.*front == dialog.*"#32770".*"RDC USB Tree".*RESULT_MISMATCH')
        self.assertRegex(dismiss, r'(?s)DM_GETDEFID.*LOWORD\(reply\) != IDOK.*RESULT_OK.*visible=%d enabled=%d')
        self.assertRegex(dismiss, r'(?s)if \(result_in_front\(dialog, suffix\)\) \{\s*key\(VK_RETURN\).*RESULT_CLOSED')
        stop = guiej_slice('static int run_stop(', 'static int soft_text(char *out, DWORD cap)\n{')
        self.assertRegex(stop, r'(?s)!dismiss\(dialog, suffix\).*rc = fail\(96, "result-click"\);\s*drive_map:')
        self.assertRegex(stop, r'(?s)drive_map:.*GetDriveTypeA.*GetLogicalDrives.*DRIVE_MAP.*return rc;')


class DiskNode(Check):
    def test_port_only_tf10_journal(self):
        # tf10 stopped at the result modal. Replay the real chain, row inventory,
        # confirmation and result body with synthetic rig27 binding and dismissal.
        run = HERE.parent / 'tf-fail/tf10/box2/runs/tf10.treefreeze.a-bot-device/98se'
        source = (run / 'helper-gui-retry.timed.tsv').read_text(encoding='ascii', errors='replace')
        live = [row for line in source.splitlines() if '\tE0 GUIEJ ' in line
                for row in [line.split('\tE0 GUIEJ ', 1)[1]]]
        result = receipt('a-bot-disk')
        rows = result['markers']

        def replace_block(prefixes, replacement):
            indices = [i for i, row in enumerate(rows) if row.startswith(prefixes)]
            self.assertTrue(indices)
            tick = rows[indices[0]].split()[1]
            for i in reversed(indices):
                del rows[i]
            rows[indices[0]:indices[0]] = [re.sub(r'^(\S+) \d+ ', rf'\g<1> {tick} ', row) for row in replacement]

        disk_live = [row for row in live if row.startswith('LIVE ') and
                     ('id=ESDI\\' in row or 'id=RDCUMS\\GENDISK\\' in row)]
        self.assertEqual(len(disk_live), 2)
        fake_esdi = next(r.split()[3][3:] for r in rows if r.startswith('DISK_BIND '))
        real_esdi = next(r.split()[2][3:] for r in disk_live if 'id=ESDI\\' in r)
        real_bridge = next(r.split()[2][3:] for r in disk_live if 'id=RDCUMS\\' in r)
        replace_block(('LIVE ',), [next(r for r in live if r.startswith('LIVE ') and 'id=USB\\VID_' in r)])
        active_hash = next(i for i, row in enumerate(rows) if row.startswith('AHASH '))
        tick = rows[active_hash].split()[1]
        rows[active_hash + 1:active_hash + 1] = [re.sub(r'^LIVE \d+ ', f'LIVE {tick} ', row) for row in disk_live]
        bind = index_of(result, 'DISK_BIND ')
        for i in (bind - 1, bind):
            rows[i] = rows[i].replace(fake_esdi, real_esdi).replace(CHILD['bot'].format(s='X98BOT01'), real_bridge)
        replace_block(('ITEM ', 'ITEMID ', 'SCAN '),
                      [row for row in live if row.startswith(('ITEM ', 'ITEMID ', 'SCAN '))])
        label = index_of(result, 'ROW_LABEL ')
        rows[label] = rows[label].replace('1 2 ', '1 10 ').replace('QEMU HARDDISK', 'QEMU QEMU HARDDISK')
        target = index_of(result, 'TARGET ')
        rows[target] = rows[target].replace('1 2 ', '1 10 ')
        for prefixes in (('CONFIRM_LINE ', 'CONFIRM '), ('RESULT_LINE ', 'RESULT ')):
            replace_block(prefixes, [row for row in live if row.startswith(prefixes)])
        result['marker_host_s'] = host_times(rows)[1]
        verdict.record_gui_diagnostics(result)
        self.assertEqual(result['disk_node']['binding']['disk'], real_esdi)
        self.assertEqual(result['disk_node']['row']['index'], 10)
        self.assertTrue(result['disk_node']['drive_map']['gone'])
        self.verdict(result, 'PASS', 'no separate disk row on 98 SE by design')
        self.verdict(drop(result, 'RESULT_CLOSED '), 'FAIL', 'dialog closure')

    def test_gui_port_and_direct_uas_layouts(self):
        port = receipt('a-uas-disk')
        self.verdict(port, 'PASS', 'disk-labelled port row')
        direct = receipt('a-uas-disk', uas_disk_row=True)
        self.verdict(direct, 'PASS', 'ordered Tree evidence')
        leaf = next(r.split()[2][3:] for r in direct['markers'] if r.startswith('LIVE ') and 'id=ESDI\\' in r)
        bridge = CHILD['uas'].format(s=stage.SERIAL['uas'])
        bridge_row = rows_where(direct, ('TARGET ', 'ITEMID ', 'CONFIRMDLG '), lambda row: row.replace(leaf, bridge))
        self.verdict(bridge_row, 'PASS', 'ordered Tree evidence')
        for bad, why in (
            (drop(direct, 'DISK_BIND '), 'bind'),
            (drop(direct, 'DISK_LINK '), 'ownership link'),
            (rows_where(direct, 'CONFIRM_LINE ', lambda row: row.replace('USB disk (RDC)', 'other')), 'stop set'),
            (drop(direct, 'DRIVE_MAP '), 'drive-map'),
        ):
            self.verdict(bad, 'FAIL', why)
        for bad, why in (
            (edit(port, 'DISK_BIND ', 'IGNORED '), 'bind'),
            (rows_where(port, 'DISK_BIND ', lambda row: row.replace(' F:', ' G:')), 'mounted letter binding'),
            (drop(port, 'ROW_LABEL '), 'port label'),
            (rows_where(port, 'CONFIRM_LINE ', lambda row: row.replace('USB disk (RDC)', 'other')),
             'stop set'),
            (rows_where(port, 'DRIVE_MAP ', lambda row: row.replace('0000000F', '0000002F')), 'drive-map'),
        ):
            self.verdict(bad, 'FAIL', why)

    def test_cli_child_id_proof_and_media(self):
        for leg in stage.DISK_CLI:
            with self.subTest(leg=leg), tempfile.TemporaryDirectory() as tmp:
                config = Path(tmp) / 'media'
                stage.guest_media(config, leg, HERE)
                disk, row, op, *_ = stage.LEGS[leg]
                self.assertEqual((config / 'GUICFG.TXT').read_text().splitlines()[:7],
                                 [disk, row, stage.model(leg), stage.SERIAL[disk], op, 'unheld', 'gui'])
                result = receipt(leg)
                verdict.record_cli_outputs(result)
                verdict.record_gui_diagnostics(result)
                self.assertEqual(result['cli_outputs']['1']['code'], 0)
                self.assertEqual(len(result['disk_node']['device_tree_after']), 3)
                self.verdict(result, 'PASS', 'routed the ESDI disk instance')

    def test_cli_fails_closed(self):
        for leg in stage.DISK_CLI:
            with self.subTest(leg=leg):
                self.check_cli_failure_cases(receipt(leg))

    def check_cli_failure_cases(self, base):
        tree = next(r for r in base['markers'] if r.startswith('CLI_TREE1 ') and 'id=USB\\' in r)
        for bad, why in (
            (rows_where(base, 'CLI_BEGIN1 ', lambda row: row.replace('id=ESDI', 'id=USB')), 'names USB'),
            (rows_where(base, 'CLI_EXIT1 ', lambda row: row.replace('code=0', 'code=1')), 'CLI exit 1'),
            (rows_where(base, 'CLI_EXIT1 ', lambda row: re.sub(r'pid=\d+', 'pid=1', row)), 'exit record is for process'),
            (rows_where(base, 'CLI_EXIT1 ', lambda row: re.sub(r'bytes=\d+', 'bytes=1', row)), 'exit record says bytes'),
            (drop(base, 'DISK_LINK '), 'ownership link'),
            (rows_where(base, 'CLI_ANSWER1 ', lambda row: row.replace('hwnd=', 'hwnd=F')[:-1]),
             'answer is not for the confirmation'),
            (rows_where(base, 'CLI_RAW1 ', lambda row: row[:-2] + '00'), 'differs from'),
            (rows_where(base, 'CLI_GONE1 ', lambda row: row.replace('gone=1', 'gone=0')), 'disappearance'),
            (edit(base, tree, tree.replace('0000000D', '00000000')), 'device tree'),
            (edit(base, tree, tree.replace('0000000D', '00000005')), 'device tree'),
            (drop(base, 'CLI_TREE1 '), 'device tree'),
            (drop(base, 'IMAGE '), 'IMAGE'),
        ):
            self.verdict(bad, 'FAIL', why)
        text = b'Wrong device stopped.\r\n'
        raw = rows_where(base, 'CLI_RAW1 ', lambda row: row.rsplit(' ', 1)[0] + ' ' + text.hex())
        digest = hashlib.sha256(text).hexdigest()
        hashed = rows_where(raw, 'CLI_HASH1 ', lambda row: re.sub(r'[0-9a-f]{64}', digest, row))
        size = rows_where(hashed, 'CLI_EXIT1 ', lambda row: re.sub(r'bytes=\d+', f'bytes={len(text)}', row))
        self.verdict(size, 'FAIL', 'Wrong device stopped.')


class Round28(Check):
    def test_disk_legs_attach_and_evaluate(self):
        for leg in (*stage.DISK_GUI, *stage.DISK_CLI):
            disk = stage.LEGS[leg][0]
            runner = SimpleNamespace(a=SimpleNamespace(leg=leg), qmp=1, note=Mock())
            # A different slot proves that attach and the port verdict follow
            # the same fixture value. Leg E keeps its separate hub topology.
            ports = ('7', '3')
            with self.subTest(leg=leg), tempfile.TemporaryDirectory() as logs, \
                    patch.object(stage, 'GUI_PORT', ports), patch.object(run_treefreeze, 'PORT', ports), \
                    patch.multiple(run_treefreeze.q, qmp=Mock(),
                                   hmp=Mock(return_value=f'Device 0.0, Port 7, Speed 5000 Mb/s, Product disk, ID: {disk}')):
                result = receipt(leg)
                run_treefreeze.Reading.attach(runner, result, Path(logs))
                self.assertTrue(result['topology_ok'])
                self.assertEqual(run_treefreeze.q.qmp.call_args_list[0].args[2]['port'], '7')
                gui = leg in stage.DISK_GUI
                if gui:
                    self.verdict(result, 'FAIL', 'port label')
                    result = rows_where(result, 'ITEM ', lambda row: row.replace('USB port 2', 'USB port 7'))
                    result = rows_where(result, 'ROW_LABEL ', lambda row: row.replace('[Port 2', '[Port 7'))
                self.verdict(result, 'PASS')
                foreign = rows_where(result, 'DISK_LINK ', lambda row: row.replace(usb_id(disk), usb_id('s1')))
                self.verdict(foreign, 'FAIL', 'ownership link')
                no_description = rows_where(result, 'LIVE ', lambda row: row.rsplit(' | ', 1)[0] + ' | '
                                            if 'id=ESDI\\' in row else row)
                self.verdict(no_description, 'FAIL', 'stop-set names')
                absent = rows_where(result, 'LIVE ', lambda row: row.replace('LIVE ', 'ENUM ', 1)
                                    if 'id=ESDI\\' in row else row)
                self.verdict(absent, 'FAIL', 'not live members')
                suffix = '' if gui else '1'
                bad = rows_where(result, f'DRIVE_MAP{suffix} ', lambda row: row.replace('0000000F', '0000002F'))
                self.verdict(bad, 'FAIL', 'drive-map' if gui else 'disappearance')
                wrong_set = rows_where(result, f'CONFIRM_LINE{suffix} ',
                                       lambda row: row.replace('USB disk (RDC)', 'foreign bridge'))
                self.verdict(wrong_set, 'FAIL', 'stop set')

    def test_uas_stuck_result_and_dismissal_mismatch(self):
        for direct in (True, False):
            with self.subTest(direct=direct):
                result = receipt('a-uas-disk', uas_disk_row=direct)
                rows = result['markers']
                i = index_of(result, 'RESULT_CLOSED ')
                tick = int(rows[i].split()[1])
                rows[i] = f'RESULT_CLOSED {tick} 0'
                rows.insert(i + 1, f'ERROR {tick} phase=result-click rc=96 failedMessage=0')
                rows[-1] = rows[-1][:-1] + '96'
                self.verdict(result, 'RIG', 'result dialog dismissal failed')
                rows.insert(i, f'RESULT_MISMATCH {tick} hwnd=00000D50 pid=4294 expectedPid=4294 '
                               'owner=00000C2C expectedOwner=00000C2C front=00000E00 '
                               'visible=1 class=#32770 title=RDC USB Tree')
                self.verdict(result, 'RIG', 'dismissal refused: dialog mismatch (RIG)')

    def test_cli_settle_production_loop(self):
        # Compile the actual loop against a virtual clock and CONFIGMG/drive
        # fakes so both the 60 s deadline and late removals run in milliseconds.
        loop = guiej_slice('static int settle_disk_cli(', 'static int cli_eject(')
        fakes = r"""
#include <assert.h>
#include <string.h>
typedef unsigned long DWORD;
typedef unsigned int UINT;
typedef struct { unsigned n; char ids[64][256]; } Chain;
#define DRIVE_NO_ROOT_DIR 1
static DWORD tick, elapsed, drive_at, disk_at, bridge_at, usb_at, disk_code;
static unsigned samples, reports;
static DWORD GetTickCount(void) { return tick; }
static void Sleep(DWORD ms) { tick += ms; elapsed += ms; }
static UINT GetDriveTypeA(const char *root)
{
    assert(!strcmp(root, "F:\\"));
    ++samples;
    return elapsed >= drive_at ? DRIVE_NO_ROOT_DIR : 3;
}
static DWORD GetLogicalDrives(void) { return elapsed >= drive_at ? 0x0F : 0x2F; }
static DWORD cm_locate(DWORD *node, const char *id, DWORD flags)
{
    assert(!flags);
    *node = 1;
    if (!strcmp(id, "usb")) return elapsed >= usb_at ? 0x0D : 0;
    if (!strcmp(id, "bridge")) return elapsed >= bridge_at ? 0x0D : 0;
    assert(!strcmp(id, "disk"));
    return elapsed >= disk_at ? disk_code : 0;
}
static void emit(const char *format, DWORD now, int gone, int absent)
{
    assert(strstr(format, "CLI_SETTLE1") && now == tick && !(elapsed % 5000));
    assert(gone == (elapsed >= drive_at));
    assert(!absent || gone == 0);
    ++reports;
}
"""
        cases = r"""
int main(void)
{
    Chain chain = {3, {"usb", "bridge", "disk"}};
    DWORD mask, codes[64];
    UINT type;
    tick = 0xFFFFFF00UL;
    drive_at = 500; disk_at = 750; bridge_at = 2000; usb_at = 8000; disk_code = 0x0D;
    assert(settle_disk_cli("F:", &chain, &type, &mask, codes));
    assert(elapsed == 8000 && samples == 33 && reports == 1);
    assert(type == 1 && mask == 0x0F && codes[0] == 0x0D && codes[1] == 0x0D && codes[2] == 0x0D);
    elapsed = 0; samples = reports = 0; disk_code = 5;
    assert(settle_disk_cli("F:", &chain, &type, &mask, codes));
    assert(elapsed == 60000 && samples == 241 && reports == 11 && codes[2] == 5);
    elapsed = 0; samples = reports = 0; disk_code = 0x0D; drive_at = 61000;
    assert(!settle_disk_cli("F:", &chain, &type, &mask, codes));
    assert(elapsed == 60000 && type == 3 && mask == 0x2F && codes[2] == 0x0D);
    return 0;
}
"""
        compile_guest_test(fakes + loop + cases)


class Round29(Check):
    tf11 = HERE.parent / 'tf-fail/tf11'
    wizard_frame = staticmethod(Round6.wizard_frame)

    def captured(self, box, leg):
        return self.tf11 / box / 'runs' / f'tf11.treefreeze.{leg}'

    def historical_verdict(self, box, leg, status, detail='', mutate=None, *,
                           package_pin=HERE / 'archive/package.pin.pkg4'):
        result = json.loads((self.captured(box, leg) / 'result.json').read_bytes())
        if mutate:
            result = mutate(result)
        pin = stage.pin
        archived = HERE / 'archive/round28/guiej.sha256'
        with patch.object(stage, 'PACKAGE_PIN_FILE', package_pin), \
                patch.object(stage, 'pin', side_effect=lambda p: pin(archived if Path(p).name == 'guiej.sha256' else p)):
            return self.verdict(result, status, detail)

    def test_tf11_bot_ready_to_captured_finish_and_binding(self):
        finish = self.captured('box2', 'a-bot-device') / '98se/screens/gui-retry-w013-wizard.png'
        media = HERE / '../../postsplit/hubleg/results/hubleg-98se-release-r4/98se/screens'
        for leg, first in (('d-bot-uas', 5), ('e-late-cli', 7)):
            with self.subTest(leg=leg), tempfile.TemporaryDirectory() as tmp:
                shots = self.captured('box2', leg) / '98se/screens'
                names = [f'gui-retry-w{i:03d}-wizard.png' for i in range(first, first + 15, 2)]
                names += [f'gui-retry-w{first + 15:03d}-wizard-seen.png']
                frames = [shots / name for name in names]
                frames += [media / 'hubs-w003-insert-disk.png', media / 'hubs-w004-copy-files.png', finish]
                wizard = legacy_wizard.GuiWizard98(1, 'qwerty', Path(tmp), Mock(), leg)
                with patch.multiple(run_treefreeze.q, grab=Mock(), send_chord=Mock(), send_text=Mock()), \
                        patch.object(run_treefreeze.e0.screens.time, 'sleep'):
                    for i, path in enumerate(frames):
                        run_treefreeze.q.grab.return_value = self.wizard_frame(path)
                        wizard.poll(i * 10, allow_restart=False)
                        wizard.poll(i * 10 + 5, allow_restart=False)
                        if i == 8:
                            self.assertIn('peripheral wizard: BOT INF', wizard.log.call_args.args[0])
                    self.assertIn('peripheral wizard: BOT Finish', wizard.log.call_args.args[0])
                    self.assertIsNone(wizard.bot_stage)
                    self.assertEqual([c.args[1] for c in run_treefreeze.q.send_chord.call_args_list],
                                     ['ret'] * 10 + ['home', 'shift-end', 'ret', 'ret'])
                    run_treefreeze.q.send_text.assert_called_once()
        self.historical_verdict('box2', 'a-bot-device', 'PASS')

    def test_new_bot_ready_still_checks_order_device_and_focus(self):
        W = legacy_wizard.GuiWizard98
        path = self.captured('box2', 'd-bot-uas') / '98se/screens/gui-retry-w020-wizard-seen.png'
        ready = self.wizard_frame(path)
        y, x, _ = run_treefreeze.e0.screens.titlebar(ready)
        for region in (None, W.TITLE[0], W.BOT_DEVICE[0], W.NEXT_FOCUS[0], W.BOT_INF[-1][0]):
            with self.subTest(region=region), tempfile.TemporaryDirectory() as tmp:
                frame = ready
                wizard = W(1, 'qwerty', Path(tmp), Mock(), 'bot')
                if region:
                    dy, _, dx, _ = region
                    rgb = bytearray(ready.rgb)
                    rgb[((y + dy) * ready.w + x + dx) * 3] ^= 1
                    frame = run_treefreeze.q.Screen(ready.w, ready.h, bytes(rgb))
                    wizard.bot_stage = 'driver'
                with patch.multiple(run_treefreeze.q, grab=Mock(return_value=frame), send_chord=Mock()):
                    wizard.poll(0, allow_restart=False)
                    with self.assertRaises(legacy_wizard.GuiWizardError):
                        wizard.poll(5, allow_restart=False)
                    run_treefreeze.q.send_chord.assert_not_called()

    def test_tf11_pkg4_result_rejected_by_current_pin(self):
        self.historical_verdict('box3', 'b-stop', 'FAIL',
                                "the result's package pin differs from the rig's package.pin",
                                package_pin=HERE / 'package.pin')

    def test_tf11_b_stop_witness_and_boundary_pass(self):
        self.historical_verdict('box3', 'b-stop', 'PASS', '2 probes over 576 ms')

    def test_b_stop_still_rejects_1000_ms_freeze(self):
        def freeze(result):
            rows = result['markers']
            for i, row in enumerate(rows):
                if row == 'PROBE stop 3 379074 1 78 0':
                    rows[i] = 'PROBE stop 3 379074 0 100 0'
                    continue
                # The UI remains frozen for 1000 ms from the third send.
                m = re.fullmatch(r'(PROBE stop \d+ |[A-Z0-9_]+ )(\d+)(.*)', row)
                if m and 379074 < int(m[2]):
                    rows[i] = f'{m[1]}{int(m[2]) + 1000}{m[3]}'
            result['screenshot_ticks'] = {name: tick + (1000 if tick > 379074 else 0)
                                          for name, tick in result['screenshot_ticks'].items()}
            return result

        self.historical_verdict('box3', 'b-stop', 'FAIL', 'unanswered', mutate=freeze)

    def test_cli_timeout_verdict_requires_live_complete_window_inventory(self):
        for leg in stage.DISK_CLI:
            base = receipt(leg)
            cut = index_of(base, 'CLI_BEGIN1 ')
            start = tick_of(base, 'CLI_BEGIN1 ')
            pid = re.search(r'pid=(\d+)', base['markers'][cut])[1]
            polls = [f'CLI_POLL1 {start + t} pid={pid} sample={i} final={int(t == 60010)} '
                     'wait=00000102 windows=0 dialogs=0 complete=1'
                     for i, t in enumerate((*range(50, 60000, 3000), 60010), 1)]
            timeout = [
                *polls,
                f'CLI_TERMINATE1 {start + 60011} pid={pid} wait=00000102 waitError=0 ok=1 error=0',
                f'ERROR {start + 60012} phase=cli-no-exit rc=96 failedMessage=0',
                f'RETURN {start + 60013} 96',
            ]
            result = dict(base, markers=base['markers'][:cut + 1] + timeout,
                          marker_host_s=base['marker_host_s'][:cut + 1] + [60 + i for i in range(len(timeout))])
            self.verdict(result, 'FAIL', 'CLI child hung without a dialog')
            for old, new in (('dialogs=0', 'dialogs=1'), ('complete=1', 'complete=0'),
                             ('wait=00000102', 'wait=FFFFFFFF')):
                bad = rows_where(result, 'CLI_POLL1 ', lambda r: r.replace(old, new))
                self.verdict(bad, 'FAIL', 'phase=cli-no-exit')

    def test_cli_production_launch_confirmation_and_timeout(self):
        fakes = r"""
#include <windows.h>
#include <assert.h>
#include <ctype.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#define TEXT_CAP 1024
enum { VALID, SILENT, HIDDEN, FOREIGN, WRONG_SET, WRONG_DRIVE, WRONG_DEFAULT, BAD_WAIT };
static int mode, answered, terminated, exitRead, polls, finals, failedMessage;
static const int disk_cli = 1;
static const char treePath[] = "TREE.EXE";
static DWORD tick;
static struct { char usb[64]; } chains[1] = {{"USBnode"}};
static struct { char name[64], bridge_name[64], friendly[64]; } disk_proof = {"Disk", "Bridge", ""};
struct confirmation { DWORD tick, pid; HWND dialog, owner; char body[TEXT_CAP]; };
static DWORD now(void) { return tick; }
static void pause_ms(DWORD ms) { tick += ms; }
static DWORD pid_for(HWND w, DWORD *pid) { *pid = w == (HWND)20 ? 22 : 11; return 1; }
static HWND owner_for(HWND w, UINT cmd) { assert(cmd == GW_OWNER); return w == (HWND)10 && mode == FOREIGN ? (HWND)20 : NULL; }
static BOOL visible(HWND w) { return w != NULL && mode != HIDDEN; }
static BOOL minimized(HWND w) { return w && mode == HIDDEN; }
static int window_class(HWND w, char *buf, int cap) { lstrcpynA(buf, w == (HWND)10 ? "#32770" : "Button", cap); return strlen(buf); }
static int window_text(HWND w, char *buf, int cap) { assert(w == (HWND)10); lstrcpynA(buf, "Stop a USB device", cap); return strlen(buf); }
static BOOL enum_windows(WNDENUMPROC cb, LPARAM arg) { return mode == SILENT || mode == BAD_WAIT || cb((HWND)10, arg); }
static HWND foreground(void) { return (HWND)10; }
static HWND item(HWND w, int id) { assert(w == (HWND)10); return id == IDOK || id == IDCANCEL ? (HWND)id : NULL; }
static BOOL enabled(HWND w) { return w != NULL; }
static int send_timed(HWND w, UINT msg, WPARAM wp, LPARAM lp, DWORD *out)
{
    assert(w == (HWND)10 && msg == WM_USER && !wp && !lp);
    *out = MAKELONG(mode == WRONG_DEFAULT ? IDCANCEL : IDOK, DC_HASDEFID);
    return 1;
}
static int post(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    assert(mode == VALID && w == (HWND)10 && msg == WM_COMMAND && wp == IDOK && lp == IDOK);
    ++answered;
    return 1;
}
static int disk_property(const char *id, const char *key, char *out, DWORD cap)
{
    assert(!strcmp(id, "USBnode") && !strcmp(key, "DeviceDesc"));
    lstrcpynA(out, "USB Disk", cap);
    return 1;
}
static void trim_disk_name(char *s) { assert(*s); }
static int capture_confirmation(HWND w, struct confirmation *out)
{
    out->dialog = w;
    out->owner = owner_for(w, GW_OWNER);
    out->tick = tick;
    pid_for(w, &out->pid);
    sprintf(out->body, "Stop Disk (%s)?\n\nThese devices will stop:\n    %s\n    Bridge\n    Disk\n\nClose any program that uses them first.",
            mode == WRONG_DRIVE ? "G:" : "F:", mode == WRONG_SET ? "Other" : "USB Disk");
    return 1;
}
static void confirm_record(const char *n, const struct confirmation *r, const char *id) { assert(*n == '1' && r->pid == 11 && !strcmp(id, "ESDIid")); }
static void text_lines(const char *tag, const char *text) { assert(*tag && *text); }
static int emit(const char *fmt, ...) { assert(*fmt); return 1; }
static int fail(int rc, const char *phase) { assert(*phase); return rc; }
static HANDLE open_file(const char *name, DWORD access, DWORD sharing, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE template_file)
{
    assert(*name && access && sharing && sa->bInheritHandle && disposition && !flags == (access == GENERIC_READ) && !template_file);
    return (HANDLE)1;
}
static BOOL close_handle(HANDLE h) { return h != NULL; }
static BOOL create_process(const char *application, char *cmd, LPSECURITY_ATTRIBUTES p, LPSECURITY_ATTRIBUTES t, BOOL inherit, DWORD flags, LPVOID env, const char *cwd, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi)
{
    const char *expected = "\"TREE.EXE\" /eject \"id=ESDIid\"";
    assert(!application && !p && !t && inherit && !flags && !env && !cwd);
    assert(!strcmp(cmd, expected) && si->wShowWindow == SW_SHOWNORMAL);
    pi->hProcess = (HANDLE)2; pi->hThread = (HANDLE)3; pi->dwProcessId = 11;
    return TRUE;
}
static DWORD wait_for(HANDLE h, DWORD ms)
{
    assert(h == (HANDLE)2);
    tick += ms;
    if (mode == BAD_WAIT) { SetLastError(6); return WAIT_FAILED; }
    return answered ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
}
static BOOL terminate(HANDLE h, UINT status) { assert(h == (HANDLE)2 && status == 255); ++terminated; return TRUE; }
static BOOL get_exit(HANDLE h, DWORD *code) { assert(h == (HANDLE)2 && answered); *code = 0; return TRUE; }
static int cli_output(const char *n, const char *path, DWORD pid, DWORD code)
{ assert(*n == '1' && *path && pid == 11 && !code); ++exitRead; return 1; }
static void cli_snapshot(const char *n, const char *path, DWORD number, DWORD status, int final, DWORD *offset)
{
    assert(*n == '1' && *path && number == (DWORD)++polls && !*offset);
    assert(status == (mode == BAD_WAIT ? WAIT_FAILED : WAIT_TIMEOUT));
    finals += final;
}
#define GetTickCount now
#define Sleep pause_ms
#define GetWindowThreadProcessId pid_for
#define GetWindow owner_for
#define IsWindowVisible visible
#define IsIconic minimized
#define GetClassNameA window_class
#define GetWindowTextA window_text
#define EnumWindows enum_windows
#define GetForegroundWindow foreground
#define GetDlgItem item
#define IsWindowEnabled enabled
#define CreateFileA open_file
#define CloseHandle close_handle
#define CreateProcessA create_process
#define WaitForSingleObject wait_for
#define TerminateProcess terminate
#define GetExitCodeProcess get_exit
"""
        code = ''.join(guiej_slice(a, b) for a, b in (
            ('static const char *find_text(const char *text, const char *word)\n{', '/* ---- the Tree process'),
            ('static void excerpt(', 'static void text_lines('),
            ('static int click_default(', 'static int result_in_front('),
            ('static int disk_stop_set(', '#include "guest_hold.h"'),
            ('static DWORD cliPid;', '/* ASCII E9 diagnostics'),
            ('static BOOL CALLBACK find_cli_dialog', 'struct cli_reading'),
            ('static void cli_terminate(', '/* Hex records'),
            ('static int cli_eject(', 'static int disk_cli_stop('),
        ))
        cases = r"""
int main(void)
{
    int rc;
    for (mode = VALID; mode <= BAD_WAIT; ++mode) {
        tick = 0; answered = terminated = exitRead = polls = finals = 0;
        rc = cli_eject("1", "ESDIid", "F:");
        if (mode == VALID)
            assert(!rc && answered == 1 && exitRead == 1 && !terminated && !finals);
        else {
            assert(!answered && !exitRead && terminated == 1);
            if (mode == SILENT || mode == HIDDEN)
                assert(rc == 96 && tick >= 60000 && polls == 21 && finals == 1);
            else if (mode == FOREIGN || mode == WRONG_DEFAULT)
                assert(rc == 95);
            else
                assert(rc == 96 && finals == 1);
        }
    }
    return 0;
}
"""
        compile_guest_test(fakes + code + cases)

    def test_c_settle_evidence_uses_heartbeat_and_stops_at_go(self):
        with tempfile.TemporaryDirectory() as tmp:
            result = {}
            root = Path(tmp)
            capture = run_treefreeze.SettleCapture(result, root, 'gui', 1, 0)
            register = Mock()
            screenshot = Mock(return_value={'bytes': 540})
            live = run_treefreeze.time.monotonic()
            with patch.object(run_treefreeze, 'optional_screen', screenshot), \
                    patch.object(run_treefreeze.q, 'hmp_bounded', return_value='') as hmp, \
                    patch.object(run_treefreeze.stall_capture, 'collect', register):
                capture.receipt(live, 'TFSETTLE READY tick=1000', True)
                capture.receipt(live, 'E0 SD SETTLE', False)
                for age in (119, 120, 240, 299, 300):
                    capture.poll(live + age, live + 1000)
                self.assertEqual(screenshot.call_count, 2)
                hmp.assert_not_called()
                capture.receipt(live + 300, 'E0 HB 300000 12:00:00', False)
                capture.poll(live + 301, live + 1000)
                capture.receipt(live + 302, 'TFSETTLE WINDOW 1 visible=0 minimized=1 class=#32770 title=Add New Hardware Wizard', True)
                capture.receipt(live + 303, 'TFSETTLE CM 1 cr=00000000 status=00000400 problem=28 class=USB id=PCI', True)
                capture.receipt(live + 304, 'E0 SD GO', False)
                capture.poll(live + 480, live + 1000)
                capture.close()
                self.assertEqual(screenshot.call_count, 2)
                self.assertEqual(hmp.call_args.args[1], 'sendkey ctrl-alt-shift-f10')
                self.assertTrue(register.call_args.kwargs['registers_only'])
            info = result['gui_settle']['gui']
            evidence = (root / info['guest']).read_text()
            self.assertIn('visible=0 minimized=1 class=#32770 title=Add New Hardware Wizard', evidence)
            self.assertIn('problem=28', evidence)
            self.assertIsNotNone(info['go_s'])

    def test_settle_guest_lists_hidden_window_and_configmg_problems(self):
        fakes = r"""
#include <windows.h>
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
static char rows[4096];
static DWORD now(void) { return 1000; }
static void settle_note(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsprintf(rows + strlen(rows), fmt, args);
    va_end(args);
    strcat(rows, "\n");
}
static void excerpt(char *out, size_t cap, const char *text) { lstrcpynA(out, text, cap); }
static int process_image(DWORD pid, const char *unused, DWORD *out, char *image, size_t cap)
{
    assert(pid == 20 && !unused && !out);
    lstrcpynA(image, "C:\\WINDOWS\\EXPLORER.EXE", cap);
    return 1;
}
static DWORD pid_for(HWND w, DWORD *pid) { *pid = w == (HWND)1 ? 20 : 21; return 1; }
static HWND owner_for(HWND w, UINT cmd) { assert(w == (HWND)1 && cmd == GW_OWNER); return (HWND)2; }
static BOOL visible(HWND w) { assert(w == (HWND)1); return FALSE; }
static BOOL iconic(HWND w) { return w == (HWND)1; }
static int window_class(HWND w, char *buf, int cap) { assert(w == (HWND)1); lstrcpynA(buf, "#32770", cap); return strlen(buf); }
static int window_text(HWND w, char *buf, int cap) { assert(w == (HWND)1); lstrcpynA(buf, "Add New Hardware Wizard", cap); return strlen(buf); }
static BOOL enum_windows(WNDENUMPROC cb, LPARAM arg) { return cb((HWND)1, arg); }
static int load_cfgmgr(void) { return 1; }
static DWORD cm_locate(DWORD *node, const char *name, DWORD flags) { assert(!name && !flags); *node = 1; return 0; }
static DWORD cm_child(DWORD *child, DWORD node, DWORD flags) { assert(!flags); *child = 2; return node == 1 ? 0 : 0x0d; }
static DWORD cm_sibling(DWORD *child, DWORD node, DWORD flags) { assert(!flags); *child = node + 1; return node < 5 ? 0 : 0x0d; }
static DWORD cm_id(DWORD node, char *id, DWORD cap, DWORD flags)
{
    const char *ids[] = {"ROOT", "PCI\\Controller", "USB\\Fixture", "ESDI\\Disk", "ROOT\\Other"};
    assert(node && node <= 5 && !flags);
    lstrcpynA(id, ids[node - 1], cap);
    return 0;
}
static int disk_property(const char *id, const char *name, char *value, DWORD cap)
{
    assert(*id && !strcmp(name, "Class") && cap > 8);
    if (strstr(id, "Other")) strcpy(value, "Storage");
    return 1;
}
static DWORD cm_status(DWORD *status, DWORD *problem, DWORD node, DWORD flags)
{
    assert(!flags);
    *status = node == 2 ? 0x400 : 8;
    *problem = node == 2 ? 28 : 0;
    return 0;
}
#define GetTickCount now
#define GetWindowThreadProcessId pid_for
#define GetWindow owner_for
#define IsWindowVisible visible
#define IsIconic iconic
#define IsWindow iconic
#define GetClassNameA window_class
#define GetWindowTextA window_text
#define EnumWindows enum_windows
"""
        source = (HERE / 'guest_probe.h').read_text()
        cm = source[source.index('struct settle_cm_scan'):source.index('static void trim_disk_name(')]
        win = guiej_slice('struct window_reading {', '/* ASCII E9 diagnostics')
        scan = guiej_slice('struct settle_windows {', 'static int settle_watch(')
        cases = r"""
int main(void)
{
    settle_inventory(NULL);
    assert(strstr(rows, "ownerPid=21 pid=20 visible=0 minimized=1 process=EXPLORER.EXE class=#32770 title=Add New Hardware Wizard"));
    assert(strstr(rows, "WINDOWS count=1 complete=1"));
    assert(strstr(rows, "status=00000400 problem=28 class= id=PCI\\Controller"));
    assert(strstr(rows, "id=USB\\Fixture") && strstr(rows, "id=ESDI\\Disk"));
    assert(strstr(rows, "class=Storage id=ROOT\\Other"));
    assert(strstr(rows, "visited=5 count=4 unread=0 complete=1"));
    return 0;
}
"""
        compile_guest_test(fakes + cm + win + scan + cases)


class RigcoreWizard(Check):
    @classmethod
    def setUpClass(cls):
        cls.captures = json.loads((HERE / 'fixtures/wizard-ocr.json').read_text(encoding='ascii'))

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.wizard = tree_wizard.GuiWizard98(1, 'qwerty', self.root, Mock(), 'replay')
        self.wizard.pointer_parked = True
        self.wizard.press = Mock()
        self.wizard.observe = Mock()

    def frame(self, suffix):
        rows = [(row, path) for row in self.captures.values() for path in row['paths'] if path.endswith(suffix)]
        self.assertTrue(rows, suffix)
        record, path = rows[0]
        frame = Round6.wizard_frame(HERE / '../..' / path)
        title, body, position = tree_wizard.dialogs.foreground9x(frame, None)
        if not title and record['text'].startswith('Please wait while Windows builds'):
            title = 'Driver database'
        reported = record.get('confirmed', record)
        return tree_wizard.dialogs.Window(frame, title, body, reported['text'], position)

    def present(self, suffix_or_frame, now=0, *, restart=True):
        window = self.frame(suffix_or_frame) if isinstance(suffix_or_frame, str) else suffix_or_frame
        self.wizard.observe.return_value = window
        self.wizard.poll(now, allow_restart=restart)
        return window

    def setup_controller(self):
        base = 'tf10.treefreeze.a-bot-device/98se/screens/'
        self.present(base + 'gui-w002-controller-source.png')
        self.present(base + 'gui-w003-controller-source.png')
        with patch.object(tree_wizard.q, 'send_text') as typed:
            for index in range(4, 8):
                self.present(base + f'gui-w00{index}-controller-source.png')
            typed.assert_called_once_with(1, tree_wizard.TARGET, 'qwerty')
        self.assertEqual([call.args[0] for call in self.wizard.press.call_args_list],
                         ['ret', 'ret', 'alt-l', 'tab', 'ret'])

    def setup_uas(self, *, recommended=False):
        base = 'tf12.treefreeze.a-uas-device/98se/screens/'
        for index in (3, 5, 7, *((9,) if recommended else ())):
            self.present(base + f'gui-retry-w{index:03d}-wizard-seen.png')

    def same_window(self, suffix):
        # Stitch captures from different runs for individual page checks.
        # The foreground-position guard is covered by a separate negative.
        from dataclasses import replace
        return replace(self.frame(suffix), position=self.wizard.session.owner_frame[1])

    def test_controller_finish_and_once_only_yes(self):
        self.setup_controller()
        self.present(self.same_window('hubs-w002-wizard.png'))
        self.assertEqual(self.wizard.proof, r'c:\usbtest\rdcuxhci.inf')
        self.present(self.same_window('hubs-w003-wizard.png'))
        self.present('hubs-w004-restart.png')
        self.assertTrue(self.wizard.restart_requested)
        self.wizard.press.assert_called_with('ret')
        calls = self.wizard.press.call_count
        self.present('hubs-w004-restart.png')
        self.assertEqual(self.wizard.press.call_count, calls)

    def test_covered_finish_requires_reset_permission(self):
        self.setup_controller()
        self.present(self.same_window('hubs-w002-wizard.png'))
        self.assertIsNone(self.wizard.completed)
        self.wizard.press.reset_mock()
        with self.assertRaisesRegex(tree_wizard.GuiWizardError, 'second restart'):
            self.present('hubs-w004-restart.png', restart=False)
        self.wizard.press.assert_not_called()
        self.present('hubs-w004-restart.png')
        self.wizard.press.assert_called_once_with('ret')

    CAPTURED_READY = 'tf10.treefreeze.d-bot-uas/98se/screens/gui-retry-w009-wizard-seen.png'
    UAS_PROOF = r'c:\usbtest\usbdrv\98-me\rdcuas.inf'

    def test_recommended_and_direct_require_ready_inf_before_finish(self):
        for recommended in (True, False):
            with self.subTest(recommended=recommended):
                self.setUp()
                self.setup_uas(recommended=recommended)
                self.assertEqual(self.wizard.recommended, recommended)
                self.assertIsNone(self.wizard.proof)
                # The captured page clips the last glyph (INF, INP or INR all
                # fit the visible columns); exactly one is an expected INF.
                self.present(self.same_window(self.CAPTURED_READY))
                self.assertEqual(self.wizard.proof, self.UAS_PROOF)
                self.present(self.same_window('hubs-retry-w010-wizard.png'))
                self.assertEqual(self.wizard.completed, tree_wizard.UAS)

    def test_unclipped_path_still_accepted(self):
        self.setUp()
        self.setup_uas()
        full = frozenset({r'C:\USBTEST\USBDRV\98-ME\RDCUAS.INF'})
        with patch.object(tree_wizard, 'read_candidates', return_value=full):
            self.present(self.same_window(self.CAPTURED_READY))
        self.assertEqual(self.wizard.proof, self.UAS_PROOF)

    def test_real_clipped_uas_and_wrong_inf_stop_without_keys(self):
        refused = {
            'wrong inf': frozenset({r'C:\WINDOWS\INF\RDCUMSC.INF'}),
            'wrong dir': frozenset({r'C:\ELSEWHERE\RDCUAS.INF'}),
            'unreadable': frozenset(),
            'mixed': frozenset({self.UAS_PROOF, r'c:\windows\inf\rdcumsc.inf'}),
        }
        for name, candidates in refused.items():
            with self.subTest(case=name):
                self.setUp()
                self.setup_uas()
                self.wizard.press.reset_mock()
                with patch.object(tree_wizard, 'read_candidates', return_value=candidates):
                    with self.assertRaisesRegex(tree_wizard.GuiWizardError, 'INF path'):
                        self.present(self.same_window(self.CAPTURED_READY))
                self.wizard.press.assert_not_called()
                self.assertTrue((self.root / self.wizard.evidence).is_file())

    def test_clipped_path_matching_two_expected_infs_is_refused(self):
        self.setUp()
        self.setup_uas()
        self.wizard.press.reset_mock()
        both = frozenset({r'c:\x\a.inf', r'c:\x\a.inr'})
        with patch.object(self.wizard, 'expected_inf', return_value=both), \
                patch.object(tree_wizard, 'read_candidates', return_value=both):
            with self.assertRaisesRegex(tree_wizard.GuiWizardError, 'INF path'):
                self.present(self.same_window(self.CAPTURED_READY))
        self.wizard.press.assert_not_called()

    def test_real_clipped_ready_page_reads_inf_inp_inr(self):
        window = self.frame(self.CAPTURED_READY)
        got = tree_wizard.read_candidates(window.body, *tree_wizard.INF_ROW, path=True,
                                           clip_tail=tree_wizard.INF_CLIP_EDGE)
        self.assertEqual({tree_wizard.normalized(t) for t in got},
                         {self.UAS_PROOF, self.UAS_PROOF[:-1] + 'p', self.UAS_PROOF[:-1] + 'r'})
        self.assertEqual(tree_wizard.read_candidates(
            window.body, *tree_wizard.INF_ROW, path=True), frozenset())
        # Ink that stops short of the control's edge is not a clipped glyph.
        self.assertEqual(tree_wizard.read_candidates(
            window.body, *tree_wizard.INF_ROW, path=True,
            clip_tail=tree_wizard.INF_CLIP_EDGE + 5), frozenset())

    def test_wrong_device_other_radio_and_missing_proof(self):
        from dataclasses import replace
        for reason in ('device', 'radio', 'proof'):
            with self.subTest(reason=reason):
                self.setUp()
                self.setup_uas()
                self.wizard.press.reset_mock()
                if reason == 'device':
                    frame = self.same_window('hubs-retry-w004-wizard.png')
                elif reason == 'radio':
                    frame = self.frame(
                        'tf12.treefreeze.a-uas-device/98se/screens/gui-retry-w009-wizard-seen.png')
                    body = frame.body
                    rgb = bytearray(body.rgb)
                    # Swap only the centers of the two real radio controls.
                    x, top, bottom = tree_wizard.core.RADIOS['updated-driver']
                    for dy in range(4, 8):
                        first = ((top + dy) * body.w + x + 3) * 3
                        second = ((bottom + dy) * body.w + x + 3) * 3
                        rgb[first:first + 12], rgb[second:second + 12] = (
                            rgb[second:second + 12], rgb[first:first + 12])
                    frame = replace(frame, body=tree_wizard.q.Screen(body.w, body.h, bytes(rgb)))
                    self.assertIs(tree_wizard.core.radio_choice(frame, 'updated-driver'), False)
                else:
                    frame = self.frame('hubs-w004-restart.png')
                with self.assertRaisesRegex(tree_wizard.GuiWizardError, reason):
                    self.present(frame)
                self.wizard.press.assert_not_called()

    def test_all_tf12_recommendations_identify_the_native_uas_device(self):
        count = 0
        for record in self.captures.values():
            for path in record['paths']:
                confirmed = record.get('confirmed', {})
                if ('/tf12/' not in path or confirmed.get('page') != 'updated-driver'
                        or confirmed.get('device') != tree_wizard.UAS):
                    continue
                with self.subTest(path=path):
                    window = self.frame(path)
                    self.assertEqual(tree_wizard.page(window).name, 'updated-driver')
                    self.assertEqual(self.wizard.field(window, tree_wizard.FIELDS['updated-driver']),
                                     tree_wizard.UAS)
                    self.assertIs(tree_wizard.core.radio_choice(window, 'updated-driver'), True)
                    count += 1
        self.assertEqual(count, 10)

    def test_install_escape_checks_fresh_foreground(self):
        window = self.frame('hubs-w001-controller.png')
        self.wizard.observe.side_effect = [window, self.frame('hubs-w002-wizard.png')]
        self.assertFalse(self.wizard.escape_install())
        self.wizard.press.assert_not_called()
        self.wizard.observe.side_effect = [window, window]
        self.assertTrue(self.wizard.escape_install())
        self.wizard.press.assert_called_once_with('esc')

    def test_bot_finish_and_media_frames(self):
        base = 'tf10.treefreeze.a-bot-device/98se/screens/'
        for index in (3, 5, 7, 9, 11):
            self.present(base + f'gui-retry-w{index:03d}-wizard-seen.png')
        self.assertEqual(self.wizard.completed, tree_wizard.BOT)
        self.setUp()
        self.setup_controller()
        self.present(self.same_window('hubs-w002-wizard.png'))
        self.present('hubs-w003-insert-disk.png')
        self.wizard.press.assert_called_with('ret')
        with patch.object(tree_wizard.q, 'send_text') as typed:
            self.present('hubs-w004-copy-files.png')
        typed.assert_called_once_with(1, tree_wizard.TARGET, 'qwerty')

    def test_ocr_failure_and_passive_progress_send_no_keys(self):
        from dataclasses import replace
        progress = next(row for row in self.captures.values() if row['textual'] == ['hardware-searching'])
        window = self.frame(progress['paths'][0])
        self.present(window)
        self.wizard.press.assert_not_called()
        with self.assertRaisesRegex(tree_wizard.GuiWizardError, 'deadline'):
            self.present(window, self.wizard.PROGRESS_SECONDS)
        unknown = replace(self.frame('hubs-w001-controller.png'), text='', trusted=False)
        with self.assertRaisesRegex(tree_wizard.GuiWizardError, 'OCR'):
            self.present(unknown)
        self.wizard.press.assert_not_called()

    def test_rigcore_staging_fails_closed_on_modified_module_or_manifest(self):
        files = stage.rigcore_files(HERE)
        self.assertLessEqual(files.keys(), stage.staging_files().keys())
        for name, source in files.items():
            output = self.root / name
            output.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, output)
        self.assertEqual(files.keys(), stage.rigcore_files(self.root).keys())
        for name in ('rigcore_vendor/rigcore/wizard9x.py', 'rigcore_vendor/source.json'):
            output = self.root / name
            output.write_bytes(output.read_bytes() + b'\n')
            with self.assertRaisesRegex(ValueError, 'differs from its pin'):
                stage.rigcore_files(self.root)
            shutil.copyfile(files[name], output)



if __name__ == '__main__':
    unittest.main(verbosity=2)
