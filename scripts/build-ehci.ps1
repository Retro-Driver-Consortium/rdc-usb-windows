# build-ehci.ps1 - the build of src\wdm\ehci: rdcuehci.sys, the EHCI driver
# for Windows 98 SE, ME and 32-bit 2000 and XP (design record 0015; roadmap
# Phase 24, tasks 24.4 and 24.5), and the UHCI, OHCI and EHCI driver for
# Windows NT 3.1 to 4.0 and Windows 95 on rdc-winwdm (design record 0052;
# roadmap Phase 21), on rdc-usb-core's UHCI, OHCI and EHCI cores and its
# shared layer through the host contract (src/include, src/common, src/uhci,
# src/ohci, src/ehci) in the sibling checkout. The build also stages the
# composite and storage transport files by name from the same checkout
# (common.psm1, Get-CoreStageFiles).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-ehci.ps1
#       [-Root <tree>] [-Flavour release,qemu] [-CoreDir <dir>] [-Ddk <dir>]
#
# x86 only, with the Windows 2000 DDK and MSVC 6.0, as rdcuxhci.sys's x86
# image (scripts\build-wdm.ps1): one child cmd per flavour,
#   setenv.bat <kit> free|checked w2k x86
# then BUILD_ALT_DIR set after setenv (fre for release, chk_qemu for qemu,
# src\wdm\ehci\sources' two flavours), then `build -cZ` in the staged tree.
# DDKROOT is cleared first, as build-wdm.ps1 clears it. A build failed when
# it left a .err file or no image: build.exe exits 0 on a refused flavour.
#
# The tree built is staged under out\ehci\stage\x86-<flavour>: src\wdm\ehci's
# files, src\include\rdcu_version.h (the version resource's), the C files
# and headers of the core's folders above and its selected xHCI files, side by
# side, flat, so nothing is written under src\. The image is copied to
# out\ehci\x86\<flavour>\rdcuehci.sys with its .pdb and rdcuehci.inf, the
# DriverVer date written in place of the tracked placeholder (an INF needs a
# date: RDCU_DRIVERVER_DATE, else the build date, scripts\driverver.ps1), and the staged copy of the image removed.
#
# Before the build, scripts\check-ehci-inf.ps1 checks the EHCI models
# (design record 0015, section 6.2) and the Windows-source usbd.sys copy in
# both controller install sections (section 3.2).
#
# The core's commit: src\wdm\ehci\core.commit names the one this tree
# expects. The build accepts another core commit when the staged folders
# and selected xHCI paths match the pinned commit. Changes in the
# core's working tree under those folders are warned about and built as
# they are. -CoreDir is the core's checkout, else the environment variable
# RDCU_CORE_ROOT, else ..\rdc-usb-core beside this repository.
#
# Kits: -Ddk, else the environment variable RDCU_W2KDDK, else tools\ntddk
# (docs\build-and-test.md). No path may hold a space: setenv.bat takes its
# root unquoted.
#
# Exit 0 when every flavour asked for linked and the INF's rules hold; 1
# otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [ValidateSet("release", "qemu")]
    [string[]]$Flavour = @("release", "qemu"),
    [string]$CoreDir = "",
    [string]$Ddk = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
if ($env:RDCU_RELEASE_BUILD -eq "1") {
    . (Join-Path $PSScriptRoot "release-command.ps1")
}
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path

if ($CoreDir -eq "") { $CoreDir = if ($env:RDCU_CORE_ROOT) { $env:RDCU_CORE_ROOT } else { Join-Path $Root "..\rdc-usb-core" } }
if ($Ddk -eq "") { $Ddk = if ($env:RDCU_W2KDDK) { $env:RDCU_W2KDDK } else { Join-Path $Root "tools\ntddk" } }
$coreFolders = @("src/include", "src/common", "src/uhci", "src/ohci", "src/ehci")
# rdcuxhci.sys's composite split, its pure half, and what it includes
# (design record 0016, section 5; roadmap question 241), by name: the
# staging finds each in src/xhci (design record 0018).
# The storage transport's pure policy, xhci_xport.c and its header, by the
# same rule (design record 0079, section 1).
$coreNames = @("xhci_func.c", "xhci_func.h", "xhci_hub.h", "xhci_xport.c", "xhci_xport.h", "xhci_types.h")

$failed = 0
function Fail { param([string]$Message) Write-Err $Message; $script:failed = 1 }

