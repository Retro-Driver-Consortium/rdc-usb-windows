# build-ntboot.ps1 - the build of src\ntboot: rdcuboot.sys, the boot piece of
# NT 3.1 to 4.0's driver disk under rdc-winwdm (design record 0068, sections
# 3.1 and 6; roadmap task 19.5), from a package's nt3-4\ folder and its USBDRV\<class>\nt3-4\ class folders (staged flat by
# make-packages.ps1, the -Winwdm folder):
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-ntboot.ps1
#       -Winwdm <flat folder of the package's nt3-4\ files> -Out <folder>
#       [-Root <tree>] [-Msvc <dir>] [-Ddk <dir>]
#       [-ProviderSet Full|Ehci|Xhci]
#
# Called by scripts\make-packages.ps1 for each flavour once nt3-4\ holds the
# hosted images and their INFs, so that the images the piece carries are the
# bytes of that folder by construction. Into -Out it writes rdcuboot.sys,
# txtsetup.oem and rdcuboot.tag (src\ntboot's), and rdcukeys.txt, the key
# list the piece carries, for scripts\check-ntboot.py. Full (the default)
# carries the available hosted drivers. Ehci and Xhci carry their named
# controller, HIDCLASS, RDCUHDU and RDCUMSC, with matching hosted keys.
#
# 1. The key list's generator, src\ntboot\rdcukeys.c with the installer's
#    INF reader src\installer\rdcu_inst_nt.c, built for the build host with
#    MSVC 6.0 (cl /W3 /WX /Za, its own C run time), as the host suites are
#    (tests\run-host-tests.ps1), and run on the INFs of nt3-4\: rdcuxhcw.inf
#    (rdcuxhci, xhci), rdcuehcw.inf (rdcuehci, ehci) and rdcuhdu.inf (rdcuhdu,
#    child), rdcumscw.inf (rdcumsc, child) and rdcuserw.inf (rdcuser, child),
#    selected by -ProviderSet. Full requires the xHCI INF and image and
#    lists the other hosted keys where both inputs are present. Ehci and
#    Xhci require their selected images and all applicable INFs.
#    It writes rdcukeys.txt and the [Config.wdmhost] lines, which must be
#    src\ntboot\txtsetup.oem's own, line for line (question 1761: the wait
#    values alone).
# 2. The resource script, rdcuboot.rc, written in the stage: one RCDATA per
#    file selected by -ProviderSet from nt3-4\ (rdcuxhci.sys,
#    rdcuehci.sys, rdcuhdu.sys, hidclass.sys, rdcumsc.sys and rdcuser.sys),
#    named by its stem in upper case, as rdcubtp.c's RdcubResName names a
#    file the host asks for, and RDCUKEYS, the key list.
# 3. The image, by the NT 4.0 DDK's build.exe and makefile.def driving
#    MSVC 6.0, as scripts\build-nt.ps1 builds src\nt (its environment, and
#    TARGETPATH=obj and DRIVER_ALIGNMENT=0x200 on nmake's command line); the
#    stage is out\ntboot\stage\<the -Out folder's name>, nothing written
#    under src\. A build failed when it left build.err or no image.
#
# Kits: -Msvc, else the environment variable RDCU_MSVC6, else tools\MSVC600;
# -Ddk, else RDCU_NT4DDK, else tools\nt4ddk. No path may hold a space.
#
# Exit 0 when the three files are written; 1 otherwise.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Winwdm,
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Root = "",
    [string]$Msvc = "",
    [string]$Ddk = "",
    [ValidateSet("Full", "Ehci", "Xhci")][string]$ProviderSet = "Full"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
$releaseBuild = $env:RDCU_RELEASE_BUILD -eq "1"
if ($releaseBuild) { . (Join-Path $PSScriptRoot "release-command.ps1") }
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Msvc -eq "") { $Msvc = if ($env:RDCU_MSVC6) { $env:RDCU_MSVC6 } else { Join-Path $Root "tools\MSVC600" } }
if ($Ddk -eq "") { $Ddk = if ($env:RDCU_NT4DDK) { $env:RDCU_NT4DDK } else { Join-Path $Root "tools\nt4ddk" } }

