"""The checks of a reading of the connection manager rdcucm.sys on usb4-emu's
Thunderbolt host model (README.md; design record 0025, section 9, stage 5;
the legs L1 to L6 of task 2.12), read on the host from what the guest and
the emulator wrote. Pure: no guest, no file. Python 3, standard library only.

  checks(leg, ring_text, serial_text, events) -> [[name, ok, detail], ...]
  verdict(cs) -> ('PASS' | 'FAIL' | 'INCOMPLETE' | 'RIG', [names not passed])

What is read, and where it comes from in the driver's source:

* The driver's log ring, as the qemu flavour mirrors it to the emulator's
  debug console (port 0xE9; src/wdm/cm/rdcu_cm_log.c, CmLogEmit and
  cmLogLine, at the thread's pass and at the stop, once RdcUsbCmLogDebugView
  is 1). A record is "label=XXXXXXXX" and a line end (XhciLogAppend in
  rdc-usb-core, src/xhci/xhci_log.c); the labels are the ones CmLogNote is
  called with: cm.start, cm.plat.facts and cm.cfg.ids (rdcu_cm_nhi.c,
  cmNhiStart and the configuration read; RdcuPlatFacts of
  src/wdm/rdcuplat.h: the answer in bits 0 to 7, the path's form in 8 to
  15, the selector in 16 to 31; cm.cfg.ids the device id in the high word
  and the vendor id in the low one, as the controller's configuration space
  holds them), cm.bind and cm.driver-ready (the start's outcome on the
  firmware connection manager's route), cm.failed and cm.inert, cm.chain.start
  (rdcu_cm_reenum.c, CmRegChainNote, written when a child filter's start
  completed with success), cm.chain.attach and cm.chain.bind
  (rdcu_cm_reenum.c, rdcu_cm_nhi.c) and the address records of level 4
  (CmLogNoteAddress: cm.chain.attach.pdo, cm.chain.id.pdo, cm.kept.pdo). The
  ring's own flush records (flush.dropped, flush.truncated; XhciLogFlushBegin)
  say whether the capture lost anything.
  cm.nhi.vendor and cm.nhi.device are NOT used: on 98 SE and ME the role is
  chosen with no ids read (cmAddDevice, rdcu_cm_entry.c), so they are zero.
* The guest's COM1: "CM <tag> BEGIN" and "CM <tag> END" around each step of
  guest/CMLEG.CMD and guest/CMLEG9.BAT, "CM TREE-BEGIN <tag>" to "CM
  TREE-END <tag>" around RDCUDEV's device tree with its "CM TREE <tag>
  errorlevel <n>", and "CM INST <step> errorlevel <n>" for each install step.
* The host's own record of what it did to the emulator (events).

Each check is True, False, or None where the reading has nothing to judge
(a step not reached, a log not sent, a capture that lost records, a tree
that was not read whole); a verdict counts None as not passed and names the
leg INCOMPLETE where nothing is False. An absence (no cm.failed, no kept
child, no filter on 98) is judged only on a capture that lost nothing.
"""

import re
import struct

# The answers of RdcuPlatFacts for the two kernels (src/wdm/rdcuplat.h, and
# design record 0025, section 3: the answer 2 (NT) or 1 (VMM), the path's
# form 2 (\REGISTRY\...) or 1 (System\CurrentControlSet\...), the selector
# 0x0008 or 0x0028).
FACTS_NT = 0x00080202
FACTS_VMM = 0x00280101

# usb4-emu's Alpine Ridge host (tb3ar): the NHI is 8086:15BF; the NVMe drive
# of the enclosure model is QEMU's nvme, 1B36:0010.
NHI_VENDOR = 0x8086
NHI_DEVICE = 0x15BF
NHI_CFG_IDS = (NHI_DEVICE << 16) | NHI_VENDOR
NHI_ID = 'PCI\\VEN_8086&DEV_15BF'
NVME_ID = 'PCI\\VEN_1B36&DEV_0010'

# The emulator's ASM4242 host (usb4-emu host-model=asm4242): the NHI is
# 1B21:2425 (rdc-usb-core cm_vals.c), its switch and tunnel ports 1B21:2423.
# The enclosure model (usb4-device device-model=asm2464) is the ASMedia
# ASM2464's own switch (1B21:2463, two levels) with the emulator's NVMe
# (1B36:0010) behind it.
ASM_NHI_VENDOR = 0x1B21
ASM_NHI_DEVICE = 0x2425
ASM_CFG_IDS = (ASM_NHI_DEVICE << 16) | ASM_NHI_VENDOR
ASM_NHI_ID = 'PCI\\VEN_1B21&DEV_2425'
ASM_BRIDGE_ID = 'PCI\\VEN_1B21&DEV_2463'
ASM_NVME_ID = 'PCI\\VEN_1B36&DEV_0010'

# rdc-usb-core cm_vals.h: the profile the ASM4242 NHI chooses (the USB4
# software CM; the firmware-CM routes of the other legs are profiles 1 to 4).
PROFILE_USB4 = 5

# rdc-usb-core tbt_brnum.h: the outcomes of the 9x worker's three stages.
BRNUM_DONE = 1          # the chain numbered
BRNUM_INCONSISTENT = 9
BRNUM_REOPENED = 12     # a stopped chain's windows and lines set up again
BRWIN_DONE = 1          # every bridge's window written
BRWIN_NO_ROOM = 3
BRWIN_ACTIVE = 4
BRWIN_ACCESS = 5
BRIRQ_DONE = 1          # every eligible interrupt line written

# The address records: written at log level 4 alone (CmLogNoteAddress).
ADDRESS_LABELS = ('cm.chain.attach.pdo', 'cm.chain.id.pdo', 'cm.kept.pdo')

# The legs. os: launch-q35.ps1's -Os; family: 'nt' or '9x'; layout: the
# guest's keyboard (qmp.py's dtype for the NT guests); watch: screens.py's
# mode; plug: the enclosure is plugged after the desktop; unplug: and pulled
# again; verbosity: the log level the reading asks for (level 4 shows the
# address records, so a missing cm.kept.pdo means something once an address
# record of another kind is seen); letters: the order the medium's drive
# letter is tried in (the q35 bases that run on the piix IDE controller have
# a CD-ROM drive ahead of the medium). The bridge requirements' gate
# (CmReadBreqGate, NT 5.x) and the IRQ gate leave no record of their own at
# this topology (no cm.breq.* record on XP in the smoke reading of the
# stage's base), so they are not judged: the only trace of them is that the
# filter role started.
LEGS = {
    'L1': dict(name='XP SP3 x86', os='xp', family='nt', layout='dvorak', watch='xp',
               facts=FACTS_NT, plug=True, unplug=False, verbosity=2, letters=['E', 'D'], nvme='nvment'),
    'L2': dict(name='7 SP1 x86', os='w7x86', family='nt', layout='dvorak', watch='nt6',
               facts=FACTS_NT, plug=True, unplug=True, verbosity=4, letters=['D', 'E'], nvme='nvment'),
    'L3': dict(name='98 SE', os='w98se', family='9x', layout='qwerty', watch='9x',
               facts=FACTS_VMM, plug=False, unplug=False, verbosity=2, letters=['D', 'E']),
    'L4': dict(name='ME', os='me', family='9x', layout='qwerty', watch='9x',
               facts=FACTS_VMM, plug=False, unplug=False, verbosity=2, letters=['E', 'D']),
    'L5': dict(name='2000 SP4 x86', os='w2k', family='nt', layout='dvorak', watch='xp',
               facts=FACTS_NT, plug=True, unplug=False, verbosity=2, letters=['E', 'D'], nvme='nvment'),
    # The other 32-bit q35 bases (E:\xhci98-vm\q35-bases, their README.txt): as L2, the drive plugged and
    # pulled, each with its own way to an elevated prompt (run_cm.py's run_box): Vista's consent is
    # Continue (alt-c); 8 and 8.1 take the Win+X menu's Command Prompt (Admin), 10 the Run box with
    # Ctrl+Shift+Enter. Level 2 on 8, 8.1 and 10: the kept child is 8.1's (cm.kept.pdo), so L2's
    # no-kept-child check is not theirs.
    'L7': dict(name='Vista SP2 x86', os='vx86', family='nt', layout='dvorak', watch='nt6', consent='alt-c', fnh=True,
               facts=FACTS_NT, plug=True, unplug=True, verbosity=4, letters=['D', 'E'], nvme='nvment'),
    'L8': dict(name='8 x86', os='w8x86', family='nt', layout='qwerty', watch='nt6', elevate='winx',
               facts=FACTS_NT, plug=True, unplug=True, verbosity=2, letters=['D', 'E'], nvme='inbox'),
    'L9': dict(name='8.1 x86', os='w81x86', family='nt', layout='qwerty', watch='nt6', elevate='winx',
               facts=FACTS_NT, plug=True, unplug=True, verbosity=2, letters=['D', 'E'], nvme='inbox'),
    'L10': dict(name='10 x86', os='w10x86', family='nt', layout='qwerty', watch='nt6', elevate='winx',
                facts=FACTS_NT, plug=True, unplug=True, verbosity=2, letters=['D', 'E'], nvme='inbox'),
    # The 64-bit q35 bases with test signing on: the signed package's qemu flavour (nt-x64\cm, rdcutest.cer
    # trusted by the leg), the INFs as signed (the log's two values set under Services\RdcUsb instead).
    # 7 x64 takes no NVMe step (NVMENT's x64 driver is signed with its author's test certificate).
    'L11': dict(name='7 SP1 x64', os='w7x64', family='nt', layout='dvorak', watch='nt6', arch='amd64',
                facts=FACTS_NT, plug=True, unplug=True, verbosity=4, letters=['D', 'E']),
    'L12': dict(name='10 x64', os='w10x64', family='nt', layout='qwerty', watch='nt6', elevate='winx',
                arch='amd64', facts=FACTS_NT, plug=True, unplug=True, verbosity=2, letters=['D', 'E'],
                nvme='inbox'),
    # The USB4 software-CM legs (issues 17, 18 and 19): the ASM4242 host,
    # the ASM2464 enclosure (its own two-level switch, a bridge chain) hot-
    # added behind the tunnel port after the desktop and re-plugged after a
    # pull, the chain numbered, windowed and given interrupt lines by the
    # 9x worker (tbt_brnum.c; rdcu_cm_cfgwk.c), and on 2000's Standard PC
    # HAL the function's interrupt added by the child filter (rdcu_cm_irq.c,
    # cm_filt.c). No NVMe step: this project ships no NVMe driver, so the
    # PCI side alone is judged (README.md).
    'x17chain': dict(name='98 SE', os='w98se', family='9x', layout='qwerty', watch='9x',
                     route='u4', usb4='asm4242', enc='orico', facts=FACTS_VMM,
                     cfg_ids=ASM_CFG_IDS, plug=True, replug=True, unplug=False,
                     verbosity=2, letters=['D', 'E']),
    'x17w2k': dict(name='2000 SP4 x86', os='w2k', family='nt', layout='dvorak', watch='xp',
                   route='u4', usb4='asm4242', enc='orico', facts=FACTS_NT,
                   cfg_ids=ASM_CFG_IDS, plug=True, replug=True, unplug=False,
                   verbosity=2, letters=['E', 'D']),
}
for leg in ('x21line', 'x17route'):
    LEGS[leg] = dict(LEGS['x17chain'], replug=False, fault=True)
