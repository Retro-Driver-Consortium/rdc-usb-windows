# check-version.ps1 - require Windows release stamps to use rdcu_version.h.
[CmdletBinding()]
param([string]$Root = "", [switch]$ReleaseFiles, [string]$DownloadReadme = "",
      [string]$DownloadRoot = "", [string]$ReleaseDate = "", [switch]$ReadmeOnly,
      [string]$ExpectedVersion = "")

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path

function Read-Source([string]$File) {
    return [IO.File]::ReadAllText((Join-Path $Root $File))
}

function Require-One([string]$File, [string]$Text, [string]$Pattern, [string]$Expected,
                     [System.Text.RegularExpressions.Match]$Region) {
    $part = if ($Region) { $Region.Value } else { $Text }
    $hits = [regex]::Matches($part, $Pattern)
    if ($hits.Count -eq 1 -and $hits[0].Groups[1].Value.Trim() -ceq $Expected) { return }
    $location = ""
    if ($Region -or $hits.Count -gt 0) {
        $offset = if ($Region) { $Region.Index } else { 0 }
        if ($hits.Count -gt 0) { $offset += $hits[0].Index }
        $location = ":" + $Text.Substring(0, $offset).Split("`n").Count
    }
    $errs.Add("${File}${location}: expected one $Expected")
}

$header = "src/include/rdcu_version.h"
$errs = New-Object System.Collections.Generic.List[string]

if ($ExpectedVersion) {
    try { $actual = Get-WindowsVersion $Root } catch { Write-Err "$_"; exit 1 }
    if ($actual -cne $ExpectedVersion) {
        Write-Err "${header}: expected release version $ExpectedVersion, found $actual"
        exit 1
    }
}
if ($DownloadRoot -and (-not $ReleaseFiles -or -not $DownloadReadme)) {
    throw "-DownloadRoot requires -ReleaseFiles and -DownloadReadme"
}
if ($ReadmeOnly -and (-not $ReleaseFiles -or -not $DownloadReadme -or $DownloadRoot)) {
    throw "-ReadmeOnly requires -ReleaseFiles and -DownloadReadme and excludes -DownloadRoot"
}
if ($ReleaseFiles) {
    try { $version = Get-WindowsVersion $Root } catch { Write-Err "$_"; exit 1 }
    $release = "releases/$version"
    $folder = Join-Path $Root $release
    # Missing directories and directories with only placeholder files are
    # normal before a cut. A partial or stale payload must fail the check.
    if (-not $DownloadReadme -and (-not (Test-Path -LiteralPath $folder) -or
        ((Test-Path -LiteralPath $folder -PathType Container) -and
         -not (Get-ChildItem -LiteralPath $folder -Force | Where-Object {
             $_.PSIsContainer -or $_.Name -notin @(".gitkeep", "README.md")
         })))) {
        Write-Host "SKIP: $release has no release payload"
        exit 0
    }

    $notes = "docs/using/release-notes.md"
    if ($DownloadReadme) {
        $date = $ReleaseDate
    } else {
        $dateLines = [regex]::Matches((Read-Source $notes), '(?m)^Release date:[ \t]+([0-9]{4}-[0-9]{2}-[0-9]{2})[ \t]*\r?$')
        if ($dateLines.Count -ne 1) {
            Write-Err "${notes}: expected one Release date line in yyyy-MM-dd form"
            exit 1
        }
        $date = $dateLines[0].Groups[1].Value
    }
    $day = [datetime]::MinValue
    if (-not [datetime]::TryParseExact($date, "yyyy-MM-dd", [Globalization.CultureInfo]::InvariantCulture,
            [Globalization.DateTimeStyles]::None, [ref]$day)) {
        Write-Err "${notes}: invalid release date $date"
        exit 1
    }

    $readme = if ($DownloadReadme) { $DownloadReadme } else { Join-Path $Root "$release/readme.txt" }
    if (Test-Path -LiteralPath $readme -PathType Leaf) {
        $source = [IO.File]::ReadAllText($readme)
        $retired = "rdc-usb-windows-$version-external.zip"
        if ($DownloadReadme -and $source.IndexOf($retired, [StringComparison]::OrdinalIgnoreCase) -ge 0) {
            $errs.Add("${readme}: release readme names $retired")
        }
        Require-One $readme $source '(?m)^[ \t]*RDC USB for Windows[ \t]+(\S+)[ \t]*\r?$' $version
        Require-One $readme $source '(?m)^Released[ \t]+([^ \t\r\n]+)\.[ \t]*\r?$' $date
        $number = '([0-9]+(?:\.[0-9]+){3})(?![0-9]|\.[0-9])'
        $labels = @(
            @{ Pattern = "^[ \t]*[0-9]+\.[ \t]+What is new in[ \t]+$number"; Required = "release heading" },
            @{ Pattern = "rdc-usb-windows-${number}\.zip"; Required = "download label" },
            @{ Pattern = "RDC USB for Windows[ \t]+$number\. The\b"; Required = "" },
            @{ Pattern = "RDC USB (?:3 drivers|Thunderbolt 3 / USB4 connection manager)[ \t]+$number"; Required = "" }
        )
        foreach ($label in $labels) {
            $matches = [regex]::Matches($source, "(?mi)$($label.Pattern)")
            if ($matches.Count -eq 0 -and $label.Required) {
                $errs.Add("${readme}: missing $($label.Required)")
            }
            foreach ($match in $matches) {
                $actual = $match.Groups[1].Value
                if ($actual -cne $version) {
                    $line = $source.Substring(0, $match.Index).Split([char]10).Count
                    $errs.Add("${readme}:${line}: expected release version $version, found $actual")
                }
            }
        }
    } else {
        $errs.Add("${readme}: missing release readme")
    }

    $images = if (-not $ReadmeOnly) { @("$release/SETUP.EXE", "$release/tools/rdcuinst/RDCUINST.EXE") }
    foreach ($exe in $images) {
        $path = if ($DownloadRoot) {
            Join-Path $DownloadRoot ($exe.Substring($release.Length + 1))
        } else { Join-Path $Root $exe }
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            $errs.Add("${exe}: missing release executable")
            continue
        }
        $info = [Diagnostics.FileVersionInfo]::GetVersionInfo($path)
        $fileVersion = "$($info.FileMajorPart).$($info.FileMinorPart).$($info.FileBuildPart).$($info.FilePrivatePart)"
        $productVersion = "$($info.ProductMajorPart).$($info.ProductMinorPart).$($info.ProductBuildPart).$($info.ProductPrivatePart)"
        if ($fileVersion -cne $version -or $productVersion -cne $version -or
            $info.FileVersion -cne $version -or $info.ProductVersion -cne $version) {
            $errs.Add("${exe}: expected file and product version resource $version (fixed: $fileVersion/$productVersion; text: $($info.FileVersion)/$($info.ProductVersion))")
        }
    }
    if ($errs.Count -gt 0) {
        foreach ($err in $errs) { Write-Err $err }
        exit 1
    }
    if ($ReadmeOnly) { Write-Ok "release readme: $version, $date" }
    else { Write-Ok "release files: $version, $date" }
    exit 0
}

