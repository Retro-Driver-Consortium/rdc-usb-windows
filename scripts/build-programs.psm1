# build-programs.psm1 - what scripts\build-installer.ps1, scripts\build-tree.ps1
# and tests\run-host-tests.ps1 share: the kits found, the tree staged, and a
# program built from a table of its steps, with xHCI98's toolchains for its
# installer and its tools (roadmap task 0.1): MSVC 6.0 for the 32-bit
# programs, WDK 7.1's amd64 compiler for the 64-bit ones, Open Watcom 2 and the
# Windows 98 SE DDK's setupx for the 98 SE and ME device install helper.
#
# The stage. The programs include across folders as xHCI98's did
# (../include/, ../installer/, ../tree/), and two of them compile xHCI files
# of rdc-usb-core (xhci_psw.c, xhci_pirq.c). So the build copies
# src\installer, src\tree and src\include, and the core's files into the
# stage's include folder beside src\include's headers, as scripts\build-wdm.ps1
# stages the core beside src\wdm's files; nothing is written under src\.
# The core's files are the one staging every build here takes them by
# (common.psm1, Get-CoreStageFiles; design record 0018, section 3): from the
# core's checkout given as -CoreDir, the C files and headers of its src\xhci,
# and src\include, flat. A name found in both stops the build. The programs
# read src\wdm\cm's cm_oscp.* and cm_ports.* as include\cm, and with
# them the core's src\usb4\cm_oscs.c and cm_oscs.h; the core's
# src\usb4\cm_status.h in include (its design record 0064). A file of the
# core's that src\include replaces is not staged (common.psm1,
# Get-SupersededCoreFiles: rdcu_streams.h).
#
# A program is a table of steps (rc, cl, link, wcc, wlink), each naming the
# files it reads. Before any step runs, every file a step reads is looked for
# in the stage: a file that is not there is reported by name, with the reason
# the table gives for it (a part held back), and the program is not built. Each
# C file a program compiles is also compiled on its own (/c), so that what
# compiles and what does not is reported unit by unit, with the compiler's
# first error, whether or not the program links. Nothing is stubbed.

Set-StrictMode -Version 2.0
. (Join-Path $PSScriptRoot "driverver.ps1")

function Get-Kits {
    param([string]$Root, [string]$Msvc6 = "", [string]$Wdk = "", [string]$Watcom = "", [string]$Ddk98 = "")
    if ($Msvc6 -eq "") { $Msvc6 = if ($env:RDCU_MSVC6) { $env:RDCU_MSVC6 } else { Join-Path $Root "tools\MSVC600" } }
    if ($Wdk -eq "") { $Wdk = if ($env:RDCU_WDK71) { $env:RDCU_WDK71 } else { Join-Path $Root "tools\WinDDK71" } }
    if ($Watcom -eq "") { $Watcom = if ($env:WATCOM) { $env:WATCOM } elseif (Test-Path -LiteralPath (Join-Path $Root "tools\watcom") -PathType Container) { Join-Path $Root "tools\watcom" } else { "" } }
    if ($Ddk98 -eq "") { $Ddk98 = if ($env:RDCU_W98DDK) { $env:RDCU_W98DDK } else { Join-Path $Root "tools\win98ddk-extracted" } }
    return @{ Msvc6 = $Msvc6; Wdk = $Wdk; Watcom = $Watcom; Ddk98 = $Ddk98 }
}

