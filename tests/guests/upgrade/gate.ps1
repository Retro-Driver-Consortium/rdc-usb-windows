$ErrorActionPreference = 'Stop'
& python -B -I (Join-Path $PSScriptRoot 'gate.py') @args
exit $LASTEXITCODE