LEGS['x18place'] = dict(LEGS['x17chain'], replug=False)
LEGS['x18reopen'] = dict(LEGS['x17chain'])
LEGS['prep98'] = dict(LEGS['x17chain'], usb4='none', replug=False, prep=True)
LEGS['prepme'] = dict(LEGS['prep98'], name='ME', os='me')
LEGS['nvme'] = dict(LEGS['x17chain'], name='ME', os='me', replug=False, nvdrv=True)
LEGS['nv98'] = dict(LEGS['x17chain'], replug=False, nvdrv=True)
# L6 (NT 4.0 under rdc-winwdm's WDMHOST.SYS) has no row: no q35 base of NT
# 4.0 exists and no usb4-emu NHI can be given to such a guest (README.md).
NOT_QUEUEABLE = {
    'L6': 'NT 4.0 under WDMHOST.SYS: there is no q35 base of NT 4.0, and the launcher gives a usb4-emu '
          'NHI only to the q35 bases; the leg waits for a guest that can have one',
}


def ring_records(text):
    """The records of the log's text: [(label, value)] in order, value an
    int ("label=XXXXXXXX"; CmLogNote always writes a value, so a line with
    none is a torn one and is not a record). The qemu flavour's own
    image notes ("label 0xXXXXXXXX", CmLogImageNote) are read too."""
    out = []
    for raw in (text or '').splitlines():
        l = raw.strip()
        m = re.match(r'^([A-Za-z][A-Za-z0-9_.\-]*)=([0-9A-Fa-f]{8})$', l)
        if m:
            out.append((m.group(1), int(m.group(2), 16)))
            continue
        m = re.match(r'^([A-Za-z][A-Za-z0-9_.\-]*) 0x([0-9A-Fa-f]{1,8})$', l)
        if m:
            out.append((m.group(1), int(m.group(2), 16)))
    return out


def values(recs, label):
    return [v for (n, v) in recs if n == label and v is not None]


def names(recs, wanted):
    return [n for (n, _) in recs if n in wanted]


def lossless(recs):
    """True when the ring's flush records show a capture that lost nothing
    (both flush.dropped and flush.truncated present, all 0), False when any
    one of them says it lost something, None when that is not shown (either
    counter missing: a torn or absent flush)."""
    d = values(recs, 'flush.dropped')
    t = values(recs, 'flush.truncated')
    if any(d) or any(t):
        return False
    if not d or not t:
        return None
    return True


def last_start(recs):
    """The records from the last cm.start on (the start the reading is of),
    or [] where there was none."""
    at = None
    for i, (n, _) in enumerate(recs):
        if n == 'cm.start':
            at = i
    return recs[at:] if at is not None else []


def lines_between(serial, begin, end):
    """The lines between the first begin marker and the next end marker
    after it; None where either marker is missing."""
    on = False
    out = []
    for l in (serial or '').splitlines():
        s = l.rstrip('\r').strip()
        if not on and s == begin:
            on = True
            continue
        if on and s == end:
            return out
        if on:
            out.append(l.rstrip('\r'))
    return None


def tree(serial, tag):
    """RDCUDEV tree between CM TREE-BEGIN <tag> and CM TREE-END <tag>:
    {instance id (upper case): problem (an int, or None where the tool
    printed '-')} for each device listed. None unless the tree was read
    whole: both markers, the tool's "CM TREE <tag> errorlevel 0" and at
    least one device row (a tool that failed prints none)."""
    text = lines_between(serial, 'CM TREE-BEGIN ' + tag, 'CM TREE-END ' + tag)
    if text is None:
        return None
    rc = None
    for l in (serial or '').splitlines():
        m = re.match(r'^CM TREE ' + re.escape(tag) + r' errorlevel (\d+)\s*$', l.strip())
        if m:
            rc = int(m.group(1))
    if rc != 0:
        return None
    out = {}
    for l in text:
        m = re.match(r'\s*\d+ \| status=[0-9A-Fa-f-]+ \| problem=(\d+|-) \| ([^|]+?) \|', l)
        if m:
            out[m.group(2).strip().upper()] = None if m.group(1) == '-' else int(m.group(1))
    if not out:
        return None
    return out


def find_id(devices, prefix):
    """The first (id, problem) of a tree whose id starts with prefix."""
    for k in sorted(devices or {}):
        if k.startswith(prefix.upper()):
            return k, devices[k]
    return None


def devnode_keys(snap):
    """The HardWareKey values of a 98 SE devnode snapshot (regedit's export
    of HKEY_DYN_DATA\\Config Manager\\Enum, the lines of one CM SNAP or
    CM SNAPU block): each "HardWareKey"="PCI\\..." line with the backslashes
    unescaped and the surrounding quotes removed. A HardWareKey line with a
    value is the snapshot's evidence of the devnode; its letters' case is
    kept."""
    out = []
    for l in (snap or []):
        m = re.match(r'^"HardWareKey"="(.*)"$', l.strip(), re.IGNORECASE)
        if m:
            out.append(m.group(1).replace('\\\\', '\\'))
    return out


def snap_has(snap, prefix):
    """Whether a devnode snapshot holds a HardWareKey that starts with
    prefix (the instance id's leading part, e.g. PCI\\VEN_1B21&DEV_2463)."""
    up = prefix.upper()
    return any(k.upper().startswith(up) for k in devnode_keys(snap))


def snap_block(serial, tag):
    """The lines of one tagged snapshot (CM SNAPU <tag> BEGIN to END), or
    None where either marker is missing."""
    return lines_between(serial, 'CM SNAPU %s BEGIN' % tag, 'CM SNAPU %s END' % tag)


def install_level(serial, step):
    """The errorlevel the guest wrote for an install step, or None."""
    code = None
    for l in (serial or '').splitlines():
        m = re.match(r'^CM INST ' + re.escape(step) + r' errorlevel (\d+)\s*$', l.strip())
        if m:
            code = int(m.group(1))
    return code


def hx(v):
    return '%08X' % v


def split_phases(ring_text, plug_ring_text):
    """(plug_recs, replug_recs): the capture split at the plug snapshot the
    runner took before the re-plug. The debug console is append-only, so the
    snapshot is a prefix of the whole capture. (None, None) where no snapshot
    was taken, or it is not a prefix: the phases are then not judged apart."""
    if not plug_ring_text:
        return None, None
    full = ring_records(ring_text)
    plug = ring_records(plug_ring_text)
    if not plug or len(plug) > len(full) or full[:len(plug)] != plug:
        return None, None
    return plug, full[len(plug):]


def brnum_txns(recs):
    """The 9x worker's numbering transactions in order (cm.brnum.9x.*;
    cmWkNumber, rdcu_cm_cfgwk.c). Each starts at a cm.brnum.9x.outcome record
    (the tunnel port's BDF in the high bits, the outcome in the low byte) and
    takes the win-outcome, irq and irq-counts records that follow it before
    the next outcome: the one transaction the worker writes per port and pass.
    Each dict also carries windows by bridge BDF and any window diagnostics."""
    txns = []
    cur = None
    bridge = None
    for (n, v) in recs:
        if n == 'cm.brnum.9x.outcome':
            if cur is not None:
                txns.append(cur)
            cur = {'bdf': v >> 8, 'outcome': v & 0xFF, 'win': None, 'irq': None, 'counts': None,
                   'windows': {}}
            bridge = None
        elif n == 'cm.brnum.9x.win-outcome' and cur is not None:
            cur['win'] = v
        elif n == 'cm.brnum.9x.irq' and cur is not None:
            cur['irq'] = v
        elif n == 'cm.brnum.9x.irq-counts' and cur is not None:
            cur['counts'] = v
        elif cur is not None:
            if n == 'cm.brnum.9x.bridge':
                bridge = v
            elif n == 'cm.brnum.9x.window' and bridge is not None:
                if bridge in cur['windows']:
                    cur['duplicate-window'] = True
                cur['windows'][bridge] = v
                bridge = None
            elif n in ('cm.brnum.9x.win-need', 'cm.brnum.9x.win-where', 'cm.brnum.9x.port-window',
                       'cm.brnum.9x.where', 'cm.brnum.9x.seen', 'cm.brnum.9x.undone'):
                cur[n.rsplit('.', 1)[1]] = v
    if cur is not None:
        txns.append(cur)
    return txns


def irq_added_bdfs(recs):
    """The BDFs (low 16 bits) that received a successful interrupt addition
    (cm.chain.irq or cm.chain.irq.filter, CmRegIrqNote in rdcu_cm_filt.c): the
    function's location, the line in the high 16 bits."""
    return [v & 0xFFFF for (n, v) in recs if n in ('cm.chain.irq', 'cm.chain.irq.filter')]


def irq_refusals(recs):
    """The refusal/allocation-failure records [(label, bdf)]: cm.chain.irq.no
    (the why in the high 16 bits), cm.chain.irq.nomem,
    cm.chain.irq.start.refused and cm.chain.irq.start.nomem."""
    return [(n, v & 0xFFFF) for (n, v) in recs
            if n in ('cm.chain.irq.no', 'cm.chain.irq.nomem',
                     'cm.chain.irq.start.refused', 'cm.chain.irq.start.nomem')]