function New-ProgramStage {
    # Copies the source folders and the core's files into $Stage, fresh.
    # $CoreDir: the core's checkout, its root ("" for none).
    param([string]$Root, [string]$Stage, [string]$CoreDir, [string[]]$Folders = @("installer", "tree", "include"))
    if (Test-Path -LiteralPath $Stage) { Remove-Item -LiteralPath $Stage -Recurse -Force }
    [void](New-Item -ItemType Directory -Path $Stage -Force)
    foreach ($f in $Folders) {
        $from = Join-Path $Root "src\$f"
        $to = Join-Path $Stage $f
        [void](New-Item -ItemType Directory -Path $to -Force)
        foreach ($item in Get-ChildItem -LiteralPath $from -Force) {
            if ($item.Name -in @("README.md", "ARRIVAL.tsv")) { continue }
            Copy-Item -LiteralPath $item.FullName -Destination $to -Recurse -Force
        }
    }
    # Stamp only staged resource inputs. The common-controls identity is
    # an operating-system dependency with its own version.
    foreach ($folder in @("installer", "tree")) {
        if ($folder -notin $Folders) { continue }
        foreach ($manifest in Get-ChildItem -LiteralPath (Join-Path $Stage $folder) -Filter "*.manifest" -File) {
            $content = [IO.File]::ReadAllText($manifest.FullName)
            if ($content.Contains($script:WindowsVersionToken)) {
                $version = Get-WindowsVersion $Root
                [IO.File]::WriteAllText($manifest.FullName, $content.Replace($script:WindowsVersionToken, $version), [Text.Encoding]::ASCII)
            }
        }
    }
    # The mark service's pure half, which the Tree links and includes, lives in
    # src\wdm with the drivers it serves, and so does the silent install's,
    # which a host suite holds the package's list to; only those files are staged.
    $wdm = Join-Path $Stage "wdm"
    [void](New-Item -ItemType Directory -Path $wdm -Force)
    # rdcu_urbx.h, the bus driver's rules for 0x32, is pure too (test_urbx),
    # and so is interrupt mode 4's half in rdcu_msg4.c (test_msg4), and the
    # bandwidth figures of the WMI block in rdcu_perf.h (test_perf), and the
    # DMA memory's boot ledger in rdcu_ledger.h (test_ledger), and the
    # message-signalled interrupts' and the x86 helper's pure halves
    # (test_msi; design record 0018, section 4), and the platform answer
    # (test_plat; design record 0025), and where interrupt mode 4 may run
    # (test_m4gate; design record 0009, section 13), and usbstor kept a boot
    # driver (test_ustor; design record 0058), and the start's check beside
    # WINUSB's NT driver (test_coex; design record 0061, section 7), and
    # whether the shutdown gives the xHCI controller back to its firmware
    # (test_s5hb; design record 0060, section 18).
    foreach ($m in @("rdcu_mark_core.c", "rdcu_mark_core.h", "rdcu_silent.c", "rdcu_silent.h", "rdcu_urbx.h", "rdcu_msg4.c", "rdcu_msg4.h", "rdcu_perf.h", "rdcu_hcdperf.h", "rdcu_ledger.h", "xhci_msi.c", "xhci_msi.h", "xhci_hlpr.c", "xhci_hlpr.h", "rdcuplat.c", "rdcuplat.h", "rdcu_m4gate.c", "rdcu_m4gate.h", "rdcu_ustor.c", "rdcu_ustor.h", "rdcu_coex.c", "rdcu_coex.h", "rdcu_s5hb.c", "rdcu_s5hb.h")) {
        $p = Join-Path $Root "src\wdm\$m"
        if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $wdm }
    }
    # The pure part of NT 3.1 to 4.0's boot piece under rdc-winwdm
    # (test_ntboot and test_ntkeys; design record 0068, section 7).
    $nbd = Join-Path $Stage "ntboot"
    [void](New-Item -ItemType Directory -Path $nbd -Force)
    foreach ($m in @("rdcubtp.c", "rdcubtp.h", "rdcukeys.c", "rdcukeys.h")) {
        $p = Join-Path $Root "src\ntboot\$m"
        if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $nbd }
    }
    # The key list's generator (test_ntkeys) includes the installer's INF
    # reader's header beside it, as scripts\build-ntboot.ps1's stage holds it.
    $p = Join-Path $Root "src\installer\rdcu_inst_nt.h"
    if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $nbd }
    # The EHCI driver's kernel-free part (test_ehci; design record 0015,
    # section 3.3).
    $ehd = Join-Path $Stage "ehci"
    [void](New-Item -ItemType Directory -Path $ehd -Force)
    foreach ($m in @("rdcu_ehci_pure.c", "rdcu_ehci_pure.h")) {
        $p = Join-Path $Root "src\wdm\ehci\$m"
        if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $ehd }
    }
    # This project's usbd.sys, its routines (test_usbd; design record 0024).
    $usd = Join-Path $Stage "usbd"
    [void](New-Item -ItemType Directory -Path $usd -Force)
    foreach ($m in @("rdcu_usbd.c", "rdcu_usbd.h")) {
        $p = Join-Path $Root "src\wdm\usbd\$m"
        if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination $usd }
    }
    if ($CoreDir -ne "") {
        $inc = Join-Path $Stage "include"
        # The core's files, its types headers rdcutypes.h and xhci_types.h
        # among them.
        foreach ($c in @(Get-CoreStageFiles $Root $CoreDir)) {
            if (Test-Path -LiteralPath (Join-Path $inc $c.Name)) { throw "$($c.Name) is in both src\include and the core at $CoreDir" }
            Copy-Item -LiteralPath $c.FullName -Destination $inc
        }
        # Keep the Windows tier B headers beside the core USB4 headers.
        $compat = Join-Path $Root "src\wdm\xhci_compat.h"
        if (Test-Path -LiteralPath (Join-Path $inc "xhci_compat.h") -PathType Leaf) { throw "xhci_compat.h is in both src\wdm and the core at $CoreDir" }
        if (Test-Path -LiteralPath $compat -PathType Leaf) { Copy-Item -LiteralPath $compat -Destination $inc }
        $to = Join-Path $inc "cm"
        [void](New-Item -ItemType Directory -Path $to -Force)
        foreach ($m in @("cm_oscp.c", "cm_oscp.h", "cm_ports.c", "cm_ports.h")) {
            $p = Join-Path $Root "src\wdm\cm\$m"
            if (Test-Path -LiteralPath $p -PathType Leaf) { Copy-Item -LiteralPath $p -Destination $to }
        }
        # The core's halves of what this repository kept copies of until
        # rdc-usb-core's design record 0064, section 7 (its pair change): the
        # status record's layout, cm_status.h, which the installer, the Tree
        # and the mark service include as ../include/cm_status.h, staged in
        # include; and the SMBIOS half of the known-board route, cm_oscs.c and
        # cm_oscs.h, which cm_oscp.h includes and every program that compiles
        # cm_oscp.c links, staged as include\cm beside it, with the core's
        # rdcutypes.h, which cm_oscs.h includes by bare name. A core without
        # them is not the one src\wdm\core.commit pins: a stop.
        $usb4 = Join-Path $CoreDir "src\usb4"
        foreach ($m in @(@("cm_status.h", $inc), @("cm_oscs.c", $to), @("cm_oscs.h", $to))) {
            $p = Join-Path $usb4 $m[0]
            if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { throw "no $($m[0]) in the core's src\usb4 at $CoreDir (rdc-usb-core's design record 0064)" }
            if (Test-Path -LiteralPath (Join-Path $m[1] $m[0])) { throw "$($m[0]) is staged twice: the core's src\usb4 and another folder at $CoreDir" }
            Copy-Item -LiteralPath $p -Destination $m[1]
        }
        Copy-Item -LiteralPath (Join-Path $inc "rdcutypes.h") -Destination $to
    }
}

