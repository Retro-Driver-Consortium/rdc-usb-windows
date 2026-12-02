param([string]$Leg, [string]$PkgTag)
$ErrorActionPreference = 'Stop'
$stage = $PSScriptRoot
$pkg = "$stage/pkg/$PkgTag"
$site = Get-Content -Raw -LiteralPath $env:RDCU_X98_SITE | ConvertFrom-Json
$root = Split-Path -Parent $env:RDCU_X98_SITE
if ($Leg -ne '98se-x98gone-late' -or $PkgTag -ne 'candidate' -or
    $env:GUESTQ_MACHINE -ne $site.queue_machine -or $env:GUESTQ_PORTBASE -ne '47000' -or
    $env:RDCU_X98_WORK -ne (Join-Path $stage 'work') -or
    (Split-Path -Parent $stage) -ne (Join-Path $root $site.run_root)) {
    throw 'Unexpected arguments or queue environment'
}
foreach ($path in 'rig/tests/guests/qemuguest.py', 'rig/tests/guests/upgrade/x98/legs.json',
                  'rig/tests/guests/upgrade/judge.py', 'tool/probe86.exe', 'E0CM.EXE',
                  'x98/INSTALL.BAT', 'seeds/98se.qcow2', 'seeds/98se.json',
                  'fixtures/uas.img', 'pkg/candidate/SETUP.EXE', 'pkg/candidate/SHA256.TXT') {
    if (-not (Test-Path -LiteralPath "$stage/$path" -PathType Leaf)) { throw "Missing $path" }
}
$id = $env:GUESTQ_ID
$keep = "$stage/results/$id"
New-Item -ItemType Directory -Path "$keep/logs", "$stage/logs" -Force | Out-Null
'fixture wrapper log' | Set-Content -LiteralPath "$stage/logs/$id.log" -Encoding ASCII
'X98 exit SETUP.TXT 0' | Set-Content -LiteralPath "$keep/serial-setup.log" -Encoding ASCII
'fixture guest log' | Set-Content -LiteralPath "$keep/logs/P0REG.TXT" -Encoding ASCII
$checks = @{}
foreach ($check in 'setup-exit', 'x98-before', 'x98-leftovers', 'rebound', 'uas-bound',
                   'letters-rw', 'no-stale-inf', 'x98-tree-gone', 'uninstall', 'x98-install',
                   'x98-uninstall', 'tree-eject') {
    $checks[$check] = @{status = 'PASS'}
}
$code = 0
$rigError = $null
$uasError = $null
if ($id -eq 'source-fail') {
    $checks['x98-before'].status = 'FAIL'
    $code = 2
}
if ($id -eq 'rig-and-product-fail') {
    $checks['rebound'].status = 'FAIL'
    $rigError = 'fixture rig error'
    $code = 4
}
if ($id -eq 'uas-attach-fail') {
    $checks['rebound'].status = 'FAIL'
    $checks['uas-bound'].status = 'FAIL'
    $uasError = 'final-attach: UAS fixture: attached did not read back true'
    $checks['uninstall'].status = 'FAIL'
    "svc`tRdcuFin`t3`trdcufin.sys" | Set-Content -LiteralPath "$keep/logs/U0REG.TXT" -Encoding ASCII
    $code = 1
}
@{
    leg = $Leg; checks = $checks; rig_error = $rigError; uas_fixture_error = $uasError
    package_manifest_sha256 = (Get-FileHash -LiteralPath "$pkg/SHA256.TXT").Hash.ToLowerInvariant()
    setup_exe_sha256 = (Get-FileHash -LiteralPath "$pkg/SETUP.EXE").Hash.ToLowerInvariant()
} | ConvertTo-Json | Set-Content -LiteralPath "$keep/result.json" -Encoding ASCII
exit $code
