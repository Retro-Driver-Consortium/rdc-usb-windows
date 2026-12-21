# build-class.ps1 - the binaries of rdc-usb-function-drivers this repository
# builds (design record 0012, sections 11.3 and 11.10; roadmap task 8.9):
# the test set's uac1, rdcuuac1.sys, x86, for Windows 98 SE only, which the
# packages carry; and the HID minidriver of that repository's design record
# 0036, x86, for Windows 95 and NT 3.1 to 4.0 under rdc-winwdm, with its INF
# of this repository, src\wdm\class\rdcuhdu.inf (design record 0053,
# question 1108; roadmap questions 1206 and 1207), which no package carries
# yet: the older systems' packages are task 25.7's. And, where the pinned
# commit makes them (design record 0012, section 11.12; roadmap questions
# 1270 and 1271), that repository's storage front end of its design record
# 0029, rdcumsc.sys, x86 and amd64, with its port driver file rdcumsio.pdr
# and its INFs rdcumsc.inf and rdcumsio.inf (design record 0072, question
# 1787), and the UAS front end of its design record 0030, rdcuas.sys, x86
# and amd64, with its port driver file rdcuasio.pdr and its INFs rdcuas.inf
# and rdcuasio.inf, for Windows 98 SE, ME and 2000 to 7 (task 11.26), and
# its HID class stand-in of its design record 0023, HIDCLASS.SYS, x86, for
# Windows 95 and NT 3.1 to 4.0, and its serial front end of its design
# record 0038, rdcuser.sys, x86 and amd64 (design record 0071; roadmap
# task 17.1). The storage and serial INFs of this repository for the older
# systems, src\wdm\class\rdcumscw.inf, rdcumsiw.inf and rdcuserw.inf, are copied beside
# their x86 images, dated (95\ and nt3-4\, in USBDRV\<class>\95\ and \nt3-4\; design record 0071).
# scripts\make-packages.ps1 carries storage in the family folders it serves
# and carries the UAS files only when the installer build carries the UAS
# part (INST_CARRIES_UAS, task 11.30). The storage set and the serial pair
# also go in the older systems' folders. The stand-in serves the older systems, whose packages
# are task 25.7's.
# The class build uses the FD release date at the release pin. It stamps
# the templates or stages the already-stamped storage INFs from the FD
# receipt build. Packaging takes the published FD files at that pin.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-class.ps1
#       [-Root <tree>] [-ClassDir <dir>] [-Msvc6 <dir>] [-Ddk <dir>]
#       [-Ddk98 <dir>] [-Wdk <dir>] [-CoreDir <dir>]
#
# The checkout is found, and held to the commit src\wdm\class.commit names,
# as scripts\make-packages.ps1 does (-ClassDir, RDCU_FUNCTION_DIR, else
# ..\rdc-usb-function-drivers): its head is that commit, or a later one where
# the files built from are that commit's. It is only read: its own
# scripts\build-test.ps1, which checks the image against its own import
# list, writes to -Out, out\class\uac1 here. Beside the image and the INF go
# the driver's readme, as the package carries it, and that import list,
# which scripts\check-imports.ps1 holds each copy of the image to.
#
# The webcam driver (out\class\video; design record 0062, section 9.1):
# where the pinned commit holds that repository's scripts\build-video.ps1,
# rdcuvdu.sys built by it into obj\class\video, x86 alone, held to the one
# file src\wdm\class\rdcuvdu.inf names and copied to out\class\video with
# its import list and that INF with the build's DriverVer date; a pinned
# commit without that script builds none and says so. Where the pin also
# holds scripts\build-viewer.ps1, the same build makes rdcucam.exe and
# stages it with its import list. The package carries the viewer as a
# standalone program that the installer does not install.
#
# The minidriver (out\class\hidmini): first the older systems' INF check
# (scripts\check-wwinf.ps1) over src\wdm\class, at every run; then, where
# the pinned commit holds that repository's scripts\build-hidmini.ps1, the
# image built by it into obj\class\hidmini, and the one file the INF's
# [SourceDisksFiles] names (the image's name is written in the INF alone, a
# proposal of that repository's question 690) copied to out\class\hidmini
# with its import list, which scripts\check-imports.ps1 holds the image to,
# and the INF with the build's DriverVer date. A pinned commit without that
# script builds no minidriver and says so: the minidriver comes with the
# pin that brings it (question 1207).
#
# The storage front end (out\class\msc) and the stand-in (out\class\hidclass),
# made before the minidriver: where the pinned commit holds that
# repository's scripts\build-msfe.ps1, or its scripts\build-hidclass.ps1,
# the images built by it into obj\class\msc, or obj\class\hidclass (the
# script checks each against that repository's import lists), and copied to
# out with those lists beside them: out\class\msc\rdcumsc.sys (x86) with
# rdcumsc.imports, out\class\msc\amd64\rdcumsc.sys with
# rdcumsc.amd64.imports, out\class\hidclass\hidclass.sys with
# hidclass.imports, which scripts\check-imports.ps1 holds each image to. The
# storage front end's port driver file rdcumsio.pdr and its INFs rdcumsc.inf
# and rdcumsio.inf go beside the x86 image. Each INF that carries a
# DriverVer line uses the build's DriverVer date.
# For a receipt-capable pin the FD producer stamps both INFs and binds
# their final bytes with the SYS and PDR in RDCUMSBT.TXT. The class build
# copies those files byte for byte. The receipt-capable path requires a
# clean source tree at the exact pin. A pinned commit without the build
# script builds no such image and says so.
#
# Kits: MSVC 6.0 (-Msvc6, RDCU_MSVC6, tools\MSVC600) and the Windows 2000
# DDK (-Ddk, RDCU_W2KDDK, tools\ntddk); for the minidriver, the storage
# front end and the stand-in also the Windows 98 DDK's libraries (-Ddk98,
# else RDCU_W98DDK, else tools\win98ddk-extracted where it is there) and
# for the storage front end WDK 7.1 (-Wdk, else RDCU_WDK71, else
# tools\WinDDK71 where it is there), each else that repository's own
# default. -CoreDir is forwarded for older pins that need core headers.
# Current pins supply their own class headers (FD record 0051).
# Exit 0 when all is built; 1 otherwise.