def nvme_bdf(serial, tag):
    """Read the NVMe's location, never infer it from a PCI instance suffix.
    RDCUDEV tree supplies ancestry; show supplies SPDRP_LOCATION_INFORMATION
    for that exact instance. Unsupported or absent location text is NOT READ.
    The BDF is (bus << 8) | (device << 3) | function (CmRegIrqWire).
    """
    if tree(serial, tag) is None:
        return None
    rows = lines_between(serial, 'CM TREE-BEGIN ' + tag, 'CM TREE-END ' + tag)
    ancestors = []
    targets = []
    for row in rows:
        m = re.match(r'\s*(\d+) \| status=[0-9A-Fa-f-]+ \| problem=(?:\d+|-) \| ([^|]+?) \|', row)
        if not m:
            continue
        depth, instance = int(m.group(1)), m.group(2).strip().upper()
        ancestors = [(d, i) for d, i in ancestors if d < depth]
        if instance.startswith(ASM_NVME_ID) and any(i.startswith(ASM_BRIDGE_ID) for d, i in ancestors):
            targets.append(instance)
        ancestors.append((depth, instance))
    if len(targets) != 1:
        return None
    show = lines_between(serial, 'CM NVME-SHOW-BEGIN ' + tag, 'CM NVME-SHOW-END ' + tag)
    if show is None or 'CM NVME-SHOW %s errorlevel 0' % tag not in [l.strip() for l in show]:
        return None
    current = None
    locations = []
    for row in show:
        if row.startswith('device '):
            current = row[7:].strip().upper()
        m = re.fullmatch(r'\s*location = PCI bus (\d+), device (\d+), function (\d+)\s*', row)
        if m and current == targets[0]:
            bus, dev, fn = map(int, m.groups())
            if bus <= 255 and dev <= 31 and fn <= 7:
                locations.append((bus << 8) | (dev << 3) | fn)
    return locations[0] if len(locations) == 1 else None


def irq_phase(add, prefix, recs, bdf, complete):
    """One phase's interrupt evidence for the function at bdf (its tree-read
    BDF): the added interrupt (cm.chain.irq or cm.chain.irq.filter,
    CmRegIrqNote in rdcu_cm_filt.c), no refusal/allocation-failure record
    for that function (cm.chain.irq.no, cm.chain.irq.nomem,
    cm.chain.irq.start.refused, cm.chain.irq.start.nomem), and, where its
    start was exercised, a matching strip (cm.chain.irq.start.stripped).
    The check names are <prefix>added, <prefix>refused and <prefix>stripped.
    bdf None (the tree did not name the NVMe) leaves the phase NOT READ."""
    if not recs:
        add(prefix + 'added', None, 'no log')
        add(prefix + 'refused', None, 'no log')
        add(prefix + 'stripped', None, 'no log')
        return
    if bdf is None:
        add(prefix + 'added', None, 'no NVMe BDF from the device tree to tie the interrupt to')
        add(prefix + 'refused', None, 'no NVMe BDF from the device tree')
        add(prefix + 'stripped', None, 'no NVMe BDF from the device tree')
        return
    added = [b for b in irq_added_bdfs(recs) if b == bdf]
    refusals = [(n, b) for (n, b) in irq_refusals(recs) if b == bdf]
    strips = [v for (n, v) in recs if n == 'cm.chain.irq.start.stripped' and (v & 0xFFFF) == bdf]
    if added:
        add(prefix + 'added', True, 'the interrupt added for the NVMe at %04X' % bdf)
        bad = [n for (n, b) in refusals]
        add(prefix + 'refused', not bad,
            ('refusal/allocation-failure for %04X: %s' % (bdf, ', '.join(bad))) if bad
            else 'no refusal/allocation-failure record for the NVMe at %04X' % bdf)
        if strips:
            s = strips[-1]
            ok = all((v >> 16) >= 1 for v in strips)
            add(prefix + 'stripped', ok,
                'cm.chain.irq.start.stripped=%s (Added %d, BDF %04X)'
                % (hx(s), (s >> 16) & 0xFFFF, s & 0xFFFF))
        else:
            add(prefix + 'stripped', None, 'no matching NVMe start stripping evidence')
    else:
        add(prefix + 'added', False if complete else None,
            'no cm.chain.irq or cm.chain.irq.filter record for the NVMe at %04X' % bdf
            + ('' if complete else ' (the capture is not known to be whole)'))
        add(prefix + 'refused', None, 'no added interrupt to tie a refusal to')
        add(prefix + 'stripped', None, 'no added interrupt')


def nvchk_checks(add, serial, complete, expect_drive=True, cold=False):
    """The last NVCHK step of CMLEG9.BAT (the NVMe-driver legs): the
    miniport NVMEW9X.MPD is in IOSUBSYS, and every file compare (the MPD
    against its copy on the data drive, and the two copies) found no
    difference, so the data drive is readable and writable through the
    stack the connection manager started."""
    if cold:
        # A cold leg judges the NVCHK steps of the cold boot (tag d) alone,
        # never the hot-plug boot's.
        boot = (serial or '').rfind('CM RIG BOOT d')
        if boot < 0:
            add('nvchk-mpd', None, 'no cold boot (tag d) in the serial capture')
            return
        serial = serial[boot:]
    begins = list(re.finditer(r'^CM NVCHK BEGIN[ \t]*(\S*)[ \t]*\r?$', serial or '', re.M))
    if not begins:
        add('nvchk-mpd', False if complete else None, 'no CM NVCHK step in the serial capture')
        return
    at, token = begins[-1].start(), begins[-1].group(1)
    last = serial[at:]
    if token:
        # An attempt's end line carries its begin line's token: the end of an earlier attempt (it timed out, and
        # its line came late) is not this one's.
        ended = re.search(r'^CM NVCHK END[ \t]+' + re.escape(token) + r'[ \t]*\r?$', last, re.M)
        end_at = ended.start() if ended else -1
    else:
        end_at = last.find('CM NVCHK END')
    if end_at < 0:
        add('nvchk-mpd', None, 'the last CM NVCHK step did not end in the serial capture')
        return
    last = last[:end_at]
    if 'CM NVCHK mpd-in-iosubsys' not in last:
        add('nvchk-mpd', False, 'NVMEW9X.MPD is not in IOSUBSYS after the last NVCHK step')
    else:
        add('nvchk-mpd', True, 'NVMEW9X.MPD is in IOSUBSYS after the last NVCHK step')
    if not expect_drive:
        # The older miniport, admitted to the no-interrupt start on the
        # assumption that it can poll (record 0219): it may fail to start
        # (Code 10) so that no data drive appears, or it may poll and the
        # drive appear. Both are allowed; what is read is recorded, and the
        # step ending at all (no hang) is the check.
        found = 'CM NVCHK data drive' in last
        add('nvchk-old-outcome', True if complete else None,
            'the data drive %s after the last NVCHK step (the step ended: no hang)'
            % ('appeared' if found else 'did not appear'))
        return
    if 'CM NVCHK data drive' not in last:
        add('nvchk-data', False if complete else None, 'no NV34DATA drive found by the last NVCHK step')
        return
    fcs = re.findall(r'^FC: (.*)$', last, re.M)
    same = [f for f in fcs if f.startswith('no differences')]
    add('nvchk-data', len(fcs) >= 2 and len(same) == len(fcs),
        'the data drive compares: %d of %d found no differences' % (len(same), len(fcs)))


def noirq_checks(add, recs, mpd, complete, bdf):
    """The no-interrupt start of the NVMe function behind the tunnel, in a
    leg whose emulator gives the switch ports no Interrupt Pin (so the
    function is left unrouted): the 3.5 miniport and an older one are both
    admitted (record 0219 assumes every NVMEW9X can poll). The judge reads
    the records of the NVMe function's own BDF (the emulator's view of it,
    bdf: (bus << 8) | (device << 3) | function) and no other function's:
    a cm.reenum.9x.noirq.after record in state ACTIVE or DONE is the
    admission, and ANY record of that function in state EXCLUDED (whatever
    the reason, a header one too) or FAILED fails the leg, before or after
    the admission. The record is (bdf << 16) | (state << 8) | reason
    (cmWkNiStep, rdcu_cm_cfgwk.c). cm.reenum.9x.noirq.timeout (cmWkNiLogs, written once when an
    ACTIVE function reaches its deadline) has the same layout with FAILED and the reason TIMEOUT:
    it fails the leg like any FAILED record of the function. bdf None (not read) is NOT READ."""
    st_excluded, st_active, st_done, st_failed = 2, 3, 5, 6
    which = 'older NVMEW9X' if mpd == 'old' else 'NVMEW9X 3.5'
    if bdf is None:
        add('noirq-start', None, 'the NVMe function BDF was not read from the emulator')
        return
    mine = [(n, v) for (n, v) in recs
            if n in ('cm.reenum.9x.noirq.after', 'cm.reenum.9x.noirq.refused', 'cm.reenum.9x.noirq.timeout')
            and v is not None and (v >> 16) & 0xFFFF == bdf]
    bad = [v for (n, v) in mine if (v >> 8) & 0xFF in (st_excluded, st_failed)]
    good = [v for (n, v) in mine if n == 'cm.reenum.9x.noirq.after' and (v >> 8) & 0xFF in (st_active, st_done)]
    if bad:
        add('noirq-start', False, 'the %s function %04X was refused or failed by the no-interrupt start (%s)'
            % (which, bdf, hx(bad[-1])))
    elif good:
        add('noirq-start', True, 'the %s function %04X was admitted to the no-interrupt start (%s)'
            % (which, bdf, hx(good[-1])))
    else:
        add('noirq-start', False if complete else None,
            'no cm.reenum.9x.noirq.after for function %04X in the ring' % bdf)


