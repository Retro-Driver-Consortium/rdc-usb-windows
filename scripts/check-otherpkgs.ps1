# check-otherpkgs.ps1 - the list of the other USB driver packages that exclude
# or coexist with RDC USB (docs/using/otherpkgs.txt, task 13.16).
#
# The list is documentation: the installer reads each controller's bound
# driver from the system and does not read it. This check holds the file to
# its own format and to docs/using/controller-coexistence.md:
#
#   - ASCII, one "Format: 1" line, no date;
#   - ROW lines "ROW | id | kind | name | what | named in Setup, or not named":
#     six fields, a unique id of the form set:name, a kind of DRIVER, PACKAGE or
#     VENDOR;
#   - EXCLUDES and COEXISTS lines "relation | rdc id | row id | systems | why":
#     five fields, the RDC id rdc:xhci or rdc:ehci, a row that exists, systems
#     from the code list the file's header gives, a non-empty reason;
#   - no pair and system both EXCLUDES and COEXISTS, no pair and system twice;
#   - every ROW is in at least one relation, and the relations the installer's
#     rules fix ($fixed below) are there as the page gives them;
#   - every stack the coexistence page names has its row (the page's words are
#     held in $stacks below).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-otherpkgs.ps1
#       [-Root <tree>] [-List <file>] [-Page <file>]
#
# Exit 0 when the list agrees, 1 otherwise.
[CmdletBinding()]
param([string]$Root = "", [string]$List = "", [string]$Page = "")

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($List -eq "") { $List = Join-Path $Root "docs/using/otherpkgs.txt" }
if ($Page -eq "") { $Page = Join-Path $Root "docs/using/controller-coexistence.md" }

# What the coexistence page names, and the row each must have.
$stacks = @(
    @{ Phrase = "NUSB"; Row = "nusb:usb2" }
    @{ Phrase = "NUSB"; Row = "nusb:storage" }
    @{ Phrase = "xHCI98"; Row = "xhci98:all" }
    @{ Phrase = "WINUSB 1.4's NT driver"; Row = "winusb:nt" }
    @{ Phrase = "WINUSB on Windows 95"; Row = "winusb:w95" }
    @{ Phrase = "OSR 2.1 USB supplement"; Row = "ms:osr21" }
    @{ Phrase = "rdc-usb-dos"; Row = "rdcdos:w95" }
    @{ Phrase = "USBXHCI"; Row = "ms:usbxhci" }
    @{ Phrase = "usbehci"; Row = "ms:usbehci" }
    @{ Phrase = "uhcd"; Row = "ms:usbuhci" }
)
# The relations the installer's rules and the coexistence page fix: each must
# be in the list as written, on the system named.
$fixed = @(
    @{ Relation = "EXCLUDES"; Rdc = "rdc:xhci"; Row = "xhci98:all"; System = "W98SE" }
    @{ Relation = "EXCLUDES"; Rdc = "rdc:xhci"; Row = "winusb:nt"; System = "NT4" }
    @{ Relation = "EXCLUDES"; Rdc = "rdc:xhci"; Row = "winusb:w95"; System = "W95" }
    @{ Relation = "EXCLUDES"; Rdc = "rdc:xhci"; Row = "ms:osr21"; System = "W95OSR21" }
    @{ Relation = "EXCLUDES"; Rdc = "rdc:ehci"; Row = "nusb:usb2"; System = "W98SE" }
    @{ Relation = "EXCLUDES"; Rdc = "rdc:ehci"; Row = "ms:usbehci"; System = "W2KSP4" }
    @{ Relation = "COEXISTS"; Rdc = "rdc:xhci"; Row = "nusb:storage"; System = "W98SE" }
    @{ Relation = "COEXISTS"; Rdc = "rdc:xhci"; Row = "ms:usbxhci"; System = "W10" }
    @{ Relation = "COEXISTS"; Rdc = "rdc:ehci"; Row = "ms:usbuhci"; System = "W98SE" }
)
$rdcIds = @("rdc:xhci", "rdc:ehci")
$kinds = @("DRIVER", "PACKAGE", "VENDOR")
$errors = New-Object System.Collections.Generic.List[string]
function Add-Fault([string]$Message) { $script:errors.Add($Message) }

foreach ($file in @($List, $Page)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { Write-Err "${file}: missing"; exit 1 }
}
$bytes = [IO.File]::ReadAllBytes($List)
foreach ($b in $bytes) { if ($b -gt 127) { Add-Fault "${List}: a byte of 0x80 or above"; break } }
$lines = [IO.File]::ReadAllText($List).Split([char]10) | ForEach-Object { $_.TrimEnd([char]13) }

