# build.ps1 - the build (roadmap task 0.2): every check, and each folder's
# build with its own toolchain, stopping at the first failure. Run it through
# scripts\build-all.cmd, or directly:
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
#       [-Root <tree>] [-CoreDir <dir>] [-BootInputs <dir>] [-ReleaseScope full|98-up|noboot] [-SkipSelfTests]
#       [-Rc [-RcPasswordFile <file>] [-RcPfx <file>]]
#       [-Jobs N] [-StepTimes <file>] [-ShowPlan]
#
# -BootInputs (or RDCU_BOOT_INPUTS) supplies BOOT staging inputs for full scope
# (ignored in the 98-up and noboot scopes).
# In full scope, absent inputs select developer partial base downloads.
#
# -Rc adds the release candidate step (scripts\build-rc.ps1) after the last
# check: the rig programs, and out\rc with the package flavours, the
# connection manager's packages, the downloads of -RcDownload (roadmap task
# 13.5) and a manifest of names, sizes and SHA-256. -RcDownload accepts base.
# -Rc requires RDCU_DRIVERVER_DATE (MM/dd/yyyy) for the whole build.
# -RcPasswordFile and -RcPfx are the test key's password file and .pfx, which
# the step's signing hook passes to scripts\sign-test.ps1; without the
# password file nothing is signed.
#
# -Jobs N: the steps that do not depend on one another run as processes of
# their own, at most N at once (scripts\stepsched.ps1; docs\build-and-test.md,
# "Steps on several processes"); 0, or not given, is half the processors, at
# least 1 and at most 8. Each step's output is written to the log whole, in the
# order of the steps and under the step's own headers, and the exit code, the
# failing step and the last line are those of a run one step after another,
# which -Jobs 1 is, exactly. -StepTimes <file> writes each step's seconds and
# exit code to a file (a run on several processes only). -ShowPlan runs nothing
# and prints, per step, its number, kind (S serial, P parallel), prerequisites,
# start weight and name. -RunStep, -StepLog and -StepDate are the build's own: a
# run on several processes starts the build again with them to run one step.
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
# src\wdm\ehci have one each, at the same commit or not), and the class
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
    [ValidateSet("base")][string]$RcDownload = "base",
    [ValidateSet("full", "98-up", "noboot")]
    [string]$ReleaseScope = "full",
    [switch]$SourceChecksOnly,
    [int]$Jobs = 0,
    [switch]$ShowPlan,
    [string]$StepTimes = "",
    [int]$RunStep = 0,
    [string]$StepDate = "",
    [string]$StepLog = "",
    [string]$PinsFile = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
if ($Jobs -lt 0) {
    Write-Host "build.ps1: -Jobs must be 1 or more, or 0 for the default"
    exit 2
}
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
$pinnedBuildDate = $env:RDCU_DRIVERVER_DATE
if ($Rc -and [string]::IsNullOrEmpty($pinnedBuildDate)) {
    Write-Err "-Rc requires RDCU_DRIVERVER_DATE (MM/dd/yyyy)"
    exit 1
}
# A step run on a process of its own takes the date the build took.
$buildDate = if ($StepDate -ne "") { $StepDate } else { Get-DriverVerDate }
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

# A step of the plan below leaves its verdict here: 0, or the exit code the
# build ends with when the step fails.
$script:StepRc = 0

