# Invoked after the release worker sets up the kit environment.
# BuildOptions holds space-separated arguments from the build recipe.
param([switch]$CleanPath, [string]$BuildOptions = "")
$ErrorActionPreference = "Stop"
if ($CleanPath) {
    $env:PATH = ($env:PATH.Split(';') | Where-Object {
        $_ -and (Test-Path -LiteralPath $_.Trim('"') -PathType Container)
    }) -join ';'
}
. (Join-Path $PSScriptRoot "release-command.ps1")
$buildArgs = @("-cZ")
if ($BuildOptions) { $buildArgs += $BuildOptions -split " +" }
Assert-ReleaseCommand ("build " + ($buildArgs -join " ")) -Stage
& build @buildArgs
exit $LASTEXITCODE
