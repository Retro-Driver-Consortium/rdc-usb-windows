# check-wwinf.ps1 - the older systems' INF check (design record 0053,
# question 1108, (a), and section 11; roadmap questions 1206, 1207 and 1258
# to 1261): each INF that installs a driver on Windows 95 and NT 3.1 to 4.0
# under rdc-winwdm has the form that record gives it, and each of this
# repository's own holds the ids and values of its Windows 98 INF.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-wwinf.ps1
#       [-Root <tree>] [-Path <inf> ...]
#
# What is read: every .inf of src\wdm\class under -Root (a class driver's
# INF) except those $notForOlder names, and the INFs of this repository's own images, each beside its
# Windows 98 INF ($busInfs below: src\wdm\rdcuxhcw.inf beside rdcuxhci.inf,
# src\wdm\ehci\rdcuehcw.inf beside rdcuehci.inf, src\wdm\cm\rdcucmw.inf
# beside rdcucm.inf), where either of the two is in the tree; or the files
# -Path names, each read as a class driver's INF. A tree with none passes,
# and says so.
#
# What each must have, as HOSTCTL (rdc-winwdm's src\qa\hostctl.c: infIds,
# infModels, infInstall, infValue, infFunction) and Windows 95's setup with
# WINWDM.386 read it:
#   * a name within 8.3; [Version] with Signature $CHICAGO$, a Class, a
#     ClassGUID and DriverVer's date the build's placeholder (none tracked);
#   * [Manufacturer] entries that each name one models section and no
#     decoration, and no decorated models section in the file: no system
#     newer than these is to read it;
#   * no id bound to two install sections (HOSTCTL imports every models
#     line of an id into the one key of that id);
#   * every models line an install section that is in the file; a class
#     driver's INF only USB\ ids; an image's of this repository PCI ids for
#     its controllers and, for its children, only this project's own ids
#     (USB\RDCU...);
#   * no PCI vendor id, USB vendor id or USB class id spelled anywhere but
#     on a models line, comments included: infIds takes every such text of
#     the file, line by line, as a hardware id;
#   * [SourceDisksFiles] naming one file, the image: a .sys within 8.3;
#   * each install section: its undecorated form writing
#     HKR,,DevLoader,,*WDMKIT and HKR,,NTMPDriver,,<image>; its .NT form
#     (the one HOSTCTL takes before the undecorated one) writing no
#     DevLoader, and its .NT.Services adding a service with the flag 0x2
#     (the device's function driver), whose ServiceBinary is %12%\<image>;
#     no .NTx86 form and no .NTx86.Services, which HOSTCTL would take first;
#     each form with one AddReg line at most (infValue reads the first
#     alone); Windows 95 class and hosted network installs use prestaged
#     files, while the NT forms copy their image. Controller and connection
#     manager forms copy their image except for children whose devnodes
#     exist only under the running image;
#   * rdcumsiw.inf has the Windows 95 IOS disk binding and the empty CD
#     binding, with the port driver prestaged in SYSTEM\IOSUBSYS;
#   * rdcuserw.inf has the Windows 95 Ports child in ";95 " comment lines,
#     which the Windows 95 folder's copy takes into use and NT never reads:
#     one model line, *vcomm and the prestaged rdcusrpd.vxd, no copy;
#   * no *NTKERN anywhere: that is Windows 98's loader;
#   * every line of an AddReg section a Windows 95 form reads (each
#     undecorated install section's, [ClassInstall]'s) with flags in the
#     low word alone: Windows 95's setup has no type of the high word, and
#     writes a 0x00010003 DWORD as binary of the text's length; a DWORD is
#     written there as four bytes of binary, flags 1 or 3 (design record
#     0053, section 12).
#
# And each of this repository's own, against its Windows 98 INF (questions
# 1260 and 1261): every id of that INF's undecorated models is in it, and it
# has no other but the ones $busInfs adds (the UHCI and OHCI lines of
# design record 0052, section 8), each of which it must have; for each id the two share, the HKR values
# its install section writes on Windows 95 (the undecorated form) are those
# the Windows 98 INF's writes on Windows 98 (its undecorated form), and the
# ones its .NT form writes those the Windows 98 INF's writes on Windows 2000
# (its .NTx86 form, else .NT, else the undecorated one), value by value,
# flags and data, the loader's two values and the property pages
# (EnumPropPages, EnumPropPages32) left out of both; a Windows 95 value of
# four bytes of binary read as the DWORD it holds, as the drivers read it.
#
# Exit 0 when every INF read has that form, 1 otherwise. Its last line on
# success names each INF with its image.
#
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string[]]$Path = @()
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path

$name83 = '^[A-Za-z0-9_\-~!#$%&@^]{1,8}(\.[A-Za-z0-9_\-~!#$%&@^]{1,3})?$'