function Get-ToolEnv {
    # The PATH, INCLUDE and LIB lines of a cmd file for one toolchain.
    param($Kits, [string]$Tool)
    switch ($Tool) {
        "msvc6" {
            $k = $Kits.Msvc6
            return @("set ""PATH=$k\VC98\Bin;$k\Common\MSDev98\Bin;%PATH%""", "set ""INCLUDE=$k\VC98\Include""", "set ""LIB=$k\VC98\Lib""")
        }
        "wdk71" {
            $k = $Kits.Wdk
            return @("set ""PATH=$k\bin\x86\amd64;$k\bin\x86;%PATH%""", "set ""INCLUDE=$k\inc\api;$k\inc\crt""", "set ""LIB=$k\lib\wnet\amd64;$k\lib\crt\amd64""")
        }
        "watcom" {
            $k = $Kits.Watcom
            $bin = ""
            foreach ($d in @("BINNT64", "BINNT", "BINW")) { if ($bin -eq "" -and (Test-Path -LiteralPath (Join-Path $k "$d\wcc.exe"))) { $bin = Join-Path $k $d } }
            return @("set ""WATCOM=$k""", "set ""PATH=$bin;$k\BINW;%PATH%""", "set ""INCLUDE=obj\inc;$k\H""")
        }
    }
    throw "no toolchain $Tool"
}

