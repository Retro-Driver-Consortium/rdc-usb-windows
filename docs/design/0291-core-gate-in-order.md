# 0291 - `rdcuehci.sys`: the core gate is given to its waiters in turn

**State.** Proposed. Changes the gate of [design record 0023](0023-rdcuehci-completions-in-the-interrupt-dpc.md), section 3.2, for all three controller types the driver serves. Related: [issue 0124](../issues/0124-nt-ch341-maker-driver-unplug-stops-usb.md).

## 1. Why

A release of the gate wakes a waiter and lets the gate go free. The woken thread must then take it. A thread of higher priority that releases the gate and asks for it at once takes it again first, each time. WCH's CH341 driver does that after an unplug, at priority 18, until the port status says that the device is gone. The port status says so once the driver's worker, at priority 8, has seen the removal, and the worker never gets the gate. No device plugged in later is seen either (issue 0124).

## 2. What changes

- **A queue.** A thread that must wait stands in a queue, by a record on its stack that has its own event. A release wakes the first in the queue. A queued thread takes a free gate as the first, or when it has been woken and has not looked since.
- **The gate is kept, not handed over.** It is free after a release, reserved for the first waiter. So it never belongs to a thread that is no longer waiting. A thread that gives up (section 4) leaves the queue and wakes the next.
- **Passing is limited.** A thread that is not queued may take the free gate past the first waiter 2 times. After that it queues. The count starts again for the next first waiter.
- **A late waiter loses its place.** Where the first waiter was woken and has not come for 3 looks of the timer (every 10 ms), whether the gate is free or held at the look, it goes to the end of the queue, and the next is woken at once or at the release. A waiter that came and found the gate held is not late, so a long hold moves nobody. The late one keeps its own wake: if it runs after all, it gets in from there. So a waiter that runs is never turned away from a free gate, however often the timer moves it. The timer also keeps its 10 ms while a thread waits during the quiet start on 95, 98 and ME, where it is otherwise 1 s. Windows ME can hold a thread still ([design record 0023](0023-rdcuehci-completions-in-the-interrupt-dpc.md), section 3.4); a gate kept for it would stop everyone.
- **DPCs.** A DPC takes a free gate past any waiter, since a waiter that does not run may be waiting for I/O that only polls complete. There is one exception, for several processors: once the first waiter has come 8 times, woken, and found a DPC inside, a DPC leaves the free gate to it. That waiter is known to run. The timer's first look after a DPC was turned away ends this, held or free, so a poll is put off by 10 ms at most. Losses are not forgotten before that: DPCs that win less often than 8 times in 10 ms could otherwise keep the waiter out for good. On one processor a thread never finds a DPC inside, and the exception does not occur.
- **A boost.** The first waiter's event is set with an increment of 8 instead of 0, so a woken worker runs before an ordinary busy program. Without it, a thread that has used its passes would wait behind that program.

A waiting thread is therefore let in after at most 3 holds of threads for each place in the queue, its own included. Each late waiter before it adds up to 30 ms.

**Why passes at all.** Strict order passes the same tests. With 2 passes, a thread that comes while the first waiter is woken but not yet running goes in at once, as before this record.

**Considered and not taken.**

- Raising the worker's priority above 18. It would cure this driver's case on NT only, and put the worker's whole pass above every sound thread.
- Answering the port status from the port's register. A device behind an external hub has none that the driver can read without the gate, and any other driver that repeats a request would still keep the worker out.
- Handing the gate over at the release. A waiter that gives up at that moment would own it.

## 3. What stays

- The gate's one owner, `CoreOwner` and the direct call for a thread that already holds it (`WdmRunInWorker`).
- A DPC never waits. Its mark is answered by one queued poll at the next release, or when the last waiter gives up.
- With nobody waiting: the same spin lock taken twice, no event set, no thread switch. One event is initialised on the stack for each entry, and the timer's DPC takes the spin lock once.
- Transfers are queued under `UdLock` and do not take the gate.

`KeSetEvent` is now called with the spin lock `CoreGate` held, at DISPATCH_LEVEL with Wait FALSE. That is what keeps the record on the waiter's stack there: the waiter takes `CoreGate` again before it returns.

## 4. Waits that end early, and limits

