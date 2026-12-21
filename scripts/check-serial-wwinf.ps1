# Hold rdcuserw.inf to the serial AC_ID tables of src\wdm\class.commit.
# -ClassDir locates the Git objects. For a trial with an explicit -ClassDir,
# -ClassCommit selects a different commit and -WorkingTree reads source files.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$Path = "",
    [string]$ClassDir = "",
    [string]$ClassCommit = "",
    [switch]$WorkingTree
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force

# CDC ACM matches by interface class and has no bridge module table.
$nonBridgeIds = @("USB\CLASS_02&SUBCLASS_02")

# First interfaces of serial functions on split bridges, in hex. FTDI and
# CP210x have one interface per UART. Exar uses CDC control/data pairs.
$splitInterfaces = @{
    "0403:6010" = "00 01"
    "0403:6011" = "00 01 02 03"
    "0403:6040" = "00 01"
    "0403:6041" = "00 01 02 03"
    "0403:6042" = "00 01"
    "0403:6043" = "00 01 02 03"
    "0403:6048" = "00 01 02 03"
    "10C4:EA70" = "00 01"
    "10C4:EA71" = "00 01 02 03"
    "04E2:1402" = "00 02"
    "04E2:1403" = "00 02 04 06"
    "04E2:1412" = "00 02"
    "04E2:1414" = "00 02 04 06"
    "04E2:1422" = "00 02"
    "04E2:1424" = "00 02 04 06"
}

function Read-ClassGit([string[]]$Arguments) {
    $result = & git --no-optional-locks -C $ClassDir @Arguments
    if ($LASTEXITCODE -ne 0) { throw "cannot read $ClassDir (git $($Arguments -join ' '))" }
    $result
}

try {
    if ($Root -eq "") { $Root = Get-RepoRoot }
    if ($Path -eq "") { $Path = Join-Path $Root "src\wdm\class\rdcuserw.inf" }
    if (($WorkingTree -or $ClassCommit -ne "") -and $ClassDir -eq "") {
        throw "WorkingTree and ClassCommit require an explicit ClassDir"
    }
    if ($WorkingTree -and $ClassCommit -ne "") { throw "choose WorkingTree or ClassCommit" }
    if ($ClassDir -eq "") {
        $ClassDir = Get-FunctionDriversEnvDir
        if (-not $ClassDir) { $ClassDir = Join-Path $Root "..\rdc-usb-function-drivers" }
    }

    $tablePath = "src/manufacturer/serial"
    if ($WorkingTree) {
        $files = @(Get-ChildItem -LiteralPath (Join-Path $ClassDir $tablePath) -Directory |
            ForEach-Object { Get-ChildItem -LiteralPath $_.FullName -File -Filter "*.c" } |
            ForEach-Object { $_.FullName })
        $identity = "working tree $ClassDir"
    } else {
        if ($ClassCommit -eq "") {
            $pin = @(Get-Content -LiteralPath (Join-Path $Root "src\wdm\class.commit") |
                Where-Object { $_ -notmatch '^\s*(#|$)' })
            if ($pin.Count -ne 1) { throw "src/wdm/class.commit must name one full commit" }
            $ClassCommit = $pin[0].Trim()
        }
        if ($ClassCommit -notmatch '^[0-9a-f]{40}$') { throw "ClassCommit must be a full commit" }
        $files = @(Read-ClassGit @("ls-tree", "-r", "--name-only", $ClassCommit, "--", $tablePath) |
            Where-Object { $_ -match '\.c$' })
        $identity = $ClassCommit
    }

    $bridges = @{}
    foreach ($file in $files) {
        $source = if ($WorkingTree) { Get-Content -LiteralPath $file -Raw }
                  else { (Read-ClassGit @("show", ($ClassCommit + ':' + $file))) -join [Environment]::NewLine }
        $source = [regex]::Replace($source, '(?s)/\*.*?\*/|(?m://[^\r\n]*)', '')
        $tables = [regex]::Matches($source, '(?s)\bAC_ID\s+\w+\s*\[\s*\]\s*=\s*\{(.*?)\};')
        foreach ($table in $tables) {
            $rows = @($table.Groups[1].Value -split '\}\s*,?' | Where-Object { $_.Trim() -ne "" })
            foreach ($row in $rows) {
                if ($row -match '^\s*\{\s*0\s*,\s*0\s*,\s*0\s*$') { continue }
                if ($row -notmatch '^\s*\{\s*0x([0-9a-f]{4})\s*,\s*0x([0-9a-f]{4})\s*,\s*AC_FAM_\w+\s*$') {
                    throw "cannot read an AC_ID row in $file"
                }
                $bridges[("$($Matches[1]):$($Matches[2])").ToUpperInvariant()] = $true
            }
        }
    }
    if ($bridges.Count -eq 0) { throw "no serial bridge IDs in $identity" }

    $wanted = @{}
    foreach ($id in $nonBridgeIds) { $wanted[$id] = $true }
    foreach ($bridge in $bridges.Keys) {
        $vendor, $product = $bridge -split ':'
        $id = "USB\VID_$vendor&PID_$product"
        $wanted[$id] = $true
        if ($splitInterfaces.ContainsKey($bridge)) {
            foreach ($mi in ($splitInterfaces[$bridge] -split ' ')) { $wanted["$id&MI_$mi"] = $true }
        }
    }

    $inModels = $false
    $seen = @{}
    foreach ($line in Get-Content -LiteralPath $Path) {
        $line = ($line -split ';', 2)[0].Trim()
        if ($line -match '^\[') { $inModels = $line -ieq '[SerModels]'; continue }
        if (-not $inModels -or $line -eq "") { continue }
        $fields = (($line -split '=', 2)[-1] -split ',')
        if ($fields.Count -lt 2) { throw "invalid [SerModels] row in $($Path): $line" }
        foreach ($field in $fields[1..($fields.Count - 1)]) {
            $id = $field.Trim().ToUpperInvariant()
            if ($seen.ContainsKey($id)) { throw "duplicate ID $id in $Path" }
            $seen[$id] = $true
        }
    }

    $missing = @($wanted.Keys | Where-Object { -not $seen.ContainsKey($_) } | Sort-Object)
    $extra = @($seen.Keys | Where-Object { -not $wanted.ContainsKey($_) } | Sort-Object)
    foreach ($id in $missing) { Write-Host "  missing $id" }
    foreach ($id in $extra) { Write-Host "  unexpected $id" }
    if ($missing.Count -or $extra.Count) {
        throw "$($missing.Count) missing, $($extra.Count) unexpected against $identity"
    }
    $interfaces = $wanted.Count - $bridges.Count - $nonBridgeIds.Count
    Write-Ok "hosted serial INF: $($seen.Count) IDs ($($bridges.Count) bridges, $interfaces split interfaces) match $identity"
} catch {
    Write-Err "hosted serial INF: $_"
    exit 1
}
