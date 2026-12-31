# make-packages.ps1 - the packages, one folder per Windows family (roadmap
# task 8.1; design record 0012, section 3), made from src\wdm's build:
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-packages.ps1
#       [-Root <tree>] [-Flavour release,qemu] [-NoFloppy] [-CdI386 <folder>] [-Release] [-ReleaseScope full|98-up|noboot]
#
# -Release requires RDCU_DRIVERVER_DATE (MM/dd/yyyy). The package's
# INFs carry the cut date, and each ZIP entry uses it at midnight.
#
# For each flavour, out\pkg\<flavour>\ gets, from out\wdm\<arch>\<flavour>\,
# out\ehci\x86\<flavour>\ (scripts\build-ehci.ps1) and src\wdm:
#
#   98-me\    rdcuxhci.inf, rdcuxhci.sys, rdcuehci.inf, rdcuehci.sys (x86):
#             Windows 98 SE and ME
#   nt-x86\   rdcuxhci.inf, rdcuxhci.sys, rdcuhlpr.sys, rdcuehci.inf,
#             rdcuehci.sys, txtsetup.oem (x86):
#             32-bit Windows 2000 to 10; the EHCI driver is for the systems
#             of design record 0015, section 2.1, and its INF matches
#             nothing on 32-bit Vista and later (section 6.2)
#   nt-x64\   rdcuxhci.inf, rdcuxhci.sys, txtsetup.oem (amd64): XP x64,
#             Server 2003 x64 and 64-bit Vista to 10
#   95\ and nt3-4\   Windows 95 (95\) and NT 3.1 to 4.0 (nt3-4\) under
#             rdc-winwdm, beside 98-me\, nt-x86\ and nt-x64\ (design record
#             0053, section 11; roadmap questions 1258 to 1263; maintainers:
#             "95\ and nt3-4\ (Recommended)"; they replace the one folder
#             winwdm\ held): the older systems' INFs, rdcuxhcw.inf (src\wdm),
#             rdcuehcw.inf (src\wdm\ehci) and, with the connection manager's
#             source in the tree, rdcucmw.inf (src\wdm\cm), each with the
#             DriverVer date of this flavour's out\wdm\x86\<flavour>\
#             rdcuxhci.inf written in, beside the x86 images they install,
#             the same bytes as 98-me\'s and 98-me\cm\'s (rdcuxhci.sys,
#             rdcuehci.sys, rdcucm.sys); rdcuusbd.sys (out\usbd\x86\,
#             scripts\build-usbd.ps1), which the installer copies as usbd.sys
#             where the system has none (design record 0024; design record
#             0057, sections 6 and 7); and rdc-usb-function-drivers' HID
#             minidriver, rdcuhdu.inf and its image from out\class\hidmini,
#             together with its HID class stand-in hidclass.sys from
#             out\class\hidclass, which no INF copies and the installer
#             places (scripts\build-class.ps1): the minidriver imports
#             HidRegisterMinidriver from the stand-in, so it is carried only
#             when the class build has made them both, the stand-in alone
#             being a complete class driver. A file in both is the same
#             bytes in each; rdcupg.dll, RDCUPFW.VXD, the storage port driver
#             pair and the Windows 95 audio and MIDI INFs are in 95\ alone,
#             the NT audio and MIDI INFs in nt3-4\ alone (rdcucmf.inx in
#             nt3-4\cm\ alone, below). The storage set (rdcumscw.inf,
#             rdcumsc.sys, and on 95\ the port driver pair), the UAS driver
#             of these systems, is in 95\ and nt3-4\ beside the controller
#             drivers (design record 0072, section 2.5). The other class
#             files (serial, printer, audio, MIDI) are in
#             USBDRV\<class>\95\ and USBDRV\<class>\nt3-4\, each INF beside
#             its image. HOSTCTL and Windows 95's setup read the same INF, and
#             no system newer than these reads any of them, so none goes in
#             another family's folder. Each image of this repository in them
#             must have its import list named in
#             scripts\imports\systems-winwdm.list, which holds the list to
#             what rdc-winwdm answers; no helper (rdcuhlpr.sys) or catalog.
#             The installer's table of package files, instPkgFiles, names
#             this repository's files there by its fourth path (95\) and
#             fifth (nt3-4\), the ones the install of each system copies
#             (design record 0057, section 6; question 1263), and the folders
#             are held to it: each such file a row, each row there where its
#             part is carried; rdc-usb-function-drivers' files are not rows.
#             The connection manager is in 95\cm\ and nt3-4\cm\.
#
#   SETUP.EXE and INSTALL.BAT at the root start the installer in
#   tools\rdcuinst\: RDCUWZ31.EXE (full and noboot scopes), plus
#             RDCUINST.EXE, RDCUWIZ.EXE, RDCUSCR.EXE and RDCUFIN.EXE
#             (x86), RDCUIN64.EXE, RDCUWZ64.EXE, RDCUSC64.EXE and RDCUFN64.EXE
#             (amd64), and RDCUDI.EXE (the 98 SE and ME device install helper).
#             The source is out\installer for full, out\installer-98-up for
#             98-up or out\installer-noboot for noboot, under x86, amd64 and win16 respectively. SETUP.EXE comes
#             from the x86 output. INSTALL.BAT and tools\rdcuinst\README.TXT
#             are rendered from src\installer. 98-up and noboot require the
#             complete set. Full carries the set when the installer was built. A
#             partial set is a fault. The script installer and
#             upgrade's finishing programs keep their places (design record
#             0002, section 9.3; design record 0056, section 2.5).
#
# The connection manager's parts (design record 0017, section 7.2 and step
# 10), each carried when its source is in the tree:
#
#   <family>\cm\  rdcucm.inf and rdcucm.sys in each family folder, from
#             out\wdm\<arch>\<flavour>\cm\ (scripts\build-wdm.ps1); in the
#             two NT folders the filter INF rdcucmf.inf as rdcucmf.inx, so
#             that a search of the folder never offers it for a bridge; in
#             nt-x86\cm\ also rdcuhlpr.sys, the same bytes as nt-x86\'s,
#             since the x86 rdcucm.inf installs it from its own folder, as
#             xHCI98's nt-x86\cm\ carries its helper (roadmap question 1181);
#             RDCUPFW.VXD in 98-me\cm\ (out\vxd\x86\, its test build
#             out\vxd\x86\qemu\; scripts\build-pfw.ps1) and RDCUPFW.SYS in
#             nt-x86\cm\ (out\wdm\x86\<flavour>\pfw\; scripts\build-pfwsys.ps1).
#             The 64-bit catalogs rdcucm.cat and rdcucmf.cat are made in
#             nt-x64\cm\ by scripts\sign-test.ps1, as rdcuxhci.cat is.
#   <family>\cm\tbnet\  Thunderbolt networking (design record 0032, section
#             7.2), when src\wdm\net\ndis5\sources is in the tree: from
#             out\wdm\<arch>\<flavour>\net\ (scripts\build-wdm.ps1), the INF
#             of the family's architecture as rdcunet.inf and rdcunet.sys in
#             each family folder, and rdcunet6.sys, the NDIS 6.20 image, in
#             nt-x86\ and nt-x64\ alone: 98 SE and ME read only the INF's
#             undecorated section, which names rdcunet.sys, so 98-me\ holds
#             no rdcunet6.sys, as xHCI98's 98-me\cm\tbnet\ holds no
#             xhcinet6.sys. The 64-bit catalog rdcunet.cat is made in
#             nt-x64\cm\tbnet\ by scripts\sign-test.ps1.
#   USBDRV\audio\<family>\  the pinned function drivers' released Have Disk set:
#             rdcuaud.inf and rdcuaud.sys, with rdcuaud.cat on nt-x64.
#             Copy its signed release bytes unchanged.
#   USBDRV\serial\<family>\  the pinned function drivers' released serial
#             set (design record 0280): rdcuser9.inf, rdcuser.sys and
#             rdcusrpd.vxd on 98-me; rdcuser2.inf, rdcuser.sys and
#             rdcuserc.inf on nt-x86; the same three with rdcuser.cat on
#             nt-x64, whole or absent by the pinned release's own content (a
#             release before it has none), its signed bytes unchanged as
#             audio's. A partial set stops the packaging.
#   USBDRV\video\98-me\, USBDRV\video\nt-x86\  rdcuvdu.inf and rdcuvdu.sys, the webcam
#             driver of rdc-usb-function-drivers' design record 0044 (this
#             repository's design record 0062, section 9.1), from
#             out\class\video (scripts\build-class.ps1), both or neither,
#             where the class pin holds that repository's build-video.ps1.
#             The installer stages the driver only where the system has no
#             usbvideo.inf. When built, rdcucam.exe is carried beside the
#             pair as a standalone program that the installer does not install.
#   tools\rdcutree\  RDCUTR32.EXE, RDCUTR64.EXE, RDCUTR31.EXE (full scope)
#                    and README.TXT, when the
#             Tree source is present (design record 0002). Setup finds the
#             image for its architecture here, outside instPkgFiles.
#   tools\rdcumark\  RDCUMARK.EXE and RDCUMK64.EXE, the safe-removal mark
#             service (out\wdm\mark\<arch>\; scripts\build-mark.ps1), both or
#             neither, with src\wdm\mark\README.TXT, the same in each flavour.
#
# Each cm\ folder is held to its INFs as the family folder is, and to the
# installer's table of package files, instPkgFiles in
# src\installer\rdcu_inst_core.c, read from the source (design record 0017,
# section 7.3): every file of a cm\ folder is a row of the table for that
# family, but nt-x86\cm\rdcuhlpr.sys, which the installer's local copy keeps
# once, from nt-x86\ (question 1181); every row of the family under cm\ is in
# the folder, but the catalogs, which must be the ones the INFs of the folder
# (cm\ or cm\tbnet\) name, and the rows of a part not in the tree.
#
#   tools\rdcuqual\  RDCUQUAL.EXE, rdc-usb-core's DOS check of a machine's
#             controller (roadmap task 13.6), from that checkout's own build
#             (its scripts\build-rdcuqual.ps1, out\rdcuqual-build\rdcuqual\
#             rdcuqual.exe), with its field guide, rdcuqual\hardware-testing.md,
#             as RDCUQUAL.TXT, and its field-report batch file,
#             rdcuqual\QUALREP.BAT, read from the pinned commit itself (git
#             show; written with DOS CRLF line ends, the commit holding it
#             with LF) and required once the commit holds the guide, from the
#             commit src\wdm\core.commit names
#             (-CoreDir, else RDCU_CORE_ROOT, else ..\rdc-usb-core; rdcuqual\,
#             the four files of src\ its build copies and that build script
#             held to the commit, unchanged in the working tree). Only once
#             the core carries the field guide: rdc-usb-core's question 54
#             carries it, rewritten, before a download carries RDCUQUAL; until
#             then the folder is left out and said so (question 1183).
#
# Full base downloads include the separate BOOT tree (record 0002, section 9.8).
# -BootInputs names README.TXT, CONVERT launcher and workers, W9X SETUP.EXE
# and RDCUMSBV.VXD, OWN.JSON, and the pinned WDMHOST.SYS and release notice.
# Packaging takes RDCUMSBV.INF from src/vxd/msbv and builds the tree afresh
# for each base download. -NoFloppy makes developer partial downloads
# with a distinct zip name. Both NT families still carry txtsetup.oem.
# -CdI386 makes local X86 media under out\local.
#
# A family holds what its systems install and nothing for another, as
# xHCI98's 98-me\, nt-x86\ and nt-x64\ do: 98 SE and ME read no helper and
# no text-mode Setup file; the helper is x86 alone. The 64-bit folder is
# unsigned here: its INF names rdcuxhci.cat, which scripts\sign-test.ps1
# makes and signs in place (task 8.6), so a package from this script alone
# installs on XP x64 and Server 2003 x64 but loads on 64-bit Vista and later
# only once signed. The images are the build's own bytes, compared after the
# copy.
#
# The class drivers (roadmap tasks 8.8 and 8.9; design record 0012,
# sections 11.2 to 11.4): each family folder also gets, beside
# rdcuxhci.inf, the files of rdc-usb-function-drivers for its systems, from
# that repository's checkout at the commit src\wdm\class.commit names
# (-ClassDir, else the environment variable RDCU_FUNCTION_DIR, else
# ..\rdc-usb-function-drivers beside this repository). The table $classFiles
# below is the one place that names a path of that repository: each file's
# source there, its name in the package, the family folders it goes to and
# its set of that repository's record 0011 (basic, class or manufacturer;
# roadmap question 176). Every set is carried; which the installer copies
# to the system by default is the installer's (task 11.30; question 184). It
# holds today the seven INF-only packages of its src\class\inf, all of the class
# set, and the manufacturer set's rdcucdcm.inf of its src\manufacturer\inf;
# its WDM class binaries are added, each with its INF, by the commit
# that pins the front end that makes it. The test set (section 11.10) is a
# table of its own, $testFiles: USBDRV\test\<driver>\<family>\ in the package,
# from scripts\build-class.ps1's output. The checkout's head must be that
# commit, or a later one whose files the table names are that commit's;
# changes in its working tree to those files are warned about and packaged
# as they are. The checkout is only read.
#
# Every file name is held to 8.3 (a package may be a floppy or a CD).
# USBDRV\rdc-usb-function-drivers.cer is exempt and keeps its pinned name.
# No name is in a folder twice, whichever repository each file comes from.
# Every file each folder's INFs name under [SourceDisksFiles] (and the
# section decorated for the folder's architecture) and every file its
# txtsetup.oem names on its disk d1 must be in that folder, each class INF
# keeps the licence and copyright lines that rdc-usb-function-drivers'
# docs/legal-provenance.md records it as keeping, and a file a family does
# not hold is never left in it: each flavour's folder is made anew, and each
# folder is held to the signature's folder rule (design record 0049): an INF
# or INX of 98-me\ or nt-x86\ (or a folder below them) that names a catalog
# for x86 stops the packaging, naming the file (question 44), as does one of
# nt-x64\ (or a folder below) that names a .sys in [SourceDisksFiles] or
# [SourceDisksFiles.amd64] and names no catalog for amd64; an INF that
# copies no .sys may name none (question 182). 95\ and nt3-4\ are not held: NT
# 3.1 to 4.0 and 95 under rdc-winwdm read no catalog. The build's output is
# only read.
#
# The download tree out\dl\base\<flavour>\ copies out\pkg\<flavour>\
# and includes the separate BOOT tree in complete full-scope builds.
# Ordinary F6 images and their .sha256 files go in out\dl\f6\<flavour>
# using the release asset names. The images use the final nt-x86 and nt-x64
# folders of the tree in out\dl\base\<flavour>.
# -CheckDownloads checks the F6 images against the tree and checks
# the tree, SHA256.TXT and ZIP against the
# package and refuses EXTDRV.
#
# The build
# does not sign: to publish, sign out\pkg\<flavour> first
# (scripts\sign-test.ps1), then run this script with -DownloadsOnly, so the
# trees carry the signed bytes and a SHA256.TXT that matches them. The qemu
# trees are for the guest readings and are not published.
#
# -ReleaseZip -Payload <signed payload> -Readme <readme.txt> -ZipOut <new
# folder> -ReleaseDate <yyyy-MM-dd> [-Version <v>] [-ReleaseScope 98-up|noboot|full]
# makes the release download, rdc-usb-windows-<version>.zip, directly: the
# payload, and at the root readme.txt, the licenses, INTEGRATE.TXT from
# 0.1.5.0 and SETTINGS.TXT from 0.1.9.0. The list of other USB driver
# packages is at the root through 0.1.8.0. SHA256.TXT lists all the files
# (scripts\repack-release.py writes it). -CheckReleaseZip checks inventory and
# hashes, and the version and release date of readme.txt and of the shipped
# programs (scripts\check-version.ps1 -ReleaseFiles). A missing readme or a
# stale version or release date fails it. The release cut makes its download
# with this mode from the signed payload.
#
# Exit 0 when every package and download asked for is made; 1 otherwise.

