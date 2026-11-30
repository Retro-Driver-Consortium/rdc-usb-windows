# 0019 - Windows 98 SE, usbaudio.sys stops the system after the first isochronous URB

**State:** open; diagnosed, not this driver's defect; avoided by not using `usbaudio.sys`. With usb-wdm-free's USB Audio Class 1.0 driver `uac1wdm.sys` installed for the device in place of `usbaudio.sys`, Windows 98 SE played QEMU's `usb-audio` through `rdcuxhci.sys` to the end of every sound and did not stop: two cold starts, ten plays of WAV files and the logon sounds, emulator readings ("With usb-wdm-free's uac1", below). Windows 98 SE's own `usbaudio.sys` takes QEMU's `usb-audio`, whose streaming endpoint is synchronous, for a device with a feedback endpoint numbered 0. It then resets and reads a feedback pipe that was never opened, with a pipe handle of 0. This driver answers both requests with `USBD_STATUS_INVALID_PIPE_HANDLE`. `usbaudio.sys` does not check the read's status: it takes the three zero bytes of its unfilled buffer as a sample rate of 0, and its next buffer divides by the samples per millisecond, now 0 ("Diagnosis", below). On Windows 98 SE's own UHCI stack the same reset stops the system one request sooner, with exception 0E inside `uhcd.sys`, at an endpoint address that looks like a value read through the handle of 0; that `usbd.sys` reads it so is an inference, `usbd.sys` not having been read ("Windows 98 SE's own stack", below). xHCI98 3.4.1.0 stops at the same `USBAUDIO(01) + 00002ED4`. Read statically, and with a debugger on QEMU's gdbstub on Windows 98 SE in QEMU: once with `rdcuxhci.sys` (the development build), a single reading, and twice with Windows' own UHCI stack. Not read on a real machine, nor with a real device whose endpoint is synchronous. No change to this driver is proposed; question 530 (below) decided that no workaround is carried. The issue stays open for `usbaudio.sys` itself, which still stops Windows with this device.

Seen on Windows 98 SE in QEMU, with the test build of `rdcuxhci.sys` and QEMU's `usb-audio` device. The same failure appears with two builds: the development branch's own build, and a build of rdc-usb-core's record 0047, slice 2 (branch `wt/move-4c`), which moves the isochronous path into the core. So it is not that slice's doing. Read four times with the slice 2 build and twice with the development build, so not a single reading. Not read on a real machine, and not read with any other audio device or system.

## What was observed

Windows 98 SE in QEMU, with QEMU's `usb-audio` (its output captured to a WAV file by `-audiodev wav`), plugged on a root port of `qemu-xhci`. Windows installed "USB Audio Device" from `WDMA_USB.INF`, with its files from the CD, and Device Manager said the device was working properly. The first play before a restart did nothing ("a sound device is not installed"). After a restart, every play of a WAV file (`sndrec32 /play /close` with `CHIMES.WAV` and with a 7.9 s file) followed the same order in the driver's trace:

1. The streaming interface's alternate setting 1 selected; the isochronous OUT endpoint opened and its bandwidth counted ("iso budget counted=00000047").
2. A reset pipe (function 0x1E) on it answered with success.
3. One isochronous URB of 10 packets, ASAP ("isoch URB, packets << 16 | ASAP << 15 | start - now=000A8000"), published as 10 TRBs with no Frame ID ("isoch published ... =000A000A").
4. A get-current-frame-number request (function 0x07).
5. A Ring Underrun transfer event (completion code 0x0E). All 10 packets answered ("iso packets answered=0000000A"), and 8 of them carried Block Event Interrupt.
6. A reset pipe, its handle not in the trace, answered "function/status=1E000600": its low bits are those of `USBD_STATUS_INVALID_PIPE_HANDLE` (0x80000600).
7. An abort pipe answered with success, then a reset pipe answered with success.
8. Windows stopped: "A fatal exception 00 has occurred at 0028:FF0F03B4 in VXD USBAUDIO(01) + 00002ED4". Exception 00 is a divide error. The offset 0x2ED4 in `usbaudio.sys` was the same every time; the address 0028:FF0F03B4 was the same in every reading with the keyboard, mouse and stick plugged first, and 0028:FF0D7294 with the audio device alone. After it the desktop stayed stopped and Shut Down hung.

