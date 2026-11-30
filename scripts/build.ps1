# build.ps1 - the build (roadmap task 0.2): every check, and each folder's
# build with its own toolchain, stopping at the first failure. Run it through
# scripts\build-all.cmd, or directly:
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
#       [-Root <tree>] [-CoreDir <dir>] [-BootInputs <dir>] [-ReleaseScope full|98-up] [-SkipSelfTests]
#       [-Rc [-RcPasswordFile <file>] [-RcPfx <file>]]
#
# -BootInputs (or RDCU_BOOT_INPUTS) supplies BOOT staging inputs for full scope.
# In full scope, absent inputs select developer partial base downloads.
#
# -Rc adds the release candidate step (scripts\build-rc.ps1) after the last
# check: the rig programs, and out\rc with the package flavours, the
# connection manager's packages, the downloads of -RcDownload (roadmap task
# 13.5) and a manifest of names, sizes and SHA-256. -RcDownload names the
# download sets (base alone by default; external the tree that adds EXTDRV\).
# -Rc requires RDCU_DRIVERVER_DATE (MM/dd/yyyy) for the whole build.
# -RcPasswordFile and -RcPfx are the test key's password file and .pfx, which
# the step's signing hook passes to scripts\sign-test.ps1; without the
# password file nothing is signed.
#
# -CoreDir names rdc-usb-core's checkout, its root (else the environment
# variable RDCU_CORE_ROOT, else ..\rdc-usb-core beside the tree; question
# 720); a worktree of this repository names its own core checkout with it.
# The settings check reads the core's headers there. When it is given,
# src\wdm's build (scripts\build-wdm.ps1), src\wdm\ehci's
# (scripts\build-ehci.ps1), src\installer's and src\tree's take it as their
# -CoreDir, so that one core checkout serves them all; without it each takes
# its own default (design record 0018, section 3). src\vxd's build
# (scripts\build-vxd.ps1) takes no core.
#
# Each folder's build takes the core at the commit its own pin names (src\wdm,
# src\wdm\ehci have one each, at different commits), and the class
# drivers, RDCU_FUNCTION_DIR, else ..\rdc-usb-function-drivers, at their two: the checkout
# itself where it is at that commit, else a clone of it at that commit under obj\pins
# (common.psm1, Get-PinnedCheckout; roadmap question 709). The installer and the Tree
# take src\wdm's.
#
# In order:
#   1. the checks' own self-tests (tests\test-checks.ps1), which prove that a
#      planted fault stops this build; -SkipSelfTests leaves them out, and
#      exists for those self-tests, which run this script on scratch trees.
#      A build that skipped them says so, at the start and in its last line,
#      since its checks are then not proved on that run
#   2. the text check (scripts\check-text.ps1), the lists check
#      (scripts\check-lists.ps1): the roadmap's and AGENTS.md's sentences of
#      ticked tasks name the tasks the roadmap ticks, and the status lint,
#      which only warns; and the suites check (scripts\check-suites.py): every
#      tests\host\test_*.c has its row in tests\run-host-tests.ps1 and is named
#      among that row's sources, every row's source file is there, and every
#      suite a README lists is a row or that README declares it not carried
#      and the DriverVer check (scripts\check-driverver.ps1 -Source): every
#      tracked INF writes its date as @DRIVERVER_DATE@; the release version
#      check (scripts\check-version.ps1); and, in full scope only, the F6
#      check (scripts\check-f6-oem.py): the two txtsetup.oem files' F6 options
#   3. the arrival checks: check-arrival-evidence.py verifies first-arrival Git
#      objects and checks that four local msi4nt records agree with the
#      release commit constant. It checks the xHCI98 rows' permitted-region
#      counts and the permitted line counts for .rc and .manifest rows
#      against the installer and WDM permitted-differences inventories. It
#      checks the WINUSB EHCI row's permitted-region count against
#      docs/provenance/ehci-permitted-differences.json. Upstream release
#      identity requires a separate check.
#      check-arrival-sha.ps1 holds each live ARRIVAL*.tsv row to its
#      file's SHA-256 (roadmap question 540)
#   4. the platform check (scripts\check-platform.ps1): no use of
#      IoIsWdmVersionAvailable that scripts\platform\wdm-version.allow does
#      not have (design record 0025), and the settings check
#      (scripts\check-settings.ps1)
#   5. each folder's build, into out\<folder>\, including RDCUPFW.VXD,
#      then the class binaries, RDCUQUAL from the pinned core and packages
#   6. the import check (scripts\check-imports.ps1) over build outputs under out\,
#      once for each flavour
#   7. the names check (scripts\check-names.ps1): no name of xHCI98's parts
#      left in an image, INF or .def of the connection manager's parts
#      (design record 0017, section 11.1, B2)
#   8. the path check (scripts\check-paths.ps1): no image carries the folder
#      it was built in
#   9. the key check (scripts\check-keys.ps1): no private key, and no file
#      named as a key file, among the tracked files and those not yet
#      added, under out\ or in a .log under obj\ (roadmap task 8.6; design
#      record 0049)
#
# The text, lists, suites, arrival manifest, platform and settings checks read source
# alone, so they run before any toolchain: a fault there costs no build. The import,
# names, path and key checks read what the builds produced, so they run after them.
#
# Exit 0 when every step passed; otherwise the failed step's exit code, 1 or
# above.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$CoreDir = "",
    [switch]$SkipSelfTests,
    [string]$BootInputs = $env:RDCU_BOOT_INPUTS,
    [switch]$Rc,
    [string]$RcPasswordFile = "",
    [string]$RcPfx = "",
    [string[]]$RcDownload = @("base"),
    [ValidateSet("full", "98-up")]
    [string]$ReleaseScope = "full"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
