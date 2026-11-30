"""The checks of a reading of the connection manager rdcucm.sys on usb4-emu's
Thunderbolt host model (README.md; design record 0025, section 9, stage 5;
the legs L1 to L6 of task 2.12), read on the host from what the guest and
the emulator wrote. Pure: no guest, no file. Python 3, standard library only.

  checks(leg, ring_text, serial_text, events) -> [[name, ok, detail], ...]
  verdict(cs) -> ('PASS' | 'FAIL' | 'INCOMPLETE', [names not passed])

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
BRNUM_REOPENED = 12     # a stopped chain's windows and lines set up again
BRWIN_DONE = 1          # every bridge's window written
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
    Returns [dict(bdf, outcome, win, irq, counts), ...]."""
    txns = []
    cur = None
    for (n, v) in recs:
        if n == 'cm.brnum.9x.outcome':
            if cur is not None:
                txns.append(cur)
            cur = {'bdf': v >> 8, 'outcome': v & 0xFF, 'win': None, 'irq': None, 'counts': None}
        elif n == 'cm.brnum.9x.win-outcome' and cur is not None:
            cur['win'] = v
        elif n == 'cm.brnum.9x.irq' and cur is not None:
            cur['irq'] = v
        elif n == 'cm.brnum.9x.irq-counts' and cur is not None:
            cur['counts'] = v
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

    prof = note('cm.profile')
    if not prof:
        add('usb4-profile', False if complete else None, 'no cm.profile record (want %s)' % hx(PROFILE_USB4))
    else:
        add('usb4-profile', prof[-1] == PROFILE_USB4,
            'cm.profile=%s (want %s: the USB4 software CM)' % (hx(prof[-1]), hx(PROFILE_USB4)))

    if spec['family'] == '9x':
        bn = note('cm.bridge.numbering')
        if not bn:
            add('bridge-numbering', False if complete else None, 'no cm.bridge.numbering record')
        else:
            v = bn[-1]
            ok = (v & 0xFF) == 1 and (v & 0x100) and not (v & 0x200)
            add('bridge-numbering', ok,
                'cm.bridge.numbering=%s (numbering on and found, not refused)' % hx(v))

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

        snap = snap_block(serial, 'plug')
        if snap is None:
            add('devnodes-read', None, 'no whole "CM SNAPU plug" block was sent')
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


def checks(leg, ring_text, serial_text, events=None, plug_ring_text=None):
    """Every check of one leg. leg is a key of LEGS; ring_text the debug
    console's text of the read start; serial_text the COM1 text of the
    starts of the leg; events the host's own record (dict: plugged,
    unplugged: True once the host did it; crashed: QEMU ended on its own
    before the leg did); plug_ring_text the debug console's text read
    before the re-plug, so a re-plugging leg's plug and re-plug phases are
    judged apart."""
    spec = LEGS[leg]
    ev = events or {}
    recs = ring_records(ring_text)
    plug_recs = replug_recs = None
    if spec.get('replug'):
        plug_recs, replug_recs = split_phases(ring_text, plug_ring_text)
    cs = []

    def add(name, ok, detail):
        cs.append([name, ok, detail])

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
    """('PASS', []) when every check is True; ('FAIL', names) when one is
    False; ('INCOMPLETE', names) when none is False and some is None."""
    bad = [c[0] for c in cs if c[1] is not True]
    if not bad:
        return 'PASS', []
    if any(c[1] is False for c in cs):
        return 'FAIL', bad
    return 'INCOMPLETE', bad
