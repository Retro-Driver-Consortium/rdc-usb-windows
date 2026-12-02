"""Lane treefreeze: judge one leg's result.json.

PASS needs:
- a known leg (stage.LEGS) whose result fields agree with it, and the job
  identity (leg, run id, transport, serial) in the ATTACH and BEGIN receipts;
- each fixture's USB instance (USBID) whose own serial (the last part of its
  Instance ID, exactly) is the leg's; in leg D the two instances differ;
- the selected node's Instance ID (TARGET id=) equal to the scanned node's
  own Instance ID line (ITEMID) and joined to the USB instance and its live
  chain: the USB device itself for a device row, a disk child for a disk row;
- one helper run (one BEGIN, one RETURN 0 as the last row), every ordered
  receipt with non-decreasing guest ticks and non-decreasing host receipt
  times, unique key receipts;
- for every confirmation (CONFIRM, leg D's CONFIRM2, leg E's CONFIRM1/2): a
  CONFIRMDLG record read from the live dialog by window text (never OCR)
  with its guest tick, HWND, owner HWND and the Instance ID of the node the
  stop was started for (TARGET for the first, DISPATCH for leg D's second,
  CLI_BEGIN for leg E); the block numbered, contiguous, its heading naming
  the selected letter and no other, non-blank members, the model or serial
  named; leg D's two confirmations distinct windows in order;
- a contiguous numbered RESULT_LINE block right before RESULT, equal to it,
  "Windows has stopped <label>." with no refusal;
- build binding: the rig's package.pin (preferred over the result's copy,
  which must agree), helper.pin, guiej.sha256; on each fixture chain, the USB
  device started, problem-free and owned by the leg's class driver whose
  AHASH is that file, and the chain's ANCESTRY passing through the xHCI
  controller whose rdcuxhci.sys AHASH was taken; IMAGE tied to the verified
  Tree, RUNHELP to the single running E0HELP, SELF to the medium; every copy
  equal to its pin (RUNENTRY recorded only); paths compared without case;
- the live Action popup, rechecked at dispatch; screenshots tied to their
  SHOT ticks; complete numbered probes; at least one sample of the work (flag
  0) answered with send and reply inside the interval; a work that ends
  before the first such sample is COMPLETED-BEFORE-SAMPLING, not PASS or
  FAIL; fresh target-specific descriptor text; liveness receipts;
- leg D: host receipts of DISPATCH and ANSWER2 within 1.5 s of the host's
  device_del (one clock, an upper bound), host QOM confirming the BOT device
  gone before the detach acknowledgement, the dispatched node the second
  disk's own node; each confirmation record (hwnd, owner, pid, text, tick)
  snapshotted from the live dialog BEFORE the click, with a non-zero HWND and
  PID, the Tree's PID and main window, and a capture tick inside its stage;
  the race: the guest's own broadcast ledger (DBT rows: wParam, device type,
  volume unit mask) must show no eligible unplug broadcast before the
  acknowledgement and one between it and the second click that is not
  attributable to the UAS disk or other activity (else RACE-NOT-REACHED). A
  PASS proves only that the second stop succeeded within 1.5 s of the host
  unplug with a guest unplug broadcast in the window; unless a volume removal
  keyed to the BOT drive letter was seen, that broadcast is not shown to
  belong to the BOT unplug, and the Tree's change guard firing is never shown;
- leg B: count stop samples after the Tree reports a worker and before the
  target devnode stops or disappears. Each counted reply has its own
  subsequent started-devnode observation. Fresh descriptors on this build
  first become visible at the end, so their read cannot earn a PASS. A held stop
  must finish under the driver's own 60 s hold timeout (release consumption
  is inferred from that ordering, never observed);
- leg E: UAS disk mounted throughout; the setup stop (CLI 1) bound to S1's
  letter, instance, process, confirmation, answer, complete output (bytes and
  hash) and exit; S1 unplugged, S1/S2/S3 replugged beside the UAS disk with
  four distinct tag letters; letters compared directly (first vs now); the
  post-remount scan joined by its ancestry to the hashed controller; the
  second /eject only when S1's letter moved (else SCENARIO-NOT-REACHED), bound
  to its own process, then classified three ways: exit 1 with "The device
  list changed; nothing was stopped" (FAIL, refusal reproduced: a product
  finding), exit 0 with "Windows has stopped" and the letter gone (PASS,
  refusal not reproduced in this sequence), any other complete output (FAIL,
  quoted) or missing evidence (FAIL). It can support, never prove, the cause of
  the historical shake3 98 SE exit 1, whose output was not kept.
Missing evidence is never a PASS: rc 92 or no RETURN is "helper read failure
/ no answer"; FREEZE needs the register rule. A held leg's hold status is
judged on its own (hold_status) and reported first.

Markers are the helper lines without the "E0 GUIEJ " prefix.
"""
import base64
import hashlib
from pathlib import Path
import re

import run_usbdrv as install
import stage


def install_receipt(path, *, boot_failed=False):
    """Read the install boot's serial exit marker and final RDCUINST summary."""
    try:
        serial = Path(path).read_text(encoding='ascii', errors='replace')
    except FileNotFoundError:
        return {'problem': 'install boot failed (no install log)'}
    except OSError as exc:
        return {'problem': f'install log unreadable ({type(exc).__name__})'}

    block = latest = None
    exit_marker = None
    for line in serial.splitlines():
        line = line.rstrip()
        if line == 'E0 LOG-BEGIN install-log':
            block = []
        elif line == 'E0 LOG-END install-log' and block is not None:
            latest = (exit_marker, block)
            block = None
        elif line.startswith('E0 EXIT install '):
            # USBREAD emits the exit before opening the log block.
            exit_marker = line
        elif block is not None:
            block.append(line)
    if block is not None:
        return {'problem': 'install log truncated'}
    if latest is None:
        reason = 'install boot failed (no complete install log)' if boot_failed or not serial.strip() else (
            'install log missing or incomplete')
        return {'problem': reason}

    exit_marker, block = latest
    code = install.exit_code([exit_marker] if exit_marker else [], 'install')
    return installer_summary(code, '\n'.join(block), boot_failed=boot_failed)


def installer_summary(code, log, *, boot_failed=False):
    log = re.sub(r'^\[\d\d:\d\d:\d\d\.\d+\][ \t]*', '', log, flags=re.M)
    final = re.search(r'^([^\n]+)\n\s*Exit code (\d+)\. The log is .+\.\n\s*exit (\d+)\s*\Z', log, re.M)
    changed = {
        'No changes were made.': False,
        'Done. Please restart Windows now.': True,
        'Done. No restart is needed.': True,
    }.get(final[1]) if final else None
    receipt = {'exit_code': code, 'changed': changed}
    if final and len({code, int(final[2]), int(final[3])}) > 1 and code is not None:
        receipt['problem'] = f'installer exit disagreement (serial {code}, summary {final[2]} / {final[3]})'
    elif boot_failed and not install_problem(receipt):
        receipt['problem'] = 'install boot failed after the installer completed'
    return receipt


def upgrade_summary(code, log):
    receipt = installer_summary(code, log)
    receipt.update(upgrade_changed='upgrade: changed' in log.lower(),
                   upgrade_rolled_back='put back' in log.lower())
    if receipt['upgrade_rolled_back']:
        receipt['problem'] = f'xHCI98 upgrade rolled back (installer exit {code})'
    elif not install_problem(receipt) and not receipt['upgrade_changed']:
        receipt['problem'] = 'SETUP.LOG has no upgrade: changed entry'
    return receipt


def install_problem(receipt):
    if 'problem' in receipt:
        return 'RIG: ' + receipt['problem']
    code = receipt.get('exit_code')
    changed = receipt.get('changed')
    issues = []
    # Driver installs with changes use INST_EXIT_RESTART (3), per
    # rdcu_inst_core.c:5159-5178 and rdcu_inst_core.h:1294-1298.
    # The 98 SE driver recipe uses inst_final, per rdcu_inst_eng.c:51379-51382.
    if code is None:
        issues.append('exit code missing or inconsistent')
    elif code != 3:
        issues.append(f'exit {code}')
    if changed is False:
        issues.append('zero changes')
    elif changed is not True:
        issues.append('changes unconfirmed')
    return 'RIG: installer ' + ' / '.join(issues) if issues else None

MARK = 'E0 GUIEJ '
HEX = re.compile(r'[0-9a-f]{64}')
PROBE = re.compile(r'PROBE (stop|desc) (\d+) (\d+) ([01]) (\d+) ([012])')
RIG_RC = {88: 'Tree window or its image could not be verified',
          89: 'screenshot acknowledgement missing or F11 stuck', 90: 'Tree or its Action popup not in front'}
RC_TEXT = {
    11: 'the disks did not mount again', 91: 'RdcuTrMain never appeared',
    93: 'TreeView or details Edit missing, or the window changed',
    94: 'no single matching target node, the menu item was grayed or the selection moved',
    95: 'confirmation missing or could not be verified', 96: 'result dialog or drive removal missing',
    97: 'descriptor view or CLI output could not be read', 98: 'controller hold could not be armed',
}
HOLD_MIN_MS = 15000
HOLD_TIMEOUT_MS = 60000
PROBE_GAP_MS = 400
PROBE_MAX_MS = 150
SECOND_MAX_S = 1.5
REFUSALS = ('nothing was stopped', 'device list changed', 'cannot be stopped now', 'cannot be stopped here')
HASHROW = re.compile(r'(HASH|AHASH|IMAGE|SELF|RUNHELP|RUNENTRY) \d+ ([0-9a-f]{64}) (.+)')
LIVEROW = re.compile(r'(LIVE|CONTROLLER) \d+ id=(\S+) \| class=([^|]*) \| driver=[^|]* \| owner=([^|]*) '
                     r'\| loader=[^|]* \| parent=[^|]* \| status=([0-9A-Fa-f]{8}) problem=(\d+) \|.*')
DISK_IDS = ('RDCUMS\\GENDISK\\', 'RDCUUAS\\IOSDISK\\')


def freeze(result):
    """The established rule: 8 samples, HLT=0, CPL=0, EIP in one ring-0 area, VM running."""
    samples = result.get('register_samples') or []
    if result.get('hmp_status') != 'VM status: running' or len(samples) != 8:
        return False
    try:
        ips = [int(sample['eip'], 16) for sample in samples]
        return (all(sample['cpl'] == 0 and sample['hlt'] == 0 for sample in samples)
                and min(ips) >= 0xC0000000 and max(ips) - min(ips) < 0x40000)
    except (KeyError, ValueError, TypeError):
        return False


def rows_of(result):
    return [r[len(MARK):] if r.startswith(MARK) else r for r in result.get('markers') or []]


def event(rows, pattern, after=-1):
    rx = re.compile(pattern)
    for i, row in enumerate(rows):
        if i > after:
            match = rx.fullmatch(row)
            if match:
                return i, match
    return -1, None


def count(rows, pattern):
    rx = re.compile(pattern)
    return sum(1 for row in rows if rx.fullmatch(row))


def helper_rc(rows):
    _, m = event(rows, r'RETURN (?:\d+ )?(-?\d+)')
    return int(m[1]) if m else None


def host_time(result, index):
    times = result.get('marker_host_s') or []
    return times[index] if 0 <= index < len(times) else None


def probes_ok(rows, start, end, kind, pending=None):
    """(state, detail): state 'ok', 'short' (the work ended before its first
    sample) or 'fail'. Numbered WM_NULL samples (timed on the send) cover
    [start, end] with gaps of at most 400 ms; only flag-0 samples (taken
    while the work runs, no result box up, not right after the click/post)
    count; at least one answered with send and reply inside the interval;
    each answered within 150 ms. The numbering of every PROBE row is
    complete."""
    all_probes = [PROBE.fullmatch(r) for r in rows if r.startswith('PROBE ')]
    if any(m is None for m in all_probes):
        return 'fail', 'malformed probe record'
    seqs = [int(m[2]) for m in all_probes]
    if seqs != list(range(1, len(seqs) + 1)):
        return 'fail', 'probe numbering has a gap (a sample was lost)'
    near = [(int(m[2]), int(m[3]), int(m[4]), int(m[5]), int(m[6])) for m in all_probes
            if m[1] == kind and start - PROBE_GAP_MS <= int(m[3]) <= end]
    counted = [(send, ok, ms) for _, send, ok, ms, flag in near if flag == 0 and start < send]
    inside = [(send, ok, ms) for seq, send, ok, ms, flag in near
              if flag == 0 and start < send and ok and send + ms < end
              and (pending is None or send + ms <= pending.get(seq, -1) < end)]
    if pending is not None:
        # A pending receipt proves that work was still in flight after a reply.
        # The last reply can precede completion even when the next CM read sees
        # completion. Credit that send for cadence only, keeping both edges.
        cadence = [send for send, ok, ms in counted if ok and send + ms < end]
    else:
        cadence = [send for _, send, _, _, _ in near if send > start]
    late = [p for p in counted if not p[1] or p[2] > PROBE_MAX_MS]
    if late:
        return 'fail', f'{len(late)} of {len(counted)} probes unanswered or slower than {PROBE_MAX_MS} ms'
    if pending is not None and not inside:
        return 'short', 'completion preceded the first verified in-flight reply'
    edges = [start, *cadence, end]
    if any(b - a > PROBE_GAP_MS for a, b in zip(edges, edges[1:])):
        return 'fail', 'probe cadence does not cover the interval'
    if not inside:
        return 'short', 'completion preceded the first verified in-flight reply'
    return 'ok', f'{len(counted)} probes over {end - start} ms answered, max {max(p[2] for p in counted)} ms'


