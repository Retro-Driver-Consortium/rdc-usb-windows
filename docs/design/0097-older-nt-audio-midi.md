# 0097 - Hosted USB audio and MIDI on older NT

Status: Agreed under the maintainers' standing instruction, question 1874.
Scope: rdc-usb-function-drivers task 7.12 and record 0050 section 4.5,
with rdc-winwdm record 0049 and its NT implementation at 192368f.
Extends records 0002 section 9.7, 0057 section 6 and 0077 section 2.1.

## Install

Recommend one optional Class row for USB audio and MIDI. Audio functions
(including any MIDI within them) bind to rdcuaud.sys. A lone MIDIStreaming
function binds to rdcumidi.sys. Use the three AudioControl/IAD rows and
the one MIDIStreaming row from the class source's undecorated model
tables. Use NT-only input INFs for the existing HOSTCTL-shaped import
path, with the class defaults and without native multimedia setup or
service registration. Audio 3.0 and MIDI 2.0 retain their source defaults.
Use only x86 images from the selected class source, with its import
checks and an oldest-NT import surface check. The four winwdm package
files travel together and are never passed to the Windows 95 installer.

The NT command-line route offers the row unchecked. /audio selects it,
and /noaudio leaves it out of the run. Explicit selection without the
set and any selection switch on an unsupported system are errors.
Absent files suppress the row, and a partial or unreadable set is a
package error. /list and the older NT window show the choice in the
plan. The existing interactive console asks when the row is available.
The window continues to direct users to the command line for writes.

Stage the INFs in the installation directory. Install the two kernel
images and WDMHOST driver keys via the existing NT writer and restart
flow. Protect existing unrecorded hosted keys, images and staged INFs.
An update without the row selected leaves an earlier install in place. Uninstall
uses the existing recorded keys and hash-checked files, including both
staged INFs. An absent or unreadable ownership record does not permit
name-based removal of these entries. Boot-disk protection remains in
effect.

The external rdc-winwdm kit owns the system copy of WDMWAVE.DLL and the
shared Drivers32 slots. Direct the user to that kit's HOSTCTL wave install
and midi install commands once the hosted class drivers are in place.
The RDC uninstall leaves those registrations for the kit to manage,
since other hosted filters may use the same registrations. Do not
bundle any of the host kit's binaries.

## Checks and owed work

Host cases cover each package state, default and explicit choices,
unsupported and conflicting switches, the exact IDs and settings,
separation of the two services, recording and removal ownership, and
separation from the Windows 95 route. Exercise the NT plan with both
hosted INFs and images, including the interactive default and refusal
paths. Exercise both package layouts and a rebuild after switching to a
class pin without the set. Run the host suites and text, list, arrival
and import checks. Run the standard installer arrival check through
completion before merge, with the lane fragments gathered by the batch.
NT 3.1, 3.50, 3.51 and 4.0 guest readings with wave and MIDI clients
are still owed. No later-system audio or MIDI route changes.

## Question 1874

(a) Recommended: use one opt-in NT row and keep shared WinMM registration
with rdc-winwdm. (b) Have the RDC installer take over WinMM registration.
(c) Wait for the Windows 95 kit before offering the NT driver set.

## Windows 95 after the host kit merge

The Windows 95 route follows the same optional Class row and switches.
Use a separate winwdm/audio95 set so older packages that carry only the
NT set still read as before. Package the same two checked x86 images
with the Windows 95 hardware INFs. The hardware IDs and defaults follow
the NT set. SetupX binds hardware through DevLoader *WDMKIT and
NTMPDriver. Stage the images in SYSTEM32\DRIVERS before exposing the
INFs in INF\OTHER. Windows matches those INFs when the devices are
enumerated. Neither INF installs WinMM presentation.

The Windows 95 route records the four payload files before putting them
in place. Updates protect files without recorded ownership and leave an
earlier install alone when the component is skipped. If the user declines
the audio prompt and no work remains, show the existing no-change
message. Removal uses the Windows 95 recorded-file flow after
controller removal, including SetupX INF copies by hash. Losing the
record does not authorize name-based recovery for these files.

rdc-winwdm record 0049 at b3219d7 assigns staging, registration and
removal of WDMWAV16.DRV and WDMWAV16.INF to the external kit. Its ordinary
desktop Setup stages the pair. Its /Winmm95Test and MEDIA devnode paths
are for the kit's guest readings. The RDC installer directs users to the
kit and does not invoke those paths or write their system registration.

Host cases cover package availability and switch choices, hardware INF
IDs and defaults, selected file placement, ownership, retry and
removal. Exercise the route's read, question and run with an audio-only
selection, and confirm that declining audio ends a run with no other
work. Windows 95 RTM, OSR2 and OSR2.5 guest readings with the external
kit and both types of WinMM clients remain owed.