$files = @(& git -C $Root ls-files --cached --others --exclude-standard -- ':(icase)*.rc' ':(icase)*.inf' ':(icase)*.inx' ':(icase)*.manifest' | Sort-Object -Unique)
if ($LASTEXITCODE -ne 0) {
    Write-Err "release version check: git could not list source files under $Root"
    exit 1
}
$hasVersionSource = $false
# The published release keeps its INFs with the build's final stamps.
# FDOWN emulates a stock XP binding with its own ranking input. Some
# other INFs carry no DriverVer directive and have no release stamp.
foreach ($file in $files) {
    if ($file -like "releases/*/*") { continue }
    $source = Read-Source $file
    switch -Regex ($file) {
        '\.rc$' {
            $fields = '(?mi)^[ \t]*(?:(?:FILEVERSION|PRODUCTVERSION)\b|VALUE[ \t]+"(?:FileVersion|ProductVersion)"[ \t]*,)'
            if ($source -notmatch '(?mi)^\s*\w+\s+VERSIONINFO\b' -and $source -notmatch $fields) { continue }
            $hasVersionSource = $true
            if ($source -cnotmatch '(?m)^\s*#include[ \t]+"(?:[^"]*/)?rdcu_version\.h"') {
                $errs.Add("${file}: version resource must include rdcu_version.h")
            }
            $csv = 'XHCI_VER_CSV'
            $str = 'XHCI_VER_STR'
            if ($file -eq "src/wdm/usbd/rdcu_usbd.rc") {
                # Windows' own usbd.sys must rank above the legacy shim (question 685).
                $csv = 'RDCU_USBD_VER_CSV'
                $str = 'RDCU_USBD_VER_STR'
                $shimParts = @($script:WindowsVersionParts | Select-Object -Skip 1 | ForEach-Object { "RDCU_VERSION_$_" })
                Require-One $file $source '(?m)^#define[ \t]+RDCU_USBD_VER_CSV\b([^\r\n]*)' ('0,' + ($shimParts -join ','))
                Require-One $file $source '(?m)^#define[ \t]+RDCU_USBD_VER_STR\b([^\r\n]*)' ('"0." ' + (($shimParts | ForEach-Object { "RDCU_VERSION_STRINGIZE($_)" }) -join ' "." '))
            }
            foreach ($field in @("FILEVERSION", "PRODUCTVERSION")) {
                Require-One $file $source "(?mi)^[ \t]*${field}\b([^\r\n]*)" $csv
            }
            foreach ($field in @("FileVersion", "ProductVersion")) {
                Require-One $file $source ('(?mi)^[ \t]*VALUE[ \t]+"'+ $field +'"[ \t]*,([^\r\n]*)') ($str + ' "\0"')
            }
        }
        '\.in[fx]$' {
            if ($file -eq "tests/guests/fdset/FDOWN.INF") { continue }
            # A guest-upgrade fixture stands for an older shipped media INF, not a stamped source.
            if ($file -eq "tests/guests/upgrade/fixtures/9x-media.inf") { continue }
            # A hosted fixture of a third-party INF is not a stamped source of ours.
            if ($file -eq "tests/guests/installer/fixtures/hidusbf-hosted.inf") { continue }
            if ($source -notmatch '(?mi)^[ \t]*DriverVer[ \t]*=') { continue }
            $hasVersionSource = $true
            Require-One $file $source '(?mi)^[ \t]*DriverVer[ \t]*=([^;\r\n]*)' "$script:DriverVerToken,$script:WindowsVersionToken"
        }
        '\.manifest$' {
            # The host-test identity exists to enforce asInvoker, outside release stamping.
            if ($file -eq "tests/host/host-test.manifest") { continue }
            foreach ($identity in [regex]::Matches($source, '<assemblyIdentity\b[^>]*>')) {
                if ($identity.Value -match '\bname="RdcUsb\.') {
                    $hasVersionSource = $true
                    Require-One $file $source '\bversion="([^"]*)"' $script:WindowsVersionToken $identity
                }
            }
        }
    }
}