def stop_probe_window(rows, usb, begin_index, result_index, begin, result):
    """Tie the busy status, CONFIGMG transition and per-probe witnesses to this USB instance."""
    name = re.escape(usb)
    starts = [(i, int(m[1])) for i, row in enumerate(rows)
              if (m := re.fullmatch(rf'STOP_STARTED (\d+) id={name}', row))]
    ends = [(i, int(m[1])) for i, row in enumerate(rows)
            if (m := re.fullmatch(rf'STOP_COMPLETE (\d+) cr=(00000000|0000000D) '
                                  rf'status=([0-9A-F]{{8}}) problem=\d+ id={name}', row))
            and not int(m[3], 16) & 8]
    if len(starts) != 1 or len(ends) != 1:
        return 'short', 'worker start or devnode completion was unavailable'
    i, start = starts[0]
    j, end = ends[0]
    if not begin_index < i < j < result_index or not begin <= start <= end <= result:
        return 'short', 'worker start and devnode completion did not bracket a sample'
    pending = {}
    for k in range(i + 1, j):
        m = re.fullmatch(rf'STOP_PENDING (\d+) seq=(\d+) id={name}', rows[k])
        if m:
            probe = PROBE.fullmatch(rows[k - 1])
            if not probe or probe[1] != 'stop' or probe[2] != m[2] or int(m[2]) in pending:
                return 'fail', 'started devnode witness does not follow its probe'
            pending[int(m[2])] = int(m[1])
    return probes_ok(rows, start, end, 'stop', pending)


def block(rows, tag, end_index):
    """The numbered rows `tag` immediately before rows[end_index]: list of texts or None."""
    out = []
    j = end_index - 1
    while j >= 0 and rows[j].startswith(tag + ' '):
        out.insert(0, rows[j])
        j -= 1
    parsed = [re.fullmatch(r'%s \d+ (\d+) ?(.*)' % re.escape(tag), r) for r in out]
    if not out or any(p is None for p in parsed) or [int(p[1]) for p in parsed] != list(
            range(1, len(parsed) + 1)):
        return None
    if count(rows, re.escape(tag) + ' .*') != len(out):
        return None
    return [p[2] for p in parsed]


def confirm_block(rows, suffix, letter, names, node_id):
    """The confirmation of one stop. Returns (label, dialog record, error).

    CONFIRMDLG<suffix> (read by window text from the live dialog: tick, HWND,
    owner, pid, the Instance ID the stop was started for) immediately before
    the CONFIRM_LINE<suffix> rows, numbered 1..n and contiguous, right before
    CONFIRM<suffix>; 'Stop <label>?' naming the selected letter and no other;
    'These devices will stop:' then non-blank indented members; the model or
    serial in the heading or a member."""
    i, confirm = event(rows, r'CONFIRM%s \d+ (.+)' % suffix)
    if confirm is None:
        return None, None, 'confirmation missing'
    if count(rows, r'CONFIRM%s \d+ .+' % suffix) != 1:
        return None, None, 'more than one confirmation'
    text = block(rows, f'CONFIRM_LINE{suffix}', i)
    if text is None:
        return None, None, 'confirmation lines are not one contiguous numbered block'
    head_row = i - len(text) - 1
    dlg = re.fullmatch(r'CONFIRMDLG%s (\d+) hwnd=([0-9A-F]{8}) owner=([0-9A-F]{8}) pid=(\d+) id=(\S+)' % suffix,
                       rows[head_row]) if head_row >= 0 else None
    if not dlg or count(rows, r'CONFIRMDLG%s .*' % suffix) != 1:
        return None, None, 'confirmation text record (CONFIRMDLG) missing or not with its text'
    if dlg[2] == '00000000':
        return None, None, 'confirmation dialog HWND is zero'
    if int(dlg[4]) == 0:
        return None, None, 'confirmation dialog PID is zero (dialog may already be closed)'
    if dlg[5].lower() != (node_id or '').lower():
        return None, None, f'confirmation record names {dlg[5]}, not the stopped node {node_id}'
    head = re.fullmatch(r'Stop (.+)\?', text[0])
    if not head:
        return None, None, 'confirmation heading is not "Stop <label>?"'
    label = head[1]
    letters = set(re.findall(r'(?<![A-Za-z0-9])([A-Z]:)(?![A-Za-z0-9\\])', label))
    if letters != {letter}:
        return None, None, f'confirmation heading names {sorted(letters)} instead of only {letter}'
    try:
        k = text.index('These devices will stop:')
    except ValueError:
        return None, None, 'confirmation lacks "These devices will stop:"'
    members = []
    for line in text[k + 1:]:
        if not line.startswith('    '):
            break
        members.append(line.strip())
    if not members or any(not m for m in members):
        return None, None, 'confirmation member list missing or has a blank member'
    named = ' '.join([label] + members).casefold()
    if not any(n.casefold() in named for n in names):
        return None, None, 'confirmation heading and members do not name the selected disk (model or serial)'
    return label, dlg, None


def hold_status(result):
    """('n/a' | 'HELD' | 'NOT-HELD', detail), judged on its own.

    HELD needs: HOLD_ARM rc=0 before ANSWER (journaled before the click is
    posted); the driver's E9 'rendezvous reached' for point 1, count 1, with a
    host receipt time (stamped after the read, as every marker) at or after
    the ANSWER receipt and before RESULT_SEEN's; HOLD_ENTER in [ANSWER,
    RESULT_SEEN]; HOLD_RELEASE rc=0 (stamped after the registry write) at least
    15 s later and before RESULT_SEEN; the result at least 15 s after the host
    saw the rendezvous. Stated limit: the driver's own release note
    (xhci_testctl.c:3524) is ring-only on 98 SE, so that the driver consumed
    the release is inferred from the stop completing after it."""
    if not result.get('held'):
        return 'n/a', 'unheld leg'
    rows = rows_of(result)
    ia, answer = event(rows, r'ANSWER (\d+)')
    _, armed = event(rows, r'HOLD_ARM (\d+) point=1 rc=0 .*')
    iseen, seen = event(rows, r'RESULT_SEEN (\d+)')
    _, entered = event(rows, r'HOLD_ENTER (\d+)')
    _, released = event(rows, r'HOLD_RELEASE (\d+) rc=0')
    if event(rows, r'HOLD_MISSED .*')[1] or not entered:
        return 'NOT-HELD', 'the test-build rendezvous was not reached'
    if not armed or not answer or not seen or not released:
        return 'NOT-HELD', 'the arm, the stop interval or the hold release was not observed'
    a, e, r, s, arm = int(answer[1]), int(entered[1]), int(released[1]), int(seen[1]), int(armed[1])
    if arm > a:
        return 'NOT-HELD', 'the hold was armed after the answer'
    hits = [z for z in result.get('rendezvous') or [] if z.get('point') == 1]
    ha, hs = host_time(result, ia), host_time(result, iseen)
    if not hits or not result.get('hold_trace_ok') or ha is None or hs is None:
        return 'NOT-HELD', 'no E9 rendezvous receipt for point 1 (cancel take-off) with host times'
    hit = hits[0]
    if hit.get('count') != 1 or not ha <= hit.get('host_s', -1) <= hs:
        return 'NOT-HELD', 'the rendezvous was not the first since the arm, after the answer, inside the stop'
    if hs - hit['host_s'] < HOLD_MIN_MS / 1000:
        return 'NOT-HELD', 'the result came less than 15 s after the controller entered the hold'
    if not a <= e <= s or not e < r <= s:
        return 'NOT-HELD', f'the hold ({e}-{r}) did not lie inside the stop ({a}-{s})'
    # B2: the driver gives up a hold by itself after 60 s (guest_hold.h). A
    # stop that completes 60 s or more after the controller entered the hold,
    # or whose release came from that timeout rather than the registry write,
    # cannot be credited to the release.
    if (s - e >= HOLD_TIMEOUT_MS or s - a >= HOLD_TIMEOUT_MS or hs - hit['host_s'] >= HOLD_TIMEOUT_MS / 1000
            or hs - ha >= HOLD_TIMEOUT_MS / 1000):
        return 'NOT-HELD', 'the result reached the 60 s autonomous hold timeout bound (the release is not credited)'
    if r - e < HOLD_MIN_MS:
        return 'NOT-HELD', f'the hold lasted {r - e} ms, under {HOLD_MIN_MS} ms'
    return 'HELD', (f'controller held {r - e} ms inside the stop ({a}-{s}); result before the 60 s timeout, '
                    'release consumption inferred from the ordering')


def pins_for(leg, result):
    """Require the rig pin for the selected leg."""
    path = stage.package_pin_path(leg)
    try:
        pinned = stage.read_package_pin(path)
    except (OSError, ValueError) as exc:
        return None, f'rig {path.name} unreadable: {exc}'
    if 'package_pin' in result and result['package_pin'] != pinned:
        return None, f"the result's package pin differs from the rig's {path.name}"
    out = {}
    for name in ['package'] + stage.pinned_names(leg):
        if not HEX.fullmatch(pinned.get(name) or ''):
            return None, f'package.pin has no entry for {name}'
        out[name] = pinned[name]
    try:
        out['e0help.exe'] = stage.pin(stage.PIN_FILE)
        out['guiej.exe'] = stage.pin(Path(stage.HERE) / 'guiej.sha256')
    except (OSError, ValueError) as exc:
        return None, f'helper or GUIEJ pin unreadable: {exc}'
    every = {n: d for n, d in pinned.items() if HEX.fullmatch(d or '')}
    every.update(out)
    return (out, every), None


def live_rows(rows):
    """{id: (kind, class, owner, status, problem)} for LIVE/CONTROLLER rows."""
    out = {}
    for r in rows:
        m = LIVEROW.fullmatch(r)
        if m:
            out[m[2]] = (m[1], m[3].strip(), m[4].strip(), int(m[5], 16), int(m[6]))
    return out


def chain_ids(rows, which, nth=0):
    """The nth USBID record of chain `which` and the LIVE devnode ids after it."""
    found = [i for i, r in enumerate(rows) if re.fullmatch(r'USBID \d+ %d \S+' % which, r)]
    if len(found) <= nth:
        return None, {}
    i = found[nth]
    usb = rows[i].split()[3]
    ids = {}
    for r in rows[i + 1:]:
        m = LIVEROW.fullmatch(r)
        if not m or m[1] != 'LIVE':
            if r.startswith(('ACTIVE ', 'AHASH ', 'HASH ')):
                continue
            break
        ids[m[2]] = m[3].strip()
    return usb, ids


def phase_bindings(rows):
    """Keep separate ACTIVE receipts for each device sharing a driver path."""
    live = live_rows(rows)
    active = set()
    for r in rows:
        m = re.fullmatch(r'ACTIVE \d+ role=(ntmp|ios) id=(\S+) path=(.+)', r)
        if not m:
            continue
        name = re.split(r'[\\/]', m[3])[-1].lower()
        if (m[1] == 'ios' and m[2] == 'IOSUBSYS' and
                re.search(r'\\SYSTEM\\IOSUBSYS\\[^\\]+\.pdr$', m[3], re.I)):
            active.add((m[3].lower(), 'ios', 'IOSUBSYS'))
        elif m[1] == 'ntmp' and re.search(r'\\SYSTEM32\\DRIVERS\\[^\\]+\.sys$', m[3], re.I):
            node = live.get(m[2])
            if not node or node[2].lower() != name or not node[3] & 0x8 or node[4]:
                return None, None, f'ACTIVE {m[3]}: its devnode is not a started, problem-free device owned by {name}'
            active.add((m[3].lower(), 'ntmp', m[2]))
    return live, active, None


