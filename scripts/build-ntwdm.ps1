# build-ntwdm.ps1 - the build of tests\ntwdm: the WDM 1.0 test driver
# rdcuwtst.sys and its test program rdcuwctl.exe (roadmap task 25.4, the first
# reading on rdc-winwdm; docs\design\0013-nt-wdm-shim-below.md, section 13).
# The WDM shim this script once built first, src\ntwdm's rdcuwdm.sys, was
# retired (roadmap question 492's later answer): rdc-winwdm's WDMHOST hosts
# this project's drivers on NT 3.1 to 4.0.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-ntwdm.ps1
#       [-Root <tree>] [-Msvc <dir>] [-Ddk <dir>] [-W2kDdk <dir>]
#
# The test driver: the Windows 2000 DDK's free environment (the variables
# its setenv.bat sets, set directly) and MSVC 6.0, as src\wdm's x86 image
# is built (scripts\build-wdm.ps1), into
# out\ntwdm\x86\tests\ with its INF, the DriverVer date written in place of
# the tracked placeholder (RDCU_DRIVERVER_DATE, scripts\driverver.ps1). The test program: MSVC 6.0's cl and link with the
# NT 4.0 DDK's kernel32.lib and advapi32.lib, no C run time, marked 3.10, as the guest
# readings' programs are built (tests\guests\nt\loadtest\build.cmd).
#
# Kits: -Msvc, else RDCU_MSVC6, else tools\MSVC600; -Ddk, else RDCU_NT4DDK,
# else tools\nt4ddk; -W2kDdk, else RDCU_W2KDDK, else tools\ntddk
# (docs\build-and-test.md). No path may hold a space.
#
# Exit 0 when both images linked; 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$Msvc = "",
    [string]$Ddk = "",
    [string]$W2kDdk = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Msvc -eq "") { $Msvc = if ($env:RDCU_MSVC6) { $env:RDCU_MSVC6 } else { Join-Path $Root "tools\MSVC600" } }
if ($Ddk -eq "") { $Ddk = if ($env:RDCU_NT4DDK) { $env:RDCU_NT4DDK } else { Join-Path $Root "tools\nt4ddk" } }
if ($W2kDdk -eq "") { $W2kDdk = if ($env:RDCU_W2KDDK) { $env:RDCU_W2KDDK } else { Join-Path $Root "tools\ntddk" } }

if (-not (Test-Path -LiteralPath (Join-Path $Msvc "VC98\BIN\CL.EXE"))) { Write-Err "no MSVC 6.0 at $Msvc (VC98\BIN\CL.EXE; -Msvc or RDCU_MSVC6)"; exit 1 }
if (-not (Test-Path -LiteralPath (Join-Path $Ddk "bin\i386\free\BUILD.EXE"))) { Write-Err "no NT 4.0 DDK at $Ddk (bin\i386\free\BUILD.EXE; -Ddk or RDCU_NT4DDK)"; exit 1 }
if (-not (Test-Path -LiteralPath (Join-Path $W2kDdk "bin\setenv.bat"))) { Write-Err "no Windows 2000 DDK at $W2kDdk (bin\setenv.bat; -W2kDdk or RDCU_W2KDDK)"; exit 1 }
$Msvc = (Resolve-Path -LiteralPath $Msvc).Path
$Ddk = (Resolve-Path -LiteralPath $Ddk).Path
$W2kDdk = (Resolve-Path -LiteralPath $W2kDdk).Path
foreach ($p in @($Root, $Msvc, $Ddk, $W2kDdk)) {
    if ($p -match " ") { Write-Err "a path holds a space, which the DDKs' builds cannot take: $p"; exit 1 }
}

$tst = Join-Path $Root "tests\ntwdm"
$failed = 0
function Fail { param([string]$Why) Write-Err $Why; $script:failed = 1 }

# ---- the test driver -------------------------------------------------------------

