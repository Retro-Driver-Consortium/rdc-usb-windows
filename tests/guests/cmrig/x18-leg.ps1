param(
    [Parameter(Mandatory=$true,Position=0)]
    [ValidateSet('alignment','budget','budget-dsp','overlap','hide','active','norestore','idswap')]
    [string]$Case
)
$ErrorActionPreference = 'Stop'
$job = $env:GUESTQ_ID
$machine = $env:GUESTQ_MACHINE
$port = 0
if ($machine -notin @('local', 'remote', 'box3') -or $env:GUESTQ_OWNER -ne 'x98simg4' -or
    $job -cnotmatch '^[a-zA-Z0-9][a-zA-Z0-9._-]*$' -or
    -not [int]::TryParse($env:GUESTQ_PORTBASE, [ref]$port) -or $port -lt 1024 -or $port -gt 65535) {
    throw 'Run through guestq as an x98simg4 job with an assigned port'
}

if ($machine -eq 'local') {
    $python = (Get-Command python -CommandType Application | Select-Object -First 1).Source
    $vm = 'E:/rdc-usb-vm/x98simg4'
    $bases = 'E:/rdc-usb-vm/x98simg4/bases'
    $rig = 'E:/rdc-usb-scratch/x98simg4/rig'
} else {
    $root = $env:GUESTQ_RROOT
    if (-not $root) { throw 'The remote guestq staging root is required' }
    $python = Join-Path $root 'tools/python/python.exe'
    $vm = Join-Path $root 'vm/x98simg4'
    $bases = Join-Path $root 'bases'
    $rig = Join-Path $root 'scratch/x98simg4/rig'
}

$leg = if ($Case -in @('alignment', 'budget', 'budget-dsp')) { 'x18place' } else { 'x18reopen' }
$launcher = Join-Path $rig 'launch-q35.ps1'
$images = Join-Path $rig 'images'
$base = Join-Path $bases '98se-q35-base.qcow2'
$cd = Join-Path $bases 'win98se-4.10.2222.iso'
$qemu = Join-Path $vm 'qemu'
$exe = Join-Path $qemu 'qemu-system-x86_64.exe'
$work = Join-Path $vm "x18/$job"
$runner = Join-Path $PSScriptRoot 'run_cm.py'
$required = @($python, $runner, $launcher, $base, $cd, $exe,
              "$images/x86/qemu/cm/rdcucm.inf", "$images/x86/qemu/cm/rdcucmf.inf",
              "$images/x86/qemu/cm/rdcucm.sys", "$images/x86/qemu/rdcuhlpr.sys")
foreach ($file in $required) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file" }
}
# The identity check pins the G4 executable. The staged DLLs are job inputs.
$hash = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
if ($hash -ne '967464DE9106AC9015155BE4442B0D72CDB891C6D4C4E5FB7F3CC9A0BC562F7B') {
    throw 'QEMU executable differs from the frozen G4 bundle'
}
# The receipt is part of the job log. The verdict is in result.json.
Write-Output "QEMU SHA-256 $hash"
$argv = @('--leg', $leg, '--case', $Case, '--launcher', $launcher,
          '--images', $images, '--base', $base, '--cdrom', $cd,
          '--qemu-exe', $exe, '--qemu-dll', $qemu, '--work', $work, '--port', "$port")
& $python -I -B -u $runner @argv
exit $LASTEXITCODE