The captured WAV held 10 ms of sound: 1,764 bytes, at 44.1 kHz with 16-bit stereo samples, the first URB's data. The sources were 631 ms and 7.9 s long. No counter of a failure, refusal or time-out was other than zero: the isochronous page refusals, packet errors and missed service errors were all 0.

With the audio device plugged on its own, Windows also stopped responding during the device's start in two of three starts of the development build ("Msgsrv32 [Not responding]"). The trace ended cleanly, one transfer earlier than in the starts that worked. The slice 2 build was not read with the device plugged on its own.

Step 6 is not a reset of the data pipe: the trace line names the function, not the handle. It is the reset of the feedback pipe, whose handle is 0 ("Diagnosis", below).

## Diagnosis

`usbaudio.sys` from Windows 98 SE ("The binaries read", below) was read statically, and then with a debugger. Offsets below are into its section 1 (`.text`, which starts at file offset and RVA 0x290), as the fault screen counts them ("`USBAUDIO(01) + 00002ED4`"). "The stream" and "the pin" are names given here to the two structures the code passes, not names the binary carries.

1. **The sync endpoint number.** When the class driver opens a streaming pin it reads the data endpoint's descriptor and, if its `bmAttributes` has bit 2 set, keeps the descriptor's `bSynchAddress` as the number of a sync (feedback) endpoint; otherwise it keeps -1 (section 1 offsets 0x19AB to 0x19BA: a test of bit 2 of the descriptor's byte 3, then its byte 8). Bit 2 is set for an asynchronous endpoint (sync type 01) and for a synchronous one (sync type 11; USB 2.0, section 9.6.6, Table 9-13). Only an asynchronous OUT endpoint has a feedback endpoint (USB Audio 1.0, section 3.7.2.2; section 4.6.1.1 has `bSynchAddress` 0 when none is used). QEMU's `usb-audio` declares its OUT endpoint with `bmAttributes` 0x0D, isochronous and synchronous, and `bSynchAddress` 0 (QEMU, `hw/usb/dev-audio.c`, its three endpoints with `.bmAttributes = 0x0d`; `hw/usb/desc.c` writes `bSynchAddress` from a field `dev-audio.c` leaves 0). So the pin keeps 0 as its sync endpoint number. WINUSB 1.4-pre's audio driver reads the same bits as a two-bit sync type and takes a feedback endpoint only for type 01 (its `src/core/uaudio.c`, the `sync` field and the choice of `fbep`), as the specifications have it.
2. **The feedback pipe that is not there.** When the stream starts (offsets 0x2B7B to 0x2C1B), a sync number other than -1 sends the class driver through the interface's pipes for one whose `EndpointAddress & 0x0F` equals it. Only on a match does it store that pipe's handle for the feedback reads; otherwise the store is never made, and the structure that holds it comes from the pool unzeroed. On a miss, the check after the loop reads `EndpointAddress` from the element one past the end of the pipe array: the class driver's own copy of the select-interface answer, a pool block of exactly 20 bytes per pipe (offset 0x26B4). If that byte's low four bits equal the sync number, the number is kept. Here the only pipe is endpoint 0x01, and the byte past the end read 0, so the sync number 0 was kept with no handle stored.
3. **The poll.** After it sends its data URBs, the class driver asks for the current frame (function 0x07, step 4) and, the sync number not being -1, polls its feedback endpoint (offsets 0x38AD to 0x38EF, then the routine at 0x2FE7): a reset pipe (function 0x1E, the routine at 0x2EF5) and then an isochronous IN URB of one packet of 3 bytes, ASAP, on the stored handle, which is 0. That reset is step 6.
4. **The rate of 0.** The poll's completion routine (offset 0x2F4B) reads the 3 bytes as a 10.14 count of samples per frame, turns them into a sample rate, stores it in the pin and asks for the stream's per-millisecond values to be computed again. It reads no status, neither the IRP's nor the URB's. The buffer was never filled; it held three zero bytes; the rate became 0.
5. **The divide.** For each buffer (the routine at offset 0x2DD3) the class driver, when asked to, computes the samples per millisecond as the rate divided by 1000, and the remainder. With a remainder of 0 it takes the path that divides the buffer's sample count by the samples per millisecond: `div ecx` at offset 0x2ED4. The divisor is 0.

Step 7, the abort and reset that succeed, is the class driver's own recovery when its last data URB comes back with none queued behind it (offset 0x29F9: an abort pipe and a reset pipe on the data pipe). It restores the rate only when another field of the pin asks for it, and here it did not.

### Read with a debugger, with rdcuxhci.sys

Windows 98 SE in QEMU, `qemu-xhci` with `rdcuxhci.sys` (the development build, "Readings", below) and `usb-audio` alone on root port 4, the audio device installed and Windows restarted with it plugged. Its logon sound started the stream; no play by hand was needed. QEMU's gdbstub, with breakpoints at section 1 offsets 0x2C09 (after the pipe search), 0x2F2C (in the feedback reset), 0x2F4B, 0x2DD3 and 0x2ED4. In order:

| Point | Read |
|---|---|
| After the pipe search | 1 pipe: endpoint 0x01, `MaximumPacketSize` 0x00C0, isochronous; sync number 0; the byte past the array 0; the stored feedback handle 0 |
| The first buffer | rate 48,000; samples per millisecond 48, remainder 0; the divide at +2ED4 by 48 |
| The feedback reset | the URB's `PipeHandle` 0 |
| The feedback read's completion | the IRP's status 0xC000000D; the URB's status 0x80000600, its `PipeHandle` 0, `TransferFlags` 5, `TransferBufferLength` 3, `StartFrame` 0, `ErrorCount` 1, its one packet's status 0x80000600; the buffer 00 00 00 |
| The next buffer | rate 0; samples per millisecond 0, remainder 0 |
| +2ED4 | `div ecx` with ECX 0 |

Then "A fatal exception 00 has occurred at 0028:FF0D7EB4 in VXD USBAUDIO(01) + 00002ED4". The driver's trace had the order of steps 1 to 7 above, the reset answered "1E000600". A single reading.

## Windows 98 SE's own stack

The same image with `piix3-usb-uhci` in place of `qemu-xhci` and no `rdcuxhci.sys`: Windows 98 SE's own `uhcd.sys` and `usbd.sys`, from its CD, and `usb-audio` on the UHCI port, the audio device installed the same way:

- Each of three starts with the device plugged stopped at the logon sound with "A fatal exception 0E has occurred at 0028:FF045748", CR2 0x007004A9 each time.
- With the debugger, in two of them: the same values as with this driver after the pipe search (one pipe, endpoint 0x01; sync number 0; the byte past the array 0; the stored feedback handle 0, and the feedback buffer 00 00 00). In the second, also the first buffer at 48,000 with its divide by 48, and the feedback reset sent with `PipeHandle` 0. The fault came inside that reset; the read and its completion never ran.
- The faulting instruction is in `uhcd.sys` at RVA 0x2558, `cmp [ecx], ecx` with ECX the endpoint plus 0x44, in a routine that takes its endpoint from the `PipeHandle` of the URB it is given (RVA 0x252A to 0x2558); the 32 bytes in memory from 0xFF045740 match the file from RVA 0x2550. So the endpoint it was given was 0x00700465. That dword, as a far pointer 0070:0465, is a real-mode interrupt vector: it is the dword at linear addresses 0x4, 0xC, 0x10 and 0x3C of the guest, read with the debugger. This is consistent with `usbd.sys` reading a field through the pipe handle 0, near the start of memory, and passing it on as the endpoint; `usbd.sys` itself was not read.

So Windows 98 SE's own stack refuses nothing here and stops at the reset. This driver answers `USBD_STATUS_INVALID_PIPE_HANDLE`, and Windows stops one request later, in `usbaudio.sys`.

xHCI98's records agree (xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`; read here, not repeated). Its `docs/contributing/lessons.md`, "Windows 98 SE cannot play USB audio here, and the control is what says so", and its issue 25, section 2: `USBAUDIO(01) + 00002ED4` after one 10 ms URB through `xhci98.sys` 3.4.1.0; "fatal exception 0E at 0028:FF045748" twice through Windows 98 SE's UHCI stack, the address found here; and with NUSB 3.3 on Windows' UHCI driver a fault 0E at 0028:FF06A848 with CR2 0x007004A9, the CR2 found here. Its `docs/contributing/build-and-test.md` (batch 9-V) records a real UAC 1.0 device playing on Windows 98 SE through `xhci98.sys`, without its endpoint's type. An adaptive endpoint (sync type 10) has bit 2 clear: the class driver keeps -1 and never polls (point 1 above). Its issue 25 also records Windows ME's `usbaudio.sys` playing QEMU's `usb-audio`; ME's `usbaudio.sys` was not read here.

## With usb-wdm-free's uac1

The crash is `usbaudio.sys`'s, and it is avoided by giving the device another class driver. usb-wdm-free's `uac1wdm.sys` (`uac1` 0.1.2.0, Windows 98 SE only; usb-wdm-free at commit `8f8ad83c33aa0f3f916b4b37bfa3caf1bdbee30b`, its folder `free/audio/uac1/w98se/` as committed in `20bd643f50c8343fd8daf94027e31536332274dc`; `uac1wdm.sys` 58,976 bytes, SHA-256 `be54bae67f506cb9092984dbf9db9cdcf37a25412deb8e4f662ae334dad9842d`; `uac1wdm.inf` SHA-256 `e069fdb4c6231e323cc8ad71e0581312da3be5220864c4a2ed0986a270177c41`) was installed for QEMU's `usb-audio` on `qemu-xhci` with the test build of `rdcuxhci.sys` built from `dev` `59ffb08` (SHA-256 `1aef324bbcb3cd1544d5a3e1b470289e63cb04317cbbffee92c345c2c52b05d7`). The record is `docs/testing/uac1-w98se-qemu-audio.md`. In short:

- The Found New Hardware wizard, pointed at the driver's folder, offered "USB Audio 1.0 (wdm-free)" as the updated driver, recommended, ahead of Windows' own; Windows then asked for its CD once, for `ks.sys`. The function's driver became `uac1wdm.sys` (class `MEDIA`, problem 0); `USBAUDIO.SYS` is on the disk but drives nothing.
- As with `usbaudio.sys`, the first play before a restart found no sound device. After the restart, in two cold starts with the device plugged: two logon sounds, four plays of a 7.9 s tone, three of a 3.0 s tone and three of `CHIMES.WAV` with `sndrec32 /play /close`, and the shutdown sounds. Each tone is in the captured WAV for its whole length, no sound lost; Windows answered after every play and both shut downs were clean.
- `uac1wdm.sys` selects the streaming interface's alternate setting 1, with its one isochronous OUT endpoint, and opens no feedback pipe: the trace holds no reset of a pipe (function 0x1E) and no request answered `USBD_STATUS_INVALID_PIPE_HANDLE`. Every failure, refusal and missed-service counter of the driver read 0 after the last play of each start; 45,117 and 22,991 isochronous packets were answered.
- Seen in every play of a tone: 14 ms of silence put into the capture about 30 ms after the sound starts, the sound going on after it; its cause not read.

## How audio is read on Windows 98 SE

A reading of audio through this driver on Windows 98 SE is made as in that record, not with `usbaudio.sys`:

- QEMU's `usb-audio` on a root port of `qemu-xhci`, its output captured to a file by `-audiodev wav,id=snd0,path=<file>` and `audiodev=snd0` on the device: one file per start, 44,100 Hz 16-bit stereo (the back end's own format; QEMU resamples the device's 48 kHz to it). When the guest switches the machine off the file's RIFF and data sizes stay 0, so it is read with its 44-byte header skipped.
- usb-wdm-free's `uac1wdm.sys` and its INF on the medium (never tracked here), the device's wizard pointed at that folder and the updated driver taken; Windows' CD for `ks.sys`; a restart before the first play.
- Plays with `sndrec32 /play /close <file>` from Start, Run, of tones made for the reading (a sine of known frequency and length), so that the capture can be checked by the tone's span, its amplitude through the span and any holes inside it; `CHIMES.WAV` as Windows' own file. Each play carries a short program-start sound of Windows' own before it, played as a stream of its own.
- The driver's trace on port 0xE9 (the test build), each stream's selections, cancellations and events, and the counter block read from the running guest (QEMU's `memsave` at the trace's "counters VA low"), since the trace follows each counter only for its first changes.

The device itself stays unusable with `usbaudio.sys` on Windows 98 SE, on every stack read (above).

## Not known

- Whether a real device with a synchronous OUT endpoint and `bSynchAddress` 0 stops Windows 98 SE the same way: none was read. By the diagnosis it would, on the stacks read, unless the byte past the class driver's pipe array has low bits other than 0, which turns the poll off (point 2 above).
- The hang at the device's start with the audio device plugged alone (above). Not read with the debugger. One hot plug of the audio device alone on Windows' own UHCI stack also left Windows not responding, the processor running in the VMM, so it may not be this driver's either; a single reading, its cause not read. The routine at offset 0x2DD3 loops without end when the rate is between 1 and 999 (samples per millisecond 0 with a remainder), which a feedback buffer holding bytes other than zeros would give; a hypothesis from the code, not read.

## Proposed fix

None in this driver. What the code does: the reset is refused at `src/wdm/rdcu_hcd_cfg.c` lines 7737 to 7745 (`HcdCfgPipe` finds no pipe for handle 0) and the isochronous read at `src/wdm/rdcu_hcd_io.c` lines 1113 to 1114 (no pipe for the handle), neither touching the client's buffer. How this squares with the rule in `AGENTS.md` (refuse nothing the system's own stack does not refuse): Windows 98 SE's own stack was not seen to refuse these requests, and it was not seen to accept them either; it stopped inside `uhcd.sys` on the reset. That shows the client's failure, not what the stock stack answers, so it is no evidence either way. Whether the refusals meet the rule is not established by these readings. No answer this driver could give would let the client play here, since the pipe does not exist and the client reads no status; no code change is proposed. Nothing in rdc-usb-core's isochronous path is involved: the stream's one data URB was answered in full, its 10 packets with no error.

