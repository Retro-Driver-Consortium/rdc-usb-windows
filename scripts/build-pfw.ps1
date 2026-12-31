# build-pfw.ps1 - the build of src\vxd\pfw: RDCUPFW.VXD, the static VxD of
# Windows 98 SE and ME that closes PCI bridges' prefetchable windows lying
# wholly above 4 GB (design record 0017, section 3.5; roadmap task 9.9), the
# release image and the test build's.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-pfw.ps1
#       [-Root <tree>] [-Watcom <dir>] [-W98Ddk <dir>]
#       [-W2kDdk <dir>]
#
# Run by scripts\build-vxd.ps1, and on its own: it takes nothing of
# rdc-usb-core.
#
# Question 286's toolchain: Open Watcom 2 emits i386 COFF directly and the
# Windows 98 SE DDK's LINK 5.12 /VXD, held to its SHA-256, links it. The
# map and COFF/LE relocation checks are in scripts\pfw\callcheck.py.
# No DDK header is compiled.
#
# Kits, each failing clearly when absent:
#   -Watcom, else RDCU_WATCOM, else WATCOM, else tools\watcom: Open Watcom 2's
#       installed tree
#   -W98Ddk, else RDCU_W98DDK, else tools\win98ddk-extracted when it is
#       there, else tools\win98ddk: the Windows 98 SE DDK, in either layout
#       (docs\build-and-test.md): its cabinets extracted with flattened names
#       (all\BINS_DDK\BIN_LINK.EXE), or its files placed by the kit's INFs
#       (bin\LINK.EXE); the same files, held to the same SHA-256 either way
#   -W2kDdk, else RDCU_W2KDDK, else tools\ntddk: the Windows 2000 DDK, whose
#       bin\rc.exe compiles the version resource
#   Python 3 on PATH.
#
# The version resource (src\vxd\pfw\rdcupfw.rc) is attached after the link by
# scripts\vxd-version.py, which writes what the 98 DDK's ADRC2VXD.EXE writes:
# the record after the last page, and its place in two fields of the LE
# header. The image as linked stays in the flavour's folder as rdcupfw.le.
#
# Output: out\vxd\x86\RDCUPFW.VXD, and out\vxd\x86\qemu\RDCUPFW.VXD, the test
# build's, which writes to port 0E9h; each flavour's stage, objects, map and
# disassembly in out\vxd\pfw\<flavour>, build.log in out\vxd\pfw.
# Exit 0 when both images passed every check, 1 otherwise; an image that fails
# one is not left in the output.
#
# Adapted from xHCI98 3.6.0.0 (https://github.com/yeokm1/xhci98),
# src/pfw/build.cmd and src/vsd/stage-ddk.ps1; see docs/legal-provenance.md.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$Watcom = "",
    [string]$W98Ddk = "",
    [string]$W2kDdk = "",
    [switch]$Shipped
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Watcom -eq "") { $Watcom = if ($env:RDCU_WATCOM) { $env:RDCU_WATCOM } elseif ($env:WATCOM) { $env:WATCOM } else { Join-Path $Root "tools\watcom" } }
if ($W98Ddk -eq "") {
    $W98Ddk = if ($env:RDCU_W98DDK) { $env:RDCU_W98DDK } else { Join-Path $Root "tools\win98ddk-extracted" }
    if (-not $env:RDCU_W98DDK -and -not (Test-Path -LiteralPath $W98Ddk -PathType Container)) { $W98Ddk = Join-Path $Root "tools\win98ddk" }
}

if ($W2kDdk -eq "") { $W2kDdk = if ($env:RDCU_W2KDDK) { $env:RDCU_W2KDDK } else { Join-Path $Root "tools\ntddk" } }
$rc = Join-Path $W2kDdk "bin\rc.exe"

# The images of an earlier run go first: whatever fails below, none is left.
$bin = Join-Path $Root "out\vxd\x86"
$work = Join-Path $Root "out\vxd\pfw"
foreach ($p in @((Join-Path $bin "RDCUPFW.VXD"), (Join-Path $bin "qemu\RDCUPFW.VXD"))) {
    if (Test-Path -LiteralPath $p) { Remove-Item -Force -LiteralPath $p }
}
if (Test-Path -LiteralPath $work) { Remove-Item -Recurse -Force -LiteralPath $work }