# These are the source bindings that ship the version outside VERSIONINFO,
# DriverVer and assemblyIdentity. Check the bindings rather than matching
# dotted numbers in protocol constants, historical strings or test inputs.
$bindings = @{
    "src/include/rdcu_verpk.h" = @('#define XHCI_VER_PACKED XHCI_VER_PACK_ARGS((XHCI_VER_CSV))')
    "src/installer/di/rdcudi.c" = @('const char xhcidi_stamp[] = "RDCUDI " XHCI_VER_STR;', 'parsed = di_parse(lpszCmdLine, xhcidiReadJob(lpszCmdLine), XHCI_VER_STR,', 'di_emit(&g_run, di_out_header(&g_run.out, XHCI_VER_STR));')
    "src/installer/rdcu_inst_eng.c" = @('#define XHCIINST_VERSION XHCI_VER_STR')
    "src/installer/rdcuwiz.c" = @('uninstallMode ? "" : XHCI_VER_STR);')
    "src/tree/rdcu_tr_core.h" = @('#define TR_MAIN_TITLE "RDC USB Tree " XHCI_VER_STR')
    "src/tree/rdcu_tr_snap.c" = @('#define XHCISNAP_VERSION XHCI_VER_STR')
    "src/tree/rdcutree.c" = @('#define XHCITR_VERSION XHCI_VER_STR', 'XHCITR_VERSION, XHCI_VER_STR);')
    "src/vxd/pfw/rdcu_pfw_data.c" = @('RDCU_VERSION_MAJOR, RDCU_VERSION_MINOR, 0,', 'const char PfwStamp[] = "RDCUPFW.VXD " XHCI_VER_STR;')
    "src/wdm/cm/rdcu_cm_entry.c" = @('static volatile const char CmVersionString[] = "rdcucm " XHCI_VER_STR;')
    "src/wdm/cm/rdcu_cm_nhi.c" = @('const char *s = XHCI_VER_STR;')
    "src/wdm/cm/rdcu_cm_oscnt.c" = @('q->V2.CallerVersion = XhciHlprPackVersion(XHCI_VER_STR);')
    "src/wdm/cm/rdcu_cm_query.c" = @('cmQPut(buf + CM_Q_HDR_BYTES, CM_Q_RM_DRIVER, XHCI_VER_PACKED);')
    "src/wdm/cm/rdcu_cm_snapos.c" = @('static const UCHAR cmQsVersion[4] = { XHCI_VER_CSV };')
    "src/wdm/hlpr/rdcu_hlpr_entry.c" = @('static volatile const char XhcihlprVersionString[] = "rdcuhlpr " XHCI_VER_STR;', 'XhciHlprPackVersion(XHCI_VER_STR),')
    "src/wdm/mark/rdcumark.c" = @('#define XHCIMARK_VERSION XHCI_VER_STR')
    "src/wdm/net/ndis5/rdcu_n5_main.c" = @('static volatile const char netVersionString[] = "rdcunet " XHCI_VER_STR;')
    "src/wdm/net/ndis6/rdcu_n6_main.c" = @('static volatile const char net6VersionString[] = "rdcunet6 " XHCI_VER_STR;', 'ch.MajorDriverVersion = RDCU_VERSION_MAJOR;', 'ch.MinorDriverVersion = RDCU_VERSION_MINOR;')
    "src/wdm/pfw/rdcu_pfw_nt.c" = @('static const char PfwStamp[] = "RDCUPFW.SYS " XHCI_VER_STR;')
    "src/wdm/rdcu_hcd_ctl.c" = @('in.DriverVersion = XHCI_VER_PACKED;')
    "src/wdm/rdcu_hcd_door.c" = @('in.DriverVersion = XHCI_VER_PACKED;')
    "src/wdm/rdcu_hcd_entry.c" = @('static volatile const char HcdVersionString[] = "rdcuxhci " XHCI_VER_STR;')
    "src/wdm/rdcu_hcd_msg4.c" = @('in.DriverVersion = XHCI_VER_PACKED;')
    "src/wdm/rdcu_hcd_msi86.c" = @('return XhciHlprPackVersion(XHCI_VER_STR);')
}
foreach ($file in ($bindings.Keys | Sort-Object)) {
    if (-not (Test-Path -LiteralPath (Join-Path $Root $file))) { continue }
    $hasVersionSource = $true
    $lines = @((Read-Source $file) -split "\r?\n" | ForEach-Object { $_.Trim() -replace '[ \t]+', ' ' })
    foreach ($binding in $bindings[$file]) {
        if ($binding -cnotin $lines) { $errs.Add("${file}: missing release version binding: $binding") }
    }
}

