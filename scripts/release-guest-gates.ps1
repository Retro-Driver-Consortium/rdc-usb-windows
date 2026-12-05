# Run the guest stress, upgrade and install suites on the signed ZIP of a finished real cut
# and record them against it (release-guest-gates.py). Arguments are forwarded unchanged.
$ErrorActionPreference = "Stop"
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
& $python -I -B (Join-Path $PSScriptRoot "release-guest-gates.py") @args
exit $LASTEXITCODE