function Invoke-Step {
    param([string]$Title, [string]$Script, [string[]]$Arguments = @())
    Write-Step $Title
    & $powershell -NoProfile -ExecutionPolicy Bypass -File $Script @Arguments
    $rc = $LASTEXITCODE
    if ($rc -ne 0) {
        Write-Err "$Title failed (exit $rc). The build stops here."
        if ($rc -lt 1) { $rc = 1 }
        $script:StepRc = $rc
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
        $script:StepRc = $rc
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

# The checkout each build takes a pinned repository from: the pins may
# name different commits of it, so each commit gets its own (common.psm1,
# Get-PinnedCheckout). A tree without the pin file takes the checkout given.
# A failure is written, and left in $script:PinFailed. -Say writes what
# Get-PinnedCheckout says, as the first step that names the pin does; a later
# step takes what was found (in a step of its own process, found again, without
# the line).
$script:PinFailed = $false
$script:PinMemo = @{}
$script:PinMemoLoaded = $false
function Get-Pinned {
    param([string]$PinRel, [string]$Checkout, [switch]$Say, [switch]$Prepare)
    $script:PinFailed = $false
    $key = "$PinRel|$Checkout"
    if ($RunStep -gt 0 -and $PinsFile -ne "" -and -not $Prepare) {
        # A step of a build on several processes takes the checkouts the barrier step made and published,
        # and never makes one itself.
        if (-not $script:PinMemoLoaded) {
            $script:PinMemoLoaded = $true
            if (Test-Path -LiteralPath $PinsFile -PathType Leaf) {
                foreach ($row in [System.IO.File]::ReadAllLines($PinsFile)) {
                    $cut = $row.IndexOf([char]9)
                    if ($cut -gt 0) { $script:PinMemo[$row.Substring(0, $cut)] = $row.Substring($cut + 1) }
                }
            }
        }
        if ($script:PinMemo.ContainsKey($key)) { return $script:PinMemo[$key] }
        Write-Err "the pinned checkout $PinRel names was not made by the step before the builds. The build stops here."
        $script:PinFailed = $true
        return $null
    }
    if (-not $Say -and $script:PinMemo.ContainsKey($key)) { return $script:PinMemo[$key] }
    $pin = Join-Path $Root $PinRel
    if (-not (Test-Path -LiteralPath $pin -PathType Leaf)) { return $Checkout }
    try {
        if ($Say) { $found = Get-PinnedCheckout $Root $pin $Checkout }
        else { $found = Get-PinnedCheckout $Root $pin $Checkout 6>$null }
    }
    catch { Write-Err "$_. The build stops here."; $script:PinFailed = $true; return $null }
    $script:PinMemo[$key] = $found
    return $found
}

# The class drivers' checkout; in a step's own process its deprecation notice
# is the build's, written once by the build itself.
if ($RunStep -gt 0) {
    $classRoot = if (($fdEnv = Get-FunctionDriversEnvDir 6>$null)) { $fdEnv } else { Join-Path $Root "..\rdc-usb-function-drivers" }
} else {
    $classRoot = if (($fdEnv = Get-FunctionDriversEnvDir)) { $fdEnv } else { Join-Path $Root "..\rdc-usb-function-drivers" }
}

# The core the folders after src\wdm are built against: src\wdm's, where that
# folder holds source (it is built first), else the build's own.
$effectiveJobs = if ($Jobs -ge 1) { $Jobs } else { [Math]::Max(1, [Math]::Min(8, [int][Math]::Floor([Environment]::ProcessorCount / 2))) }
$script:WdmPinned = $false
function Get-LaterCoreArgs {
    if (-not $script:WdmPinned) { return $coreRootArgs }
    $c = Get-Pinned "src\wdm\core.commit" $coreRoot
    if ($script:PinFailed) { return $null }
    return @("-CoreDir", $c)
}

function Get-WholePath {
    # A path against where the caller is (PowerShell's own location): the forms that name a drive or a root
    # without both (a drive and no root, a root and no drive) are completed from it; a bare program name is the caller's to leave.
    param([string]$Path)
    $here = (Get-Location).ProviderPath
    if ($Path -match '^[A-Za-z]:([^\\/]|$)') {
        # The place the shell itself remembers for that drive (PowerShell keeps one for each), as a command run
        # one step after another finds it; not the one .NET has for the process.
        return $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path)
    }
    if ($Path -match '^[/\\]' -and $Path -notmatch '^[/\\][/\\]') { return [System.IO.Path]::GetFullPath([System.IO.Path]::Combine([System.IO.Path]::GetPathRoot($here), $Path.TrimStart([char]92, [char]47))) }
    if ([System.IO.Path]::IsPathRooted($Path)) { return $Path }
    return [System.IO.Path]::GetFullPath((Join-Path $here $Path))
}

function Write-FolderHeader {
    param($Data)
    Write-Step "build $($Data.Folder) ($($Data.Entry.Toolchain))"
}

# The plan: the steps, in the order a build runs them one after another. Each has
# a kind (S: it starts when every step before it has ended and holds up every
# step after it; P: it starts when the last S step before it has ended, whatever
# the other P steps do), the lines it writes before its own, the environment it
# runs in (a value of $null removes the variable), its weight (the heavier
# starts first when several are ready), and its Run block, which writes what
# the step writes and leaves its verdict in $script:StepRc.
$plan = New-Object System.Collections.Generic.List[object]
$script:PendingPrefix = @()
function Add-PlanStep {
    param([string]$Kind, [string]$Name, [scriptblock]$Run, [hashtable]$Env = @{}, [int]$Weight = 0, $Data = $null, [string]$Lock = "", [string[]]$Subst = @())
    $plan.Add(@{ Kind = $Kind; Name = $Name; Run = $Run; Env = $Env; Weight = $Weight; Data = $Data; Lock = $Lock; Subst = $Subst; Prefix = @($script:PendingPrefix) })
    $script:PendingPrefix = @()
}

$dated = @{ RDCU_DRIVERVER_DATE = $buildDate }

if ($SourceChecksOnly) {
    # The cut schedules self-tests independently.
} elseif ($SkipSelfTests) {
    $script:PendingPrefix = @("", "WARNING: -SkipSelfTests: the checks' self-tests are not run, so this build does not prove its checks catch what they exist to catch.")
} else {
    Add-PlanStep "P" "self-tests of the checks" { Invoke-Step "self-tests of the checks" (Join-Path $PSScriptRoot "..\tests\test-checks.ps1") } -Weight 100
}
Add-PlanStep "P" "MMIO width check" { Invoke-Step "MMIO width check" (Join-Path $PSScriptRoot "check-mmio-width.ps1") @("-Root", $Root) }
Add-PlanStep "P" "text check" { Invoke-Step "text check" (Join-Path $PSScriptRoot "check-text.ps1") @("-Root", $Root) }
Add-PlanStep "P" "VMM dynalink check" { Invoke-Step "VMM dynalink check" (Join-Path $PSScriptRoot "check-vmm-dynalinks.ps1") @("-Root", $Root) }
Add-PlanStep "P" "md2txt check" { Invoke-PyStep "md2txt check" (Join-Path $PSScriptRoot "md2txt.py") @("--root", $Root, "--out", "docs/using/settings.txt", "--check") }
Add-PlanStep "P" "lists check" { Invoke-Step "lists check" (Join-Path $PSScriptRoot "check-lists.ps1") @("-Root", $Root) }
Add-PlanStep "P" "lists lint (warnings only)" { Invoke-Step "lists lint (warnings only)" (Join-Path $PSScriptRoot "check-lists.ps1") @("-Root", $Root, "-Lint") }
Add-PlanStep "P" "suites check" { Invoke-PyStep "suites check" (Join-Path $PSScriptRoot "check-suites.py") @("--root", $Root, "--core", $coreRoot) }
Add-PlanStep "P" "DriverVer check: the tracked INFs hold the token" { Invoke-Step "DriverVer check: the tracked INFs hold the token" (Join-Path $PSScriptRoot "check-driverver.ps1") @("-Root", $Root, "-Source") }
Add-PlanStep "P" "release version check" { Invoke-Step "release version check" (Join-Path $PSScriptRoot "check-version.ps1") @("-Root", $Root) }
if ($ReleaseScope -ne "98-up") {
    Add-PlanStep "P" "F6 check" { Invoke-PyStep "F6 check" (Join-Path $PSScriptRoot "check-f6-oem.py") }
}
Add-PlanStep "P" "arrival snapshot evidence check" { Invoke-PyStep "arrival snapshot evidence check" (Join-Path $PSScriptRoot "check-arrival-evidence.py") @("--root", $Root) }
Add-PlanStep "P" "installer expected guard-name inventory check" { Invoke-PyStep "installer expected guard-name inventory check" (Join-Path $PSScriptRoot "arrival-installer/check-guard.py") @("--root", $Root) }
Add-PlanStep "P" "arrival manifest check" { Invoke-Step "arrival manifest check" (Join-Path $PSScriptRoot "check-arrival-sha.ps1") @("-Root", $Root) }
Add-PlanStep "P" "platform check" { Invoke-Step "platform check" (Join-Path $PSScriptRoot "check-platform.ps1") @("-Root", $Root) }
Add-PlanStep "P" "settings check" { Invoke-Step "settings check" (Join-Path $PSScriptRoot "check-settings.ps1") (@("-Root", $Root) + $coreArgs) }

if ($SourceChecksOnly) {
    Add-PlanStep "P" "native NDIS check" { Invoke-Step "native NDIS check" (Join-Path $PSScriptRoot "check-no-winwdm-ndis.ps1") @("-Root", $Root) }
}

if (-not $SourceChecksOnly) {
    # rdc-usb-core's host tests (task 0.6), run from the core checkout this build
    # is routed to, every test built again (RDCU_REBUILD, as the core's own build
    # sets it). It tests the checkout the build is routed to, at that checkout's own
    # head, not the commit each folder's pin names; a pin's own suites are read in
    # the records of its arrival. A tree with no core checkout, as the checks'
    # scratch trees, has none to run.
    $coreTests = Join-Path $coreRoot "scripts\test-usb.ps1"
    if (Test-Path -LiteralPath $coreTests -PathType Leaf) {
        Add-PlanStep "P" "rdc-usb-core's host tests (its scripts\test-usb.ps1)" {
            Invoke-Step "rdc-usb-core's host tests (its scripts\test-usb.ps1)" (Join-Path $coreRoot "scripts\test-usb.ps1")
        } -Env @{ RDCU_REBUILD = "1" } -Weight 90
    } else {
        $script:PendingPrefix = @("", "WARNING: no rdc-usb-core checkout with scripts\test-usb.ps1 at ${coreRoot}: the core's host tests did not run.")
    }

    if ($effectiveJobs -gt 1) {
        # The builders start only when the source checks and the core's host tests have passed (the
        # self-tests of the checks run on beside them), and the pinned checkouts are made here, once,
        # inside the scheduler's job, where a builder takes what is there.
        Add-PlanStep "S" "the pinned checkouts, once the source checks and the core's host tests have passed" {
            $rows = @()
            foreach ($p in @(@("src\wdm\core.commit", $coreRoot), @("src\wdm\ehci\core.commit", $coreRoot), @("src\wdm\class.commit", $classRoot))) {
                $found = Get-Pinned $p[0] $p[1] -Say -Prepare
                if ($script:PinFailed) { $script:StepRc = 1; return }
                $rows += ("{0}|{1}" -f $p[0], $p[1]) + [string][char]9 + $found
            }
            # What was made is published for the steps after this one.
            [System.IO.File]::WriteAllLines($PinsFile, [string[]]$rows, (New-Object System.Text.UTF8Encoding($false)))
        } -Weight 100
    }
    foreach ($entry in $folders) {
        $folder = $entry.Folder
        if ($ReleaseScope -ne "full" -and $folder -eq "src/bootconv") { continue }
        # What the folder holds is read where a run one step after another reads it: a failure to read it
        # is raised by the folder's own step.
        $probeError = $null
        $content = @()
        try { $content = @(Get-FolderContent $folder) } catch { $probeError = $_ }
        $data = @{ Folder = $folder; Entry = $entry; Content = $content; ProbeError = $probeError }
        $header = "build $folder ($($entry.Toolchain))"
        if ($content.Count -eq 0) {
            Add-PlanStep "S" $header {
                param($d)
                Write-FolderHeader $d
                if ($d.ProbeError) { throw $d.ProbeError }
                Write-Ok "$($d.Folder) holds no source yet, nothing to build"
            } -Env $dated -Data $data
            continue
        }
        # The place each folder's toolchain is called from, into out\<folder>\.
        if ($folder -eq "src/wdm") {
            $script:WdmPinned = $true
            Add-PlanStep "P" "build src/wdm: rdcuxhci.sys, x86 and amd64, rdcuhlpr.sys, x86, and networking; release and qemu" {
                param($d)
                Write-FolderHeader $d
                $c = Get-Pinned "src\wdm\core.commit" $coreRoot -Say
                if ($script:PinFailed) { $script:StepRc = 1; return }
                Invoke-Step "build src/wdm: rdcuxhci.sys, x86 and amd64, rdcuhlpr.sys, x86, and networking; release and qemu" (Join-Path $PSScriptRoot "build-wdm.ps1") @("-Root", $Root, "-CoreDir", $c)
            } -Env $dated -Weight 80 -Data $data -Lock "w2kddk;wdk71"
            if ($ReleaseScope -ne "98-up") {
                Add-PlanStep "P" "build the Windows 95 property-page provider" {
                    Invoke-Step "build the Windows 95 property-page provider" (Join-Path $PSScriptRoot "build-pages.ps1") @("-Root", $Root)
                } -Env $dated
            }
            # src\wdm\ehci, rdcuehci.sys (design record 0015), on the core's
            # interim seam: its own build, against the core's checkout root.
            Add-PlanStep "P" "build src/wdm/ehci: rdcuehci.sys, x86; release and qemu" {
                $c = Get-Pinned "src\wdm\ehci\core.commit" $coreRoot -Say
                if ($script:PinFailed) { $script:StepRc = 1; return }
                Invoke-Step "build src/wdm/ehci: rdcuehci.sys, x86; release and qemu" (Join-Path $PSScriptRoot "build-ehci.ps1") @("-Root", $Root, "-CoreDir", $c)
            } -Env $dated -Weight 40 -Lock "w2kddk"
            # src\wdm\usbd, rdcuusbd.sys (design record 0024): the NT 4.0 DDK's
            # build, with each kit's USB headers and libraries read as a check.
            if ($ReleaseScope -ne "98-up") {
                Add-PlanStep "P" "build src/wdm/usbd: rdcuusbd.sys, x86" {
                    Invoke-Step "build src/wdm/usbd: rdcuusbd.sys, x86" (Join-Path $PSScriptRoot "build-usbd.ps1") @("-Root", $Root)
                } -Env $dated -Weight 20
            }
            continue
        }
        if ($folder -eq "src/vxd") {
            Add-PlanStep "P" "build src/vxd: RDCUPFW.VXD of 98 SE and ME" {
                param($d)
                Write-FolderHeader $d
                $step = Join-Path $PSScriptRoot "build-vxd.ps1"
                if (-not (Test-Path -LiteralPath $step -PathType Leaf)) {
                    Write-Err "src/vxd holds source ($($d.Content[0]) and $($d.Content.Count - 1) more) but its build step, scripts\build-vxd.ps1, is not there. The build stops here."
                    $script:StepRc = 1; return
                }
                Invoke-Step "build src/vxd: RDCUPFW.VXD of 98 SE and ME" $step @("-Root", $Root)
            } -Env $dated -Weight 30 -Data $data
            continue
        }
        if ($folder -eq "src/installer") {
            # The console and the window link the connection manager's match,
            # src\wdm\cm's cm_oscp.c and cm_oscp.h since rdc-usb-core's design
            # record 0051, step 4 (src\installer\README.md, "The build"). Where
            # they are, every program is built; where they are not, the two that
            # need nothing of them are, and the other six are named, so a build
            # that leaves them out says so.
            Add-PlanStep "P" "build src/installer: RDCUINST.EXE, RDCUWIZ.EXE, RDCUSCR.EXE and SETUP.EXE, x86; RDCUIN64.EXE, RDCUWZ64.EXE and RDCUSC64.EXE, amd64; RDCUDI.EXE, Win16" {
                param($d)
                Write-FolderHeader $d
                $step = Join-Path $PSScriptRoot "build-installer.ps1"
                if (-not (Test-Path -LiteralPath $step -PathType Leaf)) {
                    Write-Err "src/installer holds source ($($d.Content[0]) and $($d.Content.Count - 1) more) but its build step, scripts\build-installer.ps1, is not there. The build stops here."
                    $script:StepRc = 1; return
                }
                $later = Get-LaterCoreArgs
                if ($script:PinFailed) { $script:StepRc = 1; return }
                if (Test-Path -LiteralPath (Join-Path $Root "src\wdm\cm\cm_oscp.c") -PathType Leaf) {
                    Invoke-Step "build src/installer: RDCUINST.EXE, RDCUWIZ.EXE, RDCUSCR.EXE and SETUP.EXE, x86; RDCUIN64.EXE, RDCUWZ64.EXE and RDCUSC64.EXE, amd64; RDCUDI.EXE, Win16" $step (@("-Root", $Root) + $later + $scopeArgs)
                    return
                }
                Write-Host "src/installer: RDCUINST.EXE, RDCUIN64.EXE, RDCUWIZ.EXE, RDCUWZ64.EXE, RDCUSCR.EXE and RDCUSC64.EXE are not built here: they need the connection manager's match (cm_oscp.c and cm_oscp.h), which src\wdm\cm does not hold (src\installer\README.md, `"The build`")."
                Invoke-Step "build src/installer: SETUP.EXE, x86, and RDCUDI.EXE, Win16" $step (@("-Root", $Root, "-Programs", "SETUP.EXE,RDCUDI.EXE") + $later + $scopeArgs)
            } -Env $dated -Weight 60 -Data $data
            continue
        }
        if ($folder -eq "src/bootconv") {
            Add-PlanStep "P" "build src/bootconv: NT launcher, x86 and amd64 workers, and W9X setup" {
                param($d)
                Write-FolderHeader $d
                Invoke-Step "build src/bootconv: NT launcher, x86 and amd64 workers, and W9X setup" (Join-Path $PSScriptRoot "build-bootconv.ps1") (@("-Root", $Root) + $scopeArgs)
            } -Env $dated -Weight 10 -Data $data
            continue
        }
        if ($folder -eq "src/tree") {
            # Keep the caller's pin for Tree. Only the unpinned developer
            # build clears the shared INF date so Tree uses the compiler clock.
            $treeEnv = @{ RDCU_DRIVERVER_DATE = $(if ([string]::IsNullOrEmpty($pinnedBuildDate)) { $null } else { $buildDate }) }
            Add-PlanStep "P" "build src/tree" {
                param($d)
                Write-FolderHeader $d
                $step = Join-Path $PSScriptRoot "build-tree.ps1"
                if (-not (Test-Path -LiteralPath $step -PathType Leaf)) {
                    Write-Err "src/tree holds source ($($d.Content[0]) and $($d.Content.Count - 1) more) but its build step, scripts\build-tree.ps1, is not there. The build stops here."
                    $script:StepRc = 1; return
                }
                $later = Get-LaterCoreArgs
                if ($script:PinFailed) { $script:StepRc = 1; return }
                Invoke-Step "build src/tree" $step (@("-Root", $Root) + $later + $scopeArgs)
            } -Env $treeEnv -Weight 50 -Data $data
            continue
        }
        Add-PlanStep "S" $header {
            param($d)
            Write-FolderHeader $d
            Write-Err "$($d.Folder) holds source ($($d.Content[0]) and $($d.Content.Count - 1) more) but its build step is not written. The build stops here."
            $script:StepRc = 1
        } -Env $dated -Data $data
    }

    # tests\ntwdm, the WDM 1.0 test driver rdcuwtst.sys (task 25.4), where it is
    # in the tree: not a folder under src\, so it has its own step.
    if ($ReleaseScope -ne "98-up" -and (Test-Path -LiteralPath (Join-Path $Root "tests\ntwdm\rdcuwtst.c") -PathType Leaf)) {
        Add-PlanStep "P" "build tests/ntwdm: the WDM 1.0 test driver rdcuwtst.sys and its test program rdcuwctl.exe, x86" {
            Invoke-Step "build tests/ntwdm: the WDM 1.0 test driver rdcuwtst.sys and its test program rdcuwctl.exe, x86" (Join-Path $PSScriptRoot "build-ntwdm.ps1") @("-Root", $Root)
        } -Env $dated -Weight 30
    }

    # The packages once every folder is built, where src\wdm was: they carry its
    # images and the script installer of src\installer (design record 0012,
    # section 3; design record 0002, section 9.3).
    if ($script:WdmPinned) {
        # The class images' builds read rdc-usb-core's headers: the core the bus
        # driver is pinned to, named, since a pinned class checkout under obj\pins
        # has no sibling core (design record 0012, section 11.12).
        Add-PlanStep "P" "build rdc-usb-function-drivers' binaries (scripts\build-class.ps1)" {
            $pkgCore = Get-Pinned "src\wdm\core.commit" $coreRoot -Say
            if ($script:PinFailed) { $script:StepRc = 1; return }
            $pkgClass = Get-Pinned "src\wdm\class.commit" $classRoot -Say
            if ($script:PinFailed) { $script:StepRc = 1; return }
            $packageArgs = @("-Root", $Root, "-ClassDir", $pkgClass, "-CoreDir", $pkgCore) + $scopeArgs
            Invoke-Step "build rdc-usb-function-drivers' binaries (scripts\build-class.ps1)" (Join-Path $PSScriptRoot "build-class.ps1") $packageArgs
        } -Env $dated -Weight 70 -Lock "w2kddk;wdk71" -Subst @((Join-Path $Root "out\class\uac1\uacwdm-"))
        # Package assembly requires RDCUQUAL when the pinned commit holds its guide.
        Add-PlanStep "P" "RDCUQUAL for the packages, where the pinned core holds its guide" {
            $pkgCore = Get-Pinned "src\wdm\core.commit" $coreRoot
            if ($script:PinFailed) { $script:StepRc = 1; return }
            $qualGuide = "rdcuqual/hardware-testing.md"
            $pkgCorePinFile = Join-Path $Root "src\wdm\core.commit"
            $qualTree = ""
            if (Test-Path -LiteralPath $pkgCorePinFile -PathType Leaf) {
                $pkgCorePin = (Get-Content -LiteralPath $pkgCorePinFile | Where-Object { $_ -notmatch "^\s*(#|$)" }).Trim()
                try { $qualTree = Invoke-Git $pkgCore @("ls-tree", $pkgCorePin, "--", $qualGuide) }
                catch { Write-Err "build RDCUQUAL: $_. The build stops here."; $script:StepRc = 1; return }
            }
            if ($qualTree) {
                if (-not (Test-Path -LiteralPath (Join-Path $pkgCore $qualGuide) -PathType Leaf)) {
                    Write-Err "build RDCUQUAL: the pinned core holds the field guide but it is missing from the checkout at $pkgCore. The build stops here."
                    $script:StepRc = 1; return
                }
                $qualBuild = Join-Path $pkgCore "scripts\build-rdcuqual.ps1"
                if (-not (Test-Path -LiteralPath $qualBuild -PathType Leaf)) {
                    Write-Err "build RDCUQUAL: the pinned core holds the field guide but its build script is missing at $qualBuild. The build stops here."
                    $script:StepRc = 1; return
                }
                $watcom = if ($env:RDCU_WATCOM) { $env:RDCU_WATCOM } else { $env:WATCOM }
                $localWatcom = Join-Path $Root "tools\watcom"
                if (-not $watcom -and (Test-Path -LiteralPath $localWatcom -PathType Container)) {
                    $watcom = $localWatcom
                }
                $qualArgs = if ($watcom) { @("-Watcom", $watcom) } else { @() }
                Invoke-Step "build rdc-usb-core's RDCUQUAL for the packages (its scripts\build-rdcuqual.ps1)" $qualBuild $qualArgs
            }
        } -Env $dated -Weight 10
        Add-PlanStep "S" "packages and base downloads (design record 0002, section 9.8)" {
            $pkgCore = Get-Pinned "src\wdm\core.commit" $coreRoot
            if ($script:PinFailed) { $script:StepRc = 1; return }
            $pkgClass = Get-Pinned "src\wdm\class.commit" $classRoot
            if ($script:PinFailed) { $script:StepRc = 1; return }
            $packageArgs = @("-Root", $Root, "-ClassDir", $pkgClass, "-CoreDir", $pkgCore) + $scopeArgs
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
        } -Env $dated -Weight 100
    }

    # Every program of the download names its maker in its version resource
    # (scripts\check-maker.py), read from the tree the base ZIP is made of.
    if ($script:WdmPinned) {
        Add-PlanStep "P" "maker check over the download" {
            $download = Join-Path $Root "out\dl\base\release"
            if (-not (Test-Path -LiteralPath $download -PathType Container)) { Write-Host "NOTE: no release download was made: nothing for the maker check"; return }
            Invoke-PyStep "maker check over the download" (Join-Path $PSScriptRoot "check-maker.py") @("--exempt", (Join-Path $PSScriptRoot "maker\exempt.allow"), $download)
            # No ZIP stays of a download that names no maker somewhere.
            $zip = Join-Path $Root "out\dl\rdcu-release.zip"
            if ($script:StepRc -ne 0 -and (Test-Path -LiteralPath $zip)) { Remove-Item -LiteralPath $zip -Force }
        } -Env $dated
    }

    # Once for each flavour: an image under a folder named for a flavour is held
    # to that flavour's rows of its list (scripts\check-imports.ps1). These checks
    # read what the builds wrote: they follow the packages, or, where there are
    # none, the first of them holds up the rest.
    $afterBuilds = if ($script:WdmPinned) { "P" } else { "S" }
    foreach ($flavour in @("release", "qemu")) {
        Add-PlanStep $afterBuilds "import check, flavour $flavour" {
            param($d)
            Invoke-Step "import check, flavour $($d.Flavour)" (Join-Path $PSScriptRoot "check-imports.ps1") (@("-Root", $Root, "-Flavour", $d.Flavour) + $scopeArgs)
        } -Env $dated -Data @{ Flavour = $flavour }
        $afterBuilds = "P"
    }
    Add-PlanStep "P" "names check" { Invoke-Step "names check" (Join-Path $PSScriptRoot "check-names.ps1") @("-Root", $Root) } -Env $dated
    Add-PlanStep "P" "native NDIS check" { Invoke-Step "native NDIS check" (Join-Path $PSScriptRoot "check-no-winwdm-ndis.ps1") @("-Root", $Root) } -Env $dated
    Add-PlanStep "P" "path check" {
        $later = Get-LaterCoreArgs
        if ($script:PinFailed) { $script:StepRc = 1; return }
        Invoke-Step "path check" (Join-Path $PSScriptRoot "check-paths.ps1") (@("-Root", $Root) + $later)
    } -Env $dated
    Add-PlanStep "P" "key check" { Invoke-Step "key check" (Join-Path $PSScriptRoot "check-keys.ps1") @("-Root", $Root) } -Env $dated

    if ($Rc) {
        Add-PlanStep "S" "release candidate: rig programs and out\rc (scripts\build-rc.ps1)" {
            $rcClass = Get-Pinned "src\wdm\class.commit" $classRoot -Say
            if ($script:PinFailed) { $script:StepRc = 1; return }
            $rcArgs = @("-Root", $Root, "-ClassDir", $rcClass) + $scopeArgs
            if ($BootInputs -ne "") { $rcArgs += @("-BootInputs", $BootInputs) }
            if ($RcPasswordFile -ne "") { $rcArgs += @("-PasswordFile", $RcPasswordFile) }
            if ($RcPfx -ne "") { $rcArgs += @("-Pfx", $RcPfx) }
            $rcArgs += @("-Download", $RcDownload)
            if (-not $script:WdmPinned) { Write-Err "-Rc needs src\wdm built; the release candidate step stops here."; $script:StepRc = 1; return }
            Invoke-Step "release candidate: rig programs and out\rc (scripts\build-rc.ps1)" (Join-Path $PSScriptRoot "build-rc.ps1") $rcArgs
        } -Env $dated
    }
}

# The kinds, the names and the weights of the plan.
$kinds = @($plan | ForEach-Object { $_.Kind })
$names = @($plan | ForEach-Object { $_.Name })
$weights = [int[]]@($plan | ForEach-Object { $_.Weight })
$locks = [string[]]@($plan | ForEach-Object { $_.Lock })
$exclude = @{}
for ($i = 0; $i -lt $plan.Count; $i++) {
    if ($names[$i] -like "the pinned checkouts*" -and $names[0] -eq "self-tests of the checks") { $exclude[$i + 1] = [int[]]@(1) }
}

function Invoke-PlanStep {
    # One step, in this process: its environment, its lines, its Run block. Its verdict is left in
    # $script:StepRc. -Quiet leaves what the step writes in the output of the caller (a step process
    # renders it to its log); else it is written as the console shows it.
    param($Step, [switch]$Quiet)
    $script:StepRc = 0
    $saved = @{}
    foreach ($k in @($Step.Env.Keys)) {
        $saved[$k] = [Environment]::GetEnvironmentVariable($k)
        [Environment]::SetEnvironmentVariable($k, $Step.Env[$k])
    }
    try {
        foreach ($l in $Step.Prefix) { Write-Host $l }
        if ($Quiet) { & $Step.Run $Step.Data }
        else { & $Step.Run $Step.Data | Out-Host }
    } finally {
        foreach ($k in @($saved.Keys)) { [Environment]::SetEnvironmentVariable($k, $saved[$k]) }
    }
}

if ($ShowPlan -or ($RunStep -le 0 -and $Jobs -ne 1)) {
    . (Join-Path $PSScriptRoot "stepsched.ps1")
}

if ($ShowPlan) {
    # Runs nothing: the number, kind, prerequisites, weight and name of each step.
    $planDeps = Get-StepDeps $kinds $exclude
    for ($i = 0; $i -lt $plan.Count; $i++) {
        Write-Host ("{0} {1} [{2}] {3} {4}" -f ($i + 1), $kinds[$i], (@($planDeps[$i]) -join ","), $weights[$i], $names[$i])
    }
    exit 0
}

if ($RunStep -gt 0) {
    # One step of a build on several processes, in a process of its own. What the step writes is
    # rendered to the log file as UTF-8, one line feed to a line, whatever stream it came on (a program's
    # standard error is output of the step here, not a failure); its exit code is the step's. An error the
    # step does not catch is written beside the log (<log>.err), which the build ends on, as a run one step
    # after another ends on it.
    if ($RunStep -gt $plan.Count) { Write-Host "build.ps1: -RunStep $RunStep is past the last step ($($plan.Count))"; exit 2 }
    if ($StepLog -eq "") { Write-Host "build.ps1: -RunStep needs -StepLog"; exit 2 }
    $stepUtf8 = New-Object System.Text.UTF8Encoding($false)
    $stepWriter = New-Object System.IO.StreamWriter($StepLog, $false, $stepUtf8)
    $stepWriter.NewLine = [string][char]10
    $stepError = $null
    $script:StepRc = 0
    try {
        $ErrorActionPreference = "Continue"
        & { Invoke-PlanStep $plan[$RunStep - 1] -Quiet } *>&1 | ForEach-Object {
            # An error of PowerShell's own that the step does not handle ends the step, as it does in a run one step
            # after another (where the preference is Stop); a native program's standard error (an error record in
            # Windows PowerShell 5.1) is output of the step.
            if ($_ -is [System.Management.Automation.ErrorRecord] -and "$($_.FullyQualifiedErrorId)" -notlike "NativeCommandError*") { throw $_ }
            # A native program's line is the record's message, not the record rendered with its diagnostics.
            $text = if ($_ -is [System.Management.Automation.InformationRecord]) { "$($_.MessageData)" }
                    elseif ($_ -is [System.Management.Automation.ErrorRecord]) { "$($_.Exception.Message)" }
                    else { ($_ | Out-String -Width 4096).TrimEnd([char]13, [char]10) }
            if ($_ -is [string]) { $text = $_ }
            foreach ($stepLine in ($text -split "\r?\n")) { $stepWriter.WriteLine($stepLine) }
            $stepWriter.Flush()
        }
    } catch {
        # Rendered whole, not at the console's width. (A build one step after another writes through the host, and
        # a child PowerShell's own standard error is its own text; both keep the host's width.)
        $stepError = ($_ | Out-String -Width 4096).TrimEnd()
    } finally {
        $stepWriter.Dispose()
    }
    if ($null -ne $stepError) {
        [System.IO.File]::WriteAllText($StepLog + ".err", $stepError, $stepUtf8)
        exit 1
    }
    exit [int]$script:StepRc
}

if ($effectiveJobs -le 1 -or $plan.Count -le 1) {
    # One step after another, as the build always ran.
    foreach ($step in $plan) {
        Invoke-PlanStep $step
        if ($script:StepRc -ne 0) { exit $script:StepRc }
    }
} else {
    # The steps that do not depend on one another, on processes of their own
    # (scripts\stepsched.ps1), each with a temporary folder of its own.
    $tmpBase = Join-Path ([System.IO.Path]::GetTempPath()) ("rdcu-build-" + [guid]::NewGuid().ToString("N"))
    try {
        # The arguments of every step's process: the build's own, with each path made whole,
        # since a step's process starts in a folder of its own.
        $self = $PSCommandPath
        $keep = @("-Root", $Root, "-ReleaseScope", $ReleaseScope, "-RcDownload", $RcDownload)
        if ($CoreDir -ne "") { $keep += @("-CoreDir", (Get-WholePath $CoreDir)) }
        if ($BootInputs -ne "") { $keep += @("-BootInputs", (Get-WholePath $BootInputs)) }
        if ($RcPasswordFile -ne "") { $keep += @("-RcPasswordFile", (Get-WholePath $RcPasswordFile)) }
        if ($RcPfx -ne "") { $keep += @("-RcPfx", (Get-WholePath $RcPfx)) }
        if ($SkipSelfTests) { $keep += "-SkipSelfTests" }
        if ($SourceChecksOnly) { $keep += "-SourceChecksOnly" }
        if ($Rc) { $keep += "-Rc" }
        $wholePath = @{}
        # Relative paths of the caller's environment are made whole against where the caller is (a step
        # starts in a folder of its own); a bare program name is left for the search path.
        $here = (Get-Location).ProviderPath
        foreach ($name in @("RDCU_CORE_ROOT", "RDCU_FUNCTION_DIR", "RDCU_CLASS_DIR", "RDCU_MSVC6", "RDCU_W2KDDK", "RDCU_NT4DDK", "RDCU_WDK71",
                "RDCU_W98DDK", "RDCU_DDK98", "RDCU_W95DDK", "RDCU_WATCOM", "WATCOM", "RDCU_NASM", "RDCU_BOOT_INPUTS")) {
            $value = [Environment]::GetEnvironmentVariable($name)
            if ($value -and (Get-WholePath $value) -ne $value) { $wholePath[$name] = Get-WholePath $value }
        }
        $python = [Environment]::GetEnvironmentVariable("RDCU_PYTHON")
        # A name with a separator or a drive is a path (root-relative and drive-relative forms too); a bare name is left for the search path.
        if ($python -and $python -match '[\\/]|^[A-Za-z]:' -and (Get-WholePath $python) -ne $python) { $wholePath["RDCU_PYTHON"] = Get-WholePath $python }
        $command = {
            param([int]$n, [string]$log)
            # The step's own TMP and TEMP and working folder, in its environment from its first instruction;
            # git reads here and takes no lock.
            $stepTmp = Join-Path $tmpBase "s$n"
            New-Item -ItemType Directory -Force -Path $stepTmp | Out-Null
            $stepEnv = @{ TMP = $stepTmp; TEMP = $stepTmp; TMPDIR = $stepTmp; GIT_OPTIONAL_LOCKS = "0" }
            foreach ($name in $wholePath.Keys) { $stepEnv[$name] = $wholePath[$name] }
            return @{
                Exe = $powershell
                Args = (@("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $self) + $keep + @("-Jobs", "$effectiveJobs", "-RunStep", "$n", "-StepLog", $log, "-StepDate", $buildDate, "-PinsFile", (Join-Path $tmpBase "pins.txt")))
                Env = $stepEnv
                Cwd = $stepTmp
                Subst = @($plan[$n - 1].Subst)
            }
        }
        $failed = Invoke-StepsParallel -Names $names -Deps (Get-StepDeps $kinds $exclude) -Locks $locks -Jobs $effectiveJobs -Command $command `
            -Priority $weights -WorkDir (Join-Path $tmpBase "sched") -TimesFile $StepTimes
        if ($script:StepsUncaught -ne 0) { exit 1 }
        if ($script:StepsSubstLeft -and $failed -eq 0) { Write-Host "build.ps1: a drive mapping of the build could not be removed"; exit 1 }
        if ($failed -ne 0) {
            $verdict = $script:StepsFailedCode
            if ($verdict -lt 1) { $verdict = 1 }
            exit $verdict
        }
    } finally {
        if (-not $script:StepsLeftover) { Remove-Item -LiteralPath $tmpBase -Recurse -Force -ErrorAction SilentlyContinue }
    }
}

if ($SourceChecksOnly) { exit 0 }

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