def check_hashes(result, rows, leg):
    pins, error = pins_for(leg, result)
    if error:
        return error
    want, every = pins
    digests = result.get('sha256') or {}
    for name, value in want.items():
        if digests.get(name) != value:
            return f'host hash of {name} missing or different from its pin'
    begin = next(i for i, r in enumerate(rows) if r.startswith('BEGIN '))
    run = rows[begin:]
    if any(HASHROW.fullmatch(r) for r in rows[:begin]):
        return 'hash receipts outside this helper run'
    if leg in stage.LATER:
        cli1, _ = event(run, r'CLI_BEGIN1 .*')
        if cli1 < 0:
            return 'setup CLI launch missing'
        run = run[:cli1]
    live, active, problem = phase_bindings(run)
    if problem:
        return problem
    paths = {path for path, _, _ in active}
    _, image = event(run, r'TREE_IMAGE \d+ pid=\d+ launched=\d+ path=(.+) match=1')
    image_path = image[1] if image else None
    if image_path is None and (leg in stage.LATER or leg in stage.DISK_CLI):
        _, tree = event(rows, r'TREE_PATH (.+)')
        image_path = tree[1] if tree else None
    _, helper = event(run, r'HELPER_IMAGE \d+ pid=\d+ path=(.+) count=(-?\d+)')
    if not helper or helper[2] != '1':
        return 'the running E0HELP process is not single (or not found)'
    sources = {
        'AHASH': lambda p: p.lower() in paths,
        'IMAGE': lambda p: bool(image_path) and p.lower() == image_path.lower(),
        'RUNHELP': lambda p: p.lower() == helper[1].lower(),
        'SELF': lambda p: re.fullmatch(r'[D-M]:\\GUIEJ\.EXE', p, re.I) is not None,
        'HASH': lambda p: True, 'RUNENTRY': lambda p: True,
    }
    need = {name: ('IMAGE' if name == 'rdcutr32.exe' else 'AHASH') for name in stage.pinned_names(leg)}
    need.update({'guiej.exe': 'SELF', 'e0help.exe': 'RUNHELP'})
    seen = {name: False for name in need}
    ahash = {}
    for r in run:
        m = HASHROW.fullmatch(r)
        if not m:
            continue
        tag, digest, path = m[1], m[2], m[3]
        name = re.split(r'[\\/]', path)[-1].lower()
        if not sources[tag](path):
            return f'{tag} receipt of {path} has no matching source in this run'
        if tag != 'RUNENTRY' and name in every and digest != every[name]:
            return f'a guest copy of {name} ({tag} {path}) differs from the pin'
        if name in need and tag == need[name]:
            seen[name] = True
        if tag == 'AHASH':
            ahash[path.lower()] = digest
    missing = [f'{need[n]} {n}' for n, ok in seen.items() if not ok]
    if missing:
        return 'guest receipt missing: ' + ', '.join(missing)
    return chain_binding(run, stage.disks(leg), live, active, ahash, want)


def chain_binding(rows, disks, live, active, ahash, want):
    """Each fixture chain: its USB device started, problem-free, owned by the
    leg's class driver, whose ACTIVE path's AHASH equals the pin; its
    ANCESTRY passes through a controller whose rdcuxhci.sys AHASH equals the
    pin."""
    controllers = {node for path, role, node in active
                   if role == 'ntmp' and path.endswith('\\rdcuxhci.sys') and ahash.get(path) == want['rdcuxhci.sys']
                   and live.get(node, ('',))[0] == 'CONTROLLER'}
    for which, disk in enumerate(disks, 1):
        joined = [i for i, r in enumerate(rows) if re.fullmatch(rf'USBID \d+ {which} \S+', r)]
        if len(joined) != 1:
            return f'chain {which}: USB instance missing or ambiguous'
        i = joined[0]
        usb = rows[i].split()[3]
        following = rows[i + 1:]
        next_id = next((j for j, r in enumerate(following) if r.startswith('USBID ')), len(following))
        ancestry = [m[1] for r in following[:next_id]
                    if (m := re.fullmatch(rf'ANCESTRY \d+ {which} (.+)', r))]

        sys_name = stage.CLASS[disk][0]
        node = live.get(usb)
        if not node or node[2].lower() != sys_name or not node[3] & 0x8 or node[4]:
            return f'chain {which}: {usb} is not a started, problem-free device owned by {sys_name}'
        paths = [p for p, role, n in active if role == 'ntmp' and n == usb]
        if not paths or any(ahash.get(p) != want[sys_name] for p in paths):
            return f'chain {which}: no pinned {sys_name} image hashed for {usb}'
        if len(ancestry) != 1 or not set(ancestry[0].split('>')) & controllers:
            return f'chain {which}: not under the xHCI controller whose rdcuxhci.sys was hashed'
    return None


def target_problem(rows, target_id, row, which, pass_no, index):
    usb, ids = chain_ids(rows, which)
    if not usb or usb not in ids:
        return f'USB instance of chain {which} and its live devnodes missing'
    _, item = event(rows, r'ITEMID \d+ %d %d (\S+)' % (pass_no, index))
    if not item or item[1].lower() != target_id.lower():
        return f'the scanned node {index} does not carry the selected Instance ID {target_id}'
    if row == 'device':
        return None if target_id == usb else f'selected node {target_id} is not the USB device {usb}'
    if (target_id == usb or target_id not in ids
            or not (ids[target_id] == 'DiskDrive' or target_id.upper().startswith(DISK_IDS))):
        return f'selected node {target_id} is not a disk of the USB device {usb}'
    return None


def serial_problem(rows, leg):
    usbs = []
    for which, disk in enumerate(stage.disks(leg), 1):
        usb, _ = chain_ids(rows, which)
        if not usb or usb.split('\\')[-1].upper() != stage.SERIAL[disk].upper():
            return f'chain {which}: USB instance {usb} does not carry the serial {stage.SERIAL[disk]}'
        usbs.append(usb.lower())
    if len(set(usbs)) != len(usbs):
        return 'the fixture chains name the same USB instance'
    return None


def record_upgrade_tree(result):
    """Keep the selected Tree row and the live disk chain even on failure."""
    rows = rows_of(result)
    usb, chain = chain_ids(rows, 1)
    live = live_rows(rows)
    nodes = {ident: live[ident] for ident in chain if ident in live}
    owner = nodes[usb][2].lower() if usb in nodes else ''
    disk_owners = {'rdcuas.sys': ('rdcuas', 'RDCUUAS\\'),
                   'xhciuas.sys': ('xhciuas', 'XHCIUAS\\')}
    driver, prefix = disk_owners.get(owner, (None, None))
    mapper = [ident for ident, node in nodes.items()
              if prefix and ident.upper().startswith(prefix) and node[3] & 8 and not node[4]]
    registered = [m[1] for row in rows
                  if (m := re.match(r'ENUM \d+ id=((?:XHCIUAS|RDCUUAS)\\\S+) \|', row, re.I))]
    _, target = event(rows, r'TARGET \d+ 1 (\d+) (disk|device) id=(\S+)')
    details = []
    if target:
        details = [m[1] for row in rows if
                   (m := re.fullmatch(r'DETAIL \d+ 1 ' + target[1] + r' \d+ (.*)', row))]
    _, menu = event(rows, r'MENU \d+ (ENABLED|GRAYED) .*')
    result['source_live_xhciuas'] = result.get('upgrade_source', {}).get('source_live_xhciuas', False)
    result['uas_owner'] = driver if mapper else None
    live_ids = {ident.upper() for ident in nodes}
    result['upgrade_tree'] = dict(usb=usb, usb_owner=owner or None, disk_mappers=mapper, live=nodes,
                                  registry_only=[n for n in registered if n.upper() not in live_ids],
                                  target=target[3] if target else None, details=details,
                                  menu=menu[1] if menu else None)
    if menu and menu[1] == 'GRAYED':
        explanation = next((d.strip() for d in details if 'Safely Remove:' in d), None)
        if driver == 'xhciuas' and mapper:
            reason = 'the live disk still maps through the foreign xhciuas stack'
        elif not target or not mapper or target[3].upper() not in live_ids:
            reason = 'the selected node could not be tied to a live candidate disk chain'
        elif explanation and ('not offered' in explanation or 'not now' in explanation):
            reason = 'the Tree rejected the resolved tr_eject_target: ' + explanation
        else:
            reason = 'the live rdcuas chain was selected but the Tree did not expose an eligibility reason'
        result['upgrade_tree']['gray_reason'] = reason


TOPOLOGY_PROBLEM = 'QEMU USB topology receipt missing or wrong'


def disk_scan_readings(result, rows):
    _, no_match = event(rows, r'NO_MATCH \d+ 1 disk ports=(\d+)')
    _, scan = event(rows, r'SCAN \d+ 1 (\d+)')
    if not no_match or not scan:
        return None
    headings = {int(m[1]): m[2] for row in rows
                if (m := re.fullmatch(r'ITEM \d+ 1 (\d+) (.*) \| SR: .*', row))}
    ids = {int(m[1]): m[2] for row in rows
           if (m := re.fullmatch(r'ITEMID \d+ 1 (\d+) (\S+)', row))}
    labels = {int(m[1]): m[2] for row in rows
              if (m := re.fullmatch(r'ROW_LABEL \d+ 1 (\d+) (.*)', row))}
    readings = dict(rows=[dict(index=i, text=labels.get(i), detail_heading=headings.get(i),
                               instance_id=ids.get(i)) for i in sorted(headings.keys() | ids.keys())],
                    row_count=int(scan[1]), screenshot=(result.get('screenshots') or {}).get('no-match'),
                    port=None)
    _, port = event(rows, r'PORT_ROW \d+ 1 (\d+) id=(\S+)')
    _, usb = event(rows, r'USBID \d+ 1 (\S+)')
    if (no_match[1] == '1' and port and usb and ids.get(int(port[1]), '').casefold()
            == port[2].casefold() == usb[1].casefold()):
        details = [m[1] for row in rows if (m := re.fullmatch(r'PORT_DETAIL \d+ \d+ ?(.*)', row))]
        _, menu = event(rows, r'MENU_PORT \d+ (ENABLED|GRAYED) via=popup popup=[0-9A-F]{8}')
        readings['port'] = dict(
            instance_id=port[2], menu=menu[1].lower() if menu else None, details=details,
            devnode_state=detail_value(details, 'Status'),
            problem_code=detail_value(details, 'Problem code'),
            removal_policy=detail_value(details, 'Removal policy'),
            removal_capabilities=detail_value(details, 'Removable'))
    return readings


def detail_value(details, field):
    prefix = field.casefold() + ':'
    return next((line.split(':', 1)[1].strip() for line in details
                 if line.lstrip().casefold().startswith(prefix)), None)


def drive_reading(rows, suffix=''):
    _, receipt = event(rows, rf'DRIVE_MAP{suffix} \d+ ([A-Z]:) type=(\d+) mask=([0-9A-F]{{8}})')
    if receipt:
        letter, kind, mask = receipt.groups()
        drive_type, bits = int(kind), int(mask, 16)
        gone = drive_type == 1 and bool(bits) and not (bits & (1 << (ord(letter[0]) - ord('A'))))
        return dict(letter=letter, drive_type=drive_type, logical_mask=mask, gone=gone)
    return None


def disk_binding(rows, letter, transport):
    pattern = r'DISK_BIND (\d+) ([D-Z]:) id=(ESDI\\\S+) bridge=(\S+) usb=(\S+)'
    _, receipt = event(rows, pattern)
    if not receipt or receipt[2] != letter or count(rows, r'DISK_BIND .*') != 1:
        return None, 'unique live ESDI disk and mounted letter binding missing'
    tick, _, disk, bridge, owner = receipt.groups()
    usb, subtree = chain_ids(rows, 1)
    live = live_rows(rows)
    prefix = DISK_IDS[0 if transport == 'bot' else 1]
    _, link = event(rows, r'DISK_LINK \d+ id=(\S+) bridge=(\S+) usb=(\S+)')
    if (not link or count(rows, r'DISK_LINK .*') != 1
            or tuple(i.casefold() for i in link.groups()) != tuple(i.casefold() for i in (disk, bridge, owner))
            or not usb or usb.casefold() != owner.casefold()
            or len({i.casefold() for i in (disk, bridge, owner)}) != 3):
        return None, 'CONFIGMG ownership link from ESDI disk through the IOS bridge to the fixture USB node is missing or disagrees'
    disk_node = live.get(disk)
    bridge_node = live.get(bridge)
    if (subtree.get(disk, '').casefold() != 'diskdrive' or usb not in subtree or bridge not in subtree
            or not bridge.upper().startswith(prefix) or not disk_node or not bridge_node
            or not all(node[0] == 'LIVE' and node[3] & 8 and not node[4] for node in (disk_node, bridge_node))):
        return None, 'ESDI disk and IOS bridge are not live members of the fixture USB subtree'
    descriptions = {m[2]: r.rsplit(' | ', 1)[-1].strip() for r in rows
                    if (m := LIVEROW.fullmatch(r)) and m[1] == 'LIVE'}
    names = [descriptions.get(bridge), descriptions.get(disk)]
    if not all(names) or names[0].casefold() == names[1].casefold():
        return None, 'IOS bridge and DiskDrive stop-set names are missing or ambiguous'
    _, friendly = event(rows, r'DISK_FRIENDLY \d+ (.+)')
    if count(rows, r'DISK_FRIENDLY .*') > 1:
        return None, 'DiskDrive display name is ambiguous'
    return dict(tick=int(tick), letter=letter, disk=disk, bridge=bridge, usb=owner, names=names,
                friendly=friendly[1] if friendly else None), None