# -ClassCommit selects an explicit development source commit with -ClassDir;
# it leaves src/wdm/class.commit unchanged. Release packaging refuses it.
# Older printer output requires that source's design record 0058.
#
[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$ClassDir = "",
    [string]$ClassCommit = "",
    [string]$Msvc6 = "",
    [string]$Ddk = "",
    [string]$Ddk98 = "",
    [string]$Wdk = "",
    [string]$CoreDir = "",
    [ValidateSet("full", "98-up", "noboot")]
    [string]$ReleaseScope = "full",
    [ValidateSet("all", "msc", "serial", "printer", "ntav", "hidclass", "video", "hidmini")]
    [string]$Family = "all"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
$date = Get-DriverVerDate
if ($Msvc6 -eq "") { $Msvc6 = if ($env:RDCU_MSVC6) { $env:RDCU_MSVC6 } else { Join-Path $Root "tools\MSVC600" } }
if ($Ddk -eq "") { $Ddk = if ($env:RDCU_W2KDDK) { $env:RDCU_W2KDDK } else { Join-Path $Root "tools\ntddk" } }
# The Windows 98 DDK and WDK 7.1 by this repository's own names where they
# are there; else none is given, and that repository's script takes its own.
if ($Ddk98 -eq "") { $Ddk98 = if ($env:RDCU_W98DDK) { $env:RDCU_W98DDK } elseif (Test-Path -LiteralPath (Join-Path $Root "tools\win98ddk-extracted") -PathType Container) { Join-Path $Root "tools\win98ddk-extracted" } else { "" } }
if ($Wdk -eq "") { $Wdk = if ($env:RDCU_WDK71) { $env:RDCU_WDK71 } elseif (Test-Path -LiteralPath (Join-Path $Root "tools\WinDDK71") -PathType Container) { Join-Path $Root "tools\WinDDK71" } else { "" } }
if ($ClassDir -eq "") { $ClassDir = if (($fdEnv = Get-FunctionDriversEnvDir)) { $fdEnv } else { Join-Path $Root "..\rdc-usb-function-drivers" } }
if (-not (Test-Path -LiteralPath $ClassDir -PathType Container)) { Write-Err "no class drivers at $ClassDir (-ClassDir or RDCU_FUNCTION_DIR)"; exit 1 }
$ClassDir = (Resolve-Path -LiteralPath $ClassDir).Path
$expected = @(Get-Content -LiteralPath (Join-Path $Root "src\wdm\class.commit") | Where-Object { $_ -notmatch "^\s*(#|$)" })
if ($expected.Count -ne 1 -or $expected[0].Trim() -notmatch "^[0-9a-f]{40}$") { Write-Err "src\wdm\class.commit holds no single 40-digit commit"; exit 1 }
$expected = $expected[0].Trim()
if ($ClassCommit -ne "") {
    if (-not $PSBoundParameters.ContainsKey("ClassDir") -or $ClassCommit -notmatch '^[0-9a-f]{40}$') {
        Write-Err "ClassCommit requires an explicit ClassDir and a full commit"; exit 1
    }
    $expected = $ClassCommit
    Write-Host "Using explicit development class commit $expected; the repository pin is unchanged"
}

$fdDate = if ($expected -eq $script:ClassReleasePin) { $script:ClassReleaseDate } else { $date }
$env:RDCU_DRIVERVER_DATE = $fdDate

$paths = @("src/test/audio", "src/common", "scripts/build-test.ps1", "scripts/check-imports.ps1", "scripts/imports")
$head = (& git -C $ClassDir rev-parse HEAD 2>$null)
if ($LASTEXITCODE -ne 0 -or -not $head) { Write-Err "$ClassDir is not in a git work tree"; exit 1 }
$head = "$head".Trim()
if ($head -ne $expected) {
    & git -C $ClassDir diff --quiet $expected HEAD -- @paths 2>$null
    if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers is at $head, whose files under $($paths -join ', ') differ from those of $expected, the commit src\wdm\class.commit expects"; exit 1 }
    Write-Host "rdc-usb-function-drivers is at $head; what is built from it is as at $expected, the commit src\wdm\class.commit expects"
}
$msBootReceipt = [bool](& git -C $ClassDir ls-tree --name-only $expected -- "scripts/msboot-receipt.ps1")
if ($LASTEXITCODE -ne 0) { Write-Err "Cannot read the class pin $expected"; exit 1 }
if ($msBootReceipt -and $head -cne $expected) {
    Write-Err "The storage boot receipt requires the class checkout at pin $expected (HEAD is $head)"
    exit 1
}
$dirty = @(& git -C $ClassDir status --porcelain -- @paths 2>$null)
if ($dirty.Count -gt 0) { Write-Host "WARNING: rdc-usb-function-drivers has $($dirty.Count) changed file(s) under $($paths -join ', '); building them as they are, which is not commit $expected" -ForegroundColor Yellow }

if ($Family -eq "all") {
    $out = Join-Path $Root "out\class\uac1"
    if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Recurse -Force }
    & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ClassDir "scripts\build-test.ps1") -Msvc $Msvc6 -Ddk $Ddk -Out $out
    if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers' build-test.ps1 failed (exit $LASTEXITCODE)"; exit 1 }
    Copy-Item -LiteralPath (Join-Path $ClassDir "src\test\audio\uac1\README.TXT") -Destination $out
    Copy-Item -LiteralPath (Join-Path $ClassDir "scripts\imports\rdcuuac1.imports") -Destination $out
    foreach ($f in @("rdcuuac1.sys", "rdcuuac1.inf", "README.TXT", "rdcuuac1.imports")) {
        if (-not (Test-Path -LiteralPath (Join-Path $out $f) -PathType Leaf)) { Write-Err "out\class\uac1\$f was not made"; exit 1 }
    }
    Write-Ok "out\class\uac1: rdcuuac1.sys, rdcuuac1.inf, README.TXT, of rdc-usb-function-drivers at $expected"
}

