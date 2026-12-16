# check-no-winwdm-ndis.ps1 - keep the native network drivers and their
# installation paths independent of the NDIS host (record 0267, 1.1).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-no-winwdm-ndis.ps1
#       [-Root <tree>] [-Require [-Flavour release|qemu]]
#
# Exit 0 when clean, 1 on a match, a missing source directory, an unreadable
# image or a missing required image. Source checks run before images are built.

[CmdletBinding()]
param(
    [string]$Root = "",
    [switch]$Require,
    [ValidateSet("release", "qemu")]
    [string]$Flavour = "release"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "pe-imports.ps1")
if ($Root -eq "") { $Root = Get-RepoRoot }

$forbidden = 'wkndis|wkn51|wkn6|rdcn51p|ndismaxlevel'
$failures = New-Object System.Collections.Generic.List[string]

function Get-CheckFiles([string]$Relative, [switch]$Recurse, [switch]$Optional) {
    $path = Join-Path $Root $Relative
    if (Test-Path -LiteralPath $path -PathType Container) {
        Get-ChildItem -LiteralPath $path -File -Force -Recurse:$Recurse
    } elseif (-not $Optional) {
        $failures.Add("${Relative}: source directory is missing")
    }
}

$parts = [ordered]@{
    "rdcunet.sys" = "oemsetup.inf"
    "rdcun31.sys" = "oemsetup31.inf"
    "rdcun95.sys" = @("rdcun95.inf", "rdcunet95.inf")
}
$images = @(foreach ($build in "release", "qemu") {
    Get-CheckFiles "out\wdm\x86\$build\ndisn" -Optional | Where-Object { $parts.Contains($_.Name.ToLowerInvariant()) }
})
if ($Require) {
    foreach ($name in $parts.Keys) {
        $imagePath = "out\wdm\x86\$Flavour\ndisn\$name"
        $carried = @($parts[$name] | Where-Object {
            Test-Path -LiteralPath (Join-Path $Root "src\wdm\net\ndisn\$_") -PathType Leaf
        })
        if ($carried.Count -ne 0 -and
            -not (Test-Path -LiteralPath (Join-Path $Root $imagePath) -PathType Leaf)) {
            $failures.Add(("{0}: missing; its part is carried" -f $imagePath))
        }
    }
}
if ($images.Count -eq 0 -and -not $Require) {
    Write-Host "native NDIS check: no native network images built under out\wdm\x86\<flavour>\ndisn\; skipping PE imports"
}
foreach ($file in $images) {
    try {
        $bytes = [IO.File]::ReadAllBytes($file.FullName)
        if ((Get-ImageKind $bytes) -ne "PE") { throw "expected a PE image" }
        $image = Read-PeImports $bytes
        foreach ($import in ($image.Imports + $image.Modules)) {
            if ($import -match $forbidden) {
                $failures.Add("$($file.FullName): forbidden import $import")
            }
        }
    } catch {
        $failures.Add("$($file.FullName): could not read PE imports: $($_.Exception.Message)")
    }
}

$files = @(Get-CheckFiles "src\wdm\net\ndisn" -Recurse | Where-Object { $_.Extension -eq ".inf" })
$files += @(Get-CheckFiles "src\wdm\net" | Where-Object { $_.Name -like "rdcunet*.inf" })
$files += @(Get-CheckFiles "src\wdm\net\ndis5" | Where-Object { $_.Name -eq "rdcunet.inf" })
$files += @(Get-CheckFiles "src\installer" | Where-Object { $_.Extension -in ".c", ".h", ".rc", ".inx" })
foreach ($file in $files) {
    if ($file.Name -match $forbidden) {
        $failures.Add("$($file.FullName): forbidden file name $($Matches[0])")
    }
    try {
        $lines = [IO.File]::ReadAllLines($file.FullName)
        for ($i = 0; $i -lt $lines.Count; $i++) {
            if ($lines[$i] -match $forbidden) {
                $failures.Add(("{0}: line {1}: forbidden name {2}" -f $file.FullName, ($i + 1), $Matches[0]))
            }
        }
    } catch {
        $failures.Add("$($file.FullName): could not read: $($_.Exception.Message)")
    }
}
if ($failures.Count -ne 0) {
    Write-Err "native NDIS check:"
    foreach ($failure in $failures) { Write-Host "  $failure" }
    exit 1
}
Write-Ok "native NDIS check: $($images.Count) image(s), $($files.Count) source file(s)"
exit 0