def disk_members_problem(rows, suffix, binding):
    index, _ = event(rows, rf'CONFIRM{suffix} \d+ .+')
    text = block(rows, f'CONFIRM_LINE{suffix}', index)
    members = []
    if text and 'These devices will stop:' in text:
        for line in text[text.index('These devices will stop:') + 1:]:
            if not line.startswith('    '):
                break
            members.append(line.strip().casefold())
    if any(members.count(name.casefold()) != 1 for name in binding['names']):
        return 'confirmation stop set does not name both the IOS bridge and DiskDrive'
    return None


def disk_port_problem(rows, hit, where, binding):
    target = hit['target']
    n, index = int(hit['scan'][2]), int(target[2])
    ids = [(int(m[1]), m[2]) for r in rows[:where['scan']]
           if (m := re.fullmatch(r'ITEMID \d+ 1 (\d+) (\S+)', r))]
    _, subtree = chain_ids(rows, 1)
    child_rows = {node.casefold() for node, cls in subtree.items()
                  if cls.casefold() == 'diskdrive' or node.upper().startswith(DISK_IDS)}
    if (len(ids) != n or [i for i, _ in ids] != list(range(1, n + 1))
            or any(node.casefold() in child_rows for _, node in ids)
            or [(i, node) for i, node in ids if node.casefold() == binding['usb'].casefold()]
            != [(index, binding['usb'])]):
        return 'scan does not show one owning USB port and zero separate disk rows'
    port = stage.GUI_PORT[0]
    _, heading = event(rows[:where['scan']], rf'ITEM \d+ 1 {index} USB port {port} on .+')
    labels = [m[1] for r in rows[where['scan']:where['target']]
              if (m := re.fullmatch(rf'ROW_LABEL \d+ 1 {index} (.+)', r))]
    names = (binding['names'][1], binding['friendly'])
    if (not heading or len(labels) != 1 or not labels[0].startswith((f'[Port {port},', f'[Port {port}]'))
            or not any(name and name.casefold() in labels[0].casefold() for name in names)):
        return 'selected USB port row is missing its disk name and port label'
    return target_problem(rows, target[4], 'device', 1, 1, index)


def record_gui_diagnostics(result):
    rows = rows_of(result)
    disk_scan = disk_scan_readings(result, rows)
    if disk_scan:
        result['disk_scan'] = disk_scan
    for suffix, field in (('', 'drive_map'), ('2', 'drive_map2')):
        drive = drive_reading(rows, suffix)
        if drive:
            result[field] = drive
    leg = result.get('leg')
    if leg in (*stage.DISK_GUI, *stage.DISK_CLI):
        cli = leg in stage.DISK_CLI
        suffix = '1' if cli else ''
        _, mounted = event(rows, r'MOUNTED ([D-Z]:)')
        binding, error = disk_binding(rows, mounted[1] if mounted else None, stage.LEGS[leg][0])
        _, row = event(rows, r'TARGET \d+ 1 (\d+) (disk|disk-port) id=(\S+)')
        label = None
        if row:
            _, label = event(rows, rf'ROW_LABEL \d+ 1 {row[1]} (.+)')
        index, confirm = event(rows, rf'CONFIRM{suffix} \d+ .+')
        _, stopped = event(rows, r'RESULT \d+ (.+)')
        _, closed = event(rows, r'RESULT_CLOSED \d+ ([01])')
        result['disk_node'] = dict(
            binding=binding, binding_error=error,
            row=dict(index=int(row[1]), kind=row[2], id=row[3], label=label[1] if label else None) if row else None,
            confirmation=block(rows, f'CONFIRM_LINE{suffix}', index) if confirm else None,
            stop_result=stopped[1] if stopped else None, result_closed=closed[1] == '1' if closed else None,
            drive_map=drive_reading(rows, suffix),
            device_tree_after=[dict(id=m[2], configmgr_code=m[1]) for r in rows
                               if (m := re.fullmatch(r'CLI_TREE1 \d+ cr=([0-9A-F]{8}) id=(\S+)', r))])


def result_click_verdict(result, rows):
    """A verified success followed by a stuck result modal is a rig failure."""
    _, target = event(rows, r'TARGET \d+ 1 \d+ (?:disk|disk-port|device) id=(\S+)')
    _, start = event(rows, r'BEGIN \d+ leg=\S+ run=\S+ target=\S+ ([A-Z]:) .*')
    i, seen = event(rows, r'RESULT \d+ (.*)')
    if not (target and start and seen):
        return 'FAIL', 'could not verify the result before dismissal failed'
    names = [n for n in (result.get('model'), result.get('serial')) if n]
    label, _, problem = confirm_block(rows, '', start[1], names, target[1])
    if not problem:
        problem = stop_result_problem(rows, '', i, seen[1], label)
    drive = drive_reading(rows)
    if drive and drive['letter'] == start[1]:
        detail = f'{start[1]} disappearance {"verified" if drive["gone"] else "unverified"}'
    else:
        detail = f'drive-map reading missing for {start[1]}'
    if problem:
        return 'FAIL', f'{problem} | {detail}'
    _, mismatch = event(rows, r'RESULT_MISMATCH \d+ hwnd=[0-9A-F]{8} pid=\d+ expectedPid=\d+ '
                              r'owner=[0-9A-F]{8} expectedOwner=[0-9A-F]{8} front=[0-9A-F]{8} '
                              r'visible=[01] class=\S+ title=.+', i)
    if mismatch:
        return 'RIG', f'dismissal refused: dialog mismatch (RIG) | {detail}'
    return 'RIG', f'helper returned 96: result dialog dismissal failed after verified Tree success | {detail}'


def preflight(result, *, check_liveness=True):
    """The checks every leg shares; returns (status, reason) or None."""
    rows = rows_of(result)
    leg = result.get('leg')
    rc = helper_rc(rows)
    if rc == 92:
        _, phase = event(rows, r'ERROR \d+ phase=(\S+) rc=92 .*')
        return 'FAIL', 'helper read failure / no answer' + (f' (phase={phase[1]})' if phase else '')
    if result.get('modal_screens') == 2:
        return 'MODAL-ERROR', 'two text-mode modal screenshots'
    if result.get('stream_stalled'):
        if freeze(result):
            return 'FREEZE', 'helper silent; eight ring-0 samples HLT=0 in one area'
        return 'FAIL', 'no answer: helper stream stalled without the FREEZE register evidence'
    if rc is None:
        reason = result.get('error') or result.get('capture_issue') or 'helper did not return'
        return 'FAIL', 'no answer: ' + reason
    if rc and (leg in stage.LATER or leg in stage.DISK_CLI):
        modal = cli_modal_problem(rows)
        if modal:
            return 'FAIL', modal
        if rc == 96 and leg in stage.DISK_CLI:
            timeout = cli_timeout_problem(rows)
            if timeout:
                return 'FAIL', timeout
    if rc in RIG_RC:
        return 'RIG', f'helper returned {rc}: {RIG_RC[rc]}'
    if rc == 94 and leg in stage.DISK_GUI:
        scan = disk_scan_readings(result, rows)
        if scan:
            _, mounted = event(rows, r'MOUNTED ([D-Z]:)')
            binding, problem = disk_binding(rows, mounted[1] if mounted else None, stage.LEGS[leg][0])
            if problem:
                return 'FAIL', problem
            port = scan['port']
            if not port:
                return 'FAIL', 'no matching disk row and the owning USB port row is absent from the scan'
            expected = f'USB port {stage.GUI_PORT[0]} on '
            owner_rows = [r for r in scan['rows'] if r['instance_id'] == binding['usb']]
            _, subtree = chain_ids(rows, 1)
            indices = [r['index'] for r in scan['rows']]
            if (scan['row_count'] <= 0 or indices != list(range(1, scan['row_count'] + 1))
                    or any(not r['instance_id'] for r in scan['rows'])
                    or len(owner_rows) != 1 or not (owner_rows[0]['detail_heading'] or '').startswith(expected)
                    or any(r['instance_id'] in subtree and r['instance_id'] != binding['usb'] for r in scan['rows'])):
                return 'FAIL', 'no matching disk row and the scan does not establish the expected port-only layout'
            if any(re.match(r'(?:INVOKE|DISPATCH|ANSWER\w*|CONFIRMDLG\w*) ', r)
                   or re.match(r'(?:SEND|POST) .* msg=0111 ', r) for r in rows):
                return 'FAIL', 'unexpected command or confirmation during read-only port inspection'
            _, cleanup = event(rows, r'PORT_MENU_CLOSED \d+ sent=([01]) visible=([01])')
            if (cleanup and cleanup.groups() != ('1', '0')) or (port['menu'] and not cleanup):
                return 'RIG', 'no-match Action popup cleanup was not verified'
            shot, receipt = event(rows, r'SHOT (\d+) no-match')
            if (not receipt or not HEX.fullmatch(scan['screenshot'] or '')
                    or (result.get('screenshot_ticks') or {}).get('no-match') != int(receipt[1])
                    or not event(rows, r'SHOTACK \d+ no-match', shot)[1]
                    or event(rows, r'ERROR \d+ phase=shot-no-match rc=89 .*')[1]):
                return 'RIG', 'no-match screenshot capture or acknowledgement missing'
            policy = port['removal_policy'] or 'not exposed'
            return 'RIG', ('no matching disk row. The disk node was not rendered separately on this topology '
                           f'(port-only layout), see readings. Safely Remove {port["menu"] or "unverified"}, '
                           f'devnode {port["devnode_state"] or "unverified"}, removal policy {policy}')
    if rc == 96 and leg in ('a-bot-device', *stage.DISK_GUI) and event(rows, r'ERROR \d+ phase=result-click rc=96 .*')[1]:
        return result_click_verdict(result, rows)
    if rc:
        gray = result.get('upgrade_tree', {}).get('gray_reason')
        if gray:
            return 'FAIL', 'Safely Remove was grayed: ' + gray
        _, error = event(rows, rf'ERROR \d+ phase=(\S+) rc={rc} .*')
        detail = f' (phase={error[1]})' if error else ''
        return 'FAIL', f'helper returned {rc}: {RC_TEXT.get(rc, "unexpected code")}{detail}'
    if result.get('error'):
        return 'FAIL', 'runner error: ' + result['error']
    if leg not in stage.LEGS:
        return 'FAIL', f'unknown leg {leg!r}'
    disk, row, operation, held, upgrade, responsive = stage.LEGS[leg]
    fields = dict(transport=disk, target=row, operation=operation, held=held, upgrade=upgrade,
                  responsiveness=responsive, model=stage.model(leg), serial=stage.SERIAL[disk])
    if leg in stage.SECOND:
        fields.update(transport2=stage.SECOND[leg][0], target2=stage.SECOND[leg][1],
                      serial2=stage.SERIAL[stage.SECOND[leg][0]])
    wrong = [k for k, v in fields.items() if result.get(k) != v]
    if wrong:
        return 'FAIL', 'result fields do not match the leg specification: ' + ', '.join(wrong)
    if not re.fullmatch(r'[A-Za-z0-9-]{1,32}', result.get('run_id') or ''):
        return 'FAIL', 'run id missing'
    times = result.get('marker_host_s') or []
    if len(times) != len(result.get('markers') or []):
        return 'FAIL', 'marker host receipt times missing'
    if any(b < a for a, b in zip(times, times[1:])):
        return 'FAIL', 'host receipt times go backwards'
    if result.get('topology_ok') is not True:
        return 'RIG', 'RIG: ' + TOPOLOGY_PROBLEM
    if not result.get('powered_off'):
        return 'FAIL', 'guest shutdown receipt missing'
    if check_liveness and not result.get('heartbeat_ok'):
        return 'FAIL', 'helper liveness evidence incomplete'
    if check_liveness and (result.get('receipt_max_gap_s') is None or result['receipt_max_gap_s'] >= 30):
        return 'FAIL', 'helper receipt gap of 30 s or more (or not measured)'
    if count(rows, r'BEGIN .*') != 1 or count(rows, r'RETURN .*') != 1 or not rows[-1].startswith('RETURN '):
        return 'FAIL', 'not one helper run ending in its RETURN'
    bad = [r for r in rows if r.startswith(('ERROR ', 'LOST ', 'TORN', 'DRIVE_PRESENT'))]
    if bad:
        return 'FAIL', 'guest instrumentation error: ' + bad[0]
    problem = serial_problem(rows, leg) or check_hashes(result, rows, leg)
    if problem:
        return 'FAIL', problem
    return None