# ---- the storage front end and the HID class stand-in (record 0012, s11.12) ----
# 1 when the pinned commit holds rel; git says on stderr that a path is not
# there, which is no error here.
function Test-Pinned([string]$Rel) {
    $ErrorActionPreference = "Continue"
    & git -C $ClassDir cat-file -e "${expected}:$Rel" 2>$null
    return ($LASTEXITCODE -eq 0)
}
# The checkout's files under rel held to the pin's, as for the test set.
function Test-PinnedFiles([string[]]$Rel) {
    if ($head -ne $expected) {
        & git -C $ClassDir diff --quiet $expected HEAD -- @Rel 2>$null
        if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers is at $head, whose files under $($Rel -join ', ') differ from those of $expected, the commit src\wdm\class.commit expects"; exit 1 }
    }
    $d = @(& git -C $ClassDir status --porcelain -- @Rel 2>$null)
    if ($d.Count -gt 0) { Write-Host "WARNING: rdc-usb-function-drivers has $($d.Count) changed file(s) under $($Rel -join ', '); building them as they are, which is not commit $expected" -ForegroundColor Yellow }
}
# One image of obj\class\<name>\<arch> to out\class\<name>[\<sub>], with the
# list named beside it in out\class\<name>.
function Copy-Built([string]$From, [string]$To, [string]$List, [string]$ListTo) {
    if (-not (Test-Path -LiteralPath $From -PathType Leaf)) { Write-Err "$From was not made"; exit 1 }
    if (-not (Test-Path -LiteralPath $List -PathType Leaf)) { Write-Err "rdc-usb-function-drivers has no import list $List"; exit 1 }
    [void](New-Item -ItemType Directory -Force -Path (Split-Path -Parent $To))
    Copy-Item -LiteralPath $From -Destination $To
    Copy-Item -LiteralPath $List -Destination $ListTo
}
$kitArgs = @("-Msvc", $Msvc6, "-Ddk", $Ddk)
if ($Ddk98 -ne "") { $kitArgs += @("-Ddk98", $Ddk98) }
if ($CoreDir -ne "") { $kitArgs += @("-CoreDir", $CoreDir) }
$lists = Join-Path $ClassDir "scripts\imports"

if ($Family -in @("all", "msc")) {
    $msOut = Join-Path $Root "out\class\msc"
    if (Test-Path -LiteralPath $msOut) { Remove-Item -LiteralPath $msOut -Recurse -Force }
    if (-not (Test-Pinned "scripts/build-msfe.ps1")) {
        Write-Host "out\class\msc: not built: rdc-usb-function-drivers at $expected has no scripts\build-msfe.ps1"
    } else {
        Test-PinnedFiles @("src/basic/storage", "src/adapt", "src/common", "src/include", "scripts/build-msfe.ps1", "scripts/check-imports.ps1", "scripts/imports")
        $msObj = Join-Path $Root "obj\class\msc"
        if (Test-Path -LiteralPath $msObj) { Remove-Item -LiteralPath $msObj -Recurse -Force }
        $msArgs = $kitArgs + @("-Out", $msObj)
        if ($msBootReceipt) { $msArgs += "-BootReceipt" }
        if ($Wdk -ne "") { $msArgs += @("-Wdk", $Wdk) }
        & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ClassDir "scripts\build-msfe.ps1") @msArgs
        if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers' build-msfe.ps1 failed (exit $LASTEXITCODE)"; exit 1 }
        Copy-Built (Join-Path $msObj "x86\rdcumsc.sys") (Join-Path $msOut "rdcumsc.sys") (Join-Path $lists "rdcumsc.imports") $msOut
        Copy-Built (Join-Path $msObj "amd64\rdcumsc.sys") (Join-Path $msOut "amd64\rdcumsc.sys") (Join-Path $lists "rdcumsc.amd64.imports") $msOut
        $msX86 = Join-Path $msObj "x86"
        $msFiles = @("rdcumsio.pdr", "rdcumsc.inf", "rdcumsio.inf")
        if ($msBootReceipt) {
            # Both INFs already have the FD producer's effective bytes.
            $msFiles += "RDCUMSBT.TXT"
            foreach ($f in $msFiles) {
                Copy-Item -LiteralPath (Join-Path $msX86 $f) -Destination $msOut
            }
            . (Join-Path $ClassDir "scripts\msboot-receipt.ps1")
            Confirm-MsBootReceipt $msOut $expected
        } else {
            Copy-Item -LiteralPath (Join-Path $msX86 "rdcumsio.pdr") -Destination $msOut
            foreach ($inf in @("rdcumsc.inf", "rdcumsio.inf")) {
                $infText = [IO.File]::ReadAllText((Join-Path $ClassDir "src\basic\storage\$inf"), [Text.Encoding]::ASCII)
                [IO.File]::WriteAllText((Join-Path $msOut $inf), (Set-DriverVerDate $infText $fdDate $Root), [Text.Encoding]::ASCII)
            }
        }
        # This repository's INF of the older systems, beside the x86 image
        # (design record 0071).
        if ($ReleaseScope -ne "98-up") {
            foreach ($inf in @("rdcumscw.inf", "rdcumsiw.inf")) {
                $msText = [System.IO.File]::ReadAllText((Join-Path $Root "src\wdm\class\$inf"), [System.Text.Encoding]::ASCII)
                [System.IO.File]::WriteAllText((Join-Path $msOut $inf), (Set-DriverVerDate $msText $date $Root), [System.Text.Encoding]::ASCII)
            }
        }

        $msRequired = @("rdcumsc.sys") + $msFiles
        if ($ReleaseScope -ne "98-up") { $msRequired += @("rdcumscw.inf", "rdcumsiw.inf") }
        foreach ($f in $msRequired) {
            if (-not (Test-Path -LiteralPath (Join-Path $msOut $f) -PathType Leaf)) { Write-Err "out\class\msc\$f was not made"; exit 1 }
        }
        if ($ReleaseScope -ne "98-up") {
            Write-Ok "out\class\msc: rdcumsc.sys x86 and amd64, rdcumsio.pdr, the storage INFs and rdcumscw.inf and rdcumsiw.inf, of rdc-usb-function-drivers at $expected; in 98-me\, 95\ and nt3-4\ where the package carries them"
        } else {
            Write-Ok "out\class\msc: rdcumsc.sys x86 and amd64, rdcumsio.pdr, the storage INFs, of rdc-usb-function-drivers at $expected"
        }
    }
}

