param(
    [string]$Msvc6 = $env:RDCU_MSVC6,
    [Parameter(Mandatory = $true)][string]$OutputDir,
    [switch]$TestPump
)
$ErrorActionPreference = 'Stop'
& (Join-Path $PSScriptRoot '../build-w32hb.ps1') -Msvc6 $Msvc6 -OutputDir $OutputDir -TestPump:$TestPump -BuildHash