function Get-ToolEnvTable {
    # The variables Get-ToolEnv's lines set in the child, as the child sees
    # them: a hashtable of name to value, each %NAME% in a value expanded as
    # cmd expands it, from a variable an earlier line set or else from this
    # process. ToolDirs: the folders the child's PATH puts before %PATH%, the
    # toolchain's own.
    param($Kits, [string]$Tool)
    $vars = @{}
    $dirs = @()
    foreach ($line in (Get-ToolEnv $Kits $Tool)) {
        if ($line -notmatch '^set "([^=]+)=(.*)"$') { continue }
        $name = $Matches[1]
        if ($name -ieq "PATH") {
            $dirs = @()
            foreach ($d in ($Matches[2] -split ";")) { if ($d -ieq "%PATH%") { break }; if ($d -ne "") { $dirs += $d } }
        }
        $value = [regex]::Replace($Matches[2], '%([^%]+)%', {
                param($m)
                $n = $m.Groups[1].Value
                foreach ($k in @($vars.Keys)) { if ($k -ieq $n) { return $vars[$k] } }
                return [string][System.Environment]::GetEnvironmentVariable($n)
            })
        $vars[$name] = $value
    }
    return @{ Vars = $vars; ToolDirs = $dirs }
}

function Test-ToolKit {
    # $null when the kit is there; otherwise why not.
    param($Kits, [string]$Tool)
    switch ($Tool) {
        "msvc6" { if (Test-Path -LiteralPath (Join-Path $Kits.Msvc6 "VC98\Bin\cl.exe")) { return $null }; return "no cl.exe under $($Kits.Msvc6)\VC98\Bin (-Msvc6, RDCU_MSVC6, default tools\MSVC600)" }
        "wdk71" { if (Test-Path -LiteralPath (Join-Path $Kits.Wdk "bin\x86\amd64\cl.exe")) { return $null }; return "no amd64 cl.exe under $($Kits.Wdk)\bin\x86\amd64 (-Wdk, RDCU_WDK71, default tools\WinDDK71)" }
        "watcom" {
            if ($Kits.Watcom -eq "") { return "no Open Watcom: the WATCOM environment variable is not set (-Watcom)" }
            foreach ($d in @("BINNT64", "BINNT", "BINW")) { if (Test-Path -LiteralPath (Join-Path $Kits.Watcom "$d\wcc.exe")) { return $null } }
            return "no Open Watcom 16-bit compiler (wcc.exe) under $($Kits.Watcom)"
        }
    }
    return "no toolchain $Tool"
}

. (Join-Path $PSScriptRoot "release-command.ps1")