$wbin = $null
if ($Watcom -ne "") {
    foreach ($d in @("binnt64", "binnt")) {
        if (-not $wbin -and (Test-Path -LiteralPath (Join-Path $Watcom "$d\wcc386.exe"))) { $wbin = Join-Path $Watcom $d }
    }
}
if (-not $wbin) {
    Write-Err "no Open Watcom 2 at '$Watcom' (binnt64\wcc386.exe; -Watcom, RDCU_WATCOM, WATCOM or tools\watcom)"
    exit 1
}
if (-not (Test-Path -LiteralPath (Join-Path $wbin "wdis.exe"))) {
    Write-Err "no wdis.exe beside wcc386.exe in $wbin (the port checks)"
    exit 1
}
$py = (Get-Command python -ErrorAction SilentlyContinue)
if (-not $py) { Write-Err "no Python 3 on PATH (scripts\pfw's link checks)"; exit 1 }
$py = $py.Source
if (-not (Test-Path -LiteralPath $rc -PathType Leaf)) {
    Write-Err "no bin\rc.exe under '$W2kDdk' (the Windows 2000 DDK; -W2kDdk, RDCU_W2KDDK or tools\ntddk)"
    exit 1
}

# Whatever stops the build below, neither the kit's linker, no output, nor an
# image that has not passed its checks is left under out\: the import check
# reads every binary there.
$done = $false
function Clear-Work {
    foreach ($q in @((Join-Path $work "bin"), (Join-Path $work "release\RDCUPFW.VXD"), (Join-Path $work "qemu\RDCUPFW.VXD"))) {
        if (Test-Path -LiteralPath $q) { Remove-Item -Recurse -Force -LiteralPath $q }
    }
    if (-not $script:done) {
        foreach ($q in @((Join-Path $bin "RDCUPFW.VXD"), (Join-Path $bin "qemu\RDCUPFW.VXD"))) {
            if (Test-Path -LiteralPath $q) { Remove-Item -Force -LiteralPath $q }
        }
    }
}
try {
# The DDK's linker and its library, each held to its SHA-256 (members of
# BINS_DDK.CAB in the kit docs\build-and-test.md records: flattened names, or
# the place the kit's BINS_DDK.INF gives each).
$members = @(
    @{ Member = "BIN_LINK.EXE"; Placed = "bin\LINK.EXE"; To = "link.exe"; Sha = "62a80af374052f78c82d7e1407b662646fc80425aa38b63ea6d67ee0ff3cd259" },
    @{ Member = "BIN_MSPDB50.DLL"; Placed = "bin\MSPDB50.DLL"; To = "mspdb50.dll"; Sha = "30ba958542770c0b4ccc6171ad9ce28ca8c2f2a61df5058f1cfdab122ee245e1" }
)
$tools = Join-Path $work "bin"
New-Item -ItemType Directory -Force $tools, $bin, (Join-Path $bin "qemu") | Out-Null
foreach ($m in $members) {
    $src = $null
    foreach ($p in @((Join-Path $W98Ddk "all\BINS_DDK\$($m.Member)"), (Join-Path $W98Ddk $m.Placed))) {
        if (-not $src -and (Test-Path -LiteralPath $p -PathType Leaf)) { $src = $p }
    }
    if (-not $src) {
        Write-Err "no $($m.Member) under $W98Ddk (all\BINS_DDK\$($m.Member) or $($m.Placed): the Windows 98 SE DDK; -W98Ddk, RDCU_W98DDK, tools\win98ddk-extracted or tools\win98ddk)"
        exit 1
    }
    $got = (Get-FileHash -Algorithm SHA256 -LiteralPath $src).Hash.ToLowerInvariant()
    if ($got -ne $m.Sha) { Write-Err "$src has SHA-256 $got, not $($m.Sha)"; exit 1 }
    Copy-Item -LiteralPath $src -Destination (Join-Path $tools $m.To)
}

$log = Join-Path $work "build.log"
"build of src/vxd/pfw" | Set-Content -Encoding ASCII $log

. (Join-Path $PSScriptRoot "release-command.ps1")

function Run {
    param([string]$Exe, [string[]]$Arguments)
    Add-Content -Encoding ASCII $log ("> $Exe " + ($Arguments -join " "))
    if ([IO.Path]::GetFileName($Exe) -in @("wcc386.exe", "link.exe")) {
        $command = '"' + $Exe + '" ' + (($Arguments | ForEach-Object {
            if ($_ -match '\s') { '"' + $_ + '"' } else { $_ }
        }) -join " ")
        Assert-ReleaseCommand $command 4
    }
    $ErrorActionPreference = "Continue"
    $o = @(& $Exe @Arguments 2>&1 | ForEach-Object { "$_" })
    $rc = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
    if ($o.Count -gt 0) { Add-Content -Encoding ASCII $log $o; $o | ForEach-Object { Write-Host "  $_" } }
    if ($rc -ne 0) { Write-Err "$([System.IO.Path]::GetFileName($Exe)) failed ($rc); see $log"; exit 1 }
}

$env:PATH = "$wbin;$env:PATH"
$env:WATCOM = $Watcom
$env:INCLUDE = Join-Path $Watcom "h"
$powershell = (Get-Process -Id $PID).Path
$checks = Join-Path $PSScriptRoot "pfw"
Run $py @("-I", (Join-Path $checks "callcheck.py"), "--self-test")
Run $powershell @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Join-Path $checks "check-pfw.ps1"), "-SelfTest")

