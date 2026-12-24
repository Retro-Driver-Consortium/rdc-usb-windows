# Windows 95 USB audio and MIDI installer

Design record 0097, Windows 95 section. The host runner made 119 suite runs
with zero failures using core 7504d581 at installer commit 14fe0ceb.
test_ext_w95w made 283 checks. Its fixtures cover absent and incomplete
packages, the optional selection, copy and rename failures, interrupted
updates, matching files and SetupX copies at removal, and preservation of
changed files and the external kit's driver and INF.

The expanded test_ext_w95w suite made 330 checks with zero failures.
The Windows 95 route ended without writes after an audio decline. It
recorded and installed the selected files on retry after a copy
failure, requested a restart, retired the older SetupX copy and
removed the recorded audio files on uninstall.

The x86 and amd64 console and windowed installers built. A host fixture
ran the packaging block against the class images built from ff11b329.
The complete set produced the NT and Windows 95 payloads with matching
images and dated Windows 95 INFs. The absent, partial and wrong-pin
cases staged no audio files.

The checked x86 images have 56 imports in rdcuaud.sys and 53 in
rdcumidi.sys. The Windows 95 PortCls module definition
(src/kernel/portcls95.def at rdc-winwdm b3219d7) names the eight and six
PortCls imports respectively. The remaining names resolve to WINWDM.386
in winwdm-names.csv. These are source and image checks on the host.

No Windows 95 guest was started. Hardware INF binding, actual wave
playback and capture, MIDI input and output, and removal with the
external rdc-winwdm WinMM presentation remain owed on Windows 95 RTM,
OSR2 and OSR2.5.

## Guest readings with the released packages

Emulator readings of rdc-usb-windows 0.2.1.0 (RDCUINST /audio) under
rdc-winwdm 1.7 on Windows 95 OSR2 without the OSR 2.1 USB supplement,
one run per device, the USB controllers present when Setup ran. They
supersede the statement above that no Windows 95 guest was started, for
OSR2 only. Windows 95 RTM and OSR2.5 were not read, nor was any real
machine.

| Device (controller) | Playback | Recording | MIDI out | Unplug and plug again |
|---|---|---|---|---|
| UAC 1.0 test model (UHCI) | opens; broken up | 1000 and 1500 Hz, full length, slow | notes received by the model | played and recorded again |
| UAC 2.0 test model (EHCI) | opens; broken up | 1000 and 1500 Hz, full length, slow | notes received by the model | not read |
| usb-audio, playback only (UHCI) | opens; broken up | none, as the device has none | none | not read |

Playback was far slower than real time, and between a third and two
thirds of the captured sound was silence. Recording 5 seconds took 24 to
29 seconds. The cause is not diagnosed: the same tones on Windows NT 4.0
played at full speed. Windows 95 opened its Update Device Driver Wizard
for each device, at first use and again after plugging it in again; in the
two runs marked not read the wizard was still open when the program
looked for the device. MIDI input was not read.