def walk(rows, stages):
    hit, where = {}, {}
    index, last_tick = -1, None
    for name, pattern in stages:
        index, match = event(rows, pattern, index)
        if not match:
            return None, None, f'missing or out-of-order receipt: {name}'
        hit[name], where[name] = match, index
        if name not in ('attach', 'mounted', 'mounted2', 'tree', 'helper', 'dlg2'):
            tick = int(match[1])
            if last_tick is not None and tick < last_tick:
                return None, None, f'guest tick goes backwards at {name}'
            last_tick = tick
    return hit, where, None


def shots_problem(result, hit, shots):
    screenshots = result.get('screenshots') or {}
    ticks = result.get('screenshot_ticks') or {}
    for name in shots:
        if not HEX.fullmatch(screenshots.get(name, '')):
            return f'screenshot missing: {name}'
        shot_hit = hit.get('shot-' + {'descriptors': 'desc', 'drive-gone': 'gone', 'drive-gone2': 'gone2'}
                           .get(name, name))
        if not shot_hit or ticks.get(name) != int(shot_hit[1]):
            return f'screenshot {name} is not tied to its SHOT receipt'
    return None


def evaluate_rest(result, *, check_liveness=True):
    early = preflight(result, check_liveness=check_liveness)
    if early:
        return early
    leg = result['leg']
    if leg in stage.DISK_CLI:
        return evaluate_disk_cli(result)
    if stage.LEGS[leg][2] == 'cli':
        return evaluate_cli(result)
    rows = rows_of(result)
    disk, row, operation, held, upgrade, responsive = stage.LEGS[leg]
    pair = leg in stage.SECOND
    run_id = result['run_id']
    hold = 'held' if held else 'unheld'
    phase = 'upgrade-gui' if upgrade else 'gui'
    serial = stage.SERIAL[disk]
    ident = rf'leg={re.escape(leg)} run={re.escape(run_id)}'
    begin = rf'BEGIN (\d+) {ident} target={row} ([D-Z]:) {operation} {hold} transport={disk} serial={serial}'
    if pair:
        d2, r2 = stage.SECOND[leg]
        begin += rf' second={r2} ([D-Z]:) transport2={d2} serial2={stage.SERIAL[d2]}'
    stages = [('attach', rf'ATTACH {phase} {ident} transport={disk} serial={serial}'),
              ('mounted', r'MOUNTED ([D-Z]:)')]
    if pair:
        stages.append(('mounted2', r'MOUNTED2 ([D-Z]:)'))
    stages += [('tree', r'TREE_PATH .+'), ('helper', r'HELPER'), ('begin', begin)]
    if leg in stage.DISK_GUI:
        stages.append(('bind', r'DISK_BIND (\d+) .+'))
    route = 'disk-port' if leg == 'a-bot-disk' else 'disk|disk-port' if leg == 'a-uas-disk' else row
    stages += [
        ('window', r'WINDOW (\d+) pid=\d+ hwnd=([0-9A-F]{8}) class=RdcuTrMain .*'),
        ('image', r'TREE_IMAGE (\d+) pid=\d+ launched=\d+ path=.+ match=1'),
        ('controls', r'CONTROLS (\d+) .+'), ('scan', r'SCAN (\d+) 1 ([1-9]\d*)'),
        ('target', rf'TARGET (\d+) 1 ([1-9]\d*) ({route}) id=(\S+)'),
        ('shot-selected', r'SHOT (\d+) selected'), ('ack-selected', r'SHOTACK (\d+) selected'),
        ('popup', r'MENUPOPUP (\d+) pos=\d+ popup=([0-9A-F]{8}) .* live=1 state=([0-9A-F]{4}) .*'),
        ('menu', r'MENU (\d+) ENABLED via=popup popup=([0-9A-F]{8})'),
        ('shot-menu', r'SHOT (\d+) menu'), ('ack-menu', r'SHOTACK (\d+) menu'),
    ]
    shots = ['selected', 'menu']
    if operation == 'descriptors':
        stages += [('desc-begin', r'DESC_BEGIN (\d+) before=\d+( source=pane)?'), ('desc-seen', r'DESC_SEEN (\d+)'),
                   ('desc-fresh', r'DESC_FRESH (\d+) changed=1 length=\d+'), ('desc-end', r'DESC_END (\d+)'),
                   ('shot-desc', r'SHOT (\d+) descriptors'), ('ack-desc', r'SHOTACK (\d+) descriptors')]
        shots += ['descriptors']
    else:
        stages += [('menucheck', r'MENUCHECK (\d+) pos=\d+ popup=([0-9A-F]{8}) .* live=1 state=([0-9A-F]{4}) .*'),
                   ('invoke', r'INVOKE (\d+) via=popup-key'),
                   ('dlg', r'CONFIRMDLG (\d+) hwnd=([0-9A-F]{8}) owner=([0-9A-F]{8}) .*'),
                   ('confirm', r'CONFIRM (\d+) .+'), ('shot-confirm', r'SHOT (\d+) confirm'),
                   ('ack-confirm', r'SHOTACK (\d+) confirm'), ('answer', r'ANSWER (\d+)')]
        stages += after_answer('')
        shots += ['confirm', 'result', 'drive-gone']
    if pair:
        stages += [('scan2', r'SCAN (\d+) 2 ([1-9]\d*)'),
                   ('target2', rf'TARGET (\d+) 2 ([1-9]\d*) {stage.SECOND[leg][1]} id=(\S+)'),
                   ('dev-before', r'DEVCHANGE (\d+) before n=(\d+) .*'),
                   ('shot-detach', r'SHOT (\d+) detach'), ('ack-detach', r'SHOTACK (\d+) detach'),
                   ('dev-ack', r'DEVCHANGE (\d+) ack n=(\d+) .*'),
                   ('dispatch', r'DISPATCH (\d+) after=(\d+) via=del id=(\S+)'),
                   ('dev-dispatch', r'DEVCHANGE (\d+) dispatch n=(\d+) .*'),
                   ('dev-preanswer', r'DEVCHANGE (\d+) preanswer n=(\d+) .*'),
                   ('answer2', r'ANSWER2 (\d+)'),
                   ('dlg2', r'CONFIRMDLG2 (\d+) hwnd=([0-9A-F]{8}) owner=([0-9A-F]{8}) .*'),
                   ('confirm2', r'CONFIRM2 (\d+) .+')]
        stages += after_answer('2')
        shots += ['detach', 'result2', 'drive-gone2']
    stages += [('return', r'RETURN (\d+) 0')]
    hit, where, error = walk(rows, stages)
    if error:
        return 'FAIL', error
    unique = [r'MENU \d+ .*', r'MENUPOPUP \d+ .*', r'MENUCHECK \d+ .*', r'INVOKE \d+ .*', r'DISPATCH \d+ .*',
              r'ATTACH .*', r'TARGET \d+ 1 .*', r'TARGET \d+ 2 .*']
    for suffix in ([''] if operation != 'descriptors' else []) + (['2'] if pair else []):
        unique += [rf'RESULT{suffix} \d+ .*', rf'DRIVE_GONE{suffix} \d+ .*', rf'ANSWER{suffix} \d+',
                   rf'STOP_BEGIN{suffix} \d+', rf'RESULT_SEEN{suffix} \d+']
    for pattern in unique:
        if count(rows, pattern) > 1:
            return 'FAIL', f'receipt repeated: {pattern.split()[0]}'
    if any(r.startswith('MENU ') and 'GRAYED' in r for r in rows):
        return 'FAIL', 'Safely Remove was grayed'
    if hit['popup'][2] != hit['menu'][2] or int(hit['popup'][3], 16) & 3:
        return 'FAIL', 'the menu state was not read from the live Action popup'
    if 'menucheck' in hit and (hit['menucheck'][2] != hit['popup'][2] or int(hit['menucheck'][3], 16) & 3):
        return 'FAIL', 'the Action popup changed or Safely Remove was no longer enabled at dispatch'
    letter = hit['mounted'][1]
    if letter != hit['begin'][2] or int(hit['target'][2]) > int(hit['scan'][2]):
        return 'FAIL', 'selected row or mounted letter does not match'
    port = hit['target'][3] == 'disk-port'
    if leg in stage.DISK_GUI:
        binding, problem = disk_binding(rows[where['begin'] + 1:where['window']], letter, disk)
        if problem:
            return 'FAIL', problem
    if port:
        problem = disk_port_problem(rows, hit, where, binding)
    elif leg in stage.DISK_GUI and hit['target'][4] not in (binding['disk'], binding['bridge']):
        problem = 'selected disk row is outside the bound DiskDrive and IOS bridge pair'
    else:
        problem = target_problem(rows, hit['target'][4], row, 1, 1, int(hit['target'][2]))
    if problem:
        return 'FAIL', problem
    problem = shots_problem(result, hit, shots)
    if problem:
        return 'FAIL', problem
    names = [result.get('model'), result.get('serial')]
    if operation == 'descriptors':
        start, end, kind = int(hit['desc-begin'][1]), int(hit['desc-seen'][1]), 'desc'
        problem = descriptor_problem(rows, result)
        if problem:
            return 'FAIL', problem
    else:
        problem = stop_problem(rows, hit, where, '', letter, names, hit['target'][4])
        if problem:
            return 'FAIL', problem
        if leg in stage.DISK_GUI:
            problem = disk_members_problem(rows, '', binding)
            if problem:
                return 'FAIL', problem
            dismissal = rows[where['ack-result'] + 1:where['gone']]
            drive = drive_reading(dismissal)
            closed_at, closed = event(dismissal, r'RESULT_CLOSED (\d+) 1')
            map_at, drive_map = event(dismissal, r'DRIVE_MAP (\d+) .*')
            if (not closed or not drive or drive['letter'] != letter or not drive['gone']
                    or not drive_map or closed_at >= map_at
                    or not int(hit['ack-result'][1]) <= int(closed[1]) <= int(drive_map[1]) <= int(hit['gone'][1])
                    or count(rows, r'RESULT_CLOSED .*') != 1 or count(rows, r'DRIVE_MAP .*') != 1):
                return 'FAIL', 'ordered result dialog closure and drive-map removal are required'
        start, end, kind = int(hit['stop-begin'][1]), int(hit['result-seen'][1]), 'stop'
    race, keyed = None, False
    if pair:
        letter2 = hit['mounted2'][1]
        if letter2 != hit['begin'][3] or letter2 == letter:
            return 'FAIL', 'second mounted letter does not match'
        if int(hit['target2'][2]) > int(hit['scan2'][2]):
            return 'FAIL', 'second target index beyond its scan'
        problem = target_problem(rows, hit['target2'][3], stage.SECOND[leg][1], 2, 2, int(hit['target2'][2]))
        if problem:
            return 'FAIL', 'second ' + problem
        problem = leg_d_problem(result, hit, where)
        if problem:
            return 'FAIL', problem
        problem = stop_problem(rows, hit, where, '2', letter2, [result.get('model'), result.get('serial2')],
                               hit['dispatch'][3])
        if problem:
            return 'FAIL', 'second stop: ' + problem
        if hit['dlg'][2] == hit['dlg2'][2] or int(hit['dlg'][1]) >= int(hit['dlg2'][1]):
            return 'FAIL', 'the two confirmation records are not two dialogs in order'
        race, keyed = race_problem(rows, hit)
    if responsive and kind == 'desc':
        if hit['desc-begin'][2]:
            posts = [(i, m) for i, row in enumerate(rows) if (m := re.fullmatch(r'DESC_POST (\d+)', row))]
            if (len(posts) != 1 or not where['ack-menu'] < posts[0][0] < where['desc-begin']
                    or not int(hit['ack-menu'][1]) <= int(posts[0][1][1]) <= start == end):
                return 'FAIL', 'descriptor pane observation is inconsistent with its post and completion'
        return ('COMPLETED-BEFORE-SAMPLING', 'fresh descriptor output is visible at completion. '
                'No independent in-flight observation is available for the synchronous descriptor read on 98 SE.')
    if responsive:
        usb, _ = chain_ids(rows, 1)
        state, detail = stop_probe_window(rows, usb, where['stop-begin'], where['result-seen'], start, end)
    else:
        state, detail = probes_ok(rows, start, end, kind)
    if responsive and state == 'fail':
        return 'FAIL', f'Tree window did not keep answering during the {kind}: {detail}'
    if upgrade:
        if not result.get('source_live_xhciuas'):
            return 'FAIL', 'xHCI98 source state (live xhciuas disk) not proven'
        if result.get('uas_owner') != 'rdcuas':
            return 'FAIL', f'disk devnode owner after upgrade is {result.get("uas_owner")!r}, not rdcuas'
    if responsive and state == 'short':
        return 'COMPLETED-BEFORE-SAMPLING', detail
    if race:
        return 'RACE-NOT-REACHED', race + '; otherwise every receipt is present'
    if pair:
        proof = ('a volume-removal broadcast for the BOT disk own drive letter' if keyed else
                 'an unattributed device-change broadcast (DBT_DEVNODES_CHANGED, not a UAS or volume event)')
        return 'PASS', ('the second stop succeeded within 1.5 s of the host unplug of the BOT disk, with ' + proof +
                        ' received by the guest between the detach acknowledgement and the second click. ' +
                        ('' if keyed else 'This does not prove that broadcast belonged to the BOT unplug (98 SE gives '
                         'the removed BOT device no keyed event once its first stop took it out). ') +
                        'It does not prove the change guard of the Tree fired; window answers: ' + detail)
    if port:
        return 'PASS', ('disk target proven through the disk-labelled port row; no separate disk row on 98 SE by design. '
                        'See disk_node fields binding, row, confirmation, stop_result, result_closed and drive_map.')
    return 'PASS', 'required ordered Tree evidence is present; window answers: ' + detail