function Test-ToolCommandList {
    param($Kits, [string]$Tool, [string]$Dir, [string[]]$Commands)
    if ($env:RDCU_RELEASE_BUILD -ne "1" -or !$Commands.Count) { return $false }
    foreach ($command in $Commands) {
        if ($command -match '[\r\n]') { return $false }
    }
    $prefix = Join-Path $Dir ("rdcu-audit-" + [guid]::NewGuid().ToString("N"))
    $list = "$prefix.txt"
    $batch = "$prefix.cmd"
    $level = if ($Tool -eq "watcom") { 4 } else { 3 }
    $python = Get-ReleaseAuditPython
    $lines = @("@echo off") + (Get-ToolEnv $Kits $Tool) + @(
        "cd /d ""$Dir""",
        ('"{0}" -I -B "{1}\build-release.py" --audit-program "{2}" {3}' -f $python, $PSScriptRoot, $list, $level))
    try {
        [IO.File]::WriteAllLines($list, $Commands, [Text.Encoding]::ASCII)
        [IO.File]::WriteAllLines($batch, $lines, [Text.Encoding]::ASCII)
        & cmd /c "`"$batch`"" | Out-Host
        if ($LASTEXITCODE -eq 2) { return $false }
        if ($LASTEXITCODE -ne 0) { throw "Release program audit failed" }
        return $true
    } finally {
        Remove-Item -LiteralPath $list, $batch -Force -ErrorAction SilentlyContinue
    }
}

function Invoke-ToolCmd {
    # Runs one command line in a child cmd with the toolchain's environment,
    # in $Dir. Returns @{ Code; Output }.
    # -ScriptDir: where the step's temporary .cmd is written, when $Dir must hold only the build's own files
    # (the host suites run side by side in one $Dir and each keeps its temporary files in its own folder).
    # -TempDir: the step's TEMP and TMP; the MSVC 6.0 linker and CVTRES keep fixed-name files (lnk1, lnk2, ...) there,
    # so steps that run at the same time need a folder each.
    param($Kits, [string]$Tool, [string]$Dir, [string]$Command, [switch]$AlreadyAudited, [string]$ScriptDir = "", [string]$TempDir = "")
    $cmdFile = Join-Path $(if ($ScriptDir -ne "") { $ScriptDir } else { $Dir }) ("rdcu-step-{0}.cmd" -f ([guid]::NewGuid().ToString("N").Substring(0, 8)))
    $lines = @("@echo off") + (Get-ToolEnv $Kits $Tool) + @("cd /d ""$Dir""")
    if ($TempDir -ne "") {
        [void](New-Item -ItemType Directory -Path $TempDir -Force)
        $lines += @("set ""TEMP=$TempDir""", "set ""TMP=$TempDir""")
    }
    $level = if ($Tool -eq "watcom") { 4 } else { 3 }
    if (!$AlreadyAudited) { $lines += @(Get-ReleaseCommandCheck ($lines.Count + 2) $level) }
    $lines += $Command
    [System.IO.File]::WriteAllText($cmdFile, (($lines -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    $out = & cmd /c "`"$cmdFile`"" 2>&1
    $code = $LASTEXITCODE
    if ($env:RDCU_RELEASE_BUILD -eq "1") {
        $out | ForEach-Object { Write-Host "$_" }
        $out = @($out | Where-Object { "$_" -notlike "RELEASE *" })
    }
    Remove-Item -LiteralPath $cmdFile -Force
    return @{ Code = $code; Output = (@($out) | ForEach-Object { "$_" }) }
}

function New-Win16Version {
    # The version resource of a 16-bit program: $Dir\<Name>v.rc compiled by
    # MSVC 6.0's rc and turned into the 16-bit form in $Dir\<Name>.ver, which
    # <Name>.rc takes as raw data (scripts\vxd-version.py says the form).
    # Returns $null, or why it was not made.
    param($Kits, [string]$Dir, [string]$Name)
    $why = Test-ToolKit $Kits "msvc6"
    if ($null -ne $why) { return $why }
    $r = Invoke-ToolCmd $Kits "msvc6" $Dir "rc /fo ${Name}v.res ${Name}v.rc"
    if ($r.Code -ne 0) { return "${Name}v.rc did not compile: $($r.Output -join ' ')" }
    $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
    $o = @(& $python -I (Join-Path $PSScriptRoot "vxd-version.py") --payload (Join-Path $Dir "${Name}v.res") (Join-Path $Dir "$Name.ver") 2>&1)
    if ($LASTEXITCODE -ne 0) { return "${Name}.ver was not made: $($o -join ' ')" }
    return $null
}

function Get-FirstError {
    param([string[]]$Lines)
    foreach ($l in $Lines) { if ($l -match "(fatal error|error) [A-Z]+\d+|Error!|: error ") { return $l.Trim() } }
    foreach ($l in $Lines) { if ($l.Trim() -ne "") { return $l.Trim() } }
    return "(no output)"
}

function Invoke-Program {
    # Builds one program from its table. $P: @{ Name; Tool; Dir (relative to
    # the stage); Units = @(@{ File; Flags }) compiled on their own first;
    # Steps = @(@{ Command; Reads = @(files relative to Dir) }); Output (file
    # relative to Dir); Held = @{ file = reason } for the files a step reads
    # that are held back }. Returns @{ Built; Report = @(lines); Image }.
    param($Kits, [string]$Stage, $P)
    $dir = Join-Path $Stage $P.Dir
    $report = @()
    $why = Test-ToolKit $Kits $P.Tool
    if ($null -ne $why) { return @{ Built = $false; Report = @("$($P.Name): not built: $why"); Image = $null } }
    $missing = @()
    foreach ($s in $P.Steps) {
        foreach ($r in $s.Reads) {
            if (-not (Test-Path -LiteralPath (Join-Path $dir $r))) {
                $reason = if ($P.Held.ContainsKey($r)) { $P.Held[$r] } else { "not in the stage" }
                $m = "$r ($reason)"
                if ($missing -notcontains $m) { $missing += $m }
            }
        }
    }
    $unitFails = 0
    $objDir = Join-Path $dir ("obj-units-" + $P.Name.ToLowerInvariant().Replace(".", "-"))
    if (Test-Path -LiteralPath $objDir) { Remove-Item -LiteralPath $objDir -Recurse -Force }
    [void](New-Item -ItemType Directory -Path $objDir)
    $units = @(foreach ($u in $P.Units) {
        if (-not (Test-Path -LiteralPath (Join-Path $dir $u.File))) { continue }
        $command = if ($P.Tool -eq "watcom") {
            "wcc $($u.Flags) -fo=""$objDir\\"" $($u.File)"
        } else {
            "cl /nologo /c $($u.Flags) /Fo""$objDir\\"" $($u.File)"
        }
        @{ File = $u.File; Command = $command }
    })
    $audited = Test-ToolCommandList $Kits $P.Tool $dir @($units | ForEach-Object { $_.Command })
    foreach ($u in $units) {
        $r = Invoke-ToolCmd $Kits $P.Tool $dir $u.Command -AlreadyAudited:$audited
        if ($env:RDCU_RELEASE_BUILD -eq "1") { $report += @($r.Output) }
        if ($r.Code -ne 0) {
            $unitFails++
            $report += "  unit $($u.File): does not compile: $(Get-FirstError $r.Output)"
        } else {
            $report += "  unit $($u.File): compiles"
        }
    }
    Remove-Item -LiteralPath $objDir -Recurse -Force
    if ($missing.Count -gt 0 -or $unitFails -gt 0) {
        $head = "$($P.Name): not built"
        if ($missing.Count -gt 0) { $head += "; held back or missing: " + ($missing -join "; ") }
        if ($unitFails -gt 0) { $head += "; $unitFails unit(s) do not compile" }
        return @{ Built = $false; Report = @($head) + $report; Image = $null }
    }
    $out = Join-Path $dir $P.Output
    if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Force }
    $audited = Test-ToolCommandList $Kits $P.Tool $dir @($P.Steps | ForEach-Object { $_.Command })
    foreach ($s in $P.Steps) {
        $r = Invoke-ToolCmd $Kits $P.Tool $dir $s.Command -AlreadyAudited:$audited
        if ($env:RDCU_RELEASE_BUILD -eq "1") { $report += @($r.Output) }
        if ($r.Code -ne 0) {
            return @{ Built = $false; Report = @("$($P.Name): not built: the step '$($s.Command)' failed: $(Get-FirstError $r.Output)") + $report; Image = $null }
        }
    }
    if (-not (Test-Path -LiteralPath $out)) {
        return @{ Built = $false; Report = @("$($P.Name): not built: no $($P.Output) after its steps") + $report; Image = $null }
    }
    return @{ Built = $true; Report = @("$($P.Name): built") + $report; Image = $out }
}

