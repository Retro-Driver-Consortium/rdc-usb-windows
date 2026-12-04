# 0115. Release 1 installer system gate

The maintainers' decision is "Refuse with a release-2 message".
"This system is supported from release 2" is approved verbatim.

Agreed. Task 13.5 covers the package, and 13.5-R covers its guest
reading. This record follows roadmap questions 2032 and 2034, the USB
boot exclusion in question 2036, and the installer runtime and imports
in record 0057 sections 3, 5 and 13.

The build switch is -ReleaseScope full|98-up, with full as the default
and RDCU_SCOPE_98UP defined for the scoped installer. In 98-up Setup,
the console and the wizard refuse Windows 95, Windows NT 3.1 through 4.0
and Windows 98 First Edition before reading the package or changing the
system, whenever the loader starts the program. They use refusal exit
code 1. Full keeps the existing routes, messages and exit codes,
including its First Edition rejection.

The x86 Setup, wizard and finishing program link WINDOWS,4.0. The
console and script installer link CONSOLE,4.0. This keeps the wizard's
existing Windows UI subsystem and static imports. Setup and the console
provide the refusal on the legacy systems where they can load. On NT
3.1 the loader rejected subsystem 4.0 console programs before entry in
docs/testing/nt31-msvc6-nt4ddk-load.md. The wizard also needs property
sheet exports that NT 3.1 and NT 3.5 lack. Its startup refusal applies
where the wizard can bind and run. The tracked legacy and release 1
export tables check the scoped x86 allow lists and the import check
holds the binaries to those lists and subsystem headers.

The scoped build hides the Windows 95/hosted NT audio help and refuses
its switches. It hides boot choices and refuses boot switches with the
release scope wording, "USB boot will be available in release 2."
The nt-x86 and nt-x64 package families still carry Windows 2000 and
later drivers. The scoped base ZIP omits BOOT because its full-scope
assembly consumes winwdm inputs. Full still builds the complete
package with those inputs.

In 98-up, Setup, the console, the wizard, the script installer and the
engine refuse a Win32 Windows report when the loaded ntdll.dll exports
NtClose. The lookup checks for an NT entry point without calling it or
using version numbers supplied by a compatibility layer. It adds no
static import and reads no fixed address on 9x. The refusal says to turn
off compatibility mode for Setup and run it again. It returns exit code
1 before package reads, log writes or changes to Windows. The release 2
refusal is expected on genuine Windows 98 First Edition by inference
from the 98 SE NTDLL.DLL stub. Its file version (4.10.0.1998) and SHA-256
are recorded in [`docs/gap-analysis/README.md`](../gap-analysis/README.md#windows-9x-ntdll-exports).
No First Edition stub was read. The same refusal is expected on
genuine Windows 95, for which the NTDLL.DLL stub exports have not been
recorded here. Windows 95 is in release 2 scope. Genuine 98 SE and
Me remain eligible because their shipped NTDLL.DLL stubs export no
NtClose. The Me stub is version 4.90.0.3000. Both stubs are recorded in
docs/gap-analysis/user-exports-9x-ntdll.csv.

The gate stops the process before any later platform read can use the
lied 9x identity, so the journal, upgrade, wizard and other platform
reads need no change. Both scopes preserve a Win32 Windows report
before looking up RtlGetVersion. The full scope therefore uses the same
reported platform as its other platform reads. An NT version report
still uses RtlGetVersion when available to avoid the 6.2 cap. Without
it, an NT report of 6.2 or later remains inexact and the version read
fails with its size retained.
Amendment (maintainers: "Docs only"). Task 11.46 tells users to run Setup
with compatibility mode off in the README, installation guide,
troubleshooting page and release notes. The proposed code change would have
used the NtClose export to identify NT and RtlGetVersion to read its
version. The upgrade lock, the full-scope x64 boot default and the EHCI
service-pack check read GetVersionExA directly and stay as they are.
A single emulator reading on Windows 7 x64 (build 7601) is the reason the
code change was not taken; it is recorded in
[the scope test record](../testing/installer-release-1-scope.md#compatibility-modes-on-windows-7-x64).
It covers Windows 7 x64 only.
Host fixtures exercise all five gates with the mismatch and with
genuine legacy and eligible reports. Task 11.30-R also books the mismatch
reading on XP and either Windows 7 or Windows 10.

First check both scope policies and exercise the console, wizard, Setup
and engine gates with synthetic version reads and checks for early
refusal, arguments and usage. Then build and inspect both installer
sets. Finally assemble and verify both release packages. The 98-up
package check rejects leaked legacy and BOOT paths, including in the
archive, legacy help and the WPA plan line. Its rendered README and
batch file omit Windows 95 installation and boot instructions.

The scoped console flushes its refusal. It waits for Enter only when a
probe identifies a private interactive console. It exits immediately if
any of standard input, output or error lacks a console, or for
/unattended, /quiet, /nopause, /yes, /list, /devices, /set /show or
/selftest. The console recognizes /unattended and /quiet here as script
hints for skipping the refusal wait. Switch values are skipped when
reading these arguments.
On NT 3.5, 3.51 and 4.0 the console exits immediately after the refusal
because neither console probe is available.

The console resolves GetConsoleProcessList at run time and waits only
for a count of one. Where that export is absent, the x86 build uses
a Tool Help process snapshot to recognize a direct Explorer launch.
Other parents, including a command interpreter running a batch file,
and failed or unavailable probes yield immediate exit. This fallback
can miss new consoles created by launchers other than Explorer.
docs/gap-analysis/user-exports.csv records the available exports.
The refusal, prompt and wait precede engine initialization, package
reads and log writes. Host fixtures exercise the decision with synthetic
streams, process counts, parent processes and arguments. The export table
shows that the console uses Tool Help on Windows 95 RTM and 95 OSR2.
Windows 98 First Edition is expected to use the same fallback by
inference from the 98 SE exports. Those legacy launch cases and the
fallback on Me remain unread. Task 11.30-R carries the direct Explorer
and command-interpreter batch readings on Windows 98 SE and 2000,
including the 9x COMMAND.COM parent assumption.

The scoped batch text also omits the F6 floppy reference. In
scripts/make-packages.ps1, Get-InstallerText renders and checks the
README and INSTALL.BAT templates, and Test-NormalTree compares
their staged copies with that rendering. Update-ScopedInfComments
requires each pinned INF header rewrite to match exactly once.
Test-NormalTree reads every staged 98-up INF and rejects First
Edition, Windows 95 and rdc-winwdm. The packaging fixtures in
tests/test-checks.ps1 stage sample INFs and read the result to verify
that the rewrites preserve the remaining comments, notices and directives.

The scoped package verifies the original FD storage receipt before editing
INF comments and writes a receipt for the staged hashes. Full retains the
original receipt and its bound files.

The scoped script installer applies the release 1 system gate before
WOW64 dispatch and before /selftest, using the same refusal as the
console. Full keeps its startup order. The check suite verifies the
gate before the selftest, the Setup gate before its selftest and path
resolution, and the exclusions of the wizard's boot page and both
boot-offer calls.
