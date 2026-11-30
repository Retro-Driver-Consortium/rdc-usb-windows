"""Instrument a disposable source copy for the two S5 completion fixtures."""

import argparse
from pathlib import Path
import re


def insert(source, anchor, replacement):
    if source.count(anchor) != 1:
        raise ValueError('expected one occurrence of ' + repr(anchor))
    return source.replace(anchor, replacement, 1)


def live_notes(source, labels):
    """Mirror only the named notes, at their original production sites."""
    for label, expected in labels.items():
        pattern = r'XhciLogNote\(&([\w>\-]+)->Core->Hc, "' + re.escape(label) + '"'
        source, count = re.subn(pattern, r'S5FixtureNote(\1, "' + label + '"', source)
        if count != expected:
            raise ValueError('expected %d note sites for %s, found %d' % (expected, label, count))
    return insert(source, '#include "rdcu_hcd.h"\n', '#include "rdcu_hcd.h"\n\n'
                  'VOID S5FixtureNote(PHCD_CONTROLLER hc, const char *label, ULONG value);\n')


def capture(source):
    # Keep XP's ring chunks together on a separate port from the live
    # trace, using the existing port writer and its lock.
    source = insert(source, 'xhciDbgPortByte(UCHAR c)', 'xhciDbgPortByte(ULONG_PTR port, UCHAR c)')
    source = insert(source, 'WRITE_PORT_UCHAR((PUCHAR)0xE9, c);', 'WRITE_PORT_UCHAR((PUCHAR)port, c);')
    source = insert(source, 'xhciDbgPortLine(const char *line, ULONG len)',
                    'xhciDbgPortLine(ULONG_PTR port, const char *line, ULONG len)')
    source, count = re.subn(r'xhciDbgPortByte\(\(UCHAR\)', 'xhciDbgPortByte(port, (UCHAR)', source)
    if count != 5:
        raise ValueError('expected five debug port byte sites, found %d' % count)
    source = insert(source, 'xhciDbgPortLine(line, len);', 'xhciDbgPortLine(0xE9, line, len);')
    source = insert(source, '#define HCD_LOG_CHUNK 256', '''\
#define HCD_LOG_CHUNK 256

#if !defined(XHCI_DBG_TRACE) || !defined(XHCI_DBG_E9)
#error The reading fixture needs the qemu flavour
#endif
static VOID xhciDbgPortLine(ULONG_PTR port, const char *line, ULONG len);''')
    source = insert(source, '    DbgPrint("%s", (const char *)line);', '''\
    if (RdcuPlatIsNt()) {
        xhciDbgPortLine(0xEA, (const char *)line, count);
    }
    DbgPrint("%s", (const char *)line);''')
    return source + '''\

/* Called at the original note's IRQL and lock context. XhciLogNote keeps
 * the ring record. The live port line precedes completion of the power IRP. */
VOID S5FixtureNote(PHCD_CONTROLLER hc, const char *label, ULONG value)
{
    static const char prefix[] = "S5LIVE ";
    static const char hex[] = "0123456789abcdef";
    char line[64];
    ULONG i;
    ULONG n = 0;

    XhciLogNote(&hc->Core->Hc, label, value);
    for (i = 0; i < sizeof(prefix) - 1; i++) {
        line[n++] = prefix[i];
    }
    while (*label != 0 && n < sizeof(line) - 11) {
        line[n++] = *label++;
    }
    line[n++] = '=';
    for (i = 32; i != 0; i -= 4) {
        line[n++] = hex[(value >> (i - 4)) & 15];
    }
    line[n++] = '\\n';
    xhciDbgPortLine(0xE9, line, n);
}
'''