NTKERN can end a wait with nothing signalled. The waiter keeps its place, waits 1 ms and tries again. The limits (100 such waits for the worker's pass, 600000 for a request) were for one hold. They now start again when a thread has taken the gate, since a waiter in a moving queue is not stuck. A caller at its limit tries once more, in the same hold of the spin lock in which it would leave the queue, so a release or another turn during its last delay is not missed. A lifetime transition (`CoreRundown`) has no limit and stays queued.

Waits are not alertable and in kernel mode, so a thread does not end inside one. At the unload the worker is waited for as before, and it leaves no record behind.

Three limits are known and stay. None was seen in a guest.

- **More than one processor.** The first waiter can miss its looks, move behind the second, and come just late enough to lose its turn. The second can then have the same bad luck. If this timing repeated every time, both would wait without end. Each round needs the same rare timing again, so a long run of them is not expected. It is not excluded.
- **After a quiet time.** The timer that looks after late waiters can still be set to its slow pace of one second when the first thread comes. A thread that waits behind one held still can then wait about one second longer, once.
- **One waiter alone.** In a long hold, a single waiter is moved behind itself and its counts start again. This changes nothing for it.

## 5. Tests

- `test_ehci`: each operation; two waiters that the timer moves each time just before they come; the last early wait; and every state that three threads, the timer's DPC and two runs of the poll DPC can reach (3 million), with early waits, waiters that give up, late waiters, polls and new entries at any time and any number of times. In none are two in the gate or is a poll lost. The first waiter at a free gate is always woken, a woken waiter that comes to a free gate gets in, and no thread is left waiting with no wake. A second walk holds the first waiter still for good and lets DPCs of another processor and a passing thread take the gate at the worst moments. The waiter behind it gets in after 29 looks at most (0.3 s).
- `test_coregate`: the driver's own `CoreEnter`, `CoreRelease` and `CoreTry` on threads with priorities on one processor. The three threads of issue 0124, with waits that end early and with a DPC at each release; a stop during the endless loop; a worker held still for three seconds; a sound thread beside the worker, and beside a busy program.
- `tests/test-coregate-mutations.py`: altered copies, each of which must fail. One of them is the gate as it was: the worker then never gets in, as in the memory dumps.
- Guests: NT 3.51 and 4.0 with WCH's driver (unplug, then a printer, then the adapter again; port closed and port open), Windows 95 with the same adapter, 98 SE and Me with a stick and a keyboard.

## 6. Speed, in the model

The scheduler of `test_coregate` at steps of 50 us, 20 seconds, with a copy (each 1 ms piece starts when a poll has taken the one before) and a camera (a piece every 1 ms), beside the worker. The gate as it was against this one. This is a model of the waiting alone, not a measurement on a PC.

| Threads that use the gate | Copy, pieces before | Copy, pieces now | Camera, latest piece before | now |
|---|---|---|---|---|
| none but the worker | 19999 | 19999 | 0 ms | 0 ms |
| one, 3 of every 10 ms | 15944 | 15937 | 3.0 ms | 3.0 ms |
| two, 3 of 10 ms and 2 of 5 ms | 11867 | 11862 | 2.8 ms | 2.8 ms |
| two, 2 of every 3 ms each | 9836 | 9836 | 2.0 ms | 2.0 ms |
| two without a pause, equal priority | 9999 | 9859 | 1.0 ms | 1.8 ms |
| two without a pause, priorities 16 and 9 | 9999 | 9876 | 1.0 ms | 2.0 ms |

Where the threads pause at all, the difference is below 0.1%. In the last two rows it is 1.2 to 1.4%: before, one thread held the gate without end, and the other and the worker got no turn. No camera piece was lost in any row.

## 7. Guest readings

QEMU, one run for each reading unless said otherwise. "Before" is the driver built from the source just before this change.

- **Windows NT 3.51 and 4.0, issue 0124.** With the change the unplugged adapter leaves the list, a USB printer plugged in afterwards prints, and the adapter works again, with the port closed and with a program holding it.
- **Windows 95, first edition, issue 0124.** Before: the guest hangs at the unplug with the port open. With the change: it does not, and the adapter works again.
- **Windows 98 SE.** Keyboard, and a stick plugged in at the desktop: written, read and compared on the host, equal, before and with the change. With the stick present at power-on the guest stands in the emulator's BIOS, before and with the change, so that start could not be read.
- **Windows Me.** Keyboard and two sticks: ten files of 8 MB, equal on the host, before and with the change. Copies to both sticks at once took 28.6 to 39.2 s before and 32.7 to 40.6 s with the change (four readings each, on a PC with other guests). In an earlier pair, with more guests beside it, they took 47 s before and 53 to 55 s with the change. So these times cannot show a difference of a few percent. A build that counts at the gate, one run for each side, shows that no thread waited at the gate during the copies, before or with the change. The queue was not used there, so the difference in time does not come from it.
- **Windows NT 4.0, sound during a stick copy.** Longest hole in the sound 0.02 s with release 0.2.2.0, before and with the change. The copies take the same time.
- **Windows 95 OSR2** was not read.