$pinnedBuildDate = $env:RDCU_DRIVERVER_DATE
# -RcDownload base,external comes as one string through powershell -File and
# as an array from a direct call: both are split at the commas, and each name
# is checked before any step runs.
$RcDownload = @($RcDownload | ForEach-Object { $_ -split "," } | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne "" })
foreach ($d in $RcDownload) {
    if ($d -notin @("base", "external")) { Write-Err "-RcDownload names $d, not base or external"; exit 1 }
}
if ($RcDownload.Count -eq 0) { $RcDownload = @("base") }
if ($Rc -and [string]::IsNullOrEmpty($pinnedBuildDate)) {
    Write-Err "-Rc requires RDCU_DRIVERVER_DATE (MM/dd/yyyy)"
    exit 1
}
$buildDate = Get-DriverVerDate
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
# Reject the retired variable so it cannot silently select the wrong core.
if ($env:RDCU_CORE_DIR) {
    Write-Err "RDCU_CORE_DIR is retired; name the core's checkout, its root, with -CoreDir or RDCU_CORE_ROOT"
    exit 1
}
if ($CoreDir -ne "" -and -not (Test-Path -LiteralPath (Join-Path $CoreDir "src\include") -PathType Container)) {
    Write-Err "$CoreDir holds no src\include: -CoreDir names rdc-usb-core's checkout, its root"
    exit 1
}
if ($CoreDir -eq "" -and $env:RDCU_CORE_ROOT) { $CoreDir = $env:RDCU_CORE_ROOT }
$coreArgs = if ($CoreDir -ne "") { @("-CoreDir", $CoreDir) } else { @() }
# The core's checkout root, for the builds that stage the core's files
# (design record 0018, section 3), resolved once in question 390's order
# (common.psm1, Resolve-CoreRoot: -CoreDir, else RDCU_CORE_ROOT, else
# ..\rdc-usb-core), so that what the build tests in the core is the core it builds.
$coreRoot = Resolve-CoreRoot $Root $CoreDir
$coreRootArgs = @("-CoreDir", $coreRoot)
$scopeArgs = @("-ReleaseScope", $ReleaseScope)

# Each check runs in a process of its own, so that one check's state, strict
# mode or exit cannot reach the next, and its exit code is the verdict.
$powershell = (Get-Process -Id $PID).Path