if ($Root -match " ") { Write-Err "the tree's path holds a space, which setenv.bat cannot take: $Root"; exit 1 }
if (-not (Test-Path -LiteralPath $CoreDir -PathType Container)) {
    Write-Err "no core files at $CoreDir (the sibling checkout of rdc-usb-core; -CoreDir or RDCU_CORE_ROOT)"
    exit 1
}
$CoreDir = (Resolve-Path -LiteralPath $CoreDir).Path
try { $coreXhci = @(Get-CoreStageFiles $Root $CoreDir $coreNames) } catch { Write-Err "$_"; exit 1 }
$coreFiles = @($coreXhci | ForEach-Object { $_.FullName.Substring($CoreDir.TrimEnd("\").Length + 1).Replace("\", "/") })
$corePaths = $coreFolders + $coreFiles
if (-not (Test-Path -LiteralPath (Join-Path $Ddk "bin\setenv.bat"))) {
    Write-Err "no Windows 2000 DDK at $Ddk (bin\setenv.bat; -Ddk or RDCU_W2KDDK)"
    exit 1
}
$Ddk = (Resolve-Path -LiteralPath $Ddk).Path
if ($Ddk -match " ") { Write-Err "the kit's path holds a space: $Ddk"; exit 1 }

$ehci = Join-Path $Root "src\wdm\ehci"
$inf = Join-Path $ehci "rdcuehci.inf"

& (Join-Path $PSScriptRoot "check-ehci-inf.ps1") -Path $inf
if ($LASTEXITCODE -ne 0) { exit 1 }

# ---- the core's commit --------------------------------------------------------
$expected = @(Get-Content -LiteralPath (Join-Path $ehci "core.commit") |
    Where-Object { $_ -notmatch "^\s*(#|$)" })
if ($expected.Count -ne 1 -or $expected[0].Trim() -notmatch "^[0-9a-f]{40}$") {
    Write-Err "src\wdm\ehci\core.commit holds no single 40-digit commit"
    exit 1
}
$expected = $expected[0].Trim()
$head = (& git -C $CoreDir rev-parse HEAD 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $head) { Write-Err "$CoreDir is not in a git work tree"; exit 1 }
$head = "$head".Trim()
if ($head -ne $expected) {
    # git writes its refusal to stderr, which Stop would make an error.
    $ErrorActionPreference = "Continue"
    & git -C $CoreDir cat-file -e "$expected^{commit}" 2>$null
    $held = ($LASTEXITCODE -eq 0)
    $ErrorActionPreference = "Stop"
    if (-not $held) {
        Write-Err "rdc-usb-core at $CoreDir holds no commit $expected, which src\wdm\ehci\core.commit names"
        exit 1
    }
    & git -C $CoreDir diff --quiet $expected HEAD -- @corePaths 2>$null
    if ($LASTEXITCODE -ne 0) {
        Write-Err "rdc-usb-core is at $head, whose files under $($corePaths -join ', ') differ from those of $expected, the commit src\wdm\ehci\core.commit expects"
        exit 1
    }
    Write-Host "rdc-usb-core is at $head; its files under $($corePaths -join ', ') are those of $expected, the commit src\wdm\ehci\core.commit expects"
}
$dirty = @(& git -C $CoreDir status --porcelain -- @corePaths 2>$null)
if ($dirty.Count -gt 0) {
    Write-Host "WARNING: rdc-usb-core has $($dirty.Count) changed file(s) under $($corePaths -join ', '); building them as they are, which is not commit $expected" -ForegroundColor Yellow
}

# ---- the files built -----------------------------------------------------------
$own = @(Get-ChildItem -LiteralPath $ehci -File | Where-Object {
        $_.Extension -in @(".c", ".h", ".rc") -or $_.Name -in @("sources", "makefile") })
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\include\rdcu_version.h"))
# The start-failure record's layout and builder (design record 0261).
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\include\rdcu_sfr.h"))
# The controller's \DosDevices names, their pure half, built by path from
# src\wdm (design record 0020, section 3.1).
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_dname.c"))
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_dname.h"))
# A whole CDC device's compatible-id triple, the pure half rdcuxhci.sys shares,
# built by path from src\wdm (design record 0251).
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_usbid.c"))
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_usbid.h"))
# Which kernel, asked by fact: the helper and its DriverEntry macro, built
# by path from src\wdm (design record 0025, sections 3 and 9.3).
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcuplat.c"))
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcuplat.h"))
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcuplatp.h"))
# The start's check beside WINUSB's NT driver, its pure and kernel halves,
# built by path from src\wdm (design record 0061, section 7 and step 5).
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_coex.c"))
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_coex.h"))
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_coexk.c"))
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_coexk.h"))
# The log export's door, its pure half and the request's layout, built by
# path from src\wdm and src\include (design record 0064, section 4).
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_lgx.c"))
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_lgx.h"))
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\include\rdculogx.h"))
# The one logging scale's table (design record 0064, section 9.3).
$own += @(Get-Item -LiteralPath (Join-Path $Root "src\include\rdculvl.h"))
$core = @()
foreach ($f in $coreFolders) {
    $dir = Join-Path $CoreDir $f
    if (-not (Test-Path -LiteralPath $dir -PathType Container)) { Write-Err "rdc-usb-core at $CoreDir has no $f"; exit 1 }
    $core += @(Get-ChildItem -LiteralPath $dir -File | Where-Object { $_.Extension -in @(".c", ".h") })
}
$core += $coreXhci
$seen = @{}
foreach ($f in $own + $core) {
    $k = $f.Name.ToLowerInvariant()
    if ($seen.ContainsKey($k)) { Write-Err "$($f.Name) is in both $($seen[$k]) and $($f.DirectoryName)"; exit 1 }
    $seen[$k] = $f.DirectoryName
}

$date = Get-DriverVerDate
$placeholder = "@DRIVERVER_DATE@"
$infText = [System.IO.File]::ReadAllText($inf, [System.Text.Encoding]::ASCII)
if (-not $infText.Contains($placeholder)) { Fail "rdcuehci.inf holds no $placeholder" }

foreach ($fl in $Flavour) {
    $dest = Join-Path $Root "out\ehci\x86\$fl"
    if (-not (Start-BuildOutput $dest "rdcuehci" @("rdcuehci.inf", "rdcuehci.sys", "rdcuehci.pdb"))) {
        $failed = 1
        continue
    }
    if ($fl -eq "release") { $env1 = "free"; $alt = "fre" } else { $env1 = "checked"; $alt = "chk_qemu" }
    $name = "x86 $fl"
    Write-Step "src\wdm\ehci: rdcuehci.sys, $name"
    $stage = Join-Path $Root "out\ehci\stage\x86-$fl"
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
    [void](New-Item -ItemType Directory -Path $stage)
    # No build path by __FILE__ (the checked kit's ASSERT; common.psm1).
    foreach ($f in $own + $core) { Copy-NamedSource $f $stage }
    $cmdFile = Join-Path $stage "rdcu-build.cmd"
    $cmd = @(
        "@echo off",
        "set ""DDKROOT=""",
        "call ""$Ddk\bin\setenv.bat"" $Ddk $env1 w2k x86",
        "set ""BUILD_ALT_DIR=$alt""",
        "cd /d ""$stage""",
        $(if ($env:RDCU_RELEASE_BUILD -eq "1") {
            'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "{0}\invoke-kit-build.ps1"' -f $PSScriptRoot
        } else { "build -cZ" })
    )
    [System.IO.File]::WriteAllText($cmdFile, (($cmd -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    if ($env:RDCU_RELEASE_BUILD -eq "1") {
        Assert-ReleaseBatch $cmdFile
        & cmd /c "`"$cmdFile`"" | Out-Host
    }
    else { & cmd /c "`"$cmdFile`"" | Out-Null }
    if ($env:RDCU_RELEASE_BUILD -eq "1" -and $LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $image = Join-Path $stage "obj$alt\i386\rdcuehci.sys"
    $err = Join-Path $stage "build$alt.err"
    $log = Join-Path $stage "build$alt.log"
    if ((Test-Path -LiteralPath $err) -or -not (Test-Path -LiteralPath $image)) {
        $why = if (Test-Path -LiteralPath $err) { "see $err" } else { "no image; see $(Join-Path $stage "build$alt.log")" }
        Fail "${name}: the build failed ($why)"
        continue
    }
    & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log $log -IncludeLinker
    if ($LASTEXITCODE -ne 0) { Fail "${name}: the build must be warning-free (above)"; continue }
    if (-not (Set-ImagePdbName $image)) { Fail "${name}: the .pdb's name in the image could not be set (above)"; continue }
    Copy-Item -LiteralPath $image -Destination $dest -Force
    $pdb = Join-Path $stage "obj$alt\i386\rdcuehci.pdb"
    if (Test-Path -LiteralPath $pdb) { Copy-Item -LiteralPath $pdb -Destination $dest -Force }
    Remove-Item -LiteralPath $image -Force
    [System.IO.File]::WriteAllText((Join-Path $dest "rdcuehci.inf"), (Set-DriverVerDate $infText $date $Root), [System.Text.Encoding]::ASCII)
    if (-not (Complete-BuildOutput $dest "rdcuehci")) { $failed = 1; continue }
    $size = (Get-Item -LiteralPath (Join-Path $dest "rdcuehci.sys")).Length
    Write-Ok "${name}: out\ehci\x86\$fl\rdcuehci.sys, $size bytes, 0 compiler or linker warning line(s)"
}
if ($failed) { exit 1 }
exit 0
