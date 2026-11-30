# Exercise the packaging callers with a configured interpreter and a payload fixture.
param([string]$Root, [string]$Stage)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0

$path = Join-Path $Root "scripts\make-packages.ps1"
$tokens = $null
$errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile($path, [ref]$tokens, [ref]$errors)
if ($errors) { throw "$path has parse errors" }
$definitions = $ast.FindAll({
    param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -in @("Copy-ExternalSet", "Test-ExternalPayload", "Get-TreeFiles")
}, $false)
if ($definitions.Count -ne 3) { throw "Missing external packaging functions" }
function Fail($Message) { throw $Message }

$fixture = Join-Path $Stage ("external-python-" + [guid]::NewGuid().ToString("N"))
$script:externalRoot = Join-Path $fixture "checkout"
$download = Join-Path $fixture "download"
$ext = Join-Path $download "EXTDRV"
[void](New-Item -ItemType Directory -Path $script:externalRoot, $download)
$payload = Join-Path $script:externalRoot "driver.inf"
Set-Content -LiteralPath $payload -Value "fixture" -Encoding ASCII
$script:externalFiles = @(@{Rel = "driver.inf"; Hash = (Get-FileHash -LiteralPath $payload).Hash.ToLowerInvariant()})
$externalNoticeRel = "NOTICE.md"
$externalSumsRel = "SHA256.TXT"
$controlFiles = @($externalNoticeRel, $externalSumsRel, "STAGE.TXT", "CONTROL.TXT")

$wrapper = Join-Path $fixture "configured python.ps1"
@(
    'if ((Split-Path -Leaf $args[0]) -ne "check-external-stage.py" -or $args[1] -ne "--external-dir") { throw "Unexpected Python invocation" }'
    'Add-Content -LiteralPath (Join-Path $PSScriptRoot "calls.txt") -Value $args[3]'
    '$global:LASTEXITCODE = 0'
    'if ($args[3] -eq "--emit-control") {'
    '    foreach ($file in "NOTICE.md", "SHA256.TXT", "STAGE.TXT", "CONTROL.TXT") {'
    '        Set-Content -LiteralPath (Join-Path $args[4] $file) -Value $file -Encoding ASCII'
    '    }'
    '} elseif ($args[3] -ne "--check-control") { throw "Unexpected control-file operation" }'
) | Set-Content -LiteralPath $wrapper -Encoding ASCII

$previous = $env:RDCU_PYTHON
$env:RDCU_PYTHON = $wrapper
try {
    $pythonAssignment = $ast.Find({
        param($node)
        $node -is [System.Management.Automation.Language.AssignmentStatementAst] -and
            $node.Left.Extent.Text -eq '$externalPython'
    }, $false)
    if ($null -eq $pythonAssignment) { throw "Packaging must resolve its Python interpreter" }
    $scriptFile = Join-Path $fixture "packaging functions.ps1"
    @($pythonAssignment.Extent.Text) + @($definitions | ForEach-Object { $_.Extent.Text }) |
        Set-Content -LiteralPath $scriptFile -Encoding ASCII
    . $scriptFile
    if (-not (Copy-ExternalSet $ext "fixture")) { throw "External control generation failed" }
    if (-not (Test-ExternalPayload $download "fixture")) { throw "External control verification failed" }
    $calls = @(Get-Content -LiteralPath (Join-Path $fixture "calls.txt"))
    if (($calls -join ",") -cne "--emit-control,--check-control") {
        throw "Both external control operations must use RDCU_PYTHON"
    }
} finally {
    $env:RDCU_PYTHON = $previous
}
Write-Host "OK: configured Python generates and verifies external control files"

$docs = Get-Content -Raw -LiteralPath (Join-Path $Root "scripts\README.md")
$table = ($docs -split '\r?\n' | Where-Object { $_ -match '^\| external \|' })
$check = [regex]::Match($docs, '(?m)^\x60-Download\x60.*-CheckDownloads.*$').Value
foreach ($control in $controlFiles) {
    if (-not $table.Contains($control) -or -not $check.Contains($control)) {
        throw "Packaging docs must list $control for generation and verification"
    }
}
if (-not $docs.Contains("refuses the download if generation fails")) {
    throw "Packaging docs must explain that the generator can refuse the download"
}
$pin = Get-Content -Raw -LiteralPath (Join-Path $Root "src\wdm\external.commit")
if (-not $pin.Contains("refuses any listed payload file whose bytes differ from the pinned hash")) {
    throw "Pin docs must describe how dirty payload files are checked"
}
foreach ($control in $controlFiles) {
    if (-not $pin.Contains($control)) { throw "Pin docs must list $control" }
}
Write-Host "OK: external packaging documentation covers pinned payload and control files"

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