function Invoke-Step {
    param([string]$Title, [string]$Script, [string[]]$Arguments = @())
    Write-Step $Title
    & $powershell -NoProfile -ExecutionPolicy Bypass -File $Script @Arguments
    $rc = $LASTEXITCODE
    if ($rc -ne 0) {
        Write-Err "$Title failed (exit $rc). The build stops here."
        if ($rc -lt 1) { $rc = 1 }
        exit $rc
    }
}

# A Python check runs the same way, in a process of its own: the interpreter
# RDCU_PYTHON names, else python.
function Invoke-PyStep {
    param([string]$Title, [string]$Script, [string[]]$Arguments = @())
    Write-Step $Title
    $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
    & $python "-I" $Script @Arguments
    $rc = $LASTEXITCODE
    if ($rc -ne 0) {
        Write-Err "$Title failed (exit $rc). The build stops here."
        if ($rc -lt 1) { $rc = 1 }
        exit $rc
    }
}

# The folders and the toolchain each keeps (roadmap task 0.1: each part keeps
# its source project's toolchain). A folder's build is written when its code
# arrives; until then a folder holding anything but its README fails the
# build, so code cannot arrive and go unbuilt, and unchecked, without notice.
$folders = @(
    @{ Folder = "src/vxd";       Toolchain = "Open Watcom 2 and the Windows 98 SE DDK's linker, xHCI98's" },
    @{ Folder = "src/wdm";       Toolchain = "MSVC 6.0 and the Windows 2000 DDK, WDK 7.1 for 64-bit, xHCI98's" },
    @{ Folder = "src/installer"; Toolchain = "xHCI98's for its installer (task 0.1)" },
    @{ Folder = "src/bootconv"; Toolchain = "MSVC 6.0 and WDK 7.1" },
    @{ Folder = "src/tree";      Toolchain = "xHCI98's for its tools (task 0.1)" }
)

# The build outputs a folder's toolchain writes beside its source, the
# folders .gitignore names as outputs; what is in them is no source.
$outputDirs = @("obj", "objchk", "objfre", "out")