function New-ImportNameObject {
    # Writes an x86 COFF object that defines each name of $Names[i][0] as a
    # pointer to the external name $Names[i][1]: the form of an import name
    # (__imp__GetVersionExA@4) whose call goes to a routine of the image's
    # own. One section, .rdata, of initialised read-only data aligned to 4,
    # a 4-byte slot per name with its IMAGE_REL_I386_DIR32 relocation; the
    # symbols each with a string-table name. No time stamp, so the same
    # names give the same bytes. The layout is the PE and COFF
    # specification's (sections 3, 4, 5.2 and 5.4).
    param([string]$Path, [object[]]$Names)
    $n = $Names.Count
    if ($n -lt 1) { throw "no names for $Path" }
    $raw = 4 * $n
    $dataAt = 20 + 40
    $relAt = $dataAt + $raw
    $symAt = $relAt + 10 * $n
    $strings = New-Object System.IO.MemoryStream
    $strOff = @{}
    foreach ($pair in $Names) {
        foreach ($s in @($pair[0], $pair[1])) {
            if ($s -notmatch '^[\x21-\x7E]+$') { throw "an object name must be printable ASCII: '$s'" }
            if ($strOff.ContainsKey($s)) { throw "$s named twice" }
            $strOff[$s] = 4 + $strings.Length
            $b = [System.Text.Encoding]::ASCII.GetBytes($s)
            $strings.Write($b, 0, $b.Length)
            $strings.WriteByte(0)
        }
    }
    $ms = New-Object System.IO.MemoryStream
    $w = New-Object System.IO.BinaryWriter($ms)
    # The file header: i386, one section, no time stamp, two symbols a name.
    $w.Write([uint16]0x014C); $w.Write([uint16]1); $w.Write([uint32]0)
    $w.Write([uint32]$symAt); $w.Write([uint32](2 * $n)); $w.Write([uint16]0); $w.Write([uint16]0)
    # The section header: .rdata; IMAGE_SCN_CNT_INITIALIZED_DATA (0x40),
    # IMAGE_SCN_ALIGN_4BYTES (0x00300000), IMAGE_SCN_MEM_READ (0x40000000).
    $w.Write([System.Text.Encoding]::ASCII.GetBytes(".rdata`0`0"))
    $w.Write([uint32]0); $w.Write([uint32]0); $w.Write([uint32]$raw); $w.Write([uint32]$dataAt)
    $w.Write([uint32]$relAt); $w.Write([uint32]0); $w.Write([uint16]$n); $w.Write([uint16]0)
    $w.Write([uint32]0x40300040)
    for ($i = 0; $i -lt $n; $i++) { $w.Write([uint32]0) }
    # Slot i holds the address of symbol 2i+1, the external routine.
    for ($i = 0; $i -lt $n; $i++) { $w.Write([uint32](4 * $i)); $w.Write([uint32](2 * $i + 1)); $w.Write([uint16]6) }
    for ($i = 0; $i -lt $n; $i++) {
        # Symbol 2i: the name defined, at slot i of section 1, external.
        $w.Write([uint32]0); $w.Write([uint32]$strOff[$Names[$i][0]])
        $w.Write([uint32](4 * $i)); $w.Write([int16]1); $w.Write([uint16]0); $w.Write([byte]2); $w.Write([byte]0)
        # Symbol 2i+1: the routine, undefined, external, a function.
        $w.Write([uint32]0); $w.Write([uint32]$strOff[$Names[$i][1]])
        $w.Write([uint32]0); $w.Write([int16]0); $w.Write([uint16]0x20); $w.Write([byte]2); $w.Write([byte]0)
    }
    $w.Write([uint32](4 + $strings.Length))
    $w.Write($strings.ToArray())
    $w.Flush()
    [System.IO.File]::WriteAllBytes($Path, $ms.ToArray())
}