# Every unit, the data's after the code's, in xHCI98's link order.
$units = @("rdcu_pfw", "rdcu_pfw_scan", "rdcu_pfw_line", "rdcu_pfw_dec", "rdcu_pfw_io", "rdcu_pfw_data", "rdcu_pfw_mbox", "rdcu_pfw_ids")
$withCode = @("rdcu_pfw", "rdcu_pfw_scan", "rdcu_pfw_line", "rdcu_pfw_dec", "rdcu_pfw_io", "rdcu_pfw_mbox")
$pfw = Join-Path $Root "src\vxd\pfw"
foreach ($c in (Get-ChildItem -LiteralPath $pfw -Filter "*.c")) {
    if ($units -notcontains $c.BaseName) { Write-Err "src\vxd\pfw\$($c.Name) is not one of the units this build compiles"; exit 1 }
}

# One flavour: its stage keeps xHCI98's layout, the version header a folder
# above the sources, so that the #include arrives as it stands.
function Build-Flavour {
    param([string]$Flavour, [string]$Image)
    $o = Join-Path $work $Flavour
    $stage = Join-Path $o "pfw"
    New-Item -ItemType Directory -Force $stage | Out-Null
    Copy-Item -LiteralPath (Join-Path $Root "src\include\rdcu_version.h") -Destination $o
    foreach ($f in (Get-ChildItem -LiteralPath $pfw -File | Where-Object { @(".c", ".h", ".def", ".rc") -contains $_.Extension })) {
        Copy-Item -LiteralPath $f.FullName -Destination $stage
    }
    # -zp1: packed records, the layouts rdcu_pfw_scan.h gives byte for byte.
    # -zc: string literals in the code segment. -s: no stack probes. -zl
    # -zls: no default-library records. -oxi: inline inpd and outpd. -we: a
    # warning fails. -zld: no dependency records (each header's full path and
    # time stamp). The COFF file symbol remains in the intermediate only.
    $cf = @("-q", "-bt=windows", "-eoc", "-3r", "-zp1", "-zc", "-s", "-zl", "-zls", "-zld", "-oxi", "-w4", "-we", "-i=$(Join-Path $Watcom 'h')")
    if ($Flavour -eq "qemu") { $cf += "-dPFW_DEBUGCON" }
    $objs = @()
    foreach ($u in $units) {
        $ob = Join-Path $o "$u.obj"
        Run (Join-Path $wbin "wcc386.exe") ($cf + @("-fo=$ob", (Join-Path $stage "$u.c")))
        $objs += $ob
    }
    $new = Join-Path $o "RDCUPFW.VXD"
    $map = Join-Path $o "rdcupfw.map"
    # The DDB object needs the VxD code type and writable data (record 0135).
    Run (Join-Path $tools "link.exe") (@("/VXD", "/NOD", "/NOLOGO", "/SECTION:LDATA_vxdpn,ERW",
        "/OUT:$new", "/MAP:$map", "/DEF:$(Join-Path $stage 'rdcupfw.def')") + $objs)
    if (-not (Test-Path -LiteralPath $new -PathType Leaf)) { Write-Err "link.exe made no image; see $log"; exit 1 }
    $linked = Join-Path $o "rdcupfw.le"
    Copy-Item -LiteralPath $new -Destination $linked
    & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log $log -IncludeLinker
    if ($LASTEXITCODE -ne 0) { Write-Err "RDCUPFW.VXD ${Flavour}: the build must be warning-free (above)"; exit 1 }
    Run $py (@("-I", (Join-Path $checks "callcheck.py"), "--mailbox", $linked, $map) + $objs)
    $res = Join-Path $o "rdcupfw.res"
    Run $rc @("/fo$res", (Join-Path $stage "rdcupfw.rc"))
    Run $py @("-I", (Join-Path $PSScriptRoot "vxd-version.py"), $linked, $res, $new)
    Run $py @("-I", (Join-Path $PSScriptRoot "check-maker.py"), $new)

    # Every object is disassembled. In the release image no port instruction
    # may be outside rdcu_pfw_io.obj (the test build's debug-console writes
    # are its own). In both, rdcu_pfw_io.obj's ports are CF8h and CFCh alone
    # (xHCI98's record 32, section 8): each of its IN and OUT instructions
    # takes its port from DX (an immediate port is refused), and every value
    # it loads into DX or EDX is CF8h or CFCh.
    $port = '(?i)[ \t]((out|in)[sbwd]*[ \t]|(out|in)[sbwd]*$)'
    foreach ($u in $units) {
        $dis = @(& (Join-Path $wbin "wdis.exe") (Join-Path $o "$u.obj"))
        if ($LASTEXITCODE -ne 0) { Write-Err "wdis could not disassemble $u.obj"; exit 1 }
        $dis | Set-Content -Encoding ASCII (Join-Path $o "$u.dis")
        # wdis sees the literal prefix of COFF _TEXT as instructions.
        # Scan the disassembly from the first COFF function symbol.
        $first = & $py -I (Join-Path $checks "callcheck.py") --code-start (Join-Path $o "$u.obj")
        if ($LASTEXITCODE -ne 0 -or $first -notmatch '^-?[0-9]+$') { Write-Err "cannot find the start of code in $u.obj"; exit 1 }
        if ([int]$first -lt 0 -and $withCode -notcontains $u) { continue }
        if ([int]$first -lt 0) { Write-Err "$u.obj has no COFF function"; exit 1 }
        $code = @()
        foreach ($line in $dis) {
            if ($line -match '^Segment: ') {
                if ($line -notmatch '^Segment: _TEXT ') { break }
                continue
            }
            if ($line -match '^([0-9A-F]{4,8})  [0-9A-F]{2}[ \t]' -and [Convert]::ToInt32($Matches[1], 16) -ge [int]$first) {
                $code += $line
            }
        }
        if ($code.Count -eq 0) { Write-Err "$u.obj has no disassembled code"; exit 1 }
        $ports = @($code | Where-Object { $_ -match $port })
        if ($u -ne "rdcu_pfw_io") {
            if ($Flavour -ne "qemu" -and $ports.Count -gt 0) {
                Write-Err "$u.obj has a port instruction in the release build: $($ports[0])"
                exit 1
            }
            continue
        }
        if ($ports.Count -eq 0) { Write-Err "$u.obj has no port instruction"; exit 1 }
        foreach ($l in $ports) {
            if ($l -notmatch '(?i)[ \t]dx,|,dx') { Write-Err "$u.obj has a port instruction whose port is not DX: $l"; exit 1 }
        }
        $loads = @($code | Where-Object { $_ -match '(?i)mov[ \t]+e?dx,' })
        foreach ($l in $loads) {
            if ($l -notmatch '(?i)0x00000cf8|0x00000cfc') { Write-Err "$u.obj loads a port other than CF8h and CFCh: $l"; exit 1 }
        }
        if (@($loads | Where-Object { $_ -match '(?i)0x00000cf8' }).Count -eq 0) { Write-Err "$u.obj loads no port CF8h"; exit 1 }
    }
    $args2 = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Join-Path $checks "check-pfw.ps1"), $new, "-Root", $Root)
    if ($Flavour -eq "qemu") { $args2 += "-Qemu" }
    Run $powershell $args2
    # Put under its name only once every check above has passed.
    Move-Item -LiteralPath $new -Destination $Image
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $Image).Hash.ToLowerInvariant()
    $line = "RDCUPFW.VXD, ${Flavour}: $((Get-Item -LiteralPath $Image).Length) bytes, 0 warnings, SHA-256 $hash"
    Add-Content -Encoding ASCII $log $line
    Write-Ok $line
}

Build-Flavour "release" (Join-Path $bin "RDCUPFW.VXD")
if (-not $Shipped) { Build-Flavour "qemu" (Join-Path $bin "qemu\RDCUPFW.VXD") }
$done = $true
} finally {
    Clear-Work
}
exit 0
