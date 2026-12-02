param([Parameter(Mandatory=$true,Position=0)]
      [ValidateSet('a-bot-disk','a-bot-device','a-uas-disk','a-uas-device','a-bot-disk-cli','a-uas-disk-cli','b-stop','b-descriptors','b-held-stop','c-uas-disk','c-uas-device','d-bot-uas','e-late-cli')]
      [string]$Leg)
# Lane treefreeze guest leg wrapper (Windows 98 SE, TCG).
# Bases and tools are read only.
# Exit codes from run_treefreeze.py include 0 for PASS and 5 for an install or GUI wizard RIG verdict.
$ErrorActionPreference = 'Stop'
$started = Get-Date
$id = $env:GUESTQ_ID
if ($env:GUESTQ_OWNER -cne 'treefreeze' -or $id -cnotmatch ('^[A-Za-z0-9_.-]{1,80}' + [regex]::Escape($Leg) + '$')) {
    throw 'Use a treefreeze guestq job whose id ends with the leg name'
}
$port = 0
if (-not [int]::TryParse($env:GUESTQ_PORTBASE, [ref]$port) -or $port -lt 5900 -or $port -gt 65516) {
    throw 'Use the GUESTQ_PORTBASE assigned by guestq'
}
$stage = $PSScriptRoot.Replace('\','/')
$upgrade = $Leg -like 'c-uas-*'
$late = $Leg -eq 'e-late-cli'
if ($env:GUESTQ_MACHINE -ceq 'local') {
    if (-not ($late -or $upgrade)) { throw 'This leg requires a box3 or remote guestq job' }
    $localStages = if ($upgrade) { 'stage-local-c', 'rig9c' } else { 'stage-local', 'rig9' }
    if ($stage -notin ($localStages | ForEach-Object { "E:/rdc-usb-scratch/treefreeze/rig/$_/stage" })) {
        throw 'Unexpected local guestq staging path'
    }
    $vm = 'E:/rdc-usb-vm/treefreeze'
    $base = 'E:/rdc-usb-vm/bases/w98se-nonusb.qcow2'
    $cdrom = 'E:/rdc-usb-vm/9x/media/win98se-4.10.2222.iso'
    $python = Join-Path $env:USERPROFILE 'scoop/apps/python/current/python.exe'
    $qemuDir = 'E:/rdc-usb-vm/qemu-models/qhub2/bin'
    if ($upgrade) {
        $base = 'E:/rdc-usb-vm/nvme34t/cxG2-remote-qa/bases/win98-clean.qcow2'
        $qemuDir = 'E:/rdc-usb-vm/qemu-models/rdc-models2/bin'
    }
} else {
    $expectedRoot = switch -CaseSensitive ($env:GUESTQ_MACHINE) {
        'box3' {
            if ($late -or $upgrade) { throw 'This leg requires a local or remote guestq job' }
            'C:/remote-usage'
        }
        'remote' { 'D:/remote-usage' }
        default { throw 'Unexpected guestq machine' }
    }
    if (-not $env:GUESTQ_RROOT) { throw 'Missing guestq remote root' }
    $root = $env:GUESTQ_RROOT.Replace('\','/').TrimEnd('/')
    if ($root -ne $expectedRoot) { throw 'Unexpected guestq remote root' }

    # Use native roots for explicit commands. Guestq -MapD serves automatic
    # first-box command reuse (dispatch.py:1251,1269-1270; grun.ps1:84-91,104-116).
    if ($stage -notmatch ('\A' + [regex]::Escape($expectedRoot) + '/scratch/treefreeze/[A-Za-z0-9][A-Za-z0-9_-]*/stage\z')) {
        throw 'Unexpected guestq remote staging path'
    }
    $vm = "$root/vm/treefreeze"
    $base = "$root/bases/w98se-nonusb.qcow2"
    $cdrom = "$root/bases/win98se-4.10.2222.iso"
    $python = "$root/tools/python/python.exe"
    $qemuDir = "$root/tools/qemu"
    if ($late) { $qemuDir = "$root/scratch/stall120/qhub2/bin" }
    if ($upgrade) {
        $base = "$root/bases/win98-clean.qcow2"
        $qemuDir = "$root/scratch/treefreeze/rdc-models2/bin"
    }
}
$qemu = "$qemuDir/qemu-system-x86_64.exe"
foreach ($file in $python, $qemu, "$qemuDir/qemu-img.exe", $base, $cdrom) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing guestq input: $file" }
}
& $python -I -B -c 'import sys; assert sys.version_info >= (3, 11), sys.version'
if ($LASTEXITCODE -ne 0) { throw "Treefreeze needs box Python 3.11 or newer" }
$work = "$vm/runs/$id"
$temp = "$vm/tmp/$id"
$log = "$stage/runs/$id.log"
New-Item -ItemType Directory -Path (Split-Path $log),$temp -Force | Out-Null
function Say([string]$line) {
    Write-Host $line
    Add-Content -LiteralPath $log -Value $line -Encoding ASCII
}
$rc = 4
try {
    $env:TEMP = $temp
    $env:TMP = $temp
    $env:TMPDIR = $temp
    $env:RDCU_QEMU_ACCEL = 'tcg'
    $env:PATH = "$qemuDir;$env:PATH"
    Say "start $($started.ToString('HH:mm:ss')); $env:GUESTQ_MACHINE $Leg; work $work; port $port"
    $ErrorActionPreference = 'Continue'
    & $python -I -B -u "$stage/run_treefreeze.py" --leg $Leg --package "$stage/candidate.zip" `
        --base $base --cdrom $cdrom `
        --qemu $qemu --work $work --port $port 2>&1 | ForEach-Object { Say "$_" }
    $rc = $LASTEXITCODE
} catch {
    Say $_.Exception.Message
} finally {
    Say "exit $rc; end $((Get-Date).ToString('HH:mm:ss')); seconds $([int]((Get-Date)-$started).TotalSeconds)"
}
exit $rc