# ---- the UAS driver (design record 0030; roadmap task 11.26) ----
# The pinned scripts\build-uasfe.ps1 builds the x86 and amd64 images and
# the x86 bridge in obj\basic\uas.
# Stage them in out\basic\uas with the INFs from the pinned UAS source
# folder, stamped with the build's DriverVer date. scripts\make-packages.ps1
# carries rdcuas.sys and rdcuas.inf in the family folders 98-me, nt-x86
# and nt-x64, and the bridge only in 98-me, when the installer build carries
# the UAS part (INST_CARRIES_UAS, task 11.30). A pin without the script builds none.
if ($Family -eq "all") {
    $uaOut = Join-Path $Root "out\basic\uas"
    if (Test-Path -LiteralPath $uaOut) { Remove-Item -LiteralPath $uaOut -Recurse -Force }
    if (-not (Test-Pinned "scripts/build-uasfe.ps1")) {
        Write-Host "out\basic\uas: not built: rdc-usb-function-drivers at $expected has no scripts\build-uasfe.ps1; the UAS driver comes with the pin that brings it"
    } else {
        # Older pins can still have UAS in the class source tree.
        $uaSource = "src/basic/uas"
        if (-not (Test-Pinned "$uaSource/rdcuas.inf")) { $uaSource = "src/class/uas" }
        Test-PinnedFiles @($uaSource, "src/basic/storage", "src/adapt", "src/common", "src/include", "scripts/build-uasfe.ps1", "scripts/check-imports.ps1", "scripts/imports")
        $uaObj = Join-Path $Root "obj\basic\uas"
        if (Test-Path -LiteralPath $uaObj) { Remove-Item -LiteralPath $uaObj -Recurse -Force }
        $uaArgs = $kitArgs + @("-Out", $uaObj)
        if ($Wdk -ne "") { $uaArgs += @("-Wdk", $Wdk) }
        $uaScript = Join-Path $ClassDir "scripts\build-uasfe.ps1"
        $uaBlob = & git -C $ClassDir rev-parse "${expected}:scripts/build-uasfe.ps1"
        if ($LASTEXITCODE -ne 0) { Write-Err "Cannot read the pinned UAS build script at $expected"; exit 1 }
        if ($uaBlob -eq "9300b9aed76ff0bf272967e11df6df0715c31510") {
            # FD e3137752 adds the class headers to the PDR compile. Apply its
            # flag to a build-local copy of the affected script, with the FD
            # checkout still supplying the sources and import checks.
            $actualBlob = & git -C $ClassDir hash-object -- $uaScript
            if ($LASTEXITCODE -ne 0 -or $actualBlob -ne $uaBlob) {
                Write-Err "The UAS build script must match the pin to apply the PDR include fix"; exit 1
            }
            $uaText = [IO.File]::ReadAllText($uaScript, [Text.Encoding]::ASCII)
            $uaText = $uaText.Replace('"/I$Storage", "/DRDCUMS_IB_UAS")', '"/I$Storage", "/I$Inc", "/DRDCUMS_IB_UAS")')
            $uaScriptDir = "'" + (Split-Path -Parent $uaScript).Replace("'", "''") + "'"
            $uaText = $uaText.Replace('$PSScriptRoot', $uaScriptDir)
            [void](New-Item -ItemType Directory -Force -Path $uaObj)
            $uaScript = Join-Path $uaObj "build-uasfe-pin.ps1"
            [IO.File]::WriteAllText($uaScript, $uaText, [Text.Encoding]::ASCII)
        }
        & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File $uaScript @uaArgs
        if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers' build-uasfe.ps1 failed (exit $LASTEXITCODE)"; exit 1 }
        Copy-Built (Join-Path $uaObj "x86\rdcuas.sys") (Join-Path $uaOut "rdcuas.sys") (Join-Path $lists "rdcuas.imports") $uaOut
        Copy-Built (Join-Path $uaObj "amd64\rdcuas.sys") (Join-Path $uaOut "amd64\rdcuas.sys") (Join-Path $lists "rdcuas.amd64.imports") $uaOut
        if (-not (Test-Path -LiteralPath (Join-Path $uaObj "x86\rdcuasio.pdr") -PathType Leaf)) { Write-Err "build-uasfe.ps1 made no x86\rdcuasio.pdr"; exit 1 }
        Copy-Item -LiteralPath (Join-Path $uaObj "x86\rdcuasio.pdr") -Destination (Join-Path $uaOut "rdcuasio.pdr")
        foreach ($inf in @("rdcuas.inf", "rdcuasio.inf")) {
            $infText = [System.IO.File]::ReadAllText((Join-Path $ClassDir "$uaSource/$inf"), [System.Text.Encoding]::ASCII)
            [System.IO.File]::WriteAllText((Join-Path $uaOut $inf), (Set-DriverVerDate $infText $fdDate $Root), [System.Text.Encoding]::ASCII)
        }
        foreach ($f in @("rdcuas.sys", "rdcuasio.pdr", "rdcuas.inf", "rdcuasio.inf")) {
            if (-not (Test-Path -LiteralPath (Join-Path $uaOut $f) -PathType Leaf)) { Write-Err "out\basic\uas\$f was not made"; exit 1 }
        }
        Write-Ok "out\basic\uas: rdcuas.sys x86 and amd64, rdcuasio.pdr and the UAS INFs, of rdc-usb-function-drivers at $expected"
    }
}