# This repository's own images' INFs for the older systems, each with its
# Windows 98 INF and the ids it has beyond that INF's (design record 0053,
# section 11; design record 0052, section 8), and the EHCI controllers'
# vendor and device ids Windows 95's install matches them by (design
# record 0057, questions 1333 and 1380).
$busInfs = [ordered]@{
    "src\wdm\rdcuxhcw.inf"      = @{ Pair = "src\wdm\rdcuxhci.inf";      Extra = @() }
    "src\wdm\ehci\rdcuehcw.inf" = @{ Pair = "src\wdm\ehci\rdcuehci.inf"; Extra = @("PCI\CC_0C0300", "PCI\CC_0C0310", "USB\RDCUUHCI_ROOT_HUB", "USB\RDCUOHCI_ROOT_HUB", "PCI\VEN_1033&DEV_00E0", "PCI\VEN_1106&DEV_3104", "PCI\VEN_8086&DEV_24CD", "PCI\VEN_8086&DEV_293A", "PCI\VEN_8086&DEV_293C") }
    "src\wdm\cm\rdcucmw.inf"    = @{ Pair = "src\wdm\cm\rdcucm.inf";     Extra = @() }
}

# The values compared for neither form: the loader's (DevLoader *WDMKIT is
# the point of the older form) and the property pages, which these systems
# do not have.
$notCompared = @("devloader", "ntmpdriver", "enumproppages", "enumproppages32")

# The INFs of src\wdm\class that are not for these systems and so are not read: the webcam
# driver's, which serves Windows 98 and later and is staged on none of the
# systems named above (design record 0062, section 3; rdc-usb-function-drivers'
# design record 0044, section 2), its INF being the 98 form.
# The NT-only audio inputs have their own HOSTCTL parser tests.
$notForOlder = @("rdcuvdu.inf", "rdcuauwn.inf", "rdcumdwn.inf")

function Get-Fields([string]$Text) {
    # "a, b, c" split at commas outside quotes, each trimmed, quotes left out.
    $out = @()
    $cur = New-Object System.Text.StringBuilder
    $q = $false
    foreach ($ch in $Text.ToCharArray()) {
        if ($ch -eq '"') { $q = -not $q; continue }
        if ($ch -eq ',' -and -not $q) { $out += $cur.ToString().Trim(); [void]$cur.Clear(); continue }
        [void]$cur.Append($ch)
    }
    $out += $cur.ToString().Trim()
    return ,$out
}

function Split-Comment([string]$Raw) {
    # A line's text before its comment (from a ';' outside quotes), and the
    # comment, as @(text, comment).
    $q = $false
    for ($i = 0; $i -lt $Raw.Length; $i++) {
        if ($Raw[$i] -eq '"') { $q = -not $q }
        if ($Raw[$i] -eq ';' -and -not $q) { return @($Raw.Substring(0, $i), $Raw.Substring($i)) }
    }
    return @($Raw, "")
}

function Read-Inf([string]$Text) {
    # Sections by lower-case name, each the list of its lines, comments
    # (from a ';' outside quotes) and blank lines left out.
    $sections = @{}
    $cur = $null
    foreach ($raw in ($Text -split "`r`n|`n")) {
        $l = (Split-Comment $raw)[0].Trim()
        if ($l -eq "") { continue }
        if ($l -match '^\[([^\]]+)\]$') {
            $cur = $Matches[1].Trim().ToLowerInvariant()
            if (-not $sections.ContainsKey($cur)) { $sections[$cur] = New-Object System.Collections.Generic.List[string] }
            continue
        }
        if ($null -ne $cur) { $sections[$cur].Add($l) }
    }
    return $sections
}

function Get-Values($Sections, [string]$Sec, [string]$Key) {
    # Each value of Key in the section, written to the pipeline one by one:
    # callers take @(Get-Values ...), so none gives an empty array, one a
    # single value and two or more each their own element.
    if (-not $Sections.ContainsKey($Sec)) { return }
    foreach ($l in $Sections[$Sec]) {
        if ($l -match ('^(?i)' + [regex]::Escape($Key) + '\s*=\s*(.*)$')) { $Matches[1].Trim() }
    }
}

function Get-ModelsSections($Sections) {
    # The models section each [Manufacturer] entry names (its first field),
    # lower-case.
    $out = @()
    if (-not $Sections.ContainsKey("manufacturer")) { return ,$out }
    foreach ($l in $Sections["manufacturer"]) {
        if ($l -notmatch '^[^=]*=\s*(.*)$') { continue }
        $f = Get-Fields $Matches[1]
        if ($f.Count -ge 1 -and $f[0] -ne "") { $out += $f[0].ToLowerInvariant() }
    }
    return ,$out
}

function Get-ModelIds($Sections) {
    # Each id of the undecorated models sections with the install section of
    # the first line naming it: an ordered map, upper-case id to lower-case
    # install section.
    $ids = [ordered]@{}
    foreach ($m in (Get-ModelsSections $Sections)) {
        if (-not $Sections.ContainsKey($m)) { continue }
        foreach ($l in $Sections[$m]) {
            if ($l -notmatch '^[^=]*=\s*(.*)$') { continue }
            $f = Get-Fields $Matches[1]
            for ($i = 1; $i -lt $f.Count; $i++) {
                $id = $f[$i].ToUpperInvariant()
                if ($id -ne "" -and -not $ids.Contains($id)) { $ids[$id] = $f[0].ToLowerInvariant() }
            }
        }
    }
    return $ids
}

