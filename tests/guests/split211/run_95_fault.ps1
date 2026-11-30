param([switch]$Verify)

$ErrorActionPreference = 'Stop'
$id = 'split211-reg-95-osr2-fault-pxfix2'
$regress = Join-Path $PSScriptRoot '../../split211/regress'
$runtime = Get-Content -LiteralPath (Join-Path $regress 'runtime.json') -Raw | ConvertFrom-Json
$pin = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'w95-fault-pin.json') -Raw | ConvertFrom-Json
$base = $runtime.bases.'95-osr2'
$qemu = $runtime.qemu.i386
$pkg = Join-Path $PSScriptRoot 'pkg'
$boot = Join-Path $pkg 'BOOT98SE.IMG'
$driver = Join-Path $pkg 'rdcuxhci.sys'
$cls = Join-Path $regress 'rig/vxd/guests/winwdm/run_clswdm.py'
$rig = Join-Path $PSScriptRoot 'rig/windows/tests/guests/split211/run_hosted.py'
$work = Join-Path $PSScriptRoot "runs/$id"
$port = 46900
if (-not $Verify -and ($env:GUESTQ_ID -cne $id -or
    -not [int]::TryParse($env:GUESTQ_PORTBASE, [ref]$port) -or $port -lt 1024 -or $port -gt 65525)) {
    throw 'The queue must supply the matching job ID and a valid port block.'
}

foreach ($path in @($runtime.python, $qemu, (Join-Path (Split-Path -Parent $qemu) 'qemu-img.exe'),
                    $rig, $cls, (Join-Path $pkg 'RDCU95F.EXE'))) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing input $path" }
}
foreach ($entry in $pin.sha256.PSObject.Properties) {
    $path = if ($entry.Name -eq '95-osr2.img') { $base } else { Join-Path $pkg $entry.Name }
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $entry.Value) {
        throw "SHA-256 mismatch for $path"
    }
}
$arguments = @('--guest', '95-osr2', '--case', 'fault', '--base', $base, '--work', $work,
               '--qemu', $qemu, '--port', $port, '--package', $pkg, '--clswdm', $cls,
               '--boot', $boot, '--fault-driver', $driver)
Write-Output "WINWDM $($pin.commit) $($pin.sha256.'WINWDM.386')"
Write-Output "$($runtime.python) -B -I -u $rig $($arguments -join ' ')"
if ($Verify) { exit 0 }
if (Test-Path -LiteralPath $work) { throw "Run already exists at $work" }

$start = Get-Date
$log = Join-Path $PSScriptRoot "$id.log"
$code = 4
try {
    $ErrorActionPreference = 'Continue'
    $global:LASTEXITCODE = $code
    & $runtime.python -B -I -u $rig @arguments 2>&1 | Tee-Object -FilePath $log
    $code = $LASTEXITCODE
} finally {
    $end = Get-Date
    $deadlineReached = (Test-Path -LiteralPath $log -PathType Leaf) -and
        (Select-String -LiteralPath $log -Pattern 'Reached the [0-9]+ s deadline waiting for RIG END' -Quiet)
    foreach ($name in @('run-serial.log', 'run-debugcon.log', 'run-timeout.png')) {
        $artifact = Join-Path $work $name
        if (Test-Path -LiteralPath $artifact -PathType Leaf) {
            "artifact $artifact" | Tee-Object -FilePath $log -Append
        } elseif ($name -ne 'run-timeout.png' -or $deadlineReached) {
            "artifact missing $artifact" | Tee-Object -FilePath $log -Append
        }
    }
    "exit $code; end $($end.ToString('HH:mm:ss')); seconds $([int]($end - $start).TotalSeconds)" |
        Tee-Object -FilePath $log -Append
}
exit $code