def u4_checks(add, spec, recs, serial, ev, complete, plug_recs, replug_recs):
    """The USB4 software-CM legs' checks (x17chain on 98 SE, x17w2k on
    2000's Standard PC HAL). The 9x leg (issues 17 and 18) reads the 9x
    worker's numbering of the hot-added bridge chain with its windows and
    interrupt lines (tbt_brnum.c through rdcu_cm_cfgwk.c, emitted as
    cm.brnum.9x.*), the plug phase and the re-plug phase apart (the plug
    snapshot the runner took), and the devnode snapshot. The NT leg (issue
    19) reads the child filter's interrupt addition (cm.chain.irq and its
    kin, CmRegIrqNote in rdcu_cm_filt.c), not its start, and the device
    tree, the PCI side alone since this project ships no NVMe driver. A
    missing record is a failure only on a whole capture; an absence on a
    lossy one is not judged."""

    def note(label):
        return values(recs, label)

    # On Windows 9x the ids are not read at AddDevice (cmAddDevice,
    # RdcuPlatIsVmm), so cm.profile is 0 by design (CM_PROFILE_UNKNOWN) and
    # the profile is the one the live configuration read chose, cm.hw.profile
    # (cmNhiU4Probe, rdcu_cm_nhi.c). The NT legs read cm.profile.
    label = 'cm.hw.profile' if spec['family'] == '9x' else 'cm.profile'
    prof = values(last_start(recs) or recs, label) if spec['family'] == '9x' else note(label)
    if not prof:
        add('usb4-profile', False if complete else None, 'no %s record (want %s)' % (label, hx(PROFILE_USB4)))
    else:
        add('usb4-profile', prof[-1] == PROFILE_USB4,
            '%s=%s (want %s: the USB4 software CM)' % (label, hx(prof[-1]), hx(PROFILE_USB4)))

    if spec['family'] == '9x':
        bn = note('cm.bridge.numbering')
        if not bn:
            add('bridge-numbering', False if complete else None, 'no cm.bridge.numbering record')
        else:
            v = bn[-1]
            ok = (v & 0xFF) == 1 and (v & 0x100) and not (v & 0x200)
            add('bridge-numbering', ok,
                'cm.bridge.numbering=%s (numbering on and found, not refused)' % hx(v))

        if spec.get('nvdrv'):
            # The NVMe-driver legs (nv98, nvme, prep): the readings are the
            # driver's own start and the NVCHK steps, not the bridge chain's
            # ring snapshot (no re-plug is taken) or the safe-removal stop,
            # so those are not asked; the devnode snapshot checks still are.
            target = None
            if ev.get('nvchk_ended') is False:
                add('nvchk-step', False, 'the last NVCHK step wrote no end marker (it timed out)')
            nvchk_checks(add, serial, complete,
                         not (ev.get('nointx') and ev.get('mpd') == 'old'),
                         bool(ev.get('cold')))
            if ev.get('nointx'):
                noirq_checks(add, recs, ev.get('mpd', 'new'), complete, ev.get('nvme_bdf'))
        else:
            # The plug phase: the chain numbered, windowed and given its lines
            # (issue 17). The target is the tunnel port whose chain was numbered,
            # from its outcome record's high bits (the BDF the re-open is tied to).
            target = None
            if plug_recs is None:
                add('chain-numbered', None, 'no plug-phase snapshot (the ring was not read before the re-plug)')
                add('chain-windows', None, 'no plug-phase snapshot')
                add('chain-irq', None, 'no plug-phase snapshot')
                add('chain-irq-set', None, 'no plug-phase snapshot')
            else:
                done = [t for t in brnum_txns(plug_recs) if t['outcome'] == BRNUM_DONE]
                if not done:
                    add('chain-numbered', False if complete else None,
                        'no cm.brnum.9x.outcome done in the plug phase'
                        + ('' if complete else ' (the capture is not known to be whole)'))
                    add('chain-windows', None, 'no numbered chain in the plug phase')
                    add('chain-irq', None, 'no numbered chain in the plug phase')
                    add('chain-irq-set', None, 'no numbered chain in the plug phase')
                else:
                    t = done[0]
                    target = t['bdf']
                    add('chain-numbered', True,
                        'the chain behind tunnel port %04X numbered (outcome %s)' % (target, hx(t['outcome'])))
                    win = t['win']
                    if win is None:
                        add('chain-windows', False if complete else None,
                            'no cm.brnum.9x.win-outcome after the plug numbering')
                    else:
                        add('chain-windows', win == BRWIN_DONE,
                            'cm.brnum.9x.win-outcome=%s (want %s: every window written)' % (hx(win), hx(BRWIN_DONE)))
                    irq = t['irq']
                    if irq is None:
                        add('chain-irq', False if complete else None,
                            'no cm.brnum.9x.irq after the plug numbering')
                    else:
                        add('chain-irq', (irq & 0xFF) == BRIRQ_DONE,
                            'cm.brnum.9x.irq=%s (outcome %s, want %s: every eligible line written)'
                            % (hx(irq), hx(irq & 0xFF), hx(BRIRQ_DONE)))
                    counts = t['counts']
                    irqset = (counts >> 8) & 0xFF if counts is not None else 0
                    if counts is None:
                        add('chain-irq-set', False if complete else None,
                            'no cm.brnum.9x.irq-counts after the plug numbering')
                    else:
                        add('chain-irq-set', irqset >= 1,
                            'cm.brnum.9x.irq-counts=%s (%d function(s) given the line at the plug)'
                            % (hx(counts), irqset))

            # Issue 18's accepted stop: no drivable safe-removal route on 98 SE.
            # The driver's filter role does not run there (cmAddDevice,
            # RdcuPlatIsVmm), so no device answers Removable and the shell's
            # unplug-or-eject has no entry for the chain; the enclosure is pulled
            # by the host (device_del) without a guest Safely Remove, and that
            # half is not read.
            add('accepted-stop', None,
                'no drivable safe-removal route on 98 SE (no filter role, no eject entry): '
                'the enclosure is pulled by the host (device_del) without a guest Safely Remove')

        if spec['replug']:
            if not ev.get('replugged'):
                add('chain-reopen', None, 'the enclosure was not re-plugged')
                add('reopen-windows', None, 'the enclosure was not re-plugged')
                add('reopen-irq', None, 'the enclosure was not re-plugged')
                add('reopen-irq-set', None, 'the enclosure was not re-plugged')
            elif replug_recs is None or target is None:
                add('chain-reopen', None,
                    'no re-plug phase snapshot, or no numbered plug chain to tie the re-open to')
                add('reopen-windows', None, 'no re-open to judge')
                add('reopen-irq', None, 'no re-open to judge')
                add('reopen-irq-set', None, 'no re-open to judge')
            else:
                rt = [t for t in brnum_txns(replug_recs)
                      if t['bdf'] == target and t['outcome'] in (BRNUM_DONE, BRNUM_REOPENED)]
                if not rt:
                    add('chain-reopen', False,
                        'no done/reopened outcome for tunnel port %04X after the re-plug' % target)
                    add('reopen-windows', None, 'no re-open for the target port')
                    add('reopen-irq', None, 'no re-open for the target port')
                    add('reopen-irq-set', None, 'no re-open for the target port')
                else:
                    t = rt[0]
                    add('chain-reopen', True,
                        're-opened behind tunnel port %04X: outcome %s (done, or reopened 12)' % (target, hx(t['outcome'])))
                    win = t['win']
                    if win is None:
                        add('reopen-windows', False if complete else None,
                            'no cm.brnum.9x.win-outcome after the re-open')
                    else:
                        add('reopen-windows', win == BRWIN_DONE,
                            'cm.brnum.9x.win-outcome=%s (want %s)' % (hx(win), hx(BRWIN_DONE)))
                    irq = t['irq']
                    if irq is None:
                        add('reopen-irq', False if complete else None,
                            'no cm.brnum.9x.irq after the re-open')
                    else:
                        add('reopen-irq', (irq & 0xFF) == BRIRQ_DONE,
                            'cm.brnum.9x.irq=%s (outcome %s, want %s)' % (hx(irq), hx(irq & 0xFF), hx(BRIRQ_DONE)))
                    counts = t['counts']
                    if counts is None:
                        add('reopen-irq-set', False if complete else None,
                            'no cm.brnum.9x.irq-counts after the re-open')
                    else:
                        irqset = (counts >> 8) & 0xFF
                        irqkept = (counts >> 16) & 0xFF
                        if irqset >= 1:
                            add('reopen-irq-set', True,
                                'cm.brnum.9x.irq-counts=%s (%d line(s) written after the re-open)'
                                % (hx(counts), irqset))
                        elif irqkept >= 1:
                            # These records describe the anchor and aggregate
                            # counts, not the NVMe's BDF, pin and line. Equal
                            # anchor values cannot prove a retained NVMe line.
                            add('reopen-irq-set', None,
                                'kept lines, but no per-function NVMe BDF, pin and line in both phases')
                        else:
                            add('reopen-irq-set', False, 'no line written or kept after the re-open')

        snap_tag = 'cold' if (spec.get('nvdrv') and ev.get('cold')) else 'plug'
        snap_serial = serial
        if snap_tag == 'cold':
            # Only the cold boot's own serial text (tag d), never the hot boots'.
            boot = (serial or '').rfind('CM RIG BOOT d')
            snap_serial = serial[boot:] if boot >= 0 else ''
        snap = snap_block(snap_serial, snap_tag)
        if snap is None:
            add('devnodes-read', None, 'no whole "CM SNAPU %s" block was sent' % snap_tag)
            add('bridges-present', None, 'no devnode snapshot')
            add('nvme-present', None, 'no devnode snapshot')
        else:
            nodes = [l for l in snap if l.strip().upper().startswith('[HKEY_DYN_DATA\\CONFIG MANAGER\\ENUM\\')]
            add('devnodes-read', bool(nodes), '%d devnode sections' % len(nodes))
            add('bridges-present', snap_has(snap, ASM_BRIDGE_ID),
                'the ASM2464 switch 1B21:2463 is in the devnodes' if snap_has(snap, ASM_BRIDGE_ID)
                else 'no 1B21:2463 devnode in the snapshot')
            add('nvme-present', snap_has(snap, ASM_NVME_ID),
                'the NVMe 1B36:0010 is in the devnodes' if snap_has(snap, ASM_NVME_ID)
                else 'no 1B36:0010 devnode in the snapshot')
        if spec['replug']:
            snap2 = snap_block(serial, 'replug')
            if snap2 is None:
                add('reopen-bridges', None, 'no whole "CM SNAPU replug" block was sent')
            else:
                add('reopen-bridges', snap_has(snap2, ASM_BRIDGE_ID),
                    'the bridge devnode is back after the re-plug' if snap_has(snap2, ASM_BRIDGE_ID)
                    else 'no 1B21:2463 devnode after the re-plug')
    else:
        # 2000's Standard PC HAL (issue 19): the child filter adds the
        # function's interrupt (CmRegIrqNote, rdcu_cm_filt.c); the evidence
        # is the added interrupt, not the filter's start (cm.chain.start).
        # The function is the NVMe (1B36:0010) behind the ASM2464 switch, and
        # each phase's cm.chain.irq* records must be for that function's BDF
        # as the device tree names it: an unrelated function's addition does
        # not satisfy issue 19.
        p_recs = plug_recs if plug_recs is not None else recs
        irq_phase(add, 'irq-', p_recs, nvme_bdf(serial, 'plug'), complete)

        t0 = tree(serial, 'b0')
        if t0 is None:
            add('nhi-started', None, 'no whole device tree "b0" was read')
        else:
            f = find_id(t0, ASM_NHI_ID)
            if f is None:
                add('nhi-started', None, 'the ASM4242 NHI is not in the tree')
            else:
                add('nhi-started', None if f[1] is None else f[1] == 0,
                    '%s problem %s' % (f[0], '-' if f[1] is None else f[1]))
        if not ev.get('plugged'):
            add('device-appears', None, 'the enclosure was not plugged')
        else:
            t1 = tree(serial, 'plug')
            if t0 is None or t1 is None:
                add('device-appears', None, 'a whole tree before (b0) and after (plug) the plug is needed')
            elif find_id(t1, ASM_NHI_ID) is None:
                add('device-appears', None, 'the tree after the plug does not list the NHI: not read whole')
            elif find_id(t0, ASM_NVME_ID) is not None:
                add('device-appears', False, 'the NVMe was in the tree before the plug')
            else:
                f = find_id(t1, ASM_NVME_ID)
                add('device-appears', f is not None,
                    'the NVMe 1B36:0010 is not in the tree after the plug' if f is None
                    else 'absent before, %s after (problem %s)' % (f[0], '-' if f[1] is None else f[1]))
        if spec['replug']:
            if not (ev.get('unplugged') and ev.get('replugged')):
                add('device-replug', None, 'the removal and re-add were not both done by the host')
                add('replug-irq-added', None, 'the removal and re-add were not both done by the host')
                add('replug-irq-refused', None, 'the removal and re-add were not both done by the host')
                add('replug-irq-stripped', None, 'the removal and re-add were not both done by the host')
            else:
                t2 = tree(serial, 'replug')
                if t2 is None:
                    add('device-replug', None, 'no whole device tree "replug" was read')
                else:
                    chain_ok = find_id(t2, ASM_BRIDGE_ID) is not None
                    nvme_ok = find_id(t2, ASM_NVME_ID) is not None
                    missing = ([] if chain_ok else ['the chain 1B21:2463']) + \
                              ([] if nvme_ok else ['the NVMe 1B36:0010'])
                    add('device-replug', chain_ok and nvme_ok,
                        'the chain 1B21:2463 and the NVMe 1B36:0010 after the re-plug'
                        if chain_ok and nvme_ok else 'missing after the re-plug: ' + ' and '.join(missing))
                if replug_recs is None:
                    add('replug-irq-added', None, 'no re-plug phase snapshot (the ring was not read before the re-plug)')
                    add('replug-irq-refused', None, 'no re-plug phase snapshot')
                    add('replug-irq-stripped', None, 'no re-plug phase snapshot')
                else:
                    irq_phase(add, 'replug-irq-', replug_recs, nvme_bdf(serial, 'replug'), complete)


