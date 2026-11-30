# 0022 - The known issues of the code from WINUSB, read in WINUSB 1.4-pre

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. A study: it changes no code and asks no question. It extends record 0021 (the study of the same copy, on branch `wt/wu14win`) and repeats none of its entries, which it names E1 to E21.

**Roadmap tasks:** 1.6 (the reading), 13.4 (known limitations), 24.5 (`rdcuehci.sys`).

**Its number.** 0021 is record 0021's, on that branch; 0022 is used by no other branch or worktree.

**What was asked.** (maintainers: "If the old winusb has issues, do also check the new winusb has solved that".)

**Written from:** this repository at `9aae154`; `docs/issues/0001` to `0022`, the limits that the READMEs, the user documents and the records state, the failures that `docs/testing` records and the roadmap's open lines; the provenance by `legal-provenance.md` and the arrival manifests (`src/nt/ARRIVAL.tsv`, `src/wdm/ehci/ARRIVAL.tsv`); WINUSB 1.4-pre, each file by its SHA-256 in section 5; WINUSB 1.4 (its NT line, as it stood at 1.3) at `bf571d2` and WINUSB 1.2 at `931b07f`, compared. Nothing was run; "solved" is read in the source. No text of WINUSB is copied.

## 1. The issues, one by one

Files without a folder are those of WINUSB 1.4-pre's `src/nt/src`.

| Issue | Where the code came from | WINUSB 1.4-pre: file, function (line) | State | Its fix and ours | Verdict |
|---|---|---|---|---|---|
| 0001, a stick on 2000 not started again; 0002, 98 SE after an unplug during a write | xHCI98 | - | Not applicable | - | - |
| 0003 to 0011 | xHCI98's own issues | - | Not applicable | - | - |
| 0012, the command waiter's margin; 0017, the DMA ledger's cap | xHCI98 | - | Not applicable | - | - |
| 0013, a second CD letter never ready | The NT line at 1.3: `devmap.c`, `usbmon.c`; the storage core's slots | `src/nt/tools/devmap.c`, `DevMapSlots` and `DevMapIsSlotTarget`: changed in one point, below; `usbmsc.c`, the slots: unchanged | Not solved for this issue's case, whose SCSI port exists | The one change: with no USB SCSI port the port number is `WINUSB_NO_SCSI_PORT`, where 1.3 said 0, the IDE disks' port, and took the boot letters of internal disks back. Here a program asks for `USBNT_STATE_SCSI_PORT` first (record 0007, section 3; `ntctl.c`, `IOCTL_USBNT_QUERY_STATE`) | Already here for that point; the issue's next reading stands |
| 0014, the eject of a CD, error 5 (closed) | The NT line at 1.3: `usbeject.c`, `devmap.c` | `src/nt/tools/usbeject.c` (178, 213), `devmap.c` (266): still opened for writing | Not solved | Record 0007 opens for reading | Already here |
| 0015, a CD plugged in again on EHCI finds no slot | The NT line at 1.3, in rdc-usb-class-drivers | `usbmsc.c`, `MscAttachLun` (2438 to 2460): unchanged, with both tests that the issue's hypothesis names | Not solved | - | Design record, rdc-usb-class-drivers (its record 0014, section 12) |
| 0016 and 0020, ME does not run the worker, so nothing collects completions | Written here (`rdcu_ehci_os.c`, `rdcu_ehci_pnp.c`), after the NT line's `ntos.c` and `wdmmain.c` | `wdmmain.c`, `PollDpcRoutine` (941): `UsbTick`, and so `UsbPollAll`, from a timer's DPC, as 1.3; `ntirq.c`, `IrqDpcRoutine` (43) and `Isr` (51): the same from each interrupt's DPC, new; `ntos.c`, `OsEventWait` (702), as 1.3, polls for the worker's own waits only | Partly: a completion is collected with no thread run; its worker still serves ports, hubs, cancelled requests and the watchdog. Not run on ME: on 98 and ME WINUSB's stack is its VxD, with a WDM bridge | Section 2 | **Design record** (question 580, (a)): candidate 1 |
| 0018, devnodes beside stopped ones at a disable on ME (fixed on a branch) | The tree written here; `usbdi.c` the NT line at 1.3 | `usbdi.c`, the PnP answers (2208 to 2219): START and STOP answered with success whatever stands behind, as 1.3; nothing dormant | Not solved; 2000 and XP disable by REMOVE | Record 0016, section 14 | Already here |
| 0019, 98 SE's `usbaudio.sys` and a synchronous endpoint | Windows' own driver; not this repository's | `usbaudio.c`: in a quirk path (1523 to 1526) a feedback endpoint is looked for only beside an asynchronous playback endpoint; the ordinary parser (1380 to 1384) takes a second isochronous IN endpoint as feedback without looking at the OUT endpoint's synchronization type, and it is opened (3842 to 3849) | Not applicable to the code; a device with no second endpoint, as issue 0019's, gets no feedback pipe there; one with a second isochronous IN endpoint beside a synchronous OUT would | An explicit feedback endpoint is an asynchronous sink's (USB 2.0, section 5.12.4.2; not read again) | Fact for rdc-usb-class-drivers (its record 0014, section 12); question 530 stands |
| 0021, a fault at a start on ME | Not established | - | Not applicable | - | - |
| 0022, `InsertTailList` given `RemoveHeadList` (fixed) | The NT line at 1.3: `usbdi.c` | `usbdi.c` (671, 2571): the same two lines. Its WDM build uses MinGW-w64's kit headers (`src/nt/build/wdmbuild.sh`), not the 2000 DDK's macro; those headers were not read | Not applicable where the header names its argument once; the source is not changed | A trap for any arrival of these lines into a 2000 DDK build | Already here |