function Get-HkrValues($Sections, [string]$Install, [switch]$Win95) {
    # The HKR values the install section's AddReg lines write, every AddReg
    # line read (Windows' setup reads them all): a map of "<subkey>\<name>",
    # lower-case, to "<flags>|<data>", the flags as a number; the values of
    # $notCompared under no subkey left out. -Win95: a value of four bytes
    # of binary (flags 1 or 3) is the DWORD it stands for, as the drivers
    # read it, given as the Windows 98 INF writes that DWORD (flags
    # 0x00010001 or 0x00010003, the number in decimal).
    $vals = @{}
    if ($null -eq $Install) { return $vals }
    foreach ($a in @(Get-Values $Sections $Install "AddReg")) {
        foreach ($as in (Get-Fields $a)) {
            $as = $as.ToLowerInvariant()
            if ($as -eq "" -or -not $Sections.ContainsKey($as)) { continue }
            foreach ($al in $Sections[$as]) {
                $f = Get-Fields $al
                if ($f.Count -lt 3 -or $f[0] -ine "HKR") { continue }
                if ($f[1] -eq "" -and $notCompared -contains $f[2].ToLowerInvariant()) { continue }
                $flags = 0
                if ($f.Count -gt 3 -and $f[3] -ne "") {
                    try { $flags = [Convert]::ToUInt32($f[3], $(if ($f[3] -match '^0[xX]') { 16 } else { 10 })) } catch { $flags = -1 }
                }
                $data = if ($f.Count -gt 4) { ($f[4..($f.Count - 1)] -join ",") } else { "" }
                if ($Win95 -and ($flags -eq 1 -or $flags -eq 3) -and $f.Count -eq 8 -and
                    @($f[4..7] | Where-Object { $_ -match '^[0-9A-Fa-f]{2}$' }).Count -eq 4) {
                    $n = [uint32]0
                    for ($i = 7; $i -ge 4; $i--) { $n = [uint32]($n * 256 + [Convert]::ToUInt32($f[$i], 16)) }
                    $flags = $flags -bor 0x10000
                    $data = "$n"
                }
                $vals[("{0}\{1}" -f $f[1], $f[2]).ToLowerInvariant()] = "$flags|$data"
            }
        }
    }
    return $vals
}

function Get-Pick($Sections, [string]$Name, [string]$Target) {
    # The install section Setup takes for a name: Windows 9x the undecorated
    # one; NT x86 .NTx86, then .NT, then the undecorated one.
    $cands = if ($Target -eq "9x") { @($Name) } else { @("$Name.ntx86", "$Name.nt", $Name) }
    foreach ($c in $cands) { if ($Sections.ContainsKey($c)) { return $c } }
    return $null
}

function Test-IdText([string]$Text, $Errs) {
    # infIds' scan: every PCI\VEN_, USB\VID_ and USB\CLASS_ text of a line,
    # comments included, is taken as an id. Such text is allowed only on a
    # models line, before its comment.
    $models = Get-ModelsSections (Read-Inf $Text)
    $cur = $null
    $n = 0
    foreach ($raw in ($Text -split "`r`n|`n")) {
        $n++
        $parts = Split-Comment $raw
        $t = $parts[0].Trim()
        if ($t -match '^\[([^\]]+)\]$') { $cur = $Matches[1].Trim().ToLowerInvariant() }
        $re = '(?i)PCI\\VEN_|USB\\VID_|USB\\CLASS_'
        $onModel = ($null -ne $cur) -and ($models -contains $cur) -and ($t -notmatch '^\[')
        if (($parts[1] -match $re) -or (($parts[0] -match $re) -and -not $onModel)) {
            $Errs.Add("line $n spells a hardware id outside a models line: HOSTCTL takes every such text of the file as an id")
        }
    }
}

function Get-CopyFiles($Sections, [string]$Form) {
    foreach ($line in @(Get-Values $Sections $Form "CopyFiles")) {
        foreach ($part in (Get-Fields $line)) {
            $name = $part.ToLowerInvariant()
            if ($name.StartsWith("@")) { $name.Substring(1); continue }
            if ($Sections.ContainsKey($name)) {
                foreach ($row in $Sections[$name]) { (Get-Fields $row)[0] }
            }
        }
    }
}

