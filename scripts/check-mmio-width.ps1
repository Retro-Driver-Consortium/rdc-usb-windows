# The EHCI host's out-of-line accessors preserve MMIO width under MSVC 6.0.
# Catch a definition in build flags or in the files staged from this tree.

param([string]$Root = (Split-Path -Parent $PSScriptRoot))

$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
$failed = $false
$flags = Get-ChildItem -LiteralPath (Join-Path $Root "src") -Recurse -File |
    Where-Object { $_.Name -match '^(sources(\..*)?|makefile(\..*)?|.*\.mak)$' }
$flags += Get-Item -LiteralPath (Join-Path $Root "scripts\build-ehci.ps1")
foreach ($file in $flags) {
    $lines = Get-Content -LiteralPath $file.FullName
    for ($i = 0; $i -lt $lines.Count; $i++) {
        if ($lines[$i] -notmatch '^\s*#' -and
            $lines[$i] -cmatch '(?:-|/)[Dd]\s*"?RDCU_REG_INLINE\b') {
            Write-Host ("FAIL: {0}:{1}: RDCU_REG_INLINE can narrow MMIO reads under MSVC 6.0" -f $file.Name, ($i + 1))
            $failed = $true
        }
    }
}
# A shared header can turn the inline accessors on before rdcuhost.h is read.
$definitions = Get-EhciOwnStageFiles $Root |
    Select-String -CaseSensitive -Pattern '^\s*#\s*define\s+RDCU_REG_INLINE\b'
foreach ($definition in $definitions) {
    Write-Host ("FAIL: {0}:{1}: RDCU_REG_INLINE can narrow MMIO reads under MSVC 6.0" -f $definition.Filename, $definition.LineNumber)
    $failed = $true
}
if ($failed) { exit 1 }
Write-Host "OK: build flags and EHCI sources keep the MMIO accessors out of line"
exit 0