function New-Rt31Object {
    # The runtime unit's import names (design record 0057, section 13;
    # src\installer\rdcu_rt31w.c): the seven names the static C runtime of
    # MSVC 6.0 imports that NT 3.1's KERNEL32.DLL does not export, each the
    # address of the routine that takes its place. Linked before the
    # libraries, they are defined in the image, so the linker takes none of
    # them from KERNEL32.LIB.
    param([string]$Path)
    $names = @()
    foreach ($r in @(@("GetVersionExA", 4), @("GetEnvironmentStringsW", 0), @("FreeEnvironmentStringsA", 4), @("FreeEnvironmentStringsW", 4),
            @("LCMapStringA", 24), @("GetStringTypeA", 20), @("CompareStringA", 24))) {
        $names += , @("__imp__$($r[0])@$($r[1])", "_RdcuRt31$($r[0])@$($r[1])")
    }
    New-ImportNameObject $Path $names
}

function New-Rt31InstallerObject {
    # The installer runtime unit's import names (design record 0057,
    # section 13; src\installer\rdcu_rt31i.c): the two names the installer's
    # own code reaches that NT 3.1's KERNEL32.DLL does not export (and
    # GetSystemTimeAsFileTime also NT 3.5's), each the address of the
    # routine that takes its place. Linked before the libraries in the
    # console, the script installer and the window.
    param([string]$Path)
    $names = @()
    foreach ($r in @(@("GetShortPathNameA", 12), @("GetSystemTimeAsFileTime", 4))) {
        $names += , @("__imp__$($r[0])@$($r[1])", "_RdcuRt31$($r[0])@$($r[1])")
    }
    New-ImportNameObject $Path $names
}

Export-ModuleMember -Function Get-Kits, New-ProgramStage, Test-ToolKit, Get-ToolEnvTable, Invoke-ToolCmd, New-Win16Version, Invoke-Program, Get-FirstError, New-ImportNameObject, New-Rt31Object, New-Rt31InstallerObject
