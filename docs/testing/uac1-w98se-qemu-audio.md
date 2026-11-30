# QEMU's usb-audio on Windows 98 SE with usb-wdm-free's uac1 in place of usbaudio.sys

What was run and read for issue 0019: Windows 98 SE in QEMU, `qemu-xhci` with the test build of `rdcuxhci.sys` built from `dev`, QEMU's `usb-audio` (its synchronous OUT endpoint, the device on which Windows 98 SE's `usbaudio.sys` divides by zero) with its output captured by `-audiodev wav`, and usb-wdm-free's USB Audio Class 1.0 driver `uac1wdm.sys` installed for the device instead of Windows' `usbaudio.sys`. Two cold starts, ten plays of WAV files with `sndrec32` and the logon sounds. Every reading here is an emulator reading, in QEMU, under TCG, on one overlay of one installed image; nothing was read on a real machine or with a real audio device.

## Answer

**With `uac1wdm.sys` bound to the audio function, Windows 98 SE played every sound to the end and did not stop.** Two logon sounds, ten plays (four of a 7.9 s tone, three of a 3.0 s tone, three of `CHIMES.WAV`) and the program-start and shutdown sounds around them: in the captured WAV each tone is there for its whole length with no sound missing, the desktop answered after every play, and both shut downs were clean (the controller halted at the end of the trace). The trace holds no reset of a pipe (function 0x1E), no request answered `USBD_STATUS_INVALID_PIPE_HANDLE`, and no fault; every failure, refusal and missed-service counter of the driver read 0. `uac1wdm.sys` opens no feedback pipe for this device: each stream is the selection of alternate setting 1 of the streaming interface, its isochronous OUT endpoint alone, and at the end alternate setting 0 again.

What a maintainer may want to see:

1. **A 14 ms hole near the start of each stream.** In every play of a tone, about 30 ms after the sound starts, the capture holds 616 or 617 samples (14.0 ms at 44.1 kHz) of silence, and then the tone goes on to its end. The tone's phase after the hole is the phase of the source delayed by the hole's length, to within the fit, in each of the four plays fitted: silence was put in, no sound was lost. Where it comes from (QEMU's device or its audio back end at a stream's start, or the timing of the stream's first requests) was not read.
2. **The first play after the install, before a restart, found no sound device**, as with `usbaudio.sys` in issue 0019: "Sound Recorder cannot record or play back because a sound device is not installed." After the restart every play worked.
3. **Each play begins and ends with a short quiet sound** (about 0.15 s, near 800 Hz, about a third of the tone's level) that is not in the file played. The same sound came when Notepad was started from Start, Run, and none when the Run box was opened and closed: it is the sound Windows plays when a program starts, played through the device as a stream of its own. It is not counted as part of the plays.
4. **`USBAUDIO.SYS` is on the disk** (in `SYSTEM32\DRIVERS`, 40,272 bytes, the CD's), placed by the install of Windows' audio support; it is not the audio function's driver (below).

## What was read

The build: this repository at `dev` `59ffb08`, built in its own worktree with `scripts\build-wdm.ps1 -Arch x86 -Flavour qemu`, rdc-usb-core at `86e0fd7`, whose folders the build stages from are those of `9940f4b`, the commit `src\wdm\core.commit` names (the build said so), with the Windows 2000 DDK and the WDK 7.1 of `docs/build-and-test.md`.

| File | Bytes | SHA-256 |
|---|---|---|
| `out\wdm\x86\qemu\rdcuxhci.sys` (the test build) | 611,886 | `1aef324bbcb3cd1544d5a3e1b470289e63cb04317cbbffee92c345c2c52b05d7` |
| `out\wdm\x86\qemu\rdcuxhci.inf` | 49,195 | `6b5d0d76b46de04915ce75650a5daa95f47040c722ac83c613ef23ddd8a63734` |
| `out\wdm\x86\qemu\rdcuhlpr.sys` | 13,952 | `c30c9710cf228f0cea8ead7a9faf81d44faee6e68af9e6d3508904d961de0af4` |

The class driver, from usb-wdm-free (the maintainers' repository) at commit `8f8ad83c33aa0f3f916b4b37bfa3caf1bdbee30b`, its folder `free/audio/uac1/w98se/` as committed in `20bd643f50c8343fd8daf94027e31536332274dc`; `uac1` 0.1.2.0 (the INF's `DriverVer` and the image's `FileVersion`), for Windows 98 SE only. Used in the guest only; nothing of it is tracked here (`docs/legal-provenance.md`).

| File | Bytes | SHA-256 |
|---|---|---|
| `uac1wdm.sys` | 58,976 | `be54bae67f506cb9092984dbf9db9cdcf37a25412deb8e4f662ae334dad9842d` |
| `uac1wdm.inf` | 4,754 | `e069fdb4c6231e323cc8ad71e0581312da3be5220864c4a2ed0986a270177c41` |

The guest: QEMU 11.1.0 (commit e470268ff4), TCG, one virtual processor, `-machine pc -cpu pentium3 -m 256`, the machine of `tests/guests/rdcu-9x/README.md` and its `vm9x.py`: standard VGA, no network, a new qcow2 overlay of xHCI98's `vm/t26/win98-clean.qcow2` (Windows 98 4.10.2222 A with NUSB 3.3; SHA-256 `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee`, only read, the overlay deleted after), the medium (QEMU's `vvfat` over a folder) on IDE 0 slave, the Windows 98 SE CD (`win9x/win98se-4.10.2222.iso`, SHA-256 `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584`) read-only on IDE 1 master, `-device qemu-xhci,p2=4,p3=0`, port 0xE9 to a file. The audio: `-audiodev wav,id=snd0,path=<file>`, one file per start, and `usb-audio` with `audiodev=snd0` on root port 4 (`device_add` at the first plug; on the command line, `-device usb-audio,bus=xh.0,port=4,audiodev=snd0`, for the starts after). The captured file is 44,100 Hz, 16-bit stereo, the wav back end's own format (QEMU resamples to it from the device's 48 kHz); its RIFF and data sizes were left 0, the guest having switched the machine off, so it was read with its 44-byte header skipped.

The files played: two tones made for this reading, 16-bit stereo sines at a peak of 16,000, the same on both channels: `T44.WAV`, 440 Hz at 44,100 Hz for 7.9 s (1,393,604 bytes, SHA-256 `b6f677b4d385872a1ed1b25be136dc3904d69d3337115b934f92448a04119580`), and `T48.WAV`, 1 kHz at 48,000 Hz for 3.0 s (576,044 bytes, `d91d092c8efad500b3b74466aed3c80c8dcbfabf05e061355efaf6bad0e69d14`); and Windows' own `C:\WINDOWS\MEDIA\CHIMES.WAV`. Each played with `sndrec32 /play /close <file>` from Start, Run, and the next play started 15 to 25 s later.

How the capture was read: the left channel cut into 5 ms blocks, the amplitude of 440 Hz and of 1 kHz in each (Goertzel); a tone's span is where that amplitude stays above 1,500 with holes no longer than 0.2 s; inside a span, every run of 2 ms or more of samples under 300 in magnitude is listed; for the 440 Hz plays, the source's sine fitted by correlation to the 1,000 samples starting 400 samples after the hole, over offsets of -200 to 900 samples. Then the counters: the driver's counter block (`xhci_counters.h`, its address the trace's "counters VA low") read from the running guest with QEMU's `memsave` after the last play of each start and decoded field by field. The test build's trace prints each counter only for its first changes, so the trace stops following them during the first stream.

## The install

The install, start `b1`: the Add New Hardware wizard for "PCI Universal Serial Bus", `D:\RDCU`, "USB 3 Controller (Red Hat QEMU xHCI) (RDC)", Windows' CD for `usbd.sys` (`E:\WIN98`), the restart.

Start `b2`: `usb-audio` plugged on root port 4. The trace: a full-speed device, `46F4:0002`, configured, presented as a composite parent with one function (interfaces 0 and 1, class 01/01/00). The wizard for "USB Audio Device", "Specify a location" `D:\UAC1`: "Windows has found an updated driver for this device, and also some other drivers that should work with this device", the updated driver "USB Audio 1.0 (wdm-free)", recommended, taken. No file was asked for during the copy; after Finish Windows asked for its CD once, for `ks.sys`, answered `E:\WIN98`, and asked nothing more. A play then, before any restart: "a sound device is not installed" (point 2 above). Restart.

What the device had after the install (`RDSNAP` in start `b3`): the function `USB\VID_46F4&PID_0002&MI_00`, compatible ids `USB\CLASS_01&SUBCLASS_01&PROT_00,USB\CLASS_01&SUBCLASS_01,USB\CLASS_01`, `DeviceDesc` "USB Audio 1.0 (wdm-free)", `Mfg` "usb-wdm-free", class `MEDIA`, problem 0 in the configuration manager; its parent "USB Composite Device (RDC)", problem 0. `INF\OTHER` holds usb-wdm-free's INF; `SYSTEM32\DRIVERS` holds `UAC1WDM.SYS`, `KS.SYS`, `SYSAUDIO.SYS` and `USBAUDIO.SYS`.

## The plays

Start `b3` (cold, the device plugged from the start) and start `b4` (the same). "Capture" is the span of the tone found in the captured WAV.

| Start | Sound | Source | Capture | Holes inside the span | Windows after it |
|---|---|---|---|---|---|
| `b3` | Logon sound | - | played; the capture grew by 1.38 MB before the desktop | not read (music) | desktop |
| `b3` | `T44.WAV` | 7.900 s | 7.918 s | one, 14.0 ms, 30 ms in | desktop, Sound Recorder closed |
| `b3` | `T44.WAV` | 7.900 s | 7.907 s | one, 14.0 ms, 29 ms in | the same |
| `b3` | `T48.WAV` | 3.000 s | 3.004 s | one, 14.0 ms, 31 ms in | the same |
| `b3` | `CHIMES.WAV` | - | about 0.6 s of sound | not read | the same |
| `b3` | `T44.WAV` | 7.900 s | 7.907 s | one, 14.0 ms, 29 ms in | the same |
| `b3` | `T48.WAV` | 3.000 s | 3.004 s | one, 14.0 ms, 32 ms in | the same |
| `b3` | `CHIMES.WAV` | - | about 0.6 s of sound | not read | the same |
| `b4` | Logon sound | - | played | not read | desktop |
| `b4` | Notepad started (the control of point 3) | - | the program-start sound alone | - | Notepad, closed |
| `b4` | `T44.WAV` | 7.900 s | 7.907 s | one, 14.0 ms, 29 ms in | desktop, Sound Recorder closed |
| `b4` | `T48.WAV` | 3.000 s | 3.020 s | one, 14.0 ms, 33 ms in | the same |
| `b4` | `CHIMES.WAV` | - | about 0.6 s of sound | not read | the same |

A span measured in 5 ms blocks is the source's length plus the 14 ms hole, within a block or two; the source is 7.900 s, and with the hole 7.914 s. The 440 Hz tone read 7,964 to 7,968 in amplitude through each span and the 1 kHz tone 7,949 to 7,950 (half the source's peak; where it was halved was not read); outside the hole no 5 ms block of a span fell under half its median but the first and last few. The phase after the hole, in the four 440 Hz plays fitted (`b3` three, `b4` one): offsets of 616 + 2 x 100.2, 617 and 616 + 100.2 samples from the start's own (one period of 440 Hz is 100.2 samples), each the hole's length modulo a period, where a lost stretch would have given 0.

