# build-wdm.ps1 - the build of src\wdm: the xHCI bus driver rdcuxhci.sys,
# against rdc-usb-core's xHCI files in the sibling checkout (design record
# 0001, sections 5 and 10.1; roadmap task 2.2; design record 0018).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-wdm.ps1
#       [-Root <tree>] [-Arch x86,amd64] [-Flavour release,qemu]
#       [-CoreDir <dir>] [-Ddk <dir>] [-Wdk <dir>]
#
# The flavours are xHCI98's two, as src\wdm\sources knows them: release
# (BUILD_ALT_DIR=fre, the kit's free environment) and qemu, the test build
# (BUILD_ALT_DIR=chk_qemu, the checked environment). x86 builds with the
# Windows 2000 DDK and MSVC 6.0, amd64 with WDK 7.1 (docs\build-and-test.md).
#
# Each build is one child cmd, as xHCI98's scripts\build-driver.cmd runs it:
#   setenv.bat <kit> free|checked w2k x86          (x86)
#   setenv.bat <kit> free|checked x64 WNET no_oacr (amd64)
# then BUILD_ALT_DIR set after setenv, then `build -cZ` in the staged tree.
# DDKROOT and XHCI_EXTRA_DEFINES are cleared first: sources refuses the
# second, and the first would reach setenv.bat. A build failed when it left
# a .err file or no image: build.exe exits 0 on a refused flavour.
#
# The tree built is staged under out\wdm\stage\<arch>-<flavour>: src\wdm's
# files, src\include's headers and the core's files side by side, flat, as
# xHCI98's src\ held them, so the core is read from wherever -CoreDir says
# and nothing is written under src\. The core's files are the one staging
# every build here takes them by (common.psm1, Get-CoreStageFiles; design
# record 0018, section 3): the C files and headers of src\xhci and
# src\include (the contract's rdcuhost.h, which
# the core's state names, and the types header rdcutypes.h among them), a
# name found in two of them a stop; all of them held to src\wdm\core.commit.
# A file of the core's that src\include replaces is not staged (common.psm1,
# Get-SupersededCoreFiles: rdcu_streams.h, src\include's since the
# maintainers' split of the streams header). Each image is copied to
# out\wdm\<arch>\<flavour>\rdcuxhci.sys, with its .pdb and the INF of its
# architecture as rdcuxhci.inf, the DriverVer date written in place of the
# tracked placeholder (an INF needs a date:
# RDCU_DRIVERVER_DATE, else the build date, scripts\driverver.ps1). The staged
# copy of the image is removed, so out\ holds each image once.
#
# After each x86 flavour, the x86 helper rdcuhlpr.sys (src\wdm\hlpr), which
# the 32-bit INF names on Windows 2000 and later: x86 alone, as xHCI98
# builds it, with WDK 7.1's WXP environment,
#   setenv.bat <WDK 7.1> free|checked x86 WXP no_oacr
# staged under out\wdm\stage\x86-<flavour>-hlpr from src\wdm\hlpr's files,
# src\include's headers and src\wdm's xhci_hlpr.c and xhci_hlpr.h, then
# held to that toolchain by scripts\check-helper-build.ps1 (the log's target
# line and libraries, the image's header) and copied beside rdcuxhci.sys
# into out\wdm\x86\<flavour>\, the folder of the INF that names it.
#
# The core's commit: src\wdm\core.commit names the one this tree expects.
# Another commit whose folders staged from are those of the expected commit
# is accepted; any other stops the build. Changes in the core's working tree
# under those folders are warned about and built as they are.
#
# The core: -CoreDir, its checkout's root, else the environment variable
# RDCU_CORE_ROOT, else ..\rdc-usb-core beside the tree (a worktree elsewhere names its own core
# checkout through any of them; common.psm1, Resolve-CoreRoot).
#
# Kits: -Ddk, else the environment variable RDCU_W2KDDK, else tools\ntddk;
# -Wdk, else RDCU_WDK71, else tools\WinDDK71 (docs\build-and-test.md). No
# path may hold a space: setenv.bat takes its root unquoted.
#
# After them, with x86 asked for, src\wdm\pfw (RDCUPFW.SYS) is built by
# scripts\build-pfwsys.ps1, which takes nothing of the core; then, for each
# architecture asked for, src\wdm\mark (RDCUMARK.EXE, RDCUMK64.EXE, the
# safe-removal mark service) by scripts\build-mark.ps1, with -CoreDir and
# -Wdk passed on and MSVC 6.0 as build-programs.psm1 finds it.
#
# Exit 0 when every build asked for linked; 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [ValidateSet("x86", "amd64")]
    [string[]]$Arch = @("x86", "amd64"),
    [ValidateSet("release", "qemu")]
    [string[]]$Flavour = @("release", "qemu"),
    [ValidateSet("All", "Bus", "Cm", "Network")]
    [string]$Target = "All",
    [string]$CoreDir = "",
    [string]$Ddk = "",
    [string]$Wdk = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