function Get-FolderContent {
    # What a folder holds on disk, as paths relative to $Root with forward
    # slashes: every file, hidden ones too, whatever git ignores or excludes,
    # but its own README.md and what is under an output folder. Read from
    # the disk and not from git's list, so a source file .gitignore or
    # .git\info\exclude hides is still seen.
    param([string]$Folder)
    $full = Join-Path $Root $Folder
    if (-not (Test-Path -LiteralPath $full -PathType Container)) { return @() }
    $base = (Resolve-Path -LiteralPath $full).Path.TrimEnd("\")
    $out = @()
    foreach ($f in (Get-ChildItem -LiteralPath $full -Recurse -File -Force)) {
        $rel = $f.FullName.Substring($base.Length + 1).Replace("\", "/")
        if ($rel -eq "README.md") { continue }
        $parts = $rel.Split("/")
        $inOutput = $false
        for ($k = 0; $k -lt $parts.Count - 1; $k++) { if ($outputDirs -contains $parts[$k].ToLowerInvariant()) { $inOutput = $true } }
        if ($inOutput) { continue }
        $out += "$Folder/$rel"
    }
    return $out
}

# The checkout each build takes a pinned repository from: the pins name
# different commits of it, so each gets its own (common.psm1,
# Get-PinnedCheckout). A tree without the pin file takes the checkout given.
function Get-Pinned {
    param([string]$PinRel, [string]$Checkout)
    $pin = Join-Path $Root $PinRel
    if (-not (Test-Path -LiteralPath $pin -PathType Leaf)) { return $Checkout }
    try { return (Get-PinnedCheckout $Root $pin $Checkout) }
    catch { Write-Err "$_. The build stops here."; exit 1 }
}
$classRoot = if (($fdEnv = Get-FunctionDriversEnvDir)) { $fdEnv } else { Join-Path $Root "..\rdc-usb-function-drivers" }

function Invoke-FolderBuild {
    param($Entry)
    $folder = $Entry.Folder
    if ($ReleaseScope -eq "98-up" -and $folder -eq "src/bootconv") { return }
    Write-Step "build $folder ($($Entry.Toolchain))"
    $content = @(Get-FolderContent $folder)
    if ($content.Count -eq 0) {
        Write-Ok "$folder holds no source yet, nothing to build"
        return
    }
    # The place each folder's toolchain is called from, into out\<folder>\.
    if ($folder -eq "src/wdm") {
        $script:coreRootArgs = @("-CoreDir", (Get-Pinned "src\wdm\core.commit" $coreRoot))
        Invoke-Step "build src/wdm: rdcuxhci.sys, x86 and amd64, and rdcuhlpr.sys, x86; release and qemu" (Join-Path $PSScriptRoot "build-wdm.ps1") (@("-Root", $Root) + $coreRootArgs)
        $script:wdmBuilt = $true
        if ($ReleaseScope -eq "full") {
            Invoke-Step "build the Windows 95 property-page provider" (Join-Path $PSScriptRoot "build-pages.ps1") @("-Root", $Root)
        }
        # src\wdm\ehci, rdcuehci.sys (design record 0015), on the core's
        # interim seam: its own build, against the core's checkout root.
        $ehciArgs = @("-Root", $Root, "-CoreDir", (Get-Pinned "src\wdm\ehci\core.commit" $coreRoot))
        Invoke-Step "build src/wdm/ehci: rdcuehci.sys, x86; release and qemu" (Join-Path $PSScriptRoot "build-ehci.ps1") $ehciArgs
        # src\wdm\usbd, rdcuusbd.sys (design record 0024): the NT 4.0 DDK's
        # build, with each kit's USB headers and libraries read as a check.
        if ($ReleaseScope -eq "full") {
            Invoke-Step "build src/wdm/usbd: rdcuusbd.sys, x86" (Join-Path $PSScriptRoot "build-usbd.ps1") @("-Root", $Root)
        }
        return
    }
    if ($folder -eq "src/vxd") {
        $step = Join-Path $PSScriptRoot "build-vxd.ps1"
        if (-not (Test-Path -LiteralPath $step -PathType Leaf)) {
            Write-Err "src/vxd holds source ($($content[0]) and $($content.Count - 1) more) but its build step, scripts\build-vxd.ps1, is not there. The build stops here."
            exit 1
        }
        Invoke-Step "build src/vxd: RDCUPFW.VXD of 98 SE and ME" $step @("-Root", $Root)
        return
    }
    if ($folder -eq "src/installer") {
        # The console and the window link the connection manager's match,
        # src\wdm\cm's cm_oscp.c and cm_oscp.h since rdc-usb-core's design
        # record 0051, step 4 (src\installer\README.md, "The build"). Where
        # they are, every program is built; where they are not, the two that
        # need nothing of them are, and the other six are named, so a build
        # that leaves them out says so.
        $step = Join-Path $PSScriptRoot "build-installer.ps1"
        if (-not (Test-Path -LiteralPath $step -PathType Leaf)) {
            Write-Err "src/installer holds source ($($content[0]) and $($content.Count - 1) more) but its build step, scripts\build-installer.ps1, is not there. The build stops here."
            exit 1
        }
        if (Test-Path -LiteralPath (Join-Path $Root "src\wdm\cm\cm_oscp.c") -PathType Leaf) {
            Invoke-Step "build src/installer: RDCUINST.EXE, RDCUWIZ.EXE, RDCUSCR.EXE and SETUP.EXE, x86; RDCUIN64.EXE, RDCUWZ64.EXE and RDCUSC64.EXE, amd64; RDCUDI.EXE, Win16" $step (@("-Root", $Root) + $coreRootArgs + $scopeArgs)
            return
        }
        Write-Host "src/installer: RDCUINST.EXE, RDCUIN64.EXE, RDCUWIZ.EXE, RDCUWZ64.EXE, RDCUSCR.EXE and RDCUSC64.EXE are not built here: they need the connection manager's match (cm_oscp.c and cm_oscp.h), which src\wdm\cm does not hold (src\installer\README.md, `"The build`")."
        Invoke-Step "build src/installer: SETUP.EXE, x86, and RDCUDI.EXE, Win16" $step (@("-Root", $Root, "-Programs", "SETUP.EXE,RDCUDI.EXE") + $coreRootArgs + $scopeArgs)
        return
    }
    if ($folder -eq "src/bootconv") {
        Invoke-Step "build src/bootconv: NT launcher, x86 and amd64 workers, and W9X setup" (Join-Path $PSScriptRoot "build-bootconv.ps1") (@("-Root", $Root) + $scopeArgs)
        return
    }
    if ($folder -eq "src/tree") {
        $step = Join-Path $PSScriptRoot "build-tree.ps1"
        if (-not (Test-Path -LiteralPath $step -PathType Leaf)) {
            Write-Err "src/tree holds source ($($content[0]) and $($content.Count - 1) more) but its build step, scripts\build-tree.ps1, is not there. The build stops here."
            exit 1
        }
        # Keep the caller's pin for Tree. Only the unpinned developer
        # build clears the shared INF date so Tree uses the compiler clock.
        if ([string]::IsNullOrEmpty($pinnedBuildDate)) { $env:RDCU_DRIVERVER_DATE = $null }
        try {
            Invoke-Step "build src/tree: RDCUTR32.EXE, x86, and RDCUTR64.EXE, amd64" $step (@("-Root", $Root) + $coreRootArgs)
        } finally {
            $env:RDCU_DRIVERVER_DATE = $buildDate
        }
        return
    }
    Write-Err "$folder holds source ($($content[0]) and $($content.Count - 1) more) but its build step is not written. The build stops here."
    exit 1
}

if ($SkipSelfTests) {
    Write-Host ""
    Write-Host "WARNING: -SkipSelfTests: the checks' self-tests are not run, so this build does not prove its checks catch what they exist to catch."
} else {
    Invoke-Step "self-tests of the checks" (Join-Path $PSScriptRoot "..\tests\test-checks.ps1")
}
Invoke-Step "text check" (Join-Path $PSScriptRoot "check-text.ps1") @("-Root", $Root)
Invoke-Step "lists check" (Join-Path $PSScriptRoot "check-lists.ps1") @("-Root", $Root)
Invoke-Step "lists lint (warnings only)" (Join-Path $PSScriptRoot "check-lists.ps1") @("-Root", $Root, "-Lint")
Invoke-PyStep "suites check" (Join-Path $PSScriptRoot "check-suites.py") @("--root", $Root, "--core", $coreRoot)
Invoke-Step "DriverVer check: the tracked INFs hold the token" (Join-Path $PSScriptRoot "check-driverver.ps1") @("-Root", $Root, "-Source")
Invoke-Step "release version check" (Join-Path $PSScriptRoot "check-version.ps1") @("-Root", $Root)
if ($ReleaseScope -eq "full") {
    Invoke-PyStep "F6 check" (Join-Path $PSScriptRoot "check-f6-oem.py")
}
Invoke-PyStep "arrival snapshot evidence check" (Join-Path $PSScriptRoot "check-arrival-evidence.py") @("--root", $Root)
Invoke-PyStep "installer expected guard-name inventory check" (Join-Path $PSScriptRoot "arrival-installer/check-guard.py") @("--root", $Root)
Invoke-Step "arrival manifest check" (Join-Path $PSScriptRoot "check-arrival-sha.ps1") @("-Root", $Root)
Invoke-Step "platform check" (Join-Path $PSScriptRoot "check-platform.ps1") @("-Root", $Root)
Invoke-Step "settings check" (Join-Path $PSScriptRoot "check-settings.ps1") (@("-Root", $Root) + $coreArgs)

# rdc-usb-core's host tests (task 0.6), run from the core checkout this build
# is routed to, every test built again (RDCU_REBUILD, as the core's own build
# sets it). It tests the checkout the build is routed to, at that checkout's own
# head, not the commit each folder's pin names; a pin's own suites are read in
# the records of its arrival. A tree with no core checkout, as the checks'
# scratch trees, has none to run.
$coreTests = Join-Path $coreRoot "scripts\test-usb.ps1"
if (Test-Path -LiteralPath $coreTests -PathType Leaf) {
    $savedRebuild = $env:RDCU_REBUILD
    $env:RDCU_REBUILD = "1"
    Invoke-Step "rdc-usb-core's host tests (its scripts\test-usb.ps1)" $coreTests
    $env:RDCU_REBUILD = $savedRebuild
} else {
    Write-Host ""
    Write-Host "WARNING: no rdc-usb-core checkout with scripts\test-usb.ps1 at ${coreRoot}: the core's host tests did not run."
}

$env:RDCU_DRIVERVER_DATE = $buildDate
$wdmBuilt = $false
foreach ($entry in $folders) { Invoke-FolderBuild $entry }

# tests\ntwdm, the WDM 1.0 test driver rdcuwtst.sys (task 25.4), where it is
# in the tree: not a folder under src\, so it has its own step.
if ($ReleaseScope -eq "full" -and (Test-Path -LiteralPath (Join-Path $Root "tests\ntwdm\rdcuwtst.c") -PathType Leaf)) {
    Invoke-Step "build tests/ntwdm: the WDM 1.0 test driver rdcuwtst.sys and its test program rdcuwctl.exe, x86" (Join-Path $PSScriptRoot "build-ntwdm.ps1") @("-Root", $Root)
}

# The packages once every folder is built, where src\wdm was: they carry its
# images and the script installer of src\installer (design record 0012,
# section 3; design record 0002, section 9.3).
if ($wdmBuilt) {
    # The class images' builds read rdc-usb-core's headers: the core the bus
    # driver is pinned to, named, since a pinned class checkout under obj\pins
    # has no sibling core (design record 0012, section 11.12).
    $pkgCore = Get-Pinned "src\wdm\core.commit" $coreRoot
    $pkgClass = Get-Pinned "src\wdm\class.commit" $classRoot
    $packageArgs = @("-Root", $Root, "-ClassDir", $pkgClass, "-CoreDir", $pkgCore) + $scopeArgs
    Invoke-Step "build rdc-usb-function-drivers' binaries (scripts\build-class.ps1)" (Join-Path $PSScriptRoot "build-class.ps1") $packageArgs
    # Package assembly requires RDCUQUAL when the pinned commit holds its guide.
    $qualGuide = "rdcuqual/hardware-testing.md"
    $pkgCorePinFile = Join-Path $Root "src\wdm\core.commit"
    $qualTree = ""
    if (Test-Path -LiteralPath $pkgCorePinFile -PathType Leaf) {
        $pkgCorePin = (Get-Content -LiteralPath $pkgCorePinFile | Where-Object { $_ -notmatch "^\s*(#|$)" }).Trim()
        try { $qualTree = Invoke-Git $pkgCore @("ls-tree", $pkgCorePin, "--", $qualGuide) }
        catch { Write-Err "build RDCUQUAL: $_. The build stops here."; exit 1 }
    }
    if ($qualTree) {
        if (-not (Test-Path -LiteralPath (Join-Path $pkgCore $qualGuide) -PathType Leaf)) {
            Write-Err "build RDCUQUAL: the pinned core holds the field guide but it is missing from the checkout at $pkgCore. The build stops here."
            exit 1
        }
        $qualBuild = Join-Path $pkgCore "scripts\build-rdcuqual.ps1"
        if (-not (Test-Path -LiteralPath $qualBuild -PathType Leaf)) {
            Write-Err "build RDCUQUAL: the pinned core holds the field guide but its build script is missing at $qualBuild. The build stops here."
            exit 1
        }
        $watcom = if ($env:RDCU_WATCOM) { $env:RDCU_WATCOM } else { $env:WATCOM }
        $localWatcom = Join-Path $Root "tools\watcom"
        if (-not $watcom -and (Test-Path -LiteralPath $localWatcom -PathType Container)) {
            $watcom = $localWatcom
        }
        $qualArgs = if ($watcom) { @("-Watcom", $watcom) } else { @() }
        Invoke-Step "build rdc-usb-core's RDCUQUAL for the packages (its scripts\build-rdcuqual.ps1)" $qualBuild $qualArgs
    }
    $partialBase = $ReleaseScope -eq "full" -and [string]::IsNullOrEmpty($BootInputs)
    if ($partialBase) {
        Write-Host "NOTE: BOOT inputs absent; making developer partial base downloads."
        $packageArgs += "-NoFloppy"
    } elseif (-not [string]::IsNullOrEmpty($BootInputs)) {
        $packageArgs += @("-BootInputs", $BootInputs)
    }
    if ($Rc) {
        if ($partialBase) { $packageArgs += @("-CutDate", $buildDate) }
        else { $packageArgs += "-Release" }
    }
    Invoke-Step "packages and base downloads (design record 0002, section 9.8)" (Join-Path $PSScriptRoot "make-packages.ps1") $packageArgs
}

# Once for each flavour: an image under a folder named for a flavour is held
# to that flavour's rows of its list (scripts\check-imports.ps1).
foreach ($flavour in @("release", "qemu")) {
    Invoke-Step "import check, flavour $flavour" (Join-Path $PSScriptRoot "check-imports.ps1") (@("-Root", $Root, "-Flavour", $flavour) + $scopeArgs)
}
Invoke-Step "names check" (Join-Path $PSScriptRoot "check-names.ps1") @("-Root", $Root)
Invoke-Step "path check" (Join-Path $PSScriptRoot "check-paths.ps1") (@("-Root", $Root) + $coreRootArgs)
Invoke-Step "key check" (Join-Path $PSScriptRoot "check-keys.ps1") @("-Root", $Root)

if ($Rc) {
    $rcArgs = @("-Root", $Root, "-ClassDir", (Get-Pinned "src\wdm\class.commit" $classRoot)) + $scopeArgs
    if ($BootInputs -ne "") { $rcArgs += @("-BootInputs", $BootInputs) }
    if ($RcPasswordFile -ne "") { $rcArgs += @("-PasswordFile", $RcPasswordFile) }
    if ($RcPfx -ne "") { $rcArgs += @("-Pfx", $RcPfx) }
    if (@($RcDownload).Count -gt 0) { $rcArgs += @("-Download", (@($RcDownload) -join ",")) }
    if (-not $wdmBuilt) { Write-Err "-Rc needs src\wdm built; the release candidate step stops here."; exit 1 }
    Invoke-Step "release candidate: rig programs and out\rc (scripts\build-rc.ps1)" (Join-Path $PSScriptRoot "build-rc.ps1") $rcArgs
}

# What the settings check's two allowances let through (scripts\README.md,
# "The settings check"), counted where the build ends so that it stays in
# sight: the rows of each list, which the check has held to the source.
$allowCounts = @()
foreach ($a in @(@{ Rel = "scripts\settings\not-arrived.allow"; What = "names of parts not arrived" }, @{ Rel = "scripts\settings\data-names.allow"; What = "sites whose value names are data" })) {
    $p = Join-Path $Root $a.Rel
    $n = 0
    if (Test-Path -LiteralPath $p -PathType Leaf) { $n = @([System.IO.File]::ReadAllLines($p) | Where-Object { $_.Trim() -ne "" -and -not $_.Trim().StartsWith("#") }).Count }
    $allowCounts += "$n $($a.What) ($($a.Rel))"
}
Write-Host ""
Write-Host "settings: $($allowCounts -join ', ')"
Write-Host ""
if ($SkipSelfTests) {
    Write-Host "BUILD PASSED, SELF-TESTS SKIPPED (-SkipSelfTests): the checks were not proved on this run"
} else {
    Write-Host "BUILD PASSED"
}
exit 0
