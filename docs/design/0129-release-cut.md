# 0129 - Scripted Windows release cut

Status: proposed. Roadmap task 13.18 supplies the scope and the proof run.

## Build and cut

Superseded for 0.1.2.0 and later (maintainers): the release has one download, rdc-usb-windows-<version>.zip, with the existing base payload and root readme.txt. The release excludes EXTDRV and uses no external driver pin. The two-download layout below records 0.1.1.0. See [design record 0137](0137-single-release-download.md).

Keep the developer build and its two flavours. A separate build-release.ps1
runs the shipped targets and package assembly so the cut can schedule that
work alongside source checks, check self-tests and the two host test runners.
The cut uses detached local clones of the candidate and the pinned
dependencies. An explicit dry-run commit can predate this tooling. In that
case the launcher supplies the build orchestration and the candidate supplies
the source and release pins. A real cut takes its tooling from the tagged
checkout. The candidate checkout fails validation if Git reports an ignored
file under src/, since such a file could be read without entering a cache key.

Parallel targets publish into disjoint folders. The xHCI bus and helper
stay together because their INF check consumes both. The two network
miniports share one INF and have one publication step per architecture.
The parallel runner requests architecture-specific installer, Tree and mark
stages. Each WDM worker cleans its own outputs. The developer All target
continues to clear the port-filter output before prerequisite checks.
Where the function-driver inventory supplies the released images,
packaging reuses those bytes. RDCUQUAL builds the DOS image with the
pinned build.cmd and its NOHOSTTEST option.

A target cache includes the bytes of its broad source roots, pinned
dependencies, build scripts and the selected kits. EHCI includes the shared
WDM directory. The WDM port filter includes the VxD directory. The BOOT
converter includes the provenance record that supplies its generated
rdcubpin.h. Files outside the source and test trees are shared inputs,
including repository documents, build tables and new non-ignored files. The runner
checks source files copied into stages against the declared roots and
checks the publication inventory after all targets join. The stamp includes
the normalized arguments, release scope, version, DriverVer date, named
RDCU and compiler controls, tools resolved from PATH, and include and library
inputs. Session variables and scratch paths are outside the stamp. Explicit
kit paths enable reuse. The standalone build can use its usual local tool
directories without reuse.

The Windows 2000 DDK setup generates dirs indexes for the kit samples.
The release build runs build.exe in its own stages. Its kit fingerprint
includes the build tools, setup scripts, headers and libraries and omits
the generated root and sample-tree dirs indexes. Declared include and
library paths and response files are fingerprinted separately.

Each cache entry stores its output and build log with their digests and a
key-manifest.json with the named key inputs. File rows hold content hashes
and option rows hold hashes of individual values. Checkout and scratch
paths use logical roots. The manifest's canonical JSON hashes to the entry key.
A toolchain-free fixture checks the same candidate in two output roots,
and a shipped build checks restoration across separate checkouts. A
rehearsal can reuse an entry with warning findings and audits the same bytes
as a fresh build. Release auditing fails on warning findings from either
path. Windows host suites use their testcache.ps1 source and tool stamps in
a persistent stage and cache. The Core hosts use a persistent checkout
identified by the pinned tree and toolchain stamp. The cold/warm comparison
checks that the target inventories survive cache restoration.

Check the outputs and offline guest evidence before signing. Only the Windows
x64 driver families and their catalogs are signed. The function driver and
external payloads retain their pinned bytes. The release signing password
stays in a SecureString and the imported certificate is removed from the
store. Package the base and cumulative external downloads in ordinal order
with the cut date, then read both ZIPs back and verify them. The cut writes
its record, release snapshot and patch under the output directory.
The warning gate includes compiler and linker sidecars and diagnostics
from the host-test builds. The audit records failures against the logs. A dry run continues through
independent checks, signing, repacking, verification and record creation,
then returns failure if any step failed. Checkout and input validation
must succeed before the cut has a candidate to work with. A real cut stops
on failure after collecting any parallel work already started.
The cut records the toolchain and build settings passed to its workers.

The rehearsal runner removes its temporary cut/src tree after the dry run.
If Windows denies deletion of a read-only file, cleanup clears that
file's read-only attribute and retries within the tree, without following
links or junctions. The dry-run fixture supplies a read-only loose-object
file, and fixture repositories set their own Git line-ending policy so the
warning audit applies to their output as usual.

## Draft markers in release text

The maintainers' N1 instruction keeps draft statuses in
`docs/design/notes-user-wording-drafts.md` and removes the inline markers from
user documentation. Existing wording approvals still apply.

The cut checks the source user documents and the selected download readme
during preparation. After staging, it checks the package tree's text files
as well, including carried files, generated text and installers' input
files. Each occurrence of the draft marker fails the check regardless of
case. The check skips the design directory.