def registry_binary(serial, tag, name, key_prefix):
    block = lines_between(serial, 'CM REG ' + tag + ' BEGIN', 'CM REG ' + tag + ' END')
    if block is None:
        return None
    active = False
    found = []
    text = re.sub(r',\\\r?\n\s*', ',', '\n'.join(block))
    for line in text.splitlines():
        if line.startswith('['):
            active = line[1:-1].casefold().startswith(key_prefix.casefold())
        if active:
            match = re.fullmatch(r'"' + name + r'"=hex:((?:[0-9a-f]{2},)*[0-9a-f]{2})',
                                 line.strip(), re.I)
            if match:
                found.append(bytes.fromhex(match[1].replace(',', '')))
    return found[0] if len(found) == 1 else None


def started_9x(snapshot, bdf, identity):
    # X18 has one NHI with this PCI ID. Its q35 guest uses a compact
    # instance path, so require an unambiguous ID match without a BDF.
    suffix = r'[^\\]+'
    if bdf is not None:
        suffix = 'BUS_%02X&DEV_%02X&FUNC_%02X' % (bdf >> 8, (bdf >> 3) & 31, bdf & 7)
    instance = re.compile(r'PCI\\' + re.escape(identity) + r'(?:&[^\\]+)?\\' + suffix)
    found = []
    text = re.sub(r',\\\r?\n[ \t]*', ',', '\n'.join(snapshot or []))
    for block in re.split(r'(?m)^\[', text):
        keys = devnode_keys(block.splitlines())
        if not any(instance.fullmatch(k.upper()) for k in keys):
            continue
        numbers = {}
        for name, dword, binary in re.findall(
                r'^"(Problem|Status)"=(?:dword:([0-9a-f]{8})|hex:((?:[0-9a-f]{2},){3}[0-9a-f]{2}))\s*$',
                block, re.I | re.M):
            numbers[name.lower()] = (int(dword, 16) if dword else
                                     int.from_bytes(bytes.fromhex(binary.replace(',', '')), 'little'))
        if set(numbers) == {'problem', 'status'}:
            found.append(numbers)
    if len(found) != 1:
        return None
    return found[0]['problem'] == 0 and bool(found[0]['status'] & 8)


FAULT_TRACE = re.compile(
    r'\busb4_cfg_fault_served (\S+) bdf=0x([0-9a-f]+) (\S+) off=0x([0-9a-f]+) '
    r'original=0x([0-9a-f]+) served=0x([0-9a-f]+) count=(\d+)\s*$')
PCI_TRACE = re.compile(
    r'\bpci_cfg_(read|write) (\S+) ([0-9a-f]{2}):([0-9a-f]{2})\.([0-7]) '
    r'@0x([0-9a-f]+) (?:->|<-) 0x([0-9a-f]+)\s*$')
ROUTE_VALUES = {'mismatch': '24261b21', 'transient': 'ffffffff', 'vendor-ffff': '1b21ffff'}
REAL_TUNNEL = 0x24231b21
LINE_CASES = {'on': 1, 'off': 0}
FW_LINES = {'u4': 7, 'd3': 9}
LINE_DEVICES = ('u4', 'd3', 'tp0', 'tp1', 'asmxhci')


def model_records(trace):
    faults, pci, inserts = [], [], []
    for i, line in enumerate(trace.splitlines()):
        m = FAULT_TRACE.search(line)
        if m:
            dev, bdf, action, off, original, served, count = m.groups()
            faults.append((i, dev, int(bdf, 16), action, int(off, 16),
                           int(original, 16), int(served, 16), int(count)))
        m = PCI_TRACE.search(line)
        if m:
            kind, dev, bus, slot, func, off, value = m.groups()
            bdf = (int(bus, 16) << 8) | (int(slot, 16) << 3) | int(func)
            pci.append((i, kind, dev, bdf, int(off, 16), int(value, 16)))
        if re.search(r'\busb4_tp_insert tp0: insert endpoint .* cold=0\s*$', line):
            inserts.append(i)
    return faults, pci, inserts


def line_checks(add, serial, ev, faults, pci, model_trace):
    case = LINE_CASES.get(ev.get('case'))
    devices = ev.get('pci', {})
    served = ev.get('served', {})
    if case is None or any(not devices.get(dev) for dev in LINE_DEVICES):
        add('line-model', 'RIG', 'switch setting or PCI snapshot missing')
        return
    expected_faults = {(dev, devices[dev][0], 'fwline', 0x3c, line, 1)
                       for dev, line in FW_LINES.items()}
    got_faults = [(dev, bdf, action, off, value, count)
                  for _, dev, bdf, action, off, _, value, count in faults]
    if (served.keys() != FW_LINES.keys() or any(type(n) is not int or n != 1 for n in served.values())
            or len(got_faults) != 2 or
            set(got_faults) != expected_faults or any(devices[d][1] != 1 for d in FW_LINES)):
        add('line-model', 'RIG', 'both INTA firmware replacements must be served once')
        return
    add('line-model', True, 'both INTA firmware replacements served once')
    key = r'HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\VxD\RDCUPFW'
    export = lines_between(serial, 'CM REG line BEGIN', 'CM REG line END')
    captured = 'REGEDIT4' in (export or [])
    switch = registry_binary(serial, 'line', 'RdcUsbPfwLineSwitch', key)
    add('line-switch', switch == struct.pack('<6I', 0, 0, 4, 4, case, case) if captured else None,
        'PFW read the explicit registry DWORD before the pass')
    expected = set()
    for role, (dev, before) in enumerate(FW_LINES.items(), 1):
        bdf = devices[dev][0]
        expected.add(bytes([bdf >> 8, bdf & 255, role, 1 if case else 6,
                            before, 255 if case else before, role - 1, 0]))
    lines = registry_binary(serial, 'line', 'RdcUsbPfwLines', key)
    add('line-records', bool(lines and len(lines) == 16 and {lines[:8], lines[8:]} == expected)
        if captured else None, 'NHI and PORT BDF, role, firmware byte and WRITTEN/LEFT readback')
    if case:
        snap = snap_block(serial, 'line')
        for dev, identity in (('u4', 'VEN_1B21&DEV_2425'), ('d3', 'VEN_1B21&DEV_2423')):
            add(dev + '-started', started_9x(snap, devices[dev][0], identity),
                'DYN_DATA at model BDF %04x has DN_STARTED and problem zero' % devices[dev][0])
    begin, end = [], []
    for i, line in enumerate(model_trace.splitlines()):
        if line.startswith('rdcupfw sys_critical_init order '):
            begin.append(i)
        elif line.startswith('rdcupfw scan result/functions/subjects '):
            end.append(i)
    if len(begin) != 1 or len(end) != 1 or begin[0] >= end[0]:
        add('line-window', 'RIG', 'same-boot PFW start and end markers are required in the PCI trace')
        return
    start, stop = begin[0], end[0]
    add('line-window', True, 'PCI records bracketed by the PFW pass on this boot')
    for dev in LINE_DEVICES:
        bdf, _, desktop = devices[dev]
        accesses = [(i, op, val & 255) for i, op, _, target, off, val in pci if target == bdf and off == 0x3c]
        prior = [val for i, _, val in accesses if i < start]
        during = [val for i, op, val in accesses if start < i < stop and op == 'write']
        later = [val for i, op, val in accesses if i > stop and op == 'write']
        before = FW_LINES.get(dev, prior[-1] if prior else None)
        after = 255 if case and dev in FW_LINES else before
        detail = ('BDF %04x, before %s, PFW writes %s, later writes %s, desktop %s'
                  % (bdf, before, during, later, desktop))
        if dev in FW_LINES:
            ok = during == ([255] if case else [])
            add(dev + '-line-selected', ok, detail)
        else:
            add(dev + '-unchanged', all(val == before for val in during) if before is not None else 'RIG', detail)
        if after is not None:
            add(dev + '-line-attributed', True if desktop == (later[-1] if later else after) else 'RIG', detail)


