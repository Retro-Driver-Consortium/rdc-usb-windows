"""The x98sim legs: what each start's machine carries, which model switch
the host sets and when, and what it samples. Pure data and functions, so
the judge and the self-test read the same table the runner uses.
README.md says why each leg is built as it is."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

XH = '/machine/peripheral/xh'
XH_CORE = XH + '/xhci-core'
HUB3 = '/machine/peripheral/xhub3'
HUB_CONTAINER = '6f0d2b4e-8a31-4c7e-9b52-1d3a5c7e9f20'
SYSTEMS = ('xp', '7', '764')
S98 = SYSTEMS + ('98se',)
NT_X86 = ('xp',)

# Core command budgets (rdc-usb-core xhci_hw.h:1075-1149, xhci_cmd.c:612-626):
# the backstop is the start's command timeout + 3 x 5,000 ms + 12,000 ms.
TIMEOUT_DEFAULT_MS = 5000
TIMEOUT_LONG_MS = 60000


def age_ms(timeout_ms):
    return timeout_ms + 3 * 5000 + 12000


# The watchdog's abort rungs (core xhci_hw.h:1076-1087; xhci_cmd.c:1872-1930):
# 5,000 ms after the abort, a ring still running (CRR) asks the controller
# reset; a stopped ring with no event waits at most two more intervals.
COMMAND_ABORT_MS = 5000
COMMAND_ABORT_WAITS = 2


# The injection the x2 legs fire: XHCI_INJ_BULK_STOP (core xhci_inj.h:98), a
# real Stop Endpoint on the next bulk IN TD of a device, through the
# production command engine (xhci_testctl.c:2524-2558, HcdThreadCommandRaw).
BULK_STOP = (0x15, 0, 0)
# s1stop: fault 1A in the key at the start. The core takes the start's value
# as already seen (xhci_testctl.c:98, xhci_inj.c:13-29), so it never fires;
# the s1uas test driver only waits for the fault byte to read 1A.
S1_BASELINE = 0x011A0000

X2_TRACES = ['usb_xhci_stop_ep_held', 'usb_xhci_stop_ep_released',
             'usb_xhci_abort_ignored', 'usb_xhci_mfindex', 'usb_xhci_reset']
X2_COUNTERS = [(XH, 'stop-ep-held'), (XH, 'abort-ignored'), (XH, 'mfindex-reads')]
ROOT_TRACES = ['usb_xhci_port_reset', 'usb_xhci_link_fail', 'usb_xhci_link_disable',
               'usb_xhci_link_fallback', 'usb_xhci_link_rearm', 'usb_xhci_reset']
ROOT_COUNTERS = [(XH, 'x-link-fails'), (XH, 'x-link-disables'), (XH, 'x-link-fallbacks')]
HUB_TRACES = ['usb_hub3_port_reset', 'usb_hub3_reset_done', 'usb_hub3_ss_flap',
              'usb_hub3_ss_disable', 'usb_hub3_link_fault', 'usb_hub3_set_port_feature']
HUB_COUNTERS = [(HUB3, 'x-warm-resets'), (HUB3, 'ss-flap-fails'),
                (HUB3, 'ss-disable-rejected'), (HUB3, 'ss-disable-accepted')]


def _x2(name, brief, row, timeout, mfindex, abort_hold, note, steps):
    arm = [('set', XH, 'x-stop-ep-hold', 1)]
    if mfindex:
        arm.append(('set', XH, 'x-mfindex', mfindex))
    if abort_hold:
        arm.insert(1, ('set', XH, 'x-abort-hold', True))
    # Both switches end where the leg's last expected line appears, or at
    # the bound; the guest's own "end" asks the same again.
    restore = [('set', XH, 'x-mfindex', 'real'), ('set', XH, 'x-abort-hold', False)]
    last = (r'requesting controller reset|abort did not complete' if abort_hold
            else r'outstanding past every watchdog interval - aborting|timed out, aborting')
    return dict(name=name, brief=brief, row=row, kind='xsim', steps=steps, fire=BULK_STOP,
                values={'RdcUsbXhciCommandTimeoutMs': timeout}, systems=SYSTEMS,
                xhci={}, arm=arm, clear=restore, end=restore,
                react=[dict(dbg=last, do=restore, after=15.0),
                       dict(armed_for=240.0, do=restore)],
                counters=X2_COUNTERS, traces=X2_TRACES, mfindex=mfindex or 'real',
                timeout_ms=timeout, abort_hold=abort_hold, note=note)


# The command-age rung (XhciControllerHealthPoll) cannot come first for the
# injection's Stop: the health poll runs only in the controller thread's
# pre-pass (core xhci_ctl.c:641-651, from xhci_adapt.c:1414), and that thread
# is the one waiting for the Stop (xhci_testctl.c xhciTestSend ->
# HcdThreadCommandRaw -> the wait at xhci_enumctl.c:555-700). No poll runs
# while it waits, so x2abort and x2reset read the ordinary watchdog ladder
# (xhci_cmd.c:1813-1930). README.md, "Limit: the age rung".
LEGS = [
    _x2('x2abort', 'x2-cmdage-abort', 'X2.2', TIMEOUT_LONG_MS, None, False,
        'held Stop Endpoint, abort answered: the watchdog abort at the set timeout', 'x2wd'),
    _x2('x2reset', 'x2-cmdage-reset', 'X2.2', TIMEOUT_LONG_MS, None, True,
        'held Stop Endpoint, abort ignored: the watchdog abort, then its controller reset', 'x2wd'),
    # The age ladder's own legs (33d627008's x2abort and x2reset): RIG
    # (NOT-REACHED) on this core, PASS once a core fix lets the abort come
    # before the watchdog. Not submitted until that fix is in a package.
    dict(_x2('x2ageab', 'x2-age-abort', 'X2.2', TIMEOUT_LONG_MS, 'scale:8', False,
             'held Stop Endpoint, abort answered: the age rung before the watchdog', 'x2age'),
         expected='RIG'),
    dict(_x2('x2agers', 'x2-age-reset', 'X2.2', TIMEOUT_LONG_MS, 'scale:8', True,
             'held Stop Endpoint, abort ignored: the age rung, then reset at the second', 'x2age'),
         expected='RIG'),
    _x2('x2pcfrz', 'x2-pollclock', 'X2.3', TIMEOUT_DEFAULT_MS, 'frozen', True,
        'frozen MFINDEX: the backstop must stay silent; the watchdog recovers', 'x2'),
    dict(name='x2ppcsc', brief='x2-ppcsc', row='X2.4', kind='xsim', steps='x2ppcsc',
         values={}, systems=SYSTEMS, xhci={},
         arm=[('set', XH, 'x-pp-csc', 0xF)], clear=[], end=[('set', XH, 'x-pp-csc', 0)], react=[],
         counters=[(XH, 'pp-csc-latched'), (XH, 'csc-acked')],
         traces=['usb_xhci_pp_csc', 'usb_xhci_csc_acked', 'usb_xhci_reset', 'usb_xhci_run',
                 'usb_xhci_stop'],
         stick_port='1', note='controller stopped and started with the quiesced storage fixture on port 1'),
    dict(name='x2noprc', brief='x2-noprc', row='X2.6', kind='xsim', steps='x2noprc',
         values={}, systems=SYSTEMS, xhci={},
         arm=[('set', XH, 'x-no-prc', 0x4)], clear=[('set', XH, 'x-no-prc', 0)], end=[], react=[],
         counters=[(XH, 'prc-suppressed')], traces=['usb_xhci_no_prc', 'usb_xhci_port_reset'],
         note='stick hot-plugged on root port 3 with PRC suppressed'),
    dict(name='x2noprb', brief='x2-noprc', row='X2.6', kind='xsim', steps='x2noprb',
         values={}, systems=SYSTEMS, xhci={}, stick_at_boot=True,
         boot=[(10.0, [('set', XH, 'x-no-prc', 0x4)])],
         arm=[], clear=[('set', XH, 'x-no-prc', 0)], end=[], react=[],
         counters=[(XH, 'prc-suppressed')], traces=['usb_xhci_no_prc', 'usb_xhci_port_reset'],
         note='stick attached at power-on, PRC suppressed from 10 s'),
]

# The link keep (core xhci_enumctl.c:5205-5216 and 7340-7344 -> xhci_cfgctl.c:
# 5595-5601 -> 5483 -> xhci_enumctl.c:2710-2808) readdresses a retained slot
# when a started one-interface UAS drive with a serial loses its SuperSpeed
# link (xhci_enum.c:717-751). usb-uas behind the USB 3 hub: the hub's link
# fault is settable at run time, x-link-fail is not.
LEGS.append(dict(
    name='xl7keep', brief='xl7-strict', row='XL.7', kind='xsim', steps='xl7keep',
    values={}, systems=SYSTEMS,
    xhci={'p3': 4, 'x-split-ports': 'on', 'x-route-check': 'on', 'x-slot-strict': 'on'},
    devices=['usb-hub3,id=xhub3,bus=xh.0,port=4,container-id=' + HUB_CONTAINER,
             'usb-hub,id=xhub2,bus=xh.0,port=8,tt=single,container-id=' + HUB_CONTAINER],
    uas_port='4.1', uas_fat=True, arm=[('set', HUB3, 'x-link-fault', '1')], clear=[], end=[], react=[],
    counters=[(XH, 'slot-strict-refused'), (HUB3, 'x-link-faults'), (HUB3, 'x-warm-resets')],
    traces=['usb_xhci_slot_strict', 'usb_xhci_slot_address', 'usb_xhci_slot_reset',
            'usb_hub3_link_fault', 'usb_hub3_port_reset'],
    note='strict slot states; the link of the UAS drive dropped once: link keep readdress'))

# The frozen model's flap still drops to RxDetect. Keep the names for
# saved readings until the model can inject SS.Inactive after training.
for _mode in ('flap', 'inactive'):
    for _fb in (1, 0):
        LEGS.append(dict(
            name='x29r%d%s' % (_fb, _mode[0]), brief='x29-rootflap', row='X29.1', kind='xsim',
            steps='x29r', values={'RdcUsbSsFlapFallback': _fb},
            systems=S98 if _mode == 'inactive' else SYSTEMS,
            xhci={'p3': 4, 'x-link-fail': '3:0:' + _mode}, arm=[], clear=[], end=[], react=[],
            counters=ROOT_COUNTERS, traces=ROOT_TRACES + ['usb_xhci_port_link'],
            fallback=_fb, mode=_mode,
            note='SuperSpeed stick on root port 3, link %s for ever, fallback %d' % (_mode, _fb)))

for _name, _reject in (('x29hub', 0), ('x29hd1', 1), ('x29hd3', 3)):
    _arm = [('set', HUB3, 'x-ss-flap', '1:8')]
    if _reject:
        _arm.append(('set', HUB3, 'x-ss-disable-reject', _reject))
    _arm.append(('set', HUB3, 'x-link-fault', '1'))
    LEGS.append(dict(
        name=_name, brief='x29-hubdisable' if _reject else 'x29-hubflap',
        row='X29.3' if _reject else 'X29.2', kind='xsim', steps='x29hub',
        values={'RdcUsbSsFlapFallback': 1}, systems=S98,
        xhci={'p3': 4, 'x-split-ports': 'on', 'x-route-check': 'on'},
        devices=['usb-hub3,id=xhub3,bus=xh.0,port=4,container-id=' + HUB_CONTAINER,
                 'usb-hub,id=xhub2,bus=xh.0,port=8,tt=single,container-id=' + HUB_CONTAINER],
        stick_port='4.1', arm=_arm, clear=[], end=[],
        # The model has no USB 2.0 fallback (docs/qmodels-x98sim.md): the
        # host moves the stick to the USB 2.0 half once SS.Disabled is
        # carried out, as a device would.
        react=[dict(ctr=(HUB3, 'ss-disable-accepted'), at_least=1,
                    do=[('migrate', 'stick', '8.1')])],
        counters=HUB_COUNTERS, traces=HUB_TRACES, reject=_reject, expected='PASS',
        note='stick behind a USB 3 hub on downstream port 1, link fault, %d SS.Disabled refused'
             % _reject))

LEGS.append(dict(
    name='x29ones', brief='x29-ones', row='X29.4', kind='xsim', steps='x29ones',
    values={'RdcUsbSsFlapFallback': 1}, systems=S98,
    xhci={'p3': 4, 'x-link-fail': '3:0:inactive'},
    arm=[('set', XH, 'x-portsc-ones-reads', 0), ('set', XH, 'x-portsc-ones', 0x4)],
    clear=[('set', XH, 'x-portsc-ones', 0)], end=[('set', XH, 'x-portsc-ones', 0)],
    react=[dict(dbg=r'PORTSC unreadable, recovery', do=[('set', XH, 'x-portsc-ones', 0)],
                after=2.0),
           dict(armed_for=150.0, do=[('set', XH, 'x-portsc-ones', 0)])],
    counters=ROOT_COUNTERS + [(XH, 'portsc-ones-reads'), (XH, 'portsc-ones-writes')],
    traces=ROOT_TRACES + ['usb_xhci_port_link', 'usb_xhci_portsc_ones'], fallback=1, mode='inactive',
    note='root fallback hold, then the held SuperSpeed port reads all ones'))

LEGS.append(dict(
    name='s1stop', brief='s1-stopfail', row='S1', kind='xsim', steps='s1stop',
    values={'RdcUsbQemuInject': S1_BASELINE}, systems=NT_X86, needs=('s1uas',),
    xhci={'p3': 4}, uas_port='4',
    arm=[], clear=[], end=[('set', XH, 'x-stop-ep-fail', '')],
    # Armed once s1uas.sys has its stream IN parked: no Stop of a stream
    # endpoint can come before that one.
    react=[dict(dbg=r'SU PENDING', do=[('set', XH, 'x-stop-ep-fail', '4:streams')])],
    counters=[(XH, 'stop-ep-failed')], traces=['usb_xhci_stop_ep_failed', 'usb_xhci_reset'],
    # One processor: s1uas.sys and rdcuxhci.sys both write port 0xE9, each
    # under its own lock, and on two processors their lines interleave
    # byte by byte (the S1 rig's run_s1.py did the same).
    smp=1,
    note='UAS stream IN parked, four Stops answered Context State Error, ABORT_PIPE'))

# ------------------------------------------------------------ G2: UAS streams and IUs
#
# One drive: QEMU's usb-uas-storejet (174C:5106, Bulk-Only alt 0, UAS alt 1)
# at SuperSpeed on root port 4, with a FAT image of its own (a disk signature
# of its own) holding TESTDATA.BIN and fresh files XREAD1..6.BIN, so every
# copy from it is a read the drive serves. The package's rdcuas.sys is put
# on it. The driver log ring is on (RdcUsbLogVerbosity 2; the ring needs
# 2, core xhci_log.c:395, xhci_log.h:280), and the leg's ring and UAS
# records come back in the USB Tree's report.
SJ = '/machine/peripheral/xsj'
G2_VALUES = {'RdcUsbLogVerbosity': 2}
G2_COUNTERS = [(XH, 'stream-orphan-events'), (XH, 'set-deq-failed'), (XH, 'stream-sibling-bad'),
               (XH, 'stop-ep-held'), (SJ, 'data-commands'), (SJ, 'datahold-held'),
               (SJ, 'ata-refused')]
G2_TRACES = ['usb_xhci_stream_orphan', 'usb_xhci_set_deq_failed', 'usb_xhci_stream_sibling_bad',
             'usb_xhci_stop_ep_held', 'usb_uas_storejet_datahold', 'usb_uas_storejet_ata_refuse',
             'usb_xhci_reset', 'usb_xhci_ep_set_dequeue']


def _g2(name, brief, row, steps, note, arm=(), values=None, sj_props='', replug=None,
        expected='PASS', systems=SYSTEMS, **extra):
    leg = dict(name=name, brief=brief, row=row, kind='xsim', steps=steps, g2=True,
               values=dict(G2_VALUES, **(values or {})), systems=systems,
               xhci={'p3': 4}, storejet=True, sj_props=sj_props,
               arm=list(arm), clear=[], end=[], react=[],
               counters=G2_COUNTERS, traces=G2_TRACES, expected=expected, note=note)
    if replug is not None:
        leg['unplug'] = [('unplug',)]
        leg['replug'] = [('replug', replug)]
    leg.update(extra)
    return leg


def _orphan(spec):
    return [('set', XH, 'x-stream-orphan-event', spec)]


def _hold_next(**props):
    acts = [('set', SJ, 'inject-datahold-' + k.replace('_', '-'), v) for k, v in sorted(props.items())]
    return acts + [('set_next', SJ, 'inject-datahold-at')]


LEGS += [
    _g2('g221ring', 'x22-orphan', 'X22.1', 'g2drain', 'Babble on data-in, pointer on the stream ring '
        'inside no TD: the endpoint drained', arm=_orphan('3:data-in:1:ring'), cc=0x03, drain=True),
    _g2('g222hi', 'x22-orphan-hi', 'X22.2', 'g2drain', 'the same with the pointer\'s high dword 1: '
        'refused as foreign and drained', arm=_orphan('3:data-in:1:hi'), cc=0x03, drain=True),
    _g2('g241s34', 'x24-status', 'X24.1', 'g2drain', 'Invalid Stream ID on the status pipe, no '
        'pointer: drained', arm=_orphan('34:status:1'), cc=0x22, drain=True),
    _g2('g241s10', 'x24-status', 'X24.1', 'g2drain', 'Invalid Stream Type on the status pipe, no '
        'pointer: drained', arm=_orphan('10:status:1:zero'), cc=0x0A, drain=True),
    _g2('g241r10', 'x24-status-ring', 'X24.1', 'g2div', 'Invalid Stream Type with a ring pointer: '
        'the core refuses code 10 and cycles the device (the known divergence)',
        arm=_orphan('10:status:1:ring'), cc=0x0A, divergence=True, expected='KNOWN-DIVERGENCE',
        systems=S98, sj_hot=True),
    _g2('g243deq', 'x24-setdeq', 'X24.3', 'g2deq', 'Set TR Dequeue refused three times, the '
        'endpoint restarted each time: one device cycle, no controller reset',
        arm=[('set', XH, 'x-set-deq-fail-restart', True), ('set', XH, 'x-set-deq-fail', 3)]
        + _orphan('6:data-in:1:ring'), deq=True),
    _g2('g2612rp', 'x26-sibling', 'X26.12', 'g2sib', 'a cancel\'s sibling stream moved off its '
        'ring, repair on: given up, the device alone cycled, no sibling rewind',
        arm=[('set', XH, 'x-stream-sibling-bad', 1)] + _hold_next(sense='0B/00/00'), sibling=1),
    _g2('g2612r0', 'x26-sibling', 'X26.12', 'g2sib', 'the same with repair off: noted, no cycle, '
        'no rewind', values={'RdcUsbXhciStreamDequeueRepair': 0},
        arm=[('set', XH, 'x-stream-sibling-bad', 1)] + _hold_next(sense='0B/00/00'), sibling=0),
    _g2('g266abt', 'x26-fastreset', 'X26.6', 'g2fast', 'FastReset: answered ABORT TASK, a second '
        'timeout with no progress, the device reset at once',
        replug={'inject-delay-count': 2, 'inject-delay-ms': 70000},
        arm=[('set_next', SJ, 'inject-delay-at')],
        fast=1, traces=G2_TRACES + ['usb_uas_tmf_abort_task', 'usb_uas_response',
                                  'usb_uas_command', 'usb_xhci_xfer_start', 'usb_xhci_xfer_success']),
    _g2('g266can', 'x26-fastreset', 'X26.6', 'g2fast', 'FastReset: a CHECK CONDITION final IU '
        'whose data cancel stays pending 5 s (its Stop Endpoint held)',
        values={'RdcUsbXhciCommandTimeoutMs': TIMEOUT_LONG_MS}, replug={},
        arm=[('set', XH, 'x-stop-ep-hold', 1)] + _hold_next(sense='0B/00/00'), fast=2),
    _g2('g268gd', 'x26-final', 'X26.8', 'g2final', 'a GOOD final IU with its data never served: '
        'final-IU timeout, then the device reset', arm=_hold_next(), final=True),
    _g2('g269st', 'x26-giveup', 'X26.9', 'g2giveup', 'reads held after every reset: three '
        'ineffective resets, then the drive given up and its commands failed',
        arm=_hold_next(dir='in', sticky=True), giveup=True),
    _g2('g269wr', 'x26-giveup', 'X26.9', 'g2giveup', 'the same with writes succeeding between '
        'the resets: the other direction clears only its own streak',
        arm=_hold_next(dir='in', sticky=True), giveup=True, writes=True,
        traces=G2_TRACES + ['usb_xhci_xfer_start', 'usb_xhci_xfer_success']),
    _g2('g2610at', 'x26-ata', 'X26.10', 'g2ata', 'ATA PASS-THROUGH refused once, the repeat '
        'answered by the class driver from its record', arm=[('set', SJ, 'inject-ata-refuse', True)],
        ata=True),
]

XL12_TONES = (440, 880)
XL12_RECOVERY_S = 60
LEGS.append(dict(name='xl12', brief='xsim-xl12', row='XL.12', kind='xsim',
                 steps='xl12', values={'RdcUsbLogVerbosity': 2}, systems=NT_X86,
                 audio=True, counters=[(XH, 'iso-stop-interior')],
                 traces=['usb_xhci_iso_stop_interior', 'usb_xhci_iso_stop_skip', 'usb_xhci_ep_stop', 'usb_xhci_ep_state',
                         'usb_xhci_ep_disable'],
                 arm=[('set', XH, 'x-iso-stop-at', '2')],
                 note='two XP audio tones around a Stop Endpoint inside an isoch group'))

BY_NAME = dict((x['name'], x) for x in LEGS)
NAMES = tuple(x['name'] for x in LEGS)
BRIEF = {}
for _leg in LEGS:
    BRIEF.setdefault(_leg['brief'], []).append(_leg['name'])


def names(spec):
    """Leg names from a list of short or brief names; 'all' is every leg."""
    if spec in (None, '', 'all'):
        return list(NAMES)
    out = []
    for item in spec.split(','):
        item = item.strip()
        for n in BRIEF.get(item, [item]):
            if n not in BY_NAME:
                raise ValueError('no x98sim leg named %r' % item)
            if n not in out:
                out.append(n)
    return out


def xhci_device(leg):
    """The qemu-xhci option string of the leg's start."""
    props = [('id', 'xh'), ('p2', 4), ('p3', 0)]
    for k, v in sorted(leg.get('xhci', {}).items()):
        props = [p for p in props if p[0] != k] + [(k, v)]
    return 'qemu-xhci,' + ','.join('%s=%s' % (k, v) for k, v in props)


