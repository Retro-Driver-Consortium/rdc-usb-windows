# Exercise the draft marker cut check without building a package.
[CmdletBinding()]
param(
    [string]$Root = (Join-Path $PSScriptRoot "../.."),
    [string]$WorkDir = [IO.Path]::GetTempPath()
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$check = Join-Path (Resolve-Path -LiteralPath $Root).Path "scripts/check-draft-markers.ps1"
$shell = (Get-Process -Id $PID).Path
$parent = (Get-Item -LiteralPath $WorkDir).FullName.TrimEnd("\", "/")
$fixture = Join-Path $parent ("drafts-" + [guid]::NewGuid().ToString("N"))
$package = Join-Path $fixture "stage"
$readme = Join-Path $fixture "download.txt"

function Write-FixtureText([string]$Relative, [string]$Body) {
    $path = Join-Path $fixture $Relative
    [void][IO.Directory]::CreateDirectory((Split-Path -Parent $path))
    [IO.File]::WriteAllText($path, "Title`r`n$Body`r`n", [Text.Encoding]::ASCII)
}

function Assert-DraftCheck([string]$Name, [int]$Code, [string[]]$Options, [string[]]$Findings) {
    $result = & $shell -NoProfile -ExecutionPolicy Bypass -File $check @Options | Out-String
    if ($LASTEXITCODE -ne $Code) { throw "$Name failed (exit $LASTEXITCODE): $result" }
    foreach ($finding in $Findings) {
        if (-not $result.Contains($finding)) { throw "$Name missed $finding in: $result" }
    }
    Write-Host "PASS: $Name"
}

try {
    $paths = @("README.md", "docs/using/sub/notes.md", "src/installer/README.TXT", "src/tree/README.TXT",
        "LICENSE", "download.txt", "stage/tools/README.TXT", "stage/USBDRV/example.inf", "stage/COPYING")
    foreach ($path in $paths) { Write-FixtureText $path "Ordinary text." }
    Write-FixtureText "docs/design/notes-user-wording-drafts.md" "draft, not approved"
    Write-FixtureText "stage/example.sys" "draft, not approved"
    $options = @("-Root", $fixture, "-Readme", $readme, "-PackageDir", $package)

    Assert-DraftCheck "clean fixture with a draft register" 0 $options @("OK: draft marker check: 9 text file(s)")
    $findings = foreach ($path in $paths) {
        Write-FixtureText $path "Inline *DrAfT, nOt ApPrOvEd.* wording."
        (Join-Path $fixture $path) + ":2:"
    }
    Assert-DraftCheck "mixed-case marker in every input area" 1 $options $findings
    Assert-DraftCheck "working tree passes" 0 @("-Root", $Root) @("OK: draft marker check:")
} finally {
    if (Test-Path -LiteralPath $fixture) {
        $resolved = (Resolve-Path -LiteralPath $fixture).Path
        if ($resolved -ne $fixture -or (Split-Path -Parent $resolved) -ne $parent) {
            throw "Fixture path escaped the work directory: $resolved"
        }
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