def after_answer(s):
    gone = 'gone' + s
    return [(f'stop-begin{s}', rf'STOP_BEGIN{s} (\d+)'), (f'result-seen{s}', rf'RESULT_SEEN{s} (\d+)'),
            (f'result{s}', rf'RESULT{s} (\d+) (.+)'), (f'shot-result{s}', rf'SHOT (\d+) result{s}'),
            (f'ack-result{s}', rf'SHOTACK (\d+) result{s}'),
            (gone, rf'DRIVE_GONE{s} (\d+) ([D-Z]:)'), (f'shot-{gone}', rf'SHOT (\d+) drive-gone{s}'),
            (f'ack-{gone}', rf'SHOTACK (\d+) drive-gone{s}')]


def leg_d_problem(result, hit, where):
    """Unplug to Del dispatch and to ANSWER2, on the host clock: the host
    receipt of each guest row is later than the row itself, and del_host_s is
    when the host asked QEMU to unplug, so receipt - del is an upper bound.
    The order must be possible: SHOT detach received, then device_del, QOM
    gone, F11, the acknowledgement received, DISPATCH, ANSWER2."""
    detach = result.get('detach') or {}
    first_id = 'bot' if stage.LEGS[result['leg']][0] == 'bot' else 'uas'
    if (not detach.get('done') or detach.get('id') != first_id
            or detach.get('shot_tick') != int(hit['shot-detach'][1])):
        return 'host unplug of the first disk not confirmed for this detach checkpoint'
    unplug, gone, f11 = detach.get('del_host_s'), detach.get('gone_host_s'), detach.get('f11_host_s')
    if unplug is None or gone is None or f11 is None:
        return 'host unplug or F11 time missing'
    shot = host_time(result, where['shot-detach'])
    ack = host_time(result, where['ack-detach'])
    dispatch = host_time(result, where['dispatch'])
    answer = host_time(result, where['answer2'])
    if None in (shot, ack, dispatch, answer):
        return 'host receipt times of the detach, DISPATCH or ANSWER2 missing'
    if not shot <= unplug <= gone <= f11 <= ack <= dispatch <= answer:
        return 'impossible host receipt order around the unplug'
    if dispatch - unplug > SECOND_MAX_S or answer - unplug > SECOND_MAX_S:
        return (f'unplug to Del dispatch {dispatch - unplug:.3f} s, to ANSWER2 {answer - unplug:.3f} s '
                f'(host receipts): over {SECOND_MAX_S} s')
    if hit['dispatch'][3].lower() != hit['target2'][3].lower():
        return 'Del went to a node that is not the second disk\'s own node (TARGET2)'
    return None


def race_problem(rows, hit):
    """(problem, keyed). keyed is True when a volume-removal broadcast for the BOT
    disk's own drive letter was received in the window; otherwise a PASS rests on
    an unkeyed DBT_DEVNODES_CHANGED and says so. Broadcasts attributable to the
    UAS stop or other device activity fail closed (race not reached)."""
    if not event(rows, r'DEVWATCH \d+ window=(?!0000000[01])[0-9A-F]{8}')[1]:
        return 'GUIEJ device-change watch window was not created: race not observable', False
    marks = []
    for name in ('before', 'ack', 'dispatch', 'preanswer', 'answer', 'result'):
        _, mark = event(rows, rf'DEVCHANGE (\d+) {name} n=(\d+) devnodes=(\d+) removecomplete=(\d+) any=(\d+)(?: .*|$)')
        if not mark:
            return f'device broadcast marker missing: {name}', False
        marks.append(tuple(int(x) for x in mark.groups()))
    events = [re.fullmatch(r'DBT (\d+) seq=(\d+) wp=([0-9A-F]{4,8}) type=([0-9A-F]{8}) '
                           r'mask=([0-9A-F]{8}) flags=([0-9A-F]{4})', r)
              for r in rows if r.startswith('DBT ')]
    if any(m is None for m in events) or [int(m[2]) for m in events] != list(range(1, len(events) + 1)):
        return 'device broadcast ledger is missing or out of sequence', False
    ledger = [(int(m[1]), *(int(x, 16) for x in m.groups()[2:])) for m in events]
    for tick, n, nodes, removals, any_count in marks:
        prefix = ledger[:any_count]
        if (len(prefix) != any_count or any(e[0] > tick for e in prefix)
                or any(e[0] < tick for e in ledger[any_count:])
                or nodes != sum(e[1] == 7 for e in prefix)
                or removals != sum(e[1] == 0x8004 for e in prefix) or n != nodes + removals):
            return 'device broadcast counts or times disagree with the ledger', False
    if any(a[4] > b[4] for a, b in zip(marks, marks[1:])):
        return 'device broadcast counts go backwards', False
    before, ack, _, preanswer, _, _ = (mark[4] for mark in marks)
    bot_bit = 1 << (ord(hit['mounted'][1][0]) - ord('A'))
    uas_bit = 1 << (ord(hit['mounted2'][1][0]) - ord('A'))

    def keyed(entries):
        return any(wp == 0x8004 and kind == 2 and mask == bot_bit and not (flags & 2)
                   for _, wp, kind, mask, flags in entries)

    def ambiguous(entries):
        return any(wp == 0x8000 or (wp == 0x8004 and
                   (kind != 2 or mask != bot_bit or mask & uas_bit or flags & 2))
                   for _, wp, kind, mask, flags in entries)

    early, tight = ledger[before:ack], ledger[ack:preanswer]
    if keyed(early) or (not ambiguous(early) and any(row[1] == 7 for row in early)):
        return 'eligible broadcast before the detach acknowledgement: race not reached', False
    if keyed(tight):
        return None, True
    if ambiguous(ledger[before:preanswer]):
        return 'unkeyed broadcast is ambiguous with UAS or other device activity before the second click', False
    if not any(row[1] == 7 for row in tight):
        return 'no eligible unplug broadcast between the detach acknowledgement and the second click', False
    return None, False


def main_window_before(rows, index):
    """The current verified Tree window and process at this journal position."""
    window = None
    for r in rows[:index]:
        m = re.fullmatch(r'WINDOW \d+ pid=(\d+) hwnd=([0-9A-F]{8}) class=RdcuTrMain .*', r)
        if m:
            window = (int(m[1]), m[2])
    return window


def stop_problem(rows, hit, where, suffix, letter, names, node_id):
    label, dlg, error = confirm_block(rows, suffix, letter, [n for n in names if n], node_id)
    if error:
        return error
    start_name = 'dispatch' if suffix else 'invoke'
    start, answer, summary = (int(hit[name][1]) for name in (start_name, f'answer{suffix}', f'confirm{suffix}'))
    if not start <= int(dlg[1]) <= min(answer, summary):
        return 'live confirmation capture tick is outside its invoke-to-answer stage'
    owner = main_window_before(rows, where[start_name])
    if not owner or dlg[3] != owner[1] or dlg[3] == '00000000':
        return f'confirmation dialog {dlg[2]} is not owned by the Tree window {owner[1] if owner else None}'
    if int(dlg[4]) != owner[0]:
        return f'confirmation PID {dlg[4]} differs from Tree PID {owner[0]}'
    images = [m for r in rows[:where[start_name]]
              if (m := re.fullmatch(r'TREE_IMAGE \d+ pid=(\d+) launched=\d+ path=.+ match=1', r))]
    if not images or int(images[-1][1]) != owner[0]:
        return 'current Tree PID has no matching verified image'
    problem = stop_result_problem(rows, suffix, where[f'result{suffix}'], hit[f'result{suffix}'][2], label)
    if problem:
        return problem
    if hit['gone' + suffix][2] != letter:
        return 'a different drive letter went away'
    drive = drive_reading(rows, suffix)
    if drive and (drive['letter'] != letter or not drive['gone']):
        return 'drive-map reading disagrees with the drive disappearance'
    return None


def stop_result_problem(rows, suffix, index, text, label):
    lines = block(rows, f'RESULT_LINE{suffix}', index)
    if lines is None:
        return 'result lines are not one contiguous numbered block right before RESULT'
    if ' '.join(' '.join(lines).split()) != ' '.join(text.split()):
        return 'RESULT does not match its RESULT_LINE block'
    if any(word in text.casefold() for word in REFUSALS):
        return f'the Tree refused: {text}'
    if not text.startswith(f'Windows has stopped {label}.'):
        return f'result does not name the confirmed device ({label}): {text}'
    return None


def descriptor_problem(rows, result):
    """Fresh, target-specific descriptor text between DESC_BEGIN and DESC_END:
    'Device descriptor', bcdUSB, this target's idVendor and idProduct (or its
    serial), from the USB instance the guest walked."""
    b = next(i for i, r in enumerate(rows) if r.startswith('DESC_BEGIN '))
    e = next(i for i, r in enumerate(rows) if r.startswith('DESC_END '))
    body = [m[1] for r in rows[b:e] if (m := re.fullmatch(r'DESCRIPTORS \d+ \d+ (.*)', r))]
    _, usb = event(rows, r'USBID \d+ 1 USB\\VID_([0-9A-Fa-f]{4})&PID_([0-9A-Fa-f]{4})\\(\S+)')
    text = '\n'.join(body)
    if not body or 'Device descriptor' not in text or 'bcdUSB' not in text:
        return 'no fresh descriptor output inside DESC_BEGIN/DESC_END'
    if not usb or not re.search(r'idVendor\s+0x' + usb[1], text, re.I):
        return 'descriptor output does not name the target device (idVendor)'
    if (not re.search(r'idProduct\s+0x' + usb[2], text, re.I)
            and (result.get('serial') or '#').casefold() not in text.casefold()):
        return 'descriptor output does not name the target product (idProduct or serial)'
    return None


CLI_REFUSAL = 'The device list changed; nothing was stopped'
CLI_STOPPED = 'Windows has stopped'
BSL = chr(92)


def cli_sanitize(raw):
    """A printable copy of the child's output (the raw bytes stay in the record)."""
    text = ''.join(chr(b) if 32 <= b < 127 or b in (9, 10, 13) else '?' for b in raw)
    return ' '.join(text.split())


def cli_blob(rows, n):
    """(info, error): the complete output of CLI run n, rebuilt from the
    journal's CLI_RAW offsets, equal in length to the exit record's bytes= and
    in SHA-256 to the guest's own hash of the file."""
    exits = [m for r in rows if (m := re.fullmatch(rf'CLI_EXIT{n} (\d+) pid=(\d+) code=(\d+) bytes=(\d+)', r))]
    if len(exits) != 1 or count(rows, rf'CLI_EXIT{n} .*') != 1:
        return None, f'CLI_EXIT{n} missing, malformed or repeated'
    hashes = [m for r in rows if (m := re.fullmatch(rf'CLI_HASH{n} (\d+) ([0-9a-f]{{64}}) (.+)', r))]
    if len(hashes) != 1 or count(rows, rf'CLI_HASH{n} .*') != 1:
        return None, f'CLI_HASH{n} missing, malformed or repeated'
    chunks, position = [], 0
    for r in rows:
        if not r.startswith(f'CLI_RAW{n} '):
            continue
        m = re.fullmatch(rf'CLI_RAW{n} (\d+) offset=(\d+) ((?:[0-9a-f]{{2}})+)', r)
        if not m or int(m[2]) != position:
            return None, f'CLI_RAW{n} record malformed or not contiguous at offset {position}'
        data = bytes.fromhex(m[3])
        chunks.append(data)
        position += len(data)
    raw = b''.join(chunks)
    if len(raw) != int(exits[0][4]):
        return None, f'CLI output {len(raw)} bytes rebuilt, the exit record says bytes={exits[0][4]}'
    if hashlib.sha256(raw).hexdigest() != hashes[0][2]:
        return None, 'CLI output rebuilt from CLI_RAW differs from the guest\'s hash of the file'
    if hashes[0][3].replace(BSL, '/').casefold() != f'c:/e0/cli{n}.txt':
        return None, f'CLI output hash names {hashes[0][3]}'
    return dict(pid=int(exits[0][2]), code=int(exits[0][3]), bytes=len(raw), raw=raw,
                sha256=hashes[0][2], text=cli_sanitize(raw)), None