function Test-WwInf {
    # The faults of one INF, as strings; none when it has the form. -Bus: an
    # INF of this repository's own images, held to -PairText (its Windows 98
    # INF, named -PairName) with -Extra its own further ids.
    param([string]$FileName, [string]$Text, [switch]$Bus, [string]$PairName = "", [string]$PairText = "", [string[]]$Extra = @())
    $errs = New-Object System.Collections.Generic.List[string]
    $image = $null
    $only95 = $FileName -in @("rdcuau95.inf", "rdcumd95.inf")
    $storageUnit = $FileName -ieq "rdcumsiw.inf"
    $preinstalled95 = -not $Bus
    if ($FileName -notmatch $name83) { $errs.Add("the file name is not within 8.3") }
    if ($Text -match '(?i)\*ntkern') { $errs.Add("it names *NTKERN, Windows 98's loader; these systems' is *WDMKIT") }
    Test-IdText $Text $errs
    $s = Read-Inf $Text
    if ($FileName -ieq "rdcuehcw.inf") {
        $irqSettings = @{
            "Ehci.Settings.AddReg" = '0x00010003\s*,\s*0'
            "Ehci.Settings95.AddReg" = '3\s*,\s*00\s*,\s*00\s*,\s*00\s*,\s*00'
        }
        foreach ($name in $irqSettings.Keys) {
            $rows = @(@($s[$name]) -match '^(?:HKR|HKLM)\s*,[^,]*,\s*"?RdcUsbInterruptMode"?\s*(,|$)')
            $write = '^HKR\s*,\s*,\s*"?RdcUsbInterruptMode"?\s*,\s*' + $irqSettings[$name] + '$'
            if ($rows.Count -ne 1 -or $rows[0] -notmatch $write) {
                $errs.Add("[$name] must write RdcUsbInterruptMode once as 0 in the system's registry format")
            }
        }
    }

    $sig = @(Get-Values $s "version" "Signature")
    if ($sig.Count -ne 1 -or $sig[0].Trim('"') -ine '$CHICAGO$') { $errs.Add("[Version] has no Signature `$CHICAGO`$") }
    $versionKeys = if ($storageUnit) { @("Class") } else { @("Class", "ClassGUID") }
    foreach ($k in $versionKeys) {
        if (@(Get-Values $s "version" $k).Count -ne 1) { $errs.Add("[Version] has no single $k") }
    }
    $dv = @(Get-Values $s "version" "DriverVer")
    if ($dv.Count -ne 1 -or -not $dv[0].StartsWith("@DRIVERVER_DATE@,")) { $errs.Add("[Version] DriverVer is not @DRIVERVER_DATE@,<version>: the build writes the date") }

    if ($storageUnit) {
        if ((@(Get-Values $s "version" "Class") -join ",") -ine "Storage") {
            $errs.Add("the Windows 95 storage-unit INF must use Class=Storage")
        }
        foreach ($sec in $s.Keys) {
            if (@(Get-Values $s $sec "CopyFiles").Count -ne 0 -or $sec -match '\.nt') {
                $errs.Add("[$sec] must use the prestaged Windows 95 port driver")
            }
        }
        $ids = Get-ModelIds $s
        if ($ids.Count -ne 2 -or $ids["RDCUMS\GENDISK"] -ne "child" -or
            $ids["RDCUMS\GENCDROM"] -ne "nodriver") {
            $errs.Add("the Windows 95 storage-unit INF must bind the disk to [Child] and the CD to [NoDriver]")
        }
        if (-not $s.ContainsKey("nodriver") -or $s["nodriver"].Count -ne 0) {
            $errs.Add("[NoDriver] must be present and empty")
        }
        if ((@(Get-Values $s "child" "AddReg") -join ",") -ine "Child.AddReg" -or
            "HKR,,DevLoader,,*IOS" -notin $s["child.addreg"] -or
            "HKR,,PortDriver,,RDCUMSIO.PDR" -notin $s["child.addreg"]) {
            $errs.Add("[Child] must register *IOS and RDCUMSIO.PDR")
        }
        return @{ Errors = $errs; Image = "rdcumsio.pdr" }
    }

    $files = @()
    if ($s.ContainsKey("sourcedisksfiles")) {
        foreach ($l in $s["sourcedisksfiles"]) { $files += ($l -split '=')[0].Trim() }
    }
    $pages = $FileName -in @("rdcuxhcw.inf", "rdcuehcw.inf")
    if ($pages) {
        if (@($files | Where-Object { $_ -ieq "rdcupg.dll" }).Count -ne 1) {
            $errs.Add("[SourceDisksFiles] must name rdcupg.dll once")
        }
        $files = @($files | Where-Object { $_ -ine "rdcupg.dll" })
        if (@(Get-Values $s "destinationdirs" "Pages.CopyFiles") -join "" -ne "11") {
            $errs.Add("Pages.CopyFiles must target the system directory")
        }
    }
    # Record 0082: the printer INF also carries its Windows 95 monitor.
    if ([System.IO.Path]::GetFileName($FileName) -ieq "rdcuprnw.inf") {
        if (@($files | Where-Object { $_ -ieq "rdcuprmn.dll" }).Count -ne 1) {
            $errs.Add("printer INF must carry rdcuprmn.dll once")
        }
        $files = @($files | Where-Object { $_ -ine "rdcuprmn.dll" })
        if (@(Get-CopyFiles $s "rdcuprn.nt" | Where-Object { $_ -ieq "rdcuprmn.dll" }).Count -ne 0) {
            $errs.Add("printer NT section must not copy its monitor")
        }

    }
    if ($files.Count -ne 1) {
        $errs.Add("[SourceDisksFiles] names $($files.Count) file(s), not one image")
    } else {
        $image = $files[0]
        if ($image -notmatch $name83 -or -not $image.EndsWith(".sys", [System.StringComparison]::OrdinalIgnoreCase)) { $errs.Add("the image $image is not a .sys within 8.3") }
    }

    $models = @()
    if (-not $s.ContainsKey("manufacturer") -or $s["manufacturer"].Count -eq 0) {
        $errs.Add("[Manufacturer] names no models section")
    } else {
        foreach ($l in $s["manufacturer"]) {
            if ($l -notmatch '^[^=]*=\s*(.*)$') { $errs.Add("[Manufacturer] line '$l' names no models section"); continue }
            $f = Get-Fields $Matches[1]
            if ($f.Count -ne 1 -or $f[0] -eq "") { $errs.Add("[Manufacturer] line '$l' names a decoration: no system newer than Windows 95 and NT 4.0 is to read this file"); continue }
            $models += $f[0].ToLowerInvariant()
        }
    }
    $installs = @()
    $idInst = @{}
    $pciBound = @{}
    $childBound = @{}
    foreach ($m in $models) {
        foreach ($k in $s.Keys) {
            if ($k.StartsWith("$m.nt")) { $errs.Add("[$k] is a decorated models section: no system newer than these is to read this file") }
        }
        if (-not $s.ContainsKey($m) -or $s[$m].Count -eq 0) { $errs.Add("the models section [$m] is missing or empty"); continue }
        foreach ($l in $s[$m]) {
            if ($l -notmatch '^[^=]*=\s*(.*)$') { $errs.Add("[$m] line '$l' is no model"); continue }
            $f = Get-Fields $Matches[1]
            if ($f.Count -lt 2 -or $f[0] -eq "") { $errs.Add("[$m] line '$l' names no install section and id"); continue }
            $inst = $f[0].ToLowerInvariant()
            if ($installs -notcontains $inst) { $installs += $inst }
            for ($i = 1; $i -lt $f.Count; $i++) {
                # HOSTCTL imports every models line of an id into the one
                # key of that id, so a second install section for it would
                # change what the first wrote.
                $idU = $f[$i].ToUpperInvariant()
                if ($idInst.ContainsKey($idU) -and $idInst[$idU] -ne $inst) { $errs.Add("id '$($f[$i])' is bound to [$($idInst[$idU])] and to [$inst]: HOSTCTL would import both into its one key") }
                elseif (-not $idInst.ContainsKey($idU)) { $idInst[$idU] = $inst }
                if ($Bus) {
                    if ($f[$i] -match '^(?i)PCI\\\S+$') { $pciBound[$inst] = $true }
                    elseif ($f[$i] -match '^(?i)USB\\RDCU\S+$') { $childBound[$inst] = $true }
                    else { $errs.Add("[$m] id '$($f[$i])' is neither a PCI id nor this project's own child id (USB\RDCU...)") }
                } elseif ($f[$i] -notmatch '^(?i)USB\\\S+$') { $errs.Add("[$m] id '$($f[$i])' is not a USB\ id") }
            }
        }
    }

    foreach ($inst in $installs) {
        if (-not $s.ContainsKey($inst)) { $errs.Add("the install section [$inst] is missing"); continue }
        if ($s.ContainsKey("$inst.ntx86")) { $errs.Add("[$inst.ntx86] is there: HOSTCTL would take it before [$inst.nt]") }
        if ($s.ContainsKey("$inst.ntx86.services")) { $errs.Add("[$inst.ntx86.services] is there: HOSTCTL would take it before [$inst.nt.services]") }
        if ($only95) {
            if ($s.Keys -like "$inst.nt*") { $errs.Add("[$inst] must only have the Windows 95 form") }
            $forms = @($inst)
        } else {
            if (-not $s.ContainsKey("$inst.nt")) { $errs.Add("[$inst.nt] is missing: HOSTCTL would take the Windows 95 section"); continue }
            $forms = @($inst, "$inst.nt")
        }
        foreach ($form in $forms) {
            if (@(Get-Values $s $form "AddReg").Count -gt 1) { $errs.Add("[$form] has more than one AddReg line: HOSTCTL reads the first alone") }
        }
        if ($null -eq $image) { continue }
        $child = $Bus -and $childBound.ContainsKey($inst) -and -not $pciBound.ContainsKey($inst)
        if ($Bus -and $childBound.ContainsKey($inst) -and $pciBound.ContainsKey($inst)) { $errs.Add("[$inst] is bound by a controller's PCI id and a child's id both") }
        foreach ($form in $forms) {
            $copyDirectives = @(Get-Values $s $form "CopyFiles")
            if ($child) {
                if ($copyDirectives.Count -ne 0) { $errs.Add("[$form] copies files: a child's devnode exists only under the running $image, as the Windows 98 INF's children have it") }
            } elseif ($preinstalled95 -and $form -eq $inst) {
                if ($copyDirectives.Count -ne 0) { $errs.Add("[$form] must omit CopyFiles on Windows 95") }
            } elseif ($image -notin @(Get-CopyFiles $s $form)) {
                $errs.Add("[$form] does not copy $image")
            }
        }
        $regs = @()
        foreach ($a in @(Get-Values $s $inst "AddReg")) {
            foreach ($as in (Get-Fields $a)) {
                $as = $as.ToLowerInvariant()
                if ($s.ContainsKey($as)) { foreach ($al in $s[$as]) { $regs += ,(Get-Fields $al) } }
            }
        }
        if ($pages) {
            $provider = @($regs | Where-Object {
                $_.Count -ge 5 -and $_[0] -ieq "HKR" -and $_[1] -eq "" -and $_[2] -ieq "EnumPropPages"
            })
            $controller = $inst -in @("xhci.dev", "ehci.dev")
            $entry = if ($inst -in @("roothub.dev", "hub.dev")) { "HubPage" }
                     elseif ($controller) { "ControllerPage" }
            if ($entry) {
                if ($provider.Count -ne 1 -or $provider[0][4] -ine "rdcupg.dll,$entry") {
                    $errs.Add("[$inst] must register rdcupg.dll,$entry once")
                }
            } elseif ($provider.Count -ne 0) {
                $errs.Add("[$inst] must not register a page")
            }
            $copy95 = @(Get-CopyFiles $s $inst | Where-Object { $_ -ieq "rdcupg.dll" }).Count
            $copyNt = @(Get-CopyFiles $s "$inst.nt" | Where-Object { $_ -ieq "rdcupg.dll" }).Count
            if ($copy95 -ne [int]$controller -or $copyNt -ne 0) {
                $errs.Add("rdcupg.dll must be copied by the Windows 95 controller alone")
            }
        }
        $dl = @($regs | Where-Object { $_.Count -ge 5 -and $_[0] -ieq "HKR" -and $_[1] -eq "" -and $_[2] -ieq "DevLoader" })
        if ($dl.Count -ne 1 -or $dl[0][4] -ine "*WDMKIT") { $errs.Add("[$inst] does not write HKR,,DevLoader,,*WDMKIT once") }
        $mp = @($regs | Where-Object { $_.Count -ge 5 -and $_[0] -ieq "HKR" -and $_[1] -eq "" -and $_[2] -ieq "NTMPDriver" })
        if ($mp.Count -ne 1 -or $mp[0][4] -ine $image) { $errs.Add("[$inst] does not write HKR,,NTMPDriver,,$image once") }
        foreach ($a in @(Get-Values $s "$inst.nt" "AddReg")) {
            foreach ($as in (Get-Fields $a)) {
                $as = $as.ToLowerInvariant()
                if ($s.ContainsKey($as)) {
                    foreach ($al in $s[$as]) {
                        $row = (Get-Fields $al) -join ","
                        if ($row -match '(?i)^HKR,,DevLoader,') {
                            $errs.Add("[$inst.nt] writes a DevLoader, which HOSTCTL would copy to the device on NT")
                        }
                        if ($pages -and $row -match '(?i)^HKR,,EnumPropPages(32)?,') {
                            $errs.Add("[$inst.nt] registers a property page")
                        }
                    }
                }
            }
        }
        $svcFound = $false
        foreach ($v in @(Get-Values $s "$inst.nt.services" "AddService")) {
            $f = Get-Fields $v
            if ($f.Count -lt 3) { continue }
            $flags = 0
            try { $flags = [Convert]::ToUInt32($f[1].Trim(), $(if ($f[1].Trim() -match '^0[xX]') { 16 } else { 10 })) } catch { $flags = 0 }
            if (($flags -band 2) -eq 0) { continue }
            $bin = @(Get-Values $s $f[2].ToLowerInvariant() "ServiceBinary")
            if ($bin.Count -eq 1 -and $bin[0] -ieq "%12%\$image") { $svcFound = $true }
            else { $errs.Add("the service section [$($f[2])] has no ServiceBinary %12%\$image") }
        }
        if (-not $only95 -and -not $svcFound -and -not ($errs | Where-Object { $_ -like "the service section*" })) { $errs.Add("[$inst.nt.services] adds no service with the flag 0x2 (the device's function driver)") }
    }

    # Windows 95's setup knows the flags' low word alone (binary, no
    # clobber, delete): a type in the high word, as 0x00010003's DWORD, it
    # does not have, and it writes the data as binary of the text's length,
    # one byte for "1". Every line of an AddReg section a Windows 95 form
    # reads (each undecorated install section's, [ClassInstall]'s) is held
    # to the low word; a DWORD is written there as four bytes of binary.
    $read95 = @()
    foreach ($form in @($installs + @("classinstall"))) {
        foreach ($a in @(Get-Values $s $form "AddReg")) {
            foreach ($as in (Get-Fields $a)) {
                $as = $as.ToLowerInvariant()
                if ($as -ne "" -and $s.ContainsKey($as) -and $read95 -notcontains $as) { $read95 += $as }
            }
        }
    }
    foreach ($as in $read95) {
        foreach ($al in $s[$as]) {
            $f = Get-Fields $al
            if ($f.Count -lt 4 -or $f[3] -eq "") { continue }
            $flags = -1
            try { $flags = [Convert]::ToUInt32($f[3], $(if ($f[3] -match '^0[xX]') { 16 } else { 10 })) } catch { $flags = -1 }
            if ($flags -lt 0 -or ($flags -band 0xFFFF0000) -ne 0) {
                $errs.Add("[$as], which Windows 95 reads, writes $($f[2]) with the flags $($f[3]): Windows 95's setup has no such type (a DWORD becomes binary of the text's length); write four bytes of binary, flags 1 or 3")
            }
        }
    }

    if ($only95) {
        $ntName = if ($FileName -ieq "rdcuau95.inf") { "rdcuauwn.inf" } else { "rdcumdwn.inf" }
        $ntPath = Join-Path $Root "src\wdm\class\$ntName"
        $nt = Read-Inf ([IO.File]::ReadAllText($ntPath, [Text.Encoding]::ASCII))
        $ids = Get-ModelIds $s
        $ntIds = Get-ModelIds $nt
        $missing = @($ntIds.Keys | Where-Object { -not $ids.Contains($_) })
        if ($ids.Count -ne $ntIds.Count -or $missing.Count -ne 0) {
            $errs.Add("hardware IDs differ from $ntName")
        }
        foreach ($key in @("Class", "ClassGUID", "Provider")) {
            if ((@(Get-Values $s "version" $key) -join ",") -ine (@(Get-Values $nt "version" $key) -join ",")) {
                $errs.Add("[Version] $key differs from $ntName")
            }
        }
        if ($installs.Count -ne 1 -or $installs[0] -ne "hosted" -or
            (@(Get-Values $s "hosted" "AddReg") -join "") -ine "Defaults") {
            $errs.Add("the Windows 95 hardware install must write the hosted image defaults")
        }
        $allowed = @("version", "manufacturer", "models", "sourcedisksfiles",
                     "hosted", "defaults", "strings")
        if (@($s.Keys | Where-Object { $_ -notin $allowed }).Count -ne 0 -or
            ($s.ContainsKey("hosted") -and $s["hosted"].Count -ne 1) -or
            ($s.ContainsKey("defaults") -and @($s["defaults"] | Where-Object {
                $_ -notmatch '^HKR\s*,\s*,'
            }).Count -ne 0)) {
            $errs.Add("the hardware INF may only register the hosted image and device properties")
        }
        $mine = Get-HkrValues $s "hosted" -Win95
        $theirs = Get-HkrValues $nt "hosted.nt"
        if ($mine.Count -ne $theirs.Count -or
            @($theirs.Keys | Where-Object { $mine[$_] -ne $theirs[$_] }).Count -ne 0) {
            $errs.Add("Windows 95 defaults differ from $ntName")
        }
        if (-not $nt.ContainsKey("sourcedisksfiles") -or
            ($nt["sourcedisksfiles"][0] -split '=')[0].Trim() -ine $image) {
            $errs.Add("Windows 95 must name the same hosted image as $ntName")
        }
    }

    if ($FileName -ieq "rdcuserw.inf") {
        $w = Read-Inf (Get-Windows95Inf $Text)
        $port = @($w["sermodels"] | Where-Object { $s["sermodels"] -notcontains $_ })
        if ($port.Count -ne 1 -or $port[0] -ne '%Port%=RDCUSER.Port,RDCUSER\PORT') {
            $errs.Add("the Windows 95 lines must bind RDCUSER\PORT alone, to [RDCUSER.Port]")
        }
        $rows = @($w["rdcuser.port.addreg"])
        if (-not $w.ContainsKey("rdcuser.port") -or (@($w["rdcuser.port"]) -join "|") -ine "AddReg=RDCUSER.Port.AddReg" -or
            $rows -notcontains "HKR,,DevLoader,,*vcomm" -or $rows -notcontains "HKR,,PortDriver,,rdcusrpd.vxd" -or
            $w["strings"] -notcontains 'Port="USB Serial Port (RDC)"') {
            $errs.Add("the Windows 95 Ports child must register *vcomm and the prestaged rdcusrpd.vxd, with its name")
        }
        foreach ($k in $w.Keys) {
            if ($k -like "rdcuser.port*" -or $k -in @("sermodels", "strings")) { continue }
            if ((@($w[$k]) -join "|") -cne (@($s[$k]) -join "|")) { $errs.Add("a Windows 95 line changes [$k]") }
        }
    }

    if ($Bus) {
        # Held to the Windows 98 INF: its ids, then each shared id's values.
        $p = Read-Inf $PairText
        $mine = Get-ModelIds $s
        $theirs = Get-ModelIds $p
        $extraUp = @($Extra | ForEach-Object { $_.ToUpperInvariant() })
        foreach ($id in $theirs.Keys) {
            if (-not $mine.Contains($id)) { $errs.Add("$PairName names $id in its undecorated models; this file does not") }
        }
        foreach ($id in $mine.Keys) {
            if (-not $theirs.Contains($id) -and $extraUp -notcontains $id) { $errs.Add("$id is neither in ${PairName}'s undecorated models nor one this file adds") }
        }
        foreach ($id in $extraUp) {
            if (-not $mine.Contains($id)) { $errs.Add("$id, which this file adds beyond ${PairName}'s ids, is not in its models") }
        }
        $seen = @{}
        foreach ($id in $mine.Keys) {
            if (-not $theirs.Contains($id)) { continue }
            $x = $mine[$id]
            $y = $theirs[$id]
            foreach ($t in @(@{ Mine = (Get-Pick $s $x "9x"); Theirs = (Get-Pick $p $y "9x"); On = "Windows 95"; There = "Windows 98" },
                             @{ Mine = $(if ($s.ContainsKey("$x.nt")) { "$x.nt" } else { $null }); Theirs = (Get-Pick $p $y "x86"); On = "NT"; There = "Windows 2000" })) {
                if ($null -eq $t.Mine -or $null -eq $t.Theirs) { continue }
                $key = "$($t.Mine)|$($t.Theirs)"
                if ($seen.ContainsKey($key)) { continue }
                $seen[$key] = $true
                $a = Get-HkrValues $s $t.Mine -Win95:($t.On -eq "Windows 95")
                $b = Get-HkrValues $p $t.Theirs
                foreach ($k in @($b.Keys | Sort-Object)) {
                    if (-not $a.ContainsKey($k)) { $errs.Add("[$($t.Mine)] on $($t.On) does not write $k, which ${PairName}'s [$($t.Theirs)] writes on $($t.There)") }
                    elseif ($a[$k] -ne $b[$k]) { $errs.Add("[$($t.Mine)] on $($t.On) writes $k as $($a[$k]), ${PairName}'s [$($t.Theirs)] on $($t.There) as $($b[$k])") }
                }
                foreach ($k in @($a.Keys | Sort-Object)) {
                    if (-not $b.ContainsKey($k)) { $errs.Add("[$($t.Mine)] on $($t.On) writes $k, which ${PairName}'s [$($t.Theirs)] does not write on $($t.There)") }
                }
            }
        }
    }
    return @{ Errors = $errs; Image = $image }
}