# ---- the serial front end, rdcuser.sys (design record 0071; task 17.1) ----
# Where the pinned commit holds that repository's scripts\build-srfe.ps1: the
# image built by it into obj\class\serial, x86 and amd64, copied to
# out\class\serial with their import lists, and this repository's
# src\wdm\class\rdcuserw.inf beside the x86 image, dated as the minidriver's.
# scripts\make-packages.ps1 carries the x86 pair in 95\ and nt3-4\. A pinned commit
# without that script builds none and says so.
if ($ReleaseScope -ne "98-up") {
    if ($Family -in @("all", "serial")) {
        $srOut = Join-Path $Root "out\class\serial"
        if (Test-Path -LiteralPath $srOut) { Remove-Item -LiteralPath $srOut -Recurse -Force }
        if (-not (Test-Pinned "scripts/build-srfe.ps1")) {
            Write-Host "out\class\serial: not built: rdc-usb-function-drivers at $expected has no scripts\build-srfe.ps1; the serial front end comes with the pin that brings it"
        } else {
            Test-PinnedFiles @("src/class/serial", "src/manufacturer/serial", "src/adapt", "src/common", "src/include", "scripts/build-srfe.ps1", "scripts/check-imports.ps1", "scripts/imports")
            & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "check-serial-wwinf.ps1") -Root $Root -ClassDir $ClassDir -ClassCommit $expected
            if ($LASTEXITCODE -ne 0) { Write-Err "the hosted serial INF check failed"; exit 1 }
            $srObj = Join-Path $Root "obj\class\serial"
            if (Test-Path -LiteralPath $srObj) { Remove-Item -LiteralPath $srObj -Recurse -Force }
            $srArgs = $kitArgs + @("-Out", $srObj)
            if ($Wdk -ne "") { $srArgs += @("-Wdk", $Wdk) }
            & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ClassDir "scripts\build-srfe.ps1") @srArgs
            if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers' build-srfe.ps1 failed (exit $LASTEXITCODE)"; exit 1 }
            Copy-Built (Join-Path $srObj "x86\rdcuser.sys") (Join-Path $srOut "rdcuser.sys") (Join-Path $lists "rdcuser.imports") $srOut
            Copy-Built (Join-Path $srObj "amd64\rdcuser.sys") (Join-Path $srOut "amd64\rdcuser.sys") (Join-Path $lists "rdcuser.amd64.imports") $srOut
            $srText = [System.IO.File]::ReadAllText((Join-Path $Root "src\wdm\class\rdcuserw.inf"), [System.Text.Encoding]::ASCII)
            [System.IO.File]::WriteAllText((Join-Path $srOut "rdcuserw.inf"), (Set-DriverVerDate $srText $date $Root), [System.Text.Encoding]::ASCII)
            Write-Ok "out\class\serial: rdcuser.sys x86 and amd64 with their import lists, and rdcuserw.inf for the older systems, of rdc-usb-function-drivers at $expected"
        }


        # Record 0082: one older printer set, built from the selected class source.
    }

    if ($Family -in @("all", "printer")) {
        $prOut = Join-Path $Root "out\class\printer"
        if (Test-Path -LiteralPath $prOut) { Remove-Item -LiteralPath $prOut -Recurse -Force }
        if (-not (Test-Pinned "scripts/build-prn.ps1") -or
            -not (Test-Pinned "docs/design/0058-printer-older-systems.md")) {
            Write-Host "out\class\printer: not built: the class pin has no older-systems printer route"
        } else {
            Test-PinnedFiles @("src/class/printer", "src/adapt", "src/common", "src/include", "scripts/build-prn.ps1", "scripts/build-prnmon.ps1", "scripts/check-imports.ps1", "scripts/imports")
            $prObj = Join-Path $Root "obj\class\printer"
            $prArgs = $kitArgs + @("-Out", $prObj)
            & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ClassDir "scripts\build-prn.ps1") @prArgs
            if ($LASTEXITCODE -ne 0) { throw "printer driver build failed" }
            $pmObj = Join-Path $prObj "monitor"
            & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ClassDir "scripts\build-prnmon.ps1") -Msvc $Msvc6 -Ddk98 $Ddk98 -Out $pmObj
            if ($LASTEXITCODE -ne 0) { throw "printer monitor build failed" }
            Copy-Built (Join-Path $prObj "x86\rdcuprn.sys") (Join-Path $prOut "rdcuprn.sys") (Join-Path $lists "rdcuprn.imports") $prOut
            Copy-Built (Join-Path $pmObj "rdcuprmn.dll") (Join-Path $prOut "rdcuprmn.dll") (Join-Path $lists "rdcuprmn.imports") $prOut
            $prText = [System.IO.File]::ReadAllText((Join-Path $Root "src\wdm\class\rdcuprnw.inf"), [System.Text.Encoding]::ASCII)
            [System.IO.File]::WriteAllText((Join-Path $prOut "rdcuprnw.inf"), (Set-DriverVerDate $prText $date $Root), [System.Text.Encoding]::ASCII)
        }

        # Record 0097: build the x86 front ends with the NT-only INF inputs.
    }

    if ($Family -in @("all", "ntav")) {
        $avOut = Join-Path $Root "out\class\ntav"
        if (Test-Path -LiteralPath $avOut) {
            foreach ($rel in @("out", "out\class", "out\class\ntav")) {
                $item = Get-Item -LiteralPath (Join-Path $Root $rel) -Force
                if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                    throw "Cannot clear audio and MIDI output through $($item.FullName)"
                }
            }
            $avResolved = (Resolve-Path -LiteralPath $avOut).Path
            if ($avResolved -ne $avOut) { throw "Unexpected audio and MIDI output path $avResolved" }
            Remove-Item -LiteralPath $avResolved -Recurse -Force
        }
        $avSources = @(
            @{ Name = "rdcuaud"; Inf = "rdcuauwn.inf"; Build = "build-aufe.ps1"; Source = "src/class/audio" },
            @{ Name = "rdcumidi"; Inf = "rdcumdwn.inf"; Build = "build-midi.ps1"; Source = "src/class/midi" }
        )
        if ((Test-Pinned "docs/design/0050-midi-in-the-audio-driver.md") -and
            (Test-Pinned "scripts/build-aufe.ps1") -and (Test-Pinned "scripts/build-midi.ps1")) {
            [void](New-Item -ItemType Directory -Force -Path $avOut)
            $avStamp = Join-Path $avOut "class.commit"
            Set-Content -LiteralPath $avStamp -Value "incomplete" -Encoding ASCII
            $avArgs = $kitArgs
            if ($Wdk -ne "") { $avArgs += @("-Wdk", $Wdk) }
            foreach ($e in $avSources) {
                $name = $e.Name
                $build = "scripts/$($e.Build)"
                Test-PinnedFiles @($e.Source, "src/class/midi", "src/adapt", "src/common",
                                   "src/include", $build, "scripts/check-imports.ps1", "scripts/imports")
                $avObj = Join-Path $Root "obj\class\$name"
                & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ClassDir $build) @avArgs -Out $avObj
                if ($LASTEXITCODE -ne 0) { throw "$name build failed" }
                $image = "$name.sys"
                Copy-Built (Join-Path $avObj "x86\$image") (Join-Path $avOut $image) (Join-Path $lists "$name.imports") $avOut
                $inf = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\class\$($e.Inf)"), [Text.Encoding]::ASCII)
                [IO.File]::WriteAllText((Join-Path $avOut $e.Inf), (Set-DriverVerDate $inf $date $Root), [Text.Encoding]::ASCII)
            }
            $avImages = @((Join-Path $avOut "rdcuaud.sys"), (Join-Path $avOut "rdcumidi.sys"))
            & (Join-Path $PSScriptRoot "check-imports.ps1") -Root $Root -Path $avImages
            if ($LASTEXITCODE -ne 0) { throw "hosted audio and MIDI import check failed" }
            Set-Content -LiteralPath $avStamp -Value $expected -Encoding ASCII
        } else {
            Write-Host "out\class\ntav: the class pin has no complete audio and MIDI build"
        }
    }

    if ($Family -in @("all", "hidclass")) {
        $hcOut = Join-Path $Root "out\class\hidclass"
        if (Test-Path -LiteralPath $hcOut) { Remove-Item -LiteralPath $hcOut -Recurse -Force }
        if (-not (Test-Pinned "scripts/build-hidclass.ps1")) {
            Write-Host "out\class\hidclass: not built: rdc-usb-function-drivers at $expected has no scripts\build-hidclass.ps1"
        } else {
            Test-PinnedFiles @("src/basic/standin/hidclass", "src/basic/hid", "src/common", "src/include", "scripts/build-hidclass.ps1", "scripts/check-imports.ps1", "scripts/imports")
            $hcObj = Join-Path $Root "obj\class\hidclass"
            if (Test-Path -LiteralPath $hcObj) { Remove-Item -LiteralPath $hcObj -Recurse -Force }
            $hcArgs = $kitArgs + @("-Out", $hcObj)
            & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ClassDir "scripts\build-hidclass.ps1") @hcArgs
            if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers' build-hidclass.ps1 failed (exit $LASTEXITCODE)"; exit 1 }
            Copy-Built (Join-Path $hcObj "x86\hidclass.sys") (Join-Path $hcOut "hidclass.sys") (Join-Path $lists "hidclass.imports") $hcOut
            Write-Ok "out\class\hidclass: hidclass.sys with its import list, of rdc-usb-function-drivers at $expected; for Windows 95 and NT 3.1 to 4.0, in no family folder of 98 to 10 (question 1271)"
        }
    }

}