def record_cli_outputs(result):
    """Keep each CLI run's raw output (base64, hashed) and its sanitized copy
    separately in result.json. The verdict independently rebuilds them."""
    if result.get('leg') not in (*stage.LATER, *stage.DISK_CLI):
        return
    rows = rows_of(result)
    out = {}
    for n in ('1', '2'):
        info, error = cli_blob(rows, n)
        if info:
            out[n] = dict(pid=info['pid'], code=info['code'], bytes=info['bytes'], sha256=info['sha256'],
                          raw_base64=base64.b64encode(info['raw']).decode('ascii'), sanitized=info['text'])
        elif any(r.startswith(f'CLI_BEGIN{n} ') for r in rows):
            out[n] = dict(error=error)
    result['cli_outputs'] = out


def cli_timeout_problem(rows):
    """Use the child PID and complete live polls to distinguish a silent hang."""
    stop, error = event(rows, r'ERROR (\d+) phase=cli-no-exit rc=96 .*')
    if error is None:
        return None
    begin, launch = event(rows, r'CLI_BEGIN1 (\d+) pid=(\d+) .*')
    if launch is None:
        return None
    pid = launch[2]
    polls = [re.fullmatch(rf'CLI_POLL1 (\d+) pid={pid} sample=(\d+) final=([01]) '
                          r'wait=00000102 windows=(\d+) dialogs=(\d+) complete=([01])', row)
             for row in rows[begin + 1:stop] if row.startswith('CLI_POLL1 ')]
    term, termination = event(rows, rf'CLI_TERMINATE1 (\d+) pid={pid} wait=00000102 '
                             r'waitError=0 ok=([01]) error=(\d+)')
    if (len(polls) < 2 or not all(polls) or termination is None or not begin < term < stop
            or not int(launch[1]) <= int(polls[0][1]) < int(polls[-1][1]) <= int(termination[1])
            or int(termination[1]) - int(launch[1]) < 60000
            or any(r.startswith('CLI_ANSWER1 ') for r in rows)
            or any(int(p[2]) != i or p[3] != str(int(i == len(polls))) or p[5] != '0' or p[6] != '1'
                   for i, p in enumerate(polls, 1))):
        return None
    ticks = [int(launch[1]), *(int(p[1]) for p in polls), int(termination[1])]
    if any(not 0 <= b - a <= 6000 for a, b in zip(ticks, ticks[1:])):
        return None
    return (f'CLI child hung without a dialog ({len(polls)} complete window polls, wait timed out, '
            f'TerminateProcess ok={termination[2]} error={termination[3]})')


def cli_modal_problem(rows):
    """E4: the product's own redirect fallback (a message box) or any other
    dialog of the CLI process is never the confirmation; its text is evidence."""
    for kind in ('FALLBACK', 'UNEXPECTED'):
        for n in ('1', '2'):
            i, hit = event(rows, rf'CLI_{kind}{n} (\d+) pid=(\d+) hwnd=([0-9A-F]{{8}}) title=(.*)')
            if hit:
                lines = [m[1] for r in rows if (m := re.fullmatch(rf'CLI_{kind}_LINE{n} \d+ \d+ ?(.*)', r))]
                what = ('the product showed its output-redirection fallback message box (stdout was not a file '
                        'on this 98 SE)' if kind == 'FALLBACK' else 'an unexpected dialog appeared')
                return (f'RDCUTR32 /eject {n}: {what}; box "{hit[4]}" text {" ".join(lines)!r} recorded as '
                        'separate evidence, not taken as the confirmation')
    return None


def cli_remount_binding(result, rows, leg):
    pins, error = pins_for(leg, result)
    if error:
        return error
    want, every = pins
    live, active, problem = phase_bindings(rows)
    if problem:
        return problem
    paths = {path for path, _, _ in active}
    ahash = {}
    for row in rows:
        m = HASHROW.fullmatch(row)
        if not m or m[1] != 'AHASH':
            continue
        path = m[3].lower()
        name = path.rsplit(BSL, 1)[-1]
        if path not in paths:
            return f'AHASH receipt of {path} has no matching ACTIVE source in this phase'
        if name in every and m[2] != every[name]:
            return f'{name} AHASH differs from the pin'
        if path in ahash and ahash[path] != m[2]:
            return f'conflicting AHASH receipts for {path}'
        ahash[path] = m[2]
    return chain_binding(rows, ['s1'], live, active, ahash, want)


def cli_plug_problem(result, leg):
    plug = result['plug']
    if plug.get('order') != ['s1', *stage.LATER[leg]]:
        return 'post-replug order must be S1, S2, S3'
    topology = plug.get('topology')
    if not isinstance(topology, list) or len(topology) != len(stage.E_PORT):
        return 'post-replug topology receipt missing or incomplete'
    for disk, (port, speed) in stage.E_PORT.items():
        receipts = [r for r in topology if isinstance(r, dict) and r.get('disk') == disk]
        if (len(receipts) != 1 or receipts[0].get('ok') is not True
                or not stage.usb_port_matches(receipts[0].get('line'), disk, port, speed)):
            return f'post-replug topology for {disk} did not show port {port} at {speed} Mb/s'
    return None


def cli_run_problem(rows, hit, where, n, letter, node_id, names, tree):
    """One /eject run bound to its own transaction: CLI_BEGIN<n> (its process
    and command), the confirmation record of that process, its answer, the
    complete output and its exit. Returns (info, error)."""
    begin = hit[f'cli{n}']
    pid = int(begin[2])
    if begin[3].lower() != node_id.lower():
        return None, f'/eject {n} names {begin[3]}, not {node_id}'
    if begin[4].replace(BSL, '/').casefold() != f'"{tree}" /eject "id={node_id}"'.replace(BSL, '/').casefold():
        return None, f'/eject {n} command line is not the launched RDCUTR32 /eject of this instance'
    label, dlg, error = confirm_block(rows, str(n), letter, names, node_id)
    if error:
        return None, f'/eject {n} confirmation: {error}'
    if int(dlg[4]) != pid:
        return None, f'/eject {n} confirmation belongs to process {dlg[4]}, not the launched {pid}'
    answers = [m for r in rows if (m := re.fullmatch(rf'CLI_ANSWER{n} (\d+) pid=(\d+) hwnd=([0-9A-F]{{8}})', r))]
    if len(answers) != 1 or count(rows, rf'CLI_ANSWER{n} .*') != 1:
        return None, f'/eject {n} answer record missing or repeated'
    answer = answers[0]
    if int(answer[2]) != pid or answer[3] != dlg[2]:
        return None, f'/eject {n} answer is not for the confirmation of the launched process'
    if not int(begin[1]) <= int(dlg[1]) <= int(answer[1]):
        return None, f'/eject {n} confirmation capture tick is outside begin-to-answer'
    info, error = cli_blob(rows, str(n))
    if error:
        return None, f'/eject {n}: {error}'
    if info['pid'] != pid:
        return None, f'/eject {n} exit record is for process {info["pid"]}, not {pid}'
    info['label'] = label
    return info, None


def evaluate_disk_cli(result):
    rows = rows_of(result)
    if problem := cli_modal_problem(rows):
        return 'FAIL', problem
    leg = result['leg']
    disk, _, _, _, _, _ = stage.LEGS[leg]
    serial = stage.SERIAL[disk]
    ident = rf'leg={re.escape(leg)} run={re.escape(result["run_id"])}'
    stages = [
        ('attach', rf'ATTACH gui {ident} transport={disk} serial={serial}'),
        ('mounted', r'MOUNTED ([D-Z]:)'), ('tree', r'TREE_PATH (.+)'), ('helper', r'HELPER'),
        ('begin', rf'BEGIN (\d+) {ident} target=disk ([D-Z]:) disk-cli unheld transport={disk} serial={serial}'),
        ('bind', r'DISK_BIND (\d+) .+'),
        ('image', r'IMAGE (\d+) [0-9a-f]{64} .+'),
        ('cli1', r'CLI_BEGIN1 (\d+) pid=(\d+) id=(\S+) cmd=(.+)'),
        ('confirm1', r'CONFIRM1 (\d+) .+'),
        ('answer1', r'CLI_ANSWER1 (\d+) pid=\d+ hwnd=[0-9A-F]{8}'),
        ('hash1', r'CLI_HASH1 (\d+) .+'),
        ('exit1', r'CLI_EXIT1 (\d+) pid=\d+ code=\d+ bytes=\d+'),
        ('gone1', r'CLI_GONE1 (\d+) ([D-Z]:) gone=([01])'),
        ('map1', r'DRIVE_MAP1 (\d+) .+'),
        ('return', r'RETURN (\d+) 0'),
    ]
    hit, where, problem = walk(rows, stages)
    if problem:
        return 'FAIL', problem
    for tag in ('ATTACH', 'MOUNTED', 'TREE_PATH', 'IMAGE', 'CLI_BEGIN1', 'CLI_GONE1', 'DRIVE_MAP1'):
        if count(rows, rf'{tag} .*') != 1:
            return 'FAIL', f'{tag} receipt missing or repeated'
    before = rows[:where['cli1']]
    letter = hit['mounted'][1]
    binding, problem = disk_binding(before, letter, disk)
    if problem or letter != hit['begin'][2]:
        return 'FAIL', problem or 'mounted letter does not match GUIEJ begin'
    if any(not where['answer1'] < i < where['hash1'] for i, r in enumerate(rows) if r.startswith('CLI_RAW1 ')):
        return 'FAIL', 'CLI output records fall outside the answered transaction'
    info, problem = cli_run_problem(rows, hit, where, 1, letter, binding['disk'],
                                    [result['model'], serial], hit['tree'][1])
    if problem:
        return 'FAIL', problem
    if problem := disk_members_problem(rows, '1', binding):
        return 'FAIL', problem
    if info['code'] != 0 or not info['text'].startswith(f'{CLI_STOPPED} {info["label"]}.'):
        return 'FAIL', f'CLI exit {info["code"]}, output: {info["text"] or "(empty)"}'
    drive = drive_reading(rows, '1')
    if hit['gone1'].groups()[1:] != (letter, '1') or not drive or drive['letter'] != letter or not drive['gone']:
        return 'FAIL', f'{letter} disappearance was not verified after /eject'
    tree = {}
    for i, r in enumerate(rows):
        if not r.startswith('CLI_TREE1 '):
            continue
        m = re.fullmatch(r'CLI_TREE1 (\d+) cr=([0-9A-F]{8}) id=(\S+)', r)
        if (not m or m[3] in tree or not where['map1'] < i < where['return']
                or not int(hit['map1'][1]) <= int(m[1]) <= int(hit['return'][1])):
            return 'FAIL', 'malformed, repeated or out-of-order post-eject device tree receipt'
        tree[m[3]] = m[2]
    _, subtree = chain_ids(before, 1)
    if tree.keys() != subtree.keys() or any(code != '0000000D' for code in tree.values()):
        return 'FAIL', 'post-eject device tree does not prove the owning USB node and its disk chain went away'
    return 'PASS', ('RDCUTR32 /eject routed the ESDI disk instance to its USB owner and stopped it. '
                    'See cli_outputs.1 and disk_node.binding, confirmation, drive_map and device_tree_after.')