function Build-TestDriver {
    Write-Step "tests\ntwdm: rdcuwtst.sys, x86 (WDM 1.0)"
    $stage = Join-Path $Root "out\ntwdm\stage\x86-tests"
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
    [void](New-Item -ItemType Directory -Path $stage)
    foreach ($n in @("rdcuwtst.c", "rdcuwt.h", "sources", "makefile")) { Copy-Item -LiteralPath (Join-Path $tst $n) -Destination $stage }
    # The variables the kit's setenv.bat sets for its free environment, with
    # its bin\ddkvars.bat's MSVC 6.0 paths, set here directly: setenv.bat
    # ends by running doskey with the kit's macro files, which needs an
    # interactive console and was seen to stop a build run from a script.
    # Its first lines are kept too: TMP taken from TEMP when unset, and
    # PROCESSOR_ARCHITECTURE set to x86 on a host that gives another value.
    $msvcDir = Join-Path $Msvc "VC98"
    $msdevDir = Join-Path $Msvc "Common\MSDev98"
    $cmd = @(
        "@echo off",
        "if ""%TMP%""=="""" set ""TMP=%TEMP%""",
        "set ""PROCESSOR_ARCHITECTURE=x86""",
        "set ""DDKROOT=""",
        "set ""MSVCDIR=$msvcDir""",
        "set ""MSDEVDIR=$msdevDir""",
        "set ""BASEDIR=$W2kDdk""",
        "set ""PATH=$W2kDdk\bin;$msvcDir\BIN;$msdevDir\BIN;%SystemRoot%\system32""",
        "set ""LIB=$W2kDdk\lib;$msvcDir\LIB""",
        "set ""INCLUDE=$W2kDdk\inc;$msvcDir\INCLUDE""",
        "set ""NTMAKEENV=$W2kDdk\bin""",
        "set ""BUILD_MAKE_PROGRAM=nmake.exe""",
        "set ""BUILD_DEFAULT=-ei -nmake -i""",
        "set ""Cpu=i386""",
        "set ""BUILD_DEFAULT_TARGETS=-386""",
        "set ""DDKBUILDENV=free""",
        "set ""BUILD_ALT_DIR=fre""",
        "set ""NTDBGFILES=1""",
        "set ""NTDEBUG=ntsdnodbg""",
        "set ""NTDEBUGTYPE=windbg""",
        "set ""MSC_OPTIMIZATION=""",
        "set ""NEW_CRTS=1""",
        "set ""SDK_INC_PATH=$W2kDdk\inc""",
        "set ""DDK_INC_PATH=$W2kDdk\inc\ddk""",
        "set ""WDM_INC_PATH=$W2kDdk\inc\ddk\wdm""",
        "set ""CRT_INC_PATH=$W2kDdk\inc""",
        "set ""OAK_INC_PATH=$W2kDdk\inc""",
        "set ""SDK_LIB_DEST=$W2kDdk\libfre""",
        "set ""DDK_LIB_DEST=$W2kDdk\libfre""",
        "set ""SDK_LIB_PATH=$W2kDdk\libfre\*""",
        "set ""DDK_LIB_PATH=$W2kDdk\libfre\*""",
        "set ""CRT_LIB_PATH=$W2kDdk\libfre\*""",
        "set ""COFFBASE_TXT_FILE=$W2kDdk\bin\coffbase.txt""",
        "cd /d ""$stage""",
        "build -cZ"
    )
    $cmdFile = Join-Path $stage "rdcu-build.cmd"
    [System.IO.File]::WriteAllText($cmdFile, (($cmd -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    & cmd /c "`"$cmdFile`"" | Out-Null
    $image = Join-Path $stage "objfre\i386\rdcuwtst.sys"
    $err = Join-Path $stage "buildfre.err"
    if ((Test-Path -LiteralPath $err) -or -not (Test-Path -LiteralPath $image)) {
        if (Test-Path -LiteralPath $err) { Get-Content -LiteralPath $err | Select-Object -First 20 | ForEach-Object { Write-Host $_ } }
        Fail "rdcuwtst.sys: the build failed (see $stage)"
        return
    }
    if (-not (Set-ImagePdbName $image)) { Fail "rdcuwtst.sys: the .pdb's name in the image could not be set (above)"; return }
    $dest = Join-Path $Root "out\ntwdm\x86\tests"
    if (-not (Test-Path -LiteralPath $dest)) { [void](New-Item -ItemType Directory -Path $dest -Force) }
    Copy-Item -LiteralPath $image -Destination $dest -Force
    Remove-Item -LiteralPath $image -Force
    $date = Get-DriverVerDate
    $text = [System.IO.File]::ReadAllText((Join-Path $tst "rdcuwtst.inf"), [System.Text.Encoding]::ASCII)
    if (-not $text.Contains("@DRIVERVER_DATE@")) { Fail "rdcuwtst.inf holds no @DRIVERVER_DATE@"; return }
    [System.IO.File]::WriteAllText((Join-Path $dest "rdcuwtst.inf"), (Set-DriverVerDate $text $date $Root), [System.Text.Encoding]::ASCII)
    $size = (Get-Item -LiteralPath (Join-Path $dest "rdcuwtst.sys")).Length
    Write-Ok "rdcuwtst.sys: out\ntwdm\x86\tests\rdcuwtst.sys, $size bytes"
}

# ---- the test program --------------------------------------------------------------

function Build-TestProgram {
    Write-Step "tests\ntwdm: rdcuwctl.exe, x86"
    $stage = Join-Path $Root "out\ntwdm\stage\x86-ctl"
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
    [void](New-Item -ItemType Directory -Path $stage)
    $lib = Join-Path $Ddk "lib\i386\free"
    $cmd = @(
        "@echo off",
        "set ""PATH=$Msvc\VC98\BIN;$Msvc\Common\MSDev98\Bin;%SystemRoot%\system32""",
        "set ""INCLUDE=""",
        "set ""LIB=""",
        "cd /d ""$stage""",
        "cl -nologo -c -W3 -WX -Gz -O1 -GF -Zl -GX- -Gs99999 -D_X86_=1 -DWIN32 -D_WIN32_WINNT=0x0400 -DNDEBUG -DWIN32_LEAN_AND_MEAN -I""$Msvc\VC98\INCLUDE"" -I""$tst"" -Fordcuwctl.obj ""$tst\rdcuwctl.c"" > cl.log 2>&1 || exit /b 1",
        "link -nologo -entry:mainCRTStartup -nodefaultlib -release -subsystem:console,3.10 -osversion:3.10 -out:rdcuwctl.exe rdcuwctl.obj ""$lib\kernel32.lib"" ""$lib\advapi32.lib"" > link.log 2>&1 || exit /b 1"
    )
    $cmdFile = Join-Path $stage "rdcu-build.cmd"
    [System.IO.File]::WriteAllText($cmdFile, (($cmd -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    & cmd /c "`"$cmdFile`"" | Out-Null
    $exe = Join-Path $stage "rdcuwctl.exe"
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $exe)) {
        foreach ($l in @("cl.log", "link.log")) { $p = Join-Path $stage $l; if (Test-Path $p) { Get-Content $p | Select-Object -First 20 | ForEach-Object { Write-Host $_ } } }
        Fail "rdcuwctl.exe: the build failed (see $stage)"
        return
    }
    $dest = Join-Path $Root "out\ntwdm\x86\tests"
    if (-not (Test-Path -LiteralPath $dest)) { [void](New-Item -ItemType Directory -Path $dest -Force) }
    Copy-Item -LiteralPath $exe -Destination $dest -Force
    Remove-Item -LiteralPath $exe -Force
    Write-Ok "rdcuwctl.exe: out\ntwdm\x86\tests\rdcuwctl.exe"
}

Build-TestDriver
Build-TestProgram
if ($failed) { exit 1 }
exit 0
