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