def stick_port(leg):
    return leg.get('stick_port', '3')


def describe(actions):
    out = []
    for a in actions:
        if a[0] == 'set':
            out.append('qom-set %s %s %r' % (a[1], a[2], a[3]))
        elif a[0] == 'migrate':
            out.append('device_del e0stick; device_add usb-storage on port %s' % a[2])
        elif a[0] == 'set_next':
            out.append('qom-set %s %s <qom-get data-commands + 1>' % (a[1], a[2]))
        elif a[0] == 'unplug':
            out.append('device_del xsj; wait for DEVICE_DELETED and guest drive disappearance')
        elif a[0] == 'replug':
            out.append('device_add usb-uas-storejet (same port, drive and serial)%s'
                       % ''.join(',%s=%s' % kv for kv in sorted(a[1].items())))
            out.append('qom-get xsj attached; attach and verify if needed; wait for guest mid I/O before arm')
        else:
            out.append(repr(a))
    return out


def qmp_script(leg):
    """The host's part of the leg, in words, for --print."""
    lines = []
    for delay, acts in leg.get('boot', []):
        lines += ['at QEMU start + %.0f s: %s' % (delay, x) for x in describe(acts)]
    if leg.get('fire'):
        lines.append('guest: regedit E0DATA\\F-%s.REG (RdcUsbQemuInject 0x%08X) 10 s after arm'
                     % (leg['name'], fire_value(leg)))
    for word in ('unplug', 'replug', 'arm', 'clear', 'end'):
        lines += ['on "E0 WANT xsim %s %s": %s' % (word, leg['name'], x)
                  for x in describe(leg.get(word, []))]
    for r in leg.get('react', []):
        if 'dbg' in r:
            when = 'debugcon matches /%s/ (+%.0f s)' % (r['dbg'], r.get('after', 0))
        elif 'ctr' in r:
            when = 'qom-get %s %s >= %d' % (r['ctr'][0], r['ctr'][1], r['at_least'])
        else:
            when = '%.0f s after the arm' % r['armed_for']
        lines += ['when %s: %s' % (when, x) for x in describe(r['do'])]
    paths = sorted(set(p for p, _ in leg['counters']))
    for p in paths:
        lines.append('every 1 s: qom-get %s %s' % (p, ', '.join(c for q, c in leg['counters'] if q == p)))
    lines.append('every 0.5 s: debugcon and trace sizes (arrival times)')
    return lines


def fire_value(leg, seq=1):
    f, port, arg = leg['fire']
    return ((seq & 0xFF) << 24) | ((f & 0xFF) << 16) | ((port & 0xFF) << 8) | (arg & 0xFF)


def fire_reg(leg, key):
    return ('REGEDIT4\r\n\r\n[%s]\r\n"RdcUsbQemuInject"=dword:%08x\r\n\r\n'
            % (key, fire_value(leg)))
