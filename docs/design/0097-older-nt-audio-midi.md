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

## Sound connected by Setup on NT 3.1 to 4.0

This section replaces, for NT 3.1 to 4.0, the two sentences above that
direct the user to the kit's HOSTCTL wave install and midi install
commands and that leave the registrations for the kit to manage on
uninstall. The maintainers decided that the "USB audio and MIDI" choice
makes sound work by itself. rdc-winwdm's HOSTCTL still makes and removes
every Drivers32 entry, under its own rules (rdc-winwdm record 0181,
section 15). Setup writes no Drivers32 value, copies no file of the kit
and bundles none. The Windows 95 route does not change.

### The mark

Each hosted audio and MIDI driver key that Setup writes
(Services\WDMHOST\Drivers\rdcuaud and ...\rdcumidi) gets the REG_DWORD
value WinMM, 1, which is what HOSTCTL install writes for a driver whose
INF has Class=Media. It is written and read back with the key and goes
with the key. It is written whether or not the sound can be connected in
this run, so that a later rdc-winwdm upgrade or repair, which runs
HOSTCTL winmm auto, connects it.

### Finding the kit's HOSTCTL

The kit is found by what it can do and not by its version number. The
folders looked at, in this order: the InstallLocation value of
HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\WdmKit, where
there is one, and %SystemRoot%\WINWDM. In each folder, HOST\HOSTCTL.EXE
and then HOSTCTL.EXE. A HOSTCTL.EXE can connect sound where

- the file holds the text "HOSTCTL winmm auto", the line of its help for
  that command (the two images carry no version resource), and
- WDMWAVE.DLL is in the same folder, which is where HOSTCTL takes the
  copy it puts into the system.

rdc-winwdm 1.7 gives such a pair on NT 4.0. On NT 3.1 to 3.51 its Setup
keeps HOSTCTL.EXE and no WDMWAVE.DLL; rdc-winwdm 1.8 keeps both in
%SystemRoot%\WINWDM. An earlier kit's HOSTCTL has no winmm command.
Where no pair is found Setup does not start any HOSTCTL, finishes as
usual and says what to run.

### Install and update

After an install or update with the choice selected has written
everything else and has not failed, Setup runs the pair's
HOSTCTL winmm auto, hidden, and waits up to 120 seconds for it. A
process that has not ended by then is ended by Setup, so that it cannot
change anything later; HOSTCTL records what it makes before it makes it,
so the uninstall still finds it.

HOSTCTL's exit code does not say that everything is connected: with no
free MIDI entry winmm auto still answers 0. Setup therefore reads the
[Drivers32] section afterwards, as HOSTCTL does, and reports from what it
finds there:

- a wave and a midi entry name wdmwave.dll: sound and MIDI are connected;
- a wave entry only: sound is connected and MIDI is not;
- a wave entry, and HOSTCTL did not exit 0: HOSTCTL reported an error,
  and the commands to run if sound or MIDI is missing;
- no wave entry: the drivers are installed and their sound is not
  connected, with the commands to run.

Setup reads the registry key that NT maps the section to, which needs no
import beyond those it has; HOSTCTL's writes go there. An entry typed into
SYSTEM.INI alone, with no registry value, is not seen: the only effect is a
report or an uninstall warning that does not count it.

None of these changes Setup's own result. Setup never takes an entry
itself and does not ask for one: HOSTCTL takes NT 3.1's wave and midi
entries only when they are empty or name the system's mmdrv.dll with no
device at all, so an existing sound card keeps its entry, and the user
can still hand the wave entry over with HOSTCTL wave install, undone by
HOSTCTL wave remove. The list of the plan says whether the run will
connect sound.

A run with the choice not selected changes neither an earlier mark nor
any registration. A HOSTCTL wave install or midi install that the user
ran earlier stays the user's: winmm auto adds only what is missing and
records only what it added. rdc-winwdm's removal of a wave entry takes
the mixer entry that its HOSTCTL recorded along with it.

### Uninstall

Only where the hosted audio and MIDI keys are to be removed (not on a
system kept for USB boot), and only where no other key under Drivers has
a WinMM value that is not 0; with such a key the entries stay for that
driver. Where that cannot be told, the entries stay, and Setup says so and
names the commands for the case that no other driver uses them. Where the host's key has a nonzero WinMMAuto, Setup runs the
kit's HOSTCTL winmm remove before it deletes the keys, with the same
limit on the wait. This needs no WDMWAVE.DLL. It takes back only what the
automatic step made. A failure or a nonzero exit is said, the audio and
MIDI keys are kept and the uninstall counts as failed, so that running it
again retries. Where no HOSTCTL that has the command is found, the kit or
its program is gone; Setup says so and goes on.

After that, where a wave, midi or mixer entry still names wdmwave.dll
(one the user made with HOSTCTL, or one that could not be taken back),
Setup says which commands of the kit remove it.

### Checks

Host cases: the mark on both keys and no other; the candidate order and
each way a candidate is refused; the three reports after winmm auto and a
process that does not end; no HOSTCTL started without a pair; uninstall
with and without another marked driver, without WinMMAuto, with a failing
winmm remove, without HOSTCTL and with entries left over. Guest legs on NT 3.1, 3.50, 3.51 and 4.0, NTFS, with and without
another sound card: install, restart, playback and capture without any
typed command; uninstall leaves Drivers32 as it was.

## A kit without its host service

rdc-winwdm 1.7 and earlier make no WDMHOST service on NT 3.1 to 3.51:
their guide has the user run HOSTCTL host register. Where Services\WDMHOST
is absent on NT and the kit's %SystemRoot%\WINWDM\KIT.ID is there, Setup
does not say that rdc-winwdm was not found: it says that the host service
is not registered and names HOSTCTL host register and the kit's
nt3-4\host\ folder, and changes nothing. This adds to design record 0054.