# The system codes the header lists: the "System codes:" paragraph of comments.
$header = ($lines | Where-Object { $_ -match '^#' }) -join " "
if ($header -notmatch 'System codes:(?<codes>.*)$') { Add-Fault "${List}: the header gives no System codes" ; $codeText = "" }
else { $codeText = $Matches.codes }
$codes = @{}
foreach ($m in [regex]::Matches((($codeText -replace '\([^)]*\)', ' ')), '\b[A-Z][A-Z0-9]{1,15}\b')) { $codes[$m.Value] = $true }
if ($codes.Count -eq 0) { Add-Fault "${List}: no system codes read from the header" }

$formatLines = @($lines | Where-Object { $_ -match '^Format:' })
if ($formatLines.Count -ne 1 -or $formatLines[0] -cne "Format: 1") { Add-Fault "${List}: expected one 'Format: 1' line" }

$rows = @{}
$used = @{}
$seen = @{}
$n = 0
foreach ($line in $lines) {
    $n++
    if ($line -match '[0-9]{4}-[0-9]{2}-[0-9]{2}') { Add-Fault "${List}:${n}: a date" }
    if ($line -eq "" -or $line.StartsWith("#") -or $line.StartsWith("Format:")) { continue }
    $f = @($line.Split('|') | ForEach-Object { $_.Trim() })
    switch ($f[0]) {
        "ROW" {
            if ($f.Count -ne 6) { Add-Fault "${List}:${n}: a ROW has 6 fields, found $($f.Count)"; break }
            if ($f[1] -notmatch '^[a-z0-9]+:[a-z0-9._-]+$') { Add-Fault "${List}:${n}: bad id $($f[1])" }
            if ($rows.ContainsKey($f[1])) { Add-Fault "${List}:${n}: id $($f[1]) twice" }
            $rows[$f[1]] = $true
            if ($f[2] -cnotin $kinds) { Add-Fault "${List}:${n}: kind $($f[2]) is not one of $($kinds -join ', ')" }
            foreach ($i in 3..5) { if ($f[$i] -eq "") { Add-Fault "${List}:${n}: an empty field" } }
        }
        { $_ -in @("EXCLUDES", "COEXISTS") } {
            if ($f.Count -ne 5) { Add-Fault "${List}:${n}: a $($f[0]) line has 5 fields, found $($f.Count)"; break }
            if ($f[1] -cnotin $rdcIds) { Add-Fault "${List}:${n}: $($f[1]) is not one of $($rdcIds -join ', ')" }
            if (-not $rows.ContainsKey($f[2])) { Add-Fault "${List}:${n}: $($f[2]) has no ROW before this line" }
            $used[$f[2]] = $true
            if ($f[4] -eq "") { Add-Fault "${List}:${n}: no reason" }
            $systems = @($f[3].Split(' ') | Where-Object { $_ -ne "" })
            if ($systems.Count -eq 0) { Add-Fault "${List}:${n}: no systems" }
            foreach ($s in $systems) {
                if (-not $codes.ContainsKey($s)) { Add-Fault "${List}:${n}: system $s is not in the header's code list"; continue }
                $key = "$($f[1])|$($f[2])|$s"
                if ($seen.ContainsKey($key)) {
                    $what = if ($seen[$key] -ceq $f[0]) { "twice" } else { "as both EXCLUDES and COEXISTS" }
                    Add-Fault "${List}:${n}: $($f[1]) with $($f[2]) on $s $what"
                } else { $seen[$key] = $f[0] }
            }
        }
        default { Add-Fault "${List}:${n}: unknown line '$($f[0])'" }
    }
}
foreach ($id in $rows.Keys) { if (-not $used.ContainsKey($id)) { Add-Fault "${List}: $id is in no EXCLUDES or COEXISTS line" } }

foreach ($r in $fixed) {
    $key = "$($r.Rdc)|$($r.Row)|$($r.System)"
    if (-not $seen.ContainsKey($key) -or $seen[$key] -cne $r.Relation) {
        Add-Fault "${List}: $($r.Rdc) with $($r.Row) on $($r.System) must be $($r.Relation)"
    }
}

$pageText = [IO.File]::ReadAllText($Page)
foreach ($s in $stacks) {
    if ($pageText.IndexOf($s.Phrase, [StringComparison]::Ordinal) -ge 0 -and -not $rows.ContainsKey($s.Row)) {
        Add-Fault "${List}: $(Split-Path -Leaf $Page) names $($s.Phrase) but the list has no row $($s.Row)"
    }
}

if ($errors.Count -gt 0) {
    foreach ($e in $errors) { Write-Err $e }
    exit 1
}
Write-Ok "other packages list: $($rows.Count) rows, $($seen.Count) system relations, agrees with $(Split-Path -Leaf $Page)"
exit 0