if (-not (Test-Path -LiteralPath $Winwdm -PathType Container)) { Write-Err "no folder of the package's nt3-4\ files at $Winwdm"; exit 1 }
$Winwdm = (Resolve-Path -LiteralPath $Winwdm).Path
if (-not (Test-Path -LiteralPath (Join-Path $Msvc "VC98\BIN\CL.EXE"))) { Write-Err "no MSVC 6.0 at $Msvc (VC98\BIN\CL.EXE; -Msvc or RDCU_MSVC6)"; exit 1 }
if (-not (Test-Path -LiteralPath (Join-Path $Ddk "bin\i386\free\BUILD.EXE")) -or
    -not (Test-Path -LiteralPath (Join-Path $Ddk "inc\MAKEFILE.DEF"))) {
    Write-Err "no NT 4.0 DDK at $Ddk (bin\i386\free\BUILD.EXE, inc\MAKEFILE.DEF; -Ddk or RDCU_NT4DDK)"
    exit 1
}
$Msvc = (Resolve-Path -LiteralPath $Msvc).Path
$Ddk = (Resolve-Path -LiteralPath $Ddk).Path
if (-not (Test-Path -LiteralPath $Out)) { [void](New-Item -ItemType Directory -Path $Out) }
$Out = (Resolve-Path -LiteralPath $Out).Path
$src = Join-Path $Root "src\ntboot"
$stage = Join-Path $Root ("out\ntboot\stage\" + (Split-Path -Leaf $Out))
foreach ($p in @($Root, $Msvc, $Ddk, $stage)) {
    if ($p -match " ") { Write-Err "a path holds a space, which the DDK's build cannot take: $p"; exit 1 }
}
Write-Step "src\ntboot: rdcuboot.sys from $Winwdm"
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
[void](New-Item -ItemType Directory -Path $stage)

# ---- the files carried and the drivers whose keys are listed -----------------
$carried = @("rdcuxhci.sys", "rdcuehci.sys", "rdcuhdu.sys", "hidclass.sys", "rdcumsc.sys", "rdcuser.sys")
$drivers = @(
    @{ Name = "rdcuxhci"; Image = "rdcuxhci.sys"; Inf = "rdcuxhcw.inf"; Kind = "xhci"; Must = $true }
    @{ Name = "rdcuehci"; Image = "rdcuehci.sys"; Inf = "rdcuehcw.inf"; Kind = "ehci"; Must = $false }
    @{ Name = "rdcuhdu";  Image = "rdcuhdu.sys";  Inf = "rdcuhdu.inf";  Kind = "child"; Must = $false }
    @{ Name = "rdcumsc";  Image = "rdcumsc.sys";  Inf = "rdcumscw.inf"; Kind = "child"; Must = $false }
    @{ Name = "rdcuser";  Image = "rdcuser.sys";  Inf = "rdcuserw.inf"; Kind = "child"; Must = $false }
)
if ($ProviderSet -ne "Full") {
    $controller = if ($ProviderSet -eq "Ehci") { "rdcuehci" } else { "rdcuxhci" }
    $carried = @("$controller.sys", "rdcuhdu.sys", "hidclass.sys", "rdcumsc.sys")
    $drivers = @($drivers | Where-Object { $carried -contains $_.Image })
}
$genArgs = @()
foreach ($d in $drivers) {
    $img = Join-Path $Winwdm $d.Image
    $inf = Join-Path $Winwdm $d.Inf
    $both = (Test-Path -LiteralPath $img -PathType Leaf) -and (Test-Path -LiteralPath $inf -PathType Leaf)
    if (-not $both) {
        if ($d.Must -or $ProviderSet -ne "Full") { Write-Err "$Winwdm holds no $($d.Image) with $($d.Inf), which the piece must carry"; exit 1 }
        Write-Host "  $($d.Name): not in nt3-4\, its keys not listed"
        continue
    }
    $genArgs += @($d.Name, $d.Image, $inf, $d.Kind)
    if ($carried -notcontains $d.Image) { $carried += $d.Image }
}
$res = @()
foreach ($n in $carried) {
    $p = Join-Path $Winwdm $n
    if (-not (Test-Path -LiteralPath $p -PathType Leaf)) {
        if ($ProviderSet -ne "Full") { Write-Err "$Winwdm holds no $n for the $ProviderSet provider"; exit 1 }
        continue
    }
    Copy-Item -LiteralPath $p -Destination $stage
    $res += $n
}

# ---- 1. the key list ---------------------------------------------------------
foreach ($f in @("rdcukeys.c", "rdcukeys.h")) { Copy-Item -LiteralPath (Join-Path $src $f) -Destination $stage }
foreach ($f in @("rdcu_inst_nt.c", "rdcu_inst_nt.h")) { Copy-Item -LiteralPath (Join-Path $Root "src\installer\$f") -Destination $stage }
$genLines = @(
    "@echo off",
    "set ""PATH=$Msvc\VC98\BIN;$Msvc\Common\MSDev98\Bin;%SystemRoot%\system32""",
    "set ""INCLUDE=$Msvc\VC98\INCLUDE""",
    "set ""LIB=$Msvc\VC98\LIB""",
    "cd /d ""$stage"""
)
if ($releaseBuild) { $genLines += Get-ReleaseCommandCheck ($genLines.Count + 2) }
$genLines += "cl /nologo /W3 /WX /Za /Ferdcukeys.exe rdcukeys.c rdcu_inst_nt.c > gen-cl.log 2>&1 || exit /b 1"
$genCmd = Join-Path $stage "rdcu-gen.cmd"
[System.IO.File]::WriteAllText($genCmd, (($genLines -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
if ($releaseBuild) {
    Assert-ReleaseBatch $genCmd
    & cmd /c "`"$genCmd`"" | Out-Host
    $genExit = $LASTEXITCODE
    $genLog = Join-Path $stage "gen-cl.log"
    if (Test-Path -LiteralPath $genLog -PathType Leaf) { Get-Content -LiteralPath $genLog | Out-Host }
    if ($genExit -ne 0) { exit $genExit }
} else { & cmd /c "`"$genCmd`"" | Out-Null }
$gen = Join-Path $stage "rdcukeys.exe"
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $gen)) {
    Write-Err "rdcukeys.exe: the build failed (see $(Join-Path $stage "gen-cl.log"))"
    foreach ($l in @(Get-Content -LiteralPath (Join-Path $stage "gen-cl.log") -ErrorAction SilentlyContinue)) { Write-Host "  $l" }
    exit 1
}
$keys = Join-Path $stage "rdcukeys.txt"
$cfg = Join-Path $stage "config.txt"
$ErrorActionPreference = "Continue"
$genOut = @(& $gen $keys $cfg @genArgs 2>&1 | ForEach-Object { "$_" })
$genExit = $LASTEXITCODE
$ErrorActionPreference = "Stop"
foreach ($l in $genOut) { Write-Host "  $l" }
if ($genExit -ne 0) { Write-Err "rdcukeys.exe failed (exit $genExit)"; exit 1 }

# The disk's [Config.wdmhost] must be the generator's, line for line.
$oem = Join-Path $src "txtsetup.oem"
$inSect = $false
$oemCfg = @()
foreach ($l in [System.IO.File]::ReadAllLines($oem)) {
    $t = $l.Trim()
    if ($t -match '^\[(.+)\]$') { $inSect = ($Matches[1] -ieq "Config.wdmhost"); continue }
    if ($inSect -and $t -ne "" -and -not $t.StartsWith(";")) { $oemCfg += $t }
}
$genCfg = @([System.IO.File]::ReadAllLines($cfg) | Where-Object { $_.Trim() -ne "" } | ForEach-Object { $_.Trim() })
if (($oemCfg -join "`n") -cne ($genCfg -join "`n")) {
    Write-Err "src\ntboot\txtsetup.oem's [Config.wdmhost] is not the generator's: it holds $($oemCfg.Count) line(s), the generator wrote $($genCfg.Count) ($cfg)"
    exit 1
}
Write-Ok "the key list: $((Get-Item -LiteralPath $keys).Length) bytes; [Config.wdmhost] is the generator's, $($genCfg.Count) line(s)"

# ---- 2. the resource script --------------------------------------------------
$rc = @("/* rdcuboot.rc - written by scripts\build-ntboot.ps1: the files the piece carries */")
foreach ($n in $res) { $rc += ("{0} RCDATA ""{1}""" -f [IO.Path]::GetFileNameWithoutExtension($n).ToUpperInvariant(), $n) }
$rc += "RDCUKEYS RCDATA ""rdcukeys.txt"""
[System.IO.File]::WriteAllText((Join-Path $stage "rdcuboot.rc"), (($rc -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)

# ---- 3. the image -------------------------------------------------------------
foreach ($f in @("rdcuboot.c", "rdcubtp.c", "rdcubtp.h", "SOURCES", "MAKEFILE")) { Copy-Item -LiteralPath (Join-Path $src $f) -Destination $stage }
$buildOptions = "-nmake TARGETPATH=obj -nmake DRIVER_ALIGNMENT=0x200"
$envLines = @(
    "@echo off",
    "set ""BASEDIR=$Ddk""",
    "set ""PATH=$Ddk\bin\i386\free;$Msvc\VC98\BIN;$Msvc\Common\MSDev98\Bin;%SystemRoot%\system32""",
    "set ""INCLUDE=$Msvc\VC98\INCLUDE""",
    "set ""LIB=""",
    "set ""NTMAKEENV=$Ddk\inc""",
    "set ""BUILD_MAKE_PROGRAM=nmake.exe""",
    "set ""BUILD_DEFAULT=-ei -nmake -i""",
    "set ""BUILD_DEFAULT_TARGETS=-386""",
    "set ""Cpu=i386""",
    "set ""DDKBUILDENV=free""",
    "set ""C_DEFINES=-D_IDWBUILD""",
    "set ""NTDBGFILES=1""",
    "set ""NTDEBUG=""",
    "set ""NTDEBUGTYPE=""",
    "set ""MSC_OPTIMIZATION=""",
    "set ""_OBJ_DIR=obj""",
    "set ""NEW_CRTS=1""",
    "set ""_NTROOT=$Ddk""",
    "cd /d ""$stage""",
    "if not exist obj\i386\free mkdir obj\i386\free",
    $(if ($releaseBuild) {
        '"{0}\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "{1}\invoke-kit-build.ps1" -BuildOptions "{2}"' -f $PSHOME, $PSScriptRoot, $buildOptions
    } else { "build -cZ $buildOptions" })
)
$cmdFile = Join-Path $stage "rdcu-build.cmd"
[System.IO.File]::WriteAllText($cmdFile, (($envLines -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
if ($releaseBuild) {
    Assert-ReleaseBatch $cmdFile
    & cmd /c "`"$cmdFile`"" | Out-Host
    $buildExit = $LASTEXITCODE
    foreach ($name in @("build.log", "build.wrn", "build.err")) {
        $log = Join-Path $stage $name
        if (Test-Path -LiteralPath $log -PathType Leaf) {
            Write-Host "--- $log ---"
            Get-Content -LiteralPath $log | Out-Host
        }
    }
    if ($buildExit -ne 0) { exit $buildExit }
} else { & cmd /c "`"$cmdFile`"" | Out-Null }
$image = Join-Path $stage "obj\i386\free\rdcuboot.sys"
$err = Join-Path $stage "build.err"
if ((Test-Path -LiteralPath $err) -or -not (Test-Path -LiteralPath $image)) {
    $why = if (Test-Path -LiteralPath $err) { "see $err" } else { "no image; see $(Join-Path $stage "build.log")" }
    Write-Err "rdcuboot.sys: the build failed ($why)"
    if (Test-Path -LiteralPath $err) { foreach ($l in @(Get-Content -LiteralPath $err | Select-Object -First 30)) { Write-Host "  $l" } }
    exit 1
}
$warnings = 0
$wrn = Join-Path $stage "build.wrn"
if (Test-Path -LiteralPath $wrn) {
    $wl = @(Get-Content -LiteralPath $wrn | Where-Object { $_ -match "warning [A-Z]+\d+" })
    $warnings = $wl.Count
    foreach ($l in $wl) { Write-Host "  $l" }
}
if ($warnings -gt 0) {
    # As the drivers here are built: a warning fails the build (an
    # undeclared kernel routine, for one, links against the wrong name).
    Write-Err "rdcuboot.sys: $warnings compiler or linker warning line(s); the build fails on any (see $wrn)"
    exit 1
}
Copy-Item -LiteralPath $image -Destination $Out -Force
foreach ($f in @("txtsetup.oem", "rdcuboot.tag")) { Copy-Item -LiteralPath (Join-Path $src $f) -Destination $Out -Force }
Copy-Item -LiteralPath $keys -Destination $Out -Force
$size = (Get-Item -LiteralPath (Join-Path $Out "rdcuboot.sys")).Length
# The stage goes once the build is good: it holds rdcukeys.exe, a program of
# the build host with no import list, and copies of the carried images,
# which the import check (every binary under out\) would read again.
Remove-Item -LiteralPath $stage -Recurse -Force
Write-Ok "rdcuboot.sys ($ProviderSet): $size bytes, carrying $($res -join ', ') and the key list; $warnings compiler or linker warning line(s)"
exit 0
