# gate.ps1 <stress|upgrade> <plan|submit|collect|judge|run> [options]
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
& $python -B -I (Join-Path $PSScriptRoot "gate.py") @args
exit $LASTEXITCODE