# ---- the webcam driver, rdcuvdu.sys (design record 0062, section 9.1) ----
# Where the pinned commit holds that repository's scripts\build-video.ps1:
# the image built by it into obj\class\video, held to the one file
# src\wdm\class\rdcuvdu.inf's [SourceDisksFiles] names, and copied to
# out\class\video with its import list and the INF, dated as the
# minidriver's is. scripts\make-packages.ps1 carries the pair in USBDRV\video\98-me\
# and USBDRV\video\nt-x86\, with the viewer where the pin builds it.
# A pinned commit without build-video.ps1 builds none.
if ($Family -in @("all", "video")) {
    $vdOut = Join-Path $Root "out\class\video"
    if (Test-Path -LiteralPath $vdOut) { Remove-Item -LiteralPath $vdOut -Recurse -Force }
    if (-not (Test-Pinned "scripts/build-video.ps1")) {
        Write-Host "out\class\video: not built: rdc-usb-function-drivers at $expected has no scripts\build-video.ps1; the webcam driver comes with the pin that brings it"
    } else {
        $vdPaths = @("src/class/video", "src/adapt", "src/common", "src/include", "scripts/build-video.ps1", "scripts/check-imports.ps1", "scripts/imports")
        $vdHasViewer = Test-Pinned "scripts/build-viewer.ps1"
        if ($vdHasViewer) { $vdPaths += "scripts/build-viewer.ps1" }
        Test-PinnedFiles $vdPaths
        $vdInf = Join-Path $Root "src\wdm\class\rdcuvdu.inf"
        & (Join-Path $PSScriptRoot "check-video-inf.ps1") -Path $vdInf
        if ($LASTEXITCODE -ne 0) { exit 1 }
        $vdText = [System.IO.File]::ReadAllText($vdInf, [System.Text.Encoding]::ASCII)
        $vdImage = @()
        $inFiles = $false
        foreach ($l in ($vdText -split "`r`n")) {
            $t = ($l -split ";")[0].Trim()
            if ($t -match '^\[(.+)\]$') { $inFiles = ($Matches[1].Trim() -ieq "SourceDisksFiles"); continue }
            if ($inFiles -and $t -ne "") { $vdImage += ($t -split "=")[0].Trim() }
        }
        if ($vdImage.Count -ne 1) { Write-Err "src\wdm\class\rdcuvdu.inf names $($vdImage.Count) file(s) under [SourceDisksFiles], not one image"; exit 1 }
        $rdcVideo = Get-ClassReleaseFiles $expected
        if ($env:RDCU_RELEASE_BUILD -eq "1" -and $rdcVideo.Count -gt 0) {
            # The signed release inventory already supplies both images.
            # Windows still owns and stamps their package INF.
            foreach ($name in @($vdImage[0], "rdcucam.exe")) {
                $row = $rdcVideo["USBDRV/video/98-me/$name"]
                if (-not $row) { throw "The function-driver inventory lacks $name" }
                $path = Join-Path $ClassDir ("releases\" + $row.Source)
                if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $row.Hash) {
                    throw "$path differs from the pinned video payload"
                }
                $list = Join-Path $lists (([IO.Path]::GetFileNameWithoutExtension($name)) + ".imports")
                Copy-Built $path (Join-Path $vdOut $name) $list $vdOut
            }
            [IO.File]::WriteAllText((Join-Path $vdOut "rdcuvdu.inf"), (Set-DriverVerDate $vdText $date $Root),
                [Text.Encoding]::ASCII)
            exit 0
        }
        $vdObj = Join-Path $Root "obj\class\video"
        if (Test-Path -LiteralPath $vdObj) { Remove-Item -LiteralPath $vdObj -Recurse -Force }
        $vdArgs = $kitArgs + @("-Out", $vdObj)
        & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ClassDir "scripts\build-video.ps1") @vdArgs
        if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers' build-video.ps1 failed (exit $LASTEXITCODE)"; exit 1 }
        $built = @(Get-ChildItem -LiteralPath (Join-Path $vdObj "x86") -File -Filter "*.sys")
        if ($built.Count -ne 1 -or $built[0].Name -ine $vdImage[0]) { Write-Err "build-video.ps1 made $(@($built | ForEach-Object { $_.Name }) -join ', '), not the one image src\wdm\class\rdcuvdu.inf names, $($vdImage[0])"; exit 1 }
        $vdViewer = Join-Path $vdObj "x86\rdcucam.exe"
        if ($vdHasViewer -and -not (Test-Path -LiteralPath $vdViewer -PathType Leaf)) { Write-Err "$vdViewer was not made"; exit 1 }
        Copy-Built $built[0].FullName (Join-Path $vdOut $vdImage[0]) (Join-Path $lists ("{0}.imports" -f [System.IO.Path]::GetFileNameWithoutExtension($vdImage[0]))) $vdOut
        [System.IO.File]::WriteAllText((Join-Path $vdOut "rdcuvdu.inf"), (Set-DriverVerDate $vdText $date $Root), [System.Text.Encoding]::ASCII)
        Write-Ok "out\class\video: $($vdImage[0]), its import list and rdcuvdu.inf, of rdc-usb-function-drivers at $expected"
        if ($vdHasViewer) {
            Copy-Built $vdViewer (Join-Path $vdOut "rdcucam.exe") (Join-Path $lists "rdcucam.imports") $vdOut
            Write-Ok "out\class\video\rdcucam.exe: standalone camera viewer, of rdc-usb-function-drivers at $expected"
        }
    }
}