def route_checks(add, ring, serial, ev, faults, pci, inserts):
    case = ev.get('case')
    alternate = ROUTE_VALUES.get(case)
    devices = ev.get('pci', {})
    if ev.get('already_open'):
        add('route-model', 'RIG', 'worker already opened or refused the route before arming; read pair unavailable')
        return
    if alternate is None or not devices.get('tp0') or not ev.get('plugged'):
        add('route-model', 'RIG', 'missing route case, tunnel BDF or successful plug')
        return
    bdf = devices['tp0'][0]
    different = int(alternate, 16)
    expected = [('tp0', bdf, 'seq=real', 0, REAL_TUNNEL, REAL_TUNNEL, 1),
                ('tp0', bdf, 'seq', 0, REAL_TUNNEL, different, 2)]
    indices = [i for i, *payload in faults if tuple(payload) in expected]
    # The host trace reports the return immediately after the fault event.
    # Other config accesses between the samples make the pair ambiguous.
    pair = [(i, op, target, off, value) for i, op, _, target, off, value in pci
            if len(indices) == 2 and indices[0] < i <= indices[1] + 1]
    paired = len(indices) == 2 and pair == [
        (indices[0] + 1, 'read', bdf, 0, REAL_TUNNEL),
        (indices[1] + 1, 'read', bdf, 0, different)]
    served = ev.get('served', {})
    predicates = {
        'arm readback': ev.get('armed') == '0:4:seq=real/' + alternate,
        'served counter': served == {'tp0': 2} and type(served['tp0']) is int,
        'fault records': [r[1:] for r in faults] == expected,
        'adjacent config accesses': paired,
        'insertion precedes script': bool(inserts and indices and inserts[0] < indices[0]),
    }
    missing = [name for name, ok in predicates.items() if not ok]
    if missing:
        reads = pair or [(i, op, target, off, value) for i, op, _, target, off, value in pci
                         if op == 'read' and target == bdf and off == 0 and inserts and i > inserts[0]][:2]
        actual = ', '.join('%s BDF %04x @0x%x = 0x%08x' % row[1:] for row in reads) or 'none'
        add('route-model', 'RIG', '%s; served %r; read pair: %s' % (', '.join(missing), served, actual))
        return
    add('route-model', True, 'both expected ID reads after endpoint insertion')
    if case != 'mismatch' and ev.get('direct_endpoint'):
        add('route-topology', 'RIG', 'the model exposed a direct NVMe instead of a bridge chain')
        return
    recs = ring_records(ring)
    complete = lossless(recs) is True
    add('route-log', True if complete else None, 'CM debug capture reports no dropped records')
    profiles = values(recs, 'cm.profile')
    numbering = values(recs, 'cm.bridge.numbering')
    enabled = (profiles[-1] == 5 and numbering[-1] & 0x301 == 0x101) if profiles and numbering else (
        False if complete else None)
    add('route-enabled', enabled, 'software CM and bridge numbering enabled')
    refused = values(recs, 'cm.brnum.9x.pci-refused')
    opened = values(recs, 'cm.brnum.9x.pci-open')
    outcomes = [v & 255 for v in values(recs, 'cm.brnum.9x.outcome') if v >> 8 == bdf]
    key = r'HKEY_LOCAL_MACHINE\Enum\PCI\VEN_1B21&DEV_2425'
    before = registry_binary(serial, 'before', 'RdcUsbCmBridgeDiag', key)
    after = registry_binary(serial, 'after', 'RdcUsbCmBridgeDiag', key)
    baseline = lines_between(serial, 'CM REG before BEGIN', 'CM REG before END')
    end = lines_between(serial, 'CM REG after BEGIN', 'CM REG after END')
    baseline_ok = 'REGEDIT4' in (baseline or []) and (before is None or len(before) == 80)
    add('route-registry', True if baseline_ok else None, 'pre-plug registry export')
    diag = struct.unpack('<20I', after) if (baseline_ok and 'REGEDIT4' in (end or []) and
                                            after and len(after) == 80) else None
    fresh = (diag and diag[0] and diag[1] == bdf and
             (before is None or diag[0] > int.from_bytes(before[:4], 'little')))
    buses = ev.get('buses')
    if not buses or len(buses) != 2 or not 0 < buses[0] <= buses[1]:
        add('route-buses', 'RIG', 'missing valid reserved tunnel bus range')
        return
    writes = [row for row in pci if row[0] > indices[0] and row[1] == 'write'
              and (row[3] == bdf or buses[0] <= row[3] >> 8 <= buses[1])
              and 0x18 <= row[4] <= 0x1a]
    if case == 'mismatch':
        refused_ok = False if opened or (refused and refused != [different]) else (
            refused == [different] if complete else None)
        add('route-refused', refused_ok, 'the worker latched exactly the scripted usable ID')
        add('route-diag', bool(fresh and diag[2] == 0 and diag[16] == 2 and diag[17] == different)
            if diag is not None else None, 'fresh same-BDF diagnostic with PCI refusal flag 2 and guard ID')
        add('route-no-write', False if writes or outcomes else True if complete else None,
            'no bus-number writes at the tunnel or inside its bus range')
    else:
        add('route-unlatched', False if refused else True if complete else None, 'no PCI.VXD refusal latch')
        add('route-reopened', opened == [REAL_TUNNEL] if opened or complete else None,
            'a later worker attempt opened the real ID')
        deadline = writes[0][0] if writes else float('inf')
        later = [(op, target, off, value) for i, op, _, target, off, value in pci
                 if indices[1] + 1 < i < deadline]
        good = ('read', bdf, 0, REAL_TUNNEL)
        clean_retry = any(left == right == good for left, right in zip(later, later[1:]))
        add('route-first-no-write', clean_retry,
            'a later real/real pair before the first bus-number write')
        add('route-numbered', bool(writes and fresh and diag[2] == 1 and not diag[16] & 2
                                   and diag[17] == REAL_TUNNEL and 1 in outcomes)
            if diag is not None and (complete or 1 in outcomes) else None,
            'same-BDF numbering outcome done and bus-number writes')


# G4 X18.1 and X18.4, design record 0160. The stock NVMe is on DSP
# device 0. x-x98-sib appends its endpoints in PCI device order,
# so 4M,1M gives window sizes 1,4,1 MiB in bus order. With 1M,4M,
# bus order would fit the same 8 MiB span.
X18_MIB = 1 << 20
X18_ALIGN = 4 * X18_MIB
X18_BAR_SIZE = 16 * 1024
X18_PLACE = {
    'alignment': {'x-x98-sib': '4M,1M'},
    'budget': {'x-x98-sib': '4M', 'x-x98-bar': 'usp:16K'},
    'budget-dsp': {'x-x98-sib': '4M', 'x-x98-bar': 'dsp:16K'},
}


def x18_mem_window(raw):
    # PCI-to-PCI Bridge Architecture Specification 1.2, section 3.2.5.8.
    # Decode the inclusive limit as the end of a half-open range.
    return (raw & 0xfff0) << 16, ((raw >> 16 & 0xfff0) + 0x10) << 16


def x18_fits(sizes, floor, top):
    for size in sizes:
        top = (top - size) & -size
        if top < floor:
            return False
    return True


def x18_bar_base(fn):
    low = fn.get('bar0')
    if low is None:
        return None
    high = fn.get('bar1') if low & 6 == 4 else 0
    return None if high is None else (high << 32) | (low & ~15)


def x18_place_checks(add, recs, ev):
    case = ev.get('case')
    fixture = ev.get('x18', {})
    options = X18_PLACE.get(case)
    aperture = fixture.get('aperture')
    port = fixture.get('port')
    if ev.get('crashed'):
        add('guest-alive', 'RIG', 'QEMU exited before the capture')
        return
    if (not ev.get('plugged') or options is None or fixture.get('options') != options
            or not isinstance(port, int) or not aperture):
        add('placement-fixture', None, 'missing plug, topology or preflight aperture')
        return
    aperture = tuple(aperture)
    if case == 'alignment':
        lo, hi = aperture
        # The USP's 1+4+1 MiB child windows round to an 8 MiB span.
        # Match brSpan: an exclusive 4 GiB end cannot fit in ULONG,
        # so the worker leaves the final alignment unit unused.
        top = min(hi, 0xffffffff) & -X18_ALIGN
        floor = top - 2 * X18_ALIGN
        if (lo <= 0 or floor < lo
                or not x18_fits((X18_ALIGN, X18_MIB, X18_MIB), floor, top)
                or x18_fits((X18_MIB, X18_ALIGN, X18_MIB), floor, top)):
            add('placement-preflight', None, 'aperture does not prove that only largest-first fits')
            return
    if lossless(recs) is not True:
        add('placement-capture', None, 'lossless ring capture missing')
        return
    txn = next((t for t in brnum_txns(recs) if t['bdf'] == port and t['outcome'] not in (0, 2)), None)
    if txn is None:
        add('placement-transaction', None, 'no plug numbering transaction on the tunnel port')
        return
    raw_aperture = txn.get('port-window')
    if raw_aperture is not None and x18_mem_window(raw_aperture) != aperture:
        add('placement-preflight', None, 'worker aperture differs from the preflight read')
        return

    win = txn['win']
    where = txn.get('win-where')
    if win == BRWIN_NO_ROOM:
        add('window-room', None if case == 'alignment' and where is None else False,
            'NO_ROOM, win-where %s' % ('missing' if where is None else '%04X' % where))
        return
    if case == 'budget' and win == BRWIN_ACTIVE:
        add('bridge-bar-staging', None, 'upstream BAR is active; use the downstream BAR variant')
        return

    state = fixture.get('final', {}).get('functions', {})
    bridges = ('usp', 'dsp', 'dsp2', 'dsp3') if case == 'alignment' else ('usp', 'dsp', 'dsp2')
    windows = {}
    for name in bridges:
        fn = state.get(name, {})
        if fn.get('present') is True and 'mem-window' in fn:
            windows[name] = x18_mem_window(fn['mem-window'])

    if case != 'alignment':
        target = 'dsp' if case == 'budget-dsp' else 'usp'
        fn = state.get(target, {})
        base = x18_bar_base(fn) if fn.get('present') is True else None
        end = None if base is None else base + X18_BAR_SIZE
        beside = bridges[1:] if target == 'dsp' else ('usp',)
        if base and any(lo < hi and base < hi and lo < end for lo, hi in
                        (windows[name] for name in beside if name in windows)):
            add('bar-window-overlap', False, 'bridge BAR overlaps a decoded window')
            return

    if win != BRWIN_DONE:
        add('window-outcome', None, 'expected window outcome 1, got %s' % ('no record' if win is None else hx(win)))
        return
    if case != 'alignment':
        need = txn.get('win-need')
        # A 16 KiB BAR subtotal rounds to 4 MiB beside the 8 MiB child span.
        add('rounded-need', None if need is None else need == 3 * X18_ALIGN,
            'win-need %s, expected 12 MiB' % ('missing' if need is None else hx(need)))
        parent = windows.get('usp') if target == 'dsp' else aperture
        have_ranges = parent is not None and all(name in windows for name in beside)
        add('bridge-bar', None if base is None or not have_ranges else
            base != 0 and parent[0] <= base < end <= parent[1]
            and all(windows[name][0] < windows[name][1] for name in beside),
            '16 KiB bridge BAR inside its parent with no window overlap')

    add('initial-numbering', txn['outcome'] == BRNUM_DONE, 'initial numbering outcome 1')
    logged = txn['windows']
    readback = {}
    for name in windows:
        fn = state[name]
        bdf = x98_uint(fn, 'bdf', 'BDF', limit=0xffff)
        if bdf is not None:
            readback[bdf] = fn['mem-window']
    complete = len(readback) == len(bridges)
    if (txn.get('duplicate-window') or (complete and logged.keys() - readback.keys())
            or any(logged[bdf] != readback[bdf] for bdf in logged.keys() & readback.keys())):
        matched = False
    else:
        matched = True if complete and logged.keys() == readback.keys() else None
    add('logged-bridge-windows', matched, 'one matching window record per bridge')
    usp = windows.get('usp')
    add('upstream-window', None if usp is None else aperture[0] <= usp[0] < usp[1] <= aperture[1],
        'upstream window inside the tunnel-port aperture')
    stock_size = fixture.get('nvme-bar-size')
    for bridge, ep, size in zip(bridges[1:], ('ep', 'ep2', 'ep3'), (stock_size, X18_ALIGN, X18_MIB)):
        fn = state.get(ep, {})
        base = x18_bar_base(fn) if fn.get('present') is True else None
        window = windows.get(bridge)
        contained = None
        if usp is not None and window is not None and base is not None and isinstance(size, int) and size > 0:
            contained = base != 0 and usp[0] <= window[0] <= base < base + size <= window[1] <= usp[1]
        add(ep + '-bar', contained, 'endpoint BAR inside its downstream bridge window')