For readings: with `usbaudio.sys`, QEMU's `usb-audio` did not play on Windows 98 SE on any stack read (`rdcuxhci.sys` here, Windows' own UHCI stack here, and in xHCI98's records `xhci98.sys` and NUSB 3.3), and the class driver's poll depends on a byte past its pool block (point 2 above), which was 0 in every reading here. A reading of audio on Windows 98 SE with `usbaudio.sys` needs a device whose OUT endpoint is adaptive, or asynchronous with a real feedback endpoint; with `uac1wdm.sys` in its place QEMU's `usb-audio` plays ("How audio is read on Windows 98 SE", above). Other systems are not touched by this (Windows ME's `usbaudio.sys` plays the device in xHCI98's readings; not read here).

A workaround is possible only by changing what the class driver sees; question 530 decided against one.

## Questions

Question 530 was decided under the maintainers' standing instruction: the recommended option taken, not the maintainers' own pick; an independent review agreed with it.

**Question 530. A workaround for Windows 98 SE's `usbaudio.sys` and synchronous endpoints?**

- (a) None. Record the device as unusable for audio readings on Windows 98 SE, as xHCI98 did, and read audio there with an adaptive device. **Recommended; decided.** (b) changes what every client receives and (c) invents device data, and both go beyond xHCI98's behaviour. The defect is in a Windows file this project may not patch (`AGENTS.md`); Windows' own stack fails earlier; and no real device of this kind has been reported.
- (b) On Windows 98 SE only, rewrite a synchronous isochronous OUT endpoint's sync type to adaptive in the configuration descriptors given to clients when its `bSynchAddress` is 0, so that `usbaudio.sys` keeps -1 and never polls. It changes the device's data for every client; it would need a design record, and a reading with a real device of this kind.
- (c) On Windows 98 SE only, answer an isochronous IN URB with a null `PipeHandle` by writing a nominal feedback value into its buffer. Not recommended: it invents data for a pipe that does not exist, and the value would depend on a format the driver does not know.