`sndrec32` closed itself after each play, the next Start, Run worked, and the trace went on. Each start ended with `SHExitWindowsEx 1`: the shutdown sound's stream opened and closed, then "quiesce: halted, USBSTS=00000001" and QEMU ended.

## The driver's trace

Each stream, the same in both starts: the streaming interface's alternate setting 1 selected ("interface selected, number/alt=00000101", "endpoint mask=00000004"), the bandwidth counted ("iso budget counted=00000047"), isochronous URBs answered until the stream ends, then the endpoint stopped (Stopped event, completion code 0x1A), the queued transfers cancelled, and alternate setting 0 selected ("number/alt=00000100", "iso budget counted=00000000"). Start `b3` had 17 streams (the logon sound, a program-start sound and a file for each of the seven plays, the start of `RDSNAP`, the shutdown sound) and `b4` 9 (the logon sound, Notepad's start, two for each of the three plays, the shutdown sound); every selection's URB ended with success ("thread URB done, function/status=01000000"). A Ring Underrun event (completion code 0x0E) came at the end of 3 streams of `b3` and 2 of `b4`, when the class driver had no request queued behind the last. "stopped dequeue not read, slot << 8 | dci=00000102" came at 2 stops of `b3` and 4 of `b4`, with nothing after it but the cancellation and the selection, as at the other stops. No pipe was reset, no request was refused, and no line names a fault.

The counter block after the last play of each start:

| Counter | `b3` | `b4` |
|---|---|---|
| endpoints opened, select endpoints requested | 15, 15 | 8, 8 |
| transfers submitted, completed, cancelled | 11,399, 11,290, 109 | 5,817, 5,759, 58 |
| iso packets answered | 45,117 | 22,991 |
| iso packet errors, iso missed service errors | 0, 0 | 0, 0 |
| URBs refused - malformed, selects failed | 0, 0 | 0, 0 |
| every counter of a failure, refusal, error, miss or time-out (39 in all, those above among them) | 0 | 0 |

Iso packets answered against the sound: one packet per millisecond of a stream; `b3`'s capture is 46.9 s long, with the silences between plays not streamed.

## Not read

- A real audio device, on `uac1wdm.sys` or on `usbaudio.sys`, and a real machine.
- The 14 ms hole's cause (point 1).
- Recording; the mixer; an unplug while playing (usb-wdm-free's own records name it a known issue of `uac1` on 98 SE); Windows' own UHCI stack with `uac1wdm.sys`.
- `usbaudio.sys` was not read again here; issue 0019's readings stand for it.