. (Join-Path $PSScriptRoot "pe-imports.ps1")
if ($env:RDCU_RELEASE_BUILD -eq "1") {
    . (Join-Path $PSScriptRoot "release-command.ps1")
    # WDK/DDK build.exe is x86, so check PATH in the same filesystem view.
    $kitShell = Join-Path $env:SystemRoot "SysWOW64\WindowsPowerShell\v1.0\powershell.exe"
    if (-not (Test-Path -LiteralPath $kitShell -PathType Leaf)) { $kitShell = "powershell.exe" }
    $releaseBuildCommand = """$kitShell"" -NoProfile -ExecutionPolicy Bypass -File ""$PSScriptRoot\invoke-kit-build.ps1"" -CleanPath"
}
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path

# RDCUPFW.SYS's images of an earlier run go before any prerequisite is looked
# for: whatever stops this build, none is left (build-pfwsys.ps1 does the same
# when run alone).
if ($Target -eq "All" -and $Arch -contains "x86") {
    foreach ($f in $Flavour) {
        $old = Join-Path $Root "out\wdm\x86\$f\pfw"
        if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force }
    }
}

$CoreDir = Resolve-CoreRoot $Root $CoreDir
if ($Ddk -eq "") { $Ddk = if ($env:RDCU_W2KDDK) { $env:RDCU_W2KDDK } else { Join-Path $Root "tools\ntddk" } }
if ($Wdk -eq "") { $Wdk = if ($env:RDCU_WDK71) { $env:RDCU_WDK71 } else { Join-Path $Root "tools\WinDDK71" } }

$failed = 0
function Fail { param([string]$Message) Write-Err $Message; $script:failed = 1 }

function Clear-PublishedOutput([string]$Dest, [string]$Name, [string[]]$Files) {
    $clean = $true
    foreach ($file in $Files) {
        $published = Join-Path $Dest $file
        for ($attempt = 1; $attempt -le 3; $attempt++) {
            try {
                if (Test-Path -LiteralPath $published -ErrorAction Stop) {
                    Remove-Item -LiteralPath $published -Force -ErrorAction Stop
                }
                break
            } catch {
                if ($attempt -eq 3) {
                    Fail "${Name}: cannot remove stale $published after $attempt attempts ($($_.Exception.Message))"
                    $clean = $false
                } else {
                    Start-Sleep -Milliseconds 200
                }
            }
        }
    }
    return $clean
}

function Clear-XhciOutput([string]$Dest, [string]$Name, [switch]$InvalidateInf) {
    $files = @("rdcuxhci.sys", "rdcuxhci.pdb")
    if ($InvalidateInf) { $files = @("rdcuxhci.inf") + $files }
    return (Clear-PublishedOutput $Dest $Name $files)
}

function Start-XhciOutput([string]$Dest, [string]$Name) {
    $pending = Join-Path $Dest "rdcuxhci.pending"
    try {
        if (-not (Test-Path -LiteralPath $Dest)) {
            [void](New-Item -ItemType Directory -Path $Dest -Force)
        }
        [System.IO.File]::WriteAllText($pending, "")
    } catch {
        Fail "${Name}: cannot mark xHCI output for rebuild ($($_.Exception.Message))"
        # Invalidate the required INF even if a stale image cannot be removed.
        [void](Clear-XhciOutput $Dest $Name -InvalidateInf)
        return $false
    }
    return (Clear-XhciOutput $Dest $Name)
}

function Complete-XhciOutput([string]$Dest, [string]$Name) {
    $pending = Join-Path $Dest "rdcuxhci.pending"
    try {
        Remove-Item -LiteralPath $pending -Force -ErrorAction Stop
    } catch {
        Fail "${Name}: cannot clear xHCI rebuild marker $pending ($($_.Exception.Message))"
        return $false
    }
    return $true
}

foreach ($p in @($Root)) {
    if ($p -match " ") { Write-Err "the tree's path holds a space, which setenv.bat cannot take: $p"; exit 1 }
}
if (-not (Test-Path -LiteralPath $CoreDir -PathType Container)) {
    Write-Err "no core checkout at $CoreDir (the sibling checkout of rdc-usb-core, -CoreDir)"
    exit 1
}
$CoreDir = (Resolve-Path -LiteralPath $CoreDir).Path
$coreFolders = @(Get-CoreStageFolders)
try { $core = @(Get-CoreStageFiles $Root $CoreDir) } catch { Write-Err "$_"; exit 1 }
# The contract's header, which the core's state names (its RDCU_EVENT), and
# the core's types header (rdc-usb-core record 0031), both in src\include.
foreach ($h in @("rdcuhost.h", "rdcutypes.h")) {
    if (@($core | Where-Object { $_.Name -ieq $h }).Count -ne 1) {
        Write-Err "no $h in rdc-usb-core's src\include at $CoreDir"
        exit 1
    }
}
# The kept transfers' helper (rdc-usb-core records 0038 and 0039, its
# question 145), src\common\rdcukept.c and its header, from the same
# checkout and held to the same pin: the core's state holds its queue.
$keptRel = "src/common/rdcukept.c"
$keptHRel = "src/common/rdcukept.h"
$kept = Join-Path $CoreDir "src\common\rdcukept.c"
$keptH = Join-Path $CoreDir "src\common\rdcukept.h"
if (-not (Test-Path -LiteralPath $kept -PathType Leaf) -or -not (Test-Path -LiteralPath $keptH -PathType Leaf)) {
    Write-Err "no kept transfers' helper at $kept (rdc-usb-core's src\common\rdcukept.c and rdcukept.h)"
    exit 1
}
$core += @(Get-Item -LiteralPath $kept)
$core += @(Get-Item -LiteralPath $keptH)
# The contract's front (design record 0060, step W3; rdc-usb-core's record
# 0056, section 6.1), src\common\rdcufront.c, built with RDCU_ON_CONTRACT
# (sources), and the log export's pure helpers the xHCI core's log part
# calls (src\common\usblogw.c and usblogw.h; its xhci_logx.c, which the
# adapter's table names), from the same checkout and held to the same pin:
# the image calls the core through the front and lists its cores in
# RdcuCoreList. And the log export itself, its contract build
# (src\common\usblogx.c and usblogx.h), which the door's IOCTL_RDCU_LOGX
# calls (design record 0064; rdcu_hcd_logx.c).
$frontRels = @("src/common/rdcufront.c", "src/common/rdcustart.h", "src/common/usblogw.c", "src/common/usblogw.h",
    "src/common/usblogx.c", "src/common/usblogx.h")
foreach ($rel in $frontRels) {
    $f = Join-Path $CoreDir ($rel -replace "/", "\")
    if (-not (Test-Path -LiteralPath $f -PathType Leaf)) {
        Write-Err "no $rel in rdc-usb-core at $CoreDir (the contract's front and the log's helpers)"
        exit 1
    }
    $core += @(Get-Item -LiteralPath $f)
}

# ---- the core's commit --------------------------------------------------------
$wdm = Join-Path $Root "src\wdm"
$expected = @(Get-Content -LiteralPath (Join-Path $wdm "core.commit") |
    Where-Object { $_ -notmatch "^\s*(#|$)" })
if ($expected.Count -ne 1 -or $expected[0].Trim() -notmatch "^[0-9a-f]{40}$") {
    Write-Err "src\wdm\core.commit holds no single 40-digit commit"
    exit 1
}
$expected = $expected[0].Trim()
$head = (& git -C $CoreDir rev-parse HEAD 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $head) { Write-Err "$CoreDir is not in a git work tree"; exit 1 }
$head = "$head".Trim()
# What the pin holds the checkout to, and what the lines below name.
$pinnedPaths = @($coreFolders) + @($keptRel, $keptHRel) + $frontRels
if ($head -ne $expected) {
    # git writes its refusal to stderr, which Stop would make an error.
    $ErrorActionPreference = "Continue"
    & git -C $CoreDir cat-file -e "$expected^{commit}" 2>$null
    $held = ($LASTEXITCODE -eq 0)
    $ErrorActionPreference = "Stop"
    if (-not $held) {
        Write-Err "rdc-usb-core at $CoreDir holds no commit $expected, which src\wdm\core.commit names"
        exit 1
    }
    # A later commit of the core that leaves the folder built from as the
    # expected commit has it builds the same files, and is accepted: the
    # core's documents and its other folders move without this pin moving.
    & git -C $CoreDir diff --quiet $expected HEAD -- @coreFolders $keptRel $keptHRel @frontRels 2>$null
    if ($LASTEXITCODE -ne 0) {
        Write-Err "rdc-usb-core is at $head, whose files under $($pinnedPaths -join ', ') differ from those of $expected, the commit src\wdm\core.commit expects"
        exit 1
    }
    Write-Host "rdc-usb-core is at $head; its files under $($pinnedPaths -join ', ') are those of $expected, the commit src\wdm\core.commit expects"
}
$dirty = @(& git -C $CoreDir status --porcelain -- @coreFolders $keptRel $keptHRel @frontRels 2>$null)
if ($dirty.Count -gt 0) {
    Write-Host "WARNING: rdc-usb-core has $($dirty.Count) changed file(s) under $($pinnedPaths -join ', ') at $CoreDir; building them as they are, which is not commit $expected" -ForegroundColor Yellow
}

# ---- the files built -----------------------------------------------------------
$own = @(Get-ChildItem -LiteralPath $wdm -File | Where-Object {
        $_.Extension -in @(".c", ".h", ".rc") -or $_.Name -in @("sources", "makefile") })
$include = @(Get-ChildItem -LiteralPath (Join-Path $Root "src\include") -File -Filter "*.h")
$seen = @{}
foreach ($f in $own + $include + $core) {
    $k = $f.Name.ToLowerInvariant()
    if ($seen.ContainsKey($k)) { Write-Err "$($f.Name) is in both $($seen[$k]) and $($f.DirectoryName)"; exit 1 }
    $seen[$k] = $f.DirectoryName
}

$date = Get-DriverVerDate
$placeholder = "@DRIVERVER_DATE@"

# ---- the x86 helper --------------------------------------------------------------
$hlpr = Join-Path $wdm "hlpr"
$hlprOwn = @(Get-ChildItem -LiteralPath $hlpr -File | Where-Object {
        $_.Extension -in @(".c", ".h", ".rc") -or $_.Name -in @("sources", "makefile") })
# The channel's pure half, src\wdm's since rdc-usb-core's record 0048, step 1
# (design record 0018, section 4), shared with rdcuxhci.sys; and the platform
# answer, rdcuplat.c and its two headers, which DriverEntry calls first
# (design record 0025, section 9, stage 6).
$hlprCore = @($own | Where-Object { $_.Name -in @("xhci_hlpr.c", "xhci_hlpr.h", "rdcuplat.c", "rdcuplat.h", "rdcuplatp.h") })
if ($hlprCore.Count -ne 5) { Write-Err "src\wdm lacks xhci_hlpr.c, xhci_hlpr.h, rdcuplat.c, rdcuplat.h or rdcuplatp.h, which rdcuhlpr.sys builds from"; exit 1 }
$powershell = (Get-Process -Id $PID).Path

function Build-Helper {
    # rdcuhlpr.sys for one flavour, into $Dest beside rdcuxhci.sys.
    param([string]$Fl, [string]$Alt, [string]$Dest)
    $hname = "x86 $Fl"
    Write-Step "src\wdm\hlpr: rdcuhlpr.sys, $hname (WDK 7.1, x86, Windows XP target)"
    if (-not (Clear-PublishedOutput $Dest "rdcuhlpr.sys $hname" @("rdcuhlpr.sys", "rdcuhlpr.pdb"))) { return $false }
    if (-not (Test-Path -LiteralPath (Join-Path $Wdk "bin\setenv.bat"))) {
        Fail "rdcuhlpr.sys ${hname}: no WDK 7.1 at $Wdk (bin\setenv.bat; -Wdk or RDCU_WDK71)"
        return $false
    }
    $wkit = (Resolve-Path -LiteralPath $Wdk).Path
    if ($wkit -match " ") { Fail "rdcuhlpr.sys ${hname}: the kit's path holds a space: $wkit"; return $false }
    $hstage = Join-Path $Root "out\wdm\stage\x86-$Fl-hlpr"
    if (Test-Path -LiteralPath $hstage) { Remove-Item -LiteralPath $hstage -Recurse -Force }
    [void](New-Item -ItemType Directory -Path $hstage)
    foreach ($f in $hlprOwn + $include + $hlprCore) { Copy-Item -LiteralPath $f.FullName -Destination $hstage }
    $henv = if ($Fl -eq "release") { "free" } else { "checked" }
    # The checked kit's wdm.h without the kit's folder in __FILE__.
    $hcl = if ($Fl -eq "qemu") { "set ""CL=/I$(New-NamedKitHeaders $wkit $hstage)""" } else { "set ""CL=""" }
    $hcmdFile = Join-Path $hstage "rdcu-build.cmd"
    $hcmd = @(
        "@echo off",
        "set ""XHCI_EXTRA_DEFINES=""",
        "set ""DDKROOT=""",
        "call ""$wkit\bin\setenv.bat"" $wkit $henv x86 WXP no_oacr",
        $hcl,
        "set ""BUILD_ALT_DIR=$Alt""",
        "cd /d ""$hstage""",
        $(if ($env:RDCU_RELEASE_BUILD -eq "1") { $releaseBuildCommand } else { "build -cZ" })
    )
    [System.IO.File]::WriteAllText($hcmdFile, (($hcmd -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    if ($env:RDCU_RELEASE_BUILD -eq "1") {
        Assert-ReleaseBatch $hcmdFile
        & cmd /c "`"$hcmdFile`"" | Out-Host
    }
    else { & cmd /c "`"$hcmdFile`"" | Out-Null }
    $himage = Join-Path $hstage "obj$Alt\i386\rdcuhlpr.sys"
    $herr = Join-Path $hstage "build$Alt.err"
    $hlog = Join-Path $hstage "build$Alt.log"
    if ((Test-Path -LiteralPath $herr) -or -not (Test-Path -LiteralPath $himage)) {
        $why = if (Test-Path -LiteralPath $herr) { "see $herr" } else { "no image; see $hlog" }
        Fail "rdcuhlpr.sys ${hname}: the build failed ($why)"
        return $false
    }
    & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log $hlog -IncludeLinker
    if ($LASTEXITCODE -ne 0) { Fail "rdcuhlpr.sys ${hname}: the build must be warning-free (above)"; return $false }
    & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "check-helper-build.ps1") -Log $hlog -Image $himage
    if ($LASTEXITCODE -ne 0) { Fail "rdcuhlpr.sys ${hname}: not built with the toolchain it is held to (above)"; return $false }
    if (-not (Set-ImagePdbName $himage)) { Fail "rdcuhlpr.sys ${hname}: the .pdb's name in the image could not be set (above)"; return $false }
    Copy-Item -LiteralPath $himage -Destination $Dest -Force
    $hpdb = Join-Path $hstage "obj$Alt\i386\rdcuhlpr.pdb"
    if (Test-Path -LiteralPath $hpdb) { Copy-Item -LiteralPath $hpdb -Destination $Dest -Force }
    Remove-Item -LiteralPath $himage -Force
    $hsize = (Get-Item -LiteralPath (Join-Path $Dest "rdcuhlpr.sys")).Length
    Write-Ok "rdcuhlpr.sys ${hname}: out\wdm\x86\$Fl\rdcuhlpr.sys, $hsize bytes, 0 compiler or linker warning line(s)"
    return $true
}

function Test-PackageFolder {
    # Every file the INF's [SourceDisksFiles] names is beside it.
    param([string]$Dest)
    $lines = [System.IO.File]::ReadAllLines((Join-Path $Dest "rdcuxhci.inf"), [System.Text.Encoding]::ASCII)
    $in = $false
    foreach ($l in $lines) {
        $t = ($l -replace ";.*$", "").Trim()
        if ($t -match "^\[(.+)\]$") { $in = ($Matches[1].Trim() -ieq "SourceDisksFiles"); continue }
        if (-not $in -or $t -eq "") { continue }
        $file = ($t -split "=")[0].Trim()
        if (-not (Test-Path -LiteralPath (Join-Path $Dest $file) -PathType Leaf)) {
            Fail "$Dest\rdcuxhci.inf names $file in [SourceDisksFiles], and it is not beside it"
        }
    }
}

# ---- the connection manager --------------------------------------------------------
$cmDir = Join-Path $wdm "cm"
$cmOwn = @()
if (Test-Path -LiteralPath $cmDir -PathType Container) {
    $cmOwn = @(Get-ChildItem -LiteralPath $cmDir -File | Where-Object {
            $_.Extension -in @(".c", ".h", ".rc") -or $_.Name -in @("sources", "makefile") })
}
# No header of the core's cm folder is replaced any more: rdc-usb-core's
# cm_query.h, which src\include\rdcu_cm_query.h replaced under the core's name
# (design record 0017, section 3.4), left the core in its design record 0051,
# step 4, and rdcu_cm_query.h is its one copy; tier A's cm_rirq.h includes the
# core's cm_rirqw.h since that record's step 1.
# The files of src\wdm the connection manager's image reaches from its
# folder's parent (design record 0017, section 4): with them the x86
# helper's channel, src\wdm's since design record 0018, section 4.
# And xhci_compat.h, src\wdm's since rdc-usb-core's design record 0051,
# step 5; and the platform answer, rdcuplat.c and rdcuplat.h, since design
# record 0025, section 9, stage 5; and the check beside WINUSB's NT driver
# with the system's version, rdcu_coex.c, rdcu_coex.h, rdcu_coexk.c and
# rdcu_coexk.h, since design record 0066, sections 5.1 and 5.8; and the
# mapping of the register window, rdcumap.h (design record 0271, section 3.1).
$cmTop = @("rdcu_regsrc.c", "msi4nt.h", "rdcu_cmnet.h", "rdcu_cmiso.h", "xhci_hlpr.c", "xhci_hlpr.h", "xhci_compat.h", "rdcuplat.c", "rdcuplat.h", "rdcumap.h", "rdcu_coex.c", "rdcu_coex.h", "rdcu_coexk.c", "rdcu_coexk.h")
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
# The core's src\usb4 is staged into cm and held to src\wdm\core.commit.
# It also holds the status record's builder (cm_status.c, cm_statb.h,
# cm_status.h) and the known-board route's SMBIOS half (cm_oscs.c,
# cm_oscs.h), which src\wdm\cm's sources links and rdcu_cm.h and
# cm_oscp.h include in place of this repository's copies.
$coreUsb4Rel = "src/usb4"
if ($head -ne $expected) {
    & git -C $CoreDir diff --quiet $expected HEAD -- $coreUsb4Rel 2>$null
    if ($LASTEXITCODE -ne 0) {
        Write-Err "rdc-usb-core is at $head, whose files under $coreUsb4Rel differ from those of $expected, the commit src\wdm\core.commit expects"
        exit 1
    }
}
$dirtyUsb4 = @(& git -C $CoreDir status --porcelain -- $coreUsb4Rel 2>$null)
if ($dirtyUsb4.Count -gt 0) {
    Write-Host "WARNING: rdc-usb-core has $($dirtyUsb4.Count) changed file(s) under $coreUsb4Rel at $CoreDir; building them as they are, which is not commit $expected" -ForegroundColor Yellow
}

function Clear-CmNetOutput([string]$Dest, [string]$Image, [string]$Name) {
    if (Clear-PublishedOutput $Dest $Name @("$Image.sys", "$Image.pdb")) { return $true }
    # A locked image can survive the failed cleanup, so block packaging at the INF.
    $infs = if ($Image -eq "rdcucm") { @("rdcucm.inf", "rdcucmf.inf") } else { @("rdcunet.inf") }
    [void](Clear-PublishedOutput $Dest $Name $infs)
    return $false
}

function Build-ConnectionManager {
    # rdcucm.sys for one architecture and flavour, into $Dest\cm with its
    # two INFs.
    param([string]$A, [string]$Fl, [string]$Alt, [string]$Kit, [string]$EnvArgs, [string]$Env1,
          [string]$ObjArch, [string]$Dest)
    $cname = "$A $Fl"
    Write-Step "src\wdm\cm: rdcucm.sys, $cname"
    $cdest = Join-Path $Dest "cm"
    if (-not (Clear-CmNetOutput $cdest "rdcucm" "rdcucm.sys $cname")) { return }
    $coreUsb4 = Join-Path $CoreDir "src\usb4"
    if (-not (Test-Path -LiteralPath $coreUsb4 -PathType Container)) { Fail "rdcucm.sys ${cname}: no $coreUsb4 in the core"; return }
    $cstage = Join-Path $Root "out\wdm\stage\$A-$Fl-cm"
    if (Test-Path -LiteralPath $cstage) { Remove-Item -LiteralPath $cstage -Recurse -Force }
    $cdir = Join-Path $cstage "cm"
    [void](New-Item -ItemType Directory -Path $cdir)
    # The top: src\include's headers, the core's top-level files and the
    # files of src\wdm the image reaches by "..\".
    $top = @($include + $core)
    foreach ($n in $cmTop) {
        $p = Join-Path $wdm $n
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { Fail "rdcucm.sys ${cname}: no src\wdm\$n"; return }
        $top += @(Get-Item -LiteralPath $p)
    }
    foreach ($f in $top) { Copy-Item -LiteralPath $f.FullName -Destination $cstage }
    $mboxHeaders = Join-Path $cstage "net\ndisn"
    [void](New-Item -ItemType Directory -Path $mboxHeaders)
    foreach ($n in @("rdcu_nc.h", "rdcu_nc_mbox.h")) {
        Copy-Item -LiteralPath (Join-Path $wdm "net\ndisn\$n") -Destination $mboxHeaders
    }
    $versionHeaders = Join-Path $cstage "net\ndis5"
    [void](New-Item -ItemType Directory -Path $versionHeaders)
    Copy-Item -LiteralPath (Join-Path $wdm "net\ndis5\rdcu_n5_fe.h") -Destination $versionHeaders
    # Names in the core's USB4 sources must be distinct from local CM files.
    $cseen = @{}
    foreach ($f in @(Get-ChildItem -LiteralPath $coreUsb4 -File | Where-Object { $_.Extension -in @(".c", ".h") })) {
        $k = $f.Name.ToLowerInvariant()
        Copy-Item -LiteralPath $f.FullName -Destination $cdir
        $cseen[$k] = $coreUsb4
    }
    # The core's types header in cm\ too: since rdc-usb-core's record 0051,
    # step 1, tiers A and P include "rdcutypes.h" by bare name, which the
    # core finds in src\include on its include path and cm\'s sources does
    # not search (its INCLUDES are the kit's); the stage's top keeps its copy
    # for the files there. The same file, so no unit can see two texts.
    $typesH = @($core | Where-Object { $_.Name -ieq "rdcutypes.h" })
    if ($cseen.ContainsKey("rdcutypes.h")) { Fail "rdcucm.sys ${cname}: rdcutypes.h is in $($cseen['rdcutypes.h']) and the core's src\include"; return }
    Copy-Item -LiteralPath $typesH[0].FullName -Destination $cdir
    $cseen["rdcutypes.h"] = "the core's src\include"
    # The contract's headers in cm\ too, for the PCI hot plug handle's
    # rdcupcihp.c, which includes them by bare name, and rdcu_cm_hp.c, its
    # host on NT 3.1 to 4.0 (design record 0066, section 5.3).
    foreach ($hn in @("rdcuhost.h", "rdcutbt.h")) {
        $hf = @($core | Where-Object { $_.Name -ieq $hn })
        if ($hf.Count -ne 1) { Fail "rdcucm.sys ${cname}: no $hn in the core's src\include"; return }
        if ($cseen.ContainsKey($hn)) { Fail "rdcucm.sys ${cname}: $hn is in $($cseen[$hn]) and the core's src\include"; return }
        Copy-Item -LiteralPath $hf[0].FullName -Destination $cdir
        $cseen[$hn] = "the core's src\include"
    }
    foreach ($f in $cmOwn) {
        $k = $f.Name.ToLowerInvariant()
        if ($cseen.ContainsKey($k)) { Fail "rdcucm.sys ${cname}: $($f.Name) is in both $($cseen[$k]) and $cmDir"; return }
        Copy-Item -LiteralPath $f.FullName -Destination $cdir
        $cseen[$k] = $cmDir
    }
    $ccl = if ($A -eq "amd64" -and $Fl -eq "qemu") { "set ""CL=/I$(New-NamedKitHeaders $Kit $cstage)""" } else { "set ""CL=""" }
    $ccmdFile = Join-Path $cstage "rdcu-build.cmd"
    $ccmd = @(
        "@echo off",
        "set ""XHCI_EXTRA_DEFINES=""",
        "set ""DDKROOT=""",
        "call ""$Kit\bin\setenv.bat"" $Kit $Env1 $EnvArgs",
        $ccl,
        "set ""BUILD_ALT_DIR=$Alt""",
        "cd /d ""$cdir""",
        $(if ($env:RDCU_RELEASE_BUILD -eq "1") { $releaseBuildCommand } else { "build -cZ" })
    )
    [System.IO.File]::WriteAllText($ccmdFile, (($ccmd -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    if ($env:RDCU_RELEASE_BUILD -eq "1") {
        Assert-ReleaseBatch $ccmdFile
        & cmd /c "`"$ccmdFile`"" | Out-Host
    }
    else { & cmd /c "`"$ccmdFile`"" | Out-Null }
    $cimage = Join-Path $cdir "obj$Alt\$ObjArch\rdcucm.sys"
    $cerr = Join-Path $cdir "build$Alt.err"
    $clog = Join-Path $cdir "build$Alt.log"
    if ((Test-Path -LiteralPath $cerr) -or -not (Test-Path -LiteralPath $cimage)) {
        $why = if (Test-Path -LiteralPath $cerr) { "see $cerr" } else { "no image; see $clog" }
        Fail "rdcucm.sys ${cname}: the build failed ($why)"
        return
    }
    & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log $clog -IncludeLinker
    if ($LASTEXITCODE -ne 0) {
        Fail "rdcucm.sys ${cname}: build warning check failed"
        return
    }
    if (-not (Test-Path -LiteralPath $cdest)) { [void](New-Item -ItemType Directory -Path $cdest) }
    if (-not (Set-ImagePdbName $cimage)) { Fail "rdcucm.sys ${cname}: the .pdb's name in the image could not be set (above)"; return }
    Copy-Item -LiteralPath $cimage -Destination $cdest -Force
    $cpdb = Join-Path $cdir "obj$Alt\$ObjArch\rdcucm.pdb"
    if (Test-Path -LiteralPath $cpdb) { Copy-Item -LiteralPath $cpdb -Destination $cdest -Force }
    Remove-Item -LiteralPath $cimage -Force
    # The INFs of the architecture, under their packaged names (design
    # record 0017, section 7.1), the DriverVer date written in.
    $sfx = if ($A -eq "x86") { "" } else { "-amd64" }
    foreach ($pair in @(@("rdcucm$sfx.inf", "rdcucm.inf"), @("rdcucmf$sfx.inf", "rdcucmf.inf"))) {
        $text = [System.IO.File]::ReadAllText((Join-Path $cmDir $pair[0]), [System.Text.Encoding]::ASCII)
        if (-not $text.Contains($placeholder)) { Fail "rdcucm.sys ${cname}: $($pair[0]) holds no $placeholder"; return }
        [System.IO.File]::WriteAllText((Join-Path $cdest $pair[1]), (Set-DriverVerDate $text $date $Root),
            [System.Text.Encoding]::ASCII)
    }
    $csize = (Get-Item -LiteralPath (Join-Path $cdest "rdcucm.sys")).Length
    Write-Ok "rdcucm.sys ${cname}: out\wdm\$A\$Fl\cm\rdcucm.sys, $csize bytes, 0 warnings"
}

# ---- USB4 networking -----------------------------------------------------------------
# src\wdm\net (design record 0032, section 4): rdcunet.sys, the NDIS 5
# miniport, from net\ndis5, with the kit of the bus driver's architecture
# (x86: the Windows 2000 DDK and MSVC 6.0; amd64: WDK 7.1 x64 WNET), and
# rdcunet6.sys, the NDIS 6.20 miniport, from net\ndis6, with WDK 7.1's WIN7
# environment on both architectures (its sources refuses any other). Each in
# a stage of its own that keeps xHCI98's layout, so every #include arrives as
# it stands: the top holds src\include's headers, the core's top-level files
# and src\wdm's rdcu_cmnet.h and xhci_compat.h; net\ holds src\wdm\net's top
# files, the core's src\usb4\net_frame.c and net_frame.h, and a copy of the
# core's rdcutypes.h, which net_frame.h includes by bare name; net\ndis5 or
# net\ndis6 the miniport's folder, where the build runs. A name found twice
# in net\ is a stop. The images, their .pdb and the INF of the architecture
# (as rdcunet.inf, its DriverVer date written in) go to $Dest\net.
$netDir = Join-Path $wdm "net"
$netTop = @("rdcu_cmnet.h", "xhci_compat.h")
$netOwn = @()
if (Test-Path -LiteralPath (Join-Path $netDir "ndis5\sources") -PathType Leaf) {
    $netOwn = @(Get-ChildItem -LiteralPath $netDir -File | Where-Object { $_.Extension -in @(".c", ".h") })
}

function Build-Network {
    param([string]$A, [string]$Fl, [string]$Alt, [string]$Image, [string]$Kit, [string]$EnvArgs,
          [string]$Env1, [string]$ObjArch, [string]$Dest)
    $sub = if ($Image -eq "rdcunet6") { "ndis6" } else { "ndis5" }
    $nname = "$Image.sys $A $Fl"
    Write-Step "src\wdm\net\${sub}: $Image.sys, $A $Fl ($EnvArgs)"
    $ndest = Join-Path $Dest "net"
    if (-not (Test-Path -LiteralPath (Join-Path $Kit "bin\setenv.bat"))) { Fail "${nname}: no kit at $Kit (bin\setenv.bat)"; return }
    $nkit = (Resolve-Path -LiteralPath $Kit).Path
    if ($nkit -match " ") { Fail "${nname}: the kit's path holds a space: $nkit"; return }
    $coreUsb4 = Join-Path $CoreDir "src\usb4"
    $nstage = Join-Path $Root "out\wdm\stage\$A-$Fl-$($Image.Substring(4))"
    if (Test-Path -LiteralPath $nstage) { Remove-Item -LiteralPath $nstage -Recurse -Force }
    $ntop = Join-Path $nstage "net"
    $ndir = Join-Path $ntop $sub
    [void](New-Item -ItemType Directory -Path $ndir)
    $top = @($include + $core)
    foreach ($n in $netTop) {
        $p = Join-Path $wdm $n
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { Fail "${nname}: no src\wdm\$n"; return }
        $top += @(Get-Item -LiteralPath $p)
    }
    foreach ($f in $top) { Copy-Item -LiteralPath $f.FullName -Destination $nstage }
    if ($sub -eq "ndis5") {
        foreach ($n in @("rdcuplat.c", "rdcuplat.h", "rdcuplatp.h")) {
            Copy-Item -LiteralPath (Join-Path $wdm $n) -Destination $ndir
        }
    }
    $nseen = @{}
    foreach ($n in @("net_frame.c", "net_frame.h")) {
        $p = Join-Path $coreUsb4 $n
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { Fail "${nname}: no $n in the core's src\usb4 at $coreUsb4"; return }
        Copy-Item -LiteralPath $p -Destination $ntop
        $nseen[$n] = $coreUsb4
    }
    $typesH = @($core | Where-Object { $_.Name -ieq "rdcutypes.h" })
    Copy-Item -LiteralPath $typesH[0].FullName -Destination $ntop
    $nseen["rdcutypes.h"] = "the core's src\include"
    foreach ($f in $netOwn) {
        $k = $f.Name.ToLowerInvariant()
        if ($nseen.ContainsKey($k)) { Fail "${nname}: $($f.Name) is in both $($nseen[$k]) and $netDir"; return }
        Copy-Item -LiteralPath $f.FullName -Destination $ntop
        $nseen[$k] = $netDir
    }
    foreach ($f in @(Get-ChildItem -LiteralPath (Join-Path $netDir $sub) -File | Where-Object {
                $_.Extension -in @(".c", ".h", ".rc") -or $_.Name -in @("sources", "makefile") })) {
        Copy-Item -LiteralPath $f.FullName -Destination $ndir
    }
    # A checked build of WDK 7.1 without the kit's folder in __FILE__, as
    # rdcucm.sys's amd64 build.
    $wdkKit = ($nkit -eq (Resolve-Path -LiteralPath $Wdk).Path)
    $ncl = if ($wdkKit -and $Fl -eq "qemu") { "set ""CL=/I$(New-NamedKitHeaders $nkit $nstage)""" } else { "set ""CL=""" }
    $ncmdFile = Join-Path $nstage "rdcu-build.cmd"
    $ncmd = @(
        "@echo off",
        "set ""XHCI_EXTRA_DEFINES=""",
        "set ""DDKROOT=""",
        "call ""$nkit\bin\setenv.bat"" $nkit $Env1 $EnvArgs",
        $ncl,
        "set ""BUILD_ALT_DIR=$Alt""",
        "cd /d ""$ndir""",
        $(if ($env:RDCU_RELEASE_BUILD -eq "1") { $releaseBuildCommand } else { "build -cZ" })
    )
    [System.IO.File]::WriteAllText($ncmdFile, (($ncmd -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    if ($env:RDCU_RELEASE_BUILD -eq "1") {
        Assert-ReleaseBatch $ncmdFile
        & cmd /c "`"$ncmdFile`"" | Out-Host
    }
    else { & cmd /c "`"$ncmdFile`"" | Out-Null }
    $nimage = Join-Path $ndir "obj$Alt\$ObjArch\$Image.sys"
    $nerr = Join-Path $ndir "build$Alt.err"
    $nlog = Join-Path $ndir "build$Alt.log"
    if ((Test-Path -LiteralPath $nerr) -or -not (Test-Path -LiteralPath $nimage)) {
        $why = if (Test-Path -LiteralPath $nerr) { "see $nerr" } else { "no image; see $nlog" }
        Fail "${nname}: the build failed ($why)"
        return
    }
    & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log $nlog -IncludeLinker
    if ($LASTEXITCODE -ne 0) {
        Fail "${nname}: build warning check failed"
        return
    }
    if (-not (Test-Path -LiteralPath $ndest)) { [void](New-Item -ItemType Directory -Path $ndest) }
    if (-not (Set-ImagePdbName $nimage)) { Fail "${nname}: the .pdb's name in the image could not be set (above)"; return }
    Copy-Item -LiteralPath $nimage -Destination $ndest -Force
    $npdb = Join-Path $ndir "obj$Alt\$ObjArch\$Image.pdb"
    if (Test-Path -LiteralPath $npdb) { Copy-Item -LiteralPath $npdb -Destination $ndest -Force }
    Remove-Item -LiteralPath $nimage -Force
    $ninf = if ($A -eq "x86") { "rdcunet.inf" } else { "rdcunet-amd64.inf" }
    $text = [System.IO.File]::ReadAllText((Join-Path $netDir $ninf), [System.Text.Encoding]::ASCII)
    if (-not $text.Contains($placeholder)) { Fail "${nname}: $ninf holds no $placeholder"; return }
    [System.IO.File]::WriteAllText((Join-Path $ndest "rdcunet.inf"), (Set-DriverVerDate $text $date $Root),
        [System.Text.Encoding]::ASCII)
    $nsize = (Get-Item -LiteralPath (Join-Path $ndest "$Image.sys")).Length
    Write-Ok "${nname}: out\wdm\$A\$Fl\net\$Image.sys, $nsize bytes, 0 warnings"
}

$nt31Source = Join-Path $netDir "ndisn"
$nt31Carried = Test-Path -LiteralPath (Join-Path $nt31Source "sources31") -PathType Leaf
$native95Carried = Test-Path -LiteralPath (Join-Path $nt31Source "sources95") -PathType Leaf
$nativeNtCarried = Test-Path -LiteralPath (Join-Path $nt31Source "sources") -PathType Leaf

function Build-NativeMiniports([string]$Fl, [string]$Kit, [string]$Dest) {
    $msvc6 = if ($env:RDCU_MSVC6) { $env:RDCU_MSVC6 } else { Join-Path $Root "tools\MSVC600" }
    $nativeDest = Join-Path $Dest "ndisn"
    if ($native95Carried) {
        Write-Step "src\wdm\net\ndisn: rdcun95.sys x86 $Fl"
        $stage95 = Join-Path $Root "out\wdm\stage\x86-$Fl-net95"
        & (Join-Path $PSScriptRoot "build-n95.ps1") -Root $Root -OutDir $stage95 -Msvc6 $msvc6 -W2kDdk $Kit -CoreDir $CoreDir -Flavour $Fl
        [void](New-Item -ItemType Directory -Path $nativeDest -Force)
        Move-Item -LiteralPath (Join-Path $stage95 "rdcun95.sys") -Destination $nativeDest
    }
    if ($nativeNtCarried) {
        Write-Step "src\wdm\net\ndisn: rdcunet.sys NT x86 $Fl"
        $stageNt = Join-Path $Root "out\wdm\stage\x86-$Fl-netnt"
        & (Join-Path $PSScriptRoot "build-rdcunet-nt.ps1") -Root $Root -CoreDir $CoreDir -Ddk $Kit -Msvc (Join-Path $msvc6 "VC98") -StageDir $stageNt -Flavour $Fl
        $image = Join-Path $stageNt "src\wdm\net\ndisn\rdcunet.sys"
        & (Join-Path $PSScriptRoot "check-imports.ps1") -Root $Root -Path $image -Flavour $Fl
        if ($LASTEXITCODE -ne 0) { Fail "rdcunet.sys NT x86 ${Fl}: image import check failed"; return }
        [void](New-Item -ItemType Directory -Path $nativeDest -Force)
        Move-Item -LiteralPath $image -Destination $nativeDest
    }
}

function Assert-Nt31PeHeader {
    param([hashtable]$Pe, [string]$Label)

    if ($Pe.Arch -ne "x86" -or $Pe.Subsystem -ne 1 -or $Pe.OsMajor -ne 3 -or $Pe.OsMinor -ne 10 -or
        $Pe.SubsystemMajor -ne 3 -or $Pe.SubsystemMinor -ne 10) {
        throw "$Label must have x86 native PE OS and subsystem versions 3.10"
    }
    if ($Pe.SectionAlignment -ne 0x1000) {
        throw ("{0}: PE SectionAlignment is 0x{1:X}; expected 0x1000 (the NT 3.1 loader refuses 0x20)" -f $Label, $Pe.SectionAlignment)
    }
}

function Build-Nt31Network {
    param([string]$Fl, [string]$Alt, [string]$Kit, [string]$Env1, [string]$Dest)
    $label = "rdcun31.sys x86 $Fl"
    Write-Step "src\wdm\net\ndisn: $label"
    $nativeDest = Join-Path $Dest "ndisn"
    $media = Join-Path $nativeDest "nt31"

    $stage = Join-Path $Root "out\wdm\stage\x86-$Fl-net31"
    if (Test-Path -LiteralPath $stage) {
        $stage = (Resolve-Path -LiteralPath $stage).Path
        $parent = (Resolve-Path -LiteralPath (Join-Path $Root "out\wdm\stage")).Path
        if (-not $stage.StartsWith($parent + "\", [StringComparison]::OrdinalIgnoreCase)) {
            Fail "$label has a build stage outside $parent"
            return
        }
        Remove-Item -LiteralPath $stage -Recurse -Force
    }
    $netStage = Join-Path $stage "net"
    $nt31Stage = Join-Path $netStage "ndisn"
    [void](New-Item -ItemType Directory -Path $nt31Stage)
    Copy-Item -LiteralPath (Join-Path $wdm "rdcu_cmnet.h"), (Join-Path $Root "src\include\rdcu_version.h") -Destination $stage
    Copy-Item -LiteralPath (Join-Path $CoreDir "src\usb4\net_frame.c"),
        (Join-Path $CoreDir "src\usb4\net_frame.h"),
        (Join-Path $CoreDir "src\include\rdcutypes.h") -Destination $netStage
    Copy-Item -LiteralPath (Join-Path $CoreDir "src\xhci\xhci_types.h"),
        (Join-Path $netDir "ndis5\makefile") -Destination $nt31Stage
    foreach ($file in (Get-ChildItem -LiteralPath $nt31Source -File | Where-Object {
        $_.Name -match '^rdcu_31_.*\.[ch]$' -or
        $_.Name -in "rdcu_nc.c", "rdcu_nc.h", "rdcu_nc_priv.h", "rdcu_nc_lookup.h",
                     "rdcu_nc_lookup_nt.c", "rdcu_nc_oid.c", "rdcu_nc_oid.h", "rdcun31.rc"
    })) {
        Copy-Item -LiteralPath $file.FullName -Destination $nt31Stage
    }
    Copy-Item -LiteralPath (Join-Path $nt31Source "sources31") -Destination (Join-Path $nt31Stage "sources")
    $inf = Join-Path $nt31Stage "OEMSETUP.INF"
    Copy-Item -LiteralPath (Join-Path $nt31Source "oemsetup31.inf") -Destination $inf

    # Keep the kit's image version and let sources31 supply the OS version.
    $options = "-nmake LINK_OS_VERSIONS=-version:5.00"
    $batch = Join-Path $stage "rdcu-build.cmd"
    [IO.File]::WriteAllLines($batch, [string[]]@(
        "@echo off",
        "set ""DDKROOT=""",
        "call ""$Kit\bin\setenv.bat"" $Kit $Env1 w2k x86",
        "set ""CL=""",
        "set ""BUILD_ALT_DIR=$Alt""",
        "cd /d ""$nt31Stage""",
        $(if ($env:RDCU_RELEASE_BUILD -eq "1") { "$releaseBuildCommand -BuildOptions ""$options""" } else { "build -cZ $options" })
    ), [Text.Encoding]::ASCII)
    if ($env:RDCU_RELEASE_BUILD -eq "1") { Assert-ReleaseBatch $batch }
    & cmd /d /c $batch | Out-Host
    $image = Join-Path $nt31Stage "obj$Alt\i386\rdcun31.sys"
    $log = Join-Path $nt31Stage "build$Alt.log"
    if ($LASTEXITCODE -ne 0 -or (Test-Path -LiteralPath (Join-Path $nt31Stage "build$Alt.err")) -or
        -not (Test-Path -LiteralPath $image -PathType Leaf)) {
        Fail "$label build failed. See $log"
        return
    }
    & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log $log -IncludeLinker
    if ($LASTEXITCODE -ne 0) { Fail "$label build warning check failed"; return }
    $pe = Read-PeImports ([IO.File]::ReadAllBytes($image))
    try {
        Assert-Nt31PeHeader $pe $label
    } catch {
        Fail $_.Exception.Message
        return
    }
    & (Join-Path $PSScriptRoot "check-imports.ps1") -Root $Root -Path $image -Flavour $Fl
    if ($LASTEXITCODE -ne 0) { Fail "$label image import check failed"; return }
    $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
    & $python -I (Join-Path $Root "scripts\check-nt31-imports.py")
    if ($LASTEXITCODE -ne 0) { Fail "NT 3.1 export check failed"; return }
    & $python -I (Join-Path $Root "scripts\check-nt31-imports.py") --self-test
    if ($LASTEXITCODE -ne 0) { Fail "NT 3.1 export self-test failed"; return }

    if (-not (Set-ImagePdbName $image)) { Fail "${label}: the .pdb's name in the image could not be set"; return }
    [void](New-Item -ItemType Directory -Path $media -Force)
    Copy-Item -LiteralPath $inf -Destination $media
    Copy-Item -LiteralPath $image -Destination $nativeDest
    $pdb = [IO.Path]::ChangeExtension($image, ".pdb")
    if (Test-Path -LiteralPath $pdb) { Copy-Item -LiteralPath $pdb -Destination $nativeDest }
    Remove-Item -LiteralPath $image
    Write-Ok ("{0}: PE OS and subsystem versions 3.10, SectionAlignment 0x{1:X}, FileAlignment 0x{2:X}, imports checked" -f
        $label, $pe.SectionAlignment, $pe.FileAlignment)
}

foreach ($a in $Arch) {
    if ($a -eq "x86" -and $Target -in @("All", "Network")) {
        foreach ($fl in $Flavour) {
            $nativeDest = Join-Path $Root "out\wdm\x86\$fl\ndisn"
            if (-not (Clear-PublishedOutput $nativeDest "native NDIS x86 $fl" @(
                "rdcun31.sys", "rdcun31.pdb", "nt31\OEMSETUP.INF", "rdcun95.sys", "rdcunet.sys"))) { exit 1 }
        }
    }
    if ($a -eq "x86") { $kit = $Ddk; $envArgs = "w2k x86"; $objArch = "i386"; $inf = "rdcuxhci.inf" }
    else { $kit = $Wdk; $envArgs = "x64 WNET no_oacr"; $objArch = "amd64"; $inf = "rdcuxhci-amd64.inf" }
    if (-not (Test-Path -LiteralPath (Join-Path $kit "bin\setenv.bat"))) {
        Fail "${a}: no kit at $kit (bin\setenv.bat; -Ddk or RDCU_W2KDDK, -Wdk or RDCU_WDK71)"
        continue
    }
    $kit = (Resolve-Path -LiteralPath $kit).Path
    if ($kit -match " ") { Fail "${a}: the kit's path holds a space: $kit"; continue }
    foreach ($fl in $Flavour) {
        if ($fl -eq "release") { $env1 = "free"; $alt = "fre" } else { $env1 = "checked"; $alt = "chk_qemu" }
        $name = "$a $fl"
        Write-Step "src\wdm: rdcuxhci.sys, $name"
        $dest = Join-Path $Root "out\wdm\$a\$fl"
        if ($Target -in @("All", "Bus")) {
            # Packaging must refuse the directory until all xHCI files are published.
            if (-not (Start-XhciOutput $dest $name)) { continue }
            $stage = Join-Path $Root "out\wdm\stage\$a-$fl"
            if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
            [void](New-Item -ItemType Directory -Path $stage)
            foreach ($f in $own + $include + $core) { Copy-Item -LiteralPath $f.FullName -Destination $stage }
            $mcl = if ($a -eq "amd64" -and $fl -eq "qemu") { "set ""CL=/I$(New-NamedKitHeaders $kit $stage)""" } else { "set ""CL=""" }
            $cmdFile = Join-Path $stage "rdcu-build.cmd"
            $cmd = @(
                "@echo off",
                "set ""XHCI_EXTRA_DEFINES=""",
                "set ""DDKROOT=""",
                "call ""$kit\bin\setenv.bat"" $kit $env1 $envArgs",
                $mcl,
                "set ""BUILD_ALT_DIR=$alt""",
                "cd /d ""$stage""",
                $(if ($env:RDCU_RELEASE_BUILD -eq "1") { $releaseBuildCommand } else { "build -cZ" })
            )
            [System.IO.File]::WriteAllText($cmdFile, (($cmd -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
            if ($env:RDCU_RELEASE_BUILD -eq "1") {
                Assert-ReleaseBatch $cmdFile
                & cmd /c "`"$cmdFile`"" | Out-Host
            }
            else { & cmd /c "`"$cmdFile`"" | Out-Null }
            $image = Join-Path $stage "obj$alt\$objArch\rdcuxhci.sys"
            $err = Join-Path $stage "build$alt.err"
            $wrn = Join-Path $stage "build$alt.wrn"
            if ((Test-Path -LiteralPath $err) -or -not (Test-Path -LiteralPath $image)) {
                $why = if (Test-Path -LiteralPath $err) { "see $err" } else { "no image; see $(Join-Path $stage "build$alt.log")" }
                Fail "${name}: the build failed ($why)"
                continue
            }
            & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log (Join-Path $stage "build$alt.log") -IncludeLinker
            if ($LASTEXITCODE -ne 0) {
                Fail "${name}: xHCI build warning check failed"
                continue
            }
            if (-not (Set-ImagePdbName $image)) { Fail "${name}: the .pdb's name in the image could not be set (above)"; continue }
            Copy-Item -LiteralPath $image -Destination $dest -Force
            $pdb = Join-Path $stage "obj$alt\$objArch\rdcuxhci.pdb"
            if (Test-Path -LiteralPath $pdb) { Copy-Item -LiteralPath $pdb -Destination $dest -Force }
            Remove-Item -LiteralPath $image -Force
            if ($a -eq "x86" -and -not (Build-Helper $fl $alt $dest)) { continue }
            $text = [System.IO.File]::ReadAllText((Join-Path $wdm $inf), [System.Text.Encoding]::ASCII)
            if (-not $text.Contains($placeholder)) { Fail "${a}: $inf holds no $placeholder"; continue }
            [System.IO.File]::WriteAllText((Join-Path $dest "rdcuxhci.inf"), (Set-DriverVerDate $text $date $Root),
                [System.Text.Encoding]::ASCII)
            if (-not (Complete-XhciOutput $dest $name)) { continue }
            $warnings = 0
            if (Test-Path -LiteralPath $wrn) {
                $warnings = @(Get-Content -LiteralPath $wrn | Where-Object { $_ -match "warning [A-Z]+\d+" }).Count
            }
            $size = (Get-Item -LiteralPath (Join-Path $dest "rdcuxhci.sys")).Length
            Write-Ok "${name}: out\wdm\$a\$fl\rdcuxhci.sys, $size bytes, $warnings compiler or linker warning line(s)"
            $before = $failed
            Test-PackageFolder $dest
            if ($failed -eq $before) { Write-Ok "${name}: every file rdcuxhci.inf's [SourceDisksFiles] names is in out\wdm\$a\$fl" }
        }
        if ($Target -in @("All", "Cm") -and $cmOwn.Count -gt 0) {
            Build-ConnectionManager $a $fl $alt $kit $envArgs $env1 $objArch $dest
        }
        if ($Target -in @("All", "Network") -and $a -eq "x86") {
            if ($nt31Carried) { Build-Nt31Network $fl $alt $kit $env1 $dest }
            Build-NativeMiniports $fl $kit $dest
        }
        if ($Target -in @("All", "Network") -and $netOwn.Count -gt 0) {
            # Both miniports publish the same INF. Finish both cleanups
            # before either can republish it after a cleanup failure.
            $ndest = Join-Path $dest "net"
            $netClean = Clear-CmNetOutput $ndest "rdcunet" "rdcunet.sys $name"
            $net6Clean = Clear-CmNetOutput $ndest "rdcunet6" "rdcunet6.sys $name"
            if ($netClean -and $net6Clean) {
                Build-Network $a $fl $alt "rdcunet" $kit $envArgs $env1 $objArch $dest
                $w7 = if ($a -eq "x86") { "x86 WIN7 no_oacr" } else { "x64 WIN7 no_oacr" }
                Build-Network $a $fl $alt "rdcunet6" $Wdk $w7 $env1 $objArch $dest
            }
        }
    }
}
# ---- src\wdm\pfw: RDCUPFW.SYS, x86, in its own script ------------------------------
if ($Target -eq "All" -and ($Arch -contains "x86") -and (Test-Path -LiteralPath (Join-Path $wdm "pfw\sources") -PathType Leaf)) {
    # One run for every flavour, so that a failure takes them all back; in this
    # process, since a command line passes no array.
    & (Join-Path $PSScriptRoot "build-pfwsys.ps1") -Root $Root -Flavour $Flavour -Ddk $Ddk
    if ($LASTEXITCODE -ne 0) { Fail "rdcupfw.sys: build-pfwsys.ps1 failed ($LASTEXITCODE)" }
}
# ---- src\wdm\mark: the mark service, in its own script ------------------------------
if ($Target -eq "All" -and (Test-Path -LiteralPath (Join-Path $wdm "mark\rdcumark.c") -PathType Leaf)) {
    & (Join-Path $PSScriptRoot "build-mark.ps1") -Root $Root -Arch $Arch -CoreDir $CoreDir -Wdk $Wdk
    if ($LASTEXITCODE -ne 0) { Fail "rdcumark: build-mark.ps1 failed ($LASTEXITCODE)" }
}
if ($failed) { exit 1 }
exit 0