## The binaries read

Each fact above names its method: static (Capstone 5.0.7, 32-bit x86, over the file) or debugger (QEMU's gdbstub on a running guest: breakpoints, registers and memory). Nothing extracted is tracked (`docs/legal-provenance.md`, "Windows and other shipping binaries").

| File | Version | Bytes | SHA-256 | From |
|---|---|---|---|---|
| `usbaudio.sys` | 4.10.2222 | 40,272 | `7af79d9bbfd6bce0c19ade3415cdd58f6bc1c278e4f40e41bf7e82b67122eb31` | Windows 98 SE CD, `WIN98\BASE4.CAB`, extracted with 7-Zip |
| `uhcd.sys` | Windows 98 SE | 30,448 | `7457d69ebc5d7ed456c8401b19c218a21fe16adc8bc8e3d0d2c744785654554b` | the same |
| `usbd.sys` | Windows 98 SE | 18,912 | `0118db141d3fd7a51c72ab71d575939794fe5985caf76d7570a352c00af6f56a` | the same (hashed, not read) |

QEMU's descriptor: https://github.com/qemu/qemu, `hw/usb/dev-audio.c` at commit `eebba32fe5240a1e21c26f2c7440923ee291bee6`, the file's last change on the default branch when read (SHA-256 `369a439656a3905a471990b8d9aef0115fee48aefac976db2485b5b27ebeaf19`), and `hw/usb/desc.c`, `usb_desc_endpoint`.

## Readings

- With the slice 2 build: `rdcuxhci.sys` SHA-256 `841809947905c3fceb0d9f48197edc6ff5f86d41d280622b69acba4518ddc6d6`, 608,687 bytes, rdc-usb-windows `wt/move-4c` with rdc-usb-core `87c0829`.
- With the development build: SHA-256 `240076ba7ca710a7d2941407c299862305c9782860ded595b05ddf24437ad627`, 608,244 bytes, rdc-usb-windows `d7b1b92` with rdc-usb-core `216afa7`.
- Both on Windows 98 SE, each on its own qcow2 overlay of the same installed image, which was only read; the test build, its trace on port 0xE9.
- In both readings the keyboard, mouse, stick, removal, Refresh and shutdown passed.
- The diagnosis's readings: QEMU 11.1.0, `-machine pc -cpu pentium3 -m 256`, Windows 98 SE on new qcow2 overlays of xHCI98's installed Windows 98 SE image, which was only read. With `rdcuxhci.sys`, the development build above, installed from the test medium, `usb-audio` alone on `qemu-xhci` root port 4: one start under the debugger. With Windows' own stack, `piix3-usb-uhci`, its driver installed from the CD, `usb-audio` on port 1: three starts with the device plugged, two of them under the debugger, and one hot plug of the device alone.
- With `uac1wdm.sys` in place of `usbaudio.sys`: `rdcuxhci.sys` built from `dev` `59ffb08` (test build, 611,886 bytes, SHA-256 `1aef324bbcb3cd1544d5a3e1b470289e63cb04317cbbffee92c345c2c52b05d7`), the same QEMU, machine and image (a new overlay, deleted after), `usb-audio` on root port 4: the install, then two cold starts with the device plugged, ten plays and the logon and shutdown sounds, each read once; `docs/testing/uac1-w98se-qemu-audio.md`. The guest's processor was stopped at each breakpoint, so timings read then are not the system's own.