if (-not $hasVersionSource -and -not (Test-Path -LiteralPath (Join-Path $Root $header))) {
    Write-Ok "release version check: no release source"
    exit 0
}
try { $version = Get-WindowsVersion $Root } catch { Write-Err "$_"; exit 1 }
$parts = @($script:WindowsVersionParts | ForEach-Object { "RDCU_VERSION_$_" })
$headerText = Read-Source $header
Require-One $header $headerText '(?m)^\s*#define[ \t]+XHCI_VER_CSV\b([^\r\n]*)' ($parts -join ",")
Require-One $header $headerText '(?m)^\s*#define[ \t]+XHCI_VER_STR\b([^\r\n]*)' (($parts | ForEach-Object { "RDCU_VERSION_STRINGIZE($_)" }) -join ' "." ')
Require-One $header $headerText '(?m)^\s*#define[ \t]+RDCU_VERSION_STRINGIZE_I\(value\)([^\r\n]*)' '#value'
Require-One $header $headerText '(?m)^\s*#define[ \t]+RDCU_VERSION_STRINGIZE\(value\)([^\r\n]*)' 'RDCU_VERSION_STRINGIZE_I(value)'

if ($errs.Count -gt 0) {
    foreach ($err in $errs) { Write-Err $err }
    exit 1
}
Write-Ok "release version check: $version"
exit 0