def evaluate_cli(result):
    """Leg E: the setup stop is bound to S1 (its letter, instance, process,
    confirmation, complete output, exit); S1 is replugged with S2, S3 beside
    the UAS disk that stayed mounted; letters are compared directly; the
    second /eject runs only after S1's letter moved. See the round-7 report
    for what the verdict can and cannot say about shake3's exit 1."""
    rows = rows_of(result)
    leg, run_id = result['leg'], result['run_id']
    s1, s2, s3 = (stage.SERIAL[d] for d in ('s1', *stage.LATER[leg]))
    ident = rf'leg={re.escape(leg)} run={re.escape(run_id)}'
    stages = [('attach', rf'ATTACH gui {ident} transport=s1 serial={s1}'), ('mounted', r'MOUNTED ([D-Z]:)'),
              ('tree', r'TREE_PATH (.+)'), ('helper', r'HELPER'),
              ('begin', rf'BEGIN (\d+) {ident} cli ([D-Z]:) transport=bot serial={s1} serial2={s2} serial3={s3}'),
              ('initial', r'CLI_INITIAL (\d+) S1=([D-Z]:) UAS=([D-Z]:)'),
              ('cli1', r'CLI_BEGIN1 (\d+) pid=(\d+) id=(\S+) cmd=(.+)'),
              ('dlg1', r'CONFIRMDLG1 (\d+) hwnd=([0-9A-F]{8}) owner=([0-9A-F]{8}) pid=(\d+) id=(\S+)'),
              ('answer1', r'CLI_ANSWER1 (\d+) pid=(\d+) hwnd=([0-9A-F]{8})'),
              ('exit1', r'CLI_EXIT1 (\d+) pid=(\d+) code=(\d+) bytes=(\d+)'),
              ('gone1', r'CLI_GONE1 (\d+) ([D-Z]:) gone=([01])'),
              ('shot-unplug-s1', r'SHOT (\d+) unplug-s1'), ('ack-unplug', r'SHOTACK (\d+) unplug-s1'),
              ('shot-plug-all', r'SHOT (\d+) plug-all'), ('ack-plug', r'SHOTACK (\d+) plug-all'),
              ('re1', r'REMOUNT (\d+) S1 ([D-Z]):'), ('re2', r'REMOUNT (\d+) S2 ([D-Z]):'),
              ('re3', r'REMOUNT (\d+) S3 ([D-Z]):'), ('re4', r'REMOUNT (\d+) UAS ([D-Z]):'),
              ('usb2', r'USBID (\d+) 1 (\S+)'),
              ('letters', r'LETTERS (\d+) first=([D-Z]:) now=([D-Z]:) changed=([01])')]
    hit, where, error = walk(rows, stages)
    if error:
        return 'FAIL', error
    letter, tree = hit['mounted'][1], hit['tree'][1]
    first_usb, _ = chain_ids(rows, 1, 0)
    if hit['begin'][2] != letter or hit['initial'][2] != letter or not first_usb:
        return 'FAIL', 'the first /eject does not name S1\'s mounted letter or instance'
    uas_letter = hit['initial'][3]
    problem = shots_problem(result, hit, ['unplug-s1', 'plug-all'])
    if problem:
        return 'FAIL', problem
    for key, n in (('unplug', 'shot-unplug-s1'), ('plug', 'shot-plug-all')):
        rec = result.get(key) or {}
        if not rec.get('done') or rec.get('shot_tick') != int(hit[n][1]):
            return 'FAIL', f'host {key} of the disks not confirmed for its checkpoint'
    problem = cli_plug_problem(result, leg)
    if problem:
        return 'FAIL', problem
    names = [stage.MODEL, s1]
    setup, error = cli_run_problem(rows, hit, where, 1, letter, first_usb, names, tree)
    if error:
        return 'FAIL', 'setup stop of S1 failed: ' + error
    if hit['gone1'][2] != letter:
        return 'FAIL', f'setup stop: CLI_GONE1 names {hit["gone1"][2]}, not S1\'s letter {letter}'
    if (setup['code'] != 0 or not setup['text'].startswith(CLI_STOPPED) or hit['gone1'][3] != '1'
            or any(w in setup['text'].casefold() for w in REFUSALS)):
        return 'FAIL', (f'setup stop of S1 failed (exit {setup["code"]}: {setup["text"]!r}, '
                        f'letter gone={hit["gone1"][3]})')
    # The tags and the UAS disk: distinct letters, the UAS disk where it was.
    tag_letters = [hit[k][2] + ':' for k in ('re1', 're2', 're3', 're4')]
    if len(set(tag_letters)) != 4 or tag_letters[3] != uas_letter:
        return 'FAIL', f'remount tags S1/S2/S3/UAS are not four distinct letters with the UAS disk unmoved: {tag_letters}'
    new = tag_letters[0]
    first, now, changed = hit['letters'][2], hit['letters'][3], hit['letters'][4]
    if first != letter or now != new or changed != str(int(first != now)):
        return 'FAIL', f'LETTERS record disagrees with the letters seen (first {first} vs {letter}, now {now} vs {new})'
    # The post-remount scan, joined through its own ancestry to the hashed controller.
    after = rows[where['re4'] + 1:where['letters']]
    second_usb = hit['usb2'][2]
    if second_usb.rsplit(BSL, 1)[-1].upper() != s1.upper():
        return 'FAIL', f'post-remount instance {second_usb} does not carry S1\'s serial'
    problem = cli_remount_binding(result, after, leg)
    if problem:
        return 'FAIL', 'post-remount S1 ' + problem
    if first == now:
        if any(r.startswith(('CLI_BEGIN2 ', 'CLI_EXIT2 ', 'CLI_ANSWER2 ')) for r in rows):
            return 'FAIL', f'a second /eject ran although S1 kept its letter {now}'
        return 'SCENARIO-NOT-REACHED', (f'S1 kept its letter {now} after the replug (setup stop, remount and '
                                        'post-remount scan are valid); no second /eject was run')
    stages2 = [('cli2', r'CLI_BEGIN2 (\d+) pid=(\d+) id=(\S+) cmd=(.+)'),
               ('dlg2', r'CONFIRMDLG2 (\d+) hwnd=([0-9A-F]{8}) owner=([0-9A-F]{8}) pid=(\d+) id=(\S+)'),
               ('answer2', r'CLI_ANSWER2 (\d+) pid=(\d+) hwnd=([0-9A-F]{8})'),
               ('exit2', r'CLI_EXIT2 (\d+) pid=(\d+) code=(\d+) bytes=(\d+)'),
               ('gone2', r'CLI_GONE2 (\d+) ([D-Z]:) gone=([01])'), ('return', r'RETURN (\d+) 0')]
    hit2, where2, error = walk(rows[where['letters'] + 1:], stages2)
    if error:
        return 'FAIL', 'second /eject: ' + error
    hit.update(hit2)
    where.update({k: v + where['letters'] + 1 for k, v in where2.items()})
    second, error = cli_run_problem(rows, hit, where, 2, now, second_usb, names, tree)
    if error:
        return 'FAIL', f'second /eject evidence missing or unbound: {error}'
    if hit['gone2'][2] != now:
        return 'FAIL', f'CLI_GONE2 names {hit["gone2"][2]}, not S1\'s new letter {now}'
    code, text, gone = second['code'], second['text'], hit['gone2'][3] == '1'
    quoted = f'exit {code}, output {text!r}, drive {now} gone={int(gone)}'
    scope = ('The historical shake3 98 SE exit 1 kept only its code, in a longer run with a restart; this '
             'leg can only support or fail to support that cause, never prove it.')
    if not text:
        return 'FAIL', f'RDCUTR32 /eject of S1 at {now} left no output text ({quoted}): evidence missing'
    if code == 1 and text.startswith(CLI_REFUSAL):
        return 'FAIL', (f'refusal reproduced on the candidate in the shake3-like sequence (product finding): '
                        f'{quoted}; "device list changed" refusal: yes. {scope}')
    if code == 0 and text.startswith(CLI_STOPPED) and gone and second['label'] and f'{CLI_STOPPED} {second["label"]}.' in text:
        return 'PASS', (f'refusal not reproduced in the shake3-like sequence (UAS mounted, S1 at 5000 Mb/s on port '
                        f'1.1, S2/S3 arriving with S1, /eject once their letters appeared): S1 moved {now} '
                        f'from {first} and {quoted}. {scope}')
    return 'FAIL', (f'RDCUTR32 /eject of S1 after its letter moved to {now}: another result, {quoted}; '
                    f'"device list changed" refusal: no. {scope}')


def episode_classification(episode):
    if episode.get('modal_screens') == 2:
        return 'MODAL-ERROR'
    return 'FREEZE' if freeze(episode) else 'UNKNOWN'


SCRIPT_ERROR = re.compile(r"Microsoft\s+VBScript|Object\s+doesn['\u2019]t\s+support|\.vbs\s*\(",
                          re.IGNORECASE)


def guest_script_error(records):
    """Return the journal line or lines containing a WScript/cscript error marker."""
    journal = '\n'.join(records)
    match = SCRIPT_ERROR.search(journal)
    if match:
        first = journal.rfind('\n', 0, match.start()) + 1
        last = journal.find('\n', match.end())
        return journal[first:last if last != -1 else None].strip()
    return None


def evaluate(result):
    install_issue = None
    if 'install' in result:
        install_issue = install_problem(result['install'])
        if not install_issue and result.get('install_shutdown'):
            install_issue = 'RIG: installer completed; guest did not power off'
    upgrade_failure = result.get('upgrade_failure') if result.get('leg') in stage.UPGRADE else None
    gate = None
    if install_issue:
        gate = 'RIG', install_issue
    elif upgrade_failure:
        gate = 'FAIL', upgrade_failure
    ledger = result.get('stall_forensics')
    episodes = ledger.get('episodes') if isinstance(ledger, dict) else None
    if gate and not (isinstance(episodes, list) and episodes):
        return gate
    rig_problems = []
    if result.get('gui_wizard_problem'):
        rig_problems.append('GUI hardware wizard: ' + result['gui_wizard_problem'])
    if result.get('gui_shutdown_problem'):
        rig_problems.append(result['gui_shutdown_problem'])
    script_error = result.get('guest_script_error') or guest_script_error(result.get('helper_records') or [])
    if script_error:
        rig_problems.append('guest script: ' + script_error)
    if result.get('topology_ok') is False:
        rig_problems.append(TOPOLOGY_PROBLEM)
        if result.get('error'):
            rig_problems.append(result['error'])
    rig_problem = ' | '.join(rig_problems)
    liveness = result.get('heartbeat_liveness_ok')
    if not isinstance(episodes, list) or (not episodes and not isinstance(liveness, bool)):
        return ('RIG', 'RIG: ' + rig_problem) if rig_problem else ('FAIL', 'no stall ledger')
    if episodes:
        if not all(isinstance(e, dict) for e in episodes):
            return 'FAIL', 'invalid stall episode'
        # The ledger covers both GUI boots. The boot tag identifies the
        # evidence file and does not change how the episode is judged.
        status = 'STALL-RECOVERED' if all(e.get('recovered') is True for e in episodes) else 'FAIL'
        details = []
        if not isinstance(liveness, bool):
            status = 'FAIL'
            details.append('heartbeat liveness receipt missing')
        if any(e.get('classification', 'UNKNOWN') != episode_classification(e) for e in episodes):
            status = 'FAIL'   # a stall classification must follow from its own samples
        for number, episode in enumerate(episodes, 1):
            recovery = (f'recovered {episode.get("recovered_after_s")} s after detection'
                        if episode.get('recovered') is True else 'unrecovered')
            paths = ', '.join(episode.get('forensics') or ())
            classification = episode_classification(episode)
            claimed = episode.get('classification', 'UNKNOWN')
            if claimed != classification:
                details.append(f'episode {number} classification receipt {claimed} disagrees with samples')
            details.append(f'{episode.get("boot", "gui")} episode {number} '
                           f'{classification} at {episode.get("detected_host_s")} s, '
                           f'duration {episode.get("duration_s")} s, last marker {episode.get("step")!r}, '
                           f'{recovery} ({paths})')
        workload, reason = evaluate_rest(result, check_liveness=False)
        if workload != 'PASS':
            details.append(f'workload {workload}: {reason}')
        problems = [gate[1]] if gate else []
        if rig_problem:
            problems.append('RIG: ' + rig_problem)
        if problems:
            if status == 'FAIL':
                return 'FAIL', 'stall ledger FAIL: ' + ' | '.join([*details, *problems])
            problems.append(f'stall ledger {status}: ' + ' | '.join(details))
            return (gate[0] if gate else 'RIG'), ' | '.join(problems)
        return status, ' | '.join(details)
    if rig_problem:
        return 'RIG', 'RIG: ' + rig_problem
    if not liveness:
        workload, reason = evaluate_rest(result, check_liveness=False)
        return 'FAIL', 'heartbeat liveness failed' + (f' | workload {workload}: {reason}' if workload != 'PASS' else '')
    status, reason = evaluate_rest(result)
    if status == 'RIG':
        return status, reason
    hold, detail = hold_status(result)
    if hold == 'NOT-HELD':
        return 'NOT-HELD', f'{detail}; unheld reading: {status}: {reason}'
    if hold == 'HELD' and status == 'PASS':
        return status, f'{reason}; {detail}'
    return status, reason