# ---- the HID minidriver, for the older systems (record 0053, question 1108) ----
if ($ReleaseScope -eq "98-up" -or $Family -notin @("all", "hidmini")) { exit 0 }
& (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "check-wwinf.ps1") -Root $Root
if ($LASTEXITCODE -ne 0) { Write-Err "the older systems' INF check failed"; exit 1 }
$hmInf = Join-Path $Root "src\wdm\class\rdcuhdu.inf"
$hmOut = Join-Path $Root "out\class\hidmini"
if (Test-Path -LiteralPath $hmOut) { Remove-Item -LiteralPath $hmOut -Recurse -Force }
# git says on stderr that the path is not there, which is no error here.
$ErrorActionPreference = "Continue"
& git -C $ClassDir cat-file -e "${expected}:scripts/build-hidmini.ps1" 2>$null
$hmThere = ($LASTEXITCODE -eq 0)
$ErrorActionPreference = "Stop"
if (-not $hmThere) {
    Write-Host "out\class\hidmini: not built: rdc-usb-function-drivers at $expected has no scripts\build-hidmini.ps1; the minidriver comes with the pin that brings it"
    exit 0
}
$hmPaths = @("src/basic/hid", "src/basic/standin/hidclass/hidclass.def", "src/adapt", "src/common", "src/include",
             "scripts/build-hidmini.ps1", "scripts/check-imports.ps1", "scripts/imports")
