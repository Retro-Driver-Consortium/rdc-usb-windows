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