def build_fixture(source, output, mode):
    if source.resolve() == output.resolve():
        raise ValueError('write the fixture to a separate source tree')
    edits = {
        'rdcu_hcd_log.c': capture,
        'rdcu_hcd_power.c': lambda s: live_notes(s, {'shut.handback': 2}),
        'rdcu_hcd_ctl.c': lambda s: live_notes(s, {'bios.return': 1, 'shut.handback.late': 1}),
    }
    if mode != 'normal':
        labels = {'s5.fixture.armed': 1}
        labels.update({'s5.fixture.busy': 1} if mode == 'busy' else
                      dict.fromkeys(('s5.fixture.held', 's5.fixture.join',
                                     's5.fixture.joined', 's5.fixture.wait'), 1))
        edits['rdcu_hcd_susp.c'] = lambda s: live_notes(instrument(s, mode), labels)
    for name, edit in edits.items():
        result = edit((source / name).read_text(encoding='ascii'))
        (output / name).write_bytes(result.replace('\n', '\r\n').encode('ascii'))


def instrument(source, mode):
    if mode not in ('busy', 'stuck') or 'S5FixtureHold' in source:
        raise ValueError('expected an untouched source and a busy or stuck fixture')
    source = insert(source, '} HCD_SUSP_DONE, *PHCD_SUSP_DONE;', """\
    ULONG S5FixtureHold;          /* SuspDoneLock */
    volatile LONG S5FixtureSeen;
    KEVENT S5FixtureRelease;
} HCD_SUSP_DONE, *PHCD_SUSP_DONE;""")
    source = insert(source, '    KeInitializeEvent(&w->Kick, SynchronizationEvent, FALSE);', """\
    KeInitializeEvent(&w->S5FixtureRelease, NotificationEvent, FALSE);
    KeInitializeEvent(&w->Kick, SynchronizationEvent, FALSE);""")
    source = insert(source, """\
        if (!IsListEmpty(&hc->SuspDonePending)) {
            entry = RemoveHeadList(&hc->SuspDonePending);""", """\
        if (w->S5FixtureHold) {
            KeReleaseSpinLock(&hc->SuspDoneLock, oldIrql);
            (VOID)InterlockedExchange(&w->S5FixtureSeen, 1);
            (VOID)KeWaitForSingleObject(&w->S5FixtureRelease, Executive,
                                        KernelMode, FALSE, NULL);
            continue;
        }
        if (!IsListEmpty(&hc->SuspDonePending)) {
            entry = RemoveHeadList(&hc->SuspDonePending);""")
    source = insert(source, """\
    XhciLogNote(&hc->Core->Hc, "susp.done.pool", made);""", """\
    if (made == HCD_SUSP_DONE_SPARE) {
        XhciLogNote(&hc->Core->Hc, "s5.fixture.armed", %d);
    }
    XhciLogNote(&hc->Core->Hc, "susp.done.pool", made);""" % (1 if mode == 'busy' else 2))

    anchor = 'ULONG HcdSuspDoneShutBar(PHCD_CONTROLLER hc)'
    start = source.index(anchor)
    end = source.index('\n}\n', start) + 3
    bar = source[start:end]
    # Put the helper above the existing function comment.
    comment = source.rindex('\n/*\n * Whether the shutdown', 0, start)
    source = source[:comment] + """
/* Wake one existing worker into a fixture hold and wait for it to reach
 * the hold. IRQL: PASSIVE_LEVEL. Takes and lets go SuspDoneLock. */
static PHCD_SUSP_DONE s5FixtureHoldWorker(PHCD_CONTROLLER hc)
{
    LARGE_INTEGER delay;
    KIRQL irql;
    PLIST_ENTRY e;
    PHCD_SUSP_DONE w;
    ULONG tries;

    KeAcquireSpinLock(&hc->SuspDoneLock, &irql);
    for (e = hc->SuspDoneList.Flink; e != &hc->SuspDoneList; e = e->Flink) {
        w = CONTAINING_RECORD(e, HCD_SUSP_DONE, Link);
        if (w->Parked) {
            w->S5FixtureHold = 1;
            w->Parked = 0;
            hc->SuspDoneIdle--;
            (VOID)KeSetEvent(&w->Kick, IO_NO_INCREMENT, FALSE);
            KeReleaseSpinLock(&hc->SuspDoneLock, irql);
            for (tries = 0; tries < 50 && !w->S5FixtureSeen; tries++) {
                HcdRelativeMs(&delay, 20);
                (VOID)KeDelayExecutionThread(KernelMode, FALSE, &delay);
            }
            if (w->S5FixtureSeen) {
                return w;
            }
            KeAcquireSpinLock(&hc->SuspDoneLock, &irql);
            w->S5FixtureHold = 0;
            (VOID)KeSetEvent(&w->S5FixtureRelease, IO_NO_INCREMENT, FALSE);
            break;
        }
    }
    KeReleaseSpinLock(&hc->SuspDoneLock, irql);
    return NULL;
}
""" + source[comment:]
    decl = '    ULONG idle;'
    new = insert(bar, decl, decl + '\n    PHCD_SUSP_DONE held;' +
                 ('\n    LIST_ENTRY pending;' if mode == 'busy' else ''))
    lock = '    KeAcquireSpinLock(&hc->SuspDoneLock, &oldIrql);'
    new = insert(new, lock, '    held = s5FixtureHoldWorker(hc);\n' + lock)
    decision = '    if (idle) {\n        hc->SuspGrowBarred = 1;\n    }'
    if mode == 'busy':
        new = insert(new, lock, lock + """
    /* The sentinel models queued work. The lock prevents a worker from
     * taking it as an IRP before it is removed below. */
    if (held != NULL) {
        InsertTailList(&hc->SuspDonePending, &pending);
    }""")
        new = insert(new, decision, decision + """
    if (held != NULL) {
        RemoveEntryList(&pending);
        held->S5FixtureHold = 0;
        (VOID)KeSetEvent(&held->S5FixtureRelease, IO_NO_INCREMENT, FALSE);
    }""")
        new = insert(new, '    return idle;', """\
    if (held != NULL) {
        XhciLogNote(&hc->Core->Hc, "s5.fixture.busy", 1);
    }
    return idle;""")
    else:
        new = insert(new, decision, decision + """
    if (held != NULL && !idle) {
        held->S5FixtureHold = 0;
        (VOID)KeSetEvent(&held->S5FixtureRelease, IO_NO_INCREMENT, FALSE);
    }""")
        new = insert(new, '    return idle;', """\
    if (held != NULL && idle) {
        XhciLogNote(&hc->Core->Hc, "s5.fixture.held", 1);
    }
    return idle;""")
        source = insert(source, """\
        w = CONTAINING_RECORD(entry, HCD_SUSP_DONE, Link);
        hcdSuspDoneJoin(w);""", """\
        w = CONTAINING_RECORD(entry, HCD_SUSP_DONE, Link);
        if (w->S5FixtureHold) {
            XhciLogNote(&hc->Core->Hc, "s5.fixture.join", 1);
            hcdSuspDoneJoin(w);
            XhciLogNote(&hc->Core->Hc, "s5.fixture.joined", 1);
        } else {
            hcdSuspDoneJoin(w);
        }""")
        # Periodic evidence that the 9x join keeps running while the worker
        # remains held. Clock is in 100 ns units and wraps in the low word.
        source = insert(source, """\
static VOID hcdSuspDoneJoin(PHCD_SUSP_DONE w)
{
    LARGE_INTEGER due;""", """\
static VOID hcdSuspDoneJoin(PHCD_SUSP_DONE w)
{
    LARGE_INTEGER due;
    ULONG tick = hcdSuspDoneNow();""")
        source = insert(source, '        while (w->Exited == 0) {', """\
        while (w->Exited == 0) {
            if (w->S5FixtureHold && hcdSuspDoneNow() - tick >= 50000000UL) {
                XhciLogNote(&w->Hc->Core->Hc, "s5.fixture.wait", 1);
                tick = hcdSuspDoneNow();
            }""")
    return insert(source, bar, new)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--mode', choices=('normal', 'busy', 'stuck'), required=True)
    args = parser.parse_args()
    build_fixture(args.source, args.output, args.mode)


if __name__ == '__main__':
    main()