## 2. Issues 0016 and 0020: what WINUSB's form gives and what it does not

`rdcuehci.sys` collects completions only in a thread: `UsbPollAll` is called by the worker's `UsbTick` (`rdcu_ehci_pnp.c`, 345) and in `OsEventWait` (`rdcu_ehci_os.c`, 757 and 767). The NT line, from which `usbdi.c` came, has always polled from a timer's DPC as well, its completion path written for `DISPATCH_LEVEL` under `UdLock` and `OsLock`; 1.4-pre adds the interrupt's DPC. The path that stops on ME is therefore the one this repository left out when its host was written, not one WINUSB has fixed since.

What bears on question 580's option (a), as facts for its record:

- `usbdi.c`'s completion (`XferDone`, `Pump`, `CompleteList`) as it arrived ran at `DISPATCH_LEVEL` in its source project; the permitted regions added since (the cancelled list, the kept buffers, records 0016 and 0015) and the tree's use of `CoreMutex` are what the audit that question 580 asks for must read, not the whole file.
- WINUSB's DPC never takes a mutex: it has none, its worker alone calls the core outside the DPC. Here `CoreMutex` serialises callers, and record 0021, section 3 (E3) proposes a decision that rests on every caller of `UsbPollAll` holding it. A poll from a DPC breaks that premise, so E3's record and this one must be written together.
- What a DPC does not cure: `UsbdiService` completes cancelled requests from the worker (WINUSB 1.4-pre's lines 2567 to 2574, the same here). So in issue 0016's trace, whose last line is a cancel of the stalled request, the poll's completion would end it and the cancelled list is not reached; a request cancelled before it is on the wire would still wait for the worker.
- The timer's DPC and the interrupt's are independent; the first needs no interrupt and so no record 0052, and is the smaller first step after the report that question 580 puts before everything.
- Right by the documents: a transfer's completion at `DISPATCH_LEVEL` is what Windows' own bus drivers give their clients (the DDK's `IoCompleteRequest` and `IoSetCompletionRoutine` pages). Whether ME runs a timer's DPC while it does not run the thread is what the report must read.

## 3. Limits and recorded failures

| Where it is recorded | WINUSB 1.4-pre: file, function (line) | State | Its fix and ours | Verdict |
|---|---|---|---|---|
| `testing/usbnt-1.3-baseline.md`, failure 1: OHCI stopped at a large write | `hcohci.c`, `OhciSubmit` (793): unchanged | Not solved | rdc-usb-core's record 0009 | Already here |
| The same, failure 2: NT 4.0, xHCI, interrupts on, input stopped once in three | `ntirq.c`, `NtIrqConnect` (on after the connect), `NtIrqService` (the watchdog); `hcxhci.c`, `XhciInterrupt` (1595) claims as before | Partly: an interrupt that does not arrive, or a storm, goes back to polling; the claim on `USBSTS` is unchanged. The cause was never read, so it cannot be said to be solved | rdc-usb-core's records 0012 (the claim, xHCI 1.2, section 4.17.2) and 0052 (E7, E8); no such stop in the readings of `rdcu-nt-merge-reread.md` | Already here |
| `testing/rdcu-nt-lifecycle.md`, finding 3: EHCI's handler claims what is not enabled | `hcehci.c`, `EhciInterrupt` (1292) | Partly (rdc-usb-core's record 0053, K1) | rdc-usb-core's record 0012 | Already here |
| Record 0004, section 5: the controllers run on at shutdown | `ntmain.c`, `DispatchShutdown` (93): returns success, and nothing is registered to call it, as 1.3 | Not solved | Record 0006, section 6: stopped, the disks flushed first | Already here |
| Record 0004, section 2: no unload on NT 3.1 to 4.0; with no controller the load fails | `ntmain.c`: no unload routine, unchanged | Not solved | Records 0004 and 0006 | Already here |
| Record 0006, section 11, finding 2: the pass-through's bounds wrap | `ntscsi.c`, `PassThroughAt` (549 to 553): unchanged, and the offsets read again after the request | Not solved | `NtRangeInside` | Already here |
| Finding 3 and 4: the shutdown flush, a flush's failure lost | `usbmsc.c`, `UsbScsiEject` (2339): the answer not read | Not solved | Record 0006; rdc-usb-class-drivers' record 0004, section 9 | Already here |
| Finding 5 and 7: admission against the shutdown; DMA memory freed before the halt | `ntscsi.c` unchanged; `OhciRelease` and the others as rdc-usb-core's K6 | Not solved | Record 0006 | Already here |
| Finding 6: the tree read while the core frees it | `ntinput.c`, `FillTree` (1040): no lock, unchanged but for the interrupt flag | Not solved | `NtTreeLock` | Already here |
| Finding 9: REQUEST SENSE past 18 bytes | `usbmsc.c` (1923, 1932): unchanged | Not solved | rdc-usb-class-drivers' record 0004, section 9 | Already here |
| Finding 10: records the class driver did not take | `ntinput.c`, `Deliver` (256 to 277): `consumed` not read | Not solved | `ntinq.h` | Already here |
| rdc-usb-class-drivers' record 0004, section 11: `GetInquiryData` reads the slots outside the core's service (open here) | `ntscsi.c`: unchanged | Not solved | Internal request 4 is there to use | Design unchanged: retired host, and rdc-winwdm's upper side must use it |
| Record 0008: the text-mode Setup keyboard rests on undocumented structures | `ntinput.c` (305 to 330): the same method | Not solved | Its checks off-switch (record 0008, section 5) | Already here |
| `using/settings-nt.md`: partitions of a disk made once, 8 by default (question 64) | `ntscsi.c` (97 to 101): the same method, the default 24, the most | Not solved; a larger default | A choice of default, decided here | Not wanted |
| `src/wdm/ehci/README.md`, "Polling" | `ntirq.c` | Solved | E8; section 2 | Design record (record 0015, section 5.6) |
| The same, "No user-mode interfaces yet" | No node request, hub interface or `HCD` name in `src/nt/src` (a search for the requests' and the interface's names) | Not solved | Record 0020 | Already designed |
| The same, "Nothing on USB wakes the system" | `MANUAL-NT.md`, "Known limitations": no selective suspend and no remote wake-up for devices of Windows' drivers | Not solved | - | Not wanted from there |
| E1's limit: control transfers above one qTD | Partly (E1) | Partly | rdc-usb-core's record 0055 | Waits there |
| `MANUAL-NT.md`'s own limits that touch `usbdi.c`: a cancel of one request restarts the pipe's others, an IN transfer losing what had come; an isochronous request above 256 KB refused | `usbdi.c` (419 to 433) | - | Confirms E3: WINUSB's form is not taken | Not wanted |
| Known limitations of `using/release-notes.md` | Each from xHCI98, or of Windows | Not applicable | - | - |

The Windows 95 host, `src/vxd` (retired): its WINUSB 1.2 part is the wrappers of `vxdent.asm`, whose lines taken are unchanged; its waits are rdc-usb-core's K34. Issues that WINUSB 1.4-pre fixes and nobody has recorded here are record 0021's E9 and E17; beside them `src/nt/tools/usbmon.c`, `FileManagerRefresh`, which refreshes File Manager's windows when a changed stick comes back (NT 3.x; its own test reads the case on NT 3.1): not read here, the helper is retired, a fact for rdc-winwdm if a letter helper is made there.

## 4. Candidates, in order of value

No patch now.

1. **Issues 0016 and 0020: completions collected in a timer's DPC, then in the interrupt's** (section 2). Design record under question 580, (a), written with E3's. The only open issue of this repository to which WINUSB's code answers.
2. **The slot rule of issues 0013 and 0015:** rdc-usb-class-drivers, its own record, not from WINUSB, which has the same rule.
3. **Record 0021's order (question 641)** is not changed by this reading, but that its E3 must be written with candidate 1.
4. **A note, for whoever brings lines of `usbdi.c` again:** issue 0022's two lines are still in the source.

Nothing else of WINUSB 1.4-pre answers an open issue or limit here.

## 5. Provenance

No text was copied and nothing arrives; `legal-provenance.md` is unchanged. The licence of the copy is record 0021's section 8 (maintainers: "My statement covers it").

| File of WINUSB 1.4-pre | SHA-256 |
|---|---|
| `src/nt/src/usbdi.c` | `f3a5fb43ebaee4361449ea809d1e299f3049785162a2fda62a875fd89a738043` |
| `src/nt/src/wdmmain.c` | `fc513a4dd52abf9320f6dd15d6585c5be4867defa5729747ba0126e916281c6b` |
| `src/nt/src/ntirq.c` | `f37207646a5eec4a503e008e8f09fc99d2adbc9dcc97b836d9a50da4fb05f205` |
| `src/nt/src/ntos.c` | `0a1d86b88564e52ea0982d616292ea9a25d8cf0f9835605b3487f0cddd2db714` |
| `src/nt/src/ntmain.c` | `f1d9c7189356ac2e04f1692ebc1e7b4e9013a1e0782289b33584451621afa62e` |
| `src/nt/src/ntscsi.c` | `c6b0ab4355135e5ef443f1e5fa49be530b368851db7a019911582b10e6d5fbea` |
| `src/nt/src/ntinput.c` (its differences, and the functions named) | `e6d9ffdf324110ebee6f7e8b45ea1a5fcf9ba44a7428210310276604ed73d50b` |
| `src/nt/src/usbmsc.c` (the functions named) | `495758339f9777e0825abf49a2bb7420f41ad75b9246448b61517cc3c38ed799` |
| `src/nt/src/usbaudio.c` (the lines named) | `8602cc4890096b1f8198ad589657dd03fa4b0c186adab2a9a615e0f440e1aab0` |
| `src/nt/src/hcehci.c`, `hcohci.c`, `hcxhci.c` | rdc-usb-core's record 0053, section 9.4 |
| `src/nt/tools/devmap.c` | `5ade7f9e54ef0a49b92c53a62f8619e263acc5e7c38da60d770eaa9e7b674317` |
| `src/nt/tools/usbmon.c` (its differences) | `6c4b8ca37640819a79e477951a8ad2c825455bc6405f1d3af196a97f43dc21e6` |
| `src/nt/tools/usbeject.c` | `78a5157dd7c6126cebbb63fc62ba3321794bc2e91ee759af1c1043e23f507a90` |
| `src/vxd/vxdent.asm` (its differences) | `be73461f261fad904b90827886b7496f52c6c60722561b4f310a310f6a70e840` |

## 6. How it is tested

Nothing is built. The text check holds it.