# -ClassCommit selects an explicit development source commit with -ClassDir;
# it leaves src/wdm/class.commit unchanged. Release packaging refuses it.
# Older printer output requires that source's design record 0058.
#
[CmdletBinding()]
param(
    [string]$Root = "",
    [ValidateSet("release", "qemu")]
    [string[]]$Flavour = @("release", "qemu"),
    [switch]$NoFloppy,
    [string]$CdI386 = "",
    [string]$ClassDir = "",
    [string]$ClassCommit = "",
    [string]$CoreDir = "",
    # Base is the only set. Keep -Download as a compatibility selector.
    [ValidateSet("base")]
    [string]$Download = "base",
    [switch]$DownloadsOnly,
    [switch]$CheckDownloads,
    [string]$BootInputs = $env:RDCU_BOOT_INPUTS,
    [string]$BootSignedX64 = "",
    [string]$Wdk = "",
    [switch]$Release,
    [string]$CutDate = "",
    [ValidateSet("full", "98-up", "noboot")]
    [string]$ReleaseScope = "full",
    # Scoped installer build output. Relative paths are based at -Root.
    [string]$ScopedInstallerOut = "",
    # Accepted for shared 98-up invocations. Packaging ignores this output.
    [string]$ScopedBootconvOut = "",
    # -ReleaseZip makes rdc-usb-windows-<version>.zip and, from 0.1.9.0,
    # the two F6 images, each with its .sha256, in -ZipOut from the
    # staged, signed payload in -Payload and the release
    # readme -Readme, then reads the archive back against the source guide.
    # -CheckReleaseZip alone reads the archive in -ZipOut. -ReleaseDate is
    # yyyy-MM-dd; -Version defaults to the source header's.
    [switch]$ReleaseZip,
    [switch]$CheckReleaseZip,
    [switch]$AllowUnsigned,
    [string]$Payload = "",
    [string]$Readme = "",
    [string]$ZipOut = "",
    [string]$ReleaseDate = "",
    [string]$Version = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
if ($CutDate -ne "" -and ($Release -or -not (Test-DriverVerDate $CutDate))) {
    Write-Err "-CutDate is a partial candidate date in MM/dd/yyyy and cannot accompany -Release"
    exit 1
}
$releaseDay = Get-PinnedReleaseDay
if ($Release -and $null -eq $releaseDay) {
    Write-Err "-Release requires RDCU_DRIVERVER_DATE (MM/dd/yyyy)"
    exit 1
}
if ($null -ne $releaseDay -and ($releaseDay.Year -lt 1980 -or $releaseDay.Year -gt 2107)) {
    Write-Err "RDCU_DRIVERVER_DATE is outside the ZIP date range (1980 through 2107)"
    exit 1
}
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($ReleaseZip -or $CheckReleaseZip) {
    function Invoke-ReleaseZipMode {
        if ($ZipOut -eq "" -or $ReleaseDate -eq "") { Write-Err "-ReleaseZip and -CheckReleaseZip need -ZipOut and -ReleaseDate"; return 1 }
        $day = [datetime]::MinValue
        if (-not [datetime]::TryParseExact($ReleaseDate, "yyyy-MM-dd", [Globalization.CultureInfo]::InvariantCulture,
                [Globalization.DateTimeStyles]::None, [ref]$day)) {
            Write-Err "-ReleaseDate $ReleaseDate is not yyyy-MM-dd"; return 1
        }
        if ($day.Year -lt 1980 -or $day.Year -gt 2107) { Write-Err "-ReleaseDate is outside the ZIP date range (1980 through 2107)"; return 1 }
        $ver = $Version
        if ($ver -eq "") { try { $ver = Get-WindowsVersion $Root } catch { Write-Err "$_"; return 1 } }
        if ($ver -notmatch '^[0-9]+(\.[0-9]+){3}$') { Write-Err "-Version $ver has not four numeric components"; return 1 }
        # The content checks read the source header's version, so the archive's
        # name must be that version's.
        try { $headerVersion = Get-WindowsVersion $Root } catch { Write-Err "$_"; return 1 }
        if ($ver -cne $headerVersion) { Write-Err "-Version $ver differs from the source header's $headerVersion"; return 1 }
        $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
        $zipDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($ZipOut)
        $catalogArgs = @()
        if ($AllowUnsigned) { $catalogArgs += "--allow-unsigned" }
        $name = "rdc-usb-windows-$ver.zip"
        function Confirm-ReleaseZip([string]$downloadDir, [switch]$Candidate) {
            $zipFile = Join-Path $downloadDir $name
            if (-not (Test-Path -LiteralPath $zipFile -PathType Leaf)) { Write-Err "${name}: the release zip is missing from $downloadDir"; return 1 }
            # The sidecar is one "<sha256, lower case>  <name>" line.
            $sidecar = "$zipFile.sha256"
            $zipHash = (Get-FileHash -LiteralPath $zipFile -Algorithm SHA256).Hash.ToLowerInvariant()
            if (-not (Test-Path -LiteralPath $sidecar -PathType Leaf) -or
                [IO.File]::ReadAllText($sidecar) -cne "$zipHash  $name`r`n") {
                Write-Err "${name}: $name.sha256 is missing or does not hold the zip's SHA-256"; return 1
            }
            # From 0.1.9.0 the root carries SETTINGS.TXT and leaves otherpkgs.txt out.
            if ([version]$ver -ge [version]"0.1.9.0") {
                Add-Type -AssemblyName System.IO.Compression.FileSystem
                $zr = [IO.Compression.ZipFile]::OpenRead($zipFile)
                try {
                    $members = $zr.Entries | ForEach-Object { $_.FullName }
                } finally {
                    $zr.Dispose()
                }
                if ($members -icontains "otherpkgs.txt") {
                    Write-Err "${name}: otherpkgs.txt is at the root; the release zip leaves it out from 0.1.9.0"; return 1
                }
                if ($members -inotcontains "SETTINGS.TXT") {
                    Write-Err "${name}: SETTINGS.TXT is not at the root"; return 1
                }
            }
            $temp = Join-Path ([IO.Path]::GetTempPath()) ("rdcu-zipcheck-" + [guid]::NewGuid().ToString("N"))
            $verifyArgs = @($catalogArgs)
            if ($Candidate) { $verifyArgs += "--candidate" }
            try {
                & $python -I -B (Join-Path $PSScriptRoot "verify-downloads.py") $downloadDir $temp --version $ver --release-scope $ReleaseScope --root $Root @verifyArgs | Out-Host
                if ($LASTEXITCODE -ne 0) { Write-Err "${name}: the release zip failed its inventory and hash check"; return 1 }
                $base = Join-Path $temp "base"
                & (Join-Path $PSScriptRoot "check-version.ps1") -ReleaseFiles -Root $Root -DownloadReadme (Join-Path $base "readme.txt") `
                    -DownloadRoot $base -ReleaseDate $ReleaseDate | Out-Host
                if ($LASTEXITCODE -ne 0) { Write-Err "${name}: the release readme or programs fail the version and date check"; return 1 }
                if ($ReleaseZip -and [version]$ver -lt [version]"0.1.9.0" -and
                    -not (Test-Path -LiteralPath (Join-Path $base "otherpkgs.txt") -PathType Leaf)) {
                    Write-Err "${name}: otherpkgs.txt is not at the root"; return 1
                }
                if ($ReleaseZip -and [version]$ver -ge [version]"0.1.5.0" -and
                    -not (Test-Path -LiteralPath (Join-Path $base "INTEGRATE.TXT") -PathType Leaf)) {
                    Write-Err "${name}: INTEGRATE.TXT is not at the root"; return 1
                }
            } finally {
                if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Recurse -Force }
            }
            return 0
        }

        if ($ReleaseZip) {
            if ($Payload -eq "" -or $Readme -eq "") { Write-Err "-ReleaseZip needs -Payload and -Readme"; return 1 }
            if (-not (Test-Path -LiteralPath $Payload -PathType Container)) { Write-Err "-Payload $Payload is not a folder"; return 1 }
            if (-not (Test-Path -LiteralPath $Readme -PathType Leaf)) { Write-Err "-Readme $Readme is missing"; return 1 }
            if ([version]$ver -lt [version]"0.1.9.0" -and
                -not (Test-Path -LiteralPath (Join-Path $Root "docs/using/otherpkgs.txt") -PathType Leaf)) {
                Write-Err "docs/using/otherpkgs.txt is missing from the source tree"; return 1
            }
            if ([version]$ver -ge [version]"0.1.5.0" -and
                -not (Test-Path -LiteralPath (Join-Path $Root "docs/using/integrate.txt") -PathType Leaf)) {
                Write-Err "docs/using/integrate.txt is missing from the source tree"; return 1
            }
            if ([version]$ver -ge [version]"0.1.9.0" -and
                -not (Test-Path -LiteralPath (Join-Path $Root "docs/using/settings-download.txt") -PathType Leaf)) {
                Write-Err "docs/using/settings-download.txt is missing from the source tree"; return 1
            }
            if (Test-Path -LiteralPath $zipDir) { Write-Err "-ZipOut $zipDir exists; give a new folder"; return 1 }

            # Keep a rejected download out of -ZipOut, including when the
            # independent download or version check fails after packing.
            $stage = Join-Path (Split-Path -Parent $zipDir) (".repack-" + [guid]::NewGuid().ToString("N"))
            New-Item -ItemType Directory -Path $stage | Out-Null
            try {
                $downloadDir = Join-Path $stage "downloads"
                & $python -I -B (Join-Path $PSScriptRoot "repack-release.py") pack --base (Resolve-Path -LiteralPath $Payload).Path `
                    --readme (Resolve-Path -LiteralPath $Readme).Path --root $Root --out $downloadDir --version $ver --date $ReleaseDate `
                    --release-scope $ReleaseScope @catalogArgs | Out-Host
                if ($LASTEXITCODE -ne 0) { Write-Err "the release zip could not be made"; return 1 }
                if ((Confirm-ReleaseZip $downloadDir -Candidate) -ne 0) { return 1 }
                [IO.Directory]::Move($downloadDir, $zipDir)
            } finally {
                Remove-Item -LiteralPath $stage -Recurse -Force
            }
        } elseif ((Confirm-ReleaseZip $zipDir) -ne 0) {
            return 1
        }
        Write-Ok "${name}: the zip, its SHA256.TXT, readme $ver released $ReleaseDate checked"
        return 0
    }
    exit (Invoke-ReleaseZipMode)
}
if (-not $CheckDownloads) {
    foreach ($fl in $Flavour) {
        foreach ($name in @("rdcu-$fl.zip", "rdcu-$fl-partial.zip")) {
            $stale = Join-Path $Root "out\dl\$name"
            if (Test-Path -LiteralPath $stale -PathType Leaf) { Remove-Item -LiteralPath $stale -Force }
        }
    }
}

if (Test-Path -LiteralPath (Join-Path $Root 'src/installer/rdcu_inst_core.c') -PathType Leaf) {
    try {
        Assert-9xOfferNames $Root
    } catch {
        Write-Err "$_"
        exit 1
    }
}

# Each family: the architecture its images come from, and each file as
# <name in the package> = <source>, the source "out:<file>" (the build's
# folder of that architecture and flavour), "ehci:<file>" (out\ehci\x86\
# <flavour>, scripts\build-ehci.ps1's output: the EHCI driver is x86 alone
# and goes to the 98-me and nt-x86 folders only, design record 0015,
# section 7.1; nothing of it is on the F6 floppy, roadmap question 172) or
# "src:<file>" (src\wdm). Stage both OEM files for developer kits;
# repack-release.py applies the release version's inventory at -ReleaseZip.
$families = [ordered]@{
    "98-me"  = @{ Arch = "x86";   Files = [ordered]@{ "rdcuxhci.inf" = "out:rdcuxhci.inf"; "rdcuxhci.sys" = "out:rdcuxhci.sys"; "rdcuehci.inf" = "ehci:rdcuehci.inf"; "rdcuehci.sys" = "ehci:rdcuehci.sys" } }
    "nt-x86" = @{ Arch = "x86";   Files = [ordered]@{ "txtsetup.oem" = "src:txtsetup.oem"; "rdcuxhci.inf" = "out:rdcuxhci.inf"; "rdcuxhci.sys" = "out:rdcuxhci.sys"; "rdcuhlpr.sys" = "out:rdcuhlpr.sys"; "rdcuehci.inf" = "ehci:rdcuehci.inf"; "rdcuehci.sys" = "ehci:rdcuehci.sys" } }
    "nt-x64" = @{ Arch = "amd64"; Files = [ordered]@{ "txtsetup.oem" = "src:txtsetup-amd64.oem"; "rdcuxhci.inf" = "out:rdcuxhci.inf"; "rdcuxhci.sys" = "out:rdcuxhci.sys" } }
}

$firstEditionInf = "98-me/fe/rdcuxhci.inf"

function Get-FirstEditionInf([string]$Text) {
    # Match complete CRLF lines and require every edit to apply exactly as
    # expected. Leave all other bytes of the stamped x86 INF in place.
    $edits = @(
        @{ Before = @('; The OS supplies usbd.sys - the class drivers above the HCD''s device PDOs',
                       '; import its helper exports - and usbui.dll, the property-page provider,',
                       '; through LayoutFile exactly as for the miniport. usbport.sys and usbhub.sys');
           After = @('; The OS supplies usbd.sys through LayoutFile exactly as for the miniport.',
                     '; The class drivers above the HCD''s device PDOs import its helper exports.',
                     '; usbport.sys and usbhub.sys') },
        @{ Before = @('Xhci.CopyUI=11') },
        @{ Before = @('[Xhci.CopyUI]', 'usbui.dll,,,16') },
        @{ Before = @('CopyFiles=Xhci.CopyFiles,Xhci.CopyOS,Xhci.CopyUI');
           After = @('CopyFiles=Xhci.CopyFiles,Xhci.CopyOS'); Count = 2 },
        @{ Before = @('CopyFiles=Xhci.CopyFiles,Xhci.CopyOS,Xhci.CopyUI,XhciHlpr.CopyFiles');
           After = @('CopyFiles=Xhci.CopyFiles,Xhci.CopyOS,XhciHlpr.CopyFiles'); Count = 2 },
        @{ Before = @('CopyFiles=Inf.CopyFiles,Xhci.CopyFiles,Xhci.CopyOS,Xhci.CopyUI');
           After = @('CopyFiles=Inf.CopyFiles,Xhci.CopyFiles,Xhci.CopyOS') },
        @{ Before = @('HKR,,EnumPropPages32,,"usbui.dll,USBControllerPropPageProvider"') },
        @{ Before = @('HKR,,EnumPropPages32,,"usbui.dll,USBHubPropPageProvider"') },
        @{ Before = @('; This section keeps usbui.dll (Xhci.CopyUI), which the 64-bit file''s NT 5.2',
                       '; section dropped in 3.4.0.0 because the driver store of Vista to 10 reads',
                       '; that section too and Windows PE has no usbui.dll. Here the NT 5.x path is',
                       '; the undecorated models section, which the driver store leaves out when');
           After = @('; The NT 5.x path is the undecorated models section, which the driver',
                     '; store leaves out when') }
    )
    foreach ($edit in $edits) {
        $pattern = '(?m)^' + [regex]::Escape(($edit.Before -join "`r`n") + "`r`n")
        $count = if ($edit.ContainsKey('Count')) { $edit['Count'] } else { 1 }
        if ([regex]::Matches($Text, $pattern).Count -ne $count) {
            throw "${firstEditionInf}: expected $count occurrence(s) of '$($edit.Before -join ' / ')'"
        }
        $replacement = if ($edit.ContainsKey('After')) { ($edit.After -join "`r`n") + "`r`n" } else { '' }
        $Text = [regex]::Replace($Text, $pattern, $replacement)
    }
    if ($Text -match 'usbui\.dll|Xhci\.CopyUI') {
        throw "${firstEditionInf}: unexpected usbui.dll or Xhci.CopyUI reference"
    }
    return $Text
}

# The files of rdc-usb-function-drivers, by its path at the pinned commit (the
# only place a path of that repository is named): Name is the file's name in
# the package, Families the folders of design record 0012, section 11.3,
# that take it, Set its set by that repository's record 0011. The INF-only
# packages bind drivers Windows has (or a storage pack has put on Windows
# 98) and carry no binary; record 0011 places the seven of src/class/inf in
# the class set. rdcucdcm.inf, the Windows 2000 whole-device ids of
# rdcucdc.inf's composite boards that that repository's task 0.11 split out
# (roadmap question 195), is of the manufacturer set: carried in nt-x86\
# alone, since its boards are offered on Windows 2000 x86 alone, and not
# copied by the installer (question 1827).
$classFiles = @(
    @{ Kind = "floppy"; Source = "src/class/inf/rdcuflp9.inf"; Name = "rdcuflp9.inf"; Families = @("98-me");            Set = "class" }
    @{ Kind = "floppy"; Source = "src/class/inf/rdcuflpm.inf"; Name = "rdcuflpm.inf"; Families = @("98-me");            Set = "class" }
    @{ Kind = "printer"; Source = "src/class/inf/rdcuprnm.inf"; Name = "rdcuprnm.inf"; Families = @("98-me");            Set = "class" }
    @{ Kind = "ptp"; Source = "src/class/inf/rdcuptpm.inf"; Name = "rdcuptpm.inf"; Families = @("98-me");            Set = "class" }
    @{ Source = "src/class/inf/rdcuflpn.inf"; Name = "rdcuflpn.inf"; Families = @("nt-x86", "nt-x64"); Set = "basic" }
    @{ Kind = "cdc"; Source = "src/class/inf/rdcucdc.inf";  Name = "rdcucdc.inf";  Families = @("nt-x86", "nt-x64"); Set = "class" }
    @{ Kind = "network"; Source = "src/class/inf/rdcurnds.inf"; Name = "rdcurnds.inf"; Families = @("nt-x86", "nt-x64"); Set = "class" }
    @{ Kind = "cdc"; Source = "src/manufacturer/inf/rdcucdcm.inf"; Name = "rdcucdcm.inf"; Families = @("nt-x86"); Set = "manufacturer" }
    @{ Kind = "storage"; Source = "src/manufacturer/inf/rdcurtsm.inf"; Name = "rdcurtsm.inf"; Families = @("98-me"); Set = "manufacturer" }
)

# UAS files follow the installer's build declaration (record 0002,
# section 9.1). The 98/ME bridge serves the UAS driver (record 0063,
# section 7), so it follows the same declaration. These files are in the
# basic set (maintainers, design record 0144). They go to the family
# folders beside rdcuxhci.inf, as the Bulk-Only set does in 98-me\
# (design record 0072, section 2.2; maintainers: the UAS driver placed
# together with the HCD folders), with no USBDRV\uas\ folder; the amd64
# catalog of the pinned release goes to nt-x64\ with them. The installer's
# table keeps USBDRV\uas\<family>\ as the install folder's names for them
# (inst_pkg_src_rel; Get-PkgTable reads the table so).
$uasFiles = @(
    @{ Uas = $true; Name = "rdcuas.sys";   Families = @("98-me", "nt-x86"); Sub = ""; Set = "basic" }
    @{ Uas = $true; Name = "rdcuas.sys";   Families = @("nt-x64"); Sub = "amd64"; Set = "basic" }
    @{ Uas = $true; Name = "rdcuas.inf";   Families = @("98-me", "nt-x86", "nt-x64"); Sub = ""; Set = "basic" }
    @{ Uas = $true; Name = "rdcuasio.pdr"; Families = @("98-me"); Sub = ""; Set = "basic" }
    @{ Uas = $true; Name = "rdcuasio.inf"; Families = @("98-me"); Sub = ""; Set = "basic" }
)
$uasCatalogRel = "nt-x64/rdcuas.cat"

# The test set's files (design record 0012, section 11.10), of set "test" of
# that repository's record 0015, from scripts\build-class.ps1's output,
# out\class\<driver>: each goes to USBDRV\test\<driver>\<family>\ of the package
# and to no family folder, and is held to the checks of section 11.4.
$testFiles = @(
    @{ Kind = "test\uac1"; Driver = "uac1"; Name = "rdcuuac1.inf"; Family = "98-me" }
    @{ Kind = "test\uac1"; Driver = "uac1"; Name = "rdcuuac1.sys"; Family = "98-me" }
    @{ Kind = "test\uac1"; Driver = "uac1"; Name = "README.TXT";   Family = "98-me" }
)

$videoFiles = @(
    @{ Kind = "video"; Name = "rdcuvdu.inf"; Families = @("98-me", "nt-x86") }
    @{ Kind = "video"; Name = "rdcuvdu.sys"; Families = @("98-me", "nt-x86") }
    @{ Kind = "video"; Name = "rdcucam.exe"; Families = @("98-me", "nt-x86"); Viewer = $true }
)
$storageExtra = @{ Kind = "storage"; Name = "rdcumsc.sys"; Families = @("98-me"); Driver = "msc"; Sub = "" }

function Get-OfferDir([string]$Kind, [string]$Family) {
    return "USBDRV\$Kind\$Family"
}

# The connection manager's parts (design record 0017, section 7.2): each part
# is carried when the file of src\ named by $cmParts is in the tree, as the
# build builds it then. Each row of $cmFiles: its name in the family's cm\
# folder, its source ("cm:" out\wdm\<arch>\<flavour>\cm\, "out:"
# out\wdm\<arch>\<flavour>\, "pfw:" out\wdm\x86\<flavour>\pfw\, "vxd:"
# out\vxd\x86\ for release and out\vxd\x86\qemu\ for qemu) and its part.
$cmParts = [ordered]@{
    "cm"     = "src\wdm\cm\sources"
    "pfwvxd" = "src\vxd\pfw\rdcu_pfw.c"
    "pfwsys" = "src\wdm\pfw\sources"
}
$cmFiles = [ordered]@{
    "98-me"  = @(
        @{ Name = "rdcucm.inf";   From = "cm:rdcucm.inf";   Part = "cm" }
        @{ Name = "rdcucm.sys";   From = "cm:rdcucm.sys";   Part = "cm" }
        @{ Name = "RDCUPFW.VXD";  From = "vxd:RDCUPFW.VXD"; Part = "pfwvxd" }
    )
    "nt-x86" = @(
        @{ Name = "rdcucm.inf";   From = "cm:rdcucm.inf";   Part = "cm" }
        @{ Name = "rdcucm.sys";   From = "cm:rdcucm.sys";   Part = "cm" }
        @{ Name = "rdcucmf.inx";  From = "cm:rdcucmf.inf";  Part = "cm" }
        @{ Name = "rdcuhlpr.sys"; From = "out:rdcuhlpr.sys"; Part = "cm" }
        @{ Name = "RDCUPFW.SYS";  From = "pfw:rdcupfw.sys"; Part = "pfwsys" }
    )
    "nt-x64" = @(
        @{ Name = "rdcucm.inf";   From = "cm:rdcucm.inf";   Part = "cm" }
        @{ Name = "rdcucm.sys";   From = "cm:rdcucm.sys";   Part = "cm" }
        @{ Name = "rdcucmf.inx";  From = "cm:rdcucmf.inf";  Part = "cm" }
    )
}
$cmCarried = @{}
foreach ($p in $cmParts.Keys) { $cmCarried[$p] = (Test-Path -LiteralPath (Join-Path $Root $cmParts[$p]) -PathType Leaf) }
# Thunderbolt networking's cm\tbnet\ (design record 0032, section 7.2): each
# family's files, from out\wdm\<arch>\<flavour>\net\, carried when
# src\wdm\net\ndis5\sources is in the tree. $netNotRead: a file the folder's
# INF names in a section the family's systems never read (98 SE and ME read
# the undecorated models alone, and the NTx86.6.2 section names rdcunet6.sys).
$netCarried = Test-Path -LiteralPath (Join-Path $Root "src\wdm\net\ndis5\sources") -PathType Leaf
$netFiles = [ordered]@{
    "98-me"  = @("rdcunet.inf", "rdcunet.sys")
    "nt-x86" = @("rdcunet.inf", "rdcunet.sys", "rdcunet6.sys")
    "nt-x64" = @("rdcunet.inf", "rdcunet.sys", "rdcunet6.sys")
}
$netNotRead = @{ "98-me" = @("rdcunet6.sys") }
# The older systems' folders, 95\ and nt3-4\ (design record 0053, section 11;
# maintainers: "95\ and nt3-4\ (Recommended)"), built flat in a staging folder
# and placed by the installer's table. The NT 3.1 OEMSETUP.INF has a
# subfolder in both places to keep the two OEMSETUP.INFs distinct. Each
# row has its staging name and its source, "inf:" an INF of src\ with this
# flavour's DriverVer date written in, "out:" out\wdm\x86\<flavour>\,
# "ehci:" out\ehci\x86\<flavour>\, "cm:" out\wdm\x86\<flavour>\cm\, "usbd:"
# out\usbd\x86\, and "pages:" out\pages\win16\. A row with a Part is
# carried when that part's source is in the tree, as the build builds it then.
# The source INF marks each native pair as carried. The native builds
# publish the three images separately from the 98-me and NT 5+ builds.
$olderNet = @(
    @{ Part = "net95"; Folder = "95\cm\tbnet"; Inf = "rdcun95.inf"; SourceInf = "rdcunet95.inf"; LocalInf = "rdcun95.inf"; Image = "rdcun95.sys" }
    @{ Part = "netnt"; Folder = "nt3-4\cm\tbnet"; Inf = "oemsetup.inf"; SourceInf = "oemsetup.inf"; LocalInf = "oemsetup.inf"; Image = "rdcunet.sys" }
    @{ Part = "net31"; Folder = "nt3-4\cm\tbnet\nt31"; Inf = "oemsetup.inf"; SourceInf = "oemsetup31.inf"; LocalInf = "nt31\oemsetup.inf"; Image = "rdcun31.sys" }
)
$wwFiles = @(
    @{ Name = "rdcuxhcw.inf"; From = "inf:src\wdm\rdcuxhcw.inf" }
    @{ Name = "rdcuxhci.sys"; From = "out:rdcuxhci.sys" }
    @{ Name = "rdcuehcw.inf"; From = "inf:src\wdm\ehci\rdcuehcw.inf" }
    @{ Name = "rdcuehci.sys"; From = "ehci:rdcuehci.sys" }
    @{ Name = "rdcupg.dll"; From = "pages:rdcupg.dll" }
    @{ Name = "RDCUPFW.VXD"; From = "vxd:RDCUPFW.VXD"; Part = "pfwvxd" }
    @{ Name = "rdcucmw.inf";  From = "inf:src\wdm\cm\rdcucmw.inf"; Part = "cm" }
    @{ Name = "rdcucm.sys";   From = "cm:rdcucm.sys"; Part = "cm" }
    # The tunnel ports' filter for HOSTCTL on NT 3.1 to 4.0, under a name
    # Windows 95's setup never reads (design record 0066, section 5.7).
    @{ Name = "rdcucmf.inx";  From = "cm:rdcucmf.inf"; Part = "cm" }
    @{ Name = "rdcuusbd.sys"; From = "usbd:rdcuusbd.sys"; Part = "usbd" }
)
# The installer's table, read once for the places of these files (Get-OlderPlaces).
$script:olderTableRead = $false
$script:olderTable = $null
$script:olderTableError = $null
$wwCarried = @{ "pfwvxd" = $cmCarried["pfwvxd"]; "cm" = $cmCarried["cm"]; "usbd" = (Test-Path -LiteralPath (Join-Path $Root "src\wdm\usbd\rdcu_usbd.c") -PathType Leaf) }
foreach ($net in $olderNet) {
    $inf = "src\wdm\net\ndisn\$($net.SourceInf)"
    if ($net.Part -eq "net95" -and (Test-Path -LiteralPath (Join-Path $Root "src\wdm\net\ndisn\rdcun95.inf") -PathType Leaf)) {
        $inf = "src\wdm\net\ndisn\rdcun95.inf"
    }
    $wwCarried[$net.Part] = Test-Path -LiteralPath (Join-Path $Root $inf) -PathType Leaf
    $wwFiles += @{ Name = $net.LocalInf; From = "netinf:$inf"; Part = $net.Part }
    $wwFiles += @{ Name = $net.Image; From = "net:$($net.Image)"; Part = $net.Part }
}
# The import lists held to rdc-winwdm's answers (scripts\imports\
# systems-winwdm.list, design record 0053, section 5): each image of this
# repository in 95\ and nt3-4\ must have its list there.
$wwListed = @()
$wwList = Join-Path $Root "scripts\imports\systems-winwdm.list"
if (Test-Path -LiteralPath $wwList -PathType Leaf) {
    foreach ($l in [System.IO.File]::ReadAllLines($wwList)) {
        $t = $l.Trim()
        if ($t -eq "" -or $t.StartsWith("#")) { continue }
        $wwListed += (($t -split '\s+')[0]).ToLowerInvariant()
    }
}
# A file of nt-x86\cm\ that has no row of its own in instPkgFiles: the
# helper, whose row is nt-x86\'s (question 1181), held to its bytes there.
$cmSecondPlace = @{ "nt-x86" = @{ "rdcuhlpr.sys" = "rdcuhlpr.sys" } }
# Setup finds the Tree under the package root in both scopes.
$treeCarried = Test-Path -LiteralPath (Join-Path $Root "src\tree\rdcutree.c") -PathType Leaf
$treeFiles = [ordered]@{
    "tools/rdcutree/RDCUTR32.EXE" = "out\tree\x86\RDCUTR32.EXE"
    "tools/rdcutree/RDCUTR64.EXE" = "out\tree\amd64\RDCUTR64.EXE"
    "tools/rdcutree/README.TXT"   = "src\tree\README.TXT"
}
if ($ReleaseScope -ne "98-up") {
    $treeFiles["tools/rdcutree/RDCUTR31.EXE"] = "out\tree\x86\RDCUTR31.EXE"
}
# The mark service (design record 0017, section 3.6): carried when its
# source is in the tree; the images are the same in each flavour.
$markCarried = Test-Path -LiteralPath (Join-Path $Root "src\wdm\mark\rdcumark.c") -PathType Leaf
$markFiles = [ordered]@{
    "RDCUMARK.EXE" = (Join-Path $Root "out\wdm\mark\x86\RDCUMARK.EXE")
    "RDCUMK64.EXE" = (Join-Path $Root "out\wdm\mark\amd64\RDCUMK64.EXE")
    "README.TXT"   = (Join-Path $Root "src\wdm\mark\README.TXT")
}
# RDCUQUAL (roadmap task 13.6), from the core's checkout, and its field
# guide, which must be there first (rdc-usb-core's question 54).
$CoreDir = Resolve-CoreRoot $Root $CoreDir
$qualGuideRel = "rdcuqual\hardware-testing.md"
$qualExeRel = "out\rdcuqual-build\rdcuqual\rdcuqual.exe"
$qualBatRel = "rdcuqual/QUALREP.BAT"

# The bytes of one file of a commit of a repository, or $null when git cannot
# give them. Read from the commit, not from a working tree.
function Get-CommitFileBytes([string]$Repo, [string]$Commit, [string]$RelPath) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = "git"
    # The repository is the working directory, not a quoted -C argument: a
    # trailing backslash in it would escape the closing quote.
    # Resolved first: a relative path is read against PowerShell's location,
    # which the process's own directory need not follow.
    $psi.WorkingDirectory = (Resolve-Path -LiteralPath $Repo).ProviderPath
    $psi.Arguments = "show ${Commit}:$RelPath"
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.UseShellExecute = $false
    try {
        $proc = [System.Diagnostics.Process]::Start($psi)
        $ms = New-Object System.IO.MemoryStream
        $errTask = $proc.StandardError.ReadToEndAsync()
        $proc.StandardOutput.BaseStream.CopyTo($ms)
        $proc.WaitForExit()
        [void]$errTask.Result
        if ($proc.ExitCode -ne 0) { return $null }
        return ,$ms.ToArray()
    } catch { return $null }
}

# Every LF becomes CR LF, so a batch file held with LF reaches DOS as DOS text.
function ConvertTo-CrlfBytes([byte[]]$Bytes) {
    $out = New-Object System.IO.MemoryStream
    for ($i = 0; $i -lt $Bytes.Length; $i++) {
        if ($Bytes[$i] -eq 10 -and ($i -eq 0 -or $Bytes[$i - 1] -ne 13)) { $out.WriteByte(13) }
        $out.WriteByte($Bytes[$i])
    }
    return ,$out.ToArray()
}

$failed = 0
function Fail([string]$Message) { Write-Err $Message; $script:failed++ }

function Copy-PackageFile {
    # One file into the package, compared after the copy; $false (and a
    # fault) when its source is not there or the copy differs.
    param([string]$Source, [string]$To, [string]$Label, [string]$Hint)
    if (-not (Test-Path -LiteralPath $Source -PathType Leaf)) { Fail "${Label}: its source $Source is not there ($Hint)"; return $false }
    Copy-Item -LiteralPath $Source -Destination $To
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $Source).Hash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $To).Hash) {
        Fail "${Label}: the copy differs from $Source"
        return $false
    }
    return $true
}

function ConvertTo-DownloadRel([string]$Rel) {
    # Where a path of the installer's table is in the download, as the
    # installer reads it (inst_pkg_src_rel, src\installer\rdcu_inst_core.c,
    # which gives <family>\<file> from the package root): a
    # USBDRV\uas\<family>\<file> path becomes <file>, relative to the family
    # folder as the table's other family paths are (design record 0072,
    # section 2.2).
    if ($Rel -match '^USBDRV\\uas\\[^\\]+\\(.+)$') { return $Matches[1] }
    return $Rel
}

function Get-PkgTable {
    # instPkgFiles of src\installer\rdcu_inst_core.c, read from the source:
    # each row as @{ Local; Fam = @(<98-me>, <nt-x86>, <nt-x64>, <95>, <nt3-4>) },
    # a family's path $null where the row says NULL or, for 95\ and nt3-4\ (design
    # record 0057, section 6; question 1263), gives no fourth or fifth path. $null
    # when the tree has no installer source; a table it cannot read whole is
    # a fault (throws).
    $src = Join-Path $Root "src\installer\rdcu_inst_core.c"
    if (-not (Test-Path -LiteralPath $src -PathType Leaf)) { return $null }
    $text = [System.IO.File]::ReadAllText($src)
    $m = [regex]::Match($text, 'const\s+INST_PKG_FILE\s+instPkgFiles\s*\[\s*\]\s*=\s*\{(.*?)\n\};', [System.Text.RegularExpressions.RegexOptions]::Singleline)
    if (-not $m.Success) { throw "src\installer\rdcu_inst_core.c: no table instPkgFiles found" }
    $body = [regex]::Replace($m.Groups[1].Value, '/\*.*?\*/', ' ', [System.Text.RegularExpressions.RegexOptions]::Singleline)
    $str = '(NULL|"(?:[^"\\]|\\.)*")'
    $rowRe = '\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*\{\s*' + $str + '\s*,\s*' + $str + '\s*,\s*' + $str + '(?:\s*,\s*' + $str + ')?(?:\s*,\s*' + $str + ')?\s*\}\s*\}'
    $rows = @()
    foreach ($r in [regex]::Matches($body, $rowRe)) {
        $fam = @()
        foreach ($g in 2..6) {
            $v = $r.Groups[$g].Value
            $fam += $(if ($v -eq "NULL" -or $v -eq "") { $null } else { ConvertTo-DownloadRel ($v.Substring(1, $v.Length - 2).Replace('\\', '\')) })
        }
        foreach ($p in (@($r.Groups[1].Value) + $fam)) {
            if ($p -and (Test-BootOnlyName $p)) { throw "instPkgFiles holds boot-only path $p" }
        }
        $rows += @{ Local = $r.Groups[1].Value.Replace('\\', '\'); Fam = $fam }
    }
    $rest = [regex]::Replace($body, $rowRe, '')
    if ($rest -notmatch '^[\s,]*$') { throw "src\installer\rdcu_inst_core.c: instPkgFiles holds text that is not a row of three family paths and an optional fourth and fifth (95 and nt3-4): $($rest.Trim())" }
    if ($rows.Count -eq 0) { throw "src\installer\rdcu_inst_core.c: instPkgFiles holds no row" }
    return $rows
}

function Get-OlderFamily {
    # The older systems' folder a package path of 95\ or nt3-4\ is for: its
    # first part, or for USBDRV\<class>\95\... the folder's name.
    param([string]$Rel)
    if ($Rel -like 'USBDRV\*') { return (Split-Path -Leaf (Split-Path -Parent $Rel)) }
    return $Rel.Split('\')[0]
}

function Get-OlderPlaces {
    # Where the package puts the file $Name for Windows 95 and NT 3.1 to 4.0:
    # the installer's table's fourth path (95\) and fifth (nt3-4\), a class
    # file's USBDRV path from the package root, as package-relative paths. A
    # tree without the installer's source puts each file in the folder of the
    # systems that read it. rdcupg.dll is read from the INF, not by the table.
    param([string]$Name)
    if (-not $script:olderTableRead) {
        $script:olderTableRead = $true
        $script:olderTable = $null
        $script:olderTableError = $null
        try { $script:olderTable = Get-PkgTable } catch { $script:olderTableError = "$_" }
    }
    $places = @()
    if ($null -ne $script:olderTable) {
        foreach ($row in $script:olderTable) {
            if ($row.Local -ine $Name) { continue }
            foreach ($i in 3, 4) {
                $p = $row.Fam[$i]
                if ($null -eq $p) { continue }
                $places += $(if ($p -like 'USBDRV\*') { $p } else { $(if ($i -eq 3) { "95" } else { "nt3-4" }) + "\" + $p })
            }
        }
        if ($Name -ieq "rdcupg.dll") { $places += "95\rdcupg.dll" }
        return $places
    }
    if ($null -ne $script:olderTableError) { return @() }
    if ($Name -ieq "rdcusrpd.vxd") { return @("USBDRV\serial\95\$Name") }
    $only95 = @("rdcupg.dll", "RDCUPFW.VXD", "rdcumsiw.inf", "rdcumsio.pdr", "rdcuau95.inf", "rdcumd95.inf")
    $onlyNt = @("rdcuauwn.inf", "rdcumdwn.inf")
    # The HID pair and its stand-in are in USBDRV\hid\.
    $hidNames = @("rdcuhdu.inf", "rdcuhdu.sys", "hidclass.sys")
    $cmNames = @("rdcucmw.inf", "rdcucm.sys")
    if ($hidNames -contains $Name) { return @("USBDRV\hid\95\$Name", "USBDRV\hid\nt3-4\$Name") }
    if ($cmNames -contains $Name) { return @("95\cm\$Name", "nt3-4\cm\$Name") }
    if ($Name -ieq "rdcucmf.inx") { return @("nt3-4\cm\$Name") }
    foreach ($net in $olderNet) {
        if ($Name -eq $net.LocalInf) { return @("$($net.Folder)\$($net.Inf)") }
        if ($Name -eq $net.Image) { return @("$($net.Folder)\$Name") }
    }
    if ($only95 -contains $Name) { return @("95\$Name") }
    if ($onlyNt -contains $Name) { return @("nt3-4\$Name") }
    return @("95\$Name", "nt3-4\$Name")
}

function Get-OlderLabel {
    # What the faults about an older systems' file call it: its first place.
    param([string]$Name)
    $p = @(Get-OlderPlaces $Name)
    if ($p.Count -gt 0) { return $p[0] }
    return "95\$Name"
}

function Get-InfCatalogFile {
    # The catalog one INF or .inx names for the architecture, by the
    # precedence Get-InfCatalogs reads; $null where it names none (a key
    # decorated for another architecture names nothing here).
    param([string]$File, [string]$Arch)
    $keys = if ($Arch -eq "amd64") { @("CatalogFile.NTamd64", "CatalogFile.NT", "CatalogFile") } else { @("CatalogFile.NTx86", "CatalogFile.NT", "CatalogFile") }
    $found = @{}
    foreach ($l in (Get-IniSection ([System.IO.File]::ReadAllLines($File)) "Version")) {
        if ($l -match '^(CatalogFile(\.[A-Za-z0-9]+)?)\s*=\s*(.+)$') { $found[$Matches[1].ToLowerInvariant()] = (Get-IniValue $Matches[3]) }
    }
    foreach ($k in $keys) {
        if ($found.ContainsKey($k.ToLowerInvariant()) -and $found[$k.ToLowerInvariant()] -ne "") { return $found[$k.ToLowerInvariant()] }
    }
    return $null
}

function Get-InfCatalogs {
    # The catalog each INF and .inx file of a folder names for the folder's
    # architecture, by the precedence scripts\sign-test.ps1 reads for amd64
    # (CatalogFile.NTamd64, else CatalogFile.NT, else CatalogFile) and Windows'
    # own for x86 (CatalogFile.NTx86, else .NT, else the bare key): a key
    # decorated for another architecture names nothing here.
    param([string]$Dir, [string]$Arch)
    $cats = @()
    foreach ($inf in @(Get-ChildItem -LiteralPath $Dir -File | Where-Object { $_.Extension -in @(".inf", ".inx") })) {
        $c = Get-InfCatalogFile $inf.FullName $Arch
        if ($null -ne $c) { $cats += $c }
    }
    return @($cats | Sort-Object -Unique)
}

if ($Release -and $ClassCommit -ne "") { Write-Err "A release cannot override the class pin"; exit 1 }
try {
    $classPin = Get-ClassCommit $Root
    if ($Release) { Assert-ClassReleasePin $classPin }
    $classReleaseFiles = Get-ClassReleaseFiles $classPin
} catch {
    Write-Err $_.Exception.Message
    exit 1
}

# These Have Disk sets are supplied only by the flat function-driver release.
function Get-ClassReleaseOffers([hashtable]$Files) {
    foreach ($rel in ($Files.Keys | Sort-Object)) {
        if ($rel -cmatch '^USBDRV/(audio|gamepad|midi|printer|serial)/(98-me|nt-x86|nt-x64)/([^/]+)$') {
            if ($Matches[3] -eq "rdcuprnm.inf") { continue }
            @{ Kind = $Matches[1]; Families = @($Matches[2]); Name = $Matches[3]
               Source = "releases/$($Files[$rel].Source)"; Set = "release" }
        }
    }
}

function Get-ClassSerialPaths([string]$Family) {
    $names = switch ($Family) {
        "95" { "rdcuserw.inf", "rdcuser.sys", "rdcusrpd.vxd" }
        "98-me" { "rdcuser9.inf", "rdcuser.sys", "rdcusrpd.vxd" }
        "nt-x86" { "rdcuser2.inf", "rdcuser.sys", "rdcuserc.inf" }
        "nt-x64" { "rdcuser2.inf", "rdcuser.sys", "rdcuserc.inf", "rdcuser.cat" }
    }
    $names | ForEach-Object { "USBDRV/serial/$Family/$_" }
}

function Test-ClassSerialSet([hashtable]$Files, [version]$WindowsVersion, [string]$Family) {
    $members = @(Get-ClassSerialPaths $Family)
    $count = @($members | Where-Object { $Files.ContainsKey($_) }).Count
    if ($count -eq $members.Count) { return $true }
    # The 64-bit set came with a later function-driver release than the
    # version rule below: the pinned release's own content decides, as for
    # the audio catalog, so a release before it carries none of the four and
    # a release with it carries all four, at every Windows version.
    if ($Family -eq "nt-x64") { return ($count -eq 0) }
    if ($WindowsVersion -ge [version]"0.2.0.0") { return $false }
    # Earlier packages carried a pair when the serial row was present.
    return ($count -eq 0 -or ($count -eq 2 -and
            $Files.ContainsKey($members[0]) -and $Files.ContainsKey($members[1])))
}

# ---- the class drivers' commit (task 8.8) ---------------------------------------
# Read only where a package is made: a downloads-only run copies a package
# already made.
if ($DownloadsOnly -and $CheckDownloads) { Write-Err "-DownloadsOnly and -CheckDownloads are one or the other"; exit 1 }
if (-not ($DownloadsOnly -or $CheckDownloads)) {
    if ($ClassDir -eq "") { $ClassDir = if (($fdEnv = Get-FunctionDriversEnvDir)) { $fdEnv } else { Join-Path $Root "..\rdc-usb-function-drivers" } }
    if (-not (Test-Path -LiteralPath $ClassDir -PathType Container)) {
        Write-Err "no class drivers at $ClassDir (the sibling checkout of rdc-usb-function-drivers; -ClassDir or RDCU_FUNCTION_DIR)"
        exit 1
    }
    $ClassDir = (Resolve-Path -LiteralPath $ClassDir).Path
    if (-not $classPin) { Write-Err "src/wdm/class.commit must name one 40-digit commit"; exit 1 }
    $expectedClass = $classPin
if ($ClassCommit -ne "") {
    if (-not $PSBoundParameters.ContainsKey("ClassDir") -or $ClassCommit -notmatch '^[0-9a-f]{40}$') {
        Write-Err "ClassCommit requires an explicit ClassDir and a full commit"; exit 1
    }
    $expectedClass = $ClassCommit
    Write-Host "Using explicit development class commit $expectedClass; the repository pin is unchanged"
}

    $classReleaseFiles = Get-ClassReleaseFiles $expectedClass
    $windowsVersion = [version](Get-WindowsVersion $Root)
    foreach ($family in @("98-me", "nt-x86", "nt-x64")) {
        if (-not (Test-ClassSerialSet $classReleaseFiles $windowsVersion $family)) {
            $names = (Get-ClassSerialPaths $family | ForEach-Object { Split-Path $_ -Leaf }) -join ", "
            Write-Err "serial/${family}: invalid serial set ($names)"
            exit 1
        }
    }
    $classPaths = @($classFiles | ForEach-Object { $_.Source })
    # A newer checkout or stale build output may have a receipt that the
    # pin does not provide. Only the pin's tree selects the receipt files.
    $msReceiptScript = "scripts/msboot-receipt.ps1"
    $msBootReceipt = [bool](& git -C $ClassDir ls-tree --name-only $expectedClass -- $msReceiptScript)
    if ($LASTEXITCODE -ne 0) { Write-Err "Cannot read the class pin $expectedClass"; exit 1 }
    if ($msBootReceipt) {
        # The validator must be the one at the pin.
        & git -C $ClassDir diff --quiet $expectedClass -- $msReceiptScript
        if ($LASTEXITCODE -ne 0) { Write-Err "$msReceiptScript differs from the class pin"; exit 1 }
        . (Join-Path $ClassDir $msReceiptScript)
    }
    foreach ($e in $classFiles) {
        if ($e.Set -notin @("basic", "class", "manufacturer")) { Write-Err "$($e.Source): the set '$($e.Set)' is none of basic, class and manufacturer"; exit 1 }
        foreach ($fam in $e.Families) { if (-not $families.Contains($fam)) { Write-Err "$($e.Source): no family folder $fam"; exit 1 } }
    }
    $headClass = (& git -C $ClassDir rev-parse HEAD 2>$null)
    if ($LASTEXITCODE -ne 0 -or -not $headClass) { Write-Err "$ClassDir is not in a git work tree"; exit 1 }
    $headClass = "$headClass".Trim()
    if ($headClass -ne $expectedClass) {
        & git -C $ClassDir diff --quiet $expectedClass HEAD -- @classPaths 2>$null
        if ($LASTEXITCODE -ne 0) {
            Write-Err "rdc-usb-function-drivers is at $headClass, whose files the packages take ($($classPaths -join ', ')) differ from those of $expectedClass, the commit src\wdm\class.commit expects"
            exit 1
        }
        Write-Host "rdc-usb-function-drivers is at $headClass; the files the packages take are those of $expectedClass, the commit src\wdm\class.commit expects"
    }
    $dirtyClass = @(& git -C $ClassDir status --porcelain -- @classPaths 2>$null)
    if ($dirtyClass.Count -gt 0) {
        Write-Host "WARNING: rdc-usb-function-drivers has $($dirtyClass.Count) changed file(s) among those the packages take; packaging them as they are, which is not commit $expectedClass" -ForegroundColor Yellow
    }
}

function Get-ClassPackageSource([string]$Rel, [string]$Fallback) {
    $releaseFile = $classReleaseFiles[$Rel.Replace('\', '/')]
    if ($null -eq $releaseFile) { return $Fallback }
    return (Join-Path (Join-Path $ClassDir "releases") $releaseFile.Source)
}

function Test-ShortName([string]$Name) {
    return $Name -cmatch '^[A-Za-z0-9_\-]{1,8}(\.[A-Za-z0-9_\-]{1,3})?$'
}

function Remove-IniComment {
    # A line of an INF or txtsetup.oem without its comment, trimmed: a
    # semicolon outside a double-quoted string starts a comment that runs to
    # the end of the line, on a section header as on an entry (the INF
    # syntax rules). -Hash: a line whose first character is # is a comment
    # as well, a rule of txtsetup.oem alone; in an INF such a line is an
    # entry, as a file named #name.sys.
    param([string]$Line, [switch]$Hash)
    $q = $false
    for ($i = 0; $i -lt $Line.Length; $i++) {
        $c = $Line[$i]
        if ($c -eq '"') { $q = -not $q }
        elseif ($c -eq ';' -and -not $q) { $Line = $Line.Substring(0, $i); break }
    }
    $t = $Line.Trim()
    if ($Hash -and $t.StartsWith("#")) { return "" }
    return $t
}

function Get-IniSection {
    # The lines of one [section] of an INF or txtsetup.oem, each without its
    # comment, blank lines left out.
    param([string[]]$Lines, [string]$Section, [switch]$Hash)
    $out = @()
    $in = $false
    foreach ($l in $Lines) {
        $t = Remove-IniComment $l -Hash:$Hash
        if ($t -match '^\[([^\]]+)\]$') { $in = ($Matches[1].Trim() -ieq $Section); continue }
        if (-not $in -or $t -eq "") { continue }
        $out += $t
    }
    return $out
}

function Get-IniValue {
    # One field of an entry, its surrounding quotes taken off.
    param([string]$Field)
    $f = $Field.Trim()
    if ($f.Length -ge 2 -and $f.StartsWith('"') -and $f.EndsWith('"')) { $f = $f.Substring(1, $f.Length - 2) }
    return $f.Trim()
}

function Get-NamedFiles {
    # What a folder's INFs and txtsetup.oem say must be beside them: each
    # INF's [SourceDisksFiles] and the section decorated for the folder's
    # architecture. A file an INF takes from Windows' own layout (its
    # LayoutFile, or an in-box INF's sections by Include and Needs) is
    # named in no such section of its own and is not looked for here.
    # -Inx: the .inx files too (a cm\ folder's filter INF, packaged so).
    param([string]$Dir, [string]$Arch, [switch]$Inx, [switch]$AllSections)
    $names = @()
    foreach ($inf in @(Get-ChildItem -LiteralPath $Dir -File | Where-Object { $_.Extension -ieq ".inf" -or ($Inx -and $_.Extension -ieq ".inx") })) {
        $lines = [System.IO.File]::ReadAllLines($inf.FullName)
        $sections = if ($AllSections) {
            $lines | ForEach-Object { Remove-IniComment $_ } |
                Where-Object { $_ -match '^\s*\[SourceDisksFiles(?:\.[^\]]+)?\]\s*$' } |
                ForEach-Object { $_.Trim().Trim("[", "]") }
        } else { @("SourceDisksFiles", "SourceDisksFiles.$Arch") }
        foreach ($s in $sections) {
            foreach ($l in (Get-IniSection $lines $s)) {
                $names += Get-IniValue (($l -split "=")[0])
            }
        }
    }
    $names += Get-OemNamedFiles $Dir
    return @($names | Sort-Object -Unique)
}

function Get-OemNamedFiles([string]$Dir) {
    $names = @()
    $oem = Join-Path $Dir "txtsetup.oem"
    if (Test-Path -LiteralPath $oem) {
        $lines = [System.IO.File]::ReadAllLines($oem)
        $sections = @($lines | ForEach-Object { Remove-IniComment $_ -Hash } | Where-Object { $_ -match '^\[Files\.[^\]]+\]$' } | ForEach-Object { $_.Trim("[", "]").Trim() })
        foreach ($s in $sections) {
            foreach ($l in (Get-IniSection $lines $s -Hash)) {
                if ($l -notmatch "=") { continue }
                $parts = @((($l -split "=", 2)[1]) -split "," | ForEach-Object { Get-IniValue $_ })
                if ($parts.Count -ge 2 -and $parts[0] -eq "d1") { $names += $parts[1] }
            }
        }
    }
    return @($names | Sort-Object -Unique)
}

function Test-InfNamesSys {
    # Whether one INF or .inx's [SourceDisksFiles] and the section decorated
    # for the architecture name a .sys file, the images 64-bit Vista and
    # later refuse to load unsigned.
    param([string]$File, [string]$Arch)
    $lines = [System.IO.File]::ReadAllLines($File)
    foreach ($s in @("SourceDisksFiles", "SourceDisksFiles.$Arch")) {
        foreach ($l in (Get-IniSection $lines $s)) {
            if ((Get-IniValue (($l -split "=")[0])) -match '\.sys$') { return $true }
        }
    }
    return $false
}

function Test-PkgCatalogRules {
    # The family folders' catalog rule (design record 0049): a 32-bit INF or
    # INX names no catalog (question 44), and a 64-bit one that copies a
    # .sys names one (question 182 lets an INF that copies no .sys name
    # none). 95\ and nt3-4\ are not held: NT 3.1 to 4.0 and 95 under rdc-winwdm read
    # no catalog.
    param([string]$Pkg, [switch]$OffersOnly)
    foreach ($fam in @("98-me", "nt-x86", "nt-x64")) {
        $arch = $families[$fam].Arch
        $infs = @()
        if (-not $OffersOnly) {
            $infs += @(Get-ChildItem -LiteralPath (Join-Path $Pkg $fam) -Recurse -File)
        }
        foreach ($dir in @(Get-OfferFolders $Pkg | Where-Object { $_.Name -eq $fam })) {
            $infs += @(Get-ChildItem -LiteralPath $dir.FullName -File)
        }
        foreach ($inf in @($infs | Where-Object { $_.Extension -in @(".inf", ".inx") })) {
            $rel = $inf.FullName.Substring($Pkg.Length + 1)
            $cat = Get-InfCatalogFile $inf.FullName $arch
            if ($arch -eq "x86") {
                if ($null -ne $cat) { Fail "${rel}: names catalog $cat for x86, but no 32-bit catalog is made (question 44)" }
            } elseif ($null -eq $cat -and (Test-InfNamesSys $inf.FullName $arch)) {
                Fail "${rel}: copies a .sys but names no catalog for amd64, which scripts\sign-test.ps1 would leave unsigned on 64-bit Vista and later"
            }
        }
    }
}

# ---- the release downloads (task 13.5; questions 1419 to 1421) ------------------

function Get-TreeFiles {
    # Every file under $Dir as a path relative to it with '/', in ordinal
    # order. A reparse point is not followed: Get-TreeLinks names it, and
    # the callers refuse a tree that holds one.
    param([string]$Dir)
    $full = (Resolve-Path -LiteralPath $Dir).Path.TrimEnd('\')
    $out = New-Object System.Collections.Generic.List[string]
    $stack = New-Object System.Collections.Stack
    $stack.Push($full)
    while ($stack.Count -gt 0) {
        $here = [string]$stack.Pop()
        foreach ($d in @(Get-ChildItem -LiteralPath $here -Directory -Force)) {
            if ($d.Attributes -band [System.IO.FileAttributes]::ReparsePoint) { continue }
            $stack.Push($d.FullName)
        }
        foreach ($f in @(Get-ChildItem -LiteralPath $here -File -Force)) {
            if ($f.Attributes -band [System.IO.FileAttributes]::ReparsePoint) { continue }
            $out.Add($f.FullName.Substring($full.Length + 1).Replace('\', '/'))
        }
    }
    $arr = [string[]]$out.ToArray()
    [System.Array]::Sort($arr, [System.StringComparer]::Ordinal)
    return $arr
}

function Get-TreeLinks {
    # The reparse points under $Dir, as relative paths with '/', so that a
    # link is refused rather than followed into a file outside the tree.
    param([string]$Dir)
    $full = (Resolve-Path -LiteralPath $Dir).Path.TrimEnd('\')
    $out = New-Object System.Collections.Generic.List[string]
    $stack = New-Object System.Collections.Stack
    $stack.Push($full)
    while ($stack.Count -gt 0) {
        $here = [string]$stack.Pop()
        foreach ($d in @(Get-ChildItem -LiteralPath $here -Directory -Force)) {
            $rel = $d.FullName.Substring($full.Length + 1).Replace('\', '/')
            if ($d.Attributes -band [System.IO.FileAttributes]::ReparsePoint) { $out.Add($rel); continue }
            $stack.Push($d.FullName)
        }
        foreach ($f in @(Get-ChildItem -LiteralPath $here -File -Force)) {
            if ($f.Attributes -band [System.IO.FileAttributes]::ReparsePoint) {
                $out.Add($f.FullName.Substring($full.Length + 1).Replace('\', '/'))
            }
        }
    }
    return $out.ToArray()
}

function Copy-TreeVerified {
    # $From into $To, made anew, every file compared after the copy; $false
    # (and a fault) when the source is not there, holds a reparse point, or
    # a copy differs.
    param([string]$From, [string]$To, [string]$Label)
    if (-not (Test-Path -LiteralPath $From -PathType Container)) { Fail "${Label}: its source $From is not there"; return $false }
    $links = @(Get-TreeLinks $From)
    if ($links.Count -gt 0) { Fail "${Label}: its source $From holds a reparse point ($($links[0]))"; return $false }
    if (Test-Path -LiteralPath $To) { Remove-Item -LiteralPath $To -Recurse -Force }
    New-Item -ItemType Directory -Path $To -Force | Out-Null
    $fromFull = (Resolve-Path -LiteralPath $From).Path.TrimEnd('\')
    $ok = $true
    foreach ($rel in (Get-TreeFiles $From)) {
        $src = Join-Path $fromFull ($rel.Replace('/', '\'))
        $dst = Join-Path $To ($rel.Replace('/', '\'))
        $dir = Split-Path -Parent $dst
        if (-not (Test-Path -LiteralPath $dir -PathType Container)) { New-Item -ItemType Directory -Path $dir | Out-Null }
        Copy-Item -LiteralPath $src -Destination $dst
        if ((Get-FileHash -Algorithm SHA256 -LiteralPath $src).Hash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $dst).Hash) {
            Fail "${Label}\$($rel.Replace('/', '\')): the copy differs from $src"
            $ok = $false
        }
    }
    return $ok
}

function Write-DownloadSums {
    # The tree's SHA256.TXT: one line per other file, "<sha256, lower case>
    # two spaces <path with '/'>", in ordinal order, CRLF, as xHCI98's
    # USBDRV\FREE\ and USBDRV\NONFREE\ carry theirs ($script:OtherSums).
    param([string]$Dir, [string]$Label)
    $lines = New-Object System.Collections.Generic.List[string]
    foreach ($rel in (Get-TreeFiles $Dir)) {
        if ($rel -ieq "SHA256.TXT") { continue }
        $p = Join-Path $Dir ($rel.Replace('/', '\'))
        $h = (Get-FileHash -Algorithm SHA256 -LiteralPath $p).Hash.ToLowerInvariant()
        $lines.Add(("{0}  {1}" -f $h, $rel))
    }
    if ($lines.Count -eq 0) { Fail "${Label}: no file to sum"; return $false }
    $sum = Join-Path $Dir "SHA256.TXT"
    [System.IO.File]::WriteAllText($sum, (($lines -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    return $true
}

function Test-DownloadSums {
    # The tree's SHA256.TXT read back: every line a hash and a path it can
    # hold, no path twice, every path in the tree with that hash, and no
    # file of the tree left out.
    param([string]$Dir, [string]$Label)
    $sum = Join-Path $Dir "SHA256.TXT"
    if (-not (Test-Path -LiteralPath $sum -PathType Leaf)) { Fail "${Label}: no SHA256.TXT"; return $false }
    $ok = $true
    $listed = @{}
    foreach ($l in [System.IO.File]::ReadAllLines($sum)) {
        if ($l -eq "") { Fail "${Label}: SHA256.TXT has an empty line"; $ok = $false; continue }
        $m = [regex]::Match($l, '^([0-9a-f]{64})  (.+)$')
        if (-not $m.Success) { Fail "${Label}: SHA256.TXT has a line that is not a SHA-256 and a path: $l"; $ok = $false; continue }
        $h = $m.Groups[1].Value
        $rel = $m.Groups[2].Value
        if ($rel -match '(^|[/\\])EXTDRV([/\\]|$)') {
            Fail "$($Label): EXTDRV is forbidden in SHA256.TXT: $rel"
            $ok = $false
            continue
        }
        if ($rel -match '\\' -or $rel.StartsWith('/') -or $rel -match ':' -or $rel -match '(^|/)\.\.?(/|$)') {
            Fail "${Label}: SHA256.TXT names a path it cannot hold: $rel"
            $ok = $false
            continue
        }
        $k = $rel.ToLowerInvariant()
        if ($listed.ContainsKey($k)) { Fail "${Label}: SHA256.TXT lists $rel twice"; $ok = $false; continue }
        $listed[$k] = $true
        $p = Join-Path $Dir ($rel.Replace('/', '\'))
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { Fail "${Label}: SHA256.TXT lists $($rel.Replace('/', '\')), which is not in the folder"; $ok = $false; continue }
        if ((Get-FileHash -Algorithm SHA256 -LiteralPath $p).Hash -ne $h.ToUpperInvariant()) {
            Fail "${Label}: $($rel.Replace('/', '\')) does not match the SHA-256 SHA256.TXT gives"
            $ok = $false
        }
    }
    foreach ($rel in (Get-TreeFiles $Dir)) {
        if ($rel -ieq "SHA256.TXT") { continue }
        if (-not $listed.ContainsKey($rel.ToLowerInvariant())) { Fail "${Label}: $($rel.Replace('/', '\')) is in the folder but SHA256.TXT does not list it"; $ok = $false }
    }
    return $ok
}

function Test-DownloadTree {
    param([string]$Dir, [string]$Pkg, [string]$Label, [string]$Flavour = "release")
    if (-not (Test-Path -LiteralPath $Dir -PathType Container)) { Fail "${Label}: $Dir is not there"; return $false }
    $ok = Test-DownloadSums $Dir $Label
    $links = @(Get-TreeLinks $Dir)
    if ($links.Count -gt 0) { Fail "${Label}: $Dir holds a reparse point ($($links[0]))"; $ok = $false }
    if (-not (Test-Path -LiteralPath $Pkg -PathType Container)) { Fail "${Label}: the package $Pkg is not there to compare with"; return $false }
    $pkgSet = @{}
    $pkgFiles = @(Get-TreeFiles $Pkg)
    foreach ($member in (Get-ChildItem -LiteralPath $Dir -Filter "EXTDRV" -Recurse -Force)) {
        if ($member.Name -ieq "EXTDRV") { Fail "$($Label): EXTDRV is forbidden in the download tree: $($member.FullName)"; $ok = $false }
    }
    $boot = Join-Path $Dir "BOOT"
    try {
        $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
        $f6Args = @("--package", $Dir, "--root", $Root, "--allow-unsigned", "--version", (Get-WindowsVersion $Root))
        if ($ReleaseScope -eq "full" -and -not $NoFloppy) { $f6Args += @("--release-scope", "full") }
        & $python -I (Join-Path $PSScriptRoot "check-f6-oem.py") @f6Args | ForEach-Object { Write-Host $_ }
        if ($LASTEXITCODE -ne 0) { throw "ordinary F6 package check failed" }

        if ($ReleaseScope -ne "full") {
            if (Test-Path -LiteralPath $boot) { throw "legacy payload under ${ReleaseScope}: BOOT" }
        }
        Test-NormalTree $Pkg
        # Use the expected inventory even if staging lost all the offers.
        $requireOffers = @($classReleaseFiles.Keys -match '^(?:USBDRV/test/[^/]+|USBDRV/(?!test/)[^/]+)/98-me/(?!README(?:\.|$))[^/]+$').Count -gt 0
        & (Join-Path $PSScriptRoot "check-98me.ps1") -Root $Dir -RequireOffers:$requireOffers
        if ($LASTEXITCODE -ne 0) { throw "98-ME offer check failed" }
        if ($downloadClassPin) {
            $faults = @(Test-ClassDownloadInventory $Dir $ClassDir $downloadClassPin $classReleaseFiles -CarriesUas $carriesUas)
            if ($faults.Count -gt 0) { throw ($faults -join [Environment]::NewLine) }
        }
        Test-PkgCatalogRules $Pkg -OffersOnly
        foreach ($e in @(Test-DriverVerDates -Dir @($Pkg) -Release:$Release -Date $CutDate -ClassInfHashes $classInfHashes)) { throw "DriverVer: $e" }
        if ($ReleaseScope -eq "full" -and $NoFloppy) {
            if (Test-Path -LiteralPath $boot) { throw "BOOT is present in the developer partial download" }
        } else {
            if ($ReleaseScope -eq "full") { Test-BootTree $boot $Pkg $Flavour }
            & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "check-keys.ps1") -Root $Root -Path $Dir |
                ForEach-Object { Write-Host $_ }
            if ($LASTEXITCODE -ne 0) { throw "private-key check failed" }
        }
    } catch {
        Fail "${Label}: $_"
        $ok = $false
    }
    foreach ($rel in $pkgFiles) {
        $pkgSet[$rel.ToLowerInvariant()] = $true
        $a = Join-Path $Pkg ($rel.Replace('/', '\'))
        $b = Join-Path $Dir ($rel.Replace('/', '\'))
        if (-not (Test-Path -LiteralPath $b -PathType Leaf)) { Fail "${Label}: $($rel.Replace('/', '\')) is in the package but not in the download"; $ok = $false; continue }
        if ((Get-FileHash -Algorithm SHA256 -LiteralPath $a).Hash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $b).Hash) {
            Fail "${Label}: $($rel.Replace('/', '\')) differs from the package's"
            $ok = $false
        }
    }
    foreach ($rel in (Get-TreeFiles $Dir)) {
        if (Test-ScopedSetup $Dir $rel) {
            Fail "${Label}: legacy payload under ${ReleaseScope}: $rel (9x USB boot front end)"
            $ok = $false
        }
        if (Test-LegacyPayload $rel) { Fail "$($Label): legacy payload under ${ReleaseScope}: $rel"; $ok = $false }
        if ($rel -ieq "SHA256.TXT") { continue }
        if ($pkgSet.ContainsKey($rel.ToLowerInvariant())) { continue }
        $top = ($rel -split '/')[0]
        if ($ReleaseScope -eq "full" -and $top -ceq "BOOT" -and -not $NoFloppy) { continue }
        Fail "${Label}: $($rel.Replace('/', '\')) is in the download but not in the package"
        $ok = $false
    }
    return $ok
}

function Get-DownloadZip {
    param([string]$Flavour)
    if ($ReleaseScope -eq "full" -and $NoFloppy) { return Join-Path $Root "out\dl\rdcu-$Flavour-partial.zip" }
    return Join-Path $Root ("out\dl\" + ("rdcu-{0}.zip" -f $Flavour))
}

function Test-BootOnlyName([string]$Path) {
    return $Path -match '(?i)(^|[/\\])(BOOT|SETUP-NT|IMAGES|CONVERT|W9X)([/\\]|$)' -or
        $Path -match '(?i)(^|[/\\])([^/\\]+\.img(?:\.sha256)?|rdcuboot[^/\\]*|sources\.txt|wdmhost\.sys|rdcudisk\.sys|rdcumsbv\.(vxd|inf)|(usbd|hidclass|hidparse|usbstor)\.sy_)$' -or
        $Path -match '(?i)^(?!nt-(?:x86|x64)[/\\]txtsetup\.oem$)(?:.*[/\\])?txtsetup\.oem$' -or
        $Path -match '(?i)^nt-x86[/\\]rdcuxhci\.cat$'
}

# Also consumed by the cut extraction verifier.
$installerOut = Join-Path $Root "out\installer"
if ($ReleaseScope -ne "full") {
    if ($ScopedInstallerOut -eq "") { $ScopedInstallerOut = "out\installer-$ReleaseScope" }
    if (![IO.Path]::IsPathRooted($ScopedInstallerOut)) { $ScopedInstallerOut = Join-Path $Root $ScopedInstallerOut }
    $installerOut = [IO.Path]::GetFullPath($ScopedInstallerOut)
    if ($BootInputs -ne "") { Write-Host "NOTE: -BootInputs is ignored with -ReleaseScope $ReleaseScope." }
    if ($ScopedBootconvOut -ne "") { Write-Host "NOTE: -ScopedBootconvOut is ignored with -ReleaseScope $ReleaseScope." }
    if ($NoFloppy) {
        Write-Host "NOTE: -NoFloppy is ignored with -ReleaseScope $ReleaseScope. The base ZIP uses the complete name rdcu-<flavour>.zip."
    }
    if ($CdI386 -ne "") { Write-Host "NOTE: -CdI386 is ignored with -ReleaseScope $ReleaseScope." }
    if ($BootSignedX64 -ne "") { Write-Host "NOTE: -BootSignedX64 is ignored with -ReleaseScope $ReleaseScope." }
} elseif ($ScopedInstallerOut -ne "" -or $ScopedBootconvOut -ne "") {
    throw "-ScopedInstallerOut and -ScopedBootconvOut require -ReleaseScope 98-up or noboot"
}

$installerText = @{
    "tools\rdcuinst\README.TXT" = @{ Source = "src\installer\README.TXT"; Sections = @("legacy", "helper") }
    "INSTALL.BAT" = @{ Source = "src\installer\INSTALL.BAT"; Sections = @("console", "boot-systems") }
}
# The sections that tell of USB boot (the F6 floppy, /boot) take the scoped
# variant in both scoped builds; the others tell of the older systems and take
# it in the 98-up build alone.
$bootTextSections = @("console", "boot-systems")
function Get-InstallerText([string]$Rel) {
    $template = $installerText[$Rel]
    $path = Join-Path $Root $template.Source
    $text = [IO.File]::ReadAllText($path)
    $prefix = if ($Rel -eq "INSTALL.BAT") { "rem " } else { "" }
    foreach ($section in $template.Sections) {
        $mark = "^$($prefix)@SCOPE:$($section):"
        $pattern = "(?ms)$($mark)full@\r\n(?<full>.*?)$($mark)98-up@\r\n(?<scoped>.*?)$($mark)end@\r\n"
        $regions = [regex]::Matches($text, $pattern)
        if ($regions.Count -ne 1 -or [regex]::Matches($text, "(?m)$mark").Count -ne 3) {
            throw "$($template.Source): expected one complete scope section '$section'"
        }
        $match = $regions[0]
        if ([string]::IsNullOrWhiteSpace($match.Groups["full"].Value) -or
            [string]::IsNullOrWhiteSpace($match.Groups["scoped"].Value)) {
            throw "$($template.Source): empty variant in scope section '$section'"
        }
        $scopedText = if ($bootTextSections -contains $section) { $ReleaseScope -ne "full" } else { $ReleaseScope -eq "98-up" }
        $variant = if ($scopedText) { "scoped" } else { "full" }
        $text = $text.Remove($match.Index, $match.Length).Insert($match.Index, $match.Groups[$variant].Value)
    }
    if ($text.Contains("@SCOPE:")) { throw "$($template.Source): unexpected scope marker" }
    return $text
}

function Update-ScopedInfComments([string]$Path) {
    if ($ReleaseScope -ne "98-up") { return }
    # Match the pinned comments as a unit before changing any of their bytes.
    # Only the listed lines change. Latin-1 round-trips all other bytes.
    switch (Split-Path -Leaf $Path) {
        "rdcumsc.inf" {
            $old = @('; The systems are Windows 98 first edition and Second Edition, which have no',
                     '; mass storage driver of their own. ME carries one, and 2000 and later carry',
                     '; usbstor.sys, so the installer offers this file only where rdc-usb-windows''s',
                     '; task 11.21 finds no storage driver (record 0029, section 2). Windows 95 and',
                     '; NT 3.1 to 4.0 are installed by rdc-winwdm''s installer, with no INF of this',
                     '; repository; no NT and no 64-bit section here, the image being installed on',
                     '; x86 alone (scripts/build-msfe.ps1).')
            $new = @('; Both editions of Windows 98 lack a built-in USB mass storage driver.',
                     '; Setup offers this INF when no storage driver is present (task 11.21',
                     '; and design record 0029, section 2). This INF installs the x86 driver',
                     '; (scripts/build-msfe.ps1).')
        }
        "rdcumsio.inf" {
            $old = @('; Windows 98 first edition, Second Edition and ME, and Windows 95 under',
                     '; rdc-winwdm''s WINWDM.386')
            $new = @('; Windows 98 first edition, Second Edition and ME')
        }
        default { return }
    }
    $encoding = [Text.Encoding]::GetEncoding(28591)
    $before = $encoding.GetString([IO.File]::ReadAllBytes($Path))
    $pattern = '(?m)^' + (($old | ForEach-Object { [regex]::Escape($_) }) -join '\r?\n')
    $hits = [regex]::Matches($before, $pattern)
    if ($hits.Count -ne 1) {
        Write-Err "$($Path): expected one pinned header match, found $($hits.Count)"
        exit 1
    }
    $hit = $hits[0]
    $newline = if ($before.Contains("`r`n")) { "`r`n" } else { "`n" }
    $text = $before.Substring(0, $hit.Index) + ($new -join $newline) +
        $before.Substring($hit.Index + $hit.Length)
    [IO.File]::WriteAllBytes($Path, $encoding.GetBytes($text))
}

# 98-up denies the older systems and USB boot; noboot denies USB boot alone.
$scopeDeny = if ($ReleaseScope -eq "98-up") {
    [IO.File]::ReadAllText((Join-Path $PSScriptRoot "release-scope-deny.txt")).Trim()
} elseif ($ReleaseScope -eq "noboot") {
    [IO.File]::ReadAllText((Join-Path $PSScriptRoot "release-scope-deny-noboot.txt")).Trim()
} else { "" }

function Test-LegacyPayload([string]$Path) {
    return $scopeDeny -ne "" -and $Path.Replace("\", "/") -match $scopeDeny
}

function Test-ScopedSetup([string]$Dir, [string]$Rel) {
    # The ordinary Setup launcher and pinned vendor installers share this name.
    if ($ReleaseScope -eq "full" -or $Rel -notmatch '(^|/)setup\.exe$') { return $false }
    $path = Join-Path $Dir $Rel
    $bytes = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($path))
    return $bytes.Contains('\BOOT\W9X\SETUP.EXE')
}

function Test-ScopedInstallerContent([string]$Pkg, [string]$Rel) {
    $text = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path $Pkg $Rel)))
    if ($ReleaseScope -eq "98-up" -and !$text.Contains("This system is supported from release 2")) {
        throw "missing release 2 refusal in 98-up installer: $Rel"
    }
    $legacyHelp = if ($ReleaseScope -eq "98-up") { '/audio[ \t]+select USB audio and MIDI|/boot:convert \[/bootctl:' }
                  else { '/boot:convert \[/bootctl:' }
    if ($text -match $legacyHelp) {
        throw "legacy installer help or plan under ${ReleaseScope}: $Rel"
    }
}

# Setup and the USB Tree turn RdcUsbSilentInstall on with the list they carry.
# A developer's package may be without the programs.
function Test-SilentList([string]$Pkg) {
    $latin = [Text.Encoding]::GetEncoding(28591)
    $list = $null
    $programs = @("RDCUINST", "RDCUIN64", "RDCUWIZ", "RDCUWZ64", "RDCUSCR", "RDCUSC64" |
        ForEach-Object { "tools\rdcuinst\$_.EXE" }) + @("RDCUTR32", "RDCUTR64" |
        ForEach-Object { "tools\rdcutree\$_.EXE" })
    foreach ($rel in $programs) {
        $path = Join-Path $Pkg $rel
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { continue }
        if ($null -eq $list) {
            $list = $latin.GetString([IO.File]::ReadAllBytes((Join-Path $Root "src\installer\rdcusil.reg")))
        }
        if (-not $latin.GetString([IO.File]::ReadAllBytes($path)).Contains($list)) {
            throw "$rel does not carry the silent install's list (src\installer\rdcusil.reg)"
        }
    }
}

function Get-OfferFolders([string]$Pkg) {
    $offers = Join-Path $Pkg "USBDRV"
    if (Test-Path -LiteralPath $offers -PathType Container) {
        Get-ChildItem -LiteralPath $offers -Directory -Recurse |
            Where-Object { $families.Contains($_.Name) }
    }
}

function Test-OfferTree([string]$Pkg) {
    $fdCert = Get-ClassReleaseCertificatePath $classReleaseFiles
    $allowed = @{}
    $offered = @{}
    foreach ($row in ($classFiles + $uasFiles + $videoFiles + $testFiles + @($storageExtra) +
        @(Get-ClassReleaseOffers $classReleaseFiles))) {
        if (-not $row.ContainsKey("Kind")) { continue }
        $rowFamilies = if ($row.ContainsKey("Family")) { @($row.Family) } else { $row.Families }
        foreach ($family in $rowFamilies) {
            $rel = (Get-OfferDir $row.Kind $family).Replace('\', '/')
            $allowed["$rel/$($row.Name)"] = $true
        }
        if ($row.Name -notin @("README.TXT", "rdcumsc.sys")) { $offered[$row.Name] = $true }
    }

    # A development source pin can lack the released sets that this
    # installer's table knows how to use when supplied by the release.
    $declared = $allowed.Clone()
    if ($classReleaseFiles.Count -eq 0 -and
        (Test-Path -LiteralPath (Join-Path $PSScriptRoot "class-release-files.sha256") -PathType Leaf)) {
        foreach ($row in @(Get-ClassReleaseOffers (Get-ClassReleaseFiles $script:ClassReleasePin))) {
            $declared["USBDRV/$($row.Kind)/$($row.Families[0])/$($row.Name)"] = $true
        }
    }

    # The source table declares the serial set even when the package omits it,
    # the 64-bit set included, which a function-driver release before it
    # does not supply.
    foreach ($rel in @((Get-ClassSerialPaths "98-me")
                       (Get-ClassSerialPaths "nt-x86")
                       (Get-ClassSerialPaths "nt-x64"))) {
        $declared[$rel] = $true
    }

    # Compare the declared paths in both directions. The catalog and viewer
    # can be absent from the staged tree, but their paths are still declared.
    $table = Get-PkgTable
    # The class files carried for Windows 95 and NT 3.1 to 4.0, in
    # USBDRV\<class>\95\ and \nt3-4\: the table's fourth and fifth paths, in
    # the full and noboot scopes (98-up carries neither).
    $olderOffers = @{}
    if ($null -ne $table -and $ReleaseScope -ne "98-up") {
        foreach ($row in $table) {
            foreach ($i in 3, 4) {
                $path = $row.Fam[$i]
                if ($path -like 'USBDRV\*') { $olderOffers[$path.Replace('\', '/')] = $true }
            }
        }
    } elseif ($null -eq $table -and $ReleaseScope -ne "98-up") {
        # A tree without the installer's source: the places Get-OlderPlaces
        # gives the HID files.
        foreach ($n in @("rdcuhdu.inf", "rdcuhdu.sys", "hidclass.sys")) {
            foreach ($p in @(Get-OlderPlaces $n)) {
                if ($p -like 'USBDRV\*') { $olderOffers[$p.Replace('\', '/')] = $true }
            }
        }
    }
    if ($null -ne $table) {
        $installer = @{}
        $offerFamilies = @('98-me', 'nt-x86', 'nt-x64')
        foreach ($row in $table) {
            for ($i = 0; $i -lt $offerFamilies.Count; $i++) {
                $path = $row.Fam[$i]
                if ($path -notlike 'USBDRV\*') { continue }
                $rel = $path.Replace('\', '/')
                # Setup still knows an earlier release's game pad files; no
                # package carries one (design record 0288).
                if ($rel -clike 'USBDRV/gamepad/*') { continue }
                if ((Split-Path -Leaf (Split-Path -Parent $path)) -ne $offerFamilies[$i] -or
                    -not $declared.ContainsKey($rel)) {
                    Fail "instPkgFiles names $rel for $($offerFamilies[$i]), but the package declares no such offer for that family"
                }
                $installer[$rel] = $true
            }
        }
        foreach ($rel in $allowed.Keys) {
            if (-not $installer.ContainsKey($rel)) {
                Fail "$rel is declared by the package, but no row of instPkgFiles names it"
            }
        }
    }
    foreach ($rel in (Get-TreeFiles $Pkg)) {
        if ($rel -like "USBDRV/*") {
            if ($rel -cne "USBDRV/rdc-usb-function-drivers.cer" -and -not (Test-ShortName (Split-Path -Leaf $rel))) {
                Fail "${rel}: not an 8.3 name"
            }
            if ($rel -ne $fdCert -and -not $allowed.ContainsKey($rel) -and -not $olderOffers.ContainsKey($rel)) {
                Fail "unexpected offered driver path: $rel"
            }
        }
        if (($rel -match '^(98-me|nt-x86|nt-x64)/' -and $offered.ContainsKey((Split-Path -Leaf $rel))) -or
            $rel -like "test/98-me/uac1/*") {
            Fail "offered driver outside USBDRV: $rel"
        }
    }
    foreach ($folder in (Get-OfferFolders $Pkg)) {
        $rel = $folder.FullName.Substring($Pkg.Length + 1)
        $names = @{}
        foreach ($file in (Get-ChildItem -LiteralPath $folder.FullName -File)) {
            if ($names.ContainsKey($file.Name)) { Fail "$rel/$($file.Name): the name is in the folder twice" }
            $names[$file.Name] = $true
            if ($file.Extension -ieq ".inf") {
                $text = [IO.File]::ReadAllText($file.FullName)
                if ($file.Name -ine 'rdcuvdu.inf' -and ($text -notmatch '(?im)^\s*;\s*SPDX-License-Identifier:\s*\S' -or
                    $text -notmatch '(?im)^\s*;\s*Copyright\b')) {
                    Fail "$rel/$($file.Name): no SPDX-License-Identifier line or no Copyright line"
                }
            }
        }
        foreach ($name in (Get-NamedFiles $folder.FullName $families[$folder.Name].Arch -AllSections)) {
            if (-not (Test-Path -LiteralPath (Join-Path $folder.FullName $name) -PathType Leaf)) {
                Fail "${rel}: its INF names $name, which is not in the folder"
            }
        }
    }
}

function Test-FamilyF6([string]$Pkg) {
    foreach ($family in @("nt-x86", "nt-x64")) {
        $dir = Join-Path $Pkg $family
        $oem = Join-Path $dir "txtsetup.oem"
        $template = Join-Path $Root ("src\wdm\" + $families[$family].Files["txtsetup.oem"].Substring(4))
        if (-not (Test-Path -LiteralPath $oem -PathType Leaf)) { throw "missing $family/txtsetup.oem" }
        if (-not (Test-Path -LiteralPath $template -PathType Leaf) -or
            (Get-FileHash -LiteralPath $oem).Hash -ne (Get-FileHash -LiteralPath $template).Hash) {
            throw "$family/txtsetup.oem differs from its source template"
        }
        # Setup opens the disk by its tag before copying the files in [Files.*].
        $lines = [IO.File]::ReadAllLines($oem)
        $disk = @(Get-IniSection $lines "Disks" -Hash | Where-Object { $_ -match '^d1\s*=' })
        if ($disk.Count -ne 1 -or $disk[0] -notmatch '^d1\s*=\s*"[^"]*"\s*,\s*([^,]+),') {
            throw "$family/txtsetup.oem has no [Disks] d1 tag"
        }
        $tag = (Get-IniValue $Matches[1]).TrimStart('\')
        if ($tag -notmatch '^[^/\\:]+$' -or -not (Test-Path -LiteralPath (Join-Path $dir $tag) -PathType Leaf)) {
            throw "$family/txtsetup.oem names missing d1 tag file $tag"
        }
        foreach ($name in (Get-OemNamedFiles $dir)) {
            if (-not (Test-Path -LiteralPath (Join-Path $dir $name) -PathType Leaf)) {
                throw "$family/txtsetup.oem names missing d1 file $name"
            }
        }
    }
}

function Test-NormalTree([string]$Pkg) {
    if (-not (Test-Path -LiteralPath $Pkg -PathType Container)) { return }
    Test-FamilyF6 $Pkg
    # The older systems carry the connection manager in cm.
    if ($ReleaseScope -ne "98-up" -or (Test-Path -LiteralPath (Join-Path $Pkg "95") -PathType Container) -or
        (Test-Path -LiteralPath (Join-Path $Pkg "nt3-4") -PathType Container)) {
        foreach ($rel in @("95\rdcucmw.inf", "95\rdcucm.sys", "nt3-4\rdcucmw.inf", "nt3-4\rdcucm.sys",
                           "nt3-4\rdcucmf.inx", "95\rdcucmf.inx", "95\rdcunetw.inf", "95\rdcunet.sys", "nt3-4\rdcunetw.inf",
                           "nt3-4\rdcunet.sys", "USBDRV\network\95", "USBDRV\network\nt3-4")) {
            if (Test-Path -LiteralPath (Join-Path $Pkg $rel)) { throw "${rel}: unexpected file or folder for Windows 95 and NT 3.1 to 4.0" }
        }
        $cmSet = @("95\cm\rdcucmw.inf", "95\cm\rdcucm.sys", "nt3-4\cm\rdcucmw.inf", "nt3-4\cm\rdcucm.sys", "nt3-4\cm\rdcucmf.inx")
        foreach ($rel in $cmSet) {
            $there = Test-Path -LiteralPath (Join-Path $Pkg $rel) -PathType Leaf
            if ($wwCarried["cm"] -and -not $there) { throw "${rel}: missing; its part is carried" }
            if (-not $wwCarried["cm"] -and $there) { throw "${rel}: in the package, but its part is not carried" }
        }
        foreach ($net in $olderNet) {
            foreach ($name in @($net.Inf, $net.Image)) {
                $rel = "$($net.Folder)\$name"
                $there = Test-Path -LiteralPath (Join-Path $Pkg $rel) -PathType Leaf
                if ($wwCarried[$net.Part] -and -not $there) { throw "${rel}: missing; its part is carried" }
                if ($there -and -not $wwCarried[$net.Part]) { throw "${rel}: in the package, but its part is not carried" }
                $cmSet += $rel
            }
        }
        # The cm folders hold only their payload, and each payload basename
        # has a single place within its system folder.
        $cmNames = @($cmSet | ForEach-Object { Split-Path -Leaf $_ } | Select-Object -Unique)
        foreach ($fam in @("95", "nt3-4")) {
            $famDir = Join-Path $Pkg $fam
            if (-not (Test-Path -LiteralPath $famDir -PathType Container)) { continue }
            $famDir = (Resolve-Path -LiteralPath $famDir).Path.TrimEnd('\')
            foreach ($f in @(Get-ChildItem -LiteralPath $famDir -Recurse -File -Force)) {
                $rel = "$fam\" + $f.FullName.Substring($famDir.Length).TrimStart('\')
                if (($rel -like "$fam\cm\*" -or $cmNames -contains $f.Name) -and $cmSet -notcontains $rel) {
                    throw "${rel}: not a file of the connection manager for this folder"
                }
            }
        }
        # Design record 0072, section 2.5 (task 18.7): the storage set, also
        # the UAS driver of these systems, in 95\ and nt3-4\ themselves, whole
        # or absent in each - on 95\ its four files (design record 0071,
        # question 1807), on nt3-4\ the INF and the image, the port driver
        # pair being Windows 95's alone - and nothing of it in its earlier
        # USBDRV\storage\95\ or \nt3-4\.
        foreach ($rel in @("USBDRV\storage\95", "USBDRV\storage\nt3-4")) {
            if (Test-Path -LiteralPath (Join-Path $Pkg $rel)) { throw "${rel}: the storage set of Windows 95 and NT 3.1 to 4.0 is in 95\ and nt3-4\ (design record 0072, section 2.5), not here" }
        }
        foreach ($set in @(@{ Fam = "95"; Files = @("rdcumscw.inf", "rdcumsc.sys", "rdcumsiw.inf", "rdcumsio.pdr") },
                           @{ Fam = "nt3-4"; Files = @("rdcumscw.inf", "rdcumsc.sys") })) {
            $have = @($set.Files | Where-Object { Test-Path -LiteralPath (Join-Path $Pkg "$($set.Fam)\$_") -PathType Leaf })
            if ($have.Count -ne 0 -and $have.Count -ne $set.Files.Count) {
                throw "$($set.Fam)\: the storage set is a partial one: $($set.Files -join ', ') must be all or none (missing $(@($set.Files | Where-Object { $have -notcontains $_ }) -join ', '))"
            }
        }
        foreach ($name in @("rdcumsiw.inf", "rdcumsio.pdr")) {
            if (Test-Path -LiteralPath (Join-Path $Pkg "nt3-4\$name")) { throw "nt3-4\${name}: the storage port driver pair is Windows 95's alone" }
        }
        # Setup and the NT route read the set at the folder's root alone, so a
        # member in a folder below it is refused.
        foreach ($fam in @("95", "nt3-4")) {
            $famDir = Join-Path $Pkg $fam
            if (-not (Test-Path -LiteralPath $famDir -PathType Container)) { continue }
            $famDir = (Resolve-Path -LiteralPath $famDir).Path.TrimEnd('\')
            foreach ($f in @(Get-ChildItem -LiteralPath $famDir -Recurse -File -Force | Sort-Object FullName)) {
                if (@("rdcumscw.inf", "rdcumsc.sys", "rdcumsiw.inf", "rdcumsio.pdr") -contains $f.Name -and
                    $f.DirectoryName.TrimEnd('\') -ne $famDir) {
                    throw "$fam\$($f.FullName.Substring($famDir.Length).TrimStart('\')): a file of the storage set outside $fam\'s root, where the installer reads it"
                }
            }
        }
        # The set's two INFs are these systems' alone (98 to 10 carry
        # rdcumsc.sys and rdcumsio.pdr under other INFs), so either anywhere
        # else in the package is a set out of its place.
        $pkgRoot = (Resolve-Path -LiteralPath $Pkg).Path.TrimEnd('\')
        foreach ($f in @(Get-ChildItem -LiteralPath $pkgRoot -Recurse -File -Force | Sort-Object FullName)) {
            if (@("rdcumscw.inf", "rdcumsiw.inf") -notcontains $f.Name) { continue }
            if (-not $f.FullName.StartsWith($pkgRoot + '\', [StringComparison]::OrdinalIgnoreCase)) {
                throw "$($f.FullName): outside the package root $pkgRoot"
            }
            $rel = $f.FullName.Substring($pkgRoot.Length + 1)
            if (@("95\rdcumscw.inf", "95\rdcumsiw.inf", "nt3-4\rdcumscw.inf") -notcontains $rel) {
                throw "${rel}: an INF of the storage set of Windows 95 and NT 3.1 to 4.0 outside its place (95\rdcumscw.inf, 95\rdcumsiw.inf, nt3-4\rdcumscw.inf)"
            }
        }
    }
    $original = Join-Path $Pkg "98-me/rdcuxhci.inf"
    $variant = Join-Path $Pkg $firstEditionInf
    if (Test-Path -LiteralPath $original -PathType Leaf) {
        if (-not (Test-Path -LiteralPath $variant -PathType Leaf)) {
            throw "missing first edition INF: $firstEditionInf"
        }
        $encoding = [Text.Encoding]::GetEncoding(28591)
        $expected = Get-FirstEditionInf ($encoding.GetString([IO.File]::ReadAllBytes($original)))
        $actual = $encoding.GetString([IO.File]::ReadAllBytes($variant))
        if (-not [string]::Equals($actual, $expected, [StringComparison]::Ordinal)) {
            throw "${firstEditionInf}: differs from the expected first edition INF"
        }
    }
    if ($treeCarried) {
        foreach ($rel in $treeFiles.Keys) {
            $source = Join-Path $Root $treeFiles[$rel]
            $target = Join-Path $Pkg $rel
            if (-not (Test-Path -LiteralPath $target -PathType Leaf) -or
                (Get-Item -LiteralPath $target).Length -eq 0) {
                throw "missing or empty USB Tree file in the package: $($rel.Replace('/', '\'))"
            }
            if (-not (Test-Path -LiteralPath $source -PathType Leaf) -or
                (Get-FileHash -LiteralPath $source).Hash -ne (Get-FileHash -LiteralPath $target).Hash) {
                throw "$($rel.Replace('/', '\')) does not match $($treeFiles[$rel])"
            }
        }
    }
    $uasPaths = @{}
    foreach ($e in $uasFiles) {
        foreach ($fam in $e.Families) {
            $rel = "$fam/$($e.Name)"
            $uasPaths[$rel] = $true
            if ($carriesUas -and -not (Test-Path -LiteralPath (Join-Path $Pkg $rel) -PathType Leaf)) {
                throw "missing UAS part file for this installer build: $rel"
            }
        }
    }
    $uasPaths[$uasCatalogRel] = $true
    $uasNames = @($uasFiles | ForEach-Object { $_.Name }) + @("rdcuas.cat")
    $releaseFaults = @(Test-ClassReleaseFiles $Pkg $classReleaseFiles)
    if ($releaseFaults.Count -gt 0) { throw ($releaseFaults -join "`r`n") }
    foreach ($rel in (Get-TreeFiles $Pkg)) {
        if ((Split-Path -Leaf $rel) -ieq "rdcumidm.inf") {
            throw "unexpected manufacturer MIDI INF: $rel"
        }
        if ($rel -like "tools/rdcutree/*" -and -not $treeFiles.Contains($rel)) {
            throw "unexpected USB Tree file in the package: $rel"
        }
        if ($uasNames -contains (Split-Path -Leaf $rel) -and
            (-not $carriesUas -or -not $uasPaths.ContainsKey($rel))) {
            throw "unexpected UAS part file for this installer build: $rel"
        }
        if (Test-ScopedSetup $Pkg $rel) { throw "legacy payload under ${ReleaseScope}: $rel (9x USB boot front end)" }
        if (Test-LegacyPayload $rel) { throw "legacy payload under ${ReleaseScope}: $rel" }
        if ($ReleaseScope -eq "98-up" -and $rel -like "*.inf") {
            $inf = [IO.File]::ReadAllText((Join-Path $Pkg $rel))
            if ($classInfHashes.ContainsKey($rel)) {
                # Scope limits installation. Preserve the released INF comments.
                $inf = $inf -replace '(?m);[^\r\n]*', ''
            }
            if ($inf -match '\b(Windows 95|Windows NT (?:3\.[015][01]?|4\.0)|rdc-winwdm)\b') {
                throw "legacy installation text in 98-up INF: $rel ($($Matches[0]))"
            }
        }
        if (Test-BootOnlyName $rel) { throw "boot-only path in ordinary staging: $rel" }
        if ($rel -ieq "nt-x64/rdcuxhci.cat") {
            # The BOOT catalog's DER attribute binds each member's whole
            # file, in addition to the SIP digest used by Setup.
            $encoding = [Text.Encoding]::GetEncoding(28591)
            $tag = $encoding.GetString([Text.Encoding]::BigEndianUnicode.GetBytes("RdcSha256"))
            $data = $encoding.GetString([IO.File]::ReadAllBytes((Join-Path $Pkg $rel)))
            if ($data.Contains($tag)) { throw "BOOT catalog in ordinary staging: $rel" }
        }
    }
    if (Test-Path -LiteralPath (Join-Path $Pkg "BOOT")) { throw "BOOT in ordinary staging" }
    Test-OfferTree $Pkg
    Test-SilentList $Pkg
    if ($ReleaseScope -ne "full") {
        foreach ($family in $families.Keys) {
            foreach ($name in $families[$family].Files.Keys) {
                if (-not (Test-Path -LiteralPath (Join-Path $Pkg "$family/$name") -PathType Leaf)) {
                    throw "$ReleaseScope requires $family/$name"
                }
            }
        }
        $images = @{
            "SETUP.EXE" = "x86\SETUP.EXE"
            "tools/rdcuinst/RDCUDI.EXE" = "win16\RDCUDI.EXE"
        }
        foreach ($name in @("RDCUINST", "RDCUWIZ", "RDCUSCR", "RDCUFIN")) {
            $images["tools/rdcuinst/$name.EXE"] = "x86\$name.EXE"
        }
        foreach ($name in @("RDCUIN64", "RDCUWZ64", "RDCUSC64", "RDCUFN64")) {
            $images["tools/rdcuinst/$name.EXE"] = "amd64\$name.EXE"
        }
        if ($ReleaseScope -eq "noboot") { $images["tools/rdcuinst/RDCUWZ31.EXE"] = "x86\RDCUWZ31.EXE" }
        foreach ($rel in $images.Keys) {
            $source = Join-Path $installerOut $images[$rel]
            $target = Join-Path $Pkg $rel
            if (-not (Test-Path -LiteralPath $target -PathType Leaf) -or
                -not (Test-Path -LiteralPath $source -PathType Leaf) -or
                (Get-FileHash -LiteralPath $source).Hash -ne (Get-FileHash -LiteralPath $target).Hash) {
                throw "$rel does not match the $ReleaseScope installer build at $installerOut"
            }
            if ($rel -match '(^|/)(setup|rdcuinst|rdcuin64|rdcuwiz|rdcuwz64|rdcuscr|rdcusc64)\.exe$') {
                Test-ScopedInstallerContent $Pkg $rel
            }
        }
        foreach ($rel in $installerText.Keys) {
            $target = Join-Path $Pkg $rel
            if (-not (Test-Path -LiteralPath $target -PathType Leaf) -or
                [IO.File]::ReadAllText($target) -cne (Get-InstallerText $rel)) {
                throw "$rel does not match the $ReleaseScope installer template"
            }
        }
    }
}

function Invoke-BootPackage([string[]]$Arguments) {
    $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
    $previous = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try {
        $lines = @(& $python -I (Join-Path $PSScriptRoot "boot-package.py") @Arguments --release-scope $ReleaseScope 2>&1 |
            ForEach-Object { "$_" })
        if ($LASTEXITCODE -ne 0) { throw ($lines -join "`n") }
        return $lines
    } finally {
        $ErrorActionPreference = $previous
    }
}

function Get-BootImages([string]$Boot) {
    foreach ($line in (Invoke-BootPackage @("images", "--boot", $Boot))) {
        $family, $name = $line -split " ", 2
        @{ Family = $family; Image = $name }
    }
}

function Test-BootTree([string]$Boot, [string]$Pkg, [string]$Flavour) {
    $argsBoot = @("check", "--root", $Root, "--boot", $Boot, "--package", $Pkg, "--flavour", $Flavour)
    if ($BootSignedX64 -ne "") { $argsBoot += "--signed" }
    Invoke-BootPackage $argsBoot | ForEach-Object { Write-Host $_ }
}

function New-BootTree([string]$Pkg, [string]$Boot, [string]$Flavour) {
    if ($BootInputs -eq "") {
        throw "BOOT requires -BootInputs (README, converter front ends and Windows Own manifest; full also needs the WDMHOST release)"
    }
    $inputs = (Resolve-Path -LiteralPath $BootInputs).Path
    $preflight = @("preflight", "--inputs", $inputs, "--root", $Root)
    Invoke-BootPackage $preflight | ForEach-Object { Write-Host $_ }
    $makecat = Get-Wdk71MakeCat -Root $Root -Wdk $Wdk
    if (-not (Test-Path -LiteralPath $makecat -PathType Leaf)) { throw "BOOT needs the WDK catalog builder at $makecat" }
    $private = Join-Path $Root ("out\ntboot\private-" + [Guid]::NewGuid().ToString("N"))
    $hosted = Join-Path $private "hosted"
    $providers = @{}
    $buildStages = @()
    foreach ($set in @("Full", "Ehci", "Xhci")) {
        $leaf = (Split-Path -Leaf $private) + "-" + $set
        $providers[$set] = Join-Path $private $leaf
        $buildStages += Join-Path $Root ("out\ntboot\stage\" + $leaf)
    }
    $powershell = (Get-Process -Id $PID).Path
    try {
        if (-not (Copy-TreeVerified (Join-Path $Pkg "nt3-4") $hosted "BOOT provider inputs")) { throw "cannot stage provider inputs" }
        # The provider build reads the connection manager files beside the rest.
        $hostedCm = Join-Path $hosted "cm"
        if (Test-Path -LiteralPath $hostedCm -PathType Container) {
            foreach ($cf in @(Get-ChildItem -LiteralPath $hostedCm -File -Recurse)) {
                if (Test-Path -LiteralPath (Join-Path $hosted $cf.Name)) { throw "BOOT provider inputs: $($cf.Name) is in nt3-4 and in $($cf.DirectoryName)" }
                Copy-Item -LiteralPath $cf.FullName -Destination $hosted
            }
            Remove-Item -LiteralPath $hostedCm -Recurse -Force
        }
        # The class files carried for NT 3.1 to 4.0 are in USBDRV\<class>\nt3-4\;
        # the provider build reads them beside the rest.
        foreach ($classDir in @(Get-ChildItem -LiteralPath (Join-Path $Pkg "USBDRV") -Directory -ErrorAction SilentlyContinue |
                                ForEach-Object { Join-Path $_.FullName "nt3-4" } | Where-Object { Test-Path -LiteralPath $_ -PathType Container })) {
            foreach ($cf in (Get-ChildItem -LiteralPath $classDir -File)) {
                if (Test-Path -LiteralPath (Join-Path $hosted $cf.Name)) { throw "BOOT provider inputs: $($cf.Name) is in nt3-4 and in $classDir" }
                Copy-Item -LiteralPath $cf.FullName -Destination $hosted
            }
        }
        foreach ($set in @("Full", "Ehci", "Xhci")) {
            & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "build-ntboot.ps1") `
                -Winwdm $hosted -Out $providers[$set] -Root $Root -ProviderSet $set
            if ($LASTEXITCODE -ne 0) { throw "BOOT $set provider build failed ($LASTEXITCODE)" }
        }

        $argsBoot = @("assemble", "--root", $Root, "--boot", $Boot, "--inputs", $inputs, "--package", $Pkg,
            "--flavour", $Flavour, "--makecat", (Resolve-Path -LiteralPath $makecat).Path,
            "--provider", $providers.Full, "--ehci-provider", $providers.Ehci,
            "--xhci-provider", $providers.Xhci, "--hosted", $hosted)
        if ($BootSignedX64 -ne "") { $argsBoot += @("--signed-x64", (Resolve-Path -LiteralPath $BootSignedX64).Path) }
        Invoke-BootPackage $argsBoot | ForEach-Object { Write-Host $_ }
        $images = Join-Path $Boot "IMAGES"
        Get-Content -LiteralPath (Join-Path $images "NTSETUP.TXT") | ForEach-Object { Write-Host $_ }
        $firstX86 = $null
        foreach ($entry in (Get-BootImages $Boot)) {
            $family = $entry.Family
            $image = Join-Path $images $entry.Image
            if ($family -eq "X86" -and $firstX86) {
                Copy-Item -LiteralPath $firstX86 -Destination $image
                continue
            }
            $mode = @()
            if ($family -eq "X64" -and $BootSignedX64 -ne "") { $mode += "-BootSigned" }
            $mediaOutput = @(& $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "make-f6-floppy.ps1") `
                -Package (Join-Path $Boot "SETUP-NT\$family") -Out $image -BootFamily $family -Root $Root @mode)
            if ($LASTEXITCODE -ne 0) { throw "BOOT $family image failed ($LASTEXITCODE): $($mediaOutput -join "`n")" }
            $mediaOutput | ForEach-Object { Write-Host $_ }
            if ($family -eq "X86") { $firstX86 = $image }
        }
        if ($CdI386 -ne "") {
            $local = Join-Path $Root "out\local\f6\$Flavour"
            New-Item -ItemType Directory -Path $local -Force | Out-Null
            $bootWdk = $makecat | Split-Path -Parent | Split-Path -Parent | Split-Path -Parent
            & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "make-f6-floppy.ps1") `
                -Package (Join-Path $Boot "SETUP-NT\X86") -Out (Join-Path $local "RDCUX86.IMG") `
                -BootFamily X86 -Root $Root -CdI386 $CdI386 -Wdk $bootWdk
            if ($LASTEXITCODE -ne 0) { throw "local X86 media assembly failed ($LASTEXITCODE)" }
        }
    } finally {
        foreach ($path in @($private) + $buildStages) {
            if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Recurse -Force }
        }
    }
}

function Write-DownloadZip {
    # Explicit entries keep '/' paths and ordinal order on PowerShell 5.1.
    param([string]$Dir, [string]$Zip, $Day)
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    if (Test-Path -LiteralPath $Zip) { Remove-Item -LiteralPath $Zip -Force }
    $archive = [System.IO.Compression.ZipFile]::Open($Zip, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($rel in (Get-TreeFiles $Dir)) {
            if ($null -eq $Day) {
                [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,
                    (Join-Path $Dir $rel.Replace('/', '\')), $rel, [System.IO.Compression.CompressionLevel]::Optimal)
                continue
            }
            $entry = $archive.CreateEntry($rel, [System.IO.Compression.CompressionLevel]::Optimal)
            # ZIP stores an offset-free calendar time. Set it before the
            # entry's local header is written by the Create-mode stream.
            $entry.LastWriteTime = [DateTimeOffset]::new($Day, [TimeSpan]::Zero)
            $inputFile = [IO.File]::OpenRead((Join-Path $Dir $rel.Replace('/', '\')))
            try {
                $outputEntry = $entry.Open()
                try { $inputFile.CopyTo($outputEntry) }
                finally { $outputEntry.Dispose() }
            } finally { $inputFile.Dispose() }
        }
    } finally { $archive.Dispose() }
}

function Test-DownloadZip {
    # Names are case-sensitive, unique and in tree order; bytes include sums.
    param([string]$Dir, [string]$Zip, [string]$Label, $Day)
    if (-not (Test-Path -LiteralPath $Zip -PathType Leaf)) { Fail "${Label}: zip is missing: $Zip"; return $false }
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = $null
    $ok = $true
    try {
        $archive = [System.IO.Compression.ZipFile]::OpenRead($Zip)
        $files = @(Get-TreeFiles $Dir)
        if ($archive.Entries.Count -ne $files.Count) { Fail "${Label}: zip entry count differs from the tree"; $ok = $false }
        $i = 0
        foreach ($entry in $archive.Entries) {
            if ($entry.FullName -match '(^|[/\\])EXTDRV([/\\]|$)') {
                Fail "$($Label): EXTDRV is forbidden in the zip: $($entry.FullName)"
                $ok = $false
            }
            if ($null -ne $Day -and $entry.LastWriteTime.DateTime -ne $Day) {
                Fail "${Label}: zip entry timestamp differs from the cut date at midnight: $($entry.FullName)"
                $ok = $false
            }
            if (Test-LegacyPayload $entry.FullName) { Fail "$($Label): legacy zip payload under ${ReleaseScope}: $($entry.FullName)"; $ok = $false }

            if ($i -ge $files.Count -or $entry.FullName -cne $files[$i]) {
                Fail "${Label}: zip entry name or order differs from the tree: $($entry.FullName)"
                $ok = $false
            } else {
                $stream = $entry.Open()
                $sha = [System.Security.Cryptography.SHA256]::Create()
                try { $hash = [System.BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '') }
                finally { $sha.Dispose(); $stream.Dispose() }
                $path = Join-Path $Dir $files[$i].Replace('/', '\')
                if ($hash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash) {
                    Fail "${Label}: zip entry hash differs from the tree: $($entry.FullName)"
                    $ok = $false
                }
            }
            $i++
        }
    } catch { Fail "${Label}: zip cannot be read: $_"; $ok = $false }
    finally { if ($null -ne $archive) { $archive.Dispose() } }
    return $ok
}

function Test-DownloadImages {
    param([string]$Dir, [string]$Flavour, [switch]$Build)
    $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
    $images = Join-Path $Root "out\dl\f6\$Flavour"
    $options = @("--package", $Dir, "--root", $Root, "--kit-images", $images, "--version", (Get-WindowsVersion $Root), "--allow-unsigned")
    if ($Build) { $options += @("--make-images", "--powershell", (Get-Process -Id $PID).Path) }
    # A native diagnostic in a hosted runspace must still reach the download log.
    $savedErrorAction = $ErrorActionPreference
    try {
        $ErrorActionPreference = "Continue"
        & $python -I (Join-Path $PSScriptRoot "check-f6-oem.py") @options 2>&1 |
            ForEach-Object { Write-Host "$_" }
    } finally {
        $ErrorActionPreference = $savedErrorAction
    }
    if ($LASTEXITCODE -ne 0) { Fail "download base ${Flavour}: F6 images failed"; return $false }
    return $true
}

function New-Download {
    param([string]$Flavour)
    $pkg = Join-Path $Root ("out\pkg\" + $Flavour)
    $dst = Join-Path $Root ("out\dl\base\" + $Flavour)
    $zip = Get-DownloadZip $Flavour
    $label = "download base $Flavour"
    Write-Step "download base, flavour $($Flavour): out\dl\base\$Flavour"
    if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
    $ok = Copy-TreeVerified $pkg $dst $label
    if ($ok) {
        try {
            Test-NormalTree $pkg
            if ($ReleaseScope -eq "full" -and $NoFloppy) {
                if ($Release -or $CdI386 -ne "" -or $BootSignedX64 -ne "") {
                    throw "-NoFloppy stages a developer partial package and cannot make a complete release base zip"
                }
            } elseif ($ReleaseScope -eq "full") {
                New-BootTree $pkg (Join-Path $dst "BOOT") $Flavour
            }
        } catch {
            Fail "${label}: $_"
            $ok = $false
        }
    }
    if (-not $ok) {
        if (Test-Path -LiteralPath $dst) { Remove-Item -LiteralPath $dst -Recurse -Force }
        return
    }
    if (-not (Write-DownloadSums $dst $label)) { return }
    if (-not (Test-DownloadTree $dst $pkg $label $Flavour)) { return }
    $tmp = "$zip.tmp"
    try {
        Write-DownloadZip $dst $tmp $releaseDay
        if (-not (Test-DownloadZip $dst $tmp $label $releaseDay)) { return }
        Move-Item -LiteralPath $tmp -Destination $zip
        if (-not (Test-DownloadImages $dst $Flavour -Build)) {
            Remove-Item -LiteralPath $zip -Force
            return
        }
    } catch {
        Fail "${label}: zip could not be made: $_"
        if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
        return
    } finally {
        if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Force }
    }
    if (Test-Path -LiteralPath $zip) {
        $n = @(Get-TreeFiles $dst).Count
        Write-Ok "out\dl\base\$($Flavour): $n file(s), SHA256.TXT and zip checked, the package's bytes"
    }
}

function Test-Downloads {
    foreach ($fl in $Flavour) {
        $pkg = Join-Path $Root ("out\pkg\" + $fl)
        $dst = Join-Path $Root ("out\dl\base\" + $fl)
        $label = "download base $fl"
        if (-not (Test-Path -LiteralPath $dst -PathType Container)) { Fail "$($Label): $dst is not there"; continue }
        $ok = Test-DownloadTree $dst $pkg $label $fl
        if (-not (Test-DownloadZip $dst (Get-DownloadZip $fl) $label $releaseDay)) { $ok = $false }
        if (-not (Test-DownloadImages $dst $fl)) { $ok = $false }
        if ($ok) { Write-Ok "out\dl\base\$($fl): SHA256.TXT and zip checked, the package's bytes" }
    }
}

# A downloads-only run reads an existing build and the function-driver pin.
# A check run makes nothing.
$downloadClassPin = if ($classReleaseFiles.Count -gt 0) {
    if ($ClassDir -eq "") { $ClassDir = if (($fdEnv = Get-FunctionDriversEnvDir)) { $fdEnv } else { Join-Path $Root "..\rdc-usb-function-drivers" } }
    if (-not (Test-Path -LiteralPath $ClassDir -PathType Container)) {
        Write-Err "No function-drivers checkout at $ClassDir (use -ClassDir to check the release inventory)"
        exit 1
    }
    $ClassDir = (Resolve-Path -LiteralPath $ClassDir).Path
    if ($DownloadsOnly -or $CheckDownloads) { $classPin } else { $expectedClass }
}
# A tree with a release inventory must use it for base packaging.
if ($classReleaseFiles.Count -eq 0 -and
    (Test-Path -LiteralPath (Join-Path $Root "scripts/class-release-files.sha256") -PathType Leaf)) {
    Write-Err "No released function-driver inventory matches the selected pin"
    exit 1
}
$carriesUas = $false
# Build the installer for the selected scope before packaging. A stale
# installer built with a different declaration can disagree with the
# package inventory. Refuse an unreadable or ambiguous declaration.
try {
    $carriesUas = Get-PackageUasPart $Root
} catch {
    Write-Err "$_"
    exit 1
}
# UAS follows the installer declaration for both source and release files.
if (-not $carriesUas) { Remove-ClassReleaseUas $classReleaseFiles }
# Check the pin itself before copying, including when checking a ready folder.
$inventoryPin = if ($DownloadsOnly -or $CheckDownloads) { $downloadClassPin } else { $expectedClass }
if ($classReleaseFiles.Count -gt 0 -and $inventoryPin) {
    $sources = @($classReleaseFiles.Values | ForEach-Object { "releases/$($_.Source)" } | Sort-Object -Unique)
    $entries = @(& git -C $ClassDir ls-tree -r --name-only $inventoryPin -- releases)
    if ($LASTEXITCODE -ne 0) {
        Write-Err "Cannot read releases/ at function-driver pin $inventoryPin"
        exit 1
    }
    foreach ($source in $sources) {
        if ($source -cnotin $entries) {
            Write-Err "Function-driver pin $inventoryPin lacks $source"
            exit 1
        }
    }
}
$classInfHashes = Get-ClassReleaseInfHashes $classReleaseFiles

if ($CheckDownloads) {
    if ($ReleaseScope -eq "full" -and $NoFloppy -and $Release) {
        Write-Err "-NoFloppy cannot check a complete release base zip"
        exit 1
    }
    Test-Downloads
    if ($failed -ne 0) { Write-Err "$failed download fault(s)"; exit 1 }
    exit 0
}
if ($DownloadsOnly) {
    foreach ($fl in $Flavour) {
        New-Download $fl
    }
    if ($failed -ne 0) { Write-Err "$failed download fault(s)"; exit 1 }
    exit 0
}

# The webcam driver (design record 0062, section 9.1): rdcuvdu.inf and the
# one image it names, rdcuvdu.sys, from scripts\build-class.ps1's
# out\class\video where the class pin has made them, both or neither, in
# USBDRV\video\98-me and USBDRV\video\nt-x86, for x86 alone, so
# in no other folder. The optional standalone viewer requires both files
# and is carried for users to run directly from the package.
$vdFamilies = @("98-me", "nt-x86")
$vdSrc = Join-Path $Root "out\class\video"
$vdViewer = Test-Path -LiteralPath (Join-Path $vdSrc "rdcucam.exe") -PathType Leaf
$vdInfPresent = Test-Path -LiteralPath (Join-Path $vdSrc "rdcuvdu.inf") -PathType Leaf
$vdMade = $vdInfPresent
$vdImage = @()
if ($vdMade) {
    $vdImage = @(Get-NamedFiles $vdSrc "x86")
    if ($vdImage.Count -ne 1 -or $vdImage[0] -ine "rdcuvdu.sys") {
        Fail "out\class\video\rdcuvdu.inf names $($vdImage -join ', ') in [SourceDisksFiles], not the one image rdcuvdu.sys the installer's table names"
        $vdMade = $false
    }
} elseif (-not $vdViewer) {
    Write-Host "USBDRV\video\98-me\, USBDRV\video\nt-x86\: the webcam driver is not carried: out\class\video holds no rdcuvdu.inf (the class pin has not made it)"
}
if ($vdViewer -and (-not $vdInfPresent -or ($vdMade -and -not (Test-Path -LiteralPath (Join-Path $vdSrc "rdcuvdu.sys") -PathType Leaf)))) {
    Fail "out\class\video\rdcucam.exe requires rdcuvdu.inf and rdcuvdu.sys"
    $vdMade = $false
}

# The storage and UAS binaries (design records 0072 and 0144; roadmap tasks
# 8.9 and 11.26) come from scripts\build-class.ps1. Storage rows name their
# out\class\<driver> folder. UAS rows use out\basic\uas. Sub selects the
# architecture subfolder ("" for files in the driver folder itself).
# The release pin uses published files and generates a receipt over their
# bytes. Other receipt-capable pins carry the receipt made by their build.
$binFiles = @(
    @{ Driver = "msc"; Name = "rdcumsc.sys";  Families = @("98-me"); Sub = "" }
    @{ Driver = "msc"; Name = "rdcumsc.inf";  Families = @("98-me"); Sub = "" }
    @{ Driver = "msc"; Name = "rdcumsio.pdr"; Families = @("98-me"); Sub = "" }
    @{ Driver = "msc"; Name = "rdcumsio.inf"; Families = @("98-me"); Sub = "" }
)
if ($msBootReceipt -and $classReleaseFiles.Count -eq 0) {
    $binFiles += @{ Driver = "msc"; Name = "RDCUMSBT.TXT"; Families = @("98-me"); Sub = "" }
}
if ($carriesUas) { $binFiles += $uasFiles }

foreach ($fl in $Flavour) {
    $pkg = Join-Path $Root "out\pkg\$fl"
    Write-Step "packages, flavour ${fl}: out\pkg\$fl"
    if (Test-Path -LiteralPath $pkg) { Remove-Item -LiteralPath $pkg -Recurse -Force }
    $blocked = $false
    foreach ($arch in @("x86", "amd64")) {
        $pending = Join-Path $Root "out\wdm\$arch\$fl\rdcuxhci.pending"
        if (Test-Path -LiteralPath $pending) {
            Fail "${arch} ${fl}: xHCI output has a pending rebuild ($pending); rebuild before packaging"
            $blocked = $true
        }
    }
    $componentMarkers = @("out\ehci\x86\$fl\rdcuehci.pending")
    if ($markCarried) { $componentMarkers += @("out\wdm\mark\x86\rdcumark.pending", "out\wdm\mark\amd64\rdcumark.pending") }
    if ($ReleaseScope -ne "98-up") { $componentMarkers += "out\usbd\x86\rdcuusbd.pending" }
    foreach ($path in $componentMarkers) {
        $pending = Join-Path $Root $path
        if (Test-Path -LiteralPath $pending) {
            Fail "${fl}: output has a pending rebuild ($pending); rebuild before packaging"
            $blocked = $true
        }
    }
    if ($blocked) { continue }
    New-Item -ItemType Directory -Path $pkg | Out-Null
    # Windows INFs use the date from the staged x86 host INF. The released
    # function-driver pin supplies its own DriverVer date and INF bytes.
    $pkgDate = $null
    $xinf = Join-Path $Root "out\wdm\x86\$fl\rdcuxhci.inf"
    if (Test-Path -LiteralPath $xinf -PathType Leaf) {
        foreach ($l in [System.IO.File]::ReadAllLines($xinf)) {
            if ($l -match '^\s*DriverVer\s*=\s*([0-9]{2}/[0-9]{2}/[0-9]{4})\s*,') { $pkgDate = $Matches[1]; break }
        }
    }
    foreach ($fam in $families.Keys) {
        $spec = $families[$fam]
        $dst = Join-Path $pkg $fam
        New-Item -ItemType Directory -Path $dst | Out-Null
        $build = Join-Path $Root ("out\wdm\{0}\{1}" -f $spec.Arch, $fl)
        foreach ($name in $spec.Files.Keys) {
            if (-not (Test-ShortName $name)) { Fail "${fam}\${name}: not an 8.3 name"; continue }
            $from = $spec.Files[$name]
            $src = if ($from.StartsWith("out:")) { Join-Path $build $from.Substring(4) }
                   elseif ($from.StartsWith("ehci:")) { Join-Path (Join-Path $Root ("out\ehci\{0}\{1}" -f $spec.Arch, $fl)) $from.Substring(5) }
                   else { Join-Path $Root ("src\wdm\" + $from.Substring(4)) }
            if (-not (Test-Path -LiteralPath $src -PathType Leaf)) { Fail "${fam}\${name}: its source $src is not there (build src\wdm and src\wdm\ehci first)"; continue }
            $to = Join-Path $dst $name
            Copy-Item -LiteralPath $src -Destination $to
            if ((Get-FileHash -Algorithm SHA256 -LiteralPath $src).Hash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $to).Hash) {
                Fail "${fam}\${name}: the copy differs from $src"
            }
        }
        if ($fam -eq "98-me" -and (Test-Path -LiteralPath $xinf -PathType Leaf)) {
            try {
                $encoding = [Text.Encoding]::GetEncoding(28591)
                $text = Get-FirstEditionInf ($encoding.GetString([IO.File]::ReadAllBytes($xinf)))
                $target = Join-Path $pkg $firstEditionInf
                New-Item -ItemType Directory -Path (Split-Path -Parent $target) | Out-Null
                [IO.File]::WriteAllBytes($target, $encoding.GetBytes($text))
            } catch { Fail "$_" }
        }
        $rows = @($classFiles) + @($binFiles) + @(Get-ClassReleaseOffers $classReleaseFiles)
        if ($classReleaseFiles.Count -gt 0 -or
            (Test-Path -LiteralPath (Join-Path $Root "out\class\msc\rdcumsc.sys") -PathType Leaf)) {
            $rows += $storageExtra
        }
        if ($vdMade) {
            $rows += @($videoFiles | Where-Object { -not $_.ContainsKey("Viewer") -or $vdViewer })
        }
        foreach ($e in @($rows | Where-Object { $_.Families -contains $fam })) {
            $name = $e.Name
            $folder = if ($e.ContainsKey("Kind")) { Get-OfferDir $e.Kind $fam } else { $fam }
            $rel = "$folder\$name"
            $to = Join-Path $pkg $rel
            if (-not (Test-ShortName $name)) { Fail "${rel}: not an 8.3 name"; continue }
            if (Test-Path -LiteralPath $to) { Fail "${rel}: the name is in the folder twice"; continue }
            $from = if ($e.ContainsKey("Source")) { $e.Source }
                    elseif ($e["Kind"] -eq "video") { "out\class\video\$name" }
                    elseif ($e["Uas"]) { Join-Path (Join-Path "out\basic\uas" $e.Sub) $name }
                    else { Join-Path (Join-Path "out\class\$($e.Driver)" $e.Sub) $name }
            $src = if ($e.ContainsKey("Source")) { Join-Path $ClassDir $from } else { Join-Path $Root $from }
            $src = Get-ClassPackageSource $rel $src
            New-Item -ItemType Directory -Path (Split-Path -Parent $to) -Force | Out-Null
            if (-not (Copy-PackageFile $src $to $rel "the pinned function-drivers checkout or scripts\build-class.ps1 supplies it")) { continue }
            if ($name -like "*.inf") {
                $inf = [IO.File]::ReadAllText($to)
                if ($e.Name -ine 'rdcuvdu.inf' -and ($inf -notmatch '(?im)^\s*;\s*SPDX-License-Identifier:\s*\S' -or
                    $inf -notmatch '(?im)^\s*;\s*Copyright\b')) {
                    Fail "${rel}: $from carries no SPDX-License-Identifier line or no Copyright line"
                }
                $releasedInf = $classInfHashes.ContainsKey($rel.Replace('\', '/'))
                if (-not $releasedInf) {
                    if ($null -ne $pkgDate) {
                        [IO.File]::WriteAllText($to, (Set-DriverVerDate $inf $pkgDate $Root), [Text.Encoding]::ASCII)
                    }
                    if (($fam -eq "98-me" -and $name -notin @("rdcumsc.inf", "rdcumsio.inf")) -or
                        $e["Kind"] -eq "video") { Update-ScopedInfComments $to }
                }
            }
            $note = ""
            if ($e.ContainsKey("Set")) {
                $releaseFile = $classReleaseFiles[$rel.Replace('\', '/')]
                $notePath = if ($null -ne $releaseFile) { "releases/$($releaseFile.Source)" } else { $from }
                $note = "  rdc-usb-function-drivers $notePath, $($e.Set) set"
            }
            Write-Host ("  {0}  {1} bytes  {2}{3}" -f $rel, (Get-Item -LiteralPath $to).Length, (Get-FileHash -LiteralPath $to).Hash.ToLowerInvariant(), $note)
        }
        if ($fam -eq "98-me") {
            try {
                if ($msBootReceipt -and $classReleaseFiles.Count -gt 0) {
                    $receipt = Get-MsBootReceipt $dst $expectedClass
                    [IO.File]::WriteAllText((Join-Path $dst "RDCUMSBT.TXT"), $receipt, [Text.Encoding]::ASCII)
                }
                if ($msBootReceipt) { Confirm-MsBootReceipt $dst $expectedClass }
                if ($ReleaseScope -eq "98-up" -and $classInfHashes.Count -eq 0) {
                    foreach ($name in @("rdcumsc.inf", "rdcumsio.inf")) {
                        $path = Join-Path $dst $name
                        if (Test-Path -LiteralPath $path -PathType Leaf) { Update-ScopedInfComments $path }
                    }
                }
                if ($msBootReceipt -and $ReleaseScope -eq "98-up" -and $classInfHashes.Count -eq 0) {
                    $receipt = Get-MsBootReceipt $dst $expectedClass
                    [IO.File]::WriteAllText((Join-Path $dst "RDCUMSBT.TXT"), $receipt, [Text.Encoding]::ASCII)
                }
            } catch { Fail "98-me storage boot receipt: $_" }
        }
        if (-not (Test-Path -LiteralPath (Join-Path $dst "rdcuxhci.inf"))) { continue }
        foreach ($n in (Get-NamedFiles $dst $spec.Arch)) {
            if (-not (Test-Path -LiteralPath (Join-Path $dst $n) -PathType Leaf)) {
                # The 98 SE and ME folder holds no helper: the INF names it for
                # its NT sections alone, which 98 SE and ME never read.
                if ($fam -eq "98-me" -and $n -ieq "rdcuhlpr.sys") { continue }
                Fail "${fam}: its INF or txtsetup.oem names $n, which is not in the folder"
            }
        }
        foreach ($f in (Get-ChildItem -LiteralPath $dst -File)) {
            $from = @($classFiles | Where-Object { $_.Name -ieq $f.Name -and $_.Families -contains $fam })
            $note = if ($from.Count -gt 0) { "  rdc-usb-function-drivers $($from[0].Source), $($from[0].Set) set" } else { "" }
            Write-Host ("  {0}\{1}  {2} bytes  {3}{4}" -f $fam, $f.Name, $f.Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant(), $note)
        }
    }
    # UAS, gamepad, MIDI, audio and serial retain their pinned x64 signatures.
    # Their shared certificate belongs to USBDRV, outside the family folders;
    # the UAS catalog is in nt-x64\ beside rdcuas.inf.
    $releaseExtras = @(Get-ClassReleaseCertificatePath $classReleaseFiles)
    if ($classReleaseFiles.ContainsKey($uasCatalogRel)) { $releaseExtras += $uasCatalogRel }
    foreach ($rel in $releaseExtras) {
        $to = Join-Path $pkg $rel
        New-Item -ItemType Directory -Path (Split-Path -Parent $to) -Force | Out-Null
        [void](Copy-PackageFile (Get-ClassPackageSource $rel "") $to $rel "the pinned function-driver release supplies it")
    }

    # The older systems' folders, 95\ and nt3-4\ (design record 0053, section 11;
    # maintainers: "95\ and nt3-4\ (Recommended)"): built flat in a staging
    # folder with the NT 3.1 OEMSETUP.INF in nt31\. Each file goes where
    # the installer's table says.
    if ($ReleaseScope -ne "98-up") {
        $wwDst = Join-Path $pkg "older-stage"
        New-Item -ItemType Directory -Path $wwDst | Out-Null
        $wwDate = $pkgDate
        if ($null -eq $wwDate) {
            Fail "95 and nt3-4: no DriverVer date in $xinf, this flavour's rdcuxhci.inf, to write into the older systems' INFs (build src\wdm first)"
        } else {
            $wwClass = @{}
            $wwStgSer = @{}
            # The class files the installer's table names for 95\ and nt3-4\ (design
            # record 0071): a row for one the pin did not make is skipped, as a
            # part not carried is, not a fault.
            $wwClassNames = @("rdcuhdu.inf", "rdcuhdu.sys", "hidclass.sys",
                              "rdcuauwn.inf", "rdcuaud.sys", "rdcumdwn.inf", "rdcumidi.sys",
                              "rdcuprnw.inf", "rdcuprn.sys", "rdcuprmn.dll",
                              "rdcumscw.inf", "rdcumsc.sys", "rdcuserw.inf",
                              "rdcuser.sys", "rdcusrpd.vxd", "rdcumsiw.inf", "rdcumsio.pdr",
                              "rdcuau95.inf", "rdcumd95.inf")
            foreach ($e in $wwFiles) {
                if ($e.Contains("Part") -and -not $wwCarried[$e.Part]) { continue }
                $name = $e.Name
                if (@($name.Split('\') | Where-Object { -not (Test-ShortName $_) }).Count -ne 0) {
                    Fail "$(Get-OlderLabel $name): not an 8.3 name"; continue
                }
                $to = Join-Path $wwDst $name
                if (Test-Path -LiteralPath $to) { Fail "$(Get-OlderLabel $name): the name is in the folder twice"; continue }
                $kind, $file = $e.From -split ":", 2
                if ($kind -in "inf", "netinf") {
                    $src = Join-Path $Root $file
                    if (-not (Test-Path -LiteralPath $src -PathType Leaf)) { Fail "$(Get-OlderLabel $name): its source $src is not there"; continue }
                    $text = [System.IO.File]::ReadAllText($src, [System.Text.Encoding]::ASCII)
                    if ($kind -eq "inf" -and -not $text.Contains("@DRIVERVER_DATE@")) { Fail "$(Get-OlderLabel $name): $file holds no @DRIVERVER_DATE@"; continue }
                    if ($e.Contains("Part") -and $e.Part -eq "net95") {
                        $text = $text -ireplace 'rdcunet95(?=\.(sys|inf)\b)', 'rdcun95'
                    }
                    New-Item -ItemType Directory -Path (Split-Path -Parent $to) -Force | Out-Null
                    [System.IO.File]::WriteAllText($to, (Set-DriverVerDate $text $wwDate $Root), [System.Text.Encoding]::ASCII)
                    continue
                }
                $src = switch ($kind) {
                    "out"  { Join-Path $Root ("out\wdm\x86\{0}\{1}" -f $fl, $file) }
                    "ehci" { Join-Path $Root ("out\ehci\x86\{0}\{1}" -f $fl, $file) }
                    "cm"   { Join-Path $Root ("out\wdm\x86\{0}\cm\{1}" -f $fl, $file) }
                    "net"  { Join-Path $Root ("out\wdm\x86\{0}\ndisn\{1}" -f $fl, $file) }
                    "usbd" { Join-Path $Root "out\usbd\x86\$file" }
                    "pages" { Join-Path $Root "out\pages\win16\$file" }
                    "vxd" {
                        if ($fl -eq "qemu") { Join-Path $Root "out\vxd\x86\qemu\$file" }
                        else { Join-Path $Root "out\vxd\x86\$file" }
                    }
                }
                [void](Copy-PackageFile $src $to (Get-OlderLabel $name) "build the bus drivers, USB stand-in and property-page provider first")
            }
            # rdc-usb-function-drivers' HID minidriver and its HID class stand-in,
            # when the class pin has made them (scripts\build-class.ps1): the
            # minidriver's INF, already dated there, and the one image the INF
            # names, both or neither, and hidclass.sys, the stand-in the
            # minidriver imports HidRegisterMinidriver from (design record 0023,
            # section 2.5; question 1209), which no INF copies and the installer
            # places. The minidriver cannot load without the stand-in, so it is
            # carried only together with it; the stand-in alone is a complete
            # class driver and is carried on its own.
            $hc = Join-Path $Root "out\class\hidclass\hidclass.sys"
            $hcMade = Test-Path -LiteralPath $hc -PathType Leaf
            $hm = Join-Path $Root "out\class\hidmini"
            $hmInf = Join-Path $hm "rdcuhdu.inf"
            $hmMade = Test-Path -LiteralPath $hmInf -PathType Leaf
            if ($hmMade) {
                if (-not $hcMade) {
                    Write-Host "95 and nt3-4: rdc-usb-function-drivers' HID minidriver is not carried: out\class\hidmini holds rdcuhdu.inf but its HID class stand-in, out\class\hidclass\hidclass.sys, is not built (scripts\build-class.ps1 must make both)"
                } else {
                    $hmImage = @(Get-NamedFiles $hm "x86")
                    if ($hmImage.Count -ne 1) {
                        Fail "95 and nt3-4: out\class\hidmini\rdcuhdu.inf names $($hmImage.Count) file(s) in [SourceDisksFiles], not one image"
                    } else {
                        foreach ($name in @("rdcuhdu.inf", $hmImage[0])) {
                            if (-not (Test-ShortName $name)) { Fail "$(Get-OlderLabel $name): not an 8.3 name"; continue }
                            $to = Join-Path $wwDst $name
                            if (Test-Path -LiteralPath $to) { Fail "$(Get-OlderLabel $name): the name is in the folder twice"; continue }
                            if (Copy-PackageFile (Join-Path $hm $name) $to (Get-OlderLabel $name) "scripts\build-class.ps1 makes it where the class pin holds the minidriver") { $wwClass[$name.ToLowerInvariant()] = "out\class\hidmini" }
                        }
                    }
                }
            } else {
                Write-Host "95 and nt3-4: rdc-usb-function-drivers' HID minidriver is not carried: out\class\hidmini holds no rdcuhdu.inf (the class pin has not made it)"
            }
            if ($hcMade) {
                $to = Join-Path $wwDst "hidclass.sys"
                if (Test-Path -LiteralPath $to) { Fail "$(Get-OlderLabel "hidclass.sys"): the name is in the folder twice" }
                elseif (Copy-PackageFile $hc $to (Get-OlderLabel "hidclass.sys") "scripts\build-class.ps1 makes it") { $wwClass["hidclass.sys"] = "out\class\hidclass" }
            } else {
                Write-Host "95 and nt3-4: rdc-usb-function-drivers' HID class stand-in is not carried: out\class\hidclass holds no hidclass.sys"
            }
            # rdc-usb-function-drivers' storage and serial front ends and their INFs
            # of this repository, when the class pin has made them (design record
            # 0071; roadmap tasks 25.5 and 17.1): each INF, dated by
            # scripts\build-class.ps1, and the one image it names, both or
            # neither. Their images import kernel and HAL names alone, so they are
            # held to scripts\imports\systems-winwdm.list below, not skipped as
            # the minidriver is (which imports hidclass.sys).
            foreach ($e in @(
                @{ Inf = "rdcumscw.inf"; Dir = "out\class\msc" },
                @{ Inf = "rdcuserw.inf"; Dir = "out\class\serial" }
            )) {
                $infPath = Join-Path $Root ($e.Dir + "\" + $e.Inf)
                if (-not (Test-Path -LiteralPath $infPath -PathType Leaf)) {
                    Write-Host "95 and nt3-4: rdc-usb-function-drivers' $($e.Inf) is not carried: $($e.Dir) holds no $($e.Inf) (the class pin has not made it)"
                    continue
                }
                # The one image this INF names (its own [SourceDisksFiles]
                # alone: the storage folder also holds the port driver pair's
                # rdcumsio.inf for the Windows 98 package).
                $imLines = [System.IO.File]::ReadAllLines($infPath)
                $im = @()
                foreach ($sf in @("SourceDisksFiles", "SourceDisksFiles.x86")) {
                    foreach ($l in (Get-IniSection $imLines $sf)) {
                        $im += Get-IniValue (($l -split "=")[0])
                    }
                }
                $im = @($im | Sort-Object -Unique)
                if ($e.Inf -eq "rdcuserw.inf" -and $windowsVersion -ge [version]"0.2.0.0") {
                    $portRel = "USBDRV/serial/98-me/rdcusrpd.vxd"
                    if (-not $classReleaseFiles.ContainsKey($portRel)) {
                        Fail "serial/95: missing rdcusrpd.vxd in the pinned function-driver release"
                        continue
                    }
                    if ($im.Count -eq 1 -and $im[0] -ieq "rdcuser.sys") {
                        $port = Get-ClassPackageSource $portRel ""
                        if (Copy-PackageFile $port (Join-Path $wwDst "rdcusrpd.vxd") (Get-OlderLabel "rdcusrpd.vxd") "pinned function-driver release") {
                            $wwStgSer["rdcusrpd.vxd"] = $portRel
                        }
                    }
                }
                if ($im.Count -ne 1 -or ($e.Inf -eq "rdcuserw.inf" -and $im[0] -ine "rdcuser.sys")) {
                    Fail "95 and nt3-4: $($e.Dir)\$($e.Inf) names $($im.Count) file(s) in [SourceDisksFiles], not one image"
                } else {
                    foreach ($name in @($e.Inf, $im[0])) {
                        if (-not (Test-ShortName $name)) { Fail "$(Get-OlderLabel $name): not an 8.3 name"; continue }
                        $to = Join-Path $wwDst $name
                        if (Test-Path -LiteralPath $to) { Fail "$(Get-OlderLabel $name): the name is in the folder twice"; continue }
                        if (Copy-PackageFile (Join-Path $Root ($e.Dir + "\" + $name)) $to (Get-OlderLabel $name) "scripts\build-class.ps1 makes it where the class pin holds the front end") { $wwStgSer[$name.ToLowerInvariant()] = $e.Dir }
                    }
                }
            }

            if ($windowsVersion -ge [version]"0.2.0.0") {
                $serial95 = @{}
                foreach ($path in (Get-ClassSerialPaths "95")) {
                    $leaf = Split-Path -Leaf $path
                    if ($wwStgSer.ContainsKey($leaf)) { $serial95[$path] = $true }
                }
                if (-not (Test-ClassSerialSet $serial95 $windowsVersion "95")) {
                    Fail "serial/95: invalid serial set (rdcuserw.inf, rdcuser.sys, rdcusrpd.vxd)"
                }
            }

            # Record 0097: shared checked images with separate NT and 95 input INFs.
            $avDir = Join-Path $Root "out\class\ntav"
            $avSet = @("rdcuauwn.inf", "rdcuaud.sys", "rdcumdwn.inf", "rdcumidi.sys")
            $avCount = @($avSet | Where-Object { Test-Path -LiteralPath (Join-Path $avDir $_) -PathType Leaf }).Count
            $avStamp = Join-Path $avDir "class.commit"
            if ($avCount -ne 0 -or (Test-Path -LiteralPath $avStamp)) {
                if ($avCount -ne $avSet.Count -or
                    -not (Test-Path -LiteralPath $avStamp -PathType Leaf) -or
                    (Get-Content -LiteralPath $avStamp -Raw).Trim() -cne $expectedClass) {
                    Fail "95 and nt3-4: incomplete audio and MIDI set or wrong class commit; run build-class.ps1"
                } else {
                    $avImages = @((Join-Path $avDir "rdcuaud.sys"), (Join-Path $avDir "rdcumidi.sys"))
                    & (Join-Path $PSScriptRoot "check-imports.ps1") -Root $Root -Path $avImages
                    if ($LASTEXITCODE -ne 0) {
                        Fail "95 and nt3-4: hosted audio and MIDI import check failed"
                    } else {
                        foreach ($name in $avSet) {
                            $to = Join-Path $wwDst $name
                            if (Test-Path -LiteralPath $to) { Fail "$(Get-OlderLabel $name): duplicate"; continue }
                            if (Copy-PackageFile (Join-Path $avDir $name) $to (Get-OlderLabel $name) "build the hosted audio and MIDI set first") {
                                $wwStgSer[$name] = "out\class\ntav"
                            }
                        }
                        # The Windows 95 INFs, in USBDRV\audio\95\ and
                        # USBDRV\midi\95\ with the image each names; the images
                        # are the staged ones above.
                        foreach ($name in @("rdcuau95.inf", "rdcumd95.inf")) {
                            $source = Join-Path $Root "src\wdm\class\$name"
                            $to = Join-Path $wwDst $name
                            if (Test-Path -LiteralPath $to) { Fail "$(Get-OlderLabel $name): duplicate"; continue }
                            $text = [IO.File]::ReadAllText($source, [Text.Encoding]::ASCII)
                            [IO.File]::WriteAllText($to, (Set-DriverVerDate $text $wwDate $Root), [Text.Encoding]::ASCII)
                            $wwStgSer[$name] = "src\wdm\class"
                        }
                    }
                }
            }
            # Record 0082: the monitor belongs to the older printer set only.
            $prnDir = Join-Path $Root "out\class\printer"
            $prnSet = @("rdcuprnw.inf", "rdcuprn.sys", "rdcuprmn.dll")
            $prnCount = @($prnSet | Where-Object { Test-Path -LiteralPath (Join-Path $prnDir $_) -PathType Leaf }).Count
            $prnCapability = @(& git -C $ClassDir ls-tree --name-only $expectedClass -- "docs/design/0058-printer-older-systems.md")
            if ($prnCount -ne 0 -and $prnCapability.Count -eq 0) {
                Fail "95 and nt3-4: the selected class commit has no older printer route; rebuild against the selected commit"
            } elseif ($prnCount -ne 0 -and $prnCount -ne 3) {
                Fail "95 and nt3-4: rdcuprnw.inf, rdcuprn.sys and rdcuprmn.dll must be all three or none"
            } elseif ($prnCount -eq 3) {
                foreach ($name in $prnSet) {
                    $to = Join-Path $wwDst $name
                    if (Test-Path -LiteralPath $to) { Fail "$(Get-OlderLabel $name): duplicate"; continue }
                    if (Copy-PackageFile (Join-Path $prnDir $name) $to (Get-OlderLabel $name) "build the printer set first") {
                        $wwStgSer[$name] = "out\class\printer"
                    }
                }
            }
            # The storage port driver pair for Windows 95
            # (design record 0071; that repository's record 0034, section 2.16):
            # The Windows-owned rdcumsiw.inf and the function drivers' rdcumsio.pdr
            # beside it, both or neither, carried with the storage front end so
            # that a disk's child devnode is bound to the I/O Supervisor there.
            $msioDir = Join-Path $Root "out\class\msc"
            $msioInf = Join-Path $msioDir "rdcumsiw.inf"
            $msioPdr = Join-Path $msioDir "rdcumsio.pdr"
            $msioInfMade = Test-Path -LiteralPath $msioInf -PathType Leaf
            $msioPdrMade = Test-Path -LiteralPath $msioPdr -PathType Leaf
            if (-not $msioInfMade -and -not $msioPdrMade) {
                Write-Host "95 and nt3-4: rdc-usb-function-drivers' storage port driver pair is not carried: out\class\msc holds no rdcumsiw.inf and no rdcumsio.pdr"
            } elseif ($msioInfMade -and $msioPdrMade) {
                foreach ($name in @("rdcumsiw.inf", "rdcumsio.pdr")) {
                    if (-not (Test-ShortName $name)) { Fail "$(Get-OlderLabel $name): not an 8.3 name"; continue }
                    $to = Join-Path $wwDst $name
                    if (Test-Path -LiteralPath $to) { Fail "$(Get-OlderLabel $name): the name is in the folder twice"; continue }
                    $source = if ($name -eq "rdcumsiw.inf") { $msioInf }
                              else { Get-ClassPackageSource "98-me/$name" $msioPdr }
                    if (Copy-PackageFile $source $to (Get-OlderLabel $name) "scripts\build-class.ps1 makes it where the class pin holds the port driver") { $wwStgSer[$name.ToLowerInvariant()] = $msioDir }
                }
            } else {
                Fail "95 and nt3-4: out\class\msc holds one of rdcumsiw.inf and rdcumsio.pdr but not the other"
            }
            # The storage set on Windows 95 is its four files - rdcumscw.inf and
            # rdcumsc.sys, the front end, and rdcumsiw.inf and rdcumsio.pdr, the
            # port driver pair - all four or none (design record 0071; question
            # 1807): the Windows 95 route refuses a partial set, so the packaging
            # refuses it too, and never makes a package Setup then turns away.
            $mscSet = @("rdcumscw.inf", "rdcumsc.sys", "rdcumsiw.inf", "rdcumsio.pdr")
            $mscCarried = 0
            foreach ($mscName in $mscSet) {
                if (Test-Path -LiteralPath (Join-Path $wwDst $mscName) -PathType Leaf) { $mscCarried++ }
            }
            if ($mscCarried -ne 0 -and $mscCarried -ne $mscSet.Count) {
                Fail "95 and nt3-4: the storage set is a partial one: rdcumscw.inf, rdcumsc.sys, rdcumsiw.inf and rdcumsio.pdr must be all four or none"
            }
            foreach ($n in (Get-NamedFiles $wwDst "x86")) {
                if (-not (Test-Path -LiteralPath (Join-Path $wwDst $n) -PathType Leaf)) { Fail "95 and nt3-4: its INF names $n, which is not in the folder" }
            }
            # The staged files placed where the installer's table says (design
            # record 0053, section 11; design record 0057, section 6; question
            # 1263; maintainers: "95\ and nt3-4\ (Recommended)"): the table's
            # fourth path for 95\ (Windows 95) and its fifth for nt3-4\ (NT 3.1
            # to 4.0), a class file in USBDRV\<class>\95\ or \nt3-4\. A tree
            # without the installer's source places each file in the folders of
            # the systems that read it.
            if ($null -ne $script:olderTableError) { Fail "$script:olderTableError" }
            $olderPlaced = @{ "95" = @{}; "nt3-4" = @{} }
            $wwBad = 0
            foreach ($f in (Get-ChildItem -LiteralPath $wwDst -File -Recurse)) {
                $local = $f.FullName.Substring($wwDst.Length + 1)
                $places = @(Get-OlderPlaces $local)
                if ($places.Count -eq 0) {
                    Fail "$(Get-OlderLabel $local): in the package, but no row of instPkgFiles (src\installer\rdcu_inst_core.c) names it for 95 or nt3-4"
                    $wwBad++
                    continue
                }
                foreach ($rel in $places) {
                    $to = Join-Path $pkg $rel
                    $toDir = Split-Path -Parent $to
                    if (-not (Test-Path -LiteralPath $toDir -PathType Container)) { New-Item -ItemType Directory -Path $toDir -Force | Out-Null }
                    if (Test-Path -LiteralPath $to) { Fail "${rel}: the name is in the folder twice"; continue }
                    if (Copy-PackageFile $f.FullName $to $rel "the staged copy") {
                        $olderFam = Get-OlderFamily $rel
                        if ($olderFam -eq "95" -and $local -ieq "rdcuserw.inf") {
                            [IO.File]::WriteAllText($to, (Get-Windows95Inf ([IO.File]::ReadAllText($to, [Text.Encoding]::ASCII))), [Text.Encoding]::ASCII)
                        }
                        $olderPlaced[$olderFam][$local.ToLowerInvariant()] = $rel
                    }
                }
            }
            # Each INF with the files it names, in the same folder where the
            # system it is placed for carries them (SETUPX and the NT route
            # copy an image from beside its INF).
            foreach ($olderFam in @("95", "nt3-4")) {
                $dirsDone = @{}
                foreach ($nm in $olderPlaced[$olderFam].Keys) {
                    $rel = $olderPlaced[$olderFam][$nm]
                    $dirRel = Split-Path -Parent $rel
                    if ($dirsDone.ContainsKey($dirRel) -or $nm -notlike "*.inf") { continue }
                    $dirsDone[$dirRel] = $true
                    foreach ($n in (Get-NamedFiles (Join-Path $pkg $dirRel) "x86")) {
                        $nl = $n.ToLowerInvariant()
                        if (-not $olderPlaced[$olderFam].ContainsKey($nl)) { continue }   # not carried for this system
                        if ((Split-Path -Parent $olderPlaced[$olderFam][$nl]) -ne $dirRel) {
                            Fail "${dirRel}: its INF names $n, which this package carries for $olderFam in $(Split-Path -Parent $olderPlaced[$olderFam][$nl]), not beside the INF"
                        }
                    }
                }
            }
            # The import lists, held to rdc-winwdm's answers, for the images of
            # both folders.
            foreach ($olderFam in @("95", "nt3-4")) {
                foreach ($nm in ($olderPlaced[$olderFam].Keys | Sort-Object)) {
                    if ([IO.Path]::GetExtension($nm) -ine ".sys" -or $wwClass.ContainsKey($nm) -or $nm -in $olderNet.Image) { continue }
                    if ($wwListed -notcontains "$nm-x86.allow") {
                        Fail "$($olderPlaced[$olderFam][$nm]): scripts\imports\systems-winwdm.list names no $nm-x86.allow, so nothing holds its imports to what rdc-winwdm answers"
                    }
                }
            }
            foreach ($olderFam in @("95", "nt3-4")) {
                foreach ($nm in ($olderPlaced[$olderFam].Keys | Sort-Object)) {
                    $rel = $olderPlaced[$olderFam][$nm]
                    $fp = Join-Path $pkg $rel
                    $note = if ($wwClass.ContainsKey($nm)) { "  rdc-usb-function-drivers, $($wwClass[$nm])" } else { "" }
                    Write-Host ("  {0}  {1} bytes  {2}{3}" -f $rel, (Get-Item -LiteralPath $fp).Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $fp).Hash.ToLowerInvariant(), $note)
                }
            }
            # The folders held to the installer's table (design record 0057,
            # section 6; question 1263): each installer row with a 95\ or
            # nt3-4\ path has its packaged file. The table covers the files the
            # installer stages. Windows 95 Setup copies rdcupg.dll directly from
            # the INF (design record 0095).
            if ($null -ne $script:olderTable) {
                $wwRowCount = 0
                foreach ($t in $script:olderTable) {
                    $rowRels = @()
                    foreach ($i in 3, 4) {
                        $p = $t.Fam[$i]
                        if ($null -eq $p) { continue }
                        $rowRels += $(if ($p -like 'USBDRV\*') { $p } else { $(if ($i -eq 3) { "95" } else { "nt3-4" }) + "\" + $p })
                    }
                    if ($rowRels.Count -eq 0) { continue }
                    $wwRowCount++
                    $leaf = $t.Local.ToLowerInvariant()
                    $e = @($wwFiles | Where-Object { $_.Name -ieq $leaf })
                    if ($e.Count -ne 0) {
                        if ($e[0].Contains("Part") -and -not $wwCarried[$e[0].Part]) { continue }
                    } elseif ($wwClass.ContainsKey($leaf) -or $wwStgSer.ContainsKey($leaf)) {
                        # a class file made by the carries above
                    } elseif ($wwClassNames -contains $leaf) {
                        continue    # a class file the pin did not make
                    } else {
                        Fail "$($rowRels[0]): a row of instPkgFiles ($($t.Local)), but the packaging makes no such file"; $wwBad++; continue
                    }
                    foreach ($rel in $rowRels) {
                        if (-not (Test-Path -LiteralPath (Join-Path $pkg $rel) -PathType Leaf)) { Fail "${rel}: a row of instPkgFiles ($($t.Local)), but not in the package"; $wwBad++ }
                    }
                }
                if ($wwBad -eq 0) { Write-Ok "95\ and nt3-4\ held to instPkgFiles: $wwRowCount row(s) with a 95 or nt3-4 path" }
            }
        }
        Remove-Item -LiteralPath $wwDst -Recurse -Force
    }

    # The connection manager's cm\ folders (design record 0017, section 7.2).
    $cmMade = @()
    foreach ($fam in $cmFiles.Keys) {
        $rows = @($cmFiles[$fam] | Where-Object { $cmCarried[$_.Part] })
        if ($rows.Count -eq 0) { continue }
        $arch = $families[$fam].Arch
        $dst = Join-Path $pkg "$fam\cm"
        New-Item -ItemType Directory -Path $dst -Force | Out-Null
        $cmMade += $fam
        foreach ($e in $rows) {
            if (-not (Test-ShortName $e.Name)) { Fail "${fam}\cm\$($e.Name): not an 8.3 name"; continue }
            $kind, $file = $e.From -split ":", 2
            $src = switch ($kind) {
                "cm"  { Join-Path $Root ("out\wdm\{0}\{1}\cm\{2}" -f $arch, $fl, $file) }
                "out" { Join-Path $Root ("out\wdm\{0}\{1}\{2}" -f $arch, $fl, $file) }
                "pfw" { Join-Path $Root ("out\wdm\x86\{0}\pfw\{1}" -f $fl, $file) }
                "vxd" { if ($fl -eq "qemu") { Join-Path $Root "out\vxd\x86\qemu\$file" } else { Join-Path $Root "out\vxd\x86\$file" } }
            }
            $to = Join-Path $dst $e.Name
            if (Test-Path -LiteralPath $to) { Fail "${fam}\cm\$($e.Name): the name is in the folder twice"; continue }
            [void](Copy-PackageFile $src $to "${fam}\cm\$($e.Name)" "its part's build makes it: $($cmParts[$e.Part]) is in the tree")
        }
        if ($cmSecondPlace.Contains($fam)) {
            foreach ($n in $cmSecondPlace[$fam].Keys) {
                $here = Join-Path $dst $n
                $there = Join-Path $pkg "$fam\$($cmSecondPlace[$fam][$n])"
                if ((Test-Path -LiteralPath $here) -and (-not (Test-Path -LiteralPath $there) -or
                        (Get-FileHash -Algorithm SHA256 -LiteralPath $here).Hash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $there).Hash)) {
                    Fail "${fam}\cm\${n}: not the same bytes as ${fam}\$($cmSecondPlace[$fam][$n])"
                }
            }
        }
        foreach ($n in (Get-NamedFiles $dst $arch -Inx)) {
            if (-not (Test-Path -LiteralPath (Join-Path $dst $n) -PathType Leaf)) {
                # As in the family folder: 98 SE and ME read no helper.
                if ($fam -eq "98-me" -and $n -ieq "rdcuhlpr.sys") { continue }
                Fail "${fam}\cm: its INF names $n, which is not in the folder"
            }
        }
        foreach ($f in (Get-ChildItem -LiteralPath $dst -File)) {
            Write-Host ("  {0}\cm\{1}  {2} bytes  {3}" -f $fam, $f.Name, $f.Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant())
        }
        # Thunderbolt networking's cm\tbnet\ (design record 0032, section 7.2).
        if ($netCarried) {
            $tb = Join-Path $dst "tbnet"
            New-Item -ItemType Directory -Path $tb -Force | Out-Null
            foreach ($name in $netFiles[$fam]) {
                if (-not (Test-ShortName $name)) { Fail "${fam}\cm\tbnet\${name}: not an 8.3 name"; continue }
                $src = Join-Path $Root ("out\wdm\{0}\{1}\net\{2}" -f $arch, $fl, $name)
                [void](Copy-PackageFile $src (Join-Path $tb $name) "${fam}\cm\tbnet\$name" "scripts\build-wdm.ps1 makes it: src\wdm\net\ndis5\sources is in the tree")
            }
            foreach ($n in (Get-NamedFiles $tb $arch)) {
                if (Test-Path -LiteralPath (Join-Path $tb $n) -PathType Leaf) { continue }
                if ($netNotRead.Contains($fam) -and ($netNotRead[$fam] -contains $n.ToLowerInvariant())) { continue }
                Fail "${fam}\cm\tbnet: its INF names $n, which is not in the folder"
            }
            if ($netNotRead.Contains($fam)) {
                foreach ($n in $netNotRead[$fam]) {
                    if (Test-Path -LiteralPath (Join-Path $tb $n)) { Fail "${fam}\cm\tbnet\${n}: in the folder, but no system of $fam reads it" }
                }
            }
            foreach ($f in (Get-ChildItem -LiteralPath $tb -File)) {
                Write-Host ("  {0}\cm\tbnet\{1}  {2} bytes  {3}" -f $fam, $f.Name, $f.Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant())
            }
        }
    }
    if ($netCarried -and -not $cmCarried["cm"]) { Fail "cm\tbnet\: src\wdm\net is in the tree but the connection manager (src\wdm\cm\sources), whose cm\ folder holds it, is not" }
    # The cm\ folders held to the installer's table (design record 0017,
    # section 7.3).
    if ($cmMade.Count -gt 0) {
        $table = $null
        try { $table = Get-PkgTable } catch { Fail "$_" }
        if ($null -eq $table -and $failed -eq 0) {
            Write-Host "the cm\ folders are not held to the installer's table: the tree has no src\installer\rdcu_inst_core.c"
        } elseif ($null -ne $table) {
            $famIndex = @{ "98-me" = 0; "nt-x86" = 1; "nt-x64" = 2 }
            $checked = 0
            foreach ($fam in $cmMade) {
                $i = $famIndex[$fam]
                $dir = Join-Path $pkg $fam
                $cmDir = Join-Path $dir "cm"
                $rowPaths = @{}
                foreach ($t in $table) {
                    $p = $t.Fam[$i]
                    if ($null -ne $p) { $rowPaths[$p.ToLowerInvariant()] = $t.Local }
                }
                # Every file of the folder is a row of the table.
                foreach ($f in @(Get-ChildItem -LiteralPath $cmDir -File -Recurse)) {
                    $rel = $f.FullName.Substring($dir.Length + 1)
                    if ($rowPaths.ContainsKey($rel.ToLowerInvariant())) { continue }
                    if ($cmSecondPlace.Contains($fam) -and $f.DirectoryName -eq $cmDir -and $cmSecondPlace[$fam].Contains($f.Name.ToLowerInvariant())) { continue }
                    Fail "${fam}\${rel}: in the package, but no row of instPkgFiles (src\installer\rdcu_inst_core.c) names it for $fam"
                }
                # Every row under cm\ is in the folder, but the catalogs, which
                # must be those the INFs of their folder name, and the rows of
                # a part not in the tree (cm\tbnet\ without src\wdm\net).
                $cats = @(Get-InfCatalogs $cmDir $families[$fam].Arch | ForEach-Object { "cm\$_".ToLowerInvariant() })
                $tbDir = Join-Path $cmDir "tbnet"
                if (Test-Path -LiteralPath $tbDir -PathType Container) {
                    $cats += @(Get-InfCatalogs $tbDir $families[$fam].Arch | ForEach-Object { "cm\tbnet\$_".ToLowerInvariant() })
                }
                foreach ($p in $rowPaths.Keys) {
                    if (-not $p.StartsWith("cm\")) { continue }
                    if ($p.StartsWith("cm\tbnet\") -and -not $netCarried) { continue }
                    $checked++
                    $name = Split-Path -Leaf $p
                    if ($p.EndsWith(".cat")) {
                        $where = Split-Path -Parent $p
                        if ($cats -notcontains $p) { Fail "${fam}\${p}: a row of instPkgFiles, but no INF of ${fam}\${where} names that catalog" }
                        continue
                    }
                    $part = if ($p.StartsWith("cm\tbnet\")) { "net" } elseif ($name -ieq "RDCUPFW.VXD") { "pfwvxd" } elseif ($name -ieq "RDCUPFW.SYS") { "pfwsys" } else { "cm" }
                    if ($part -ne "net" -and -not $cmCarried[$part]) { continue }
                    if (-not (Test-Path -LiteralPath (Join-Path $dir $p) -PathType Leaf)) {
                        Fail "${fam}\${p}: a row of instPkgFiles ($($rowPaths[$p])), but not in the package"
                    }
                }
                foreach ($c in $cats) {
                    if (-not $rowPaths.ContainsKey($c)) { Fail "${fam}\${c}: an INF of ${fam}\cm names it, but no row of instPkgFiles does" }
                }
            }
            if ($failed -eq 0) { Write-Ok "the cm\ folders of $($cmMade -join ', ') held to instPkgFiles: $checked distinct path(s) of the families' rows under cm\, every file of each folder a row" }
        }
    }
    # The USB Tree uses the same images in both flavours and scopes.
    if ($treeCarried) {
        New-Item -ItemType Directory -Path (Join-Path $pkg "tools\rdcutree") -Force | Out-Null
        foreach ($rel in $treeFiles.Keys) {
            $from = Join-Path $Root $treeFiles[$rel]
            $to = Join-Path $pkg $rel
            $label = $rel.Replace('/', '\')
            if (-not (Copy-PackageFile $from $to $label "scripts\build-tree.ps1 makes the images; the README is src\tree's")) { continue }
            $f = Get-Item -LiteralPath $to
            Write-Host ("  {0}  {1} bytes  {2}" -f $label, $f.Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant())
        }
    }
    # The mark service, the same images in each flavour's package.
    if ($markCarried) {
        $dst = Join-Path $pkg "tools\rdcumark"
        New-Item -ItemType Directory -Path $dst -Force | Out-Null
        foreach ($name in $markFiles.Keys) {
            if (-not (Test-ShortName $name)) { Fail "tools\rdcumark\${name}: not an 8.3 name"; continue }
            $to = Join-Path $dst $name
            if (-not (Copy-PackageFile $markFiles[$name] $to "tools\rdcumark\$name" "scripts\build-mark.ps1 makes the images; the README is src\wdm\mark's")) { continue }
            $f = Get-Item -LiteralPath $to
            Write-Host ("  tools\rdcumark\{0}  {1} bytes  {2}" -f $f.Name, $f.Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant())
        }
    }
    # RDCUQUAL (roadmap task 13.6), once the core carries its field guide.
    $qualGuide = Join-Path $CoreDir $qualGuideRel
    if (-not (Test-Path -LiteralPath $qualGuide -PathType Leaf)) {
        Write-Host "tools\rdcuqual is not made: rdc-usb-core at $CoreDir has no $qualGuideRel, the field guide its question 54 carries before a download carries RDCUQUAL"
    } else {
        $pinFile = Join-Path $Root "src\wdm\core.commit"
        $pin = @()
        if (Test-Path -LiteralPath $pinFile -PathType Leaf) { $pin = @(Get-Content -LiteralPath $pinFile | Where-Object { $_ -notmatch "^\s*(#|$)" }) }
        if ($pin.Count -ne 1 -or $pin[0].Trim() -notmatch "^[0-9a-f]{40}$") {
            Fail "tools\rdcuqual: src\wdm\core.commit holds no single 40-digit commit"
        } else {
            $pin = $pin[0].Trim()
            # Every input of the core's RDCUQUAL build (its build-rdcuqual.ps1
            # copies rdcuqual\, the routing quirk's three files and
            # rdcutypes.h), held to the pin.
            $qualInputs = @("rdcuqual", "src/xhci/xhci_pirq.c", "src/xhci/xhci_pirq.h", "src/xhci/xhci_types.h", "src/include/rdcutypes.h", "scripts/build-rdcuqual.ps1")
            & git -C $CoreDir diff --quiet $pin HEAD -- @qualInputs 2>$null
            $diffRc = $LASTEXITCODE
            $dirty = @(& git -C $CoreDir status --porcelain -- @qualInputs 2>$null)
            $statusRc = $LASTEXITCODE
            if ($diffRc -gt 1 -or $statusRc -ne 0) {
                Fail "tools\rdcuqual: git could not compare rdc-usb-core at $CoreDir with $pin (exit $diffRc, $statusRc)"
            } elseif ($diffRc -ne 0) {
                Fail "tools\rdcuqual: rdc-usb-core's inputs of RDCUQUAL ($($qualInputs -join ', ')) at $CoreDir are not those of $pin, the commit src\wdm\core.commit names"
            } elseif ($dirty.Count -gt 0) {
                Fail "tools\rdcuqual: rdc-usb-core has $($dirty.Count) changed file(s) among the inputs of RDCUQUAL at $CoreDir"
            } else {
                $dst = Join-Path $pkg "tools\rdcuqual"
                New-Item -ItemType Directory -Path $dst -Force | Out-Null
                $qual = [ordered]@{ "RDCUQUAL.EXE" = (Join-Path $CoreDir $qualExeRel); "RDCUQUAL.TXT" = $qualGuide }
                foreach ($name in $qual.Keys) {
                    $to = Join-Path $dst $name
                    if (-not (Copy-PackageFile $qual[$name] $to "tools\rdcuqual\$name" "rdc-usb-core's scripts\build-rdcuqual.ps1 makes the program")) { continue }
                    $f = Get-Item -LiteralPath $to
                    Write-Host ("  tools\rdcuqual\{0}  {1} bytes  {2}  rdc-usb-core at {3}" -f $f.Name, $f.Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant(), $pin)
                }
                # QUALREP.BAT, the field-report batch file the guide tells a user
                # to run, from the pinned commit; a pin that holds the guide
                # without it, or with it empty, stops the packaging.
                $batTree = @()
                $batRc = 0
                try {
                    $batTree = @(& git -C $CoreDir ls-tree $pin -- $qualBatRel 2>$null)
                    $batRc = $LASTEXITCODE
                } catch { $batRc = 128 }
                if ($batRc -ne 0) {
                    Fail "tools\rdcuqual\QUALREP.BAT: git could not read $pin in rdc-usb-core at $CoreDir (exit $batRc), so whether it holds $qualBatRel is not known"
                } elseif ($batTree.Count -eq 0) {
                    Fail "tools\rdcuqual\QUALREP.BAT: rdc-usb-core at $pin holds $qualGuideRel but not $qualBatRel"
                } elseif ($batTree.Count -ne 1 -or "$($batTree[0])" -notmatch "^100(644|755) blob ") {
                    Fail "tools\rdcuqual\QUALREP.BAT: $qualBatRel at $pin in rdc-usb-core is not one regular file"
                } else {
                    $batBytes = Get-CommitFileBytes $CoreDir $pin $qualBatRel
                    if ($null -eq $batBytes -or $batBytes.Length -eq 0) {
                        Fail "tools\rdcuqual\QUALREP.BAT: $qualBatRel at $pin in rdc-usb-core is empty (or git could not read it)"
                    } else {
                        $batTo = Join-Path $dst "QUALREP.BAT"
                        [System.IO.File]::WriteAllBytes($batTo, (ConvertTo-CrlfBytes $batBytes))
                        $f = Get-Item -LiteralPath $batTo
                        Write-Host ("  tools\rdcuqual\{0}  {1} bytes  {2}  rdc-usb-core at {3}" -f $f.Name, $f.Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant(), $pin)
                    }
                }
            }
        }
    }
    # A core at the pin that holds the field guide always gives a package its
    # RDCUQUAL.EXE, RDCUQUAL.TXT and QUALREP.BAT (roadmap task 13.6): the files are held
    # to the package itself, so a copy that was skipped or left empty is a
    # fault and not the "is not made" line above. Which core holds the guide
    # is read from the pinned commit, not from the working tree.
    $qualRequired = ""
    $qualPinLines = @()
    $qualPinFile = Join-Path $Root "src\wdm\core.commit"
    if (Test-Path -LiteralPath $qualPinFile -PathType Leaf) { $qualPinLines = @(Get-Content -LiteralPath $qualPinFile | Where-Object { $_ -notmatch "^\s*(#|$)" }) }
    if ($qualPinLines.Count -eq 1 -and $qualPinLines[0].Trim() -match "^[0-9a-f]{40}$") {
        $qualPin = $qualPinLines[0].Trim()
        if (-not (Test-Path -LiteralPath $CoreDir -PathType Container)) {
            Fail "tools\rdcuqual: rdc-usb-core at $CoreDir is not there, so whether $qualPin holds $qualGuideRel cannot be read"
        } else {
            # ls-tree answers with the entry when the commit holds the guide, with
            # nothing when it does not, and fails when the commit cannot be read:
            # only the empty answer lets the folder be left out.
            $qualTree = @()
            $qualRc = 0
            try {
                $qualTree = @(& git -C $CoreDir ls-tree $qualPin -- "rdcuqual/hardware-testing.md" 2>$null)
                $qualRc = $LASTEXITCODE
            } catch { $qualRc = 128 }
            if ($qualRc -ne 0) { Fail "tools\rdcuqual: git could not read $qualPin in rdc-usb-core at $CoreDir (exit $qualRc), so whether it holds $qualGuideRel is not known" }
            elseif ($qualTree.Count -gt 0) { $qualRequired = $qualPin }
        }
    }
    if ($qualRequired -ne "") {
        foreach ($qualName in @("RDCUQUAL.EXE", "RDCUQUAL.TXT", "QUALREP.BAT")) {
            $qualPlace = Join-Path $pkg "tools\rdcuqual\$qualName"
            if (-not (Test-Path -LiteralPath $qualPlace -PathType Leaf) -or (Get-Item -LiteralPath $qualPlace).Length -eq 0) {
                Fail "tools\rdcuqual\${qualName}: the package does not hold it (or it is empty), though rdc-usb-core at $qualRequired holds $qualGuideRel"
            }
        }
    }
    # The test set, apart from the family folders.
    $testDirs = @{}
    foreach ($e in $testFiles) {
        $rel = Get-OfferDir $e.Kind $e.Family
        if (-not (Test-ShortName $e.Name) -or -not (Test-ShortName $e.Driver)) { Fail "${rel}\$($e.Name): not an 8.3 name"; continue }
        $dst = Join-Path $pkg $rel
        New-Item -ItemType Directory -Path $dst -Force | Out-Null
        $testDirs[$rel] = $families[$e.Family].Arch
        $src = Get-ClassPackageSource "$rel/$($e.Name)" (Join-Path $Root "out\class\$($e.Driver)\$($e.Name)")
        if (-not (Test-Path -LiteralPath $src -PathType Leaf)) { Fail "${rel}\$($e.Name): its source $src is not there (scripts\build-class.ps1 makes it)"; continue }
        if ($e.Name -like "*.inf") {
            $text = [System.IO.File]::ReadAllLines($src)
            if ($e.Name -ine 'rdcuvdu.inf' -and (@($text | Where-Object { $_ -match '^\s*;\s*SPDX-License-Identifier:\s*\S' }).Count -eq 0 -or
                @($text | Where-Object { $_ -match '^\s*;\s*Copyright\b' }).Count -eq 0)) {
                Fail "${rel}\$($e.Name): no SPDX-License-Identifier line or no Copyright line"
                continue
            }
        }
        $to = Join-Path $dst $e.Name
        if (Test-Path -LiteralPath $to) { Fail "${rel}\$($e.Name): the name is in the folder twice"; continue }
        if ($e.Name -like "*.inf" -and $null -ne $pkgDate -and
            -not $classInfHashes.ContainsKey(("$rel/$($e.Name)").Replace('\', '/'))) {
            [System.IO.File]::WriteAllText($to, (Set-DriverVerDate ([System.IO.File]::ReadAllText($src, [System.Text.Encoding]::ASCII)) $pkgDate $Root), [System.Text.Encoding]::ASCII)
            $h = (Get-FileHash -Algorithm SHA256 -LiteralPath $to).Hash
        } else {
            Copy-Item -LiteralPath $src -Destination $to
            $h = (Get-FileHash -Algorithm SHA256 -LiteralPath $to).Hash
            if ((Get-FileHash -Algorithm SHA256 -LiteralPath $src).Hash -ne $h) { Fail "${rel}\$($e.Name): the copy differs from $src" }
        }
        Write-Host ("  {0}\{1}  {2} bytes  {3}  rdc-usb-function-drivers, test set" -f $rel, $e.Name, (Get-Item -LiteralPath $to).Length, $h.ToLowerInvariant())
    }
    foreach ($rel in $testDirs.Keys) {
        foreach ($n in (Get-NamedFiles (Join-Path $pkg $rel) $testDirs[$rel])) {
            if (-not (Test-Path -LiteralPath (Join-Path (Join-Path $pkg $rel) $n) -PathType Leaf)) { Fail "${rel}: its INF names $n, which is not in the folder" }
        }
    }
    # The entry points and installer programs are one set in every flavour.
    # Source text alone does not mean the installer build has run.
    $tools = [ordered]@{
        "RDCUINST.EXE" = (Join-Path $installerOut "x86\RDCUINST.EXE")
        "RDCUWIZ.EXE" = (Join-Path $installerOut "x86\RDCUWIZ.EXE")
        "RDCUSCR.EXE" = (Join-Path $installerOut "x86\RDCUSCR.EXE")
        "RDCUFIN.EXE" = (Join-Path $installerOut "x86\RDCUFIN.EXE")
        "RDCUIN64.EXE" = (Join-Path $installerOut "amd64\RDCUIN64.EXE")
        "RDCUWZ64.EXE" = (Join-Path $installerOut "amd64\RDCUWZ64.EXE")
        "RDCUSC64.EXE" = (Join-Path $installerOut "amd64\RDCUSC64.EXE")
        "RDCUFN64.EXE" = (Join-Path $installerOut "amd64\RDCUFN64.EXE")
        "RDCUDI.EXE" = (Join-Path $installerOut "win16\RDCUDI.EXE")
        "README.TXT" = (Join-Path $Root "src\installer\README.TXT")
    }
    $entries = [ordered]@{
        "SETUP.EXE" = (Join-Path $installerOut "x86\SETUP.EXE")
        "INSTALL.BAT" = (Join-Path $Root "src\installer\INSTALL.BAT")
    }
    if ($ReleaseScope -ne "98-up") {
        $tools["RDCUWZ31.EXE"] = Join-Path $installerOut "x86\RDCUWZ31.EXE"
    }
    $files = [ordered]@{}
    foreach ($name in $tools.Keys) { $files["tools\rdcuinst\$name"] = $tools[$name] }
    foreach ($name in $entries.Keys) { $files[$name] = $entries[$name] }
    $have = @($files.Keys | Where-Object { Test-Path -LiteralPath $files[$_] -PathType Leaf })
    $built = @($have | Where-Object { $_ -like "*.EXE" })
    if ($built.Count -eq 0 -and $ReleaseScope -ne "full") {
        Fail "$ReleaseScope requires the scoped installer set at $installerOut; run build-installer.ps1 -ReleaseScope $ReleaseScope"
    } elseif ($built.Count -eq 0) {
        Write-Host "tools\rdcuinst and root entry points are not made: no installer executable was built ($installerOut)"
    } elseif ($have.Count -ne $files.Count) {
        $missing = @($files.Keys | Where-Object { $_ -notin $have })
        Fail "tools\rdcuinst and root entry points: incomplete installer set; missing $($missing -join ', '); all files are carried, or none"
    } else {
        $renderedInstallerText = @{}
        try {
            foreach ($rel in $installerText.Keys) { $renderedInstallerText[$rel] = Get-InstallerText $rel }
        } catch {
            Fail "$_"
            continue
        }
        foreach ($rel in $files.Keys) {
            $name = Split-Path -Leaf $rel
            if (-not (Test-ShortName $name)) { Fail "${rel}: not an 8.3 name"; continue }
            $to = Join-Path $pkg $rel
            New-Item -ItemType Directory -Path (Split-Path -Parent $to) -Force | Out-Null
            if ($installerText.ContainsKey($rel)) {
                $content = $renderedInstallerText[$rel]
                [IO.File]::WriteAllText($to, $content, [Text.Encoding]::ASCII)
                $matchesSource = [IO.File]::ReadAllText($to) -ceq $content
            } else {
                Copy-Item -LiteralPath $files[$rel] -Destination $to
                $matchesSource = (Get-FileHash -LiteralPath $files[$rel]).Hash -eq
                    (Get-FileHash -LiteralPath $to).Hash
            }
            if (-not $matchesSource) { Fail "$($rel): the copy differs from $($files[$rel])" }
            $hash = (Get-FileHash -LiteralPath $to).Hash
            $f = Get-Item -LiteralPath $to
            Write-Host ("  {0}  {1} bytes  {2}" -f $rel, $f.Length, $hash.ToLowerInvariant())
        }
    }
    if ($failed -eq 0) { Test-PkgCatalogRules $pkg }
    try { Test-NormalTree $pkg } catch { Fail "$_" }
    if ($failed -eq 0) {
        foreach ($fam in @("98-me", "nt-x86")) {
            $dir = Join-Path $pkg $fam
            & (Join-Path $PSScriptRoot "check-ehci-inf.ps1") -Path (Join-Path $dir "rdcuehci.inf")
            if ($LASTEXITCODE -ne 0) { Fail "$fam\rdcuehci.inf failed its copy or model checks" }
            if (Test-Path -LiteralPath (Join-Path $dir "usbd.sys")) {
                Fail "$fam\usbd.sys belongs to Windows' source, not the package"
            }
            if ($vdMade -and $vdFamilies -contains $fam) {
                & (Join-Path $PSScriptRoot "check-video-inf.ps1") -Path (Join-Path $pkg "USBDRV\video\$fam\rdcuvdu.inf")
                if ($LASTEXITCODE -ne 0) { Fail "USBDRV\video\$fam\rdcuvdu.inf failed its copy checks" }
            }
        }
    }
    # Check Windows dates and the pinned function-driver release INF bytes.
    if ($failed -eq 0) {
        foreach ($e in @(Test-DriverVerDates -Dir @($pkg) -Release:$Release -Date $CutDate -ClassInfHashes $classInfHashes)) { Fail "DriverVer: $e" }
    }
    if ($failed -eq 0) { Write-Ok "out\pkg\${fl}: 98-me, nt-x86, nt-x64$(if ($ReleaseScope -ne "98-up") { ", 95, nt3-4" }), with $($classFiles.Count) file(s) of rdc-usb-function-drivers and $($testFiles.Count) of its test set at $expectedClass$(if ($cmMade.Count -gt 0) { ', cm\ in ' + ($cmMade -join ', ') })$(if (Test-Path -LiteralPath (Join-Path $pkg 'tools\rdcuinst')) { ', tools\rdcuinst' })$(if ($treeCarried) { ', tools\rdcutree' })$(if (Test-Path -LiteralPath (Join-Path $pkg 'tools\rdcumark')) { ', tools\rdcumark' })$(if (Test-Path -LiteralPath (Join-Path $pkg 'tools\rdcuqual')) { ', tools\rdcuqual' })" }
    # The downloads, from the package as it now stands (task 13.5).
    if ($failed -eq 0) {
        New-Download $fl
    }
}

if ($failed -ne 0) { Write-Err "$failed package fault(s)"; exit 1 }
exit 0