X18_REOPEN = {'overlap': 'X18.5a', 'hide': 'X18.5b', 'active': 'X18.6a',
              'norestore': 'X18.6b', 'idswap': 'X18.7'}


def x98_uint(fields, *keys, limit=0xffffffff):
    if not isinstance(fields, dict):
        return None
    for key in keys:
        value = fields.get(key)
        if type(value) is int and 0 <= value <= limit:
            return value
    return None


def x98_function(state, name):
    group = state.get('functions') if isinstance(state, dict) else None
    fn = group.get(name) if isinstance(group, dict) else None
    return fn if isinstance(fn, dict) and fn.get('present') is not False else {}


def x18_replug_endpoint(serial):
    snap = snap_block(serial, 'replug')
    if snap_has(snap, ASM_NVME_ID):
        return True
    # A failed export can still produce both serial markers.
    head = '[HKEY_DYN_DATA\\CONFIG MANAGER\\ENUM\\'
    if devnode_keys(snap) and any(line.strip().upper().startswith(head) for line in snap):
        return False
    return None


def x18_reopen_checks(add, recs, phase, serial, ev, trace):
    case = ev.get('case')
    row = X18_REOPEN.get(case)
    if row is None:
        add('reopen-evidence', None, 'reopen variant missing')
        return
    port = x98_uint(ev.get('x18', {}), 'port', limit=0xffff)
    if (not ev.get('replugged') or ev.get('crashed') or port is None
            or phase is None or lossless(recs) is not True or lossless(phase) is not True):
        add(row, None, 'replug, tunnel port or lossless replug capture missing')
        return
    txn = next((t for t in brnum_txns(phase) if t['bdf'] == port and t['outcome'] not in (0, 2)), None)
    if txn is None:
        add(row, None, 'no retained-topology transaction on the tunnel port')
        return

    state = ev.get('x98_state')
    dsp = x98_function(state, 'dsp')
    dsp_bdf = x98_uint(dsp, 'bdf', 'BDF', limit=0xffff)
    outcome, win = txn['outcome'], txn['win']
    result = None
    if case == 'overlap':
        detail = 'expected INCONSISTENT at DSP2 with no bus-number write'
        if outcome == BRNUM_REOPENED:
            result = False
        elif outcome == BRNUM_INCONSISTENT:
            dsp2 = x98_uint(x98_function(state, 'dsp2'), 'bdf', 'BDF', limit=0xffff)
            usp = x98_uint(x98_function(state, 'usp'), 'bdf', 'BDF', limit=0xffff)
            bridges = {port, usp, dsp_bdf, dsp2}
            if len(bridges) == 4 and None not in bridges and txn.get('where') == dsp2:
                _, pci, _ = model_records(trace)
                # PCI-to-PCI Bridge Architecture Specification 1.2, sections 3.2.5.2-4.
                tested = any(op == 'read' and bdf == dsp2 and 0x18 <= off <= 0x1a
                             for _, op, _, bdf, off, _ in pci)
                written = any(op == 'write' and bdf in bridges and 0x18 <= off <= 0x1a
                              for _, op, _, bdf, off, _ in pci)
                if tested and not written:
                    result = True
    elif case == 'hide':
        detail = 'expected REOPENED after multiple tries with the NVMe in the replug devnodes'
        if outcome == BRNUM_REOPENED and 'seen' in txn:
            tries = txn['seen'] & 0xff
            endpoint = x18_replug_endpoint(serial)
            if tries > 1 and endpoint is True:
                result = True
            elif tries >= 1 and endpoint is False:
                result = False
    elif case == 'active':
        detail = 'expected ACTIVE at DSP with a seeded BAR and no BAR writes'
        counter = ('BAR-writes-while-MEM', 'bar-writes-while-mem', 'bar-writes-mem-on')
        count = x98_uint(dsp, *counter)
        before = x98_function(ev.get('x98_state_before'), 'dsp')
        baseline = x98_uint(before, *counter)
        # A zero cumulative count proves no writes while MEM was set. A
        # positive count needs a baseline to locate the writes in replug.
        delta = 0 if count == 0 and baseline is None else None
        if count is not None and baseline is not None:
            delta = count - baseline
        if delta is not None and delta > 0:
            result = False
        elif delta == 0 and win == BRWIN_ACTIVE and dsp_bdf is not None and txn.get('win-where') == dsp_bdf:
            bar0 = x98_uint(dsp, 'BAR0', 'bar0')
            bar1 = x98_uint(dsp, 'BAR1', 'bar1')
            seeded = bar0 is not None and (bar0 & ~15 or (bar0 & 6 == 4 and bar1))
            _, pci, _ = model_records(trace)
            dsp_bar_ops = {op for _, op, _, bdf, off, _ in pci
                           if bdf == dsp_bdf and 0x10 <= off <= 0x17}
            if seeded and dsp_bar_ops == {'read'}:
                result = True
    else:
        detail = ('expected ACCESS with UndoFailed and DSP MEM clear' if case == 'norestore' else
                  'expected ACCESS with UndoFailed and no DSP Command write after idswap')
        if x98_uint(state, 'trigger-count') == 1:
            if case == 'norestore':
                command = x98_uint(dsp, 'Command', 'command', 'cmd', limit=0xffff)
                # PCI Local Bus Specification 3.0, section 6.2.2.
                restored = None if command is None else bool(command & 2)
            else:
                writes = x98_uint(dsp, 'cmd-writes-after-idswap')
                restored = None if writes is None else writes > 0
            if restored is True:
                result = False
            elif (restored is False and win == BRWIN_ACCESS and txn.get('undone', 0) >> 16 >= 1
                  and dsp_bdf is not None and txn.get('win-where') == dsp_bdf):
                result = True
    add(row, result, detail)


