# Copy beside rig/, pkg/, x98/, tool/, seeds/ and fixtures/ in the stage.
param([string]$Leg, [string]$PkgTag, [switch]$Print,
      [ValidateSet('', 'local', 'box3')][string]$Placement = '')
$ErrorActionPreference = 'Stop'
$started = Get-Date
$stage = $PSScriptRoot
$siteFile = $env:RDCU_X98_SITE
$showStage = $stage
$standalonePlacement = @{ 'local' = 'local'; 'box3' = 'remote-tcg'; 'box2' = 'box2' }
$gatePlacement = $null
if ($Placement -and -not $Print) { throw '-Placement is for -Print' }
$guests = Join-Path $stage 'rig\tests\guests'
$here = Join-Path $guests 'upgrade\x98'
$id = if ($env:GUESTQ_ID) { $env:GUESTQ_ID } else { 'print' }
if ($id -notmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*$' -or $id.EndsWith('.')) {
    throw 'Invalid GUESTQ_ID'
}
$log = Join-Path $stage "logs\$id.log"
if (-not $Print) {
    New-Item -Force -ItemType Directory (Split-Path $log) | Out-Null
}
function Say([string]$Text) {
    Write-Output $Text
    if (-not $Print) { Add-Content -LiteralPath $log -Encoding ascii -Value $Text }
}
function End([int]$Code) {
    $now = Get-Date
    Say ('exit {0}; end {1}; seconds {2}' -f $Code, $now.ToString('HH:mm:ss'), [int]($now - $started).TotalSeconds)
    exit $Code
}
function Read-SiteJson([string]$Path) {
    try {
        $raw = Get-Content -LiteralPath $Path -Raw -Encoding UTF8
    } catch {
        throw "cannot read site JSON: $_"
    }
    if ($raw -notmatch '^[ \t\r\n]*\{') { throw 'site JSON must contain an object' }
    # Windows PowerShell accepts unquoted keys, single quotes and non-JSON numbers.
    # Check tokens here and let ConvertFrom-Json check the object structure.
    $tokens = @'
(?x)
\A(?>
    [ \t\r\n{}\x5b\x5d:]
  | , (?! [ \t\r\n]* [}\x5d] )
  | " (?> [^"\\\x00-\x1f] | \\ (?: ["\\/bfnrt] | u[0-9a-fA-F]{4} ) )* "
  | (?: true | false | null | -?(?:0|[1-9][0-9]*)(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)? )
    (?= [ \t\r\n]* [,}\x5d] )
)*\z
'@
    if ($raw -cnotmatch $tokens) { throw 'site JSON contains invalid syntax' }
    try {
        ConvertFrom-Json -InputObject $raw
    } catch {
        throw "cannot parse site JSON: $_"
    }
}
function Read-SitePath($Settings, [string]$Key, [string]$Prefix = '') {
    if ($Settings -is [pscustomobject]) {
        $property = $Settings.PSObject.Properties[$Key]
        if ($property -and $property.Value -is [string] -and
            -not [string]::IsNullOrWhiteSpace($property.Value)) {
            return $property.Value
        }
    }
    throw "site JSON requires a path in $Prefix$Key"
}
function Assert-OrdinaryPath([System.IO.DirectoryInfo]$Folder) {
    for ($item = $Folder; $item; $item = $item.Parent) {
        if ((Get-Item -LiteralPath $item.FullName -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw "Reparse point at $($item.FullName)"
        }
    }
}
function Assert-SafeRun([System.IO.DirectoryInfo]$Folder, [string]$Work) {
    $root = [IO.Path]::GetFullPath($Work).TrimEnd('\')
    if ($Folder.Parent.FullName -ne $root) { throw "Run is outside $root" }
    Assert-OrdinaryPath $Folder
    $pending = New-Object 'System.Collections.Generic.Stack[System.IO.DirectoryInfo]'
    $pending.Push($Folder)
    while ($pending.Count) {
        foreach ($item in (Get-ChildItem -LiteralPath ($pending.Pop()).FullName -Force)) {
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Reparse point at $($item.FullName)"
            }
            if ($item.PSIsContainer) { $pending.Push($item) }
        }
    }
}
function Sweep-StaleRuns([string]$Work) {
    if (-not (Test-Path -LiteralPath $Work -PathType Container)) { return }
    Assert-OrdinaryPath (Get-Item -LiteralPath $Work -Force)
    $cutoff = [DateTime]::UtcNow.AddHours(-2)
    foreach ($folder in (Get-ChildItem -LiteralPath $Work -Directory -Force)) {
        if ($folder.CreationTimeUtc -ge $cutoff -or
            ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint)) { continue }
        $marker = Get-Item -LiteralPath (Join-Path $folder.FullName 'x98upg.owner') -Force -ErrorAction SilentlyContinue
        if (-not $marker -or $marker.PSIsContainer -or $marker.CreationTimeUtc -ge $cutoff -or
            ($marker.Attributes -band [IO.FileAttributes]::ReparsePoint)) { continue }
        try {
            $handle = [IO.File]::Open($marker.FullName, 'Open', 'Read', 'None')
        } catch [System.IO.IOException] {
            # The owning wrapper holds this file open for the run.
            continue
        }
        try {
            $reader = New-Object System.IO.StreamReader($handle)
            try { $owner = $reader.ReadToEnd() } finally { $reader.Dispose() }
        } finally {
            $handle.Dispose()
        }
        if ($owner -cne $folder.Name) { continue }
        try {
            Assert-SafeRun $folder $Work
            Remove-Item -LiteralPath $folder.FullName -Recurse -Force
            Say "Removed stale run $($folder.Name)"
        } catch {
            Say "Kept stale run $($folder.Name): $_"
        }
    }
}
try {
    $policyPath = Join-Path $guests 'placement.json'
    if (-not (Test-Path -LiteralPath $policyPath -PathType Leaf)) {
        Say "Blocked: missing placement policy $policyPath"
        End 4
    }
    $policy = Read-SiteJson $policyPath
    $definitions = Get-Content -LiteralPath "$here\legs.json" -Raw | ConvertFrom-Json
    $entry = $definitions.PSObject.Properties[$Leg]
    if (-not $entry -or $PkgTag -notmatch '^[A-Za-z0-9][A-Za-z0-9_-]{0,39}$') {
        Say 'Unknown leg or invalid package tag'
        End 4
    }
    $definition = $entry.Value
    $guest = $definition.guest
    $cd = $null
    if ($siteFile -or $env:RDCU_X98_WORK) {
        try {
            if ([string]::IsNullOrWhiteSpace($siteFile)) { throw 'RDCU_X98_SITE is required' }
            if ([string]::IsNullOrWhiteSpace($env:RDCU_X98_WORK)) { throw 'RDCU_X98_WORK is required' }
            $site = Read-SiteJson $siteFile
            if ($site.PSObject.Properties['placement']) {
                $gatePlacement = Read-SitePath $site 'placement'
                if ($gatePlacement -cnotin $policy.accelerators.PSObject.Properties.Name) {
                    throw "unknown placement '$gatePlacement'"
                }
                $machine = Read-SitePath $site 'queue_machine'
                if ($env:GUESTQ_MACHINE -cne $machine) {
                    throw 'site JSON must match the gate placement and queue machine'
                }
            } elseif ($env:GUESTQ_MACHINE -notin @('local', 'box3')) {
                throw 'GUESTQ_MACHINE must be box3 or local'
            }
            $python = Read-SitePath $site 'python'
            $qemu = if ($gatePlacement -eq 'box2' -and $definition.uas_fixture -eq 'storejet') {
                Read-SitePath $site 'qemu_storejet'
            } else { Read-SitePath $site 'qemu' }
            $bases = Read-SitePath $site 'bases'
            $work = [IO.Path]::GetFullPath($env:RDCU_X98_WORK)
            if ($definition.cd) {
                $cd = Read-SitePath $site.isos $guest 'isos.'
                if (-not [IO.Path]::IsPathRooted($cd)) { $cd = [IO.Path]::Combine($bases, $cd) }
            }
        } catch {
            Say "Blocked: RDCU_X98_SITE '$siteFile': $_"
            End 4
        }
    }
    if (-not $gatePlacement) {
        $machine = 'local'
        $stagePrefix = $stage.TrimEnd('\') + '\'
        foreach ($root in $policy.x98_standalone_roots.PSObject.Properties) {
            if ($stagePrefix.StartsWith($root.Value + '\', [StringComparison]::OrdinalIgnoreCase)) {
                $machine = $root.Name
                break
            }
        }
        if ($machine -eq 'box2' -and ($siteFile -or -not $Print)) {
            Say 'Blocked: the box2 stage requires a gate site with placement and queue_machine'
            End 4
        }
        if ($siteFile) {
            $machine = $env:GUESTQ_MACHINE
        } elseif ($Placement) {
            $machine = $Placement
            $showStage = if ($machine -eq 'box3') {
                "$($policy.x98_standalone_roots.box3)\scratch\x98upg\stage"
            } else { 'E:\rdc-usb-scratch\x98upg\stage' }
        }
        $remoteRoot = $policy.x98_standalone_roots.$machine
    }
    if (-not $Print -and (!$env:GUESTQ_ID -or $env:GUESTQ_MACHINE -ne $machine -or
                          (!$gatePlacement -and $definition.machine -ne $machine))) {
        Say "A guest queue job on $($definition.machine) is required for $Leg"
        End 4
    }
    $effectivePlacement = if ($gatePlacement) { $gatePlacement } else { $standalonePlacement[$machine] }
    if (-not $siteFile -and $remoteRoot) {
        $work = "$remoteRoot\vm\x98upg"
        $bases = "$remoteRoot\bases"
        $python = "$remoteRoot\tools\python\python.exe"
        $qemu = "$remoteRoot\tools\qemu\qemu-system-x86_64.exe"
    } elseif (-not $siteFile) {
        $work = 'E:\rdc-usb-vm\x98upg'
        $bases = "$work\bases"
        $python = 'C:\Users\yeokm1\scoop\apps\python\current\python.exe'
        $qemu = 'C:\Users\yeokm1\scoop\apps\qemu\current\qemu-system-x86_64.exe'
    }
    if ($definition.uas_fixture -eq 'storejet' -and -not $siteFile) {
        $qemu = if ($remoteRoot) {
            "$remoteRoot\vm\qemu-models\rdc-models2\qemu-system-x86_64.exe"
        } else { 'E:\rdc-usb-vm\qemu-models\rdc-models2\bin\qemu-system-x86_64.exe' }
    }
    $resolverPython = $python
    if (-not (Test-Path -LiteralPath $resolverPython -PathType Leaf)) {
        if (-not $Print) {
            Say "Blocked: missing $resolverPython"
            End 4
        }
        $resolverPython = (Get-Command python -CommandType Application | Select-Object -First 1).Source
    }
    $resolve = @('-B', (Join-Path $guests 'qemuguest.py'), '--placement-accel',
                 $effectivePlacement, $guest, $Leg)
    if ($siteFile) { $resolve += $siteFile }
    $accel = & $resolverPython @resolve
    if ($LASTEXITCODE -ne 0) {
        Say "Blocked: $accel"
        End 4
    }
    $env:RDCU_QEMU_ACCEL = $accel
    $wide = $guest -in @('764', '1064')
    $arch = if ($wide) { 'amd64' } else { 'x86' }
    $worker = if ($wide) { 'work64.exe' } else { 'work86.exe' }
    $probe = if ($wide) { 'probe64.exe' } else { 'probe86.exe' }
    $tree = if ($guest -in @('98se', 'me')) { 'E0CM.EXE' } else { "tool\$arch\RDCUDEV.EXE" }
    $window = if ($wide) { 'RDCUWZ64.EXE' } else { 'RDCUWIZ.EXE' }
    $pkg = "$showStage\pkg\$PkgTag"
    $base = "$bases\$($definition.base)"
    $seed = "$showStage\seeds\$guest.qcow2"
    $port = if ($env:GUESTQ_PORTBASE) { [int]$env:GUESTQ_PORTBASE } else { 47100 }
    $run = "$work\$id"
    $runner = "$showStage\rig\tests\guests\upgrade\x98\run_leg.py"
    $invoke = @('-B', '-u', $runner, $Leg, '--base', $base, '--package', $pkg,
                '--x98', "$showStage\x98", '--probe', "$showStage\tool\$probe", '--tree', "$showStage\$tree",
                '--seed', $seed, '--fixtures', "$showStage\fixtures", '--work', $run,
                '--qemu', $qemu, '--port', "$port")
    if (-not $siteFile -and $definition.cd) { $cd = "$bases\$($definition.cd)" }
    if ($cd) { $invoke += @('--cd', $cd) }
    # Snapshot-resume (task 11.61): RDCU_X98_SNAP names a folder that keeps a snapshot of the leg's
    # working folder after each clean boot (outside the run folder, which is deleted at the end);
    # RDCU_X98_RESUME_STORE and RDCU_X98_RESUME_TAG resume from the snapshots an earlier run kept.
    if ($env:RDCU_X98_SNAP) {
        $invoke += @('--snap-dir', (Join-Path ([IO.Path]::GetFullPath($env:RDCU_X98_SNAP)) $id))
    }
    if ($env:RDCU_X98_RESUME_STORE -or $env:RDCU_X98_RESUME_TAG) {
        if (-not $env:RDCU_X98_RESUME_STORE -or -not $env:RDCU_X98_RESUME_TAG) {
            throw 'RDCU_X98_RESUME_STORE and RDCU_X98_RESUME_TAG go together'
        }
        $invoke += @('--resume-store', [IO.Path]::GetFullPath($env:RDCU_X98_RESUME_STORE),
                     '--resume-from', $env:RDCU_X98_RESUME_TAG)
    }
    $queuedPlacement = if ($gatePlacement -and "x98-$Leg" -cin $site.placement_overrides) {
        $gatePlacement
    } else { $definition.machine }
    Say ("{0} {1} {2} (queued placement {3})" -f $Leg, $PkgTag, $machine, $queuedPlacement)
    Say ('"{0}" {1}' -f $python, (($invoke | ForEach-Object { '"' + $_ + '"' }) -join ' '))
    if ($Print) { End 0 }
    Sweep-StaleRuns $work
    $need = @($runner, $python, $qemu, (Join-Path (Split-Path $qemu) 'qemu-img.exe'), $base,
              "$showStage\x98\INSTALL.BAT", "$showStage\$tree", "$showStage\tool\$probe",
              $seed, "$showStage\seeds\$guest.json", "$pkg\SETUP.EXE",
              "$pkg\tools\rdcuinst\$window", "$showStage\fixtures\uas.img",
              "$showStage\fixtures\bot.img", "$showStage\fixtures\evidence.img")
    $need += @("$showStage\tool\x98hb.exe", "$showStage\tool\$worker")
    $observer = if ($wide) { 'x98tree64.exe' } else { 'x98tree.exe' }
    $need += "$showStage\tool\$observer"
    if ($guest -eq 'xp') { $need += "$showStage\tool\xpsign.exe" }
    if ($cd) { $need += $cd }
    if ($wide) { $need += @("$showStage\x98\nt-x64\xhci98-test.cer", "$pkg\nt-x64\rdcutest.cer") }
    foreach ($path in $need) {
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            Say "Blocked: missing $path"
            End 4
        }
    }
    if (-not (Test-Path -LiteralPath "$pkg\PACKAGE.TXT" -PathType Leaf) -and
        -not (Test-Path -LiteralPath "$pkg\SHA256.TXT" -PathType Leaf)) {
        Say "Blocked: package has no manifest in $pkg"
        End 4
    }
    $keep = "$stage\results\$id"
    if ((Test-Path -LiteralPath $run) -or (Test-Path -LiteralPath $keep)) {
        Say "Blocked: output already exists for $id"
        End 4
    }
    $code = 1
    $folder = New-Item -ItemType Directory -Path $run
    $marker = Join-Path $folder.FullName 'x98upg.owner'
    $handle = [IO.File]::Open($marker, 'CreateNew', 'Write', 'None')
    try {
        $bytes = [Text.Encoding]::ASCII.GetBytes($id)
        $handle.Write($bytes, 0, $bytes.Length)
        $handle.Flush()
        # Native stderr becomes a PowerShell error record on this host.
        $ErrorActionPreference = 'Continue'
        & $python @invoke 2>&1 | ForEach-Object { Say "$_" }
        $code = [int]$LASTEXITCODE
    } finally {
        $ErrorActionPreference = 'Stop'
        try {
            Assert-SafeRun $folder $work
            New-Item -ItemType Directory -Path $keep -Force | Out-Null
            Get-ChildItem -LiteralPath $run -File | Where-Object { $_.Extension -in '.json', '.log', '.txt', '.err', '.out' -or
                $_.Name -cmatch '^(challenge\.bin|(?:M0B|(?:P0|A1)[UB])\.BIN\.disk)$' } |
                Copy-Item -Destination $keep
            foreach ($child in 'logs', 'screens') {
                if (Test-Path -LiteralPath "$run\$child") {
                    Copy-Item -LiteralPath "$run\$child" -Destination $keep -Recurse
                }
            }
        } finally {
            $handle.Dispose()
        }
        Remove-Item -LiteralPath $folder.FullName -Recurse -Force
    }
    if ($code -notin 0, 1, 2, 4 -or -not (Test-Path -LiteralPath "$keep\result.json")) { $code = 1 }
    End $code
} catch {
    Say "RIG $_"
    End 1
}
