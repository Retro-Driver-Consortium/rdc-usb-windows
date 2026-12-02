param(
    [Parameter(Mandatory=$true)][string]$Leg,
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
if ($env:GUESTQ_MACHINE -and $env:GUESTQ_MACHINE -ne 'local') {
    throw 'X28 requires two local WHPX guests.'
}

$rig = 'E:/rdc-usb-scratch/x98simg4/rig'
$vm = 'E:/rdc-usb-vm/x98simg4'
$port = if ($env:GUESTQ_PORTBASE) { [int]$env:GUESTQ_PORTBASE } else { 47390 }
$legs = $Leg -split ','
foreach ($caseLeg in $legs) {
    if ($caseLeg -cnotmatch '\AX28\.(?:[12456]|3v[12])\z') {
        throw "Invalid X28 leg '$caseLeg'."
    }
}
if (@($legs | Select-Object -Unique).Count -ne $legs.Count) {
    throw 'Each X28 leg may be listed once.'
}

$id = if ($env:GUESTQ_ID) { $env:GUESTQ_ID } else { ($legs -join '-') + '-' + [guid]::NewGuid().ToString('N') }
if ($id -notmatch '\A[A-Z0-9](?:[A-Z0-9_.-]*[A-Z0-9_-])?\z' -or
    $id -match '\A(?:CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])(?:\.|\z)') {
    throw 'Invalid GUESTQ_ID.'
}
$mode = if ($DryRun) { '--dry-run' } else { '--live' }
$jobRoot = "$vm/x28/$id"
$base = "$vm/bases/xp-sp3-x28.qcow2"
$nearDisk = "$jobRoot/xp-base.qcow2"

$runner = Join-Path $PSScriptRoot 'run_xd.py'
if (-not $DryRun) {
    try {
        if (-not (Test-Path -LiteralPath $base -PathType Leaf)) {
            throw "Missing XP q35 base: $base"
        }
        New-Item -ItemType Directory -Path $jobRoot | Out-Null
        Copy-Item -LiteralPath $base -Destination $nearDisk
    } catch {
        Write-Host "NOT READ (RIG) - cannot stage the private XP disk: $_"
        exit 3
    }
}

$result = 0
foreach ($caseLeg in $legs) {
    $out = "$jobRoot/$caseLeg"
    $LASTEXITCODE = $null
    try {
        & python -B $runner $caseLeg $mode --port $port --display none `
            --qemu "$vm/qemu/qemu-system-x86_64.exe" --bios "$rig/assets/pc-bios" `
            --layout dvorak --near-package "$rig/assets/xp-x28-package" --near-disk $nearDisk `
            --near-tool "E:/rdc-usb-scratch/x98sim/tools/rdcudev/x86/RDCUDEV.EXE" `
            --alpine-iso "$vm/bases/alpine-standard-3.24.2-x86_64.iso" `
            --alpine-kernel "$rig/assets/alpine/vmlinuz-lts" `
            --alpine-initrd "$rig/assets/alpine/initramfs-lts" --out $out
        $status = $LASTEXITCODE
        if ($null -eq $status) { throw 'Python did not return an exit status.' }
    } catch {
        Write-Host "${caseLeg}: NOT READ (RIG) - $_"
        $status = 3
    }
    if ($status -eq 2) {
        $result = 2
    } elseif ($status -ne 0 -and $result -ne 2) {
        $result = 3
    }
}
exit $result