The host fixture runs the check on clean and marked documents, demonstrates
that a marker in the design directory passes, and checks the working tree.

## Verification

Superseded for 0.1.2.0 and later (maintainers): the release has one download, rdc-usb-windows-<version>.zip, with the existing base payload and root readme.txt. The release excludes EXTDRV and uses no external driver pin. The two-download layout below records 0.1.1.0. See [design record 0137](0137-single-release-download.md).

Exercise input refusal, step ordering, signing password handling, cache hits
and invalidation, and guest verdicts with toolchain-free fixtures. Compare cold
and warm shipped builds with the developer build. Compare shipped images
allowing for compiler PE timestamps and checksums. Read the staged and
repacked images, pinned payloads, catalog dates and catalog membership.
Measure cold and warm wall times in the proof run. Task 13.18 stays open until
the proof run is recorded.

## Rehearsal findings

Superseded for 0.1.2.0 and later (maintainers): the release has one download, rdc-usb-windows-<version>.zip, with the existing base payload and root readme.txt. The release excludes EXTDRV and uses no external driver pin. The two-download layout below records 0.1.1.0. See [design record 0137](0137-single-release-download.md).

Keep the developer build's skip advisory, complete source files, and default
stage paths. Only the parallel runner requests architecture-specific stages.
Build products are checked against their declared inventory after the workers
join. Every target key includes all tracked Windows src/ files, including
files read directly from outside a target's stage. Sharing these inputs
trades some cache hits for coverage of reads computed by build scripts.
The class storage key also reads the selected rdc-winwdm coverage.csv,
src/kernel/*.c and Git HEAD. It records shallow history boundaries because
the import check asks Git whether HEAD contains the loader binding.
The warning audit reads the same stored build evidence on cache hits.

The kit-default decision was taken under the overnight rule and is provisional
until the maintainers confirm it. Emptying the list restores strict matching.
The list binds each exact expansion or banner to the hash of its kit file.
The Windows 2000 DDK link list comes from makefile.def. WDK 7.1 expands its
link list in makefile.new and adds /wd4603 and /wd4627 in the CFLAGS
assignments of its two architecture makefile includes. The setenv.bat x64 banner reports the compiler environment and
its LINK_LIB_IGNORE value supplies the WDK link list's first code.
Repository-supplied flags and the VxD link list remain subject to the audit.
The RDCUPFW.VXD link uses native COFF and separate code and data objects
(record 0135).
The audit scans build inputs, staged makefiles, response files, forced
includes and environment overrides. Release program batches log the
assembled tool command and compiler and linker option variables in the
child's environment. A real cut refuses the command on a suppression.
A dry run records the refusal in the target log and runs the command.
The warning audit reports the finding as a failure in the cut total.
The DDK and WDK dispatch checks the staged inputs and post-setenv
variables before build.exe, and the kit's command trace records its
expanded compiler and linker arguments. In full scope, the BOOT provider
build logs and audits the MSVC key generator and the NT 4.0 DDK image build.
The program worker audits each assembled list of independent commands in
one pass after applying the tool environment. Commands that expand cmd
variables, read response files or use forced includes keep the invocation
check, which reads those inputs at the time the command runs. The audit
still logs each command and its tool variables, and accepts only the
existing verified kit defaults. The developer build keeps its original
command and logging behaviour.
The pinned builders also supply
their tool traces to the audit. Exact kit flags must occur once in
each applicable compiler or linker command trace. The WDK link lists are
expanded from the base value and the applicable branches of makefile.new. The cut prints
the list, including the hashes, in CUT-REPORT.txt.

The scan covers MSVC warning-number remaps and warning levels below the
build's level, Watcom warning demotions and message disables, NASM warning
disables, and wlink DISABLE down to the DISA abbreviation shown by the
kit's help. NASM warning enables are accepted. The force-include scan
requires each named file to resolve and follows quoted includes. It checks
warning pragmas and pragma operators for numeric demotions, pushes below
the build warning level, suppression, and Watcom message pragmas. Build
inputs cannot set the dry-run or audit Python controls. Fixtures exercise
these checks, ignored source files, and both BOOT build commands.
The Windows 2000 DDK's makefile.def and WDK 7.1's makefile.new supply
COMPILER_WARNINGS with a forced warning.h include. The exact -FI or /FI
expansion uses SDK_INC_PATH from the respective setenv.bat. The table
pins each makefile, setup script and header by SHA-256. Each pragma in
the header is printed with its file and hash in the KIT DEFAULT lines.
The expected forced include occurs once per kit compiler command in
the build trace. Repository recipe, environment and response-file
inputs are checked before any kit trace can qualify for this allowance.

With the DDK and WDK link lists and /wd4603 removed in scratch kit copies,
the 98-up driver readings were:

| Target | Warning lines | Diagnostics |
|---|---:|---|
| xHCI x86 bus and helper | 4 | LNK4044, LNK4039, LNK4078 twice |
| xHCI amd64 | 1 | LNK4078 |
| CM x86 | 3 | LNK4044, LNK4039, LNK4078 |
| CM amd64 | 1 | LNK4078 |
| Network x86 | 4 | LNK4044, LNK4039, LNK4078 twice |
| Network amd64 | 2 | LNK4078 in each NDIS leg |
| EHCI x86 | 3 | LNK4044, LNK4039, LNK4078 |
| WDM port filter x86 | 2 | LNK4044, LNK4039 |

The DDK linker names NOCOMMENT for LNK4044, INIT for LNK4039 and .text
for LNK4078. The WDK linker names INIT for LNK4078 and promotes it to
LNK1218 under its warning-as-error policy. No C4603 diagnostic appeared.
The VxD uses its separate link path. The 98-up video target stages pinned
bytes and a Windows-owned INF, so neither target uses the modified defaults.

A separate CM amd64 build from a scratch source copy without the two
warning pragmas emitted zero C4995 and zero C4996 lines. The shipped stage
uses the tracked file verbatim. The WDK 7.1 build.exe compile summary includes its PATH cleanup notices.
A one-file amd64 driver in a scratch directory built with the same
free x64 WNET no_oacr environment and build -cZwe. With an existing PATH
it produced a driver and no warning count. Adding two nonexistent PATH
entries produced two "path contains nonexistant ..., removing" notices,
a two-warning summary, and no compiler or linker diagnostic or .wrn/.err
file. Adding a deliberate C4161 produced a three-warning summary, C4161
in the console, .log and .wrn, and errors recorded in .log and .err.
The -w option displays diagnostic warnings and -e generates the sidecars.
In the rehearsal, the affected WDK invocations each had exactly as many
PATH cleanup notices as summary warnings, with no warning or error
diagnostics in the corresponding buildfre.log and no .wrn or .err.
The cut filters the inherited PATH. The WDM worker filters it again after
setenv.bat, using the same x86 filesystem view as build.exe. The fallback
reconciles exact PATH notices per WDK invocation, keeps unexplained counts
fatal, and rejects diagnostics and nonempty diagnostic sidecars.

The cut checks the release flavour in the names inventory and scan. The
developer check still requires and reads both flavours. For the staged
external overlay and the files read back from the cumulative download,
the cut verifies each vendor file against SHA256.TXT at the external pin
and checks the four control files against the pin and generated inventory.
It logs the count and paths of the vendor files eligible for exclusion.
The first-party import, path and key checks omit only those exact files,
with a hash check at use. The control files stay in scan scope.

A rehearsal records a gate failure as FAIL even when its evidence names a
different candidate, and an undecided gate as WARN.
Guest evidence must agree with the cut's unsigned payload when both supply a
digest. Dependent checks require populated inputs. An empty vendor marker remains a
payload entry when its pinned digest identifies an empty file. Independent steps still
run after a rehearsal failure, and the total counts failed and warning steps.

Check self-tests keep their default whole run. The cut assigns fixture groups
to isolated processes in developer build mode and joins their logs.
Inventory mode enumerates the
case call sites and their expected multiplicity without building fixtures.
The cut requires exact agreement with that inventory and checks each shard's
pass total. The toolchain-free fixtures exercise an omitted case, duplicate
kit flags, added suppression forms, provenance cache inputs, the kit link
expansion and worker PATH cleanup. Task 13.12 remains the distinct
single-process change.

## Cut rehearsal

The cut runner freezes the shared release branch and dependency heads, checks
the pins and release version, and records timed results for the source checks
and detached unsigned cut. The whole check fixture suite runs alongside the
build. A dry run uses the source at the frozen commit and leaves the shared
checkouts clean. Missing release inputs fail their own checks while independent
work continues. Pin updates are opt-in edits for a maintainer to review.
Optional sign-win preparation checks the unsigned download and pinned bytes,
fills a copy and parses the result without invoking it. Toolchain-free
fixtures exercise ancestry, timing and report output.

The disposable checkouts, including the cut source copies, are detached
clones with their own Git metadata. A pin bump records the original pin
comparison for information and checks the written pins against the frozen
heads. Failed, undecided and malformed cut status rows fail the runner.
The xHCI preflight compares the HCD, helper, shared headers and core pin
with the published snapshot's release commit. If that commit cannot be
identified in the candidate's ancestry, it runs the suite. The runner
waits up to 30 minutes for LOCALHEAVY and records any release error.
The unsigned child is always a rehearsal. Filling a signing copy requires
retaining its source tree. The dry-run output checks that read the build
tree can run independently of package staging. The staging inventory
remains a prerequisite for the 98 SE/ME package check and unsigned
download verification.