def checks(leg, ring_text, serial_text, events=None, plug_ring_text=None, model_trace=""):
    """Every check of one leg. leg is a key of LEGS; ring_text the debug
    console's text of the read start; serial_text the COM1 text of the
    starts of the leg; events the host's own record (dict: plugged,
    unplugged: True once the host did it; crashed: QEMU ended on its own
    before the leg did); plug_ring_text the debug console's text read
    before the re-plug, so a re-plugging leg's plug and re-plug phases are
    judged apart. The x18place host evidence adds case and x18 to events.
    x18 carries the options readback, port BDF, aperture as [base, end),
    NVMe BAR size, and final x-x98-state when available.

    For x18reopen, case names the staged variant, replugged marks the
    cable replug and x18.port is the tunnel-port BDF. x98_state is the
    post-replug QOM x-x98-state dictionary. For active, x98_state_before
    is the optional pre-replug snapshot of the cumulative BAR counter.
    The trigger variants use their own one-shot DSP trigger (nth=1).
    For overlap and active, model_trace is the complete PCI config read
    and write trace from the replug boundary through the reading.
    """
    spec = LEGS[leg]
    ev = events or {}
    recs = ring_records(ring_text)
    plug_recs = replug_recs = None
    if spec.get('replug'):
        plug_recs, replug_recs = split_phases(ring_text, plug_ring_text)
    cs = []

    def add(name, ok, detail):
        cs.append([name, ok, detail])

    if leg == 'x18place':
        if plug_ring_text is not None:
            plug_recs, _ = split_phases(ring_text, plug_ring_text)
            if plug_recs is None:
                add('placement-capture', None, 'plug snapshot is not a prefix of the capture')
                return cs
        phase = recs if plug_recs is None else plug_recs
        x18_place_checks(add, last_start(phase) or phase, ev)
        return cs
    if leg == 'x18reopen':
        x18_reopen_checks(add, recs, replug_recs, serial_text, ev, model_trace)
        return cs

    if spec.get('fault'):
        faults, accesses, inserts = model_records(model_trace)
        if ev.get('crashed'):
            add('guest-alive', 'RIG', 'QEMU exited before the capture')
        if leg == 'x21line':
            line_checks(add, serial_text, ev, faults, accesses, model_trace)
        else:
            route_checks(add, ring_text, serial_text, ev, faults, accesses, inserts)
        return cs

    # --- the install (NT: by Have Disk and Update, guest/CMLEG.CMD) -------
    if spec['family'] == 'nt':
        lv = install_level(serial_text, 'nhi')
        if lv is None:
            add('install-nhi', None, 'no "CM INST nhi errorlevel" line was sent')
        else:
            # RDCUDEV havedisk: 0 installed, 3 installed and a restart is
            # needed (tests/guests/rdcu-nt/guest/rdcudev.c).
            add('install-nhi', lv in (0, 3), 'RDCUDEV havedisk (then update) rdcucm.inf errorlevel %d' % lv)
        lv = install_level(serial_text, 'ports')
        if lv is None:
            add('install-ports', None, 'no "CM INST ports errorlevel" line was sent')
        else:
            add('install-ports', lv in (0, 3), 'RDCUDEV update rdcucmf.inf errorlevel %d' % lv)
    else:
        lv = install_level(serial_text, 'copy')
        if lv is None:
            add('install-staged', None, 'no "CM INST copy errorlevel" line was sent')
        else:
            add('install-staged', lv == 0, 'the INF and image copied for the wizard, errorlevel %d' % lv)

    # --- the driver's log -------------------------------------------------
    full = lossless(recs)
    if not recs:
        add('log-read', None, 'the debug console held no record: the log was not emitted (RdcUsbCmLogDebugView), '
                              'or the image is not the qemu flavour, or the driver did not start')
    elif full is None:
        add('log-read', None, '%d records, but no flush.dropped or flush.truncated record: '
                              'a capture that cannot say it lost nothing' % len(recs))
    elif not full:
        add('log-read', None, '%d records, but the capture lost some (flush.dropped or flush.truncated is not 0)'
                              % len(recs))
    else:
        add('log-read', True, '%d records, nothing dropped or truncated' % len(recs))
    complete = bool(recs) and full is True

    starts = values(recs, 'cm.start')
    if not starts:
        add('driver-started', False if recs else None, 'no cm.start record')
    else:
        add('driver-started', True, 'cm.start=%s (the last)' % hx(starts[-1]))
    cfg = values(recs, 'cm.cfg.ids')
    want_ids = spec.get('cfg_ids', NHI_CFG_IDS)
    if not cfg:
        add('controller', None, 'no cm.cfg.ids record (the controller\'s own ids, read from its configuration space)')
    else:
        add('controller', cfg[-1] == want_ids,
            'cm.cfg.ids=%s (want %s: device %04X, vendor %04X)' % (hx(cfg[-1]), hx(want_ids),
                                                                   want_ids >> 16, want_ids & 0xFFFF))
    facts = values(recs, 'cm.plat.facts')
    want = spec['facts']
    if not facts:
        # Missing is a failure only on a capture that lost nothing: on a
        # lossy one the record may be the one that was dropped.
        add('platform-facts', False if complete else None,
            'no cm.plat.facts record (want %s)' % hx(want)
            + ('' if complete else ' (the capture is not known to be whole)'))
    else:
        bad = sorted(set(f for f in facts if f != want))
        add('platform-facts', not bad,
            'cm.plat.facts %s, %d record(s)%s' % (
                hx(facts[-1]), len(facts), '' if not bad else '; not %s: %s' % (hx(want), ', '.join(hx(b) for b in bad))))

    if spec.get('route') == 'u4':
        u4_checks(add, spec, recs, serial_text, ev, complete, plug_recs, replug_recs)
        if ev.get('crashed'):
            add('no-crash', False, 'QEMU ended before the leg did')
        return cs

    # The start's outcome, for the last start: the firmware connection
    # manager's route (Alpine Ridge) binds the client and then says
    # driver-ready; cm.failed is the failure after activation, cm.inert
    # the refusals before it.
    run = last_start(recs)
    if not run:
        add('client-ready', None if not recs else False, 'no cm.start record')
    else:
        binds = values(run, 'cm.bind')
        ready = values(run, 'cm.driver-ready')
        failed = values(run, 'cm.failed')
        inert = values(run, 'cm.inert')
        if failed:
            add('client-ready', False, 'cm.failed=%s after the last start' % ', '.join(hx(f) for f in failed))
        elif binds and binds[-1] == 0 and ready:
            add('client-ready', True, 'cm.bind=00000000 and cm.driver-ready=%s after the last start' % hx(ready[-1]))
        elif inert:
            add('client-ready', False, 'cm.inert=%s after the last start and no bind and driver-ready' % hx(inert[-1]))
        else:
            add('client-ready', None, 'the last start has no cm.bind=00000000 and cm.driver-ready yet '
                                      '(bind %s, ready %s)' % (hx(binds[-1]) if binds else 'none', 'yes' if ready else 'no'))
    failed_all = values(recs, 'cm.failed')
    add('no-failure', ((not failed_all) if complete else (False if failed_all else None)) if recs else None,
        ('no cm.failed record' if not failed_all else 'cm.failed=%s' % ', '.join(hx(f) for f in failed_all))
        + ('' if complete or failed_all else ' (the capture is not known to be whole)'))

    if spec['family'] == 'nt':
        # The filter role: a child filter whose start completed (cm.chain.start,
        # CmRegChainNote with CM_CHAIN_EV_START, rdcu_cm_filt.c). A port the
        # driver only discovered (cm.reenum.member) or an attach attempt
        # (cm.chain.attach) is not that.
        started = values(recs, 'cm.chain.start')
        add('filter-role', (True if started else None) if recs else None,
            ('%d cm.chain.start records (a child filter started)' % len(started)) if started
            else 'no cm.chain.start record')
        if spec['verbosity'] >= 4:
            # An address record is written at level 4 alone: one of another
            # kind (an attach's or an id's) is the proof that the level took
            # (the INF's value is written over an earlier one, but the level
            # is read here and not assumed).
            seen4 = names(recs, ('cm.chain.attach.pdo', 'cm.chain.id.pdo'))
            kept = names(recs, ('cm.kept.pdo',))
            if not recs:
                add('no-kept-child', None, 'no log')
            elif kept:
                add('no-kept-child', False, '%d cm.kept.pdo record(s)' % len(kept))
            elif not seen4:
                add('no-kept-child', None, 'no address record of any kind in the log: level 4 is not shown to be on')
            elif not complete:
                add('no-kept-child', None, 'no cm.kept.pdo record, but the capture is not known to be whole')
            else:
                add('no-kept-child', True, 'no cm.kept.pdo record, with %d other address records (level 4 on)' % len(seen4))

        # The devices, by RDCUDEV tree.
        t0 = tree(serial_text, 'b0')
        if t0 is None:
            add('nhi-started', None, 'no whole device tree "b0" was read')
        else:
            f = find_id(t0, NHI_ID)
            if f is None:
                add('nhi-started', None, 'the NHI is not in the tree')
            else:
                add('nhi-started', None if f[1] is None else f[1] == 0,
                    '%s problem %s' % (f[0], '-' if f[1] is None else f[1]))
        if spec['plug']:
            if not ev.get('plugged'):
                add('device-appears', None, 'the enclosure was not plugged')
            else:
                t1 = tree(serial_text, 'plug')
                if t0 is None or t1 is None:
                    add('device-appears', None, 'a whole tree before (b0) and after (plug) the plug is needed')
                elif find_id(t1, NHI_ID) is None:
                    add('device-appears', None, 'the tree after the plug does not list the NHI: not read whole')
                elif find_id(t0, NVME_ID) is not None:
                    add('device-appears', False, 'the NVMe 1B36:0010 was in the tree before the plug: %s' % find_id(t0, NVME_ID)[0])
                else:
                    f = find_id(t1, NVME_ID)
                    add('device-appears', f is not None,
                        'the NVMe 1B36:0010 is not in the tree after the plug' if f is None
                        else 'absent before, %s after (problem %s)' % (f[0], '-' if f[1] is None else f[1]))
        if spec.get('nvme') and spec['plug']:
            # The tunnelled drive used (guest/CMLEG.CMD instnvme): NVMENT 3.3 installed on it where the
            # system has no NVMe driver of its own (2000, XP, Vista, 7), Windows' own stornvme on 8 to 10;
            # the volume of the enclosure's disk (its TESTDATA.BIN) found, the file copied on the drive
            # and the copy compared with it byte for byte.
            nv = [l.strip() for l in (serial_text or '').splitlines() if l.strip().startswith('CM NVME ')]
            if not ev.get('plugged') or not any(l.startswith('CM NVME END') for l in nv):
                add('nvme-volume', None, 'the NVMe step did not run to its end')
                add('nvme-write-read', None, 'the NVMe step did not run to its end')
            else:
                drv = [l for l in nv if l.startswith('CM NVME DRIVE ')]
                add('nvme-volume', bool(drv), drv[-1] if drv else 'no volume with TESTDATA.BIN appeared: ' +
                    '; '.join(l for l in nv if l.startswith(('CM NVME DRIVER', 'CM NVME NONE')))[:300])
                wr = [l for l in nv if l.startswith('CM NVME WRITE ')]
                add('nvme-write-read', (wr[-1].split()[3] == 'ok') if wr else False,
                    wr[-1] if wr else 'no write was made')
        if spec['unplug']:
            if not ev.get('unplugged'):
                add('device-pulled', None, 'the enclosure was not pulled')
            else:
                t1 = tree(serial_text, 'plug')
                t2 = tree(serial_text, 'pull')
                if t2 is None or t1 is None:
                    add('device-pulled', None, 'a whole tree after the plug and after the pull is needed')
                elif find_id(t2, NHI_ID) is None:
                    add('device-pulled', None, 'the tree after the pull does not list the NHI: not read whole')
                elif find_id(t1, NVME_ID) is None:
                    add('device-pulled', None, 'the NVMe was not in the tree before the pull')
                else:
                    f = find_id(t2, NVME_ID)
                    add('device-pulled', f is None,
                        'the NVMe is gone from the tree after the pull' if f is None else '%s still listed' % f[0])
    else:
        # 98 SE and ME: the NHI role alone. The filter INF is never given
        # the ports (the leg copies rdcucm.inf only), and the driver's
        # filter role does not run (cmAddDevice: RdcuPlatIsVmm).
        chain = names(recs, ('cm.chain.start', 'cm.chain.attach', 'cm.chain.reattach', 'cm.chain.bind'))
        if not recs:
            add('no-filter-role', None, 'no log')
        elif chain:
            add('no-filter-role', False, 'filter records: ' + ', '.join(sorted(set(chain))))
        elif not complete:
            add('no-filter-role', None, 'no filter record, but the capture is not known to be whole')
        else:
            add('no-filter-role', True, 'no cm.chain.start, cm.chain.attach, cm.chain.reattach or cm.chain.bind record')
        snap = lines_between(serial_text, 'CM SNAP BEGIN', 'CM SNAP END')
        if snap is None:
            add('devnodes-read', None, 'no whole "CM SNAP" block was sent')
        else:
            # regedit's export of HKEY_DYN_DATA\Config Manager\Enum: a
            # section per devnode, each with a HardWareKey value. A header
            # alone, or error text, is not a snapshot.
            head = '[HKEY_DYN_DATA\\CONFIG MANAGER\\ENUM\\'
            nodes = [l for l in snap if l.strip().upper().startswith(head)]
            keys = [l for l in snap if l.strip().upper().startswith('"HARDWAREKEY"=')]
            add('devnodes-read', bool(nodes) and bool(keys),
                '%d devnode sections, %d HardWareKey lines' % (len(nodes), len(keys)))
    if ev.get('crashed'):
        add('no-crash', False, 'QEMU ended before the leg did')
    return cs


def verdict(cs):
    """Prefer a proved FAIL, then a RIG fault, then incomplete evidence."""
    bad = [c[0] for c in cs if c[1] is not True]
    if not bad:
        return 'PASS', []
    if any(c[1] is False for c in cs):
        return 'FAIL', bad
    if any(c[1] == 'RIG' for c in cs):
        return 'RIG', bad
    return 'INCOMPLETE', bad
