# Hosted audio and MIDI on older NT

Design record 0097, question 1874. The host runner made 119 suite
runs with zero failures using core 7504d581. test_ntinst made 1515
checks for the switches, system gate, set presence, INF class bindings,
per-device defaults and ownership rules. At installer commit 14fe0ceb,
test_ext_ntw made 416 checks. Its file and registry fixtures ran the NT
uninstall body with a complete install record, an absent record,
changed bytes, a key deletion failure and a boot-disk key.

The expanded test_ext_ntw suite made 426 checks with zero failures.
Its NT plan refused a complete audio package with /audio selected
when the destination image existed without recorded ownership.

The console and windowed installers built for x86 and amd64. The x86
class images built from rdc-usb-function-drivers ff11b329. The older NT
import check accepted all 56 rdcuaud.sys imports and all 53 rdcumidi.sys
imports. A host fixture ran the package staging block with a complete
set, no set, a partial set and a wrong class commit. Only the complete
set staged all four files.

No NT guest was started. Wave and MIDI enumeration and use on NT 3.1,
3.50, 3.51 and 4.0 remain owed. The Windows 95 installer has its own
[host record](windows-95-audio-midi.md). Its guest readings with the
external rdc-winwdm WinMM presentation remain owed.

## Guest readings with the released packages

Emulator readings of rdc-usb-windows 0.2.1.0 (Setup with /audio) under
rdc-winwdm 1.7 on Windows NT 3.1, 3.50, 3.51 and 4.0, single runs, with
HOSTCTL wave install and HOSTCTL midi install typed (and, on NT 3.x,
HOSTCTL host register). No real machine was read.

- Playback, recording (1000 and 1500 Hz, full length) and two programs at
  once worked with the UAC 1.0 and UAC 2.0 test models on all four, and
  playback with usb-audio on NT 3.50, 3.51 and 4.0.
- Unplug and plug again worked on NT 3.50, 3.51 and 4.0. On NT 3.1,
  unplugging a playing device, or shutting down with one attached, stopped
  Windows with STOP 0x0000000D in rdc-winwdm's host.
- MIDI output opened and sent on NT 3.50, 3.51 and 4.0; on NT 4.0 the
  model received the notes. NT 3.1 kept its own MIDI driver on this route.
  MIDI input was not read.
- Playback had gaps of about 10 ms. On NT 4.0 with rdc-winwdm's mixer on,
  a 10 second tone had 1 to 25 gaps over three runs; with the mixer off
  (HOSTCTL audio set softwaremixer=0 volumecontrol=0) it had none in three
  runs.
- UAC 3.0 was not read.

The statements above that no NT guest was started are superseded by these
readings.
