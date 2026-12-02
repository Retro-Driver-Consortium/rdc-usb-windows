# Check the installer wizard's page resource definitions.
param([string]$Root = (Join-Path $PSScriptRoot "../.."))

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0

$header = Get-Content -Raw -LiteralPath (Join-Path $Root "src\installer\rdcuwiz_res.h")
$pages = $header.Substring(0, $header.IndexOf("/* The controls. */"))
$previousId = 0
foreach ($id in [regex]::Matches($pages, '(?m)^#define IDD_\w+\s+(\d+)')) {
    $number = [int]$id.Groups[1].Value
    if ($number -le $previousId) { throw "Wizard page resources must be in numeric order" }
    $previousId = $number
}
if ($pages -notmatch '(?s)The upgrade from xHCI98.*?\*/\s*#define IDD_UPGRADE\b') {
    throw "The upgrade page comment must describe IDD_UPGRADE"
}
Write-Host "OK: wizard page resource order and upgrade comment"
