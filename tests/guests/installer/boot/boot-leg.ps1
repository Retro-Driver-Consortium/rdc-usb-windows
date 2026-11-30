# One guestq feature run. The stage folder has the same layout on both hosts.
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [ValidateSet('convert-2000', 'convert-xp', 'convert-2003', 'convert-xp64', 'convert-2003x64',
                 'folder-xp', 'floppy-xp', 'f6-xp',
                 'ntsetup-nt4-ehci', 'ntsetup-nt4-xhci', 'ntsetup-nt35-ehci', 'ntsetup-nt351-ehci')]
    [string]$Leg,
    [string]$Stage,
    [string]$Rig = $env:GR1_RIG,
    [string]$Package = $env:GR1_PACKAGE,
    [string]$Work = $env:GR1_WORK,
    [string]$Base = $env:GR1_BASE,
    [string]$BaseDir = $env:GR1_BASES,
    [string]$Python = $env:GR1_PYTHON,
    [string]$Qemu = $env:GR1_QEMU,
    [string]$Tool = $env:GR1_TOOL,
    [string]$Probe = $env:GR1_PROBE,
    [string]$PrepOverlay,
    [string]$Cd,
    [string]$Floppy,
    [string[]]$SetupDisks = @(),
    [ValidateSet('qwerty', 'dvorak')][string]$Layout = $env:GR1_LAYOUT,
    [int]$Port = $env:GUESTQ_PORTBASE,
    [switch]$KeepRun,
    [switch]$Print
)
$ErrorActionPreference = 'Stop'
$start = Get-Date
if (!$Stage) { $Stage = $PSScriptRoot }
$system = ($Leg -split '-', 2)[1]
$feature = ($Leg -split '-', 2)[0]
$amd64 = $system -in 'xp64', '2003x64'
if ($feature -eq 'ntsetup') { $system, $controller = $system -split '-', 2 }
if (!$Rig) { $Rig = Join-Path $Stage 'rig\tests\guests\installer\boot\run_boot.py' }
if (!$Package) { $Package = Join-Path $Stage 'pkg' }
if (!$Tool) { $Tool = Join-Path $Stage 'tool\x86\RDCUDEV.EXE' }
if (!$Probe) {
    $width = if ($amd64) { 'amd64' } else { 'x86' }
    $Probe = Join-Path $Stage "tool\$width\RDCUREAD.EXE"
}
if (!$Cd -and $feature -eq 'f6') {
    $Cd = if ($env:GR1_CD) { $env:GR1_CD } else { Join-Path $Stage 'media\xp-rtm-x86.iso' }
}
if (!$Floppy -and $feature -eq 'f6') {
    $Floppy = if ($env:GR1_FLOPPY) { $env:GR1_FLOPPY } else { Join-Path $Stage 'media\RDCUX86.IMG' }
}
if (!$Port) { $Port = 48940 }
if (!$Layout) { $Layout = if ($system -in '2000', 'xp64') { 'dvorak' } else { 'qwerty' } }
if (!$Work) { $Work = Join-Path $Stage 'work' }
if (!$Python) { $Python = 'python.exe' }
if (!$Qemu) { $Qemu = 'qemu-system-x86_64.exe' }
if (!$Base -and $feature -notin 'f6', 'ntsetup') {
    if (!$BaseDir) { throw 'Set -Base or -BaseDir (GR1_BASE or GR1_BASES)' }
    $image = switch ($Leg) {
        'convert-2000' { 'win2k-clean.qcow2' }
        'convert-xp' { 'winxp-rtm-x86.qcow2' }
        'convert-2003' { 'win2003-rtm-x86.qcow2' }
        'convert-xp64' { 'winxp64-base.qcow2' }
        'convert-2003x64' { 'ws2003x64-base.qcow2' }
        default { 'winxp-sp2-x86.qcow2' }
    }
    $Base = Join-Path $BaseDir $image
}
$id = if ($env:GUESTQ_ID) { $env:GUESTQ_ID } else { "$Leg-$($start.ToString('yyyyMMdd-HHmmss-fff'))" }
if ($id -notmatch '^[a-zA-Z0-9_.-]{1,96}$' -or $id -in '.', '..') { throw 'Invalid run ID' }
$run = Join-Path $Work $id
$guestWork = Join-Path $run 'guest'
$logs = Join-Path $Stage 'logs'
$log = Join-Path $logs "$id.log"
$saved = Join-Path (Join-Path $Stage 'results') $id
function Say([string]$line) {
    Write-Host $line
    if (!$Print) { Add-Content -LiteralPath $log -Encoding ascii -Value $line }
}
$argv = @('-u', $Rig, $feature, '--system', $system, '--package', $Package,
          '--work', $guestWork, '--qemu', $Qemu, '--port', $Port, '--layout', $Layout)