# The INFs to read: @{ Path; Bus; PairName; PairText; Extra }.
$infs = @()
$faults = @()
if ($Path.Count -gt 0) {
    foreach ($p in $Path) {
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { Write-Err "older systems' INF check: no file $p"; exit 1 }
        $infs += @{ Path = (Resolve-Path -LiteralPath $p).Path; Bus = $false }
    }
} else {
    $dir = Join-Path $Root "src\wdm\class"
    if (Test-Path -LiteralPath $dir -PathType Container) {
        foreach ($f in @(Get-ChildItem -LiteralPath $dir -File -Filter "*.inf" | Where-Object { $notForOlder -notcontains $_.Name.ToLowerInvariant() } | Sort-Object Name)) { $infs += @{ Path = $f.FullName; Bus = $false } }
    }
    foreach ($rel in $busInfs.Keys) {
        $own = Join-Path $Root $rel
        $pair = Join-Path $Root $busInfs[$rel].Pair
        $hasOwn = Test-Path -LiteralPath $own -PathType Leaf
        $hasPair = Test-Path -LiteralPath $pair -PathType Leaf
        if (-not $hasOwn -and -not $hasPair) { continue }
        if (-not $hasOwn) { $faults += "${rel}: missing, beside $($busInfs[$rel].Pair): the older systems' INF of that image (design record 0053, section 11)"; continue }
        if (-not $hasPair) { $faults += "${rel}: $($busInfs[$rel].Pair), the Windows 98 INF it is held to, is missing"; continue }
        $infs += @{ Path = $own; Bus = $true; PairName = [System.IO.Path]::GetFileName($pair)
                    PairText = [System.IO.File]::ReadAllText($pair, [System.Text.Encoding]::ASCII); Extra = $busInfs[$rel].Extra }
    }
}
foreach ($f in $faults) { Write-Host "  $f" }
if ($infs.Count -eq 0) {
    if ($faults.Count -gt 0) { Write-Err "older systems' INF check: $($faults.Count) INF(s) missing"; exit 1 }
    Write-Ok "older systems' INF check: no INF in src\wdm\class and none of this repository's images' older systems' INFs"
    exit 0
}

$failed = $faults.Count
$named = @()
foreach ($e in $infs) {
    $leaf = [System.IO.Path]::GetFileName($e.Path)
    $text = [System.IO.File]::ReadAllText($e.Path, [System.Text.Encoding]::ASCII)
    if ($e.Bus) { $r = Test-WwInf $leaf $text -Bus -PairName $e.PairName -PairText $e.PairText -Extra $e.Extra }
    else { $r = Test-WwInf $leaf $text }
    if ($r.Errors.Count -gt 0) {
        foreach ($m in $r.Errors) { Write-Host "  ${leaf}: $m" }
        $failed++
    } elseif ($e.Bus) {
        $named += "$leaf ($($r.Image); ids and values as $($e.PairName)'s)"
    } else {
        $named += "$leaf ($($r.Image))"
    }
}
if ($failed -gt 0) { Write-Err "older systems' INF check: $failed of $($infs.Count + $faults.Count) INF(s) not in the form of design record 0053, question 1108"; exit 1 }
Write-Ok ("older systems' INF check: {0} INF(s): {1}" -f $infs.Count, ($named -join ", "))
exit 0