if ($head -ne $expected) {
    & git -C $ClassDir diff --quiet $expected HEAD -- @hmPaths 2>$null
    if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers is at $head, whose files under $($hmPaths -join ', ') differ from those of $expected, the commit src\wdm\class.commit expects"; exit 1 }
}
$dirty = @(& git -C $ClassDir status --porcelain -- @hmPaths 2>$null)
if ($dirty.Count -gt 0) { Write-Host "WARNING: rdc-usb-function-drivers has $($dirty.Count) changed file(s) under $($hmPaths -join ', '); building them as they are, which is not commit $expected" -ForegroundColor Yellow }
# The image's name: the INF's one row of [SourceDisksFiles], which the check
# above holds to one .sys within 8.3.
$hmText = [System.IO.File]::ReadAllText($hmInf, [System.Text.Encoding]::ASCII)
$hmImage = $null
$inFiles = $false
foreach ($l in ($hmText -split "`r`n")) {
    $t = ($l -split ";")[0].Trim()
    if ($t -match '^\[(.+)\]$') { $inFiles = ($Matches[1].Trim() -ieq "SourceDisksFiles"); continue }
    if ($inFiles -and $t -ne "") { $hmImage = ($t -split "=")[0].Trim() }
}
if (-not $hmImage) { Write-Err "src\wdm\class\rdcuhdu.inf names no image under [SourceDisksFiles]"; exit 1 }
$hmObj = Join-Path $Root "obj\class\hidmini"
if (Test-Path -LiteralPath $hmObj) { Remove-Item -LiteralPath $hmObj -Recurse -Force }
$hmArgs = @("-Msvc", $Msvc6, "-Ddk", $Ddk, "-Out", $hmObj)
if ($Ddk98 -ne "") { $hmArgs += @("-Ddk98", $Ddk98) }
if ($CoreDir -ne "") { $hmArgs += @("-CoreDir", $CoreDir) }
& (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ClassDir "scripts\build-hidmini.ps1") @hmArgs
if ($LASTEXITCODE -ne 0) { Write-Err "rdc-usb-function-drivers' build-hidmini.ps1 failed (exit $LASTEXITCODE)"; exit 1 }
$built = @(Get-ChildItem -LiteralPath (Join-Path $hmObj "x86") -File -Filter "*.sys")
if ($built.Count -ne 1 -or $built[0].Name -ine $hmImage) { Write-Err "build-hidmini.ps1 made $(@($built | ForEach-Object { $_.Name }) -join ', '), not the one image src\wdm\class\rdcuhdu.inf names, $hmImage"; exit 1 }
$hmList = Join-Path $ClassDir ("scripts\imports\{0}.imports" -f [System.IO.Path]::GetFileNameWithoutExtension($hmImage))
if (-not (Test-Path -LiteralPath $hmList -PathType Leaf)) { Write-Err "rdc-usb-function-drivers has no import list $hmList for $hmImage"; exit 1 }
[void](New-Item -ItemType Directory -Path $hmOut)
Copy-Item -LiteralPath $built[0].FullName -Destination (Join-Path $hmOut $hmImage)
Copy-Item -LiteralPath $hmList -Destination $hmOut
[System.IO.File]::WriteAllText((Join-Path $hmOut "rdcuhdu.inf"), (Set-DriverVerDate $hmText $date $Root), [System.Text.Encoding]::ASCII)
Write-Ok "out\class\hidmini: $hmImage, its import list and rdcuhdu.inf, of rdc-usb-function-drivers at $expected"
exit 0
