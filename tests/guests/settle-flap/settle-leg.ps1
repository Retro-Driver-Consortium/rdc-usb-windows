# One task 11.40-R or 11.41-R reading under guestq. Use -Print to show the invocation.
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [ValidateSet('xp', '98se')][string]$Guest,
    [Parameter(Mandatory = $true, Position = 1)]
    [ValidateSet('a', 'b', 'c', 'd')][string]$Leg,
    [Parameter(Position = 2)][string]$Bases = $env:SETTLE_BASES,
    [Parameter(Position = 3)][string]$Work = $env:SETTLE_WORK,
    [Parameter(Position = 4)][string]$Python = $env:SETTLE_PYTHON,
    [Parameter(Position = 5)][string]$Qemu = $env:SETTLE_QEMU,
    [int]$Port = $env:GUESTQ_PORTBASE,
    [switch]$Journal,
    [switch]$Print
)
$ErrorActionPreference = 'Stop'
$start = Get-Date
$id = if ($env:GUESTQ_ID) { $env:GUESTQ_ID } else { "wi-settle-r-$Guest-$Leg" }
if ($id -notmatch '^[a-zA-Z0-9_.-]{1,96}$' -or $id -in '.', '..') { throw 'Invalid run ID' }
$logs = Join-Path $PSScriptRoot 'logs'
$log = Join-Path $logs "$id.log"

function Say([string]$line) {
    Write-Host $line
    if (!$Print) { Add-Content -LiteralPath $log -Encoding ascii -Value $line }
}

$rc = 4
try {
    if (!$Print) { New-Item -ItemType Directory -Force -Path $logs | Out-Null }
    $paths = Join-Path $PSScriptRoot 'paths.psd1'
    if (Test-Path -LiteralPath $paths -PathType Leaf) {
        $hostPaths = Import-PowerShellDataFile -LiteralPath $paths
        if (!$Bases) { $Bases = $hostPaths.Bases }
        if (!$Work) { $Work = $hostPaths.Work }
        if (!$Python) { $Python = $hostPaths.Python }
        if (!$Qemu) { $Qemu = $hostPaths.Qemu }
    }
    if (!$Bases -or !$Work -or !$Python -or !$Qemu -or !$Port) {
        throw 'Supply bases, work, Python, QEMU and the assigned QMP port'
    }
    $base = Join-Path $Bases $(if ($Guest -eq 'xp') { 'winxp-base.qcow2' } else { 'win98-clean.qcow2' })
    $package = Join-Path $PSScriptRoot 'pkg'
    $rig = Join-Path $PSScriptRoot 'tests\guests\settle-flap\run_settle.py'
    if (!(Test-Path -LiteralPath $rig -PathType Leaf)) {
        $rig = Join-Path $PSScriptRoot 'guests\settle-flap\run_settle.py'
    }
    $e0cm = Join-Path $PSScriptRoot 'E0CM.EXE'
    $workId = Join-Path $Work $id
    $argv = @('-B', '-u', $rig, '--guest', $Guest, '--leg', $Leg, '--base', $base,
        '--work', $workId, '--package', $package, '--e0cm', $e0cm, '--qemu', $Qemu, '--port', "$Port")
    $need = @($base, $rig, $e0cm, $Python, $Qemu, (Join-Path $package 'tools\rdcuinst\RDCUINST.EXE'))
    if ($Journal) {
        if ($Guest -ne 'xp') { throw 'The journal reading requires XP' }
        $prime = Join-Path $PSScriptRoot 'prime-pkg'
        $floppy = Join-Path $PSScriptRoot 'WFJREAD.IMG'
        foreach ($file in @($floppy, (Join-Path $prime 'tools\rdcuinst\RDCUINST.EXE'))) {
            if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing journal input $file" }
        }
        $argv += @('--prime-package', $prime, '--floppy', $floppy)
    }
    if ($Guest -eq '98se') {
        $cd = Join-Path $Bases 'win98se-4.10.2222.iso'
        $argv += @('--cdrom', $cd)
        $need += $cd
    }
    Say "$id start; results in $(Join-Path $workId $Guest)"
    Say ($Python + ' ' + ($argv -join ' '))
    if ($Print) {
        $rc = 0
    } else {
        foreach ($file in $need) {
            if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file" }
        }
        $temp = Join-Path $workId 'tmp'
        New-Item -ItemType Directory -Force -Path $temp | Out-Null
        $env:TEMP = $env:TMP = $temp
        $ErrorActionPreference = 'Continue'
        & $Python @argv 2>&1 | ForEach-Object { Say "$_" }
        $rc = $LASTEXITCODE
        $ErrorActionPreference = 'Stop'
    }
} catch {
    Say $_.Exception.Message
} finally {
    $end = Get-Date
    Say "exit $rc; end $($end.ToString('HH:mm:ss')); seconds $([int]($end - $start).TotalSeconds)"
}
exit $rc