$need = @($Rig, (Join-Path $Package 'SHA256.TXT'))
if ($feature -eq 'ntsetup') {
    if (!$Cd) { throw 'NT Setup requires the matching Windows CD with -Cd' }
    if ($system -ne 'nt4' -and !$SetupDisks) { throw 'NT 3.5 and 3.51 require -SetupDisks in boot order' }
    $argv += @('--cd', $Cd, '--controller', $controller, '--timeout', 1800, '--stale', 120)
    $need += $Cd
    if ($Floppy) {
        $argv += @('--floppy', $Floppy)
        $need += $Floppy
    }
    if ($SetupDisks) {
        $argv += @('--setup-disks') + $SetupDisks
        $need += $SetupDisks
    }
} elseif ($feature -eq 'f6') {
    $argv += @('--cd', $Cd, '--floppy', $Floppy, '--timeout', 6000, '--stale', 900)
    $need += @($Cd, $Floppy)
} else {
    $argv += @('--base', $Base, '--tool', $Tool)
    $need += @($Base, $Tool)
    if ($feature -eq 'convert') {
        $argv += @('--probe', $Probe)
        if ($system -eq '2003x64' -and !$PrepOverlay) {
            throw 'Server 2003 x64 conversion requires -PrepOverlay'
        }
        if ($PrepOverlay) {
            $argv += @('--prep-overlay', $PrepOverlay)
            $need += $PrepOverlay
        }
        $need += @($Probe, (Join-Path $Package 'BOOT\CONVERT\RDCUBOOT.EXE'))
        if ($amd64) { $need += Join-Path $Package 'BOOT\CONVERT\X64\RDCUBOOT.EXE' }
        if ($Cd) {
            $argv += @('--cd', $Cd)
            $need += $Cd
        }
    } else {
        $argv += @('--target', 'xp')
        $need += @((Join-Path $Package 'INSTALL.BAT'), (Join-Path $Package 'tools\rdcuinst\RDCUINST.EXE'))
    }
}
$rc = 4
$ownedRun = $null
try {
    if (!$Print) { New-Item -ItemType Directory -Force -Path $logs | Out-Null }
    Say "start $($start.ToString('HH:mm:ss')); leg $Leg; id $id; port $Port"
    Say ('rig: ' + $Python + ' ' + ($argv -join ' '))
    if ($Print) { $rc = 0 } else {
        foreach ($file in $need) {
            if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file" }
        }
        $Python = (Get-Command -Name $Python -CommandType Application | Select-Object -First 1).Source
        $argv[$argv.IndexOf('--qemu') + 1] = (Get-Command -Name $Qemu -CommandType Application | Select-Object -First 1).Source
        New-Item -ItemType Directory -Path $saved | Out-Null
        $ownedRun = (New-Item -ItemType Directory -Path $run).FullName
        # Windows PowerShell wraps native stderr in error records. Preserve the native exit code.
        $ErrorActionPreference = 'Continue'
        & $Python @argv 2>&1 | ForEach-Object { Say "$_" }
        $rc = $LASTEXITCODE
        $ErrorActionPreference = 'Stop'
    }
} catch {
    Say ('not runnable: ' + $_.Exception.Message)
} finally {
    if ($ownedRun) {
        $evidence = Join-Path (Join-Path $ownedRun 'guest') $(if ($feature -eq 'f6') { "$system-install" } else { $feature })
        try {
            if (Test-Path -LiteralPath $evidence -PathType Container) {
                Get-ChildItem -LiteralPath $evidence -File |
                    Where-Object { $_.Extension -in '.json', '.log', '.txt', '.err', '.out', '.png', '.ppm' } |
                    Copy-Item -Destination $saved
                $screens = Join-Path $evidence 'screens'
                if (Test-Path -LiteralPath $screens -PathType Container) {
                    Copy-Item -LiteralPath $screens -Destination $saved -Recurse
                }
            }
            if ($KeepRun -or ($feature -eq 'convert' -and $rc -ne 0)) {
                Say "retained run files: $ownedRun"
            } else {
                $target = (Resolve-Path -LiteralPath $ownedRun).ProviderPath
                $parent = (Resolve-Path -LiteralPath $Work).ProviderPath
                if ($target -ne (Join-Path $parent $id)) { throw "Unexpected cleanup path: $target" }
                Remove-Item -LiteralPath $target -Recurse -Force
            }
        } catch {
            Say ('Evidence preservation or cleanup failed: ' + $_.Exception.Message)
            if ($rc -eq 0) { $rc = 2 }
        }
    }
    $end = Get-Date
    Say "exit $rc; end $($end.ToString('HH:mm:ss')); seconds $([int]($end - $start).TotalSeconds)"
}
exit $rc
