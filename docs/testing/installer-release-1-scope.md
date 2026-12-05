# Installer release scope host readings

The initial host build used Windows commit
d1e9d7dfb5d45681cc0e8284873908707f34dd57, core commit
d8c327fc8ff03b784dd09b33924b0e78a22187e4 and class commit
fc06f70ba73673b2110fdbe15b520a63d1ec2520. Design record
[0115](../design/0115-release-1-installer-system-gate.md) specifies the gate.

The host runner exercised 15 full and 41 scoped checks. The scoped checks
used staged console, wizard, Setup and engine code with simulated version
reads. They covered the early refusal, the log boundary, audio and boot
arguments, console help and the absence of a WPA plan on 98 SE and 2000.
The wizard help fixture ran in each scope.

The builds produced ten installer images per scope. The import check
verified the binaries against their allow lists. The x86 installer
headers declared subsystem 4.0, and the scoped x86 allow lists were
checked against the tracked 98 SE, ME, 2000, XP and Server 2003 tables
as mapped for each image. The legacy export inventory includes
COMCTL32.DLL export ordinal 17 on NT 3.1. NT 3.1's loader rejected
subsystem 4.0 console programs in the separate reading linked by 0115.
This validation used host fixtures and image inspection.

Base archives were assembled with `make-packages.ps1 -Flavour release
-Release` and verified with `-CheckDownloads` in both scopes. Staging
reused the pinned driver inputs and stamped the test DriverVer date.
The full archive held 174 files, including BOOT and WinWDM. The 98-up
archive held 79 files. Inspection confirmed the absence of BOOT, WinWDM,
Windows 95 installation instructions, boot switches in INSTALL.BAT, the
legacy audio help line and the WPA plan line from the scoped package.
The pinned 98-up external archive also passed `-CheckDownloads` and
combined-tree verification.

| Base archive | SHA-256 |
|---|---|
| Full | 613d1e526d3aa0fa6656f5622c961b3dbdbcd3ab81bc615f3222c77e23d6915c |
| 98-up | 1b5cae92fa0c49d360db8ac73e8ad4a4107429a5f6b51a3096d89a6f5bc04f00 |

## Package text follow-up

A host build of 10c6218838b3a8df9788ccd5b13aaf72880c8809 rebuilt the
98-up installer images against the core checkout above and reused the
staged driver inputs, with class pin
fc06f70ba73673b2110fdbe15b520a63d1ec2520. The release archive was built
with `make-packages.ps1 -Flavour release -ReleaseScope 98-up -Release`
and verified with `-CheckDownloads`. It held 79 files. It carried the
scoped batch without the F6 floppy instructions and the six INF comment
rewrites from that commit.

| Base archive | SHA-256 |
|---|---|
| 98-up from 10c62188 | 7b4723ae650fad516b51f96f0518d45ff4fca90cef397af416c9c3eac13d442e |

The host build of b03a493cef79881aa8b6fe7470a0408d1eee721d used the same
pins and package commands. Its verified archive also held 79 files. All
32 INFs passed the legacy-text scan. Four INF comments differed from
the preceding archive, and the INF directives matched throughout.

| Base archive | SHA-256 |
|---|---|
| 98-up from b03a493c | 55253d2d2bdc455d971480c0858b1f16811955dddab469b7ddd9a88baaea170a |

The targeted check run passed all 24 cases. With the script gate absent,
the wizard's three scope guards removed in a scratch source copy, and the
package fixes absent, 16 regression assertions failed as expected. The
packager accepted a changed pinned header and all three injected legacy
phrases before the corresponding checks were added.

The host build of 2a82c39af650b300a6116915070ca4e4ac1b63e6 used the same
pins and package commands. The verified archive held 79 files and 32
INFs. Its x86 console installer carried both runtime console probes.

| Base archive | SHA-256 |
|---|---|
| 98-up from 2a82c39a | ed84b8a33d3132683b0648b1ea48fe90c88cfabb30066d4abe599d366977fb90 |

## Console refusal follow-up after merging development

The host build of e77975404577d620682a9eb344ae79f8d06582ae
built and checked the imports of ten installer images in each scope.
It used core commit d8c327fc8ff03b784dd09b33924b0e78a22187e4 and
class commit 29fca38fb4a78e300c8c264261b6dc3e94768d53. The 98-up
archive used the same package commands with rebuilt installer and class
inputs and the other staged driver inputs. The archive check passed
with 80 files and 32 INFs. The staged storage receipt matched the scoped
files.

| Base archive | SHA-256 |
|---|---|
| 98-up from e7797540 | 3e1a49d1418a9492ad3e96ff5368692bd85ba022c581f0f2d444a509a64c3121 |

The host suites passed 218034 checks across 154 suite runs. Before the
fix, six cases reproduced waits for redirected output or error and
for read-only or maintenance runs. Removing the argument-value skip
from the corrected source caused both switch-as-value cases to fail.
All 65 scoped console checks passed with the skip restored.
The build-check self-tests passed all 922 cases. Task 11.30-R still
owes the Windows 98 SE and Windows 2000 guest readings.

## Windows 95 compatibility report and refusal wait fixtures

The scoped host fixtures supply a 9x version report with an NT-only
export available. The five gates refuse with the compatibility-mode
message before package work or log writes. The fixtures get the
release 2 refusal for a Windows 95 report with no loaded NTDLL.DLL
and for a Windows 98 First Edition report with NTDLL.DLL loaded but
no NT export. The 98 SE, Me, 2000 and XP fixture reports pass the
scope gates. A separate NT 6.2 fixture checks the inexact version
result and retained structure size when RtlGetVersion is unavailable.
Before the fix, seven checks failed,
including all five compatibility-mode refusals. Changing the inexact
threshold to 6.3 failed the 6.2 fixture. All 88 scoped checks passed
with the fix and the original threshold. Task 11.30-R carries the
compatibility-mode reading on XP and either Windows 7 or Windows 10.

The earlier refusal-wait fixtures failed in separate altered copies
when /log skipped the following /quiet, when /set left a /list value
to be read as a switch, and when valid Tool Help snapshots were left
open. The restored suite passed all 84 checks.
Task 11.30-R carries the direct and batch launch readings on Windows 98 SE
and Windows 2000.

## Compatibility modes on Windows 7 x64

A single emulator reading on Windows 7 x64 (build 7601), made for task 11.46: a small test program and the console installer of both package scopes run under each AppCompatFlags Layers entry. Observed:

- Under NT4SP5, WIN2000 and WINXPSP2, GetVersion, GetVersionExA and RtlGetVersion all changed. RtlGetVersion returned 4.0.1381, 5.0.2195 and 5.1.2600.
- Under WIN98 and WIN95, GetVersionExA reported the Win32 Windows platform (4.10.2222 and 4.0.950), GetVersion set its 9x bit, RtlGetVersion still returned 6.1.7601, and ntdll.dll exported NtClose.
- The 98-up console printed "Turn off compatibility mode for Setup and run it again." under both 9x layers. Under NT4SP5 it printed "This system is supported from release 2". It printed 5.0.2195 under WIN2000 and 5.1.2600 under WINXPSP2. The full console printed 4.0.1381 under NT4SP5.

The runner did not capture usable exit codes, so only the output text is recorded. Windows XP and Windows 10 x64 were not read.
