# test-checks.ps1 - self-tests of the build's checks: the exit of roadmap
# Phase 0, that an import or a VxD service call planted outside a binary's
# list, or a byte of 0x80 or above planted in a source file, stops the build;
# and the cases around them that each check must catch or let through.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File tests\test-checks.ps1
#       [-WorkDir <scratch directory>] [-Keep] [-DownloadsOnly]
# -Shard i/N selects independent fixture groups. -CaseInventory prints case IDs.
# -DownloadsOnly runs the package/download fixtures without other checks.
#
# Each case builds a scratch tree: a copy of the build's scripts and
# .gitignore, a README in each source folder, a git repository around it with
# those files added to its index, and the planted fault. It then runs that
# tree's scripts\build.ps1 (or one check) on it and reads the exit code and
# the output. The repository itself is never written to. The trees go in a
# folder of this run's own, made new under -WorkDir (or %TEMP%), and only
# that folder is removed afterwards: nothing else under -WorkDir is touched.
#
# Exit 0 when every case behaved as expected, 1 otherwise.

[CmdletBinding()]
param(
    # Where this run makes its own folder for the scratch trees. Default:
    # %TEMP%.
    [string]$WorkDir = "",
    # Keep the scratch trees for reading after the run.
    [switch]$Keep,
    [switch]$DownloadsOnly,
    [string]$Shard = "",
    [switch]$CaseInventory,
    # The most processes a case may start beside this one: 1 runs the builds on several processes at one process
    # (the release cut gives the shards one and runs the cases that use several processes in a phase of their own, -Shard 5/100 with two workers).
    [int]$Workers = 2
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
function Write-CheckCaseInventory {
    if ($Shard -ne "" -or $DownloadsOnly) { throw "-CaseInventory enumerates the complete suite." }
    $tokens = $null
    $parseErrors = $null
    $ast = [System.Management.Automation.Language.Parser]::ParseFile($PSCommandPath, [ref]$tokens, [ref]$parseErrors)
    if ($parseErrors.Count) { throw "Cannot enumerate cases in a script with parse errors." }
    $counts = @{}
    foreach ($token in $tokens) {
        if ($token.Kind -eq 'Comment' -and $token.Text -match '^# Case count: ([0-9]+)$') {
            $counts[$token.Extent.EndLineNumber + 1] = [int]$Matches[1]
        }
    }
    $commands = $ast.FindAll({
        param($node)
        $node -is [System.Management.Automation.Language.CommandAst] -and
            $node.GetCommandName() -in @('Select-CheckGroup', 'Test-Case', 'Test-Fact')
    }, $true)
    $group = -1
    foreach ($call in $commands) {
        $line = $call.Extent.StartLineNumber
        if ($call.GetCommandName() -eq 'Select-CheckGroup') {
            $group = [int]$call.CommandElements[1].Value
        } elseif ($group -ge 0) {
            # Cases in loops or alternate paths declare their multiplicity
            # for a successful whole run next to the call site.
            $count = if ($counts.ContainsKey($line)) { $counts[$line] } else { 1 }
            for ($i = 1; $i -le $count; $i++) { Write-Host "CASE $group.${line}.$i" }
        }
    }
}
if ($CaseInventory) {
    Write-CheckCaseInventory
    exit 0
}
Import-Module (Join-Path $PSScriptRoot "pe-fixture.psm1") -Force

$shardIndex = 0
$shardCount = 1
if ($Shard -ne "") {
    if ($DownloadsOnly -or $Shard -notmatch '^([1-9][0-9]*)/([1-9][0-9]*)$' -or
        [int]$Matches[1] -gt [int]$Matches[2]) {
        throw "-Shard expects i/N with 1 <= i <= N and runs the complete suite."
    }
    $shardIndex = [int]$Matches[1] - 1
    $shardCount = [int]$Matches[2]
}
$script:currentGroup = -1
$script:groupCases = @{}
function Select-CheckGroup([int]$Group) {
    $script:currentGroup = $Group
    return ($Group % $shardCount) -eq $shardIndex
}

$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "..")).Path
if ($WorkDir -eq "") { $WorkDir = [System.IO.Path]::GetTempPath() }
if (-not (Test-Path -LiteralPath $WorkDir -PathType Container)) { New-Item -ItemType Directory -Path $WorkDir | Out-Null }
$WorkDir = (Resolve-Path -LiteralPath $WorkDir).Path
# The run's own folder, named so that no earlier run's and nothing of the
# caller's can be it. Everything this run writes is under it.
$runDir = Join-Path $WorkDir ("rdcu-checks-" + [guid]::NewGuid().ToString("N"))
if (Test-Path -LiteralPath $runDir) { Write-Host "ERROR: $runDir already exists; nothing was written."; exit 1 }
New-Item -ItemType Directory -Path $runDir | Out-Null
$powershell = (Get-Process -Id $PID).Path

# A folder where a fixture of an earlier layout of this script would have
# gone, straight under -WorkDir, with a file in it: it stands for what the
# caller keeps there, and must be there after the run. Made only if nothing
# is there already, and removed after the case that reads it.
$probeDir = Join-Path $WorkDir "01-clean"
$probeFile = Join-Path $probeDir "not-made-by-a-fixture.txt"
$probeMade = $false
if (-not (Test-Path -LiteralPath $probeDir)) {
    New-Item -ItemType Directory -Path $probeDir | Out-Null
    [System.IO.File]::WriteAllBytes($probeFile, [System.Text.Encoding]::ASCII.GetBytes("kept`r`n"))
    $probeMade = $true
}

$buildFiles = @("build-all.cmd", "build.ps1", "stepsched.ps1", "common.psm1", "check-text.ps1", "check-lists.ps1", "check-suites.py", "check-f6-oem.py", "check-imports.ps1",
                "check-settings.ps1", "check-names.ps1", "check-no-winwdm-ndis.ps1", "pe-imports.ps1", "names\kept.allow", "check-platform.ps1", "check-paths.ps1", "pe-paths.py", "paths\kept.allow", "check-keys.ps1",
                "check-arrival-sha.ps1", "refresh-arrival-sha.ps1", "arrival-sha.psm1", "check-wwinf.ps1", "check-driverver.ps1", "driverver.ps1", "check-version.ps1",
                "check-ehci-inf.ps1", "check-video-inf.ps1", "check-vmm-dynalinks.ps1", "release-command.ps1", "imports\README.md", "settings\README.md", "settings\exemptions.allow")

$script:failed = 0
$script:ran = 0
# The one reason a case may be skipped: Windows refuses a symbolic link to a
# shell without the privilege (scripts/release-cut.py accepts this text alone).
$script:PrivilegeSkip = "symbolic links need a privilege this shell lacks"
$script:caseNo = 0
$script:fixtures = @()

function Write-Text {
    # Fixture text is held to the rule it is checked by: ASCII, CRLF.
    param([string]$Path, [string[]]$Lines)
    $dir = Split-Path -Parent $Path
    if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }
    [System.IO.File]::WriteAllBytes($Path, [System.Text.Encoding]::ASCII.GetBytes((($Lines -join "`r`n") + "`r`n")))
}

function Write-Binary {
    param([string]$Path, [byte[]]$Bytes)
    $dir = Split-Path -Parent $Path
    if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }
    [System.IO.File]::WriteAllBytes($Path, $Bytes)
}

function Invoke-FixtureGit {
    param([string]$Fixture, [string[]]$Arguments)
    $out = & git -C $Fixture @Arguments
    if ($LASTEXITCODE -ne 0) { throw "git $($Arguments -join ' ') failed in $Fixture" }
    return (@($out) -join "`n")
}

function Copy-MmioInputs([string]$Fixture) {
    $scripts = Join-Path $Fixture "scripts"
    New-Item -ItemType Directory -Path $scripts -Force | Out-Null
    foreach ($file in @("check-mmio-width.ps1", "common.psm1", "build-ehci.ps1")) {
        Copy-Item -LiteralPath (Join-Path $repo "scripts/$file") -Destination $scripts
    }
    Import-Module (Join-Path $repo "scripts/common.psm1") -Force -Scope Local
    foreach ($file in (Get-EhciOwnStageFiles $repo)) {
        $relative = $file.FullName.Substring($repo.Length + 1)
        $target = Join-Path $Fixture $relative
        New-Item -ItemType Directory -Path (Split-Path -Parent $target) -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $target
    }
}

function New-Fixture {
    param([string]$Name)
    $script:caseNo++
    $fx = Join-Path $runDir ("{0:D2}-{1}" -f $script:caseNo, $Name)
    # Never written over: a path that is there already is not this run's.
    if (Test-Path -LiteralPath $fx) { throw "$fx already exists; it is not this run's to write over" }
    New-Item -ItemType Directory -Path $fx | Out-Null
    $script:fixtures += $fx
    # The build and its checks alone, not every script under scripts\: a case
    # proves what its own planted fault does, so nothing else in the tree may
    # decide its result.
    foreach ($f in $buildFiles) {
        $dest = Join-Path $fx "scripts\$f"
        $destDir = Split-Path -Parent $dest
        if (-not (Test-Path -LiteralPath $destDir)) { New-Item -ItemType Directory -Path $destDir | Out-Null }
        Copy-Item -LiteralPath (Join-Path $repo "scripts\$f") -Destination $dest
    }
    # The MMIO check needs staged WDM files. Keep them beside the build fixtures
    # so a fixture with an empty WDM tree still skips the WDM build steps.
    $mmioInputs = Join-Path $runDir "mmio-build-inputs"
    if (-not (Test-Path -LiteralPath $mmioInputs)) { Copy-MmioInputs $mmioInputs }
    Write-Text (Join-Path $fx "scripts/check-mmio-width.ps1") @(
        'param([string]$Root)',
        '& (Join-Path $Root "..\mmio-build-inputs\scripts\check-mmio-width.ps1")',
        'exit $LASTEXITCODE')
    # Fixtures for other checks may plant partial settings documentation.
    # The clean build supplies a complete generated reference below.
    Write-Text (Join-Path $fx "scripts/md2txt.py") @("print('fixture: no generated settings reference')")
    # First-arrival object validation has its own repository input.
    Write-Text (Join-Path $fx "scripts/check-arrival-evidence.py") @("print('fixture: no first-arrival catalog')")
    Write-Text (Join-Path $fx "scripts/arrival-installer/check-guard.py") @("print('fixture: no installer guard table')")
    # The exemption list's rows are the repository's own values; a scratch
    # tree reads none of them, so its list starts with the comments alone.
    $allow = Join-Path $fx "scripts\settings\exemptions.allow"
    Write-Text $allow @([System.IO.File]::ReadAllLines($allow) | Where-Object { $_.Trim() -eq "" -or $_.Trim().StartsWith("#") })
    # The names check's kept rows likewise: a full scan refuses a row that
    # matches nothing, and a scratch tree builds no rdcucm.sys.
    $kept = Join-Path $fx "scripts\names\kept.allow"
    Write-Text $kept @([System.IO.File]::ReadAllLines($kept) | Where-Object { $_.Trim() -eq "" -or $_.Trim().StartsWith("#") })
    # The path check's kept rows likewise.
    $kept = Join-Path $fx "scripts\paths\kept.allow"
    Write-Text $kept @([System.IO.File]::ReadAllLines($kept) | Where-Object { $_.Trim() -eq "" -or $_.Trim().StartsWith("#") })
    Copy-Item -LiteralPath (Join-Path $repo ".gitignore") -Destination (Join-Path $fx ".gitignore")
    Write-Text (Join-Path $fx "README.md") @("# fixture", "", "A scratch tree for the checks' self-tests.")
    Write-Text (Join-Path $fx "AGENTS.md") @("# fixture", "", "Tasks 0.1 and 0.2 are ticked.")
    Write-Text (Join-Path $fx "docs/roadmap.md") @("# fixture", "", "Tasks 0.1 and 0.2 are ticked.", "", "- [x] 0.1 a", "- [x] 0.2 b", "- [ ] 0.3 c", "", "## Open questions", "", "1. **One.** Open.")
    Write-Text (Join-Path $fx "docs/roadmap-release-2.md") @("# fixture, release 2", "", "- [ ] 1.1 d")
    foreach ($f in @("src/vxd", "src/wdm", "src/installer", "src/tree", "docs/using")) {
        Write-Text (Join-Path $fx "$f/README.md") @("# $f")
    }
    # The native NDIS check scans these folders; they are made empty, as a file
    # in them would be src/wdm source (only src/wdm's own README.md is not).
    foreach ($f in @("src/wdm/net/ndisn", "src/wdm/net/ndis5")) {
        New-Item -ItemType Directory -Path (Join-Path $fx $f) -Force | Out-Null
    }
    [void](Invoke-FixtureGit $fx @("init", "-q"))
    # Added to the index, so that a fault planted in one of these files is a
    # fault in a tracked file; a file written after this is untracked.
    [void](Invoke-FixtureGit $fx @("add", "-A"))
    return $fx
}

function Test-Tracked {
    param([string]$Fixture, [string]$Rel)
    return (Invoke-FixtureGit $Fixture @("ls-files", "--", $Rel)) -ne ""
}

# Each case runs its script in a runspace of this process, new for the case, so
# that no module, variable, preference or strict mode of one case reaches the
# next, instead of starting a PowerShell process of about a second a case.
# RDCU_CHECKS_CHILD=1 runs each case in a child process as before, for a
# comparison of the two, and the build scripts always run so. Only what the
# child's stdout would carry is read: the output, Write-Host text and
# warnings; errors are left out as stderr was.
function Format-ScriptCommand {
    param([string]$Path, [string[]]$Arguments)
    $text = New-Object System.Text.StringBuilder
    [void]$text.Append("& '" + $Path.Replace("'", "''") + "'")
    foreach ($a in $Arguments) {
        if ($a -cmatch '^-[A-Za-z][A-Za-z0-9]*$') { [void]$text.Append(" $a") }
        else { [void]$text.Append(" '" + $a.Replace("'", "''") + "'") }
    }
    return $text.ToString()
}

function Invoke-ScriptInProcess {
    param([string]$Path, [string[]]$Arguments)
    $state = [System.Management.Automation.Runspaces.InitialSessionState]::CreateDefault()
    $state.ExecutionPolicy = [Microsoft.PowerShell.ExecutionPolicy]::Bypass
    $runspace = [System.Management.Automation.Runspaces.RunspaceFactory]::CreateRunspace($state)
    $runspace.Open()
    $shell = [powershell]::Create()
    $shell.Runspace = $runspace
    try {
        $command = Format-ScriptCommand $Path $Arguments
        # The last object is the exit code; a terminating error is exit 1.
        [void]$shell.AddScript('$global:LASTEXITCODE = 0; try { ' + $command + ' 6>&1 3>&1 4>&1 5>&1 } catch { $global:LASTEXITCODE = 1 }; $global:LASTEXITCODE')
        $lines = New-Object System.Collections.Generic.List[string]
        $code = 1
        foreach ($o in @($shell.Invoke())) { if ($null -ne $o) { $lines.Add([string]$o) } }
        if ($lines.Count -gt 0) {
            $last = $lines[$lines.Count - 1]
            $lines.RemoveAt($lines.Count - 1)
            if (-not [int]::TryParse($last, [ref]$code)) { $lines.Add($last); $code = 1 }
        }
        return @{ Code = $code; Output = ($lines -join "`n") }
    } finally {
        $shell.Dispose()
        $runspace.Dispose()
    }
}

function Invoke-Script {
    # Returns @{ Code; Output }. Capture stderr only when requested:
    # Windows PowerShell 5.1 turns native stderr into error records.
    param([string]$Fixture, [string]$Script, [string[]]$Arguments = @(), [switch]$CaptureStderr)
    $path = Join-Path $Fixture "scripts\$Script"
    if ($Script -eq "make-packages.ps1" -and "-ClassDir" -notin $Arguments -and
        (Test-Path -LiteralPath "$Fixture-class" -PathType Container)) {
        $Arguments += @("-ClassDir", "$Fixture-class")
    }
    # A fixture supplies its own core with -CoreDir or has no core at all.
    $savedCoreRoot = $env:RDCU_CORE_ROOT
    $savedCoreDir = $env:RDCU_CORE_DIR
    try {
        $env:RDCU_CORE_ROOT = $null
        $env:RDCU_CORE_DIR = $null
        # The build scripts run native tools and children whose stderr a hosted
        # runspace turns into terminating errors under their own preference, so
        # they keep a process of their own. A build runs its steps one after
        # another here, as these cases were written for, unless a case names -Jobs.
        if ($Script -eq "build.ps1" -and "-Jobs" -notin $Arguments) { $Arguments = @("-Jobs", "1") + $Arguments }
        if ($CaptureStderr) {
            $ErrorActionPreference = "Continue"
            $out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $path -Root $Fixture @Arguments 2>&1
            return @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") }
        }
        if ($env:RDCU_CHECKS_CHILD -eq "1" -or $Script -match '^(build|rc-fixture)') {
            $out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $path -Root $Fixture @Arguments
            return @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") }
        }
        return Invoke-ScriptInProcess $path (@("-Root", $Fixture) + $Arguments)
    } finally {
        $env:RDCU_CORE_ROOT = $savedCoreRoot
        $env:RDCU_CORE_DIR = $savedCoreDir
    }
}

function Invoke-Build {
    param([string]$Fixture, [switch]$CaptureStderr)
    return Invoke-Script $Fixture "build.ps1" @("-SkipSelfTests") -CaptureStderr:$CaptureStderr
}

function Invoke-Imports {
    param([string]$Fixture)
    return Invoke-Script $Fixture "check-imports.ps1"
}

function Invoke-Settings {
    param([string]$Fixture)
    return Invoke-Script $Fixture "check-settings.ps1"
}

function Test-Case {
    # $Expect: "pass" (exit 0), or "fail" (exit not 0); every string in $Has
    # must appear in the output and none in $HasNot.
    # $SkipReason: the case could not run on this machine. It is written as a SKIP
    # line; only $script:PrivilegeSkip is a reason the release cut accepts, and any
    # other reason fails the run here too.
    param([string]$Name, $Result, [string]$Expect, [string[]]$Has = @(), [string[]]$HasNot = @(),
          [int]$CallLine = $MyInvocation.ScriptLineNumber, [string[]]$HasMatch = @(), [string]$SkipReason = "")
    $tag = ""
    if ($Shard -ne "") {
        $key = "$script:currentGroup.$CallLine"
        if (-not $script:groupCases.ContainsKey($key)) { $script:groupCases[$key] = 0 }
        $script:groupCases[$key]++
        $tag = "{0}.{1}" -f $key, $script:groupCases[$key]
    }
    if ($SkipReason -ne "") {
        if ($tag -ne "") { Write-Host ("SKIP {0}: {1}: {2}" -f $tag, $Name, $SkipReason) }
        else { Write-Host ("SKIP  {0}: {1}" -f $Name, $SkipReason) }
        if ($SkipReason -cne $script:PrivilegeSkip) { $script:ran++; $script:failed++; Write-Host ("FAIL  {0}: skipped for a reason no run accepts" -f $Name) }
        return
    }
    $script:ran++
    if ($tag -ne "") { Write-Host ("CASE {0}: {1}" -f $tag, $Name) }
    $why = @()
    if ($Expect -eq "pass" -and $Result.Code -ne 0) { $why += "expected exit 0, got $($Result.Code)" }
    if ($Expect -eq "fail" -and $Result.Code -eq 0) { $why += "expected a non-zero exit, got 0" }
    foreach ($h in $Has) { if (-not $Result.Output.Contains($h)) { $why += "output lacks '$h'" } }
    foreach ($h in $HasNot) { if ($Result.Output.Contains($h)) { $why += "output has '$h'" } }
    foreach ($pattern in $HasMatch) { if ($Result.Output -cnotmatch $pattern) { $why += "output does not match '$pattern'" } }
    if ($why.Count -eq 0) {
        Write-Host ("PASS  {0} (exit {1})" -f $Name, $Result.Code)
    } else {
        $script:failed++
        Write-Host ("FAIL  {0}: {1}" -f $Name, ($why -join "; "))
        foreach ($l in ($Result.Output -split "`n")) { Write-Host "      | $l" }
    }
}

function Test-Fact {
    # A precondition a case rests on, counted as a case of its own.
    param([string]$Name, [bool]$Condition)
    Test-Case $Name @{ Code = $(if ($Condition) { 0 } else { 1 }); Output = "" } "pass" -CallLine $MyInvocation.ScriptLineNumber
}

function Write-VerifierZip([string]$Tree, [string]$Zip, [switch]$KeepSums) {
    if (-not $KeepSums) { Write-TreeSums $Tree }
    $archive = [IO.Compression.ZipFile]::Open($Zip, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($file in Get-ChildItem -LiteralPath $Tree -Recurse -File) {
            $rel = $file.FullName.Substring($Tree.Length + 1).Replace('\', '/')
            [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $rel)
        }
    } finally { $archive.Dispose() }
}

function Invoke-DownloadVerifier([string]$InputDir, [string]$Destination, [string]$Version, [string]$Scope,
                                 [string]$SourceRoot = $repo, [switch]$Candidate) {
    $ErrorActionPreference = "Continue"
    $verifyArgs = @()
    if ($Candidate) { $verifyArgs += "--candidate" }
    $lines = & python -I -B (Join-Path $repo "scripts/verify-downloads.py") $InputDir $Destination --version $Version --release-scope $Scope --root $SourceRoot @verifyArgs 2>&1
    return @{ Code = $LASTEXITCODE; Output = ($lines -join "`n") }
}

if (Select-CheckGroup 44) {
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    Write-Text (Join-Path $runDir "docs/using/integrate.txt") @("Candidate integration guide.")
    foreach ($version in @("0.1.5.0", "0.1.8.0")) {
        $snapshot = Join-Path $repo "releases/$version"
        $inputDir = Join-Path $runDir "published-$version"
        [void](New-Item -ItemType Directory -Path $inputDir)
        $zip = Join-Path $inputDir "rdc-usb-windows-$version.zip"
        Write-VerifierZip $snapshot $zip -KeepSums
        # Case count: 2
        Test-Case "download verifier accepts the original $version integration guide" `
            (Invoke-DownloadVerifier $inputDir (Join-Path $runDir "checked-$version") $version "noboot") "pass"
        # Case count: 2
        Test-Case "download verifier requires the $version integration guide snapshot" `
            (Invoke-DownloadVerifier $inputDir (Join-Path $runDir "missing-guide-$version") $version "noboot" $runDir) "fail" `
            @("Missing historical INTEGRATE.TXT snapshot", $version)
        # Case count: 2
        Test-Case "candidate verifier checks the source guide against the original $version integration guide" `
            (Invoke-DownloadVerifier $inputDir (Join-Path $runDir "candidate-$version") $version "noboot" $runDir -Candidate) "fail" `
            @("INTEGRATE.TXT differs from", "docs", "using", "integrate.txt")
    }
}

if (Select-CheckGroup 39) {
    # The scan only needs filesystem fixtures.
    $fx = Join-Path $runDir "native-ndis"
    New-Item -ItemType Directory -Path (Join-Path $fx "scripts") -Force | Out-Null
    foreach ($name in @("check-no-winwdm-ndis.ps1", "pe-imports.ps1", "common.psm1")) {
        Copy-Item -LiteralPath (Join-Path $repo "scripts\$name") -Destination (Join-Path $fx "scripts")
    }
    $ndisn = Join-Path $fx "out/wdm/x86/release/ndisn"
    $inf = Join-Path $fx "src/wdm/net/ndisn/oemsetup.inf"
    $inf31 = Join-Path $fx "src/wdm/net/ndisn/oemsetup31.inf"
    $inf95 = Join-Path $fx "src/wdm/net/ndisn/rdcunet95.inf"
    $source = Join-Path $fx "src/installer/setup.c"
    $resource = Join-Path $fx "src/installer/setup.rc"
    $inx = Join-Path $fx "src/installer/driver.inx"
    $inf5 = Join-Path $fx "src/wdm/net/ndis5/rdcunet.inf"
    Write-Text $inf @("[Identification]", 'Option = "oemsetup.inf"')
    Write-Text $source @('const char *inf = "oemsetup.inf";')
    foreach ($file in $inf31, $inf95, $resource, $inx) { Write-Text $file @("fixture") }
    Test-Case "native NDIS rejects a missing source directory" (Invoke-Script $fx "check-no-winwdm-ndis.ps1") "fail" @("src\wdm\net\ndis5: source directory is missing")
    Write-Text $inf5 @("[Version]")
    Test-Case "native NDIS checks sources with no built image" (Invoke-Script $fx "check-no-winwdm-ndis.ps1") "pass" @("skipping PE imports")
    $native = New-PeFixture "x86" @(@{ Module = "NDIS.SYS"; Names = @("NdisRegisterMac") })
    Write-Binary (Join-Path $fx "out/wdm/x86/release/net/rdcunet.sys") $native
    Test-Case "a non-native rdcunet.sys cannot satisfy the cut" (Invoke-Script $fx "check-no-winwdm-ndis.ps1" @("-Require")) "fail" @("rdcunet.sys: missing", "rdcun31.sys: missing", "rdcun95.sys: missing")
    $hosted = New-PeFixture "x86" @(@{ Module = "wKn51r.sys"; Names = @("NdisRegisterMac") })
    foreach ($name in @("rdcunet.sys", "rdcun31.sys", "rdcun95.sys")) {
        $image = Join-Path $ndisn $name
        Write-Binary $image $hosted
        # Case count: 3
        Test-Case "$name rejects a hosted NDIS import" (Invoke-Script $fx "check-no-winwdm-ndis.ps1") "fail" @(("{0}: forbidden import wkn51r.sys!" -f $name))
        Write-Binary $image $native
    }
    Write-Binary (Join-Path $ndisn "rdcunet95.sys") $hosted
    Test-Case "the three shipped images and OEMSETUP are accepted" (Invoke-Script $fx "check-no-winwdm-ndis.ps1" @("-Require")) "pass" @("3 image(s)")
    foreach ($plant in @(
        @{ File = $inf; Line = 'Include = "WkNdis31.inf"'; Token = "WkNdis" },
        @{ File = $source; Line = 'const char *option = "NdisMaxLevel";'; Token = "NdisMaxLevel" },
        @{ File = $inf5; Line = 'Include = "RDCN51P.inf"'; Token = "RDCN51P" }
    )) {
        $clean = [IO.File]::ReadAllBytes($plant.File)
        Write-Text $plant.File @($plant.Line)
        # Case count: 3
        Test-Case "native NDIS rejects $($plant.Token) in $($plant.File | Split-Path -Leaf)" (Invoke-Script $fx "check-no-winwdm-ndis.ps1") "fail" @("forbidden name $($plant.Token)")
        Write-Binary $plant.File $clean
    }
    Write-Text $resource @('1 RCDATA "wkn6.sys"')
    Test-Case "native NDIS scans installer resources" (Invoke-Script $fx "check-no-winwdm-ndis.ps1") "fail" @("setup.rc: line 1: forbidden name wkn6")
    Write-Text $resource @("fixture")
    Write-Text $inx @('Include = "wkn6.inf"')
    Test-Case "native NDIS scans installer INX files" (Invoke-Script $fx "check-no-winwdm-ndis.ps1") "fail" @("driver.inx: line 1: forbidden name wkn6")
    $script:fixtures += $fx
}

if (Select-CheckGroup 40) {
    $fx = Join-Path $runDir "rdcunet-imports"
    $lists = Join-Path $fx "scripts/imports"
    New-Item -ItemType Directory -Path $lists -Force | Out-Null
    foreach ($file in @("check-imports.ps1", "pe-imports.ps1", "common.psm1",
                       "imports/rdcunet.sys-nt3-x86.allow", "imports/rdcunet.sys-x86.allow")) {
        Copy-Item -LiteralPath (Join-Path $repo "scripts/$file") -Destination (Join-Path $fx "scripts/$file")
    }
    $ntImage = Join-Path $fx "out/pkg/release/NT3-4/cM/tBNeT/rdcunet.sys"
    $laterImage = Join-Path $fx "out/pkg/release/98-me/cm/tbnet/rdcunet.sys"
    $laterPe = New-PeFixture "x86" @(@{ Module = "NDIS.SYS"; Names = @("NdisMRegisterMiniport") })
    $ntPe = New-PeFixture "x86" @(@{ Module = "NDIS.SYS"; Names = @("NdisMRegisterMiniport", "EthFilterDprIndicateReceive") })
    Write-Binary $ntImage $ntPe
    Write-Binary $laterImage $laterPe
    Test-Case "both rdcunet.sys variants pass in their own package folders" (Invoke-Imports $fx) "pass" @("2 binaries within their lists")

    $neutralImage = Join-Path $fx "copied/rdcunet.sys"
    New-Item -ItemType Directory -Path (Split-Path -Parent $neutralImage) | Out-Null
    Copy-Item -LiteralPath $ntImage -Destination $neutralImage
    Test-Case "the NT rdcunet.sys passes in a neutral folder" `
        (Invoke-Script $fx "check-imports.ps1" @("-Path", $neutralImage)) "pass" @("2 imports, each in its list")

    Copy-Item -LiteralPath $laterImage -Destination $neutralImage -Force
    Test-Case "the 98 SE+ rdcunet.sys passes in a neutral folder" `
        (Invoke-Script $fx "check-imports.ps1" @("-Path", $neutralImage)) "pass" @("1 imports, each in its list")

    Write-Binary $ntImage $laterPe
    $ntImage = $ntImage.Replace('\', '/')
    Test-Case "the 98 SE+ rdcunet.sys fails in the NT package folder" `
        (Invoke-Script $fx "check-imports.ps1" @("-Path", $ntImage)) "fail" `
        @($ntImage, "rdcunet.sys-nt3-x86.allow requires at least one import absent from rdcunet.sys-x86.allow")

    foreach ($folder in @("pkg/release/98-ME/cm/tbnet", "pkg/release/NT-X86/cm/tbnet",
                          "pkg/release/NT-X64/cm/tbnet", "wdm/x86/qemu/NET")) {
        $wrongImage = Join-Path $fx "out/$folder/rdcunet.sys"
        Write-Binary $wrongImage $ntPe
        $wrongImage = $wrongImage.Replace('\', '/')
        # Case count: 4
        Test-Case "the NT rdcunet.sys fails in the 98 SE+ folder $folder" `
            (Invoke-Script $fx "check-imports.ps1" @("-Path", $wrongImage)) "fail" `
            @($wrongImage, "rdcunet.sys-x86.allow rejects imports exclusive to rdcunet.sys-nt3-x86.allow", "ndis.sys!EthFilterDprIndicateReceive")
    }
}

if (Select-CheckGroup 43) {
    $fx = Join-Path $runDir "mmio-width"
    Copy-MmioInputs $fx
    $source = Join-Path $fx "src/wdm/ehci/access.c"
    Write-Text $source @('#include "rdcuhost.h"')
    Test-Case "out-of-line MMIO accessors pass" (Invoke-Script $fx "check-mmio-width.ps1") "pass"

    Write-Text $source @('# define RDCU_REG_INLINE 1', '#include "rdcuhost.h"')
    Test-Case "EHCI source cannot define inline MMIO accessors" `
        (Invoke-Script $fx "check-mmio-width.ps1") "fail" @("access.c:1:", "RDCU_REG_INLINE")

    Write-Text $source @('#include "access.h"', '#include "rdcuhost.h"')
    Write-Text (Join-Path $fx "src/wdm/ehci/access.h") @('#define RDCU_REG_INLINE')
    Test-Case "EHCI header included before rdcuhost.h cannot define inline MMIO accessors" `
        (Invoke-Script $fx "check-mmio-width.ps1") "fail" @("access.h:1:", "RDCU_REG_INLINE")

    Write-Text $source @('#include "rdcuplat.h"', '#include "rdcuhost.h"')
    Write-Text (Join-Path $fx "src/wdm/ehci/access.h") @("/* fixture */")
    Write-Text (Join-Path $fx "src/wdm/rdcuplat.h") @('#define RDCU_REG_INLINE')
    Test-Case "shared header staged for EHCI cannot define inline MMIO accessors" `
        (Invoke-Script $fx "check-mmio-width.ps1") "fail" @("rdcuplat.h:1:", "RDCU_REG_INLINE")
}

if (Select-CheckGroup 45) {
    $fx = Join-Path $runDir "vmm-dynalinks"
    $script = "check-vmm-dynalinks.ps1"
    $header = Join-Path $fx "src/dynalink.h"
    Write-Text (Join-Path $fx "src/comments.c") @('/* __asm { int 20h } */',
        '// _asm int 20h', '// Continued C comment \', '_asm int 20h',
        'char *example = "__asm int 20h";', '_asm { ; int 20h }', '}')
    Write-Text $header @('__asm {', '  pushad', '  int 20h', '  int 20h', '  popad', '}')
    New-Item -ItemType Directory -Path (Join-Path $fx "scripts") | Out-Null
    Copy-Item -LiteralPath (Join-Path $repo "scripts/$script") -Destination (Join-Path $fx "scripts")
    Test-Case "saved registers and commented-out dynalinks pass" (Invoke-Script $fx $script) "pass"

    Write-Text $header @('__asm {', '  pushad', '  int 20h', '  ; popad', '  /* popad */', '}')
    Test-Case "a dynalink in a header requires a real popad" (Invoke-Script $fx $script) "fail" @("src/dynalink.h:1:", "needs pushad and popad")

    Write-Text $header @('_asm int 20h')
    Test-Case "a single-line dynalink also needs register saves" (Invoke-Script $fx $script) "fail" @("src/dynalink.h:1:", "needs pushad and popad")

    Write-Text $header @('_asm int 0x20')
    Test-Case "the other spelling of the interrupt number also needs register saves" (Invoke-Script $fx $script) "fail" @("src/dynalink.h:1:", "needs pushad and popad")

    Write-Text $header @('__asm {', '  pushad', '  popad', '  int 20h', '}')
    Test-Case "a dynalink after popad fails" (Invoke-Script $fx $script) "fail" @("src/dynalink.h:1:", "needs pushad and popad")

    Write-Text $header @('__asm {', '  pushad', '  int 20h', '  popad', '  int 20h', '}')
    Test-Case "a second dynalink after popad fails" (Invoke-Script $fx $script) "fail" @("src/dynalink.h:1:", "needs pushad and popad")

    Write-Text $header @('/* No dynalink. */')
    $reviewed = Join-Path $fx "src/vxd/msbv/rdcumsbo.c"
    $calls = @('_asm { int 20h }') * 4
    Write-Text $reviewed $calls
    Test-Case "the reviewed dynalink count passes" (Invoke-Script $fx $script) "pass"

    Write-Text $reviewed ($calls + '_asm { int 20h }')
    Test-Case "an added dynalink in a reviewed file fails" (Invoke-Script $fx $script) "fail" @("src/vxd/msbv/rdcumsbo.c:", "expected 4 reviewed int 20h calls, found 5")
}

if (Select-CheckGroup 42) {
    . (Join-Path $repo "scripts/pe-imports.ps1")
    # Load the build's header check without staging sources or invoking the kit.
    $wdmAst = [System.Management.Automation.Language.Parser]::ParseFile(
        (Join-Path $repo "scripts/build-wdm.ps1"), [ref]$null, [ref]$null)
    $headerCheck = $wdmAst.Find({
        param($node)
        $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
            $node.Name -eq "Assert-Nt31PeHeader"
    }, $true).Body.GetScriptBlock()

    $image = New-PeFixture "x86"
    $opt = [BitConverter]::ToInt32($image, 0x3C) + 24
    Set-U16 $image ($opt + 40) 3
    Set-U16 $image ($opt + 42) 10
    Set-U16 $image ($opt + 48) 3
    Set-U16 $image ($opt + 50) 10
    Set-U16 $image ($opt + 68) 1

    $checkImage = {
        $pe = Read-PeImports $image
        try {
            & $headerCheck $pe "rdcun31.sys"
            return @{ Code = 0; Output = ("FileAlignment 0x{0:X}" -f $pe.FileAlignment) }
        } catch {
            return @{ Code = 1; Output = $_.Exception.Message }
        }
    }
    Set-U32 $image ($opt + 32) 0x20
    Set-U32 $image ($opt + 36) 0x20
    Test-Case "NT 3.1 rejects SectionAlignment 0x20" (& $checkImage) "fail" @("PE SectionAlignment is 0x20", "expected 0x1000")

    Set-U32 $image ($opt + 32) 0x1000
    Set-U32 $image ($opt + 36) 0x200
    Test-Case "NT 3.1 accepts SectionAlignment 0x1000 and reads FileAlignment 0x200" (& $checkImage) "pass" @("FileAlignment 0x200")
}

if (Select-CheckGroup 0) {
$classReleaseFixture = Join-Path $PSScriptRoot "test-class-release-infs.ps1"
$classReleaseOutput = & $powershell -NoProfile -ExecutionPolicy Bypass -File $classReleaseFixture -WorkDir $runDir
Test-Case "pinned function-driver INF and binary checks" `
    @{ Code = $LASTEXITCODE; Output = ($classReleaseOutput -join "`n") } "pass" @("PASS The 98-me rdcumsio.inf fulfils its pinned INF reference")
}

. (Join-Path $repo "scripts/driverver.ps1")
$ntosList = @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!KeBugCheckEx all")
$asc = [System.Text.Encoding]::ASCII
$wide = [System.Text.Encoding]::Unicode
function Set-FixtureReleasePin([string]$Fixture, [switch]$AlreadyAssembled) {
    $class = "$Fixture-class"
    $certName = "rdc-usb-function-drivers.cer"
    $certSource = Join-Path $class "releases/$certName"
    Write-Binary $certSource ([byte[]]@(0, 1, 2, 13, 10))
    foreach ($rel in @("LICENSE", "LICENSE-docs.md", "MANIFEST.md", "README.md", "README.TXT", "release-notes.md")) {
        Write-Text (Join-Path $class "releases/$rel") @("fixture omission")
    }
    $null = Invoke-FixtureGit $class @("add", "-A")
    $null = Invoke-FixtureGit $class @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid",
        "commit", "-q", "-m", "Pin the release fixture")
    $pin = (Invoke-FixtureGit $class @("rev-parse", "HEAD")).Trim()
    Write-Text (Join-Path $Fixture "src/wdm/class.commit") @($pin)
    $hash = (Get-FileHash -LiteralPath $certSource -Algorithm SHA256).Hash.ToLowerInvariant()
    Write-Text (Join-Path $Fixture "scripts/class-release-files.sha256") @(
        "# Fixture release", "# Pin $pin, releases/MANIFEST.md.", "$hash  USBDRV/$certName  $certName")
    if ($AlreadyAssembled) {
        Copy-Item -LiteralPath $certSource -Destination (Join-Path $Fixture "out/pkg/release/USBDRV/$certName")
    }
}

function Get-FixtureHash { param([string]$Path) if (Test-Path -LiteralPath $Path -PathType Leaf) { return (Get-FileHash -LiteralPath $Path).Hash } return "missing: $Path" }

function New-NamesImage {
    param([byte[]]$Tail)
    return [byte[]]((New-PeFixture "x86" @($ntos)) + [byte[]](0) + $Tail + [byte[]](0))
}
function Invoke-Names {
    param([string]$Fixture)
    return Invoke-Script $Fixture "check-names.ps1"
}


# The step headers build.ps1 prints; a case that must stop at a check asserts
# that the steps after it never started.
$folderStep = "== build src/vxd"
$importStep = "== import check"

$ntos = @{ Module = "ntoskrnl.exe"; Names = @("IoCreateDevice", "KeBugCheckEx") }
# The same EHCI INF contract applies to the build input and both package copies.
$ehciCopy = "CopyFiles=Ehci.CopyFiles,Ehci.CopyOS"
$ehciInf = @(
    "[Version]", "Signature=""`$Windows NT`$""", "LayoutFile=layout.inf",
    "[Manufacturer]", "%Mfg%=EhciModels,NTx86.5.1,NTx86.6.0",
    "[EhciModels]", "%EhciDesc%=Ehci.Dev,PCI\CC_0C0320",
    "[EhciModels.NTx86.5.1]", "%EhciDesc%=Ehci.Dev,PCI\CC_0C0320",
    "[EhciModels.NTx86.6.0]",
    "[SourceDisksNames]", "1 = ""disk"",,,", "[SourceDisksFiles]", "rdcuehci.sys=1",
    "[DestinationDirs]", "Ehci.CopyOS=10,System32\Drivers",
    "[Ehci.Dev]", $ehciCopy, "[Ehci.Dev.NTx86]", $ehciCopy,
    "[Ehci.CopyOS]", "usbd.sys,,,16",
    "[Ehci.Settings.AddReg]", "HKR,,RdcUsbInterruptMode,0x00010003,0"
)

if (-not $DownloadsOnly) {

if (Select-CheckGroup 1) {
# These source checks can run on the host without launching the installers.
$wizard = [IO.File]::ReadAllText((Join-Path $repo "src/installer/rdcuwiz.c"))
$installOrder = [regex]::Match($wizard, '(?s)static const int installOrder\[\] = \{(.*?)\};').Groups[1].Value
# The guards the scoped builds leave out: USB boot (RDCU_NOBOOT), the system gate
# (RDCU_SCOPE_GATE) and the older systems (RDCU_SCOPE_98UP).
$fullOnly = '(?ms)^#ifndef RDCU_(?:SCOPE_98UP|NOBOOT|SCOPE_GATE)\r?\n(?:(?!^#).)*?^#endif\b'
$scopedOrder = [regex]::Replace($installOrder, $fullOnly, '')
Test-Fact "98-up wizard omits its boot page" (
    $installOrder -match '\bP_BOOT\b' -and $scopedOrder -notmatch '\bP_BOOT\b')
$scopedWizard = [regex]::Replace($wizard, $fullOnly, '')
foreach ($offer in @('inst_eng_boot_nt4_offers', 'inst_eng_boot_offers')) {
    $call = "\b$offer\s*\("
    # Case count: 2
    Test-Fact "98-up wizard omits $offer" ($wizard -match $call -and $scopedWizard -notmatch $call)
}

$scriptMain = [IO.File]::ReadAllText((Join-Path $repo "src/installer/rdcuscr.c"))
$scriptMain = $scriptMain.Substring($scriptMain.IndexOf('int main('))
Test-Fact "98-up script installer applies the system gate before /selftest" (
    $scriptMain -match '(?ms)^#ifdef RDCU_SCOPE_GATE\r?\n(?:(?!^#).)*?inst_eng_scope_refusal\(\).*?return INST_EXIT_REFUSED;.*?^#endif\b.*?if \(o->SelfTest\)\s*\{\s*return inst_eng_selftest\(\);' -and
    $scriptMain.IndexOf('inst_eng_scope_refusal(') -lt $scriptMain.IndexOf('inst_eng_selftest();'))

$setupText = [IO.File]::ReadAllText((Join-Path $repo "src/installer/rdcu_setup.c"))
# WinMain fills the function table and hands over to setup_run, which holds the gate,
# the 98-up /selftest and setup_paths; nothing of either runs in WinMain before that.
$scopedMain = [regex]::Replace($setupText.Substring($setupText.IndexOf('int WINAPI WinMain(')), $fullOnly, '')
$runCall = $scopedMain.IndexOf('return setup_run(&api, tail);')
$scopedSetup = [regex]::Replace($setupText.Substring($setupText.IndexOf('static int setup_run(')), $fullOnly, '')
$setupRefusal = $scopedSetup.IndexOf('if (refusal != NULL) return fail(api, refusal);')
Test-Fact "98-up Setup applies the system gate before /selftest and setup_paths" (
    $runCall -gt 0 -and $scopedMain.Substring(0, $runCall) -notmatch '\bselftest\s*\(|\bsetup_paths\s*\(' -and
    $scopedSetup -match 'refusal = rdcu_inst_os_refusal\(&version\);' -and
    $setupRefusal -gt $scopedSetup.IndexOf('refusal = rdcu_inst_os_refusal(&version);') -and
    $scopedSetup.IndexOf('return selftest();') -gt $setupRefusal -and
    $scopedSetup.IndexOf('setup_paths(') -gt $setupRefusal)

}
if (Select-CheckGroup 2) {
# ---- WDM build warnings ------------------------------------------------------

$warningScripts = Join-Path $repo "scripts"
$warningCheck = Join-Path $warningScripts "check-build-warnings.ps1"
$wdmBuild = Get-Content -LiteralPath (Join-Path $repo "scripts\build-wdm.ps1") -Raw
$gateCall = '& \(Join-Path \$PSScriptRoot "check-build-warnings\.ps1"\) -Log \(Join-Path \$stage "build\$alt\.log"\) -IncludeLinker'
$gateBeforeCopy = '(?ms)^\s*(?<call>' + $gateCall + ')' +
    '\s+if \(\$LASTEXITCODE -ne 0\) \{\s+Fail [^\r\n]+\s+continue\s*\}\s*' +
    'if .*?Copy-Item -LiteralPath \$image -Destination \$dest'
$xhciGate = [regex]::Match($wdmBuild, $gateBeforeCopy)
Test-Fact "xHCI checks the flavour's build log and aborts publication on failure" $xhciGate.Success
foreach ($target in @(
    @{ Name = "connection manager"; Prefix = "c" },
    @{ Name = "USB4 miniports"; Prefix = "n" }
)) {
    $p = [regex]::Escape('$' + $target.Prefix)
    $gateBeforeCopy = '(?ms)^\s*& \(Join-Path \$PSScriptRoot "check-build-warnings\.ps1"\) -Log ' +
        $p + 'log -IncludeLinker\s+if \(\$LASTEXITCODE -ne 0\) \{\s+Fail [^\r\n]+\s+return\s*\}' +
        '\s*if .*?Copy-Item -LiteralPath ' + $p + 'image -Destination ' + $p + 'dest'
    # Case count: 2
    Test-Fact "$($target.Name) checks its own build log before publication" ($wdmBuild -match $gateBeforeCopy)
}
$clearBeforeBuild = '(?ms)if \(-not \(Start-XhciOutput \$dest \$name\)\) \{ continue \}\s*\$stage ='
Test-Fact "WDM skips just the flavour on marker or cleanup failure" ($wdmBuild -match $clearBeforeBuild)
$clearAfterPublish = '(?ms)WriteAllText\(\(Join-Path \$dest "rdcuxhci\.inf"\).*?' +
    'if \(-not \(Complete-XhciOutput \$dest \$name\)\) \{ continue \}'
Test-Fact "WDM clears the marker after publishing the INF and continues on failure" ($wdmBuild -match $clearAfterPublish)
# Both miniports publish rdcunet.inf. Both cleanups must finish before either build.
$clearBeforeNetworkBuild = '(?ms)^[ \t]*\$netClean = Clear-CmNetOutput \$ndest "rdcunet" [^\r\n]+\r?$.*?' +
    '^[ \t]*\$net6Clean = Clear-CmNetOutput \$ndest "rdcunet6" [^\r\n]+\r?$.*?' +
    '^[ \t]*if \(\$netClean -and \$net6Clean\) \{.*?' +
    '^[ \t]*Build-Network \$a \$fl \$alt "rdcunet" .*?' +
    '^[ \t]*Build-Network \$a \$fl \$alt "rdcunet6" '
$wdmAst = [System.Management.Automation.Language.Parser]::ParseInput($wdmBuild, [ref]$null, [ref]$null)
$networkBuildCalls = $wdmAst.FindAll({
    param($node)
    $node -is [System.Management.Automation.Language.CommandAst] -and
        $node.GetCommandName() -eq "Build-Network"
}, $true)
Test-Fact "WDM cleans both miniport outputs before either network build" `
    ($networkBuildCalls.Count -eq 2 -and $wdmBuild -match $clearBeforeNetworkBuild)

$networkGuard = $wdmAst.Find({
    param($node)
    if ($node -isnot [System.Management.Automation.Language.IfStatementAst]) { return $false }
    $condition = $node.Clauses[0].Item1
    if ($condition -isnot [System.Management.Automation.Language.PipelineAst]) { return $false }
    $expression = $condition.GetPureExpression()
    $expression -is [System.Management.Automation.Language.BinaryExpressionAst] -and
        $expression.Operator -eq [System.Management.Automation.Language.TokenKind]::And -and
        $expression.Left -is [System.Management.Automation.Language.VariableExpressionAst] -and
        $expression.Left.VariablePath.UserPath -eq "netClean" -and
        $expression.Right -is [System.Management.Automation.Language.VariableExpressionAst] -and
        $expression.Right.VariablePath.UserPath -eq "net6Clean"
}, $true)
$guardedNetworkBuilds = @()
if ($null -ne $networkGuard) {
    $guardBlock = $networkGuard.Clauses[0].Item2.Extent
    $guardedNetworkBuilds = @($networkBuildCalls | Where-Object {
        $_.Extent.StartOffset -ge $guardBlock.StartOffset -and $_.Extent.EndOffset -le $guardBlock.EndOffset
    })
}
Test-Fact "Both Build-Network calls are inside the two-cleanup guard" `
    ($networkBuildCalls.Count -eq 2 -and $guardedNetworkBuilds.Count -eq 2)

$networkBuild = $wdmAst.Find({
    param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq "Build-Network"
}, $true)
Test-Fact "Build-Network leaves published output cleanup to its caller" `
    ($null -ne $networkBuild -and $null -eq $networkBuild.Body.Find({
        param($node)
        $node -is [System.Management.Automation.Language.CommandAst] -and
            $node.GetCommandName() -in @("Clear-CmNetOutput", "Clear-PublishedOutput")
    }, $true))

$cmBuild = $wdmAst.Find({
    param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -eq "Build-ConnectionManager"
}, $true)
$cmCalls = @()
if ($null -ne $cmBuild) {
    $cmCalls = @($cmBuild.Body.FindAll({
        param($node)
        $node -is [System.Management.Automation.Language.CommandAst]
    }, $true) | Sort-Object { $_.Extent.StartOffset })
}
$cmCleanup = $cmCalls | Where-Object { $_.GetCommandName() -eq "Clear-CmNetOutput" } | Select-Object -First 1
$cmFirstStageOrBuild = $cmCalls | Where-Object {
    $name = $_.GetCommandName()
    $name -in @("Copy-Item", "cmd") -or
        ($name -eq "New-Item" -and $_.CommandElements.Extent.Text -contains '$cdir')
} | Select-Object -First 1
Test-Fact "Build-ConnectionManager calls cleanup before staging or building" `
    ($null -ne $cmCleanup -and $null -ne $cmFirstStageOrBuild -and
        $cmCleanup.Extent.StartOffset -lt $cmFirstStageOrBuild.Extent.StartOffset)

if ($null -ne $cmBuild) {
    $cmRoot = Join-Path $runDir "cm-build"
    $cmCore = Join-Path $cmRoot "core"
    [void](New-Item -ItemType Directory -Path (Join-Path $cmCore "src\usb4"))
    $probeCmBuild = [scriptblock]::Create((@(
        'param($Root, $CoreDir, [bool]$Clean)'
        $cmBuild.Extent.Text
        {
            function Write-Step([string]$Message) {}
            function Clear-CmNetOutput([string]$Dest, [string]$Image, [string]$Name) {
                [void]$calls.Add("cleanup $Dest $Image $Name")
                return $Clean
            }
            # Stop at the first stage write without needing any kit or build inputs.
            function New-Item { [void]$calls.Add("stage"); throw "CM stage reached" }
            $calls = New-Object 'System.Collections.Generic.List[string]'
            try {
                Build-ConnectionManager "x86" "release" "" "" "" "" "i386" $Root
            } catch {
                if ($_.Exception.Message -ne "CM stage reached") { throw }
            }
            $calls.ToArray()
        }.ToString()
    ) -join [Environment]::NewLine))
    $cmDest = Join-Path $cmRoot "cm"
    $expectedCleanup = "cleanup $cmDest rdcucm rdcucm.sys x86 release"
    $calls = @(& $probeCmBuild $cmRoot $cmCore $false)
    Test-Fact "Build-ConnectionManager skips staging and building when cleanup returns false" `
        ($calls.Count -eq 1 -and $calls[0] -eq $expectedCleanup)
    $calls = @(& $probeCmBuild $cmRoot $cmCore $true)
    Test-Fact "Build-ConnectionManager reaches staging when cleanup returns true" `
        ($calls.Count -eq 2 -and $calls[0] -eq $expectedCleanup -and $calls[1] -eq "stage")
}

$clearPublished = [regex]::Match($wdmBuild, '(?ms)^function Clear-PublishedOutput\(.*?^\}')
Test-Fact "WDM defines shared published output cleanup" $clearPublished.Success
$helpers = [regex]::Matches($wdmBuild, '(?ms)^function (Clear|Start|Complete)-XhciOutput\(.*?^\}')
Test-Fact "WDM defines all three xHCI output helpers" ($helpers.Count -eq 3)
if ($clearPublished.Success -and $helpers.Count -eq 3) {
    $probeOutput = {
        function Fail([string]$Message) { [void]$messages.Add($Message) }
        if ($null -ne $Retry) {
            function Start-Sleep([int]$Milliseconds) {
                $Retry.Count++
                if ($Retry.Count -eq 2) { $Retry.Handle.Dispose() }
            }
        }
        $messages = New-Object 'System.Collections.Generic.List[string]'
        $clean = & "$Action-XhciOutput" $dest $name
        [pscustomobject]@{ Clean = $clean; Messages = $messages.ToArray() }
    }
    $cleanupScript = [scriptblock]::Create((@(
        'param([string]$Action = "Clear", $Retry = $null)'
        $clearPublished.Value
        $helpers.Value
        $probeOutput.ToString()
    ) -join [Environment]::NewLine))
    $dest = Join-Path $runDir "xhci-output"
    foreach ($lockedFile in @("rdcuxhci.sys", "rdcuxhci.pdb")) {
        $name = "amd64 release"
        $image = Join-Path $dest "rdcuxhci.sys"
        $symbols = Join-Path $dest "rdcuxhci.pdb"
        Write-Text $image @("stale image")
        Write-Text $symbols @("stale symbols")
        $lockedPath = Join-Path $dest $lockedFile
        $unlockedPath = if ($lockedPath -eq $image) { $symbols } else { $image }
        $handle = [IO.File]::Open($lockedPath, "Open", "Read", "Read")
        try {
            $result = & $cleanupScript
            # Case count: 2
            Test-Fact "WDM reports the locked $lockedFile after retrying" `
                (-not $result.Clean -and $result.Messages.Count -eq 1 -and
                 $result.Messages[0].StartsWith("${name}: cannot remove stale $lockedPath after 3 attempts"))
            # Case count: 2
            Test-Fact "WDM removes the unlocked output even with $lockedFile locked" `
                ((Test-Path -LiteralPath $lockedPath) -and -not (Test-Path -LiteralPath $unlockedPath))
        } finally {
            $handle.Dispose()
        }
        $result = & $cleanupScript
        # Case count: 2
        Test-Fact "WDM cleanup succeeds after the $lockedFile handle closes" `
            ($result.Clean -and -not (Test-Path -LiteralPath $lockedPath))
    }
    Write-Text $image @("stale image")
    $retry = @{ Count = 0; Handle = [IO.File]::Open($image, "Open", "Read", "Read") }
    try {
        $result = & $cleanupScript -Retry $retry
        Test-Fact "WDM cleanup succeeds when the lock clears before the final attempt" `
            ($result.Clean -and $result.Messages.Count -eq 0 -and $retry.Count -eq 2 -and
             -not (Test-Path -LiteralPath $image))
    } finally {
        $retry.Handle.Dispose()
    }

    $pending = Join-Path $dest "rdcuxhci.pending"
    $inf = Join-Path $dest "rdcuxhci.inf"
    Write-Text $image @("stale image")
    Write-Text $symbols @("stale symbols")
    Write-Text $inf @("stale INF")
    # A directory at the marker path makes WriteAllText fail without an ACL edit.
    [void](New-Item -ItemType Directory -Path $pending)
    $handle = [IO.File]::Open($image, "Open", "Read", "Read")
    try {
        $result = & $cleanupScript -Action Start
        Test-Fact "WDM reports marker failure, tries both outputs and invalidates the old INF" `
            (-not $result.Clean -and $result.Messages.Count -eq 2 -and
             $result.Messages[0].StartsWith("${name}: cannot mark xHCI output for rebuild") -and
             $result.Messages[1].StartsWith("${name}: cannot remove stale $image after 3 attempts") -and
             -not (Test-Path -LiteralPath $symbols) -and -not (Test-Path -LiteralPath $inf))
    } finally {
        $handle.Dispose()
        Remove-Item -LiteralPath $pending
    }
    $result = & $cleanupScript -Action Start
    Test-Fact "WDM creates the marker and removes the stale image before building" `
        ($result.Clean -and (Test-Path -LiteralPath $pending -PathType Leaf) -and
         -not (Test-Path -LiteralPath $image))
    $handle = [IO.File]::Open($pending, "Open", "Read", "Read")
    try {
        $result = & $cleanupScript -Action Complete
        Test-Fact "WDM reports a locked rebuild marker and leaves the flavour blocked" `
            (-not $result.Clean -and $result.Messages.Count -eq 1 -and
             $result.Messages[0].StartsWith("${name}: cannot clear xHCI rebuild marker") -and
             (Test-Path -LiteralPath $pending -PathType Leaf))
    } finally {
        $handle.Dispose()
    }
    $result = & $cleanupScript -Action Complete
    Test-Fact "WDM clears an unlocked rebuild marker" `
        ($result.Clean -and -not (Test-Path -LiteralPath $pending))
}

$cmNetHelper = [regex]::Match($wdmBuild, '(?ms)^function Clear-CmNetOutput\(.*?^\}')
Test-Fact "WDM defines CM and USB4 networking output cleanup" $cmNetHelper.Success
if ($clearPublished.Success -and $cmNetHelper.Success) {
    $cmNetCleanup = [scriptblock]::Create((@(
        'param($dest, $imageName, $name, $Retry = $null)'
        $clearPublished.Value
        $cmNetHelper.Value
        {
            function Fail([string]$Message) { [void]$messages.Add($Message) }
            function Start-Sleep([int]$Milliseconds) {
                $Retry.Count++
                if ($null -ne $Retry.Handle -and $Retry.Count -eq 2) { $Retry.Handle.Dispose() }
            }
            $messages = New-Object 'System.Collections.Generic.List[string]'
            $clean = Clear-CmNetOutput $dest $imageName $name
            [pscustomobject]@{ Clean = $clean; Messages = $messages.ToArray() }
        }.ToString()
    ) -join [Environment]::NewLine))
    foreach ($target in @(
        @{ Image = "rdcucm"; Infs = @("rdcucm.inf", "rdcucmf.inf"); Other = "rdcunet" },
        @{ Image = "rdcunet"; Infs = @("rdcunet.inf"); Other = "rdcunet6" },
        @{ Image = "rdcunet6"; Infs = @("rdcunet.inf"); Other = "rdcunet" }
    )) {
        $dest = Join-Path $runDir "cleanup-$($target.Image)"
        $name = "$($target.Image).sys amd64 qemu"
        $image = Join-Path $dest "$($target.Image).sys"
        $symbols = Join-Path $dest "$($target.Image).pdb"
        $otherFiles = @("sys", "pdb") | ForEach-Object { Join-Path $dest "$($target.Other).$_" }
        $infs = $target.Infs | ForEach-Object { Join-Path $dest $_ }
        foreach ($file in $otherFiles) { Write-Text $file @("other output") }
        foreach ($lockedPath in @($image, $symbols)) {
            $lockedFile = Split-Path -Leaf $lockedPath
            $unlockedPath = if ($lockedPath -eq $image) { $symbols } else { $image }
            foreach ($file in @($image, $symbols) + $infs) { Write-Text $file @("stale output") }
            $retry = @{ Count = 0; Handle = $null }
            $handle = [IO.File]::Open($lockedPath, "Open", "Read", "Read")
            try {
                $result = & $cmNetCleanup $dest $target.Image $name $retry
                # Case count: 6
                Test-Fact "WDM reports locked $lockedFile after three attempts" `
                    (-not $result.Clean -and $retry.Count -eq 2 -and $result.Messages.Count -eq 1 -and
                     $result.Messages[0].StartsWith("${name}: cannot remove stale $lockedPath after 3 attempts"))
                # Case count: 6
                Test-Fact "WDM clears the other output and invalidates the INFs with $lockedFile locked" `
                    ((Test-Path -LiteralPath $lockedPath) -and -not (Test-Path -LiteralPath $unlockedPath) -and
                     @($infs | Where-Object { Test-Path -LiteralPath $_ }).Count -eq 0)
            } finally {
                $handle.Dispose()
            }
        }
        # Release the PDB on the second wait to require the third attempt.
        Write-Text $image @("stale image")
        foreach ($file in $infs) { Write-Text $file @("published INF") }
        $retry = @{ Count = 0; Handle = [IO.File]::Open($symbols, "Open", "Read", "Read") }
        try {
            $result = & $cmNetCleanup $dest $target.Image $name $retry
            # Case count: 3
            Test-Fact "WDM clears $($target.Image) outputs after the PDB lock clears, preserving other files" `
                ($result.Clean -and $retry.Count -eq 2 -and $result.Messages.Count -eq 0 -and
                 -not (Test-Path -LiteralPath $image) -and -not (Test-Path -LiteralPath $symbols) -and
                 @(($otherFiles + $infs) | Where-Object { -not (Test-Path -LiteralPath $_) }).Count -eq 0)
        } finally {
            $retry.Handle.Dispose()
        }
    }
}

$rcFixture = Join-Path $runDir "dialog.rc"
$rcCheck = Join-Path $repo "scripts/check-resource-strings.ps1"
foreach ($length in @(255, 256)) {
    Write-Text $rcFixture @('IDD_TEST DIALOG 0, 0, 10, 10', 'BEGIN',
        ('    LTEXT "' + ('x' * $length) + '", 1, 0, 0, 10, 10'), 'END')
    $output = @(& $rcCheck -Path $rcFixture)
    if ($length -eq 255) {
        Test-Fact "resource check accepts a 255-byte dialog string" ($LASTEXITCODE -eq 0)
    } else {
        Test-Fact "resource check rejects a 256-byte dialog string" (
            $LASTEXITCODE -eq 1 -and ($output -join " ") -match "256 bytes")
    }
}

if ($xhciGate.Success) {
    $invokeXhciGate = [scriptblock]::Create('param($PSScriptRoot, $stage, $alt)' + [Environment]::NewLine +
        $xhciGate.Groups["call"].Value)
    $warningLog = Join-Path $runDir "buildchk_qemu.log"
    foreach ($case in @(
        @{ Name = "missing log"; Expect = "fail"; Has = @("cannot read") },
        @{ Name = "empty log"; Lines = @(); Expect = "fail"; Has = @("empty log") },
        @{ Name = "clean build log"; Lines = @("BUILD: Done"); Expect = "pass"; Has = @() },
        @{ Name = "linker warning"; Lines = @("LINK : warning LNK4089: discarded library", "BUILD: Done"); Expect = "fail"; Has = @("expected zero", "warning LNK4089") },
        @{ Name = "compiler warning"; Lines = @("rdcu_hcd_io.c(52) : warning C4090: qualifier", "BUILD: Done");
           Expect = "fail"; Has = @("expected zero", "warning C4090") },
        @{ Name = "CL command-line warning"; Lines = @("cl : Command line warning D9002 : option ignored");
           Expect = "fail"; Has = @("expected zero", "warning D9002") },
        @{ Name = "resource compiler warning"; Lines = @("rdcuxhci.rc(12): warning RC4005: redefinition");
           Expect = "fail"; Has = @("expected zero", "warning RC4005") }
    )) {
        if ($case.ContainsKey("Lines")) {
            [IO.File]::WriteAllLines($warningLog, [string[]]$case.Lines, [Text.Encoding]::ASCII)
        }
        $out = & $invokeXhciGate $warningScripts $runDir "chk_qemu" 6>&1
        # Case count: 7
        Test-Case "xHCI $($case.Name)" @{ Code = $LASTEXITCODE; Output = ($out -join "`n") } $case.Expect $case.Has
    }
}

$warningLog = Join-Path $runDir "cm-net-build.log"
foreach ($case in @(
    @{ Name = "clean"; Line = "BUILD: Done"; Expect = "pass"; Has = @() },
    @{ Name = "connection manager compiler warning"; Line = "rdcu_cm_filt.c(1046) : warning C4996: deprecated";
       Expect = "fail"; Has = @("expected zero", "warning C4996") },
    @{ Name = "miniport compiler warning"; Line = "rdcu_n5_data.c(1075) : warning C4995: deprecated";
       Expect = "fail"; Has = @("expected zero", "warning C4995") },
    @{ Name = "linker warning"; Line = "LINK : warning LNK4089: discarded library";
       Expect = "fail"; Has = @("expected zero", "warning LNK4089") }
)) {
    Write-Text $warningLog @($case.Line)
    $out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $warningCheck -Log $warningLog -IncludeLinker
    # Case count: 4
    Test-Case "CM and USB4 networking $($case.Name)" @{ Code = $LASTEXITCODE; Output = ($out -join "`n") } $case.Expect $case.Has
}

# Exercise the build's tool-result and publication paths with a stand-in
# image and log. A clean control must reach the actual publication line.
$gateDir = Join-Path $runDir "image-warning-gates"
[void](New-Item -ItemType Directory -Path $gateDir)
Copy-Item -LiteralPath $warningCheck -Destination $gateDir
Copy-Item -LiteralPath (Join-Path $repo "scripts\release-command.ps1") -Destination $gateDir
Write-Text (Join-Path $gateDir "accept.ps1") @("exit 0")
foreach ($target in @(
    @{ Script = "build-wdm"; Start = '    $himage ='; Publish = '    Copy-Item -LiteralPath $himage';
       Before = 'function Build-Image {'; After = 'return $true' + [char]10 + '}' + [char]10 + 'if (Build-Image) { exit 0 }; exit 1';
       Image = 'objfre\i386\rdcuhlpr.sys'; Log = 'buildfre.log'; Published = 'rdcuhlpr.sys' },
    @{ Script = "build-pfwsys"; Start = '    $image = Join-Path $nt'; Publish = '    Move-Item -LiteralPath $image';
       Image = 'objfre\i386\rdcupfw.sys'; Log = 'buildfre.log'; Published = 'pfw\rdcupfw.sys' },
    @{ Script = "build-pfw"; Start = '    if (-not (Test-Path -LiteralPath $new'; Publish = '    Move-Item -LiteralPath $new';
       Image = 'RDCUPFW.VXD'; Log = 'pfw.log'; Published = 'RDCUPFW.VXD' }
)) {
    $body = [IO.File]::ReadAllText((Join-Path $warningScripts "$($target.Script).ps1"))
    $first = $body.IndexOf($target.Start, [StringComparison]::Ordinal)
    $publish = $body.IndexOf($target.Publish, $first, [StringComparison]::Ordinal)
    $last = $body.IndexOf([char]10, $publish)
    $path = Join-Path $gateDir "$($target.Script).ps1"
    $leg = $body.Substring($first, $last - $first)
    $setup = {
        param($stage, $dest, $source, $log, $published, $warning)
        $hstage = $nt = $mk = $o = $stage
        $Root = $dest
        $hname = $name = "fixture"
        $alt = "fre"
        $fl = $Flavour = "release"
        $powershell = "powershell.exe"
        $failed = 0
        $built = $true
        $x64 = $false
        $b = [IO.File]::ReadAllBytes($source)
        $image = $Image = $published
        $new = $source
        $checks = $PSScriptRoot
        $map = ""
        $objs = $units = @()
        $kits = $srcs = $py = ""
        function Fail($message) { Write-Host $message; $script:failed = 1 }
        function Write-Err($message) { Write-Host $message }
        function Set-ImagePdbName { $true }
        function Run {}
        function Invoke-ToolCmd {
            [IO.File]::WriteAllText($source, "image")
            @{ Code = 0; Output = @($warning, "BUILD: Done") }
        }
    }
    # The helper and WDM filter's separate toolchain/image checks accept the
    # stand-in payload. Keep the production warning check and copy intact.
    $leg = $leg.Replace('"check-helper-build.ps1"', '"accept.ps1"').Replace('"pfw\check-pfwsys.ps1"', '"accept.ps1"')
    Write-Text $path @($setup.ToString(), $target['Before'], $leg, $target['After'], 'exit 0')
    foreach ($warn in @($false, $true)) {
        $caseDir = Join-Path $gateDir "$($target.Script)-$warn"
        $stage = Join-Path $caseDir "stage"
        $dest = Join-Path $caseDir "published"
        $source = Join-Path $stage $target.Image
        if ($target.Script -eq "build-pfwsys") {
            $published = Join-Path $dest "out\wdm\x86\release\$($target.Published)"
        } else {
            $published = Join-Path $dest $target.Published
        }
        [void](New-Item -ItemType Directory -Path (Split-Path -Parent $published) -Force)
        $line = if ($warn) { "LINK : warning LNK4089: fixture diagnostic" } else { "fixture tool succeeded" }
        $log = Join-Path $stage $target.Log
        Write-Text $source @("image")
        Write-Text $log @($line, "BUILD: Done")
        $output = & $powershell -NoProfile -ExecutionPolicy Bypass -File $path $stage $dest $source $log $published $line
        $result = @{ Code = $LASTEXITCODE; Output = ($output -join [char]10) }
        if ($warn) {
            # Case count: 3
            Test-Case "$($target.Script) rejects a warning from a successful tool run" $result "fail" @("warning LNK4089", "warning-free")
            # Case count: 3
            Test-Fact "$($target.Script) publishes nothing on a warning" (-not (Test-Path -LiteralPath $published))
        } else {
            # Case count: 3
            Test-Case "$($target.Script) accepts a clean tool log" $result "pass" @()
            # Case count: 3
            Test-Fact "$($target.Script) publishes on a clean tool log" (Test-Path -LiteralPath $published -PathType Leaf)
        }
    }
}
Write-Text $warningLog @("rdcu_pfw.c(15): Warning! W123: diagnostic")
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $warningCheck -Log $warningLog -IncludeLinker
Test-Case "PFW Watcom compiler warning" @{ Code = $LASTEXITCODE; Output = ($out -join [char]10) } "fail" @("expected zero", "W123")


# Run the production marker, warning and publication paths with stand-in tools.
$markerSetup = {
    param($Root, $published, $marker, $warnLeg)
    $ErrorActionPreference = "Stop"
    # The release cut runs these stand-in builds in developer mode.
    $env:RDCU_RELEASE_BUILD = $null
    Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
    $Flavour = @("release")
    $Arch = @("amd64")
    $own = $core = @()
    $infText = "fixture INF"
    $date = $Ddk = $Msvc = $W2kDdk = $Wdk = $CoreDir = ""
    $kits = @{ Wdk = "" }
    $failed = 0
    $Out = Join-Path $Root "out\usbd"
    $Src = Join-Path $Root "src"
    $w98 = Join-Path $Root "kit-headers"
    function Fail($message) { Write-Host $message; $script:failed = 1 }
    function Set-ImagePdbName { $true }
    function Set-DriverVerDate($text) { $text }
    function Test-ToolKit {}
    function New-ProgramStage {}
    function Complete-BuildOutput($dest, $name) {
        if (-not (Test-Path -LiteralPath $published -PathType Leaf) -or
            [IO.File]::ReadAllText($published) -ne "fresh image" -or
            ($name -eq "rdcuehci" -and -not (Test-Path -LiteralPath (Join-Path $dest "rdcuehci.inf") -PathType Leaf))) {
            Write-Host "publication must precede marker removal"
            return $false
        }
        common\Complete-BuildOutput $dest $name
    }
    function Assert-Pending {
        if (-not (Test-Path -LiteralPath $marker -PathType Leaf) -or
            (Test-Path -LiteralPath $published)) {
            Write-Host "marker must precede the build and stale output must be removed"
            exit 1
        }
    }
    function Write-ProbeLog($leg) {
        $line = if ($warnLeg -eq $leg) { "probe.c(1): warning C4005: fixture diagnostic" } else { "probe compiled" }
        [IO.File]::WriteAllText((Join-Path $stage "$leg.log"), $line)
    }
    function Invoke-Stage($leg, $commands) {
        if ($leg -eq "image") {
            Assert-Pending
            Write-Host "fixture image step reached"
            [IO.File]::WriteAllText((Join-Path $stage "usbd.sys"), "fresh image")
            if ($warnLeg -eq "image-failed") {
                [IO.File]::WriteAllText((Join-Path $stage "rdcuusbd.sys"), "stray image")
                return $false
            }
            $line = if ($warnLeg -eq "image") { "LINK : warning LNK4089: fixture diagnostic" } else { "image compiled" }
            [IO.File]::WriteAllText((Join-Path $stage "image.log"), $line)
        } else { Write-ProbeLog $leg }
        return $true
    }
    function cmd {
        if ($cmdFile.EndsWith("rdcu-build.cmd")) {
            Assert-Pending
            Write-Host "fixture image step reached"
            $obj = Join-Path $stage "objfre\i386"
            [void](New-Item -ItemType Directory -Path $obj -Force)
            [IO.File]::WriteAllText((Join-Path $obj "rdcuehci.sys"), "fresh image")
            $line = if ($warnLeg -eq "image") { "LINK : warning LNK4089: fixture diagnostic" } else { "BUILD: Done" }
            [IO.File]::WriteAllText((Join-Path $stage "buildfre.log"), $line)
        } else { Write-ProbeLog ([IO.Path]::GetFileNameWithoutExtension($cmdFile)) }
        $global:LASTEXITCODE = 0
    }
    function Invoke-ToolCmd($kits, $tool, $dir, $command) {
        Assert-Pending
        if ($command.StartsWith("cl ")) {
            Write-Host "fixture image step reached"
            [IO.File]::WriteAllText((Join-Path $dir "RDCUMK64.EXE"), "fresh image")
            if ($warnLeg -eq "image") { return @{ Code = 0; Output = "LINK : warning LNK4089: fixture diagnostic" } }
        }
        return @{ Code = 0; Output = "tool succeeded" }
    }
}
Copy-Item -LiteralPath (Join-Path $warningScripts "common.psm1") -Destination $gateDir
foreach ($target in @(
    @{ Script = "build-ehci"; Start = 'foreach ($fl in $Flavour)'; Name = "rdcuehci";
       Published = "out\ehci\x86\release\rdcuehci.sys"; Failures = @("image") },
    @{ Script = "build-mark"; Start = '$legs = @('; Name = "rdcumark";
       Published = "out\wdm\mark\amd64\RDCUMK64.EXE"; Failures = @("image") },
    @{ Script = "build-usbd"; Start = '$dest = Join-Path $Out'; Name = "rdcuusbd";
       Published = "out\usbd\x86\rdcuusbd.sys";
       Failures = @("image", "image-failed", "kit98", "kit2000", "kit2000osr21", "kit71x86", "kit71amd64") }
)) {
    $body = [IO.File]::ReadAllText((Join-Path $warningScripts "$($target.Script).ps1"))
    $leg = $body.Substring($body.IndexOf($target.Start, [StringComparison]::Ordinal))
    if ($target.Script -eq "build-mark") {
        # Use the amd64 leg's cross-build path so the stand-in EXE is never run.
        $leg = $leg -replace '(?m)^\$x64 = [^\r\n]+', '$x64 = $false'
    } elseif ($target.Script -eq "build-usbd") {
        $tool = $leg.IndexOf("function Invoke-Stage {", [StringComparison]::Ordinal)
        $header = $leg.IndexOf("function Test-HeaderLog(", [StringComparison]::Ordinal)
        $leg = $leg.Substring(0, $tool) + $leg.Substring($header)
        # Leave the real publication tail in place after the image format checks.
        $format = $leg.IndexOf("# ---- the checks of the image", [StringComparison]::Ordinal)
        $publish = $leg.IndexOf('Clear-StagedImages', $format)
        $leg = $leg.Substring(0, $format) + '$b = [IO.File]::ReadAllBytes($made)' + [char]10 +
            '$got = @()' + [char]10 + $leg.Substring($publish)
    }
    $path = Join-Path $gateDir "$($target.Script)-pending.ps1"
    Write-Text $path @($markerSetup.ToString(), $leg)
    foreach ($warnLeg in @("clean") + $target.Failures) {
        $root = Join-Path $gateDir "$($target.Script)-pending-$warnLeg"
        $published = Join-Path $root $target.Published
        $marker = Join-Path (Split-Path -Parent $published) "$($target.Name).pending"
        Write-Text $published @("stale image")
        if ($target.Script -eq "build-mark") {
            Write-Text (Join-Path $root "src\wdm\mark\fixture.txt") @("placeholder")
            Write-Text (Join-Path $root "src\wdm\rdcu_mark_core.h") @("/* fixture */")
        } elseif ($target.Script -eq "build-usbd") {
            Write-Text (Join-Path $root "src\include\rdcu_version.h") @("/* fixture */")
            foreach ($name in @("USB100.H", "USBDI.H", "USBDLIB.H", "USBIOCTL.H")) {
                Write-Text (Join-Path $root "kit-headers\INCS_DDK\INC_WIN98_$name") @("/* fixture */")
            }
        }
        $output = & $powershell -NoProfile -ExecutionPolicy Bypass -File $path $root $published $marker $warnLeg
        $result = @{ Code = $LASTEXITCODE; Output = ($output -join [char]10) }
        $caseName = "$($target.Script) $warnLeg"
        if ($warnLeg -eq "clean") {
            # Case count: 3
            Test-Case "$caseName reaches the image step with pending output" $result "pass" @("fixture image step reached")
            # Case count: 3
            Test-Fact "$caseName publishes fresh output and clears its marker" (
                (Test-Path -LiteralPath $published -PathType Leaf) -and
                 [IO.File]::ReadAllText($published) -eq "fresh image" -and -not (Test-Path -LiteralPath $marker))
        } else {
            $has = @("warning LNK4089", "fixture image step reached")
            $hasNot = @()
            if ($warnLeg -eq "image-failed") {
                $has = @("rdcuusbd.sys: the build failed", "fixture image step reached")
                $stage = Join-Path $root "out\usbd\stage"
                Test-Fact "$caseName removes both staged images" (
                    -not (Test-Path -LiteralPath (Join-Path $stage "usbd.sys")) -and
                    -not (Test-Path -LiteralPath (Join-Path $stage "rdcuusbd.sys")))
            } elseif ($target.Script -eq "build-usbd" -and $warnLeg -ne "image") {
                $has = @("$warnLeg.log", "warning C4005", "rdcu_usbd.h $($warnLeg): the build must be warning-free")
                $hasNot = @("fixture image step reached")
            }
            # Case count: 9
            Test-Case "$caseName reports the failure" $result "fail" $has $hasNot
            # Case count: 9
            Test-Fact "$caseName leaves its marker and publishes nothing" (
                (Test-Path -LiteralPath $marker -PathType Leaf) -and -not (Test-Path -LiteralPath $published))
        }
    }
}


}
if (Select-CheckGroup 3) {
# ---- the clean tree -------------------------------------------------------------

$fx = New-Fixture "clean"
Copy-Item -LiteralPath (Join-Path $repo "scripts/md2txt.py") -Destination (Join-Path $fx "scripts/md2txt.py")
Write-Text (Join-Path $fx "docs/using/settings.md") @("# Settings", "", "<!-- RdcUsbFixture -->")
Write-Text (Join-Path $fx "docs/using/settings-ehci.md") @("# EHCI settings")
$settings = Join-Path $fx "docs/using/settings.txt"
$download = Join-Path $fx "docs/using/settings-download.txt"
Write-Text $download @("RdcUsbFixture")
$generatedSettings = @(
    "RDC USB settings reference", ("=" * 26), "",
    "Every registry setting the RDC USB drivers read, where it is, its range and",
    "default, and what it does.", "",
    "Settings", ("=" * 8), "",
    ("=" * 76), "",
    "EHCI settings", ("=" * 13))
Write-Text $settings $generatedSettings
$r = Invoke-Build $fx
Test-Case "a clean tree builds, every check run" $r "pass" `
    @("OK: build flags and EHCI sources keep the MMIO accessors out of line",
      "OK: settings.txt is current", "OK: settings-download.txt names every setting", "OK: text check", "OK: arrival manifest check: no arrival manifest in the tree", "no setting is read", "src/wdm holds no source yet", "no binaries built",
      "settings: 0 names of parts not arrived (scripts\settings\not-arrived.allow), 0 sites whose value names are data (scripts\settings\data-names.allow)", "BUILD PASSED")
Test-Case "a build that skips the self-tests warns, and its last line says they were skipped" `
    @{ Code = $r.Code; Output = $r.Output; Last = "" } "pass" @("WARNING: -SkipSelfTests")
Test-Fact "the last line of that build is not a bare BUILD PASSED" ((@($r.Output -split "`n" | Where-Object { $_.Trim() -ne "" })[-1]) -match '^BUILD PASSED, SELF-TESTS SKIPPED')
Write-Text $settings @("Stale settings reference")
Test-Case "a stale settings reference stops the build at the md2txt check" `
    (Invoke-Build $fx) "fail" @("md2txt check failed") @("lists check", "BUILD PASSED")
Write-Text $settings $generatedSettings
Write-Text $download @("Settings")
Test-Case "a missing download setting stops the build at the md2txt check" `
    (Invoke-Build $fx -CaptureStderr) "fail" `
    @("md2txt check failed", "settings-download.txt: missing names: RdcUsbFixture") @("lists check", "BUILD PASSED")
Write-Text $download @("RdcUsbFixture", ("x" * 300))
Test-Case "a long download line passes the md2txt check" `
    (Invoke-Build $fx) "pass" @("OK: settings-download.txt names every setting", "BUILD PASSED")
# Stub the general text check so the bare-LF case exercises md2txt.
Write-Text (Join-Path $fx "scripts/check-text.ps1") @('param([string]$Root)', 'exit 0')
[System.IO.File]::WriteAllBytes($download, [System.Text.Encoding]::ASCII.GetBytes("RdcUsbFixture`n"))
Test-Case "a bare LF in the download file stops the build at the md2txt check" `
    (Invoke-Build $fx -CaptureStderr) "fail" `
    @("md2txt check failed", "settings-download.txt: every line must end with CRLF") @("lists check", "BUILD PASSED")

}
if (Select-CheckGroup 4) {
# ---- the build's folder steps ------------------------------------------------------

# A fixture holds the build and its checks alone, not scripts\build-installer.ps1,
# so the unbuilt-folder cases are planted in src/installer, whose step is
# then not there; src/vxd's step is build-vxd.ps1, which build.ps1 calls.
$fx = New-Fixture "folder-excluded"
Write-Text (Join-Path $fx "src/installer/hidden.c") @("int x;")
Add-Content -LiteralPath (Join-Path $fx ".git/info/exclude") -Value "src/installer/hidden.c"
Test-Fact "the planted src/installer/hidden.c is one git does not list" ((Invoke-FixtureGit $fx @("ls-files", "--others", "--exclude-standard", "--", "src/installer")) -eq "")
Test-Case "a source file git excludes still stops the build at its folder" (Invoke-Build $fx) "fail" `
    @("src/installer holds source (src/installer/hidden.c", "but its build step, scripts\build-installer.ps1, is not there") @($importStep, "BUILD PASSED")

# The test driver of tests/ntwdm is built by scripts\build-ntwdm.ps1, which
# needs the kits; a fixture plants a stand-in for it, so that what is proved is
# that build.ps1 calls it where tests/ntwdm holds the driver and goes by its
# exit code, not the kits.
function Write-NtwdmStep {
    param([string]$Fixture, [int]$Exit)
    Write-Text (Join-Path $Fixture "scripts\build-ntwdm.ps1") @(
        "param([string]`$Root = `"`")",
        "Write-Host `"stand-in build-ntwdm.ps1 ran, exit $Exit`"",
        "exit $Exit")
}
$fx = New-Fixture "ntwdm-built"
Write-Text (Join-Path $fx "tests/ntwdm/rdcuwtst.c") @("int wtone;")
Write-NtwdmStep $fx 0
Test-Case "tests/ntwdm holding the test driver is built by its build step, and the build goes on" (Invoke-Build $fx) "pass" `
    @("== build tests/ntwdm: the WDM 1.0 test driver rdcuwtst.sys and its test program rdcuwctl.exe, x86", "stand-in build-ntwdm.ps1 ran, exit 0", "BUILD PASSED")
$fx = New-Fixture "ntwdm-fails"
Write-Text (Join-Path $fx "tests/ntwdm/rdcuwtst.c") @("int wtone;")
Write-NtwdmStep $fx 1
Test-Case "a failed build of tests/ntwdm stops the build" (Invoke-Build $fx) "fail" `
    @("stand-in build-ntwdm.ps1 ran, exit 1", "build tests/ntwdm: the WDM 1.0 test driver rdcuwtst.sys and its test program rdcuwctl.exe, x86 failed (exit 1)") @($importStep, "BUILD PASSED")
$fx = New-Fixture "ntwdm-absent"
Write-NtwdmStep $fx 1
Test-Case "with no test driver in tests/ntwdm the step is not run" (Invoke-Build $fx) "pass" @("BUILD PASSED") @("stand-in build-ntwdm.ps1 ran")

# src/vxd is built by scripts\build-vxd.ps1, which needs its kits; a stand-in
# as for tests/ntwdm.
function Write-VxdStep {
    param([string]$Fixture, [int]$Exit)
    Write-Text (Join-Path $Fixture "scripts\build-vxd.ps1") @(
        "param([string]`$Root = `"`")",
        "Write-Host `"stand-in build-vxd.ps1 ran, exit $Exit`"",
        "exit $Exit")
}
$fx = New-Fixture "vxd-built"
Write-Text (Join-Path $fx "src/vxd/vxdone.c") @("int vxdone;")
Write-VxdStep $fx 0
Test-Case "src/vxd holding source is built by its build step, and the build goes on" (Invoke-Build $fx) "pass" `
    @("== build src/vxd: RDCUPFW.VXD of 98 SE and ME", "stand-in build-vxd.ps1 ran, exit 0", "== build src/wdm", "BUILD PASSED")
$fx = New-Fixture "vxd-fails"
Write-Text (Join-Path $fx "src/vxd/vxdone.c") @("int vxdone;")
Write-VxdStep $fx 1
Test-Case "a failed build of src/vxd stops the build" (Invoke-Build $fx) "fail" `
    @("stand-in build-vxd.ps1 ran, exit 1") @("== build src/wdm", $importStep, "BUILD PASSED")
$fx = New-Fixture "folder-output"
Write-Binary (Join-Path $fx "src/wdm/objfre/i386/rdcutest.obj") ([byte[]](0x4C, 0x01))
Test-Case "a build output in an output folder beside the source is not source" (Invoke-Build $fx) "pass" @("src/wdm holds no source yet", "BUILD PASSED")

# rdc-usb-core's host tests are a step of the build (task 0.6): a stand-in of
# the core's scripts\test-usb.ps1 that fails stops the build, one that passes
# lets it go on, and a build with no such core says that nothing ran.
function Write-CoreTests {
    param([string]$Name, [int]$Exit)
    $core = Join-Path $runDir $Name
    New-Item -ItemType Directory -Path (Join-Path $core "src\include") -Force | Out-Null
    Write-Text (Join-Path $core "scripts\test-usb.ps1") @(
        "Write-Host `"stand-in test-usb.ps1 ran, exit $Exit, RDCU_REBUILD=`$env:RDCU_REBUILD`"",
        "exit $Exit")
    return $core
}
$fx = New-Fixture "core-tests-pass"
$coreArg = Write-CoreTests "core-tests-pass-core" 0
Test-Case "the core's host tests run, every test built again, and the build goes on" (Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $coreArg)) "pass" `
    @("== rdc-usb-core's host tests", "stand-in test-usb.ps1 ran, exit 0, RDCU_REBUILD=1", "BUILD PASSED")
$fx = New-Fixture "core-tests-fail"
$coreArg = Write-CoreTests "core-tests-fail-core" 1
Test-Case "a failing host test of the core stops the build before any folder is built" (Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $coreArg)) "fail" `
    @("stand-in test-usb.ps1 ran, exit 1") @("== build src/vxd", $importStep, "BUILD PASSED")
$fx = New-Fixture "core-tests-absent"
Test-Case "a tree with no core checkout says the core's host tests did not run" (Invoke-Build $fx) "pass" @("the core's host tests did not run", "BUILD PASSED")

# The build on several processes (-Jobs, scripts\stepsched.ps1) writes the log of the build run
# one step after another, with the same exit code, whether it passes or stops at a step.
$fx = New-Fixture "jobs-pass"
$coreArg = Write-CoreTests "jobs-pass-core" 0
$one = Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $coreArg, "-Jobs", "1")
$many = Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $coreArg, "-Jobs", "$Workers")
Test-Case "a build on two processes passes as the build on one does" $many "pass" @("== text check", "stand-in test-usb.ps1 ran, exit 0, RDCU_REBUILD=1", "BUILD PASSED")
Test-Fact "the log of a build on two processes holds the literal steps of a serial one" ($many.Output.Contains("== text check`nOK: text check: ") -and $many.Output.Contains("`n`n== lists check`nOK: lists check: ") -and $many.Output.Contains("`nBUILD PASSED"))
Test-Fact "a build on two processes writes the log of the build on one" (($one.Code -eq $many.Code) -and ($one.Output -eq $many.Output))
$fx = New-Fixture "jobs-fail"
$coreArg = Write-CoreTests "jobs-fail-core" 1
$one = Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $coreArg, "-Jobs", "1")
$many = Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $coreArg, "-Jobs", "$Workers")
Test-Case "a build on two processes stops at the step the build on one stops at, writing nothing after it" $many "fail" `
    @("stand-in test-usb.ps1 ran, exit 1", "failed (exit 1). The build stops here.") @("== build src/vxd", $importStep, "BUILD PASSED")
Test-Fact "a failing build on two processes gives the log and the exit code of the build on one" (($one.Code -eq $many.Code) -and ($one.Output -eq $many.Output))
$fx = New-Fixture "jobs-text"
Write-Binary (Join-Path $fx "scripts\planted.txt") ([byte[]](0x61, 0xE9, 0x0D, 0x0A))
$one = Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-Jobs", "1")
$many = Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-Jobs", "$Workers")
Test-Case "a fault in a source check stops a build on two processes before any folder is built" $many "fail" @("planted.txt") @("== build src/vxd", "BUILD PASSED")
Test-Fact "a fault in a source check gives the log and the exit code of the build on one, on two processes" (($one.Code -eq $many.Code) -and ($one.Output -eq $many.Output))

}
if (Select-CheckGroup 5) {
# ---- the core's pin (task 0.6) ------------------------------------------------------

# Each folder's build records the commit of rdc-usb-core it expects
# (src\wdm\core.commit and src\wdm\ehci\core.commit) and checks the core's
# checkout against it. A core
# repository of the fixture's own, its files in the folders the builds stage
# from, at six commits: A the pin; B, A with its README.md changed, outside
# every folder a build reads; and, each made on B, C with src/xhci changed, D
# with src/common changed, and E with src/usb4 changed. F is A with only
# src/common/rdcustart.h changed.
$pinCore = Join-Path $runDir "pin-core"
foreach ($f in @("src/include/rdcuhost.h", "src/include/rdcutypes.h", "src/common/rdcukept.c", "src/common/rdcukept.h",
                 "src/common/rdcufront.c", "src/common/rdcustart.h", "src/common/usblogw.c", "src/common/usblogw.h",
                 "src/common/usblogx.c", "src/common/usblogx.h",
                 "src/xhci/xhci_a.c", "src/xhci/xhci_func.c", "src/xhci/xhci_func.h", "src/xhci/xhci_hub.h", "src/xhci/xhci_types.h",
                 "src/xhci/xhci_xport.c", "src/xhci/xhci_xport.h",
                 "src/usb4/usb4_a.c")) {
    Write-Text (Join-Path $pinCore $f) @("/* fixture: $f */")
}
Write-Text (Join-Path $pinCore "README.md") @("# fixture core")
function Invoke-PinCommit {
    param([string]$Message)
    [void](Invoke-FixtureGit $pinCore @("add", "-A"))
    [void](Invoke-FixtureGit $pinCore @("-c", "user.name=fixture", "-c", "user.email=fixture@example.invalid", "commit", "-q", "-m", $Message))
    return (Invoke-FixtureGit $pinCore @("rev-parse", "HEAD")).Trim()
}
function Set-PinCore {
    param([string]$Commit)
    [void](Invoke-FixtureGit $pinCore @("checkout", "-q", "--detach", $Commit))
}
[void](Invoke-FixtureGit $pinCore @("init", "-q"))
$pinA = Invoke-PinCommit "A"
Write-Text (Join-Path $pinCore "README.md") @("# fixture core", "", "B")
$pinB = Invoke-PinCommit "B"
Write-Text (Join-Path $pinCore "src/xhci/xhci_a.c") @("/* fixture: src/xhci/xhci_a.c, C */")
$pinC = Invoke-PinCommit "C"
Set-PinCore $pinB
Write-Text (Join-Path $pinCore "src/common/rdcukept.c") @("/* fixture: src/common/rdcukept.c, D */")
$pinD = Invoke-PinCommit "D"
Set-PinCore $pinB
Write-Text (Join-Path $pinCore "src/usb4/usb4_a.c") @("/* fixture: src/usb4/usb4_a.c, E */")
$pinE = Invoke-PinCommit "E"
Set-PinCore $pinA
Write-Text (Join-Path $pinCore "src/common/rdcustart.h") @("/* fixture: src/common/rdcustart.h, F */")
$pinF = Invoke-PinCommit "F"
Set-PinCore $pinA

function Copy-BuildStep {
    # A folder's own build script, which the fixture's scripts\ lacks.
    param([string]$Fixture, [string]$Name)
    Copy-Item -LiteralPath (Join-Path $repo "scripts\$Name") -Destination (Join-Path $Fixture "scripts\$Name")
}
function Write-Pin {
    param([string]$Fixture, [string]$Rel, [string[]]$Lines)
    Write-Text (Join-Path $Fixture $Rel) (@("# the core's commit (fixture)") + $Lines)
}

# src\wdm's build (scripts\build-wdm.ps1). The fixture's tree has what the
# script reads before its kits, and no kit, so a core it accepts takes it as
# far as the kit, and a core it refuses stops it before.
$fx = New-Fixture "pin-wdm"
Copy-BuildStep $fx "build-wdm.ps1"
Write-Text (Join-Path $fx "src/wdm/xhci_hlpr.c") @("int hlpr;")
Write-Text (Join-Path $fx "src/wdm/xhci_hlpr.h") @("extern int hlpr;")
Write-Text (Join-Path $fx "src/wdm/rdcuplat.c") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/rdcuplat.h") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/rdcuplatp.h") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/hlpr/README.md") @("# hlpr")
Write-Text (Join-Path $fx "src/include/rdcu_fixture.h") @("/* fixture */")
Write-Pin $fx "src/wdm/core.commit" @($pinA)
$noKit = Join-Path $fx "no-kit"
$wdmArgs = @("-Arch", "x86", "-Flavour", "release", "-CoreDir", $pinCore, "-Ddk", $noKit, "-Wdk", $noKit)
$wdmPin = "the commit src\wdm\core.commit expects"
$wdmKit = "x86: no kit at $noKit"
Test-Case "src\wdm's build takes the core at the commit its pin names, and goes on to the kit" (Invoke-Script $fx "build-wdm.ps1" $wdmArgs) "fail" `
    @($wdmKit) @("rdc-usb-core is at", "WARNING: rdc-usb-core")
Set-PinCore $pinB
Test-Case "src\wdm's build takes a later core whose folders it builds from are the pin's, and says so" (Invoke-Script $fx "build-wdm.ps1" $wdmArgs) "fail" `
    @("rdc-usb-core is at $pinB; its files under src/xhci, src/include, src/common/rdcukept.c, src/common/rdcukept.h, src/common/rdcufront.c, src/common/rdcustart.h, src/common/usblogw.c, src/common/usblogw.h, src/common/usblogx.c, src/common/usblogx.h are those of $pinA, $wdmPin", $wdmKit) @("differ from those of")
Set-PinCore $pinC
Test-Case "a core whose src/xhci differs from the pin's stops src\wdm's build before the kit" (Invoke-Script $fx "build-wdm.ps1" $wdmArgs) "fail" `
    @("rdc-usb-core is at $pinC, whose files under src/xhci, src/include, src/common/rdcukept.c, src/common/rdcukept.h, src/common/rdcufront.c, src/common/rdcustart.h, src/common/usblogw.c, src/common/usblogw.h, src/common/usblogx.c, src/common/usblogx.h differ from those of $pinA, $wdmPin") @($wdmKit)
Set-PinCore $pinD
Test-Case "and one whose kept transfers' helper in src/common differs" (Invoke-Script $fx "build-wdm.ps1" $wdmArgs) "fail" `
    @("rdc-usb-core is at $pinD, whose files under src/xhci, src/include, src/common/rdcukept.c, src/common/rdcukept.h, src/common/rdcufront.c, src/common/rdcustart.h, src/common/usblogw.c, src/common/usblogw.h, src/common/usblogx.c, src/common/usblogx.h differ from those of $pinA, $wdmPin") @($wdmKit)
Set-PinCore $pinF
Test-Case "a core with only rdcustart.h changed stops src\wdm's build before the kit" (Invoke-Script $fx "build-wdm.ps1" $wdmArgs) "fail" `
    @("rdc-usb-core is at $pinF, whose files under src/xhci, src/include, src/common/rdcukept.c, src/common/rdcukept.h, src/common/rdcufront.c, src/common/rdcustart.h, src/common/usblogw.c, src/common/usblogw.h, src/common/usblogx.c, src/common/usblogx.h differ from those of $pinA, $wdmPin") @($wdmKit)
Set-PinCore $pinE
Test-Case "and one whose src/usb4 differs" (Invoke-Script $fx "build-wdm.ps1" $wdmArgs) "fail" `
    @("rdc-usb-core is at $pinE, whose files under src/usb4 differ from those of $pinA, $wdmPin") @($wdmKit)
Set-PinCore $pinA
Write-Text (Join-Path $pinCore "src/xhci/xhci_a.c") @("/* fixture: changed in the working tree */")
Test-Case "a change in the core's working tree under a folder built from is warned of, and built as it is" (Invoke-Script $fx "build-wdm.ps1" $wdmArgs) "fail" `
    @("WARNING: rdc-usb-core has 1 changed file(s) under src/xhci, src/include, src/common/rdcukept.c, src/common/rdcukept.h, src/common/rdcufront.c, src/common/rdcustart.h, src/common/usblogw.c, src/common/usblogw.h, src/common/usblogx.c, src/common/usblogx.h at $pinCore", "which is not commit $pinA", $wdmKit)
[void](Invoke-FixtureGit $pinCore @("checkout", "-q", "--", "src/xhci/xhci_a.c"))
Write-Pin $fx "src/wdm/core.commit" @($pinA, $pinB)
Test-Case "a pin file naming two commits stops src\wdm's build" (Invoke-Script $fx "build-wdm.ps1" $wdmArgs) "fail" `
    @("src\wdm\core.commit holds no single 40-digit commit") @($wdmKit)
Write-Pin $fx "src/wdm/core.commit" @("0123456789abcdef0123456789abcdef01234567")
Test-Case "a pin naming a commit the core does not hold stops src\wdm's build" (Invoke-Script $fx "build-wdm.ps1" $wdmArgs) "fail" `
    @("rdc-usb-core at $pinCore holds no commit 0123456789abcdef0123456789abcdef01234567, which src\wdm\core.commit names") @("differ from those of", $wdmKit)

# src\wdm\ehci's build (scripts\build-ehci.ps1): its INF's rules and a
# stand-in kit's setenv.bat come first; the fixture's core has no src/uhci,
# src/ohci or src/ehci (design record 0052, section 7, stages all three),
# which the script looks for only after the check, so a core it accepts
# stops it at the first, src/uhci.
$fx = New-Fixture "pin-ehci"
Copy-BuildStep $fx "build-ehci.ps1"
Write-Text (Join-Path $fx "src/wdm/ehci/rdcuehci.inf") $ehciInf
Write-Text (Join-Path $fx "kit/bin/setenv.bat") @("@rem fixture")
Write-Text (Join-Path $fx "src/include/rdcu_version.h") @("/* fixture */")
Write-Text (Join-Path $fx "src/include/rdcu_sfr.h") @("/* fixture */")
Write-Text (Join-Path $fx "src/include/rdculogx.h") @("/* fixture */")
Write-Text (Join-Path $fx "src/include/rdculvl.h") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/rdcu_dname.c") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/rdcu_dname.h") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/rdcu_usbid.c") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/rdcu_usbid.h") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/rdcuplat.c") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/rdcuplat.h") @("/* fixture */")
Write-Text (Join-Path $fx "src/wdm/rdcuplatp.h") @("/* fixture */")
foreach ($coexFile in @("rdcumap.h", "rdcu_coex.c", "rdcu_coex.h", "rdcu_coexk.c", "rdcu_coexk.h", "rdcu_lgx.c", "rdcu_lgx.h")) {
    Write-Text (Join-Path $fx "src/wdm/$coexFile") @("/* fixture */")
}
Write-Pin $fx "src/wdm/ehci/core.commit" @($pinA)
$ehciArgs = @("-Flavour", "release", "-CoreDir", $pinCore, "-Ddk", (Join-Path $fx "kit"))
$ehciPin = "the commit src\wdm\ehci\core.commit expects"
Set-PinCore $pinC
Test-Case "src\wdm\ehci's build takes a core whose change is in no file it builds from" (Invoke-Script $fx "build-ehci.ps1" $ehciArgs) "fail" `
    @("rdc-usb-core is at $pinC; its files under src/include, src/common, src/uhci, src/ohci, src/ehci, src/xhci/xhci_func.c", "are those of $pinA, $ehciPin", "rdc-usb-core at $pinCore has no src/uhci") @("differ from those of")
Set-PinCore $pinD
Test-Case "a core whose src/common differs from the pin's stops src\wdm\ehci's build" (Invoke-Script $fx "build-ehci.ps1" $ehciArgs) "fail" `
    @("rdc-usb-core is at $pinD, whose files under src/include, src/common, src/uhci, src/ohci, src/ehci", "differ from those of $pinA, $ehciPin") @("are those of $pinA, $ehciPin", "rdc-usb-core at $pinCore has no src/uhci")
Write-Pin $fx "src/wdm/ehci/core.commit" @("0123456789abcdef0123456789abcdef01234567")
Test-Case "a pin naming a commit the core does not hold stops src\wdm\ehci's build" (Invoke-Script $fx "build-ehci.ps1" $ehciArgs) "fail" `
    @("rdc-usb-core at $pinCore holds no commit 0123456789abcdef0123456789abcdef01234567, which src\wdm\ehci\core.commit names") @("differ from those of", "rdc-usb-core at $pinCore has no src/ehci")
Set-PinCore $pinA

# Alter one property at a time and read the standalone check's diagnosis.
$ehciFixturePath = Join-Path $fx "src/wdm/ehci/rdcuehci.inf"
$ehciCheck = Join-Path $fx "scripts/check-ehci-inf.ps1"
$ehciText = $ehciInf -join "`n"
$ehciCases = @(
    @{ Name = "passes with equivalent whitespace, copy list order and a hexadecimal flag"
       Old = $ehciText
       New = $ehciText.Replace("LayoutFile=layout.inf", "LayoutFile = layout.inf").Replace(
           "Ehci.CopyOS=10,System32\Drivers", "Ehci.CopyOS = 10, System32\Drivers").Replace(
           $ehciCopy, "CopyFiles = Ehci.CopyOS, Ehci.CopyFiles").Replace("usbd.sys,,,16", "usbd.sys , , , 0x10")
       Expect = "pass"; Message = "copy rules hold" }
    @{ Name = "needs the Windows layout"; Old = "LayoutFile=layout.inf"; New = ""
       Expect = "fail"; Message = "must use layout.inf" }
    @{ Name = "targets the Windows driver directory"; Old = "Ehci.CopyOS=10,System32\Drivers"; New = "Ehci.CopyOS=11"
       Expect = "fail"; Message = "must use layout.inf and target" }
    @{ Name = "requires the copy on 98 SE and ME"; Old = "[Ehci.Dev]`n$ehciCopy"; New = "[Ehci.Dev]`nCopyFiles=Ehci.CopyFiles"
       Expect = "fail"; Message = "[Ehci.Dev] must queue both" }
    @{ Name = "requires the copy on 2000 and XP"; Old = "[Ehci.Dev.NTx86]`n$ehciCopy"; New = "[Ehci.Dev.NTx86]`nCopyFiles=Ehci.CopyFiles"
       Expect = "fail"; Message = "[Ehci.Dev.NTx86] must queue both" }
    @{ Name = "keeps the copy off other install sections"; Old = "[Ehci.CopyOS]"; New = "[Hub.Dev]`nCopyFiles = Ehci.CopyOS`n[Ehci.CopyOS]"
       Expect = "fail"; Message = "[Hub.Dev] queues Ehci.CopyOS outside" }
    @{ Name = "copies only usbd.sys"; Old = "usbd.sys,,,16"; New = "usbd.sys,,,16`nusbui.dll,,,16"
       Expect = "fail"; Message = "must copy only usbd.sys" }
    @{ Name = "forbids additional copy flags"; Old = "usbd.sys,,,16"; New = "usbd.sys,,,0x11"
       Expect = "fail"; Message = "COPYFLG_NO_OVERWRITE" }
    @{ Name = "keeps usbd.sys off the package source list"; Old = "rdcuehci.sys=1"; New = "rdcuehci.sys=1`n[SourceDisksFiles.x86]`nusbd.sys=1"
       Expect = "fail"; Message = "[SourceDisksFiles.x86] lists usbd.sys as a package file" }
    @{ Name = "requires the Vista models decoration"; Old = ",NTx86.6.0"; New = ""
       Expect = "fail"; Message = "[Manufacturer] must name" }
    @{ Name = "leaves the Vista models section empty"; Old = "[EhciModels.NTx86.6.0]"; New = "[EhciModels.NTx86.6.0]`n%EhciDesc%=Ehci.Dev,PCI\CC_0C0320"
       Expect = "fail"; Message = "[EhciModels.NTx86.6.0] must be present and empty" }
    @{ Name = "requires both models to select Ehci.Dev"; Old = "%EhciDesc%=Ehci.Dev,"; New = "%EhciDesc%=Other.Dev,"
       Expect = "fail"; Message = "[EhciModels] must match the EHCI PCI class to Ehci.Dev" }
    @{ Name = "accepts only the EHCI class PCI ID"; Old = "[EhciModels]"; New = "[EhciModels]`n%EhciDesc%=Ehci.Dev,PCI\VEN_1234&DEV_5678"
       Expect = "fail"; Message = "is the only PCI id allowed" }
)
foreach ($case in $ehciCases) {
    Write-Text $ehciFixturePath ($ehciText.Replace($case.Old, $case.New) -split "`n")
    $output = & $powershell -NoProfile -ExecutionPolicy Bypass -File $ehciCheck -Path $ehciFixturePath
    # Case count: 13
    Test-Case "the EHCI INF $($case.Name)" @{ Code = $LASTEXITCODE; Output = (@($output) -join "`n") } $case.Expect @($case.Message)
}

# Exercise the Windows-source copy against the webcam INF shipped by the build.
$videoFixturePath = Join-Path $fx "src/wdm/class/rdcuvdu.inf"
$videoCheck = Join-Path $fx "scripts/check-video-inf.ps1"
$videoText = [System.IO.File]::ReadAllLines((Join-Path $repo "src/wdm/class/rdcuvdu.inf")) -join "`n"
$videoCases = @(
    @{ Name = "queues STREAM.SYS only on Windows 9x"; Old = $videoText; New = $videoText
       Expect = "pass"; Message = "copy rules hold" }
    @{ Name = "accepts equivalent quoting and copy list order"
       Old = 'CopyFiles=Driver.Copy,Driver.CopyOS'
       New = 'CopyFiles = "Driver.CopyOS", Driver.Copy'
       Expect = "pass"; Message = "copy rules hold" }
    @{ Name = "accepts the hexadecimal no-overwrite flag"; Old = "stream.sys,,,16"; New = "stream.sys , , , 0x10"
       Expect = "pass"; Message = "copy rules hold" }
    @{ Name = "requires a Windows layout declaration"
       Old = "LayoutFile=layout.inf,layout1.inf,layout2.inf"; New = ""
       Expect = "fail"; Message = "must use layout.inf,layout1.inf,layout2.inf" }
    @{ Name = "rejects the old single-file Windows layout"
       Old = "LayoutFile=layout.inf,layout1.inf,layout2.inf"; New = "LayoutFile=layout.inf"
       Expect = "fail"; Message = "must use layout.inf,layout1.inf,layout2.inf" }
    @{ Name = "requires the layout for vfwwdm.drv"
       Old = "LayoutFile=layout.inf,layout1.inf,layout2.inf"; New = "LayoutFile=layout.inf,layout1.inf"
       Expect = "fail"; Message = "must use layout.inf,layout1.inf,layout2.inf" }
    @{ Name = "targets the Windows driver directory"; Old = "Driver.CopyOS=10,System32\Drivers"; New = "Driver.CopyOS=11"
       Expect = "fail"; Message = "must target System32\Drivers" }
    @{ Name = "requires the copy on Windows 9x"; Old = "CopyFiles=Driver.Copy,Driver.CopyOS"; New = "CopyFiles=Driver.Copy"
       Expect = "fail"; Message = "[Driver] must queue both" }
    @{ Name = "keeps the copy off the NT install section"; Old = "CopyFiles=Driver.Copy`n"; New = "CopyFiles=Driver.Copy,Driver.CopyOS`n"
       Expect = "fail"; Message = "[Driver.NT] must queue only" }
    @{ Name = "keeps the copy off other sections"; Old = "[Driver.Interfaces]"; New = "[Driver.Interfaces]`nCopyFiles=Driver.CopyOS"
       Expect = "fail"; Message = "queues the Windows-source copy outside [Driver]" }
    @{ Name = "requires the Windows copy section"; Old = "[Driver.CopyOS]`nstream.sys,,,16"; New = ""
       Expect = "fail"; Message = "[Driver.CopyOS] must copy only stream.sys" }
    @{ Name = "copies only stream.sys from Windows"; Old = "stream.sys,,,16"; New = "ks.sys,,,16"
       Expect = "fail"; Message = "must copy only stream.sys" }
    @{ Name = "preserves an existing stream.sys"; Old = "stream.sys,,,16"; New = "stream.sys,,,0"
       Expect = "fail"; Message = "COPYFLG_NO_OVERWRITE" }
    @{ Name = "keeps stream.sys out of the package copy"; Old = "[Driver.Copy]`nrdcuvdu.sys"; New = "[Driver.Copy]`nrdcuvdu.sys`nstream.sys"
       Expect = "fail"; Message = "[Driver.Copy] must copy only rdcuvdu.sys" }
    @{ Name = "keeps stream.sys off the package source list"; Old = "rdcuvdu.sys=1"; New = "rdcuvdu.sys=1`n[SourceDisksFiles.x86]`nstream.sys=1"
       Expect = "fail"; Message = "[SourceDisksFiles.x86] lists stream.sys as a package file" }
)
foreach ($case in $videoCases) {
    Write-Text $videoFixturePath ($videoText.Replace($case.Old, $case.New) -split "`n")
    $output = & $powershell -NoProfile -ExecutionPolicy Bypass -File $videoCheck -Path $videoFixturePath
    # Case count: 15
    Test-Case "the webcam INF $($case.Name)" @{ Code = $LASTEXITCODE; Output = (@($output) -join "`n") } $case.Expect @($case.Message)
}

# The whole build (scripts\build.ps1) hands each folder's build the core at
# that folder's own pin (common.psm1, Get-PinnedCheckout; roadmap question
# 709): the checkout itself where its head is that commit, else a clone of
# it at that commit under obj\pins. Stand-ins for src\wdm's and
# src\wdm\ehci's steps print the core they were given and its head; the
# steps after them (the class images, the packages) are stand-ins too.
function Write-PinStep {
    param([string]$Fixture, [string]$Name)
    Write-Text (Join-Path $Fixture "scripts\$Name") @(
        "param([string]`$Root = `"`", [string]`$CoreDir = `"`", [string]`$ClassDir = `"`")",
        '$ErrorActionPreference = "Stop"',
        "`$h = (& git -C `$CoreDir rev-parse HEAD).Trim()",
        "Write-Host `"stand-in $Name given `$CoreDir at `$h`"",
        "exit 0")
}
function New-PinBuildFixture {
    param([string]$Name, [string]$WdmPin, [string]$EhciPin)
    $f = New-Fixture $Name
    Write-PinStep $f "build-wdm.ps1"
    Write-PinStep $f "build-ehci.ps1"
    foreach ($step in @("build-pages.ps1", "build-usbd.ps1")) {
        Write-Text (Join-Path $f "scripts\$step") @('param([string]$Root)', 'exit 0')
    }
    Write-PinStep $f "build-class.ps1"
    Write-PinStep $f "make-packages.ps1"
    Write-Pin $f "src/wdm/core.commit" @($WdmPin)
    Write-Pin $f "src/wdm/ehci/core.commit" @($EhciPin)
    return $f
}
$coreName = Split-Path -Leaf $pinCore
Set-PinCore $pinB
$fx = New-PinBuildFixture "pin-build-own" $pinB $pinB
Test-Case "the whole build gives a folder the core's checkout itself where its head is the folder's pin" (Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $pinCore)) "pass" `
    @("stand-in build-wdm.ps1 given $pinCore at $pinB", "stand-in build-ehci.ps1 given $pinCore at $pinB", "BUILD PASSED") @("obj\pins")
Write-Text (Join-Path $fx "scripts\make-packages.ps1") @(
    'param($Root, $ClassDir, $CoreDir, [switch]$NoFloppy, [string]$BootInputs, [string]$ReleaseScope, [switch]$Release, [string]$CutDate)',
    'Write-Host "packaging scope $ReleaseScope"',
    'if ($CutDate) { Write-Host "package cut date $CutDate" }',
    'Write-Host "packaging Release=$Release date=$env:RDCU_DRIVERVER_DATE"',
    'if ($ReleaseScope -in @("98-up", "noboot") -and !$NoFloppy) { Write-Host "scoped package"; exit 0 }',
    'if ($NoFloppy -and !$BootInputs) {',
    '    if ($Release) { Write-Host "partial package refused with -Release"; exit 1 }',
    '    Write-Host "partial package"; exit 0',
    '}',
    'if (!$NoFloppy -and $BootInputs -eq (Join-Path $Root "supplied boot")) { Write-Host "complete package"; exit 0 }',
    'exit 1')
Write-Text (Join-Path $fx "src\tree\fixture.c") @("int tree;")
Write-Text (Join-Path $fx "scripts\build-tree.ps1") @(
    'param($Root, $CoreDir)',
    'if ($env:RDCU_DRIVERVER_DATE) { Write-Host "Tree date $env:RDCU_DRIVERVER_DATE" }',
    'else { Write-Host "Tree compiler clock" }')
$savedBootInputs = $env:RDCU_BOOT_INPUTS
$savedBuildDate = $env:RDCU_DRIVERVER_DATE
try {
    $env:RDCU_BOOT_INPUTS = $null
    $env:RDCU_DRIVERVER_DATE = $null
    $today = (Get-Date).ToString("MM/dd/yyyy", [Globalization.CultureInfo]::InvariantCulture)
    Test-Case "the whole build uses partial packaging and reaches its final checks without BOOT inputs" `
        (Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $pinCore, "-ReleaseScope", "full")) "pass" `
        @("fixture: no first-arrival catalog", "fixture: no installer guard table",
          "NOTE: check-f6-oem: no src\wdm\txtsetup.oem or src\wdm\txtsetup-amd64.oem in the tree, nothing checked",
          "Tree compiler clock", "BOOT inputs absent", "partial package", "packaging Release=False date=$today",
          "import check, flavour release", "key check", "BUILD PASSED")
    $suppliedBoot = Join-Path $fx "supplied boot"
    Test-Case "the whole build passes supplied BOOT inputs to complete packaging" `
        (Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $pinCore, "-BootInputs", $suppliedBoot)) "pass" `
        @("complete package", "key check", "BUILD PASSED") @("partial package")
    $env:RDCU_DRIVERVER_DATE = "11/29/2026"
    Write-Text (Join-Path $fx "out\pkg\release\a.inf") @("[Version]", "DriverVer=11/29/2026,0.1.0.0")
    Write-Text (Join-Path $fx "scripts\build-rc.ps1") @(
        'param($Root, $ClassDir, $ReleaseScope)',
        'Write-Host "build-rc scope $ReleaseScope date=$env:RDCU_DRIVERVER_DATE"')
    Test-Case "full RC without BOOT uses pinned partial packaging and reaches RC collection" `
        (Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $pinCore, "-ReleaseScope", "full", "-Rc")) "pass" `
        @("partial package", "packaging Release=False date=11/29/2026", "package cut date 11/29/2026",
          "build-rc scope full date=11/29/2026", "BUILD PASSED") @("partial package refused")
    $env:RDCU_DRIVERVER_DATE = $null
    Write-Text (Join-Path $fx "src\installer\fixture.c") @("int installer;")
    Write-Text (Join-Path $fx "src\wdm\cm\cm_oscp.c") @("int cm;")
    Write-Text (Join-Path $fx "src\bootconv\fixture.c") @("int bootconv;")
    foreach ($step in @("build-class", "build-installer", "build-bootconv", "check-imports", "build-rc")) {
        Write-Text (Join-Path $fx "scripts\$step.ps1") @(
            'param($Root, $ClassDir, $CoreDir, $Flavour, $ReleaseScope)',
            ('Write-Host "{0} scope $ReleaseScope date=$env:RDCU_DRIVERVER_DATE"' -f $step),
            'if ($ReleaseScope -notin @("98-up", "noboot")) { exit 1 }')
    }
    $rcBuildArgs = @("-SkipSelfTests", "-CoreDir", $pinCore, "-ReleaseScope", "98-up", "-Rc")
    Test-Case "the whole build refuses RC without a date before building Tree or packages" (Invoke-Script $fx "build.ps1" $rcBuildArgs) "fail" `
        @("-Rc requires RDCU_DRIVERVER_DATE") @("Tree compiler clock", "packaging scope")
    $env:RDCU_DRIVERVER_DATE = "02/03/2031"
    Test-Case "98-up reaches every scoped step, including RC, without hosted steps" `
        (Invoke-Script $fx "build.ps1" $rcBuildArgs) "pass" `
        @("fixture: no first-arrival catalog", "fixture: no installer guard table",
          "build-class scope 98-up", "build-installer scope 98-up", "scoped package",
          "Tree date 02/03/2031", "packaging Release=True date=02/03/2031",
          "packaging scope 98-up", "check-imports scope 98-up", "build-rc scope 98-up date=02/03/2031", "BUILD PASSED") `
        @("Windows 95 property-page", "rdcuusbd.sys, x86", "build-bootconv scope 98-up", "BOOT inputs absent", "check-f6-oem")
    # noboot: the older systems' steps as in full, the USB boot steps as in 98-up.
    $nobootBuildArgs = @("-SkipSelfTests", "-CoreDir", $pinCore, "-ReleaseScope", "noboot", "-BootInputs", $suppliedBoot, "-Rc")
    Test-Case "noboot reaches the older systems' steps and skips the boot steps, BOOT inputs ignored" `
        (Invoke-Script $fx "build.ps1" $nobootBuildArgs) "pass" `
        @("build-class scope noboot", "build-installer scope noboot", "scoped package", "Windows 95 property-page",
          "rdcuusbd.sys, x86", "NOTE: check-f6-oem", "packaging scope noboot", "check-imports scope noboot",
          "build-rc scope noboot date=02/03/2031", "BUILD PASSED") `
        @("build-bootconv scope", "BOOT inputs absent", "complete package", "partial package")
} finally {
    $env:RDCU_BOOT_INPUTS = $savedBootInputs
    $env:RDCU_DRIVERVER_DATE = $savedBuildDate
}

# Both package inputs must be built before package assembly. Only the WDM
# pin holds the qualifying core's guide and builder. The stand-ins write
# markers for the package step to check without feeding fake images to the
# binary checks.
Write-Text (Join-Path $pinCore "rdcuqual\hardware-testing.md") @("# field guide (fixture)")
$guidePin = Invoke-PinCommit "guide"
Write-Text (Join-Path $pinCore "scripts\build-rdcuqual.ps1") @(
    'param([string]$Watcom)',
    '$core = Join-Path $PSScriptRoot ".."',
    '$head = (& git -C $core rev-parse HEAD).Trim()',
    'if (!$PSBoundParameters.ContainsKey("Watcom")) { $Watcom = "core kit detection" }',
    'Write-Host "stand-in RDCUQUAL at $head with $Watcom"',
    'if ($Watcom -eq "broken-kit") { exit 7 }',
    'New-Item -ItemType Directory -Path (Join-Path $core "out\rdcuqual-build\rdcuqual") -Force | Out-Null',
    'Set-Content -LiteralPath (Join-Path $core "out\rdcuqual-build\rdcuqual\rdcuqual.exe.built") -Value "fixture EXE"',
    'exit 0')
Write-Text (Join-Path $pinCore ".gitignore") @("/out/")
$qualPin = Invoke-PinCommit "RDCUQUAL"
Set-PinCore $pinB
$fx = New-PinBuildFixture "release-input-build" $qualPin $pinB
Write-Text (Join-Path $fx "src/vxd/vxdone.c") @("int vxdone;")
Write-Text (Join-Path $fx "scripts\build-vxd.ps1") @(
    'param([string]$Root)',
    'New-Item -ItemType Directory -Path (Join-Path $Root "out\vxd\x86") -Force | Out-Null',
    'Set-Content -LiteralPath (Join-Path $Root "out\vxd\x86\RDCUPFW.VXD.built") -Value "fixture VxD"',
    'exit 0')
Write-Text (Join-Path $fx "scripts\make-packages.ps1") @(
    'param($Root, $ClassDir, $CoreDir, [switch]$NoFloppy, [string]$BootInputs)',
    'if (!(Test-Path -LiteralPath (Join-Path $Root "out\vxd\x86\RDCUPFW.VXD.built"))) { exit 2 }',
    'if (!(Test-Path -LiteralPath (Join-Path $CoreDir "out\rdcuqual-build\rdcuqual\rdcuqual.exe.built"))) { exit 3 }',
    'Write-Host "both release build inputs present"',
    'exit 0')
$savedRdcuWatcom = $env:RDCU_WATCOM
$savedWatcom = $env:WATCOM
try {
    $env:RDCU_WATCOM = "release-kit"
    $env:WATCOM = "alternate-kit"
    $argsForRelease = @("-SkipSelfTests", "-CoreDir", $pinCore)
    $result = Invoke-Script $fx "build.ps1" $argsForRelease
    Test-Case "the release build builds both package inputs using the WDM pin and the selected Watcom kit" $result "pass" `
        @("stand-in RDCUQUAL at $qualPin with release-kit", "both release build inputs present", "BUILD PASSED")
    $env:RDCU_WATCOM = $null
    Test-Case "the release build uses WATCOM when RDCU_WATCOM is unset" `
        (Invoke-Script $fx "build.ps1" $argsForRelease) "pass" `
        @("stand-in RDCUQUAL at $qualPin with alternate-kit", "both release build inputs present")
    $env:WATCOM = $null
    Test-Case "the release build leaves kit detection to the core when no kit is configured" `
        (Invoke-Script $fx "build.ps1" $argsForRelease) "pass" `
        @("stand-in RDCUQUAL at $qualPin with core kit detection", "both release build inputs present")
    $localKit = Join-Path $fx "tools\watcom"
    New-Item -ItemType Directory -Path $localKit | Out-Null
    Test-Case "the release build uses tools\watcom when both kit variables are unset" `
        (Invoke-Script $fx "build.ps1" $argsForRelease) "pass" `
        @("stand-in RDCUQUAL at $qualPin with $localKit", "both release build inputs present")
    $env:RDCU_WATCOM = "broken-kit"
    $result = Invoke-Script $fx "build.ps1" $argsForRelease
    Test-Case "a failing RDCUQUAL build stops the release build before packaging" $result "fail" `
        @("stand-in RDCUQUAL at $qualPin with broken-kit", "RDCUQUAL for the packages (its scripts\build-rdcuqual.ps1) failed (exit 7)") `
        @("== packages and base downloads", "BUILD PASSED")
    Test-Fact "the release build returns the RDCUQUAL step's exit code" ($result.Code -eq 7)
    Write-Pin $fx "src/wdm/core.commit" @($guidePin)
    $result = Invoke-Script $fx "build.ps1" $argsForRelease
    Test-Case "a core with the guide and no builder stops the release build before packaging" $result "fail" `
        @("build RDCUQUAL: the pinned core holds the field guide but its build script is missing") `
        @("== packages and base downloads", "BUILD PASSED")
    Test-Fact "the missing RDCUQUAL builder stop returns exit 1" ($result.Code -eq 1)
} finally {
    $env:RDCU_WATCOM = $savedRdcuWatcom
    $env:WATCOM = $savedWatcom
}

$fx = New-PinBuildFixture "release-input-guide-at-pin" $qualPin $qualPin
Set-PinCore $qualPin
$guidePath = Join-Path $pinCore "rdcuqual\hardware-testing.md"
Remove-Item -LiteralPath $guidePath
$result = Invoke-Script $fx "build.ps1" $argsForRelease
Test-Case "the release build requires a guide held by the pin even when it is missing from the working tree" $result "fail" `
    @("build RDCUQUAL: the pinned core holds the field guide but it is missing from the checkout") `
    @("stand-in RDCUQUAL", "== packages and base downloads", "BUILD PASSED")
Test-Fact "the missing RDCUQUAL guide stop returns exit 1" ($result.Code -eq 1)
Set-PinCore $pinB

$fx = New-PinBuildFixture "release-input-pin-read-fails" $pinB $pinB
$unreadablePin = "0123456789abcdef0123456789abcdef01234567"
# The class step runs after pin resolution. Change the pin there to make
# git ls-tree fail during the dispatcher's later guide check.
Write-Text (Join-Path $fx "scripts\build-class.ps1") @(
    'param($Root, $ClassDir, $CoreDir)',
    "Set-Content -LiteralPath (Join-Path `$Root 'src\wdm\core.commit') -Value '$unreadablePin' -Encoding ASCII",
    'exit 0')
$result = Invoke-Script $fx "build.ps1" $argsForRelease
Test-Case "failure to read the pinned guide stops dispatch before packaging" $result "fail" `
    @("build RDCUQUAL: git ls-tree $unreadablePin -- rdcuqual/hardware-testing.md failed") `
    @("== build rdc-usb-core's RDCUQUAL", "== packages and base downloads", "BUILD PASSED")
Test-Fact "the RDCUQUAL pin read failure returns exit 1" ($result.Code -eq 1)
$fx = New-PinBuildFixture "release-input-guide-off-pin" $pinB $pinB
Write-Text $guidePath @("# field guide (untracked fixture)")
# This case exercises dispatch through the package stand-in. The real
# packager rejects the untracked guide as a changed RDCUQUAL input.
Test-Case "with packaging stubbed, dispatch skips RDCUQUAL for a guide only in the working tree" `
    (Invoke-Script $fx "build.ps1" $argsForRelease) "pass" `
    @("stand-in make-packages.ps1 given $pinCore at $pinB") `
    @("== build rdc-usb-core's RDCUQUAL")
Remove-Item -LiteralPath $guidePath

$fx = New-PinBuildFixture "release-input-no-wdm-pin" $pinB $pinB
Remove-Item -LiteralPath (Join-Path $fx "src/wdm/core.commit")
Test-Case "with packaging stubbed, dispatch skips RDCUQUAL when the WDM pin is absent" `
    (Invoke-Script $fx "build.ps1" $argsForRelease) "pass" `
    @("stand-in make-packages.ps1 given $pinCore at $pinB", "BUILD PASSED") `
    @("== build rdc-usb-core's RDCUQUAL")

$fx = New-PinBuildFixture "pin-build-clones" $pinA $pinC
$wdmClone = Join-Path $fx ("obj\pins\{0}-{1}" -f $coreName, $pinA.Substring(0, 12))
$ehciClone = Join-Path $fx ("obj\pins\{0}-{1}" -f $coreName, $pinC.Substring(0, 12))
Test-Case "and each folder a clone at its own pin where the head is another commit, two pins two clones" (Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $pinCore)) "pass" `
    @("$pinCore is at $pinB; built from its commit $pinA, which $fx\src\wdm\core.commit names, in $wdmClone",
      "stand-in build-wdm.ps1 given $wdmClone at $pinA", "stand-in build-ehci.ps1 given $ehciClone at $pinC", "BUILD PASSED")
Test-Fact "the core's checkout is still at its own head after the build" ((Invoke-FixtureGit $pinCore @("rev-parse", "HEAD")).Trim() -eq $pinB)
Write-Text (Join-Path $wdmClone "src/xhci/xhci_a.c") @("/* fixture: changed in the clone */")
Test-Case "a clone under obj\pins that is no longer clean stops the build before the folder is built" (Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $pinCore)) "fail" `
    @("$wdmClone is not a clean checkout of ${pinA}: remove it. The build stops here.") @("stand-in build-wdm.ps1 given", $importStep, "BUILD PASSED")
$fx = New-PinBuildFixture "pin-build-missing" "0123456789abcdef0123456789abcdef01234567" $pinB
# The settings check, which reads the core's headers at each pin, is the
# first step to meet such a pin; it stops the build before any folder.
Test-Case "a pin naming a commit the core does not hold stops the whole build before any folder is built" (Invoke-Script $fx "build.ps1" @("-SkipSelfTests", "-CoreDir", $pinCore)) "fail" `
    @("src/wdm/core.commit: the check reads rdc-usb-core's headers", "holds no commit 0123456789abcdef0123456789abcdef01234567") @("stand-in build-wdm.ps1 given", $folderStep, $importStep, "BUILD PASSED")
Set-PinCore $pinA

}
if (Select-CheckGroup 6) {
# ---- the text check ---------------------------------------------------------------

$fx = New-Fixture "text-high-byte"
Test-Fact "the fixture's src/wdm/README.md is tracked before it is changed" (Test-Tracked $fx "src/wdm/README.md")
Write-Binary (Join-Path $fx "src/wdm/README.md") ([System.Text.Encoding]::ASCII.GetBytes("# src/wdm`r`nplanted: ") + [byte[]](0xE9) + [System.Text.Encoding]::ASCII.GetBytes("`r`n"))
Test-Case "a byte 0xE9 planted in a tracked source file stops the build" (Invoke-Build $fx) "fail" `
    @("ERROR: text check", "src/wdm/README.md: byte 0xE9 at offset 20 (line 2, column 10): not ASCII", "The build stops here") @($folderStep, "BUILD PASSED")

$fx = New-Fixture "text-0x80-new-file"
Write-Binary (Join-Path $fx "src/wdm/planted.c") ([System.Text.Encoding]::ASCII.GetBytes("int x; /* ") + [byte[]](0x80) + [System.Text.Encoding]::ASCII.GetBytes(" */`r`n"))
Test-Fact "the planted src/wdm/planted.c is untracked" (-not (Test-Tracked $fx "src/wdm/planted.c"))
Test-Case "a byte 0x80 in a new source file not yet added stops the build" (Invoke-Build $fx) "fail" `
    @("src/wdm/planted.c: byte 0x80", "The build stops here") @($folderStep, "BUILD PASSED")

$fx = New-Fixture "text-utf8"
Write-Binary (Join-Path $fx "docs/using/README.md") ([System.Text.Encoding]::UTF8.GetBytes("# Using`r`nsection " + [char]0x00A7 + " 1`r`n"))
Test-Case "a UTF-8 character in a tracked document stops the build" (Invoke-Build $fx) "fail" `
    @("docs/using/README.md: byte 0xC2", "docs/using/README.md: byte 0xA7") @($folderStep)

$fx = New-Fixture "text-lf"
Write-Binary (Join-Path $fx "README.md") ([System.Text.Encoding]::ASCII.GetBytes("# fixture`nLF only`n"))
Test-Case "LF-only line endings in a tracked file stop the build" (Invoke-Build $fx) "fail" `
    @("README.md: LF without CR at offset 9 (line 1, column 10)") @($folderStep)

$fx = New-Fixture "text-control"
Write-Binary (Join-Path $fx "src/wdm/notes.txt") ([System.Text.Encoding]::ASCII.GetBytes("# fix") + [byte[]](0x07) + [System.Text.Encoding]::ASCII.GetBytes("ture`r`n"))
Test-Case "a control byte (BEL) in a new file stops the build" (Invoke-Build $fx) "fail" `
    @("src/wdm/notes.txt: control byte 0x07") @($folderStep)

$fx = New-Fixture "text-ignored"
Write-Binary (Join-Path $fx "out/notes.log") ([byte[]](0xFF, 0x0A))
Test-Case "a file .gitignore excludes is not source" (Invoke-Build $fx) "pass" @("BUILD PASSED")

}
if (Select-CheckGroup 7) {
# ---- the arrival manifest check (roadmap question 540) ---------------------------
#
# The manifests are planted in tests/host, which the build has no folder step
# for, so that a build case stops at this check or passes it on its own.

function Invoke-ArrivalSha {
    param([string]$Fixture)
    return Invoke-Script $Fixture "check-arrival-sha.ps1"
}

function Invoke-Refresh {
    param([string]$Fixture)
    return Invoke-Script $Fixture "refresh-arrival-sha.ps1"
}

function Get-TestSha {
    param([string]$Path)
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        return (($sha.ComputeHash([System.IO.File]::ReadAllBytes($Path)) | ForEach-Object { $_.ToString("x2") }) -join "")
    } finally {
        $sha.Dispose()
    }
}

$arrHead = "file_here`tsource_path`tsource_commit`tsource_blob_sha1`tsha256_here`tnotices_in_source`tnotices_kept`tchanged_on_arrival`tdesign_record"
function Get-ArrRow {
    # A row as the arrival scripts write one, its SHA-256 given.
    param([string]$File, [string]$Sha)
    return "$File`tsrc/$($File.Substring($File.LastIndexOf('/') + 1))`t$('1' * 40)`t$('2' * 40)`t$Sha`tnone`tnone to keep`tline endings LF to CRLF`ttask 0.0"
}

function New-ArrivalFixture {
    # Three files and two manifests, one of each name the scheme has, every
    # row as made.
    param([string]$Name)
    $fx = New-Fixture $Name
    Write-Text (Join-Path $fx "tests/host/a.c") @("int a;")
    Write-Text (Join-Path $fx "tests/host/b.c") @("int b;")
    Write-Text (Join-Path $fx "tests/host/c.h") @("extern int c;")
    $h = @{}
    foreach ($f in @("a.c", "b.c", "c.h")) { $h[$f] = Get-TestSha (Join-Path $fx "tests/host/$f") }
    Write-Text (Join-Path $fx "tests/host/ARRIVAL.tsv") @($arrHead, (Get-ArrRow "tests/host/a.c" $h["a.c"]), (Get-ArrRow "tests/host/b.c" $h["b.c"]))
    Write-Text (Join-Path $fx "tests/host/ARRIVAL-mark.tsv") @($arrHead, (Get-ArrRow "tests/host/c.h" $h["c.h"]))
    return $fx
}

$fx = New-ArrivalFixture "arrival-sha-made"
Test-Case "every row's SHA-256 its file's passes the arrival manifest check" (Invoke-ArrivalSha $fx) "pass" `
    @("OK: arrival manifest check: 2 manifest(s), 3 row(s), each SHA-256 its file's")
Test-Case "the same tree builds, the arrival manifest check run" (Invoke-Build $fx) "pass" `
    @("== arrival manifest check", "OK: arrival manifest check: 2 manifest(s)", "BUILD PASSED")
$r = Invoke-Refresh $fx
Test-Case "the refresh of a tree whose rows hold changes nothing" $r "pass" @("0 row(s) refreshed in 0 manifest(s)")

$fx = New-ArrivalFixture "arrival-sha-stale"
$manPath = Join-Path $fx "tests/host/ARRIVAL.tsv"
Write-Text (Join-Path $fx "tests/host/a.c") @("int a; /* changed by hand after its row was made */")
$newA = Get-TestSha (Join-Path $fx "tests/host/a.c")
Test-Case "a file changed after its row was made: a stale row fails, naming the manifest and the refresh script" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/ARRIVAL.tsv: the row of tests/host/a.c has SHA-256", "the file's is $newA",
      "Stale SHA-256 in tests/host/ARRIVAL.tsv", "Run scripts\refresh-arrival-sha.ps1") @("tests/host/b.c", "ARRIVAL-mark.tsv")
Test-Case "a stale row stops the build before the settings check" (Invoke-Build $fx) "fail" `
    @("arrival manifest check failed", "The build stops here") @("== settings check", "BUILD PASSED")
$before = [System.IO.File]::ReadAllBytes($manPath)
$markBefore = [System.IO.File]::ReadAllBytes((Join-Path $fx "tests/host/ARRIVAL-mark.tsv"))
$r = Invoke-Refresh $fx
Test-Case "the refresh rewrites the stale row" $r "pass" `
    @("tests/host/ARRIVAL.tsv: tests/host/a.c ", "-> $newA", "1 row(s) refreshed in 1 manifest(s)")
$want = [System.Text.Encoding]::ASCII.GetBytes((@($arrHead, (Get-ArrRow "tests/host/a.c" $newA),
    (Get-ArrRow "tests/host/b.c" (Get-TestSha (Join-Path $fx "tests/host/b.c")))) -join "`r`n") + "`r`n")
Test-Fact "the refreshed manifest differs only in that row's SHA-256, ASCII with CRLF endings" `
    ([System.Convert]::ToBase64String([System.IO.File]::ReadAllBytes($manPath)) -eq [System.Convert]::ToBase64String($want))
Test-Fact "the manifest whose rows held is not written" `
    ([System.Convert]::ToBase64String([System.IO.File]::ReadAllBytes((Join-Path $fx "tests/host/ARRIVAL-mark.tsv"))) -eq [System.Convert]::ToBase64String($markBefore))
Test-Case "the refreshed row passes the arrival manifest check" (Invoke-ArrivalSha $fx) "pass" `
    @("OK: arrival manifest check: 2 manifest(s), 3 row(s)")
Test-Case "and the build" (Invoke-Build $fx) "pass" @("BUILD PASSED")

$fx = New-ArrivalFixture "arrival-sha-mark"
Write-Text (Join-Path $fx "tests/host/c.h") @("extern int c; /* changed */")
Test-Case "a stale row in an ARRIVAL-mark.tsv fails too, naming that manifest" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/ARRIVAL-mark.tsv: the row of tests/host/c.h", "Stale SHA-256 in tests/host/ARRIVAL-mark.tsv") @("tests/host/ARRIVAL.tsv:")

$fx = New-ArrivalFixture "arrival-sha-missing"
$manPath = Join-Path $fx "tests/host/ARRIVAL.tsv"
Remove-Item -LiteralPath (Join-Path $fx "tests/host/b.c")
Write-Text (Join-Path $fx "tests/host/a.c") @("int a; /* changed */")
Test-Case "a row whose file is missing fails" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/ARRIVAL.tsv: lists tests/host/b.c, which is not there")
Test-Case "a row whose file is missing stops the build" (Invoke-Build $fx) "fail" `
    @("arrival manifest check failed") @("BUILD PASSED")
$before = [System.IO.File]::ReadAllBytes($manPath)
Test-Case "the refresh refuses a row whose file is missing" (Invoke-Refresh $fx) "fail" `
    @("refresh: nothing written", "tests/host/ARRIVAL.tsv: lists tests/host/b.c, which is not there")
Test-Fact "and writes nothing, the stale row beside it included" `
    ([System.Convert]::ToBase64String([System.IO.File]::ReadAllBytes($manPath)) -eq [System.Convert]::ToBase64String($before))

$fx = New-ArrivalFixture "arrival-sha-malformed"
$manPath = Join-Path $fx "tests/host/ARRIVAL.tsv"
Write-Text $manPath @($arrHead, ((Get-ArrRow "tests/host/a.c" (Get-TestSha (Join-Path $fx "tests/host/a.c"))) + "`textra"))
Test-Case "a row with another count of columns than the header fails" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/ARRIVAL.tsv: line 2 has 10 columns, the header 9")
Write-Text $manPath @(($arrHead -replace "sha256_here", "sha256"), (Get-ArrRow "tests/host/a.c" (Get-TestSha (Join-Path $fx "tests/host/a.c"))))
Test-Case "a header without sha256_here fails" (Invoke-ArrivalSha $fx) "fail" @("its header names no file_here or no sha256_here column")
$aSha = Get-TestSha (Join-Path $fx "tests/host/a.c")
Write-Text $manPath @(($arrHead + "`tsha256_here"), ((Get-ArrRow "tests/host/a.c" $aSha) + "`t$aSha"))
$before = [System.IO.File]::ReadAllBytes($manPath)
Test-Case "a header with two sha256_here columns fails" (Invoke-ArrivalSha $fx) "fail" @("its header names the column 'sha256_here' more than once")
Test-Case "and the refresh does not write it" (Invoke-Refresh $fx) "fail" @("refresh: nothing written", "names the column 'sha256_here' more than once")
Test-Fact "the manifest with two sha256_here columns is as it was" `
    ([System.Convert]::ToBase64String([System.IO.File]::ReadAllBytes($manPath)) -eq [System.Convert]::ToBase64String($before))
Write-Text $manPath @(($arrHead + "`tfile_here"), ((Get-ArrRow "tests/host/a.c" $aSha) + "`ttests/host/b.c"))
Test-Case "a header with two file_here columns fails" (Invoke-ArrivalSha $fx) "fail" @("its header names the column 'file_here' more than once")
Write-Text $manPath @($arrHead, (Get-ArrRow "tests/host/./a.c" $aSha))
Test-Case "a listed path with a '.' part fails" (Invoke-ArrivalSha $fx) "fail" @("an empty, '.' or '..' part")
Write-Text $manPath @($arrHead, (Get-ArrRow "tests/host/a.c" (Get-TestSha (Join-Path $fx "tests/host/a.c"))), (Get-ArrRow "tests/host/a.c" (Get-TestSha (Join-Path $fx "tests/host/a.c"))))
Test-Case "a file listed twice fails" (Invoke-ArrivalSha $fx) "fail" @("tests/host/a.c is listed twice (lines 2 and 3)")
Write-Binary $manPath ([System.Text.Encoding]::ASCII.GetBytes($arrHead + "`n" + (Get-ArrRow "tests/host/a.c" (Get-TestSha (Join-Path $fx "tests/host/a.c"))) + "`n"))
$before = [System.IO.File]::ReadAllBytes($manPath)
Test-Case "a manifest with LF endings fails" (Invoke-ArrivalSha $fx) "fail" @("a line ending other than CRLF")
Test-Case "and the refresh does not write it" (Invoke-Refresh $fx) "fail" @("refresh: nothing written", "a line ending other than CRLF")
Test-Fact "the LF manifest is as it was" `
    ([System.Convert]::ToBase64String([System.IO.File]::ReadAllBytes($manPath)) -eq [System.Convert]::ToBase64String($before))

# Containment: a junction inside the fixture to a folder outside it, under
# this run's own folder. git and .NET both follow a junction, so without the
# check a file outside the tree would be hashed, and a manifest outside it
# found and written over.
$fx = New-ArrivalFixture "arrival-sha-junction"
$outside = Join-Path $runDir ("{0:D2}-outside-the-tree" -f $script:caseNo)
Write-Text (Join-Path $outside "x.c") @("int x;")
$xSha = Get-TestSha (Join-Path $outside "x.c")
New-Item -ItemType Junction -Path (Join-Path $fx "tests\host\ext") -Target $outside | Out-Null
# An environment probe, not a case: a session Windows does not trust to follow mount
# points (a program started by the ssh service) cannot open the junction, and git
# does not list through it there. Every in-tree reparse point fails the tree on both
# machines; the probe only says which of the two the machine is, and which extra
# wording (a listed path passing through it) the cases may also see.
$isReparse = ((([System.IO.File]::GetAttributes((Join-Path $fx "tests\host\ext"))) -band [System.IO.FileAttributes]::ReparsePoint) -ne 0)
$gitThrough = $false
try { $gitThrough = [bool]((Invoke-FixtureGit $fx @("ls-files", "--others", "--exclude-standard", "--", "tests/host/ext")) -match "tests/host/ext/x.c") } catch { }
Write-Host ("probe: the junction is a reparse point: {0}; git lists through it: {1}" -f $isReparse, $gitThrough)
Test-Fact "the junction is a reparse point" $isReparse
Test-Case "a tree with a junction in it fails, whether or not git lists through it" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/ext: a reparse point (a junction or a link)")
$manPath = Join-Path $fx "tests/host/ARRIVAL.tsv"
Write-Text $manPath @($arrHead, (Get-ArrRow "tests/host/a.c" (Get-TestSha (Join-Path $fx "tests/host/a.c"))), (Get-ArrRow "tests/host/ext/x.c" $xSha))
Test-Case "a listed file reached through a junction to outside the tree fails, its hash right or not" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/ext: a reparse point (a junction or a link)", $(if ($gitThrough) { "tests/host/ARRIVAL.tsv: line 3: 'tests/host/ext/x.c' passes through a reparse point (a junction or a link) at 'tests/host/ext'" } else { "tests/host/ext: a reparse point (a junction or a link)" }))
Write-Text $manPath @($arrHead, (Get-ArrRow "tests/host/a.c" ("0" * 64)), (Get-ArrRow "tests/host/ext/x.c" ("0" * 64)))
$before = [System.IO.File]::ReadAllBytes($manPath)
Test-Case "the refresh refuses it and writes nothing" (Invoke-Refresh $fx) "fail" @("refresh: nothing written", "tests/host/ext: a reparse point")
Test-Fact "the manifest naming it is as it was, the stale row beside it included" `
    ([System.Convert]::ToBase64String([System.IO.File]::ReadAllBytes($manPath)) -eq [System.Convert]::ToBase64String($before))
Write-Text $manPath @($arrHead, (Get-ArrRow "tests/host/a.c" (Get-TestSha (Join-Path $fx "tests/host/a.c"))))
Remove-Item -LiteralPath (Join-Path $outside "x.c")
$outMan = Join-Path $outside "ARRIVAL.tsv"
Write-Text $outMan @($arrHead, (Get-ArrRow "tests/host/b.c" ("0" * 64)))
$before = [System.IO.File]::ReadAllBytes($outMan)
Test-Case "a manifest reached through a junction to outside the tree fails" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/ext: a reparse point (a junction or a link)", $(if ($gitThrough) { "tests/host/ext/ARRIVAL.tsv: the manifest: 'tests/host/ext/ARRIVAL.tsv' passes through a reparse point" } else { "tests/host/ext: a reparse point (a junction or a link)" })) @("the row of tests/host/b.c")
Test-Case "and the refresh does not write it" (Invoke-Refresh $fx) "fail" @("refresh: nothing written", "tests/host/ext: a reparse point", $(if ($gitThrough) { "tests/host/ext/ARRIVAL.tsv: the manifest" } else { "tests/host/ext: a reparse point" }))
Test-Fact "the manifest outside the tree is as it was" `
    ([System.Convert]::ToBase64String([System.IO.File]::ReadAllBytes($outMan)) -eq [System.Convert]::ToBase64String($before))
# The junction goes before the run's folder is removed, so that removing the
# fixture cannot reach through it.
[System.IO.Directory]::Delete((Join-Path $fx "tests\host\ext"))

# A junction this session cannot open: its folder is gone. The check and the refresh
# fail the tree whatever the junction would have led to, on every machine.
$fx = New-ArrivalFixture "arrival-sha-unreadable"
$gone = Join-Path $runDir ("{0:D2}-gone" -f $script:caseNo)
Write-Text (Join-Path $gone "ARRIVAL.tsv") @($arrHead, (Get-ArrRow "tests/host/b.c" ("0" * 64)))
New-Item -ItemType Junction -Path (Join-Path $fx "tests\host\gone") -Target $gone | Out-Null
Remove-Item -LiteralPath $gone -Recurse -Force
$manPath = Join-Path $fx "tests/host/ARRIVAL.tsv"
$before = [System.IO.File]::ReadAllBytes($manPath)
Test-Case "a junction that cannot be opened fails the check, naming it" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/gone: a reparse point (a junction or a link)", "what is behind it cannot be verified")
Test-Case "a junction that cannot be opened stops the build" (Invoke-Build $fx -CaptureStderr) "fail" `
    @("arrival manifest check failed") @("BUILD PASSED")
Test-Case "a junction that cannot be opened: the refresh refuses and writes nothing" (Invoke-Refresh $fx) "fail" `
    @("refresh: nothing written", "tests/host/gone: a reparse point")
Test-Fact "the manifest beside it is as it was" `
    ([System.Convert]::ToBase64String([System.IO.File]::ReadAllBytes($manPath)) -eq [System.Convert]::ToBase64String($before))
[System.IO.Directory]::Delete((Join-Path $fx "tests\host\gone"))

# A junction to a readable, empty folder, a nested one behind a junction, and a symbolic
# link (where this session may make one): each fails the tree on every machine. A
# reparse point .gitignore excludes does not.
$fx = New-ArrivalFixture "arrival-sha-reparse-kinds"
$emptyTarget = Join-Path $runDir ("{0:D2}-empty-target" -f $script:caseNo)
New-Item -ItemType Directory -Path $emptyTarget | Out-Null
$nestTarget = Join-Path $runDir ("{0:D2}-nest-target" -f $script:caseNo)
New-Item -ItemType Directory -Path (Join-Path $nestTarget "inner") | Out-Null
New-Item -ItemType Junction -Path (Join-Path $fx "tests\host\empty") -Target $emptyTarget | Out-Null
Test-Case "a junction to an empty folder fails the check too" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/empty: a reparse point (a junction or a link)")
[System.IO.Directory]::Delete((Join-Path $fx "tests\host\empty"))
New-Item -ItemType Junction -Path (Join-Path $fx "tests\host\nest") -Target $nestTarget | Out-Null
$linkMade = $true
$linkRefusal = ""
try { New-Item -ItemType SymbolicLink -Path (Join-Path $nestTarget "inner\link") -Target $emptyTarget -ErrorAction Stop | Out-Null } catch {
    $linkMade = $false
    $linkRefusal = if ($_.FullyQualifiedErrorId -like "NewItemSymbolicLinkElevationRequired,*") { $script:PrivilegeSkip } else { "a symbolic link could not be made: $($_.Exception.Message)" }
}
Write-Host ("probe: a symbolic link can be made here: {0}" -f $linkMade)
Test-Case "a junction (a link behind it where this session may make one) fails, naming the junction" (Invoke-ArrivalSha $fx) "fail" `
    @("tests/host/nest: a reparse point (a junction or a link)")
Test-Case "and the refresh refuses it" (Invoke-Refresh $fx) "fail" @("refresh: nothing written", "tests/host/nest: a reparse point")
[System.IO.Directory]::Delete((Join-Path $fx "tests\host\nest"))
$symResult = $null
if ($linkMade) {
    New-Item -ItemType SymbolicLink -Path (Join-Path $fx "tests\host\sym") -Target $emptyTarget | Out-Null
    $symResult = Invoke-ArrivalSha $fx
    [System.IO.Directory]::Delete((Join-Path $fx "tests\host\sym"))
}
Test-Case "a symbolic link to a folder fails the check" $symResult "fail" `
    @("tests/host/sym: a reparse point (a junction or a link)") -SkipReason $linkRefusal
Add-Content -LiteralPath (Join-Path $fx ".gitignore") -Value "tests/host/ign" -Encoding ASCII
New-Item -ItemType Junction -Path (Join-Path $fx "tests\host\ign") -Target $emptyTarget | Out-Null
Test-Case "a junction .gitignore excludes does not fail the check" (Invoke-ArrivalSha $fx) "pass" @("OK: arrival manifest check")
[System.IO.Directory]::Delete((Join-Path $fx "tests\host\ign"))

}
if (Select-CheckGroup 8) {
# ---- the import check: PE -------------------------------------------------------

$ntos = @{ Module = "ntoskrnl.exe"; Names = @("IoCreateDevice", "KeBugCheckEx") }
$planted = @{ Module = "planted.sys"; Names = @("PlantedImport") }
$ntosList = @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!KeBugCheckEx all")

$fx = New-Fixture "imports-planted"
Write-Binary (Join-Path $fx "out/wdm/rdcutest.sys") (New-PeFixture "x86" @($ntos))
Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("# fixture list", "ntoskrnl.exe!IoCreateDevice  all  the one import allowed")
Test-Case "an import planted outside the binary's list stops the build" (Invoke-Build $fx) "fail" `
    @($importStep, "imports ntoskrnl.exe!KeBugCheckEx, which rdcutest.sys-x86.allow does not allow", "import check, flavour release failed") `
    @("ntoskrnl.exe!IoCreateDevice, which", "BUILD PASSED")

Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("# fixture list", "NTOSKRNL.EXE!IoCreateDevice  all", "ntoskrnl.exe!KeBugCheckEx  all")
Test-Case "the same binary builds once its list holds both imports" (Invoke-Build $fx) "pass" `
    @("rdcutest.sys (x86): 2 imports, each in its list", "BUILD PASSED")

Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("ntoskrnl.exe!IoCreateDevice  all", "ntoskrnl.exe!kebugcheckex  all")
Test-Case "a symbol is matched with its case" (Invoke-Imports $fx) "fail" @("imports ntoskrnl.exe!KeBugCheckEx")

Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("ntoskrnl.exe!IoCreateDevice  all", "ntoskrnl.exe!KeBugCheckEx  qemu")
Test-Case "a row for another flavour does not allow the import" (Invoke-Imports $fx) "fail" @("imports ntoskrnl.exe!KeBugCheckEx, which rdcutest.sys-x86.allow does not allow for flavour release")

Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("ntoskrnl.exe!IoCreateDevice  all", "hal.dll!KeBugCheckEx  all")
Test-Case "the same name from another module does not allow the import" (Invoke-Imports $fx) "fail" @("imports ntoskrnl.exe!KeBugCheckEx")

Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("ntoskrnl.exe!IoCreateDevice  all", "NTOSKRNL.EXE!IoCreateDevice  all", "ntoskrnl.exe!KeBugCheckEx  all")
Test-Case "a row written twice, a module a case apart, stops the build" (Invoke-Imports $fx) "fail" @("is listed twice")

$fx = New-Fixture "imports-symbol-case"
Write-Binary (Join-Path $fx "out/wdm/rdcucase.sys") (New-PeFixture "x86" @(@{ Module = "ntoskrnl.exe"; Names = @("RtlFoo", "rtlfoo") }))
Write-Text (Join-Path $fx "scripts/imports/rdcucase.sys-x86.allow") @("ntoskrnl.exe!RtlFoo all", "ntoskrnl.exe!rtlfoo all")
Test-Case "two rows whose symbols differ only in case are two imports, not a duplicate" (Invoke-Imports $fx) "pass" @("rdcucase.sys (x86): 2 imports")
Write-Text (Join-Path $fx "scripts/imports/rdcucase.sys-x86.allow") @("ntoskrnl.exe!RtlFoo all")
Test-Case "an import a case apart from a listed one is not folded into it" (Invoke-Imports $fx) "fail" @("imports ntoskrnl.exe!rtlfoo")

$fx = New-Fixture "imports-no-list"
Write-Binary (Join-Path $fx "out/wdm/rdcunone.sys") (New-PeFixture "x86" @($ntos))
Test-Case "a binary with no list stops the build" (Invoke-Build $fx) "fail" @("no import list", "rdcunone.sys-x86.allow")

$fx = New-Fixture "imports-boot-stage"
$bootExe = Join-Path $fx "out/dl/base/release/BOOT/CONVERT/RDCUBOOT.EXE"
$bootPe = New-PeFixture "x86" @($ntos)
Write-Binary $bootExe $bootPe
Test-Case "the default import walk leaves BOOT download staging to its own checks" (Invoke-Build $fx) "pass" @("BUILD PASSED")
Test-Case "an explicit BOOT binary still goes through the import checker" `
    (Invoke-Script $fx "check-imports.ps1" @("-Path", $bootExe)) "fail" @("RDCUBOOT.EXE: no import list", "rdcuboot.exe-x86.allow")
Write-Binary (Join-Path $fx "out/dl/base/release/BOOTMORE/rdcuboot.exe") $bootPe
Test-Case "the import walk still checks siblings of the BOOT subtree" (Invoke-Imports $fx) "fail" @("rdcuboot.exe: no import list")

$fx = New-Fixture "imports-hidden"
$hiddenDir = Join-Path $fx "out/wdm/.hidden"
Write-Binary (Join-Path $hiddenDir "rdcuhide.sys") (New-PeFixture "x86" @($ntos))
(Get-Item -LiteralPath $hiddenDir -Force).Attributes = "Hidden, Directory"
Test-Case "a binary under a hidden folder is checked, not skipped" (Invoke-Imports $fx) "fail" @("rdcuhide.sys: no import list") @("no binaries built")
Remove-Item -LiteralPath $hiddenDir -Recurse -Force
$hiddenFile = Join-Path $fx "out/wdm/rdcuhid2.sys"
Write-Binary $hiddenFile (New-PeFixture "x86" @($ntos))
(Get-Item -LiteralPath $hiddenFile -Force).Attributes = "Hidden"
Test-Case "a hidden binary is checked, not skipped" (Invoke-Imports $fx) "fail" @("rdcuhid2.sys: no import list") @("no binaries built")

$fx = New-Fixture "imports-amd64"
$img = New-PeFixture "amd64" @(@{ Module = "NTOSKRNL.EXE"; Names = @("IoCreateDevice", "#12") }, @{ Module = "HAL.dll"; Names = @("KeGetCurrentIrql") }) `
    @(@{ Module = "ksecdd.sys"; Names = @("SystemPrng") })
Write-Binary (Join-Path $fx "out/wdm/amd64/rdcutest.sys") $img
Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-amd64.allow") @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!#12 all", "hal.dll!KeGetCurrentIrql all")
Test-Case "an amd64 image's delay-loaded import is held to the list" (Invoke-Imports $fx) "fail" `
    @("imports ksecdd.sys!SystemPrng") @("imports ntoskrnl.exe!#12", "imports hal.dll")
Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-amd64.allow") @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!#12 all", "hal.dll!KeGetCurrentIrql all", "ksecdd.sys!SystemPrng all")
Test-Case "the amd64 image, its ordinal import and its delay import listed, builds" (Invoke-Build $fx) "pass" `
    @("rdcutest.sys (amd64): 4 imports, each in its list", "BUILD PASSED")
Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!#12 all", "hal.dll!KeGetCurrentIrql all", "ksecdd.sys!SystemPrng all")
Remove-Item -LiteralPath (Join-Path $fx "scripts/imports/rdcutest.sys-amd64.allow")
Test-Case "an amd64 image is not held to the x86 list" (Invoke-Imports $fx) "fail" @("rdcutest.sys-amd64.allow")

# Two sections adjacent in memory and 0x200 bytes apart in the file: a
# reader that walks a table by file offset reads the gap's zeros as the end.
$fx = New-Fixture "imports-split-descriptors"
Write-Binary (Join-Path $fx "out/wdm/rdcusplt.sys") (New-PeFixture "x86" @($ntos, $planted) -Lead 492 -Split 512)
Write-Text (Join-Path $fx "scripts/imports/rdcusplt.sys-x86.allow") $ntosList
Test-Case "a descriptor table crossing into an adjacent section stored apart is read whole" (Invoke-Imports $fx) "fail" @("imports planted.sys!PlantedImport")
$fx = New-Fixture "imports-split-thunks"
Write-Binary (Join-Path $fx "out/wdm/rdcusplt.sys") (New-PeFixture "x86" @(@{ Module = "ntoskrnl.exe"; Names = @("IoCreateDevice", "KeBugCheckEx", "PlantedImport") }) -Lead 464 -Split 512)
Write-Text (Join-Path $fx "scripts/imports/rdcusplt.sys-x86.allow") $ntosList
Test-Case "a thunk table crossing into an adjacent section stored apart is read whole" (Invoke-Imports $fx) "fail" @("imports ntoskrnl.exe!PlantedImport")
$fx = New-Fixture "imports-split-amd64"
Write-Binary (Join-Path $fx "out/wdm/rdcusplt.sys") (New-PeFixture "amd64" @($ntos, $planted) -Lead 492 -Split 512)
Write-Text (Join-Path $fx "scripts/imports/rdcusplt.sys-amd64.allow") $ntosList
Test-Case "the same in an amd64 image" (Invoke-Imports $fx) "fail" @("imports planted.sys!PlantedImport")

$fx = New-Fixture "imports-header-name"
Write-Binary (Join-Path $fx "out/wdm/rdcuhdr.sys") (New-PeFixture "x86" @($ntos) -HeaderName)
Write-Text (Join-Path $fx "scripts/imports/rdcuhdr.sys-x86.allow") $ntosList
Test-Case "a name in the file-backed headers is read" (Invoke-Imports $fx) "pass" @("rdcuhdr.sys (x86): 2 imports, each in its list")

$fx = New-Fixture "imports-unbound"
Write-Binary (Join-Path $fx "out/wdm/rdcunoft.sys") (New-PeFixture "x86" @($ntos, $planted) -NoOft)
Write-Text (Join-Path $fx "scripts/imports/rdcunoft.sys-x86.allow") $ntosList
Test-Case "an unbound image with no OriginalFirstThunk is read from FirstThunk" (Invoke-Imports $fx) "fail" @("imports planted.sys!PlantedImport")
$fx = New-Fixture "imports-bound"
Write-Binary (Join-Path $fx "out/wdm/rdcubnd.sys") (New-PeFixture "x86" @($ntos) -Bound)
Write-Text (Join-Path $fx "scripts/imports/rdcubnd.sys-x86.allow") $ntosList
Test-Case "a bound image with no OriginalFirstThunk is refused, not read as names" (Invoke-Imports $fx) "fail" @("is bound and has no OriginalFirstThunk")

$fx = New-Fixture "imports-dir-size"
Write-Binary (Join-Path $fx "out/wdm/rdcusize.sys") (New-PeFixture "x86" @($ntos, $planted) -ImportDirSize 20)
Write-Text (Join-Path $fx "scripts/imports/rdcusize.sys-x86.allow") $ntosList
Test-Case "an import directory whose size ends before its null descriptor is refused" (Invoke-Imports $fx) "fail" @("end before its null descriptor")

$fx = New-Fixture "imports-raw-overlap"
$img = New-PeFixture "x86" @($ntos) -Split 512
Set-PeSectionField $img 1 "PointerToRawData" 0x300
Write-Binary (Join-Path $fx "out/wdm/rdcuovl.sys") $img
Write-Text (Join-Path $fx "scripts/imports/rdcuovl.sys-x86.allow") $ntosList
Test-Case "sections whose raw data overlap are refused" (Invoke-Imports $fx) "fail" @("raw data overlaps section 1")

$fx = New-Fixture "imports-raw-cut"
$img = New-PeFixture "x86" @($ntos, $planted)
$at = [System.Text.Encoding]::ASCII.GetString($img).IndexOf("PlantedImport")
Set-PeSectionField $img 0 "SizeOfRawData" ($at - 0x200 + 4)
Write-Binary (Join-Path $fx "out/wdm/rdcucut.sys") $img
Write-Text (Join-Path $fx "scripts/imports/rdcucut.sys-x86.allow") ($ntosList + @("planted.sys!PlantedImport all"))
Test-Case "a name that runs past its section's raw data is refused, not read from the bytes after it" (Invoke-Imports $fx) "fail" @("zero-filled tail")

$fx = New-Fixture "imports-raw-declared"
$img = New-PeFixture "x86" @($ntos)
Set-PeSectionField $img 0 "SizeOfRawData" 0xFFFFFFFF
Write-Binary (Join-Path $fx "out/wdm/rdcuraw.sys") $img
Write-Text (Join-Path $fx "scripts/imports/rdcuraw.sys-x86.allow") $ntosList
Test-Case "a SizeOfRawData past the end of the file is refused, though VirtualSize is small" (Invoke-Imports $fx) "fail" @("raw data (0xFFFFFFFF bytes at 0x200) runs past the end of the file")
$fx = New-Fixture "imports-raw-excess-overlap"
$img = New-PeFixture "x86" @($ntos) -Split 512
Set-PeSectionField $img 0 "SizeOfRawData" 0x500
Write-Binary (Join-Path $fx "out/wdm/rdcuovl.sys") $img
Write-Text (Join-Path $fx "scripts/imports/rdcuovl.sys-x86.allow") $ntosList
Test-Case "raw data overlapping the next section's beyond VirtualSize is refused" (Invoke-Imports $fx) "fail" @("raw data overlaps section 1")
$fx = New-Fixture "imports-raw-rounded"
$img = New-PeFixture "x86" @($ntos) -Split 512
Set-PeSectionField $img 0 "SizeOfRawData" 0x400
Write-Binary (Join-Path $fx "out/wdm/rdcuovl.sys") $img
Write-Text (Join-Path $fx "scripts/imports/rdcuovl.sys-x86.allow") $ntosList
Test-Case "SizeOfRawData rounded up past VirtualSize, within the file and clear of the next section, passes" (Invoke-Imports $fx) "pass" @("rdcuovl.sys (x86): 2 imports")
$fx = New-Fixture "imports-vsize-zero"
$img = New-PeFixture "x86" @($ntos)
Set-PeSectionField $img 0 "VirtualSize" 0
Write-Binary (Join-Path $fx "out/wdm/rdcuvs0.sys") $img
Write-Text (Join-Path $fx "scripts/imports/rdcuvs0.sys-x86.allow") $ntosList
Test-Case "a section with VirtualSize 0 is mapped by its SizeOfRawData and read" (Invoke-Imports $fx) "pass" @("rdcuvs0.sys (x86): 2 imports")
$fx = New-Fixture "imports-unsorted"
$img = New-PeFixture "x86" @($ntos) -Split 512
Set-PeSectionField $img 1 "VirtualAddress" 0x800
Write-Binary (Join-Path $fx "out/wdm/rdcusort.sys") $img
Write-Text (Join-Path $fx "scripts/imports/rdcusort.sys-x86.allow") $ntosList
Test-Case "sections out of RVA order are refused" (Invoke-Imports $fx) "fail" @("section 2 at RVA 0x800 overlaps the headers or the section before it")
$fx = New-Fixture "imports-vsize-wrap"
$img = New-PeFixture "x86" @($ntos)
Set-PeSectionField $img 0 "VirtualSize" 0xFFFFFFF0
Write-Binary (Join-Path $fx "out/wdm/rdcuwrap.sys") $img
Write-Text (Join-Path $fx "scripts/imports/rdcuwrap.sys-x86.allow") $ntosList
Test-Case "a section whose RVA and size pass 4 GB is refused, not wrapped" (Invoke-Imports $fx) "fail" @("runs past SizeOfImage")
$fx = New-Fixture "imports-narrow-ordinal"
Write-Binary (Join-Path $fx "out/wdm/rdcuord.sys") (New-PeFixture "amd64" @(@{ Module = "ntoskrnl.exe"; Names = @("IoCreateDevice", "#12") }) -NarrowOrdinal)
Write-Text (Join-Path $fx "scripts/imports/rdcuord.sys-amd64.allow") @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!#12 all")
Test-Case "a PE32+ ordinal flagged at bit 31, not bit 63, is refused" (Invoke-Imports $fx) "fail" @("is no hint/name RVA")
$fx = New-Fixture "imports-delay-va"
Write-Binary (Join-Path $fx "out/wdm/rdcudva.sys") (New-PeFixture "x86" @($ntos) @($planted) -DelayVa)
Write-Text (Join-Path $fx "scripts/imports/rdcudva.sys-x86.allow") $ntosList
Test-Case "an old-form delay descriptor, its fields virtual addresses, is read" (Invoke-Imports $fx) "fail" @("imports planted.sys!PlantedImport")
$fx = New-Fixture "imports-delay-va-amd64"
Write-Binary (Join-Path $fx "out/wdm/rdcudva.sys") (New-PeFixture "amd64" @($ntos) @($planted) -DelayVa)
Write-Text (Join-Path $fx "scripts/imports/rdcudva.sys-amd64.allow") ($ntosList + @("planted.sys!PlantedImport all"))
Test-Case "an old-form delay descriptor in a PE32+ image is refused" (Invoke-Imports $fx) "fail" @("old-form delay import descriptor in a PE32+ image")

$fx = New-Fixture "imports-truncated"
$img = New-PeFixture "x86" @($ntos)
Write-Binary (Join-Path $fx "out/wdm/rdcucut.sys") ([byte[]]$img[0..0x20F])
Write-Text (Join-Path $fx "scripts/imports/rdcucut.sys-x86.allow") $ntosList
Test-Case "a truncated image is refused, not passed" (Invoke-Build $fx) "fail" @("could not be read as a PE image")

$fx = New-Fixture "imports-not-image"
Write-Binary (Join-Path $fx "out/wdm/rdcutext.dll") ([System.Text.Encoding]::ASCII.GetBytes("not an image`r`n"))
Test-Case "a file with a binary's name that is no image is refused" (Invoke-Imports $fx) "fail" @("not an image this check recognizes")

$fx = New-Fixture "imports-ne"
$neImports = @(@{ Module = "KERNEL"; Ordinal = 3 }, @{ Module = "USER"; Name = "MESSAGEBOX" })
$neBin = Join-Path $fx "out/installer/win16/rdcu16.exe"
Write-Binary $neBin (New-NeFixture $neImports)
Test-Case "an NE image with no list stops the build" (Invoke-Imports $fx) "fail" @("no import list", "rdcu16.exe-win16.allow")
Write-Text (Join-Path $fx "scripts/imports/rdcu16.exe-win16.allow") @("# fixture", "KERNEL!#3 all by ordinal", "USER!MESSAGEBOX all by name")
Test-Case "an NE image whose imports, by ordinal and by name, are listed passes" (Invoke-Imports $fx) "pass" @("rdcu16.exe (win16): 2 imports, each in its list")
Write-Binary $neBin (New-NeFixture ($neImports + @(@{ Module = "KERNEL"; Ordinal = 99 })))
Test-Case "an NE import planted outside the list stops the build" (Invoke-Build $fx) "fail" `
    @("imports kernel!#99, which rdcu16.exe-win16.allow does not allow") @("BUILD PASSED")
Write-Binary $neBin (New-NeFixture $neImports -CutAt 0x214)
Test-Case "a truncated NE image is refused, not passed" (Invoke-Imports $fx) "fail" @("could not be read as an NE image", "relocation records run past the end of the file")
Write-Binary $neBin (New-NeFixture)
Test-Case "an NE header with no tables is refused, not passed" (Invoke-Imports $fx) "fail" @("could not be read as an NE image")

# The three x86 entry points that run on NT 3.1 carry subsystem 3.10 in
# the full scope and 4.0 in 98-up.
$fx = New-Fixture "imports-installer-subsystem"
Write-Text (Join-Path $fx "scripts/imports/installer-98-up-x86.allow") @("# no extra imports in fixture")
$entryPe = New-PeFixture "x86" @(@{ Module = "kernel32.dll"; Names = @("ExitProcess") })
$opt = [BitConverter]::ToInt32($entryPe, 0x3c) + 24
foreach ($name in @("setup.exe", "rdcuinst.exe", "rdcuscr.exe")) {
    $entryPath = Join-Path $fx "out/installer/x86/$name"
    Write-Text (Join-Path $fx "scripts/imports/$name-x86.allow") @("kernel32.dll!ExitProcess all")
    $fullArgs = @("-ReleaseScope", "full", "-Path", $entryPath)
    $scopedArgs = @("-ReleaseScope", "98-up", "-Path", $entryPath)
    $subsystem = if ($name -eq "setup.exe") { 2 } else { 3 }
    Set-U16 $entryPe ($opt + 68) $subsystem
    Set-U16 $entryPe ($opt + 48) 3
    Set-U16 $entryPe ($opt + 50) 10
    Write-Binary $entryPath $entryPe
    # Case count: 3
    Test-Case "full accepts $name at subsystem 3.10" `
        (Invoke-Script $fx "check-imports.ps1" $fullArgs) "pass"
    # Case count: 3
    Test-Case "98-up refuses $name at subsystem 3.10" `
        (Invoke-Script $fx "check-imports.ps1" $scopedArgs) "fail" @("requires subsystem $subsystem version 4.0")
    Set-U16 $entryPe ($opt + 48) 4
    Set-U16 $entryPe ($opt + 50) 0
    Write-Binary $entryPath $entryPe
    # Case count: 3
    Test-Case "full refuses $name at subsystem 4.0" `
        (Invoke-Script $fx "check-imports.ps1" $fullArgs) "fail" @("requires subsystem $subsystem version 3.10")
    # Case count: 3
    Test-Case "98-up accepts $name at subsystem 4.0" `
        (Invoke-Script $fx "check-imports.ps1" $scopedArgs) "pass"
}

$fx = New-Fixture "imports-mixed-installer-subsystems"
$fullSetup = Join-Path $fx "out/installer/x86/SETUP.EXE"
$scopedSetup = Join-Path $fx "out/installer-98-up/nested/x86/SETUP.EXE"
Write-Text (Join-Path $fx "scripts/imports/setup.exe-x86.allow") @("kernel32.dll!ExitProcess all")
Write-Text (Join-Path $fx "scripts/imports/installer-98-up-x86.allow") @("kernel32.dll!GetVersionExA all")
$fullPe = New-PeFixture "x86" @(@{ Module = "kernel32.dll"; Names = @("ExitProcess") })
$scopedPe = New-PeFixture "x86" @(@{ Module = "kernel32.dll"; Names = @("ExitProcess", "GetVersionExA") })
$opt = [BitConverter]::ToInt32($fullPe, 0x3c) + 24
Set-U16 $fullPe ($opt + 68) 2
Set-U16 $fullPe ($opt + 48) 3
Set-U16 $fullPe ($opt + 50) 10
Set-U16 $scopedPe ($opt + 68) 2
Set-U16 $scopedPe ($opt + 48) 4
Set-U16 $scopedPe ($opt + 50) 0
Write-Binary $fullSetup $fullPe
Write-Binary $scopedSetup $scopedPe
Test-Case "full scan accepts sibling 3.10 full and 4.0 scoped installers" (Invoke-Imports $fx) "pass"
Test-Case "explicit scoped path overrides full for the installer image" `
    (Invoke-Script $fx "check-imports.ps1" @("-ReleaseScope", "full", "-Path", $scopedSetup)) "pass"
Set-U16 $scopedPe ($opt + 48) 3
Set-U16 $scopedPe ($opt + 50) 10
Write-Binary $scopedSetup $scopedPe
Test-Case "mixed scan refuses the scoped installer at 3.10" `
    (Invoke-Imports $fx) "fail" @("the 98-up x86 installer requires subsystem 2 version 4.0")
Set-U16 $scopedPe ($opt + 48) 4
Set-U16 $scopedPe ($opt + 50) 0
Write-Binary $scopedSetup $scopedPe
Set-U16 $fullPe ($opt + 48) 4
Set-U16 $fullPe ($opt + 50) 0
Write-Binary $fullSetup $fullPe
Test-Case "mixed scan refuses the full installer at 4.0" `
    (Invoke-Imports $fx) "fail" @("the full x86 installer requires subsystem 2 version 3.10")

$fx = New-Fixture "imports-mixed-early-programs"
Write-Binary (Join-Path $fx "out/installer-98-up/x86/SETUP.EXE") $scopedPe
Write-Text (Join-Path $fx "scripts/imports/setup.exe-x86.allow") @("kernel32.dll!ExitProcess all")
Write-Text (Join-Path $fx "scripts/imports/installer-98-up-x86.allow") @("kernel32.dll!GetVersionExA all")
$earlyPe = New-PeFixture "x86" @(@{ Module = "kernel32.dll"; Names = @("ExitProcess") })
Write-Binary (Join-Path $fx "out/installer/x86/RDCUWZ31.EXE") $earlyPe
Write-Binary (Join-Path $fx "out/tree/x86/RDCUTR31.EXE") $earlyPe
Write-Text (Join-Path $fx "scripts/imports/rdcuwz31.exe-x86.allow") @("kernel32.dll!ExitProcess all")
Write-Text (Join-Path $fx "scripts/imports/rdcutr31.exe-x86.allow") @("kernel32.dll!ExitProcess all")
Test-Case "98-up scan skips both early programs beside a scoped installer" (
    Invoke-Script $fx "check-imports.ps1" @("-ReleaseScope", "98-up")) "pass" @("1 binaries within their lists")
Test-Case "full scan still checks both early programs" (Invoke-Imports $fx) "fail" @(
    "RDCUWZ31.EXE requires x86 Windows subsystem and OS version 3.10",
    "RDCUTR31.EXE requires x86 Windows subsystem and OS version 3.10")

# A scoped wizard keeps the Windows 4.0 subsystem and every import must
# exist on the release 1 systems for which we have tracked export tables.
$fx = New-Fixture "imports-scoped-wizard"
$wizardPath = Join-Path $fx "out/installer-98-up/x86/RDCUWIZ.EXE"
$wizardAllow = "rdcuwiz.exe-x86.allow"
$wizardPe = New-PeFixture "x86" @(@{ Module = "user32.dll"; Names = @("MessageBoxA") })
$opt = [BitConverter]::ToInt32($wizardPe, 0x3c) + 24
[Array]::Copy([BitConverter]::GetBytes([uint16]4), 0, $wizardPe, $opt + 48, 2)
[Array]::Copy([BitConverter]::GetBytes([uint16]2), 0, $wizardPe, $opt + 68, 2)
Write-Binary $wizardPath $wizardPe
Write-Text (Join-Path $fx "scripts/imports/$wizardAllow") @("user32.dll!MessageBoxA all")
Write-Text (Join-Path $fx "scripts/imports/installer-98-up-x86.allow") @("# no extra imports in fixture")
$wizardSystems = "98 FE,98 SE,ME,2000,XP x86,Server 2003 x86"
$mappedWizard = @(Get-Content (Join-Path $repo "scripts/imports/systems-user-98-up.list") |
    Where-Object { $_ -match "^rdcuwiz[.]exe-x86[.]allow[ ]+" })
Test-Fact "the tracked scoped wizard covers the release 1 x86 export tables" (
    $mappedWizard.Count -eq 1 -and ($mappedWizard[0] -replace '^\S+\s+','' -replace ', ', ',') -ceq $wizardSystems)
Write-Text (Join-Path $fx "scripts/imports/systems-user-98-up.list") @("$wizardAllow  $wizardSystems")
$wizardExports = Join-Path $fx "docs/gap-analysis/user-exports.csv"
$wizardArgs = @("-ReleaseScope", "98-up", "-Path", $wizardPath)
Write-Text $wizardExports @("module,name,$wizardSystems", "user32.dll,MessageBoxA,user32.dll,user32.dll,user32.dll,user32.dll,user32.dll,user32.dll")
Test-Case "98-up checks the wizard subsystem and its imports" `
    (Invoke-Script $fx "check-imports.ps1" $wizardArgs) "pass" @("systems-user-98-up.list")
$wizardPe[$opt + 48] = 3
$wizardPe[$opt + 50] = 10
Write-Binary $wizardPath $wizardPe
Test-Case "98-up refuses a wizard marked subsystem 3.10" `
    (Invoke-Script $fx "check-imports.ps1" $wizardArgs) "fail" @("requires subsystem 2 version 4.0")
$wizardPe[$opt + 48] = 4
$wizardPe[$opt + 50] = 0
Write-Binary $wizardPath $wizardPe
Write-Text $wizardExports @("module,name,$wizardSystems", "user32.dll,MessageBoxA,user32.dll,user32.dll,user32.dll,missing,user32.dll,user32.dll")
Test-Case "98-up refuses an import that a release 1 system does not export" `
    (Invoke-Script $fx "check-imports.ps1" $wizardArgs) "fail" @("MessageBoxA", "2000")

}
if (Select-CheckGroup 9) {
# ---- the import check: the lists held to the 9x export tables (task 2.4) ---------

# The table also registers these imports on ME, so test the INF's system
# coverage separately from export availability.
$map9x = Join-Path $repo "scripts/imports/systems-9x.list"
$storageList = '^\s*rdcumsc\.sys-x86\.allow(?:\s+|$)'
$storageRows = @(Get-Content -LiteralPath $map9x | Where-Object { $_ -match $storageList })
$storageSystems = @($storageRows | ForEach-Object {
    ($_ -replace $storageList, '') -split ',' | ForEach-Object { $_.Trim() }
} | Sort-Object -CaseSensitive)
Test-Fact "the tracked 9x storage list covers exactly 98 FE and 98 SE" (
    $storageRows.Count -eq 1 -and ($storageSystems -join ', ') -ceq '98 FE, 98 SE')

$fx = New-Fixture "imports-9x-exports"
Write-Binary (Join-Path $fx "out/wdm/rdcutest.sys") (New-PeFixture "x86" @($ntos))
Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("# fixture", "ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!KeBugCheckEx all")
Write-Text (Join-Path $fx "scripts/imports/systems-9x.list") @("# fixture", "rdcutest.sys-x86.allow  98 FE, 98 SE")
Test-Case "a list named for the 9x systems with no export table stops the check" (Invoke-Imports $fx) "fail" @("wdm9x.csv is not there")
Write-Text (Join-Path $fx "docs/gap-analysis/wdm9x.csv") @("module,name,98 FE,98 SE,ME",
    "ntoskrnl.exe,IoCreateDevice,ntkern.vxd,ntkern.vxd,ntkern.vxd", "ntoskrnl.exe,KeBugCheckEx,ntkern.vxd,ntkern.vxd,ntkern.vxd",
    "ntoskrnl.exe,IoAcquireRemoveLockEx,missing,ntkern.vxd,ntkern.vxd")
Test-Case "a list whose every row both editions register passes" (Invoke-Build $fx) "pass" `
    @("1 list(s) of systems-9x.list, every row registered on each system named", "rdcutest.sys (x86): 2 imports, each in its list", "BUILD PASSED")
Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!KeBugCheckEx all", "ntoskrnl.exe!IoAcquireRemoveLockEx qemu")
Test-Case "a row the first edition does not register stops the build, though no image imports it" (Invoke-Build $fx) "fail" `
    @("ntoskrnl.exe!IoAcquireRemoveLockEx is registered by no VxD on 98 FE", "import check, flavour release failed") @("BUILD PASSED")
Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!KeBugCheckEx all", "hal.dll!KeBugCheckEx all")
Test-Case "a row of a module the table does not register it for stops the check" (Invoke-Imports $fx) "fail" `
    @("hal.dll!KeBugCheckEx is registered on none of the systems the export table reads")
Write-Text (Join-Path $fx "scripts/imports/rdcutest.sys-x86.allow") @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!KeBugCheckEx all")
Write-Text (Join-Path $fx "scripts/imports/systems-9x.list") @("rdcutest.sys-x86.allow  98 FE, 98 SE, 95 RTM")
Test-Case "a system the table has no column for stops the check" (Invoke-Imports $fx) "fail" @("'95 RTM' is not a system of the export table")
Write-Text (Join-Path $fx "scripts/imports/systems-9x.list") @("rdcuother.sys-x86.allow  98 FE")
Test-Case "a list named that is not there stops the check" (Invoke-Imports $fx) "fail" @("no list rdcuother.sys-x86.allow")

# Use the tracked Windows lists for the class images as they appear in the
# base release, with no function-driver build lists in the fixture.
$fx = New-Fixture "imports-98-up-storage-uas"
foreach ($list in @("rdcumsc.sys-x86.allow", "rdcuas.sys-x86.allow", "rdcuas.sys-amd64.allow")) {
    $relative = "scripts/imports/$list"
    Write-Text (Join-Path $fx $relative) (Get-Content -LiteralPath (Join-Path $repo $relative))
}
Write-Text (Join-Path $fx "scripts/imports/systems-9x.list") @(Get-Content -LiteralPath $map9x |
    Where-Object { $_ -match '^\s*(rdcumsc|rdcuas)\.sys-x86\.allow\s+' })
$storageImports = @{ Module = "ntoskrnl.exe"; Names = @("RtlUnwind") }
$uasCancelImports = @("IoAcquireCancelSpinLock", "IoReleaseCancelSpinLock")
$uasX86Imports = @{ Module = "ntoskrnl.exe"; Names = @("ExQueueWorkItem", "InterlockedExchange") + $uasCancelImports }
$uasAmd64Imports = @{ Module = "ntoskrnl.exe"; Names = $uasCancelImports }
Write-Binary (Join-Path $fx "out/dl/base/release/98-me/rdcumsc.sys") (New-PeFixture "x86" @($storageImports))
Write-Binary (Join-Path $fx "out/dl/base/release/98-me/rdcuas.sys") (New-PeFixture "x86" @($uasX86Imports))
Write-Binary (Join-Path $fx "out/dl/base/release/nt-x64/rdcuas.sys") (New-PeFixture "amd64" @($uasAmd64Imports))
$storageUasTable = "docs/gap-analysis/wdm9x.csv"
$storageUasExports = Get-Content -LiteralPath (Join-Path $repo $storageUasTable)
Write-Text (Join-Path $fx $storageUasTable) $storageUasExports
$storageUasArgs = @("-ReleaseScope", "98-up", "-Flavour", "release")
Test-Case "98-up checks the tracked storage and UAS release imports" `
    (Invoke-Script $fx "check-imports.ps1" $storageUasArgs) "pass" `
    @("2 list(s) of systems-9x.list", "rdcumsc.sys (x86): 1 imports, each in its list",
      "rdcuas.sys (x86): 4 imports, each in its list", "rdcuas.sys (amd64): 2 imports, each in its list")
Write-Text (Join-Path $fx $storageUasTable) ($storageUasExports -creplace '^(ntoskrnl\.exe,IoAcquireCancelSpinLock,.*),[^,]+$', '$1,missing')
Test-Case "98-up checks the x86 UAS cancel lock provider on ME" `
    (Invoke-Script $fx "check-imports.ps1" $storageUasArgs) "fail" `
    @("ntoskrnl.exe!IoAcquireCancelSpinLock is registered by no VxD on ME")

# The converter preflight can run before any of its binaries exist.
$fx = New-Fixture "imports-converter"
$map = Join-Path $fx "scripts/imports/systems-user.list"
$table = Join-Path $fx "docs/gap-analysis/user-exports.csv"
$converterMap = @("rdcuboot.exe-x86.allow  XP x86, Server 2003 x86", "setup.exe-x86.allow  XP x86")
Write-Text $map $converterMap
Write-Text (Join-Path $fx "scripts/imports/rdcuboot.exe-x86.allow") @("kernel32.dll!ExitProcess all")
Write-Text (Join-Path $fx "scripts/imports/setup.exe-x86.allow") @("kernel32.dll!CreateEventA all")
Write-Text $table @("module,name,XP x86", "kernel32.dll,ExitProcess,yes", "kernel32.dll,CreateEventA,missing")
Test-Case "converter preflight stops when the Server 2003 x86 column is absent" `
    (Invoke-Script $fx "check-imports.ps1" @("-BootConverter", "x86")) "fail" `
    @("'Server 2003 x86' is not a system of the export table") @("CreateEventA")
Test-Case "the ordinary preflight still checks the ordinary Setup row" (Invoke-Imports $fx) "fail" `
    @("CreateEventA") @("Server 2003 x86")
Write-Text $table @("module,name,XP x86,Server 2003 x86", "kernel32.dll,ExitProcess,yes,missing")
Test-Case "a measured Server 2003 x86 column is enforced" `
    (Invoke-Script $fx "check-imports.ps1" @("-BootConverter", "x86")) "fail" `
    @("ExitProcess is not exported by its module on Server 2003 x86")
Write-Text $table @("module,name,XP x86,Server 2003 x86", "kernel32.dll,ExitProcess,yes,yes")
Write-Text $map @("rdcuboot.exe-x86.allow  XP x86", $converterMap[1])
try {
    Test-Case "converter preflight stops when the x86 mapping omits Server 2003 x86" `
        (Invoke-Script $fx "check-imports.ps1" @("-BootConverter", "x86")) "fail" `
        @("must cover Server 2003 x86")
} finally {
    Write-Text $map $converterMap
}
Test-Case "converter preflight passes when all mapped exports are present" `
    (Invoke-Script $fx "check-imports.ps1" @("-BootConverter", "x86")) "pass" `
    @("systems-user.list") @("CreateEventA")
Write-Text (Join-Path $fx "scripts/imports/systems-user-amd64.list") @("rdcuboot.exe-amd64.allow  XP x64")
Write-Text (Join-Path $fx "scripts/imports/rdcuboot.exe-amd64.allow") @("kernel32.dll!ExitProcess all")
Write-Text (Join-Path $fx "docs/gap-analysis/user-exports-amd64.csv") @("module,name,XP x64", "kernel32.dll,ExitProcess,yes")
Test-Case "the amd64 converter selects its own export table" `
    (Invoke-Script $fx "check-imports.ps1" @("-BootConverter", "amd64")) "pass" @("systems-user-amd64.list")
$w9xLists = Join-Path $fx "scripts/imports/bootconv"
Write-Text (Join-Path $w9xLists "systems-user.list") @("setup.exe-x86.allow  98 SE, ME")
Write-Text (Join-Path $w9xLists "setup.exe-x86.allow") @("kernel32.dll!ExitProcess all")
Write-Text $table @("module,name,98 SE,ME", "kernel32.dll,ExitProcess,yes,yes")
Test-Case "the W9X converter uses its own Setup import list" `
    (Invoke-Script $fx "check-imports.ps1" @("-BootConverter", "w9x", "-ListDir", $w9xLists)) "pass" @("systems-user.list")


}
if (Select-CheckGroup 10) {
# ---- the helper's toolchain check (scripts\check-helper-build.ps1) ---------------

$helperCheck = Join-Path $PSScriptRoot "..\scripts\check-helper-build.ps1"
function Invoke-HelperCheck {
    param([string[]]$LogLines, [byte[]]$Image)
    $dir = Join-Path $runDir ("helper-" + [guid]::NewGuid().ToString("N").Substring(0, 8))
    $log = Join-Path $dir "buildfre.log"
    $img = Join-Path $dir "rdcuhlpr.sys"
    Write-Text $log $LogLines
    Write-Binary $img $Image
    $out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $helperCheck -Log $log -Image $img
    return @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") }
}
function New-HelperImage {
    # A PE image with the helper's header fields, each of which a case may
    # move: subsystem, its version, section alignment, checksum.
    param([int]$Subsystem = 1, [int]$Major = 5, [int]$Minor = 0, [long]$Align = 0x80, [long]$Sum = 0x1234)
    $b = New-PeFixture "x86" @($ntos)
    $opt = [BitConverter]::ToInt32($b, 0x3C) + 24
    Set-U32 $b ($opt + 32) $Align
    Set-U16 $b ($opt + 48) $Major
    Set-U16 $b ($opt + 50) $Minor
    Set-U32 $b ($opt + 64) $Sum
    Set-U16 $b ($opt + 68) $Subsystem
    return $b
}
$kitLib = "1>d:\x\tools\winddk71\lib"
$goodLog = @("1>BUILDMSG: _NT_TARGET_VERSION SET TO WINXP", "1>/subsystem:native,5.00",
             "$kitLib\wxp\i386\BufferOverflowK.lib ", "1>D:\x\tools\WinDDK71\lib\crt\i386\safecrtnt.lib ",
             "$kitLib\wxp\i386\ntoskrnl.lib ", "$kitLib\wxp\i386\wdmsec.lib ")
Test-Case "a WXP, subsystem 5.00 helper build is accepted" (Invoke-HelperCheck $goodLog (New-HelperImage)) "pass" @("helper build: WXP target")
Test-Case "a helper build log without the WINXP target line is refused" `
    (Invoke-HelperCheck @($goodLog | Where-Object { $_ -notmatch "WINXP" }) (New-HelperImage)) "fail" @("_NT_TARGET_VERSION SET TO WINXP")
Test-Case "a helper linked with a lib\wlh\i386 library is refused by name" `
    (Invoke-HelperCheck ($goodLog + "$kitLib\wlh\i386\wdmsec.lib ") (New-HelperImage)) "fail" @("a wlh library")
Test-Case "a helper linked with a library from another folder is refused" `
    (Invoke-HelperCheck ($goodLog + "1>d:\elsewhere\other.lib ") (New-HelperImage)) "fail" @("outside lib\wxp\i386")
Test-Case "lib\crt\i386 admits safecrtnt.lib alone" `
    (Invoke-HelperCheck ($goodLog + "1>D:\x\tools\WinDDK71\lib\crt\i386\other.lib ") (New-HelperImage)) "fail" @("crt\i386\other.lib")
Test-Case "a /DEFAULTLIB: library without its extension is read and refused" `
    (Invoke-HelperCheck ($goodLog + "1>/DEFAULTLIB:d:\x\tools\winddk71\lib\wnet\i386\ntoskrnl") (New-HelperImage)) "fail" @("a wnet library")
Test-Case "a helper build log that names no library is refused" `
    (Invoke-HelperCheck @("1>BUILDMSG: _NT_TARGET_VERSION SET TO WINXP") (New-HelperImage)) "fail" @("names no library")
Test-Case "a helper image of another subsystem is refused" (Invoke-HelperCheck $goodLog (New-HelperImage -Subsystem 2)) "fail" @("not 1 (Native)")
Test-Case "a helper image of subsystem version 5.01 is refused" (Invoke-HelperCheck $goodLog (New-HelperImage -Minor 1)) "fail" @("is 5.1, not 5.00")
Test-Case "a helper image of another section alignment is refused" (Invoke-HelperCheck $goodLog (New-HelperImage -Align 0x1000)) "fail" @("0x1000, not 0x80")
Test-Case "a helper image with a zero checksum is refused" (Invoke-HelperCheck $goodLog (New-HelperImage -Sum 0)) "fail" @("checksum is zero")
Test-Case "a helper file that is no image is refused" `
    (Invoke-HelperCheck $goodLog ([System.Text.Encoding]::ASCII.GetBytes("not an image`r`n"))) "fail" @("header cannot be read")

}
if (Select-CheckGroup 11) {
# ---- the import check: VxD service calls ------------------------------------------

$vxdCalls = @(@{ Device = 0x0001; Service = 0x010D }, @{ Device = 0x0033; Service = 0x0002; Jump = $true })
$vxdList = @("vxd!0001.010D all _Allocate_Global_V86_Data_Area, fixture", "VXD!0033.0002 all fixture")

$fx = New-Fixture "vxd-listed"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services $vxdCalls -FixedService @{ Device = 0x0077; Service = 7 })
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") $vxdList
Test-Case "a VxD whose service calls are listed builds; fixed-up bytes are no call" (Invoke-Build $fx) "pass" `
    @("rdcutest.vxd (x86): 2 service calls, each in its list", "BUILD PASSED") @("vxd!0077.")

$fx = New-Fixture "vxd-data-object"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services $vxdCalls -DataServices @(@{ Device = 0x0099; Service = 1 }))
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") $vxdList
Test-Case "a CD 20 in an object not flagged executable is counted, since every object can run" (Invoke-Imports $fx) "fail" @("imports vxd!0099.0001")

$fx = New-Fixture "vxd-fixup-object-0"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services $vxdCalls -FixedService @{ Device = 0x0077; Service = 7 } -FixupObject 0)
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") $vxdList
Test-Case "a fixup to object 0 refuses the image, and hides no CD 20" (Invoke-Imports $fx) "fail" @("could not be read as an LE image", "is to object 0") @("2 service calls, each in its list")
$fx = New-Fixture "vxd-fixup-flags"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services $vxdCalls -FixedService @{ Device = 0x0077; Service = 7 } -FixupFlags 0x08)
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") $vxdList
Test-Case "a fixup with a target flag the format does not define refuses the image" (Invoke-Imports $fx) "fail" @("sets target flags 0x08")

$fx = New-Fixture "vxd-straddle"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services $vxdCalls -CodePages 2 -StraddleService @{ Device = 0x0055; Service = 1 })
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") $vxdList
Test-Case "a service call across a page boundary of its object is read" (Invoke-Imports $fx) "fail" @("imports vxd!0055.0001")

$fx = New-Fixture "vxd-planted"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services ($vxdCalls + @(@{ Device = 0x0027; Service = 0x0001 })))
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") $vxdList
Test-Case "a VxD service call planted outside the list stops the build" (Invoke-Build $fx) "fail" `
    @($importStep, "imports vxd!0027.0001 (VXDLDR service 0001h), which rdcutest.vxd-x86.allow does not allow", "import check, flavour release failed") @("BUILD PASSED")

$fx = New-Fixture "vxd-no-list"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.386") (New-LeFixture -Services $vxdCalls)
Test-Case "a VxD with no list stops the build" (Invoke-Imports $fx) "fail" @("no import list", "rdcutest.386-x86.allow")

$fx = New-Fixture "vxd-iterated"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services $vxdCalls -CodePageType 1)
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") $vxdList
Test-Case "a VxD whose code page is not the file's bytes is refused" (Invoke-Imports $fx) "fail" @("could not be read as an LE image", "of type 1")
$fx = New-Fixture "vxd-compressed"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services $vxdCalls -CodePageType 5)
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") $vxdList
Test-Case "a VxD whose code page is compressed is refused" (Invoke-Imports $fx) "fail" @("of type 5")

$fx = New-Fixture "vxd-imports"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services $vxdCalls -ImportModules 1)
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") $vxdList
Test-Case "an LE image with an import module table is refused" (Invoke-Imports $fx) "fail" @("LE import table")

$fx = New-Fixture "vxd-bad-row"
Write-Binary (Join-Path $fx "out/vxd/rdcutest.vxd") (New-LeFixture -Services $vxdCalls)
Write-Text (Join-Path $fx "scripts/imports/rdcutest.vxd-x86.allow") @("vxd!0001.010d all", "vxd!0033.0002 all")
Test-Case "a service row in lower-case hex is refused, not left unmatched" (Invoke-Imports $fx) "fail" @("upper-case hex")

}
if (Select-CheckGroup 12) {
# ---- the settings check ----------------------------------------------------------

$goodInf = @(
    "[Version]", "Signature=`"`$Windows NT`$`"", "",
    "[Manufacturer]", "%Mfg%=Rdcu.Models,NTx86", "",
    "[Rdcu.Models.NTx86]", "%Dev%=Rdcu.Install,PCI\VEN_1234", "",
    "[Rdcu.Install.NTx86]", "AddReg=Rdcu.AddReg", "",
    "[Rdcu.Install.NTx86.Services]", "AddService=rdcutest,2,Rdcu.Service", "",
    "[Rdcu.Service]", "AddReg=Rdcu.Service.AddReg", "",
    "[Rdcu.AddReg]", "HKR,,%Iso%,0x00010003,1", "",
    "[Rdcu.Service.AddReg]", "HKR,Parameters,RdcUsbServiceValue,0x00010001,0", "",
    "[Strings]", "Mfg=`"fixture`"", "Dev=`"fixture`"", "Iso=`"RdcUsbDeviceIsolation`""
)
$doc = @("# Settings", "", "``RdcUsbDeviceIsolation``: whether a device is kept apart.", "``RdcUsbServiceValue``: a service value.", "``RdcUsbKnown``: a known value.")

function New-SettingsFixture {
    # A driver in src/wdm/drv: one source file, and optionally its INF and
    # the settings document.
    param([string]$Name, [string[]]$Source, [string[]]$Inf = @(), [switch]$Documented)
    $fx = New-Fixture $Name
    Write-Text (Join-Path $fx "src/wdm/drv/planted.c") $Source
    if ($Inf.Count -gt 0) { Write-Text (Join-Path $fx "src/wdm/drv/rdcutest.inf") $Inf }
    if ($Documented) { Write-Text (Join-Path $fx "docs/using/settings.md") $doc }
    return $fx
}

$fx = New-Fixture "settings"
Write-Text (Join-Path $fx "src/wdm/planted.c") @(
    "/* RdcUsbInComment is named here and is not read. */",
    "#define RDCU_VALUE_ISOLATION L`"RdcUsbDeviceIsolation`""
)
Test-Case "a setting read but neither installed nor documented stops the build" (Invoke-Build $fx) "fail" `
    @("RdcUsbDeviceIsolation, read at src/wdm/planted.c line 2, belongs to no driver", "RdcUsbDeviceIsolation, read at src/wdm/planted.c line 2, is not documented", "settings check failed") `
    @("RdcUsbInComment", $folderStep)
Write-Text (Join-Path $fx "src/wdm/rdcutest.inf") $goodInf
Test-Case "installed by its driver's INF but not documented, it still stops the build" (Invoke-Settings $fx) "fail" `
    @("is not documented") @("written by no installation file", "belongs to no driver")
Write-Text (Join-Path $fx "docs/using/settings.md") $doc
Test-Case "installed and documented, the setting passes" (Invoke-Settings $fx) "pass" `
    @("settings check: 1 settings, each written by its driver's installation file")
Test-Case "the build then stops at src/wdm, whose build finds no driver to build" (Invoke-Build $fx) "fail" `
    @("OK: settings check", "build src/wdm: rdcuxhci.sys", "The build stops here") @($importStep, "BUILD PASSED")

$fx = New-Fixture "settings-setup-range"
Write-Text (Join-Path $fx "scripts/settings/programs.list") @("src/installer | Setup fixture")
Write-Text (Join-Path $fx "src/wdm/drv/rdcutest.inf") ($goodInf -replace '^HKR,,%Iso%,.*$', (
    "HKR,,RdcUsbXhciPacketAlign,0x00010003,1" + [Environment]::NewLine +
    "HKR,,RdcUsbXhciDoorbellReadback,0x00010003,1"
))
Write-Text (Join-Path $fx "docs/using/settings.md") @(
    '| Value | What it sets | Minimum | Maximum | Default |',
    '|---|---|---|---|---|',
    '| `RdcUsbXhciPacketAlign` | A switch. | `0` | `1` | `1` |',
    '| `RdcUsbXhciDoorbellReadback` | A switch. | `0` | `1` | `1` |'
)
$setup = Join-Path $fx "src/installer/rdcu_inst_core.c"
$rows = @(
    'const INST_VALUE instValues[] = {',
    '    { "RdcUsbXhciPacketAlign", X, A, 0UL, 0x3UL, "switch", NULL, 0, { "off", "on" }, 0UL, 0UL },',
    '    { "RdcUsbXhciDoorbellReadback", X, A, 0UL, 0x3UL, "switch", NULL, 0, { "off", "on" }, 0UL, 0UL },',
    '};'
)
Write-Text $setup $rows
Test-Case "Setup choice lists match the documented minimum and maximum" (Invoke-Settings $fx) "pass" @("settings check:")
Write-Text $setup ($rows -replace '0UL, 0UL \},', '1UL, 1UL },')
Test-Case "the settings check rejects both xHCI rows' former 1..1 bounds" (Invoke-Settings $fx) "fail" @(
    "RdcUsbXhciPacketAlign has range 1..1, docs/using/settings.md has 0..1",
    "RdcUsbXhciDoorbellReadback has range 1..1, docs/using/settings.md has 0..1"
)

# A user-mode program's names (scripts\settings\programs.list).
$fx = New-SettingsFixture "settings-program" @("#define RDCU_VALUE_ISOLATION L`"RdcUsbDeviceIsolation`"") $goodInf -Documented
Write-Text (Join-Path $fx "src/tree/tool.c") @(
    "void t(HKEY k) {",
    "    RegQueryValueExA(k, `"RdcUsbDeviceIsolation`", 0, 0, 0, 0);",
    "    RegQueryValueExA(k, `"RdcUsbKnown`", 0, 0, 0, 0);",
    "}")
Test-Case "a program's name, its folder not listed as a program's, belongs to no driver" (Invoke-Settings $fx) "fail" `
    @("RdcUsbDeviceIsolation, read at src/tree/tool.c line 2, belongs to no driver")
Write-Text (Join-Path $fx "scripts/settings/programs.list") @("# fixture", "src/tree | a program (fixture)")
Test-Case "a program's name a driver's INF writes passes; one no driver writes or reads, documented, still fails" (Invoke-Settings $fx) "fail" `
    @("RdcUsbKnown, named at src/tree/tool.c line 3 by a user-mode program (scripts/settings/programs.list), is written by no driver's installation file in the tree, and no program writes it") `
    @("RdcUsbDeviceIsolation, named at", "belongs to no driver", "RdcUsbKnown, named at src/tree/tool.c line 3 by a user-mode program, is not documented")
Write-Text (Join-Path $fx "src/tree/tool.c") @(
    "void t(HKEY k) {",
    "    RegQueryValueExA(k, `"RdcUsbDeviceIsolation`", 0, 0, 0, 0);",
    "}")
Test-Case "a program whose every name a driver's INF writes, documented, passes" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
Write-Text (Join-Path $fx "src/tree/tool.c") @("void t(HKEY k) { RegQueryValueExA(k, `"RdcUsbUndocumented`", 0, 0, 0, 0); }")
Write-Text (Join-Path $fx "src/wdm/drv/rdcutest.inf") ($goodInf[0..19] + @("HKR,,RdcUsbUndocumented,0x00010001,0") + $goodInf[20..($goodInf.Count - 1)])
Test-Case "a program's name a driver's INF writes but no document names fails" (Invoke-Settings $fx) "fail" `
    @("RdcUsbUndocumented, named at src/tree/tool.c line 1 by a user-mode program, is not documented") @("is written by no driver's installation file")
Write-Text (Join-Path $fx "src/tree/tool.c") @("void t(HKEY k) { RegSetValueExA(k, `"RdcUsbSetupWrites`", 0, 4, 0, 4); }")
Write-Text (Join-Path $fx "src/wdm/drv/planted.c") @("#define RDCU_VALUE_SETUP L`"RdcUsbSetupWrites`"")
Write-Text (Join-Path $fx "docs/using/settings.md") ($doc + @("``RdcUsbSetupWrites``: written by Setup."))
Test-Case "a value the program writes and a driver reads passes on the program's side; the driver's own rule still holds" (Invoke-Settings $fx) "fail" `
    @("RdcUsbSetupWrites, read at src/wdm/drv/planted.c line 1, is written by no installation file of its driver") @("named at src/tree/tool.c")
Write-Text (Join-Path $fx "src/wdm/drv/planted.c") @("#define RDCU_VALUE_ISOLATION L`"RdcUsbDeviceIsolation`"")
Test-Case "a value the program writes that no driver reads fails" (Invoke-Settings $fx) "fail" `
    @("RdcUsbSetupWrites, named at src/tree/tool.c line 1 by a user-mode program (scripts/settings/programs.list), is written by no driver's installation file in the tree, it writes it, but neither a driver in the tree nor another program reads it")
Write-Text (Join-Path $fx "scripts/settings/programs.list") @("src/tree")
Test-Case "a programs.list line with no reason is refused" (Invoke-Settings $fx) "fail" @("programs.list line 1: expected")

$fx = New-SettingsFixture "settings-bare-prefix" @("static const WCHAR p[] = L`"RdcUsb`";") $goodInf -Documented
Test-Case "a setting name built at run time from the bare prefix is refused" (Invoke-Settings $fx) "fail" @("the bare prefix")

# What a driver reads: names the check once missed or misread.
$fx = New-SettingsFixture "settings-joined" @("x(L`"Rdc`" L`"UsbMissing`");") $goodInf -Documented
Test-Case "a name made of adjacent literals is read whole" (Invoke-Settings $fx) "fail" @("RdcUsbMissing, read at src/wdm/drv/planted.c line 1, is written by no installation file")
$fx = New-SettingsFixture "settings-joined-known" @("x(L`"RdcUsbKnown`" L`"Missing`");") $goodInf -Documented
Test-Case "a known name joined to more is read as the name it makes" (Invoke-Settings $fx) "fail" @("RdcUsbKnownMissing, read at") @("RdcUsbKnown, read at")
$fx = New-SettingsFixture "settings-case" @("x(L`"rdcusbMissing`");") $goodInf -Documented
Test-Case "a name a case apart from the prefix is refused" (Invoke-Settings $fx) "fail" @("`"rdcusbMissing`" differs from the prefix RdcUsb only in case")
$fx = New-SettingsFixture "settings-escape" @("x(L`"Rdc\x55sbMissing`");") $goodInf -Documented
Test-Case "a name spelt with an escape is decoded and read" (Invoke-Settings $fx) "fail" @("RdcUsbMissing, read at")
$fx = New-SettingsFixture "settings-macro-fragment" @("#define RDCU_P L`"Rdc`"", "x(RDCU_P L`"UsbMissing`");") $goodInf -Documented
Test-Case "a macro holding a fragment of a name is refused, and the name it makes read" (Invoke-Settings $fx) "fail" @("a fragment of the prefix RdcUsb", "RdcUsbMissing, read at src/wdm/drv/planted.c line 2")

$wrapper = @(
    "#define RDCU_VALUE_ISOLATION L`"RdcUsbDeviceIsolation`"",
    "static NTSTATUS rdcuQuery(PCWSTR name, PULONG value)",
    "{",
    "    RTL_QUERY_REGISTRY_TABLE table[2];",
    "    table[0].Name = (PWSTR)name;",
    "    return RtlQueryRegistryValues(RTL_REGISTRY_SERVICES, L`"rdcutest`", table, value, NULL);",
    "}",
    "static NTSTATUS rdcuReadDword(PVOID hc, PCWSTR name, PULONG value) { return rdcuQuery(name, value); }"
)
$fx = New-SettingsFixture "settings-wrapper" ($wrapper + @("VOID rdcuStart(PVOID hc) { ULONG v; rdcuReadDword(hc, RDCU_VALUE_ISOLATION, &v); }")) $goodInf -Documented
Test-Case "a name passed through the driver's own reader to a query table is followed and passes" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
$fx = New-SettingsFixture "settings-non-literal" ($wrapper + @("VOID rdcuStart(PVOID hc, PCWSTR *names) { ULONG v; rdcuReadDword(hc, names[1], &v); }")) $goodInf -Documented
Test-Case "a value name that is no literal, at the driver's own reader, is refused" (Invoke-Settings $fx) "fail" @("the value name passed to rdcuReadDword is not one the check can read")
$fx = New-SettingsFixture "settings-counted" @("VOID r(HANDLE k, PWSTR built) { UNICODE_STRING u; RtlInitUnicodeString(&u, built + 2); ZwQueryValueKey(k, &u, 0, 0, 0, 0); }") $goodInf -Documented
Test-Case "a counted string built from no literal, at ZwQueryValueKey, is refused" (Invoke-Settings $fx) "fail" @("passed to ZwQueryValueKey is not one the check can read")

# A reader reached in a form no token spells.
$fx = New-SettingsFixture "settings-paste" @("#define RDCU_QUERY RegQueryValue##ExW", "VOID r(HKEY k) { WCHAR b[8]; RDCU_QUERY(k, b, 0, 0, 0, 0); }") $goodInf -Documented
Test-Case "a reader's name made by token pasting is refused" (Invoke-Settings $fx) "fail" @("the token paste 'RegQueryValue ## ExW' in the macro RDCU_QUERY")
$fx = New-SettingsFixture "settings-splice" @("VOID r(HKEY k) { WCHAR b[8]; RegQueryValue\", "ExW(k, b, 0, 0, 0, 0); }") $goodInf -Documented
Test-Case "a reader's name split by a backslash-newline is spliced and read" (Invoke-Settings $fx) "fail" @("src/wdm/drv/planted.c line 1 (in r): the value name passed to RegQueryValueExW")

# A name set from a literal and then changed.
$known = $goodInf.Clone()
$known[[Array]::IndexOf($known, "AddReg=Rdcu.AddReg")] = "AddReg=Rdcu.AddReg,Rdcu.More"
$known += @("", "[Rdcu.More]", "HKR,,RdcUsbKnown,0x00010001,1")
$fx = New-SettingsFixture "settings-counted-changed" @("VOID r(HANDLE k, PWSTR built) { UNICODE_STRING u; RtlInitUnicodeString(&u, L`"RdcUsbKnown`"); u.Buffer = built; u.Length = 8; ZwQueryValueKey(k, &u, 0, 0, 0, 0); }") $known -Documented
Test-Case "a counted string set from a literal and then changed is refused" (Invoke-Settings $fx) "fail" @("the counted string 'u' is changed through a member or an element at line 1")
$fx = New-SettingsFixture "settings-table-changed" @("static PCWSTR names[] = { L`"RdcUsbKnown`" };", "VOID r(HKEY k, PCWSTR built) { names[0] = built; RegQueryValueExW(k, names[0], 0, 0, 0, 0); }") $known -Documented
Test-Case "a table of literals with an element changed is refused" (Invoke-Settings $fx) "fail" @("whose names the check cannot know at the read: it is assigned to at src/wdm/drv/planted.c line 2")

# What is written: rows the check once counted as writes.
function Get-InfWith {
    param([string[]]$Rows, [string[]]$Extra = @())
    return ($goodInf + @("", "[Rdcu.More]") + $Rows + $Extra)
}
$missing = @("#define RDCU_VALUE_MISSING L`"RdcUsbKnown`"")
$fx = New-SettingsFixture "settings-unreached" $missing (Get-InfWith @("HKR,,RdcUsbKnown,0x00010001,1") @("[Unused.Install]", "AddReg=Rdcu.More")) -Documented
Test-Case "an AddReg section no install reaches writes nothing" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at", "written by no installation file of its driver")
$reached = $goodInf.Clone()
$reached[[Array]::IndexOf($reached, "AddReg=Rdcu.AddReg")] = "AddReg=Rdcu.AddReg,Rdcu.More"
$fx = New-SettingsFixture "settings-reached" $missing ($reached + @("", "[Rdcu.More]", "HKR,,RdcUsbKnown,0x00010001,1")) -Documented
Test-Case "the same row in a section the decorated install reaches writes the value" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
$fx = New-SettingsFixture "settings-delete-row" $missing ($reached + @("", "[Rdcu.More]", "HKR,,RdcUsbKnown,0x00000004")) -Documented
Test-Case "a delete row (flag 0x00000004) is not a write" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at")
$fx = New-SettingsFixture "settings-key-only" $missing ($reached + @("", "[Rdcu.More]", "HKR,,RdcUsbKnown,0x00000010")) -Documented
Test-Case "a key-only row's ignored value name is not a write" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at")
$fx = New-SettingsFixture "settings-subkey" $missing ($reached + @("", "[Rdcu.More]", "HKR,RdcUsbKnown,Other,0x00010001,1")) -Documented
Test-Case "a subkey of that name is not a write of the value" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at")
$fx = New-SettingsFixture "settings-reg-delete" $missing $goodInf -Documented
Write-Text (Join-Path $fx "src/wdm/drv/rdcutest.reg") @("REGEDIT4", "", "[HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\RdcUsb]", "`"RdcUsbKnown`"=-")
Test-Case "a .reg deletion is not a write" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at")
Write-Text (Join-Path $fx "src/wdm/drv/rdcutest.reg") @("REGEDIT4", "", "[HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\RdcUsb]", "`"RdcUsbKnown`"=dword:00000001")
Test-Case "a .reg value line under the key for every controller is a write" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
Write-Text (Join-Path $fx "src/wdm/drv/rdcutest.reg") @("REGEDIT4", "", "[HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\rdcutest]", "`"RdcUsbKnown`"=dword:00000001")
Test-Case "a .reg value line under another key is not a write" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at", "written under HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\rdcutest in src/wdm/drv/rdcutest.reg")

# Which key a row writes under.
$fx = New-SettingsFixture "settings-key-hkcu" $missing ($reached + @("", "[Rdcu.More]", "HKCU,Software\Unrelated,RdcUsbKnown,0x00010001,1")) -Documented
Test-Case "a write under an unrelated key is not a write of the setting" (Invoke-Settings $fx) "fail" @("is written by no installation file of its driver", "written under HKCU\Software\Unrelated from [Rdcu.More]")
$fx = New-SettingsFixture "settings-key-params-in-device" $missing ($reached + @("", "[Rdcu.More]", "HKR,Parameters,RdcUsbKnown,0x00010001,1")) -Documented
Test-Case "HKR,Parameters in a device install section is not a key the driver reads" (Invoke-Settings $fx) "fail" @("is written by no installation file of its driver")
$fx = New-SettingsFixture "settings-key-machine" $missing ($reached + @("", "[Rdcu.More]", "HKLM,`"SYSTEM\CurrentControlSet\Services\RdcUsb`",RdcUsbKnown,0x00010001,1")) -Documented
Test-Case "a write under HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb counts" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")

# Which targets a write reaches.
$archInf = @(
    "[Version]", "Signature=`"`$Windows NT`$`"", "",
    "[Manufacturer]", "%Mfg%=Rdcu.Models,NTx86,NTamd64", "",
    "[Rdcu.Models.NTx86]", "%Dev%=Rdcu.Install,PCI\VEN_1234", "",
    "[Rdcu.Models.NTamd64]", "%Dev%=Rdcu.Install,PCI\VEN_1234", "",
    "[Rdcu.Install.NTx86]", "CopyFiles=Rdcu.Files", "",
    "[Rdcu.Install.NTamd64]", "AddReg=Rdcu.AddReg", "",
    "[Rdcu.AddReg]", "HKR,,RdcUsbKnown,0x00010003,1", "",
    "[Strings]", "Mfg=`"fixture`"", "Dev=`"fixture`""
)
$fx = New-SettingsFixture "settings-arch-pooled" $missing $archInf -Documented
Test-Case "a value written by the amd64 install alone is not written on x86" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at", "is not written on x86 (NT 5.1 and later): no way its driver's INFs install there (src/wdm/drv/rdcutest.inf [Rdcu.Models.NTx86] on x86, NT 5.1 and later)") @("not written on amd64")
Write-Text (Join-Path $fx "scripts/settings/exemptions.allow") @("targets | src/wdm/drv | RdcUsbKnown | amd64 | docs/using/settings.md | read by the 64-bit build alone (fixture)")
Test-Case "the same passes once the exemption list says it is read on amd64 alone" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
$supersededInf = @(
    "[Version]", "Signature=`"`$Windows NT`$`"", "",
    "[Manufacturer]", "%Mfg%=Rdcu.Models,NTamd64", "",
    "[Rdcu.Models]", "%Dev%=Rdcu.Old,PCI\VEN_1234", "",
    "[Rdcu.Models.NTamd64]", "%Dev%=Rdcu.New,PCI\VEN_1234", "",
    "[Rdcu.Old]", "AddReg=Rdcu.AddReg", "",
    "[Rdcu.New]", "CopyFiles=Rdcu.Files", "",
    "[Rdcu.AddReg]", "HKR,,RdcUsbKnown,0x00010003,1", "",
    "[Strings]", "Mfg=`"fixture`"", "Dev=`"fixture`""
)
$fx = New-SettingsFixture "settings-arch-superseded" $missing $supersededInf -Documented
Test-Case "an undecorated models section does not write for amd64, where the decorated one is read" (Invoke-Settings $fx) "fail" @("is not written on amd64 (NT 5.2 and later): no way its driver's INFs install there (src/wdm/drv/rdcutest.inf [Rdcu.Models.NTamd64] on amd64, NT 5.2 and later)") @("not written on x86")

# Windows 2000 and XP split in one INF: 2000 reads no decoration.
function Get-SplitInf {
    param([string[]]$Old, [string[]]$Xp)
    return @(
        "[Version]", "Signature=`"`$Windows NT`$`"", "",
        "[Manufacturer]", "%Mfg%=Rdcu.Models,NTx86.5.1", "",
        "[Rdcu.Models]", "%Dev%=Rdcu.Old,PCI\VEN_1234", "",
        "[Rdcu.Models.NTx86.5.1]", "%Dev%=Rdcu.Xp,PCI\VEN_1234", "",
        "[Rdcu.Old.NTx86]", "AddReg=Rdcu.Old.AddReg", "",
        "[Rdcu.Xp.NTx86]", "AddReg=Rdcu.Xp.AddReg", "",
        "[Rdcu.Old.AddReg]") + $Old + @("", "[Rdcu.Xp.AddReg]") + $Xp + @("", "[Strings]", "Mfg=`"fixture`"", "Dev=`"fixture`"")
}
$fx = New-SettingsFixture "settings-split-xp-only" $missing (Get-SplitInf @() @("HKR,,RdcUsbKnown,0x00010003,0")) -Documented
Test-Case "a value written only on the XP path of a split INF is not written on Windows 2000" (Invoke-Settings $fx) "fail" @("is not written on x86 (Windows 2000): no way its driver's INFs install there (src/wdm/drv/rdcutest.inf [Rdcu.Models] on x86, Windows 2000)") @("NT 5.1 and later)")
$fx = New-SettingsFixture "settings-split-2000-only" $missing (Get-SplitInf @("HKR,,RdcUsbKnown,0x00010003,1") @()) -Documented
Test-Case "a value written only on the Windows 2000 path is not written on XP and later" (Invoke-Settings $fx) "fail" @("is not written on x86 (NT 5.1 and later): no way its driver's INFs install there (src/wdm/drv/rdcutest.inf [Rdcu.Models.NTx86.5.1] on x86, NT 5.1 and later)") @("(Windows 2000)")
$fx = New-SettingsFixture "settings-split-both" $missing (Get-SplitInf @("HKR,,RdcUsbKnown,0x00010003,1") @("HKR,,RdcUsbKnown,0x00010003,0")) -Documented
Test-Case "a value written on both paths of a split INF passes" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")

# Values the driver writes itself: the exemption list.
$selfSource = @("VOID r(HANDLE k) { UNICODE_STRING u; ULONG v = 1; RtlInitUnicodeString(&u, L`"RdcUsbKnown`"); ZwSetValueKey(k, &u, 0, REG_DWORD, &v, 4); ZwQueryValueKey(k, &u, 0, 0, 0, 0); }")
$selfRow = "self-written | src/wdm/drv | RdcUsbKnown | hardware | src/wdm/drv/planted.c | docs/using/settings.md | the driver records what it found, for the next start (fixture)"
$fx = New-SettingsFixture "settings-self-written" $selfSource $goodInf -Documented
Test-Case "a value the driver writes itself, not listed, is held to its installation file" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at", "written by no installation file")
Write-Text (Join-Path $fx "scripts/settings/exemptions.allow") @("# fixture", $selfRow)
Test-Case "an exempted value the driver writes and documents passes" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
Write-Text (Join-Path $fx "scripts/settings/exemptions.allow") @($selfRow, "self-written | src/wdm/drv | RdcUsbStale | driver | src/wdm/drv/planted.c | docs/using/settings.md | read once (fixture)")
Test-Case "an exemption that matches no read is stale, and fails" (Invoke-Settings $fx) "fail" @("exemptions.allow line 2: RdcUsbStale is read nowhere in src/wdm/drv")
$fx = New-SettingsFixture "settings-self-unwritten" @("VOID r(HANDLE k) { UNICODE_STRING u; RtlInitUnicodeString(&u, L`"RdcUsbKnown`"); ZwQueryValueKey(k, &u, 0, 0, 0, 0); }") $goodInf -Documented
Write-Text (Join-Path $fx "scripts/settings/exemptions.allow") @($selfRow)
Test-Case "an exempted value the source never writes fails" (Invoke-Settings $fx) "fail" @("exemptions.allow line 1: src/wdm/drv/planted.c does not write RdcUsbKnown")
$fx = New-SettingsFixture "settings-self-undocumented" $selfSource $goodInf
Write-Text (Join-Path $fx "docs/using/other.md") @("# Other", "", "Nothing of the setting.")
Write-Text (Join-Path $fx "scripts/settings/exemptions.allow") @($selfRow.Replace("docs/using/settings.md", "docs/using/other.md"))
Test-Case "an exempted value left undocumented fails" (Invoke-Settings $fx) "fail" @("its docs page docs/using/other.md does not document RdcUsbKnown", "RdcUsbKnown, read at src/wdm/drv/planted.c line 1, is not documented")
# A driver with no installation file (RDCUPFW.VXD): its self-written row names its folder.
$fx = New-SettingsFixture "settings-no-inf" $selfSource @() -Documented
Test-Case "a folder with no installation file and no row belongs to no driver" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at src/wdm/drv/planted.c line 1, belongs to no driver")
Write-Text (Join-Path $fx "scripts/settings/exemptions.allow") @("# fixture", $selfRow)
Test-Case "a self-written row makes a folder with no installation file the driver of its values" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
$fx = New-SettingsFixture "settings-no-inf-other" ($selfSource + @("VOID q(HANDLE k) { UNICODE_STRING u; RtlInitUnicodeString(&u, L`"RdcUsbOther`"); ZwQueryValueKey(k, &u, 0, 0, 0, 0); }")) @() -Documented
Write-Text (Join-Path $fx "docs/using/settings.md") ($doc + @("``RdcUsbOther``: another value."))
Write-Text (Join-Path $fx "scripts/settings/exemptions.allow") @("# fixture", $selfRow)
Test-Case "a value read there that no row names is written by no installation file" (Invoke-Settings $fx) "fail" @("RdcUsbOther, read at", "written by no installation file of its driver (src/wdm/drv")
$fx = New-SettingsFixture "settings-other-driver" $missing $goodInf -Documented
Write-Text (Join-Path $fx "src/wdm/other/rdcuother.inf") ($reached + @("", "[Rdcu.More]", "HKR,,RdcUsbKnown,0x00010001,1"))
Test-Case "another driver's INF does not write a value for this one" (Invoke-Settings $fx) "fail" @("RdcUsbKnown, read at", "no installation file of its driver (src/wdm/drv")

# Key names: a literal every use of which is a key's path is not a value.
$keyed = @(
    "#define RDCU_MACHINE_KEY L`"RdcUsb`"",
    "#define RDCU_SESSION_KEY L`"RdcUsbSessionKey`"",
    "static ULONG rdcuQuery(ULONG relativeTo, PWSTR path, PCWSTR name, PULONG value)",
    "{",
    "    RTL_QUERY_REGISTRY_TABLE table[2];",
    "    table[0].Name = (PWSTR)name;",
    "    return RtlQueryRegistryValues(relativeTo, path, table, value, NULL);",
    "}",
    "static NTSTATUS rdcuCreate(HANDLE parent, PCWSTR name, PHANDLE key)",
    "{",
    "    OBJECT_ATTRIBUTES oa;",
    "    UNICODE_STRING s;",
    "    RtlInitUnicodeString(&s, name);",
    "    InitializeObjectAttributes(&oa, &s, OBJ_CASE_INSENSITIVE, parent, NULL);",
    "    return ZwCreateKey(key, KEY_READ, &oa, 0, NULL, REG_OPTION_VOLATILE, NULL);",
    "}"
)
$fx = New-SettingsFixture "settings-key-names" ($keyed + @("VOID r(HANDLE p) { ULONG v; HANDLE k; rdcuQuery(RTL_REGISTRY_SERVICES, (PWSTR)RDCU_MACHINE_KEY, L`"RdcUsbKnown`", &v); rdcuCreate(p, RDCU_SESSION_KEY, &k); }")) $known -Documented
Test-Case "the machine-wide key's name and a key the driver creates are keys, not values read" (Invoke-Settings $fx) "pass" @("settings check: 1 settings") @("the bare prefix", "RdcUsbSessionKey")
$fx = New-SettingsFixture "settings-key-names-queried" ($keyed + @("VOID r(HANDLE p) { ULONG v; HANDLE k; rdcuQuery(RTL_REGISTRY_SERVICES, (PWSTR)RDCU_MACHINE_KEY, RDCU_MACHINE_KEY, &v); rdcuCreate(p, RDCU_SESSION_KEY, &k); rdcuQuery(RTL_REGISTRY_SERVICES, L`"rdcutest`", RDCU_SESSION_KEY, &v); }")) $known -Documented
Test-Case "a key's name that is also queried as a value is read as one" (Invoke-Settings $fx) "fail" @("src/wdm/drv/planted.c line 1: the bare prefix", "RdcUsbSessionKey, read at src/wdm/drv/planted.c line 2, is written by no installation file")

# A table filled by a list macro, and the core's headers it may be spelt with.
$listed = @(
    "#define RDCU_NAMES(X) X(`"RdcUsbKnown`") X(`"RdcUsbMissing`")",
    "#define RDCU_WIDE(s) L ## s,",
    "static const PCWSTR rdcuNames[] = { RDCU_NAMES(RDCU_WIDE) };",
    "VOID r(HKEY k, ULONG i) { RegQueryValueExW(k, rdcuNames[i], 0, 0, 0, 0); }"
)
$fx = New-SettingsFixture "settings-list-table" $listed $known -Documented
Test-Case "a table a list macro fills is read whole: an element no INF writes is caught" (Invoke-Settings $fx) "fail" @("RdcUsbMissing, read at src/wdm/drv/planted.c line 1, is written by no installation file") @("RdcUsbKnown, read at", "not one the check can read")
$fx = New-SettingsFixture "settings-list-table-stringized" @("#define RDCU_NAMES(X) X(RdcUsbKnown)", "#define RDCU_WIDE(s) L#s,", $listed[2], $listed[3]) $known -Documented
Test-Case "a table a list macro fills by stringizing is refused" (Invoke-Settings $fx) "fail" @("'rdcuNames [ i ]' is not a literal")
$coreRepo = Join-Path $runDir "core-settings"
Write-Text (Join-Path $coreRepo "src/xhci/names.h") @("#define RDCU_NAMES(X) X(`"RdcUsbKnown`")")
[void](Invoke-FixtureGit $coreRepo @("init", "-q"))
[void](Invoke-FixtureGit $coreRepo @("add", "src/xhci/names.h"))
[void](Invoke-FixtureGit $coreRepo @("-c", "user.name=fixture", "-c", "user.email=fixture@example.invalid", "commit", "-q", "-m", "fixture"))
$coreCommit = (Invoke-FixtureGit $coreRepo @("rev-parse", "HEAD")).Trim()
$fx = New-SettingsFixture "settings-core-macro" @($listed[1], $listed[2], $listed[3]) $known -Documented
Write-Text (Join-Path $fx "src/wdm/drv/core.commit") @("# the core's commit (fixture)", $coreCommit)
Test-Case "a list macro defined in the core's header, at the commit core.commit names, is read" (Invoke-Script $fx "check-settings.ps1" @("-CoreDir", $coreRepo)) "pass" @("settings check: 1 settings")
Test-Case "the same fails where the core's headers cannot be read, not passing over the table" (Invoke-Script $fx "check-settings.ps1" @("-CoreDir", (Join-Path $runDir "no-core"))) "fail" `
    @("src/wdm/drv/core.commit: the check reads rdc-usb-core's headers at the commit this names", "the value name passed to RegQueryValueExW is not one the check can read")
Write-Text (Join-Path $fx "src/wdm/drv/core.commit") @("# the core's commit (fixture)", "0123456789abcdef0123456789abcdef01234567")
Test-Case "and where core.commit names a commit the core does not hold" (Invoke-Script $fx "check-settings.ps1" @("-CoreDir", $coreRepo)) "fail" @("holds no commit 0123456789abcdef0123456789abcdef01234567")
# src/wdm/ehci builds against the core's src/include, not its src/xhci: its pin,
# at a later commit whose src/xhci header defines the list
# macro differently, reads src/include there, so the macro src/wdm reads is
# still defined once.
Write-Text (Join-Path $coreRepo "src/xhci/names.h") @("#define RDCU_NAMES(X) X(`"RdcUsbLater`")")
Write-Text (Join-Path $coreRepo "src/include/usbos.h") @("#define OS_EVENT_SIZE 32")
[void](Invoke-FixtureGit $coreRepo @("add", "src/xhci/names.h", "src/include/usbos.h"))
[void](Invoke-FixtureGit $coreRepo @("-c", "user.name=fixture", "-c", "user.email=fixture@example.invalid", "commit", "-q", "-m", "fixture, later"))
$coreLater = (Invoke-FixtureGit $coreRepo @("rev-parse", "HEAD")).Trim()
Write-Text (Join-Path $fx "src/wdm/drv/core.commit") @("# the core's commit (fixture)", $coreCommit)
Write-Text (Join-Path $fx "src/wdm/ehci/core.commit") @("# the core's commit (fixture)", $coreLater)
Test-Case "src/wdm/ehci's pin reads the core's src/include, so src/wdm's macro at its own pin is still read" (Invoke-Script $fx "check-settings.ps1" @("-CoreDir", $coreRepo)) "pass" @("settings check: 1 settings")
Write-Text (Join-Path $fx "src/wdm/ehci/core.commit") @("# the core's commit (fixture)", $coreCommit)
Test-Case "and src/wdm/ehci's pin at a commit with no src/include fails, not passing over it" (Invoke-Script $fx "check-settings.ps1" @("-CoreDir", $coreRepo)) "fail" @("src/wdm/ehci/core.commit: the check reads rdc-usb-core's headers", "holds no commit $coreCommit with files in it")

# Values the test build alone reads: the test-build rows.
$qemuSources = @("TARGETNAME=rdcutest", "!IF `"`$(BUILD_ALT_DIR)`" == `"chk_qemu`"", "C_DEFINES=`$(C_DEFINES) -DXHCI_FLAVOUR_QEMU", "!ELSE", "C_DEFINES=`$(C_DEFINES) -DXHCI_FLAVOUR_RELEASE", "!ENDIF")
$qemuRead = @("#if defined(XHCI_FLAVOUR_QEMU)", "#define RDCU_VALUE_PROBE L`"RdcUsbQemuProbe`"", "#endif", "VOID r(HKEY k)", "{", "#if defined(XHCI_FLAVOUR_QEMU)", "    RegQueryValueExW(k, RDCU_VALUE_PROBE, 0, 0, 0, 0);", "#endif", "}")
$qemuRow = "test-build | src/wdm/drv | RdcUsbQemuProbe | docs/using/settings.md | read by the test build alone (fixture)"
function New-QemuFixture {
    param([string]$Name, [string[]]$Source, [string[]]$Rows = @($qemuRow), [string[]]$Sources = $qemuSources)
    $fx = New-SettingsFixture $Name $Source $known
    Write-Text (Join-Path $fx "docs/using/settings.md") ($doc + @("``RdcUsbQemuProbe``: a test build's switch."))
    Write-Text (Join-Path $fx "src/wdm/drv/sources") $Sources
    if ($Rows.Count -gt 0) { Write-Text (Join-Path $fx "scripts/settings/exemptions.allow") $Rows }
    return $fx
}
$fx = New-QemuFixture "settings-qemu-unlisted" $qemuRead @()
Test-Case "a test build's value no row names is held to the INF" (Invoke-Settings $fx) "fail" @("RdcUsbQemuProbe, read at src/wdm/drv/planted.c line 2, is written by no installation file")
$fx = New-QemuFixture "settings-qemu" $qemuRead
Test-Case "a test build's value read under #if defined(XHCI_FLAVOUR_QEMU) alone passes with its row" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
$fx = New-QemuFixture "settings-qemu-wrapper" @("static VOID rdcuQemuRead(HKEY k, PCWSTR name)", "{", "#ifdef XHCI_FLAVOUR_QEMU", "    RegQueryValueExW(k, name, 0, 0, 0, 0);", "#endif", "}", "VOID r(HKEY k) { rdcuQemuRead(k, L`"RdcUsbQemuProbe`"); }")
Test-Case "a test build's value handed to a reader that reads under the guard alone passes" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
$fx = New-QemuFixture "settings-qemu-wrong-name" $qemuRead @($qemuRow, "test-build | src/wdm/drv | RdcUsbKnown | docs/using/settings.md | not the test build's (fixture)")
Test-Case "a test-build row for a name that is not RdcUsbQemu... is refused" (Invoke-Settings $fx) "fail" @("'RdcUsbKnown' is not a test-build value")
$fx = New-QemuFixture "settings-qemu-release-read" @("#define RDCU_VALUE_PROBE L`"RdcUsbQemuProbe`"", "VOID r(HKEY k) { RegQueryValueExW(k, RDCU_VALUE_PROBE, 0, 0, 0, 0); }")
Test-Case "a test-build value the release build reads is not exempted" (Invoke-Settings $fx) "fail" @("RdcUsbQemuProbe is read at src/wdm/drv/planted.c line 2 by a way that does not pass through code compiled in the qemu flavour alone")
$fx = New-QemuFixture "settings-qemu-else" @("#define RDCU_VALUE_PROBE L`"RdcUsbQemuProbe`"", "VOID r(HKEY k)", "{", "#if defined(XHCI_FLAVOUR_QEMU)", "    k = 0;", "#else", "    RegQueryValueExW(k, RDCU_VALUE_PROBE, 0, 0, 0, 0);", "#endif", "}")
Test-Case "a read in the #else of the qemu flavour's #if is the release build's" (Invoke-Settings $fx) "fail" @("by a way that does not pass through code compiled in the qemu flavour alone")
$fx = New-QemuFixture "settings-qemu-or" @("#define RDCU_VALUE_PROBE L`"RdcUsbQemuProbe`"", "VOID r(HKEY k)", "{", "#if defined(XHCI_FLAVOUR_QEMU) || defined(RDCU_OTHER)", "    RegQueryValueExW(k, RDCU_VALUE_PROBE, 0, 0, 0, 0);", "#endif", "}")
Test-Case "a read under a condition or'ed with the flavour is not the qemu flavour's alone" (Invoke-Settings $fx) "fail" @("by a way that does not pass through code compiled in the qemu flavour alone")
$fx = New-QemuFixture "settings-qemu-spelt" @("#define RDCU_VALUE_PROBE L`"RdcUsbQemuProbe`"", "VOID r(HKEY k, PWSTR b)", "{", "#if defined(XHCI_FLAVOUR_QEMU)", "    RegQueryValueExW(k, RDCU_VALUE_PROBE, 0, 0, 0, 0);", "#endif", "    wcscpy(b, RDCU_VALUE_PROBE);", "}")
Test-Case "a test-build name also handed elsewhere in the release build is not exempted" (Invoke-Settings $fx) "fail" @("RdcUsbQemuProbe is spelt at src/wdm/drv/planted.c line 1 outside code compiled in the qemu flavour alone")
$fx = New-QemuFixture "settings-qemu-marker-everywhere" $qemuRead @($qemuRow) @("TARGETNAME=rdcutest", "C_DEFINES=`$(C_DEFINES) -DXHCI_FLAVOUR_QEMU")
Test-Case "a flavour macro the sources define for every build makes no test build" (Invoke-Settings $fx) "fail" @("src/wdm/drv/sources line 2 names XHCI_FLAVOUR_QEMU outside the qemu flavour's branch")
$fx = New-QemuFixture "settings-qemu-marker-defined" ($qemuRead + @("#define XHCI_FLAVOUR_QEMU 1"))
Test-Case "a flavour macro a source defines makes no test build" (Invoke-Settings $fx) "fail" `
    @("scripts/settings/exemptions.allow line 1: a C source or header defines a QEMU flavour macro", "so code under it is not the qemu flavour's alone")

# The programs' two allowances (scripts\README.md, "The settings check"):
# scripts\settings\not-arrived.allow and scripts\settings\data-names.allow.
function New-ProgramFixture {
    # A driver in src/wdm/drv whose INF writes RdcUsbDeviceIsolation, and a
    # program in src/tree (listed in programs.list) with one source file.
    param([string]$Name, [string[]]$Tool, [string[]]$Driver = @("#define RDCU_VALUE_ISOLATION L`"RdcUsbDeviceIsolation`""))
    $fx = New-SettingsFixture $Name $Driver $goodInf -Documented
    Write-Text (Join-Path $fx "src/tree/tool.c") $Tool
    Write-Text (Join-Path $fx "scripts/settings/programs.list") @("src/tree | a program (fixture)")
    return $fx
}
$naRel = "scripts/settings/not-arrived.allow"
$dnRel = "scripts/settings/data-names.allow"
$cmRead = @("void t(HKEY k) { RegQueryValueExA(k, `"RdcUsbCmFuture`", 0, 0, 0, 0); }")
$fx = New-ProgramFixture "settings-na" $cmRead
Test-Case "a program's name of a part not arrived, not listed, fails" (Invoke-Settings $fx) "fail" @("RdcUsbCmFuture, named at src/tree/tool.c line 1 by a user-mode program")
Write-Text (Join-Path $fx $naRel) @("# fixture", "RdcUsbCmFuture | connection manager | not arrived (fixture)")
Test-Case "listed as a part not arrived, it passes, and the count is printed" (Invoke-Settings $fx) "pass" `
    @("settings: 1 names of parts not arrived, listed in scripts/settings/not-arrived.allow; 0 sites whose value names are data") @("RdcUsbCmFuture, named at")
Write-Text (Join-Path $fx $naRel) @("RdcUsbCmFuture | connection manager | not arrived (fixture)", "RdcUsbCmGone | connection manager | no longer named (fixture)")
Test-Case "a not-arrived row whose name no program names is stale" (Invoke-Settings $fx) "fail" `
    @("$naRel line 2: RdcUsbCmGone is read nowhere in the user-mode programs' source") @("RdcUsbCmFuture, named at")
Write-Text (Join-Path $fx $naRel) @("RdcUsbCmFuture | the stack | fixture")
Test-Case "a not-arrived row naming no part of the list is refused" (Invoke-Settings $fx) "fail" @("$naRel line 1: the part 'the stack' is none of")
$fx = New-ProgramFixture "settings-na-arrived" @("void t(HKEY k) { RegQueryValueExA(k, `"RdcUsbDeviceIsolation`", 0, 0, 0, 0); }")
Write-Text (Join-Path $fx $naRel) @("RdcUsbDeviceIsolation | connection manager | not arrived (fixture)")
Test-Case "a not-arrived row whose name a driver's INF now writes is stale" (Invoke-Settings $fx) "fail" `
    @("$naRel line 1: RdcUsbDeviceIsolation, named at src/tree/tool.c line 1, is written by a driver's installation file in the tree: its part has arrived")
Write-Text (Join-Path $fx $naRel) @("# fixture")
Test-Case "without the row, the same program passes" (Invoke-Settings $fx) "pass" @("settings check: 1 settings")
$fx = New-ProgramFixture "settings-na-driver" $cmRead @("#define RDCU_VALUE_ISOLATION L`"RdcUsbDeviceIsolation`"", "#define RDCU_VALUE_FUTURE L`"RdcUsbCmFuture`"")
Write-Text (Join-Path $fx $naRel) @("RdcUsbCmFuture | connection manager | not arrived (fixture)")
Test-Case "a not-arrived row never excuses a driver folder's read" (Invoke-Settings $fx) "fail" `
    @("RdcUsbCmFuture, read at src/wdm/drv/planted.c line 2, is written by no installation file of its driver") @("RdcUsbCmFuture, named at")
$fx = New-ProgramFixture "settings-na-include" $cmRead
Write-Text (Join-Path $fx "src/include/cm.h") @("#define RDCU_CM_ASK L`"RdcUsbCmAsk`"")
Write-Text (Join-Path $fx $naRel) @("RdcUsbCmFuture | connection manager | not arrived (fixture)")
Test-Case "a name of a part not arrived in src/include, not listed, belongs to no driver" (Invoke-Settings $fx) "fail" @("RdcUsbCmAsk, read at src/include/cm.h line 1, belongs to no driver")
Write-Text (Join-Path $fx $naRel) @("RdcUsbCmFuture | connection manager | not arrived (fixture)", "RdcUsbCmAsk | connection manager | the exchange's header (fixture)")
Test-Case "listed, the name in src/include outside every driver passes" (Invoke-Settings $fx) "pass" @("settings: 2 names of parts not arrived")
$markRead = @("void t(HKEY k, int d) { RegQueryValueExA(k, d ? `"RdcUsbDeviceIsolation`" : `"LogBytes`", 0, 0, 0, 0); }")
$fx = New-ProgramFixture "settings-na-mark" $markRead
Test-Case "a program's name without the prefix, read with a setting, fails" (Invoke-Settings $fx) "fail" @("src/tree/tool.c line 1: the registry value `"LogBytes`" is read under a name without the prefix")
Write-Text (Join-Path $fx $naRel) @("LogBytes | mark service | renamed when the mark service arrives (fixture)")
Test-Case "listed as the mark service's, awaiting its rename, it passes" (Invoke-Settings $fx) "pass" @("settings: 1 names of parts not arrived")
Write-Text (Join-Path $fx $naRel) @("LogBytes | UAS | fixture")
Test-Case "a name without the prefix listed for another part than the mark service is refused" (Invoke-Settings $fx) "fail" @("$naRel line 1: 'LogBytes' is not a setting name")
$fx = New-ProgramFixture "settings-na-mark-driver" $cmRead @("VOID r(HKEY k, int d) { RegQueryValueExW(k, d ? L`"RdcUsbDeviceIsolation`" : L`"LogBytes`", 0, 0, 0, 0); }")
Write-Text (Join-Path $fx $naRel) @("RdcUsbCmFuture | connection manager | not arrived (fixture)", "LogBytes | mark service | fixture")
Test-Case "a mark-service row never excuses a driver folder's read without the prefix" (Invoke-Settings $fx) "fail" `
    @("src/wdm/drv/planted.c line 1: the registry value `"LogBytes`" is read under a name without the prefix", "$naRel line 2: LogBytes is read nowhere")
$dataRead = @("void t(HKEY k) {", "    char b[9];", "    RegQueryValueExA(k, b, 0, 0, 0, 0);", "}")
$fx = New-ProgramFixture "settings-dn" $dataRead
Test-Case "a program's value name the check cannot read, not listed, fails" (Invoke-Settings $fx) "fail" @("src/tree/tool.c line 3 (in t): the value name passed to RegQueryValueExA is not one the check can read")
Write-Text (Join-Path $fx $dnRel) @("# fixture", "src/tree/tool.c | t | device id | a device's id (fixture)")
Test-Case "listed as a data name, the site passes, and the count is printed" (Invoke-Settings $fx) "pass" @("0 names of parts not arrived, listed in $naRel; 1 sites whose value names are data, listed in $dnRel")
Write-Text (Join-Path $fx $dnRel) @("src/tree/tool.c | t | device id | fixture", "src/tree/tool.c | u | device id | no such function (fixture)")
Test-Case "a data-name row that matches no site is stale" (Invoke-Settings $fx) "fail" @("$dnRel line 2: src/tree/tool.c has no function u with a value name the check cannot read")
Write-Text (Join-Path $fx $dnRel) @("src/tree/tool.c | t | a setting | fixture")
Test-Case "a data-name row of a kind not in the list is refused" (Invoke-Settings $fx) "fail" @("$dnRel line 1: the kind 'a setting' is none of")
Write-Text (Join-Path $fx "src/tree/tool.c") @("void t(HKEY k) {", "    char b[9];", "    RegQueryValueExA(k, b, 0, 0, 0, 0);", "    RegQueryValueExA(k, b + 1, 0, 0, 0, 0);", "}")
Write-Text (Join-Path $fx $dnRel) @("src/tree/tool.c | t | device id | fixture")
Test-Case "a second site in a listed function needs a row of its own" (Invoke-Settings $fx) "fail" `
    @("$dnRel`: src/tree/tool.c, t: 1 row(s) (line 1) for 2 site(s)", "src/tree/tool.c line 4 (in t): the value name passed to RegQueryValueExA is not one the check can read")
Write-Text (Join-Path $fx $dnRel) @("src/tree/tool.c | t | device id | fixture", "src/tree/tool.c | t | device id | the same, one past (fixture)")
Test-Case "with a row for each site, the function passes" (Invoke-Settings $fx) "pass" @("2 sites whose value names are data")
$fx = New-ProgramFixture "settings-dn-driver" @("void t(HKEY k) { RegQueryValueExA(k, `"RdcUsbDeviceIsolation`", 0, 0, 0, 0); }") `
    @("#define RDCU_VALUE_ISOLATION L`"RdcUsbDeviceIsolation`"", "VOID r(HKEY k) { WCHAR b[9]; RegQueryValueExW(k, b, 0, 0, 0, 0); }")
Write-Text (Join-Path $fx $dnRel) @("src/wdm/drv/planted.c | r | device id | a driver's (fixture)")
Test-Case "a data-name row never excuses a driver folder's site" (Invoke-Settings $fx) "fail" `
    @("$dnRel line 1: src/wdm/drv/planted.c is no user-mode program's source", "src/wdm/drv/planted.c line 2 (in r): the value name passed to RegQueryValueExW is not one the check can read")
# A value one program writes and another reads (roadmap question 706).
$fx = New-ProgramFixture "settings-program-pair" @("void t(HKEY k) { DWORD v = 1; RegSetValueExA(k, `"RdcUsbPairSet`", 0, 4, (BYTE *)&v, 4); }")
Write-Text (Join-Path $fx "src/wdm/svc/svc.c") @("void s(HKEY k) { RegQueryValueExA(k, `"RdcUsbPairSet`", 0, 0, 0, 0); }")
Write-Text (Join-Path $fx "scripts/settings/programs.list") @("src/tree | a program (fixture)", "src/wdm/svc | a service (fixture)")
Write-Text (Join-Path $fx "docs/using/settings.md") ($doc + @("``RdcUsbPairSet``: set by one program for another."))
Test-Case "a value one program writes and another, in another folder, reads passes" (Invoke-Settings $fx) "pass" @("settings check:")
Write-Text (Join-Path $fx "src/wdm/svc/svc.c") @("void s(HKEY k) { RegQueryValueExA(k, `"RdcUsbOther`", 0, 0, 0, 0); }")
Write-Text (Join-Path $fx "docs/using/settings.md") ($doc + @("``RdcUsbPairSet``, ``RdcUsbOther``: fixture."))
Test-Case "written and read nowhere fails, and read and written nowhere fails" (Invoke-Settings $fx) "fail" `
    @("RdcUsbPairSet, named at src/tree/tool.c line 1 by a user-mode program", "neither a driver in the tree nor another program reads it", "RdcUsbOther, named at src/wdm/svc/svc.c line 1", "and no program writes it")
Write-Text (Join-Path $fx "src/tree/tool.c") @("void t(HKEY k) { DWORD v = 1; RegSetValueExA(k, `"RdcUsbPairSet`", 0, 4, (BYTE *)&v, 4); RegQueryValueExA(k, `"RdcUsbPairSet`", 0, 0, 0, 0); }")
Test-Case "a program that writes and reads its own value alone fails" (Invoke-Settings $fx) "fail" @("neither a driver in the tree nor another program reads it")
Write-Text (Join-Path $fx "src/tree/tool.c") @("void t(HKEY k) { DWORD v = 1; RegSetValueExA(k, `"RdcUsbPairSet`", 0, 4, (BYTE *)&v, 4); }")
Write-Text (Join-Path $fx "src/wdm/svc/svc.c") @("void s(HKEY k) { DWORD v = 2; RegSetValueExA(k, `"RdcUsbPairSet`", 0, 4, (BYTE *)&v, 4); }")
Test-Case "two programs that each write the value and neither reads it fail" (Invoke-Settings $fx) "fail" @("neither a driver in the tree nor another program reads it")
$fx = New-ProgramFixture "settings-program-self-written" @("void t(HKEY k) { RegQueryValueExA(k, `"RdcUsbSelfRec`", 0, 0, 0, 0); }") `
    @("#define RDCU_VALUE_ISOLATION L`"RdcUsbDeviceIsolation`"", "VOID r(HKEY k) { RegSetValueExW(k, L`"RdcUsbSelfRec`", 0, 4, 0, 4); RegQueryValueExW(k, L`"RdcUsbSelfRec`", 0, 0, 0, 0); }")
Write-Text (Join-Path $fx "docs/using/settings.md") ($doc + @("``RdcUsbSelfRec``: the driver's own record."))
Test-Case "a program's name a driver writes itself, without its self-written row, fails" (Invoke-Settings $fx) "fail" @("RdcUsbSelfRec, named at src/tree/tool.c line 1 by a user-mode program")
$allow = Join-Path $fx "scripts/settings/exemptions.allow"
Write-Text $allow (@([System.IO.File]::ReadAllLines($allow)) + @("self-written | src/wdm/drv | RdcUsbSelfRec | driver | src/wdm/drv/planted.c | docs/using/settings.md | the driver's record (fixture)"))
Test-Case "with the driver's self-written row, the program reading the record passes" (Invoke-Settings $fx) "pass" @("settings check: 2 settings")

}
# ---- the packaging's INF reading (scripts\make-packages.ps1, make-f6-floppy.ps1) ----

}

# A fixture with the two packaging scripts, stand-ins for src\wdm's build
# output and its two txtsetup.oem files, and a class checkout of its own: a
# git repository holding the seven INF names the table takes, its head pinned
# by the fixture's src\wdm\class.commit. $X64Inf is the amd64 rdcuxhci.inf.

# The repository's version header with the version written down to 0.1.9.0. From 0.2.0.0
# a package needs the serial set, which a packaging fixture carries no inventory for.
function Write-PreSerialVersionHeader([string]$Fixture) {
    $header = "src\include\rdcu_version.h"
    Write-Text (Join-Path $Fixture $header) @(Get-Content -LiteralPath (Join-Path $repo $header) | ForEach-Object {
        $_ -replace '^(#define RDCU_VERSION_MAJOR) \d+$', '$1 0' -replace '^(#define RDCU_VERSION_MINOR) \d+$', '$1 1' `
           -replace '^(#define RDCU_VERSION_PATCH) \d+$', '$1 9' -replace '^(#define RDCU_VERSION_BUILD) \d+$', '$1 0' })
    . (Join-Path $repo "scripts\driverver.ps1")
    $written = Get-WindowsVersion $Fixture
    if ($written -ne "0.1.9.0") { throw "fixture version header reads $written, not 0.1.9.0" }
}

# The silent install's list, which Setup's programs and the USB Tree carry (Test-SilentList, make-packages.ps1).
$silentLines = [IO.File]::ReadAllText((Join-Path $repo "src\installer\rdcusil.reg")) -split "`r`n"

function New-PkgFixture {
    param([string]$Name, [string[]]$X64Inf)
    $fx = New-Fixture $Name
    Write-Text (Join-Path $fx "src\installer\rdcusil.reg") $silentLines[0..($silentLines.Count - 2)]
    foreach ($f in @("make-packages.ps1", "make-f6-floppy.ps1", "driverver.ps1", "release-scope-deny.txt", "release-scope-deny-noboot.txt", "check-98me.ps1",
                     "repack-release.py", "verify-downloads.py")) {
        Copy-Item -LiteralPath (Join-Path $repo "scripts\$f") -Destination (Join-Path $fx "scripts\$f")
    }
    Write-Text (Join-Path $fx "src/include/rdcu_version.h") @(
        "#define RDCU_VERSION_MAJOR 0", "#define RDCU_VERSION_MINOR 1",
        "#define RDCU_VERSION_PATCH 0", "#define RDCU_VERSION_BUILD 0")
    Write-Text (Join-Path $fx "src\installer\rdcu_inst_parts.c") @("#define INST_CARRIES_UAS 0")
    # The driver disk piece's build (scripts\build-ntboot.ps1) is a stand-in that writes the three files it makes.
    Write-Text (Join-Path $fx "scripts\build-ntboot.ps1") @("param([string]`$Winwdm, [string]`$Out, [string]`$Root, [string]`$Msvc, [string]`$Ddk)",
        "[void](New-Item -ItemType Directory -Force -Path `$Out)",
        "foreach (`$n in @('rdcuboot.sys', 'txtsetup.oem', 'rdcuboot.tag')) { Set-Content -LiteralPath (Join-Path `$Out `$n) -Value ('fixture ' + `$n) }")
    $x86 = Join-Path $fx "out\wdm\x86\release"
    $x64 = Join-Path $fx "out\wdm\amd64\release"
    $hostInf = [IO.File]::ReadAllText((Join-Path $repo 'src/wdm/rdcuxhci.inf'))
    $hostInf = $hostInf.Replace('@DRIVERVER_DATE@', '01/02/2026').Replace('@RDCU_WINDOWS_VERSION@', '0.1.0.0')
    Write-Text (Join-Path $x86 "rdcuxhci.inf") ($hostInf.TrimEnd("`r", "`n") -split '\r\n')
    # The older systems' INFs (95\ and nt3-4\), with the build's placeholder, and
    # the list that holds their images' imports to rdc-winwdm's answers.
    Write-Text (Join-Path $fx "src\wdm\rdcuxhcw.inf") @("[Version]", "DriverVer=@DRIVERVER_DATE@,0.1.0.0", "[SourceDisksFiles]", "rdcuxhci.sys=1", "rdcupg.dll=1")
    Write-Text (Join-Path $fx "src\wdm\ehci\rdcuehcw.inf") @("[Version]", "DriverVer=@DRIVERVER_DATE@,0.1.0.0", "[SourceDisksFiles]", "rdcuehci.sys=1", "rdcupg.dll=1")
    Write-Text (Join-Path $fx "src\wdm\cm\rdcucmw.inf") @("[Version]", "DriverVer=@DRIVERVER_DATE@,0.1.0.0", "[SourceDisksFiles]", "rdcucm.sys=1")
    Write-Text (Join-Path $fx "scripts\imports\systems-winwdm.list") @("# fixture", "rdcuxhci.sys-x86.allow  NT 4.0 SP1", "rdcuehci.sys-x86.allow  NT 4.0 SP1",
        "rdcucm.sys-x86.allow  NT 4.0 SP1", "rdcuusbd.sys-x86.allow  NT 4.0 SP1", "rdcumsc.sys-x86.allow  NT 4.0 SP1")
    Write-Text (Join-Path $x86 "rdcuxhci.sys") @("x86 image")
    Write-Text (Join-Path $x86 "rdcuhlpr.sys") @("x86 helper")
    $eh = Join-Path $fx "out\ehci\x86\release"
    Write-Text (Join-Path $eh "rdcuehci.inf") $ehciInf
    Write-Text (Join-Path $eh "rdcuehci.sys") @("x86 ehci image")
    Write-Text (Join-Path $fx "out\pages\win16\rdcupg.dll") @("Win16 property-page provider")
    $tu = Join-Path $fx "out\class\uac1"
    Write-Text (Join-Path $tu "rdcuuac1.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", 'Signature="$Chicago$"', "[SourceDisksFiles]", "rdcuuac1.sys=1")
    Write-Text (Join-Path $tu "rdcuuac1.sys") @("x86 uac1 image")
    Write-Text (Join-Path $tu "README.TXT") @("fixture")
    # The storage and UAS front ends and their bridges (design record 0072,
    # section 2.2), which scripts\build-class.ps1 makes: each INF names the
    # image or port driver beside it, as the real INFs do.
    $msc = Join-Path $fx "out\class\msc"
    Write-Text (Join-Path $msc "rdcumsc.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", "[SourceDisksFiles]", "rdcumsc.sys=1")
    Write-Text (Join-Path $msc "rdcumsc.sys") @("x86 storage image")
    Write-Text (Join-Path $msc "rdcumsio.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", "[SourceDisksFiles]", "rdcumsio.pdr=1")
    # The older systems' storage INF beside them, as build-class.ps1 makes it
    # (design record 0071): the storage set goes to 95\ and nt3-4\ whole.
    Write-Text (Join-Path $msc "rdcumscw.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", "[SourceDisksFiles]", "rdcumsc.sys=1")
    Write-Text (Join-Path $msc "rdcumsiw.inf") @("[Version]")
    Write-Text (Join-Path $msc "rdcumsio.pdr") @("x86 storage bridge")
    $uas = Join-Path $fx "out\basic\uas"
    Write-Text (Join-Path $uas "rdcuas.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", 'Signature="$Chicago$"', "CatalogFile.NTamd64=rdcuas.cat", "[SourceDisksFiles]", "rdcuas.sys=1")
    Write-Text (Join-Path $uas "rdcuas.sys") @("x86 uas image")
    Write-Text (Join-Path $uas "rdcuasio.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", 'Signature="$Chicago$"', "[SourceDisksFiles]", "rdcuasio.pdr=1")
    Write-Text (Join-Path $uas "rdcuasio.pdr") @("x86 uas bridge")
    Write-Text (Join-Path (Join-Path $uas "amd64") "rdcuas.sys") @("amd64 uas image")
    Write-Text (Join-Path $x64 "rdcuxhci.inf") $X64Inf
    Write-Text (Join-Path $x64 "rdcuxhci.sys") @("amd64 image")
    foreach ($name in @("txtsetup.oem", "txtsetup-amd64.oem")) {
        Copy-Item -LiteralPath (Join-Path $repo "src/wdm/$name") -Destination (Join-Path $fx "src/wdm/$name")
    }
    $cls = "$fx-class"
    foreach ($n in @("rdcuflp9", "rdcuflpm", "rdcuprnm", "rdcuptpm", "rdcuflpn", "rdcucdc", "rdcurnds")) {
        $signature = if ($n -in @("rdcuflp9", "rdcuflpm", "rdcuprnm", "rdcuptpm")) { 'Signature="$Chicago$"' } else { 'Signature="$Windows NT$"' }
        Write-Text (Join-Path $cls "src\class\inf\$n.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", $signature)
    }
    Write-Text (Join-Path $cls "src\manufacturer\inf\rdcurtsm.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", 'Signature="$CHICAGO$"')
    Write-Text (Join-Path $cls "src\manufacturer\inf\rdcucdcm.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", "Signature=`"`$Windows NT`$`"")
    [void](Invoke-FixtureGit $cls @("init", "-q"))
    [void](Invoke-FixtureGit $cls @("add", "-A"))
    [void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-q", "-m", "fixture"))
    $head = (Invoke-FixtureGit $cls @("rev-parse", "HEAD")).Trim()
    Write-Text (Join-Path $fx "src\wdm\class.commit") @("# fixture", $head)
    return $fx
}

function Add-PkgTree([string]$Fixture) {
    Write-Text (Join-Path $Fixture "src\tree\rdcutree.c") @("fixture")
    Write-Text (Join-Path $Fixture "src\tree\README.TXT") @("Tree readme")
    Write-Text (Join-Path $Fixture "out\tree\x86\RDCUTR32.EXE") (@("x86 Tree") + $silentLines)
    # The early-NT image, which the full scope alone stages (make-packages.ps1).
    Write-Text (Join-Path $Fixture "out\tree\x86\RDCUTR31.EXE") @("early-NT Tree")
    Write-Text (Join-Path $Fixture "out\tree\amd64\RDCUTR64.EXE") (@("amd64 Tree") + $silentLines)
}

function Invoke-Packages {
    param([string]$Fixture)
    return Invoke-Script $Fixture "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$Fixture-class")
}

function Write-TreeSums {
    # A download's SHA256.TXT made anew for a tampered fixture tree, in
    # make-packages.ps1's form: one "<sha256, lower>  <path with />" line per
    # other file, in ordinal order of the path, CRLF.
    param([string]$Dir)
    $full = (Resolve-Path -LiteralPath $Dir).Path.TrimEnd('\')
    $lineByRel = @{}
    $rels = New-Object System.Collections.Generic.List[string]
    foreach ($f in @(Get-ChildItem -LiteralPath $Dir -Recurse -File -Force)) {
        $rel = $f.FullName.Substring($full.Length + 1).Replace('\', '/')
        if ($rel -ieq "SHA256.TXT") { continue }
        $lineByRel[$rel] = ("{0}  {1}" -f (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant(), $rel)
        $rels.Add($rel)
    }
    $arr = [string[]]$rels.ToArray()
    [System.Array]::Sort($arr, [System.StringComparer]::Ordinal)
    $lines = foreach ($rel in $arr) { $lineByRel[$rel] }
    [System.IO.File]::WriteAllText((Join-Path $Dir "SHA256.TXT"), (($lines -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
}

$infHead = @("[Version]", "Signature=`"`$Windows NT`$`"", "CatalogFile=rdcuxhci.cat", "[SourceDisksNames.amd64]", "1 = `"disk`",,,")
if (Select-CheckGroup 13) {
$brokenEhci = New-PkgFixture "pkg-ehci-bad" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
Write-Text (Join-Path $brokenEhci "out\ehci\x86\release\rdcuehci.inf") ($ehciInf -replace '^usbd\.sys,,,16$', 'usbd.sys,,,0')
Test-Case "a staged EHCI INF that can overwrite usbd.sys stops the packaging" (Invoke-Packages $brokenEhci) "fail" `
    @("98-me\rdcuehci.inf failed its copy or model checks", "nt-x86\rdcuehci.inf failed its copy or model checks", "COPYFLG_NO_OVERWRITE")

$fx = New-PkgFixture "pkg-clean" ($infHead + @("[SourceDisksFiles.amd64] ; the amd64 files", "rdcuxhci.sys = 1"))
$guestPackage = Join-Path $repo "tests\guests\rdcu-nt\make-package.ps1"
$guestOut = Join-Path $runDir "xhci-guest-package"
foreach ($arch in @("x86", "amd64")) {
    $pending = Join-Path $fx "out\wdm\$arch\release\rdcuxhci.pending"
    Write-Text $pending @("rebuild pending")
    # Case count: 2
    Test-Case "packaging refuses a blocked $arch xHCI flavour with a published image still present" (Invoke-Packages $fx) "fail" `
        @("$arch release: xHCI output has a pending rebuild", "rebuild before packaging")
    # Case count: 2
    Test-Fact "packaging leaves no package for a blocked $arch xHCI flavour" `
        (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release")))
    $errorText = ""
    try {
        & $guestPackage -Build (Join-Path $fx "out\wdm") -Flavour release -Out $guestOut -Wdk (Join-Path $runDir "missing-kit")
    } catch {
        $errorText = $_.Exception.Message
    }
    # Case count: 2
    Test-Fact "guest packaging refuses a blocked $arch xHCI flavour before setup" `
        ($errorText.StartsWith("$arch release: xHCI output has a pending rebuild") -and
         -not (Test-Path -LiteralPath $guestOut))
    Remove-Item -LiteralPath $pending
}
# A locked stale image survives on disk, but the marker makes it unusable.
Import-Module (Join-Path $repo "scripts\common.psm1") -Force
$markSource = Join-Path $fx "src\wdm\mark\rdcumark.c"
Write-Text $markSource @("/* mark service fixture */")
foreach ($component in @(
    @{ Name = "rdcuehci"; Dir = "out\ehci\x86\release"; Image = "rdcuehci.sys" },
    @{ Name = "rdcumark"; Dir = "out\wdm\mark\x86"; Image = "RDCUMARK.EXE" },
    @{ Name = "rdcumark"; Dir = "out\wdm\mark\amd64"; Image = "RDCUMK64.EXE" },
    @{ Name = "rdcuusbd"; Dir = "out\usbd\x86"; Image = "rdcuusbd.sys" }
)) {
    $dest = Join-Path $fx $component.Dir
    $image = Join-Path $dest $component.Image
    $marker = Join-Path $dest "$($component.Name).pending"
    $hadImage = Test-Path -LiteralPath $image
    if ($hadImage) { $oldImage = [IO.File]::ReadAllBytes($image) }
    Write-Text $image @("stale image")
    $handle = [IO.File]::Open($image, "Open", "Read", "Read")
    try {
        $messages = @(Start-BuildOutput $dest $component.Name @($component.Image) 6>&1)
        # Case count: 4
        Test-Fact "$($component.Image) cannot be removed after three attempts and stays marked" `
            ($messages[-1] -eq $false -and ($messages -join [char]10) -match "after 3 attempts" -and
             (Test-Path -LiteralPath $marker -PathType Leaf) -and (Test-Path -LiteralPath $image -PathType Leaf))
        # Case count: 4
        Test-Case "packaging refuses the locked $($component.Image) output" (Invoke-Packages $fx) "fail" `
            @("output has a pending rebuild", "$($component.Name).pending")
        # Case count: 4
        Test-Fact "packaging creates no package for a locked $($component.Image)" `
            (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release")))
    } finally {
        $handle.Dispose()
    }
    # Case count: 4
    Test-Fact "$($component.Image) is removed on retry with its marker still present" `
        ((Start-BuildOutput $dest $component.Name @($component.Image)) -and
         (-not (Test-Path -LiteralPath $image)) -and (Test-Path -LiteralPath $marker))
    Write-Text $image @("fresh image")
    # Case count: 4
    Test-Fact "$($component.Image) clears its marker after publication" `
        ((Complete-BuildOutput $dest $component.Name) -and (-not (Test-Path -LiteralPath $marker)))
    if ($hadImage) { [IO.File]::WriteAllBytes($image, $oldImage) }
    else { Remove-Item -LiteralPath $image }
}
Remove-Item -LiteralPath $markSource

# A file an earlier run left in the base download is not this run's.
Write-Text (Join-Path $fx "out\dl\base\release\stale.txt") @("stale")
Test-Case "the packages are made from a clean fixture, the seven class INFs and the manufacturer INF among them" (Invoke-Packages $fx) "pass" `
    @("USBDRV\network\nt-x64\rdcurnds.inf", "USBDRV\floppy\98-me\rdcuflp9.inf", "with 9 file(s) of rdc-usb-function-drivers", "USBDRV\test\uac1\98-me\rdcuuac1.sys",
      "USBDRV\cdc\nt-x86\rdcucdcm.inf", "src/manufacturer/inf/rdcucdcm.inf, manufacturer set",
      "USBDRV\storage\98-me\rdcurtsm.inf", "src/manufacturer/inf/rdcurtsm.inf, manufacturer set")
$basicPackage = Join-Path $fx "out\pkg\release"
Test-Fact "full package ships the first edition xHCI INF without usbui.dll" `
    ([IO.File]::ReadAllText((Join-Path $basicPackage '98-me/fe/rdcuxhci.inf')) -notmatch 'usbui\.dll')
Test-Fact "the NT floppy INF stays in both flat Basic folders" (
    (Test-Path -LiteralPath (Join-Path $basicPackage "nt-x86\rdcuflpn.inf") -PathType Leaf) -and
    (Test-Path -LiteralPath (Join-Path $basicPackage "nt-x64\rdcuflpn.inf") -PathType Leaf) -and
    -not (Test-Path -LiteralPath (Join-Path $basicPackage "USBDRV\floppy\nt-x86")) -and
    -not (Test-Path -LiteralPath (Join-Path $basicPackage "USBDRV\floppy\nt-x64")))
Test-Fact "the manufacturer INF is in nt-x86 alone" `
    ((Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\USBDRV\cdc\nt-x86\rdcucdcm.inf") -PathType Leaf) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\USBDRV\cdc\nt-x64\rdcucdcm.inf")) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\USBDRV\cdc\98-me\rdcucdcm.inf")))
Test-Case "the storage files are carried when the installer omits UAS" (Invoke-Packages $fx) "pass" `
    @("98-me\rdcumsc.sys", "98-me\rdcumsc.inf", "98-me\rdcumsio.pdr", "98-me\rdcumsio.inf")
$releasePackage = Join-Path $fx "out\pkg\release"
Test-Fact "built UAS files are absent from a package whose installer omits UAS" `
    ((Test-Path -LiteralPath (Join-Path $fx "out\basic\uas\rdcuas.sys") -PathType Leaf) -and
     @(Get-ChildItem -LiteralPath $releasePackage -Recurse -File -Filter "rdcuas*").Count -eq 0)
}
if (Select-CheckGroup 14) {
# A second family would write the same case-insensitive local name.
$collision = New-PkgFixture "pkg-9x-offer-collision" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
$coreRel = "src/installer/rdcu_inst_core.c"
$coreSource = [IO.File]::ReadAllText((Join-Path $repo $coreRel))
$changedSource = $coreSource.Replace('USBDRV\\test\\uac1\\98-me\\rdcuuac1.sys',
                                    'USBDRV\\test\\uac1\\98-me\\RDCUMIDI.SYS')
Test-Fact "the package collision fixture changes a real 9x offer path" ($changedSource -cne $coreSource)
$missingTableSource = $coreSource -creplace 'INST_PKG_FILE\s+instPkgFiles', 'INST_PKG_FILE missingPkgFiles'
Test-Fact "the missing table fixture renames the package table" ($missingTableSource -cne $coreSource)
$savedCollisionDate = $env:RDCU_DRIVERVER_DATE
try {
    $env:RDCU_DRIVERVER_DATE = "11/29/2026"
    $collisionArgs = @("-Release", "-DownloadsOnly", "-Flavour", "release", "-ReleaseScope", "98-up")
    Write-Text (Join-Path $collision $coreRel) @($changedSource.TrimEnd())
    Test-Case "package refuses case-insensitive 9x offer name collision" `
        (Invoke-Script $collision "make-packages.ps1" $collisionArgs) "fail" `
        @("Shared 9x offer name collision", "rdcumidi.sys")
    Write-Text (Join-Path $collision $coreRel) @($missingTableSource.TrimEnd())
    Test-Case "package refuses a missing 9x offer table" `
        (Invoke-Script $collision "make-packages.ps1" $collisionArgs) "fail" `
        @("package table instPkgFiles not found")
} finally {
    $env:RDCU_DRIVERVER_DATE = $savedCollisionDate
}

$scopeFixture = New-PkgFixture "pkg-98-up" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
$scopeArgs = @("-Flavour", "release", "-ReleaseScope", "98-up")
$scopeArgs += @("-ClassDir", "$scopeFixture-class")
$scopeInfs = @(
    @{ Name = 'rdcuasio'; Input = 'out/basic/uas'; Tail = @('[SourceDisksFiles]', 'rdcuasio.pdr=1')
       Before = @('; Windows 98 first edition, Second Edition and ME: binds the child devnode') },
    @{ Name = 'rdcuflp9'; Input = 'src/class/inf'
       Before = @('; Windows 98 first edition and Second Edition (ME has rdcuflpm.inf): binds',
                  '; the USB mass storage driver of a storage pack on the system to USB floppy',
                  '; drives that speak UFI (class 08, subclass 04, protocol 00 or 01). The INF',
                  '; carries no file. It needs USBSTOR.SYS, USBNTMAP.SYS and USBMPHLP.PDR and',
                  '; the floppy child binding on the system; neither edition of Windows 98',
                  '; has them of its own, so a storage pack must have put them there. Where',
                  '; they are absent the device finds no driver file.') },
    @{ Name = 'rdcumsc'; Input = 'out/class/msc'; Tail = @('[SourceDisksFiles]', 'rdcumsc.sys=1')
       Before = @('; The systems are Windows 98 first edition and Second Edition, which have no',
                  '; mass storage driver of their own. ME carries one, and 2000 and later carry',
                  '; usbstor.sys, so the installer offers this file only where rdc-usb-windows''s',
                  '; task 11.21 finds no storage driver (record 0029, section 2). Windows 95 and',
                  '; NT 3.1 to 4.0 are installed by rdc-winwdm''s installer, with no INF of this',
                  '; repository; no NT and no 64-bit section here, the image being installed on',
                  '; x86 alone (scripts/build-msfe.ps1).')
       After = @('; Both editions of Windows 98 lack a built-in USB mass storage driver.',
                 '; Setup offers this INF when no storage driver is present (task 11.21',
                 '; and design record 0029, section 2). This INF installs the x86 driver',
                 '; (scripts/build-msfe.ps1).') },
    @{ Name = 'rdcumsio'; Input = 'out/class/msc'; Tail = @('[SourceDisksFiles]', 'rdcumsio.pdr=1')
       Before = @('; Windows 98 first edition, Second Edition and ME, and Windows 95 under',
                  '; rdc-winwdm''s WINWDM.386 (design record 0034, section 2.16): binds the child devnode')
       After = @('; Windows 98 first edition, Second Edition and ME (design record 0034, section 2.16): binds the child devnode') },
    @{ Name = 'rdcuprnm'; Input = 'src/class/inf'
       Before = @('; listed: 1284.4-only printers are out of scope. Windows 98 first edition',
                  '; and Second Edition have no usbprint.sys.') },
    @{ Name = 'rdcuptpm'; Input = 'src/class/inf'
       Before = @('; writes. Windows 98 first edition, 98 SE and 2000 have no PTP section in') },
    @{ Name = 'rdcurtsm'; Input = 'src/manufacturer/inf'
       Before = @('; [Models]; the installer offers this file on Windows 98 first edition, 98',
                  '; SE and ME only, by device name') },
    @{ Name = 'rdcuvdu'; Input = 'out/class/video'
       Before = @('; by this repository''s installer on Windows 98 first edition, 98 SE, ME,')
       Tail = @('LayoutFile=layout.inf,layout1.inf,layout2.inf', '[SourceDisksFiles]', 'rdcuvdu.sys=1',
                '[DestinationDirs]', 'Driver.CopyOS=10,System32\Drivers',
                '[Driver.CopyOS]', 'stream.sys,,,16', '[Driver.Copy]', 'rdcuvdu.sys',
                '[Driver]', 'CopyFiles=Driver.Copy,Driver.CopyOS', '[Driver.NT]', 'CopyFiles=Driver.Copy') }
)
$infNotices = @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture")
foreach ($case in $scopeInfs) {
    $dir = if ($case.Input.StartsWith('src/')) { "$scopeFixture-class" } else { $scopeFixture }
    $case.Path = Join-Path $dir "$($case.Input)/$($case.Name).inf"
    $case.Directives = @('[Version]', 'Signature="$Chicago$"') + $case['Tail']
    Write-Text $case.Path ($infNotices + $case.Before + $case.Directives)
}
$null = Invoke-FixtureGit "$scopeFixture-class" @("add", "-A")
$null = Invoke-FixtureGit "$scopeFixture-class" @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid",
    "commit", "-q", "-m", "Pin headers for scoped packaging")
Write-Text (Join-Path $scopeFixture "src/wdm/class.commit") @(
    (Invoke-FixtureGit "$scopeFixture-class" @("rev-parse", "HEAD")).Trim())
Write-Text (Join-Path $scopeFixture "src/installer/rdcu_inst_parts.c") @("#define INST_CARRIES_UAS 1")
Write-Text (Join-Path $scopeFixture "out/class/video/rdcuvdu.sys") @("x86 video image")
Test-Case "98-up refuses absent scoped installer outputs without -Release" `
    (Invoke-Script $scopeFixture "make-packages.ps1" $scopeArgs) "fail" `
    @("98-up requires the scoped installer set")
$scopeInstaller = Join-Path $scopeFixture "custom installer"
foreach ($image in @("x86\SETUP", "x86\RDCUINST", "x86\RDCUWIZ", "x86\RDCUSCR", "x86\RDCUFIN",
                     "amd64\RDCUIN64", "amd64\RDCUWZ64", "amd64\RDCUSC64", "amd64\RDCUFN64", "win16\RDCUDI")) {
    Write-Text (Join-Path $scopeInstaller "$image.EXE") (@("fixture $image", "This system is supported from release 2") + $silentLines)
}
Write-Text (Join-Path $scopeInstaller "x86/RDCUWZ31.EXE") @("early wizard fixture")
Add-PkgTree $scopeFixture
$scopeArgs += @("-ScopedInstallerOut", "custom installer")
foreach ($name in @("README.TXT", "INSTALL.BAT")) {
    Copy-Item -LiteralPath (Join-Path $repo "src\installer\$name") -Destination (Join-Path $scopeFixture "src\installer")
}
Test-Case "98-up builds native staging and omits hosted output from a full build" `
    (Invoke-Script $scopeFixture "make-packages.ps1" $scopeArgs) "pass" `
    @("98-me, nt-x86, nt-x64", "SHA256.TXT and zip checked", "tools\rdcutree\RDCUTR32.EXE",
      "tools\rdcutree\RDCUTR64.EXE", "tools\rdcutree\README.TXT") @("95, nt3-4, with")
function Test-F6Kit($Fixture, $Tree) {
    try {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $downloads = Join-Path $Fixture "out/dl"
        $zip = [IO.Compression.ZipFile]::OpenRead((Join-Path $downloads "rdcu-release.zip"))
        try {
            if ($zip.Entries.FullName -match '\.img$') { throw "the zip carries an image" }
        } finally { $zip.Dispose() }
        if (Get-ChildItem -LiteralPath $Tree -File -Recurse -Filter "*.img") { throw "the tree carries an image" }
        if (Get-Content -LiteralPath (Join-Path $Tree "SHA256.TXT") | Where-Object { $_ -match '\.img$' }) {
            throw "SHA256.TXT lists an image"
        }
        . (Join-Path $Fixture "scripts/driverver.ps1")
        $version = Get-WindowsVersion $Fixture
        foreach ($arch in @("x86", "x64")) {
            # From 0.2.1.0 the 64-bit image is named for XP alone (no 64-bit Windows 2000).
            $os = if ($arch -eq "x64" -and [version]$version -ge [version]"0.2.1.0") { "xp" } else { "2kxp" }
            $name = "rdc-usb-f6-$os-$arch-$version.img"
            $file = Join-Path $downloads "f6/release/$name"
            $hash = (Get-FileHash -LiteralPath $file -ErrorAction Stop).Hash.ToLowerInvariant()
            if ([IO.File]::ReadAllText("$file.sha256") -cne "$hash  $name`r`n") { throw "wrong $name.sha256" }
        }
        return @{ Code = 0; Output = "" }
    } catch { return @{ Code = 1; Output = "$_" } }
}

$scopeDownload = Join-Path $scopeFixture "out/dl/base/release"
Test-Case "98-up writes both F6 images beside the zip" `
    (Test-F6Kit $scopeFixture $scopeDownload) "pass"
foreach ($family in @("nt-x86", "nt-x64")) {
    $template = if ($family -eq "nt-x86") { "txtsetup.oem" } else { "txtsetup-amd64.oem" }
    $oem = Join-Path $scopeDownload "$family/txtsetup.oem"
    # Case count: 2
    Test-Fact "98-up carries the $family F6 description byte for byte" (
        (Test-Path -LiteralPath $oem -PathType Leaf) -and
        (Get-FileHash -LiteralPath $oem).Hash -eq
            (Get-FileHash -LiteralPath (Join-Path $scopeFixture "src/wdm/$template")).Hash)
}
Test-Fact "98-up omits the early wizard" (-not (Test-Path -LiteralPath (Join-Path $scopeDownload "tools/rdcuinst/RDCUWZ31.EXE")))
$sharedInf = [IO.File]::ReadAllText((Join-Path $scopeDownload '98-me/rdcuxhci.inf'))
$feDownload = [IO.File]::ReadAllText((Join-Path $scopeDownload '98-me/fe/rdcuxhci.inf'))
$sourceInf = Join-Path $scopeFixture 'out/wdm/x86/release/rdcuxhci.inf'
Test-Fact "98-up ships the original 98 SE and ME INF byte for byte" `
    ((Get-FileHash -LiteralPath $sourceInf).Hash -eq
     (Get-FileHash -LiteralPath (Join-Path $scopeDownload '98-me/rdcuxhci.inf')).Hash)
Test-Fact "98-up download ships the first edition xHCI INF without usbui.dll" `
    ($feDownload -notmatch 'usbui\.dll|Xhci\.CopyUI')
$expectedFe = $sharedInf -creplace '(?m)^(Xhci\.CopyUI=11|\[Xhci\.CopyUI\]|usbui\.dll,,,16|HKR,,EnumPropPages32,,"usbui\.dll,USB(Controller|Hub)PropPageProvider")\r\n', ''
$expectedFe = $expectedFe -creplace '(?m)^(CopyFiles=[^\r\n]+),Xhci\.CopyUI', '$1'
$expectedFe = $expectedFe -creplace '(?m)^; The OS supplies usbd\.sys[^\r\n]+\r\n; import its helper exports[^\r\n]+\r\n; through LayoutFile[^\r\n]+', `
    ("; The OS supplies usbd.sys through LayoutFile exactly as for the miniport.`r`n" +
     "; The class drivers above the HCD's device PDOs import its helper exports.`r`n; usbport.sys and usbhub.sys")
$expectedFe = $expectedFe -creplace '(?m)^; This section keeps usbui\.dll[^\r\n]+\r\n(?:; [^\r\n]+\r\n){2}; the undecorated models section, which the driver store leaves out when', `
    "; The NT 5.x path is the undecorated models section, which the driver`r`n; store leaves out when"
Test-Fact "the first edition INF differs only at the usbui.dll edits" `
    ([string]::Equals($feDownload, $expectedFe, [StringComparison]::Ordinal))
$oemStage = Join-Path $scopeFixture "out/pkg/release/nt-x86/txtsetup.oem"
$oemBytes = [IO.File]::ReadAllBytes($oemStage)
try {
    [IO.File]::AppendAllText($oemStage, "# changed" + [Environment]::NewLine, [Text.Encoding]::ASCII)
    Test-Case "98-up rejects a staged F6 description that differs from its template" `
        (Invoke-Script $scopeFixture "make-packages.ps1" ($scopeArgs + @("-CheckDownloads"))) "fail" `
        @("nt-x86\txtsetup.oem differs from the package's")
} finally { [IO.File]::WriteAllBytes($oemStage, $oemBytes) }
$feStage = Join-Path $scopeFixture 'out/pkg/release/98-me/fe/rdcuxhci.inf'
$feBytes = [IO.File]::ReadAllBytes($feStage)
try {
    [IO.File]::WriteAllText($feStage, ($feDownload + "; usbui.dll`r`n"), [Text.Encoding]::ASCII)
    Test-Case "98-up rejects a modified first edition INF in staging" `
        (Invoke-Script $scopeFixture "make-packages.ps1" ($scopeArgs + @("-CheckDownloads"))) "fail" `
        @("98-me/fe/rdcuxhci.inf: differs from the expected first edition INF")
} finally { [IO.File]::WriteAllBytes($feStage, $feBytes) }
# Rebuild SHA256.TXT after removing the variant so the ZIP and manifest
# agree. Exercise the standalone verifier with each release scope.
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$historicalGuide = "releases/0.1.5.0/INTEGRATE.TXT"
$guideBytes = [IO.File]::ReadAllBytes((Join-Path $repo $historicalGuide))
Write-Binary (Join-Path $scopeFixture $historicalGuide) $guideBytes
foreach ($scope in @("98-up", "full")) {
    $verifyInput = Join-Path $runDir "verify-fe-$scope"
    $verifyTree = Join-Path $verifyInput "payload"
    [void](New-Item -ItemType Directory -Path $verifyInput)
    Copy-Item -LiteralPath $scopeDownload -Destination $verifyTree -Recurse -Force
    Remove-Item -LiteralPath (Join-Path $verifyTree "nt-x86/txtsetup.oem"), (Join-Path $verifyTree "nt-x64/txtsetup.oem")
    foreach ($name in @("readme.txt", "license", "license-docs.md")) {
        Write-Text (Join-Path $verifyTree $name) @("fixture")
    }
    Write-Binary (Join-Path $verifyTree "integrate.txt") $guideBytes
    if ($scope -eq "full") {
        Write-Text (Join-Path $verifyTree "boot/readme.txt") @("fixture")
        # A full download carries Windows 95 and NT 3.1 to 4.0 (the
        # verifier's OLDER_BASE); the 98-up fixture build makes neither.
        foreach ($family in @("95", "nt3-4")) {
            foreach ($name in @("rdcuxhcw.inf", "rdcuxhci.sys", "rdcuehcw.inf", "rdcuehci.sys", "rdcuusbd.sys")) {
                Write-Text (Join-Path $verifyTree "$family/$name") @("fixture")
            }
        }
    }
    # The pinned UAS catalog of nt-x64 is part of a 0.1.5.0 download (the
    # verifier's UAS_FAMILY); the unsigned fixture build makes none.
    $uasCat = Join-Path $verifyTree "nt-x64/rdcuas.cat"
    if (-not (Test-Path -LiteralPath $uasCat)) { Write-Text $uasCat @("fixture") }
    $verifyZip = Join-Path $verifyInput "rdc-usb-windows-0.1.5.0.zip"
    Write-VerifierZip $verifyTree $verifyZip
    # Case count: 2
    Test-Case "$scope verifier accepts the ZIP with the first edition INF and historical integration guide" `
        (Invoke-DownloadVerifier $verifyInput (Join-Path $verifyInput "complete") "0.1.5.0" $scope $scopeFixture) "pass"

    Remove-Item -LiteralPath (Join-Path $verifyTree "98-me/fe/rdcuxhci.inf")
    Remove-Item -LiteralPath $verifyZip
    Write-VerifierZip $verifyTree $verifyZip
    # Case count: 2
    Test-Case "$scope verifier rejects a ZIP and manifest missing the first edition INF" `
        (Invoke-DownloadVerifier $verifyInput (Join-Path $verifyInput "incomplete") "0.1.5.0" $scope $scopeFixture) "fail" `
        @("Incomplete release base", "98-me/fe/rdcuxhci.inf")
    # The earlier downloads keep the UAS set under usbdrv/uas/ (verifier,
    # UAS_EARLIER); fixture trees of that layout are rebuilt from this one.
    foreach ($oldVersion in @("0.1.1.0", "0.1.2.0")) {
        $oldInput = Join-Path $runDir "verify-old-$scope-$oldVersion"
        $oldTree = Join-Path $oldInput "payload"
        [void](New-Item -ItemType Directory -Path $oldInput)
        Copy-Item -LiteralPath $verifyTree -Destination $oldTree -Recurse -Force
        foreach ($uas in @(Get-ChildItem -LiteralPath $oldTree -Recurse -File | Where-Object { $_.Name -like "rdcuas*" })) {
            $rel = $uas.FullName.Substring($oldTree.Length + 1).Replace('\', '/')
            $dest = Join-Path $oldTree ("usbdrv/uas/" + $rel)
            [void](New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dest))
            Move-Item -LiteralPath $uas.FullName -Destination $dest
        }
        Write-VerifierZip $oldTree (Join-Path $oldInput "rdc-usb-windows-$oldVersion.zip")
        # Case count: 4
        Test-Case "$scope verifier accepts the $oldVersion layout without the variant" `
            (Invoke-DownloadVerifier $oldInput (Join-Path $oldInput "old-$oldVersion") $oldVersion $scope) "pass"
    }
}
$scopeTreeSums = @(Get-Content -LiteralPath (Join-Path $scopeDownload "SHA256.TXT") |
    Where-Object { $_ -match "  tools/rdcutree/" })
$scopeTreeInputs = [ordered]@{
    "RDCUTR32.EXE" = "out/tree/x86/RDCUTR32.EXE"
    "RDCUTR64.EXE" = "out/tree/amd64/RDCUTR64.EXE"
    "README.TXT" = "src/tree/README.TXT"
}
$expectedTreeSums = @($scopeTreeInputs.Keys | ForEach-Object {
    $hash = (Get-FileHash -LiteralPath (Join-Path $scopeFixture $scopeTreeInputs[$_])).Hash.ToLowerInvariant()
    "$hash  tools/rdcutree/$_"
})
Test-Fact "98-up lists exactly the three USB Tree files in SHA256.TXT" (
    ($scopeTreeSums -join ";") -ceq ($expectedTreeSums -join ";"))
Test-Fact "98-up publishes the complete ZIP at the release output path" `
    (Test-Path -LiteralPath (Join-Path $scopeFixture "out/dl/rdcu-release.zip") -PathType Leaf)
Test-Fact "98-up carries neither older systems' folder, 95\ nor nt3-4\, nor the old winwdm\" `
    (-not (Test-Path -LiteralPath (Join-Path $scopeFixture "out/pkg/release/winwdm")) -and
     -not (Test-Path -LiteralPath (Join-Path $scopeFixture "out/pkg/release/95")) -and
     -not (Test-Path -LiteralPath (Join-Path $scopeFixture "out/pkg/release/nt3-4")))
Test-Fact "98-up carries no class folder for the older systems" `
    (@(Get-ChildItem -LiteralPath (Join-Path $scopeFixture "out/pkg/release") -Recurse -Directory | Where-Object { $_.Name -in @("95", "nt3-4", "winwdm") }).Count -eq 0)
# A minimal release pin for the scoped package fixture. Its signed-set
# contents are tested separately against an inventory with real members.

$zipPath = Join-Path $scopeFixture "out/dl/rdcu-release.zip"
$downloadArgs = $scopeArgs + @("-DownloadsOnly")
$oldZipPin = $env:RDCU_DRIVERVER_DATE
try {
    $env:RDCU_DRIVERVER_DATE = $null
    Test-Case "release download check requires an explicit cut date" `
        (Invoke-Script $scopeFixture "make-packages.ps1" ($scopeArgs + @("-CheckDownloads", "-Release"))) "fail" `
        @("-Release requires RDCU_DRIVERVER_DATE")

    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    foreach ($date in @("11/29/2026", "02/03/2031")) {
        $env:RDCU_DRIVERVER_DATE = $date
        # Case count: 2
        Test-Case "98-up writes a ZIP for cut date $date" `
            (Invoke-Script $scopeFixture "make-packages.ps1" $downloadArgs) "pass" @("SHA256.TXT and zip checked")
        $archive = [System.IO.Compression.ZipFile]::OpenRead($zipPath)
        try {
            $day = [datetime]::ParseExact($date, "MM/dd/yyyy", [Globalization.CultureInfo]::InvariantCulture)
            $wrongTime = @($archive.Entries | Where-Object { $_.LastWriteTime.DateTime -ne $day })
            # Case count: 2
            Test-Fact "all ZIP entries, including SHA256.TXT, use midnight on $date" `
                ($null -ne $archive.GetEntry("SHA256.TXT") -and $wrongTime.Count -eq 0)
        } finally { $archive.Dispose() }
    }
    Set-FixtureReleasePin $scopeFixture -AlreadyAssembled
    $releaseDate = "01/02/2026"
    $env:RDCU_DRIVERVER_DATE = $releaseDate
    $releaseArgs = $scopeArgs + @("-Release")
    Test-Case "release packaging accepts stamped INFs after the pin gate" `
        (Invoke-Script $scopeFixture "make-packages.ps1" ($releaseArgs + @("-DownloadsOnly"))) "pass" `
        @("SHA256.TXT and zip checked")
    $datedInfs = @{}
    try {
        # Give every stamped INF the same old date. The ordinary single-date
        # check still agrees, so only the release cut-date rule can stop it.
        foreach ($inf in (Get-ChildItem -LiteralPath (Join-Path $scopeFixture "out/pkg/release") -File -Recurse |
                          Where-Object { $_.Extension -in @(".inf", ".inx") })) {
            $bytes = [IO.File]::ReadAllBytes($inf.FullName)
            $text = [Text.Encoding]::ASCII.GetString($bytes)
            if ($text -match "DriverVer=$releaseDate,") {
                $datedInfs[$inf.FullName] = $bytes
                [IO.File]::WriteAllText($inf.FullName, $text.Replace("DriverVer=$releaseDate,", "DriverVer=01/01/2026,"),
                                       [Text.Encoding]::ASCII)
            }
        }
        Test-Case "release packaging rejects INFs stamped on another day" `
            (Invoke-Script $scopeFixture "make-packages.ps1" ($releaseArgs + @("-DownloadsOnly"))) "fail" `
            @("DriverVer:", "carry 01/01/2026, not 01/02/2026")
    } finally {
        foreach ($inf in $datedInfs.Keys) {
            [IO.File]::WriteAllBytes($inf, $datedInfs[$inf])
        }
    }
    # Keep the package dates valid for the checker and change the ZIP
    # timestamp alone, so the release-only checks reach the ZIP check.
    $rebuilt = Invoke-Script $scopeFixture "make-packages.ps1" ($releaseArgs + @("-DownloadsOnly"))
    if ($rebuilt.Code -eq 0) {
        $archive = [IO.Compression.ZipFile]::Open($zipPath, [IO.Compression.ZipArchiveMode]::Update)
        try {
            $archive.GetEntry("SHA256.TXT").LastWriteTime = [DateTimeOffset]::new(2026, 1, 1, 0, 0, 0, [TimeSpan]::Zero)
        } finally { $archive.Dispose() }
    }
    Test-Case "the release download check rejects a ZIP from another cut day" `
        (Invoke-Script $scopeFixture "make-packages.ps1" ($releaseArgs + @("-CheckDownloads"))) "fail" `
        @("zip entry timestamp differs from the cut date at midnight")
    $null = Invoke-Script $scopeFixture "make-packages.ps1" ($releaseArgs + @("-DownloadsOnly"))
    Remove-Item -LiteralPath (Join-Path $scopeFixture "scripts/class-release-files.sha256")
    Remove-Item -LiteralPath (Join-Path $scopeFixture "out/pkg/release/USBDRV/rdc-usb-function-drivers.cer")
} finally {
    $env:RDCU_DRIVERVER_DATE = $oldZipPin
}
$scopeReadme = [IO.File]::ReadAllText((Join-Path $scopeFixture "out/pkg/release/tools/rdcuinst/README.TXT"))
$scopeBat = [IO.File]::ReadAllText((Join-Path $scopeFixture "out/pkg/release/INSTALL.BAT"))
Test-Fact "98-up README keeps x86 Vista to 10 and names the 98 first edition" `
    ($scopeReadme -match '32-bit Vista\s+to 10' -and $scopeReadme -match '(?m)^\s*RDCUWIZ\.EXE\s+the window: Windows 98 first edition, 98 SE, ME,' -and
     $scopeReadme -notmatch 'On Windows 95|winwdm|@SCOPE:')
Test-Fact "98-up INSTALL.BAT omits boot instructions" `
    ($scopeBat.Contains('USB boot will be available in release 2.') -and $scopeBat -notmatch '/boot:|nt31|F6 floppy|@SCOPE:')
foreach ($case in $scopeInfs) {
    $targets = switch ($case.Name) {
        'rdcuflp9' { 'USBDRV/floppy/98-me' }
        'rdcuprnm' { 'USBDRV/printer/98-me' }
        'rdcuptpm' { 'USBDRV/ptp/98-me' }
        'rdcurtsm' { 'USBDRV/storage/98-me' }
        'rdcuvdu' { 'USBDRV/video/98-me'; 'USBDRV/video/nt-x86' }
        default { '98-me' }
    }
    foreach ($target in $targets) {
        $rel = "$target/$($case.Name).inf"
        $actual = [IO.File]::ReadAllLines((Join-Path $scopeFixture "out/pkg/release/$rel"))
        $header = if ($case.ContainsKey('After')) { $case.After } else { $case.Before }
        $expected = $infNotices + $header + $case.Directives
        # Case count: 9
        Test-Fact "98-up $rel keeps the expected installation comment and directives" (
            ($actual -join "`n") -ceq ($expected -join "`n"))
    }
}
$storage = $scopeInfs | Where-Object Name -eq 'rdcumsc'
Write-Text $storage.Path ($infNotices + @('; Changed pinned header') + $storage.Directives)
Test-Case "98-up rejects a changed pinned INF header" `
    (Invoke-Script $scopeFixture "make-packages.ps1" $scopeArgs) "fail" `
    @("rdcumsc.inf", "expected one pinned header match") @("SHA256.TXT and zip checked")
Write-Text $storage.Path ($infNotices + $storage.Before + $storage.Directives)
Test-Case "98-up repackages after restoring the pinned INF header" `
    (Invoke-Script $scopeFixture "make-packages.ps1" $scopeArgs) "pass" @("SHA256.TXT and zip checked")
$scopedInf = Join-Path $scopeFixture "out/pkg/release/nt-x64/rdcuxhci.inf"
$cleanInf = [IO.File]::ReadAllBytes($scopedInf)
foreach ($phrase in @('Windows NT 4.0', 'Windows 95', 'rdc-winwdm')) {
    Write-Text $scopedInf (@([IO.File]::ReadAllLines($scopedInf)) + "; $phrase")
    # Case count: 3
    Test-Case "98-up rejects $phrase in a staged INF" `
        (Invoke-Script $scopeFixture "make-packages.ps1" ($scopeArgs + @("-DownloadsOnly"))) "fail" `
        @("legacy installation text in 98-up INF: nt-x64/rdcuxhci.inf", $phrase)
    [IO.File]::WriteAllBytes($scopedInf, $cleanInf)
}
$scopedImage = Join-Path $scopeInstaller "x86/RDCUWIZ.EXE"
foreach ($fault in @(
    @{ Text = "fixture without marker"; Error = "missing release 2 refusal" },
    @{ Text = "/audio        select USB audio and MIDI"; Error = "legacy installer help or plan" }
)) {
    $imageText = @($fault.Text) + $silentLines
    if ($fault.Error -ne "missing release 2 refusal") { $imageText += "This system is supported from release 2" }
    Write-Text $scopedImage $imageText
    # Case count: 2
    Test-Case "98-up rejects a wizard with $($fault.Error)" `
        (Invoke-Script $scopeFixture "make-packages.ps1" $scopeArgs) "fail" `
        @($fault.Error, "RDCUWIZ.EXE")
}
Write-Text $scopedImage @("fixture x86\RDCUWIZ", "This system is supported from release 2")
Test-Case "a Setup program without the silent install's list stops packaging" `
    (Invoke-Script $scopeFixture "make-packages.ps1" $scopeArgs) "fail" `
    @("RDCUWIZ.EXE does not carry the silent install's list")
Write-Text $scopedImage (@("fixture x86\RDCUWIZ", "This system is supported from release 2") + $silentLines)
Test-Case "98-up repackages after restoring the scoped wizard" `
    (Invoke-Script $scopeFixture "make-packages.ps1" $scopeArgs) "pass" @("SHA256.TXT and zip checked")
$legacyDest = Join-Path $scopeFixture "out/pkg/release/98-me/Win98FE/example.sys"
Write-Text $legacyDest @("FE-only example")
Test-Case "98-up detects a first-edition-only payload in ordinary staging" `
    (Invoke-Script $scopeFixture "make-packages.ps1" ($scopeArgs + @("-CheckDownloads"))) "fail" `
    @("legacy payload under 98-up: 98-me/Win98FE/example.sys")
Remove-Item -LiteralPath $legacyDest
$download = Join-Path $scopeFixture "out/dl/base/release"
Write-Text (Join-Path $download "BOOT/SETUP-NT/NT4X/TXTSETUP.OEM") @("old Setup media")
Write-TreeSums $download
Test-Case "98-up detects BOOT payload with corrected tree sums" `
    (Invoke-Script $scopeFixture "make-packages.ps1" ($scopeArgs + @("-CheckDownloads"))) "fail" `
    @("legacy payload under 98-up: BOOT/SETUP-NT/NT4X/TXTSETUP.OEM")
Remove-Item -LiteralPath (Join-Path $download "BOOT/SETUP-NT/NT4X/TXTSETUP.OEM")
# Remove the empty directories we just planted to keep the next checks independent.
foreach ($rel in @("BOOT/SETUP-NT/NT4X", "BOOT/SETUP-NT", "BOOT")) {
    Remove-Item -LiteralPath (Join-Path $download $rel)
}
Write-TreeSums $download
foreach ($rel in @("tools/W9X/RDCUMSBV.VXD", "tools/RDCUMSBV.INF",
                   "tools/amd64/RDCUBOOT64.EXE", "tools/SETUP.EXE", "SETUP.EXE")) {
    foreach ($tree in @((Join-Path $scopeFixture "out/pkg/release"), $download)) {
        $path = Join-Path $tree $rel
        $isRootSetup = $rel -eq "SETUP.EXE"
        $original = if ($isRootSetup) { ,([IO.File]::ReadAllBytes($path)) }
        $data = if ($isRootSetup) { 'MZ\BOOT\W9X\SETUP.EXE' } else { "boot fixture" }
        Write-Text $path @($data)
        if ($tree -eq $download) { Write-TreeSums $download }
        # Case count: 10
        Test-Case "98-up detects $rel under $tree" `
            (Invoke-Script $scopeFixture "make-packages.ps1" ($scopeArgs + @("-CheckDownloads"))) "fail" `
            @("legacy payload under 98-up: $rel")
        if ($isRootSetup) { [IO.File]::WriteAllBytes($path, $original) }
        else { Remove-Item -LiteralPath $path }
        if ($tree -eq $download) { Write-TreeSums $download }
    }
}
$scopeTemplate = Join-Path $scopeFixture "src\installer\README.TXT"
$originalTemplate = [IO.File]::ReadAllText($scopeTemplate)
$badRegions = @(
    $originalTemplate.Replace('@SCOPE:helper:98-up@', ''),
    $originalTemplate.Replace('@SCOPE:helper:end@', "@SCOPE:helper:end@`r`n@SCOPE:helper:end@")
)
foreach ($badRegion in $badRegions) {
    [IO.File]::WriteAllText($scopeTemplate, $badRegion, [Text.Encoding]::ASCII)
    # Case count: 2
    Test-Case "98-up fails when a required template section is malformed or duplicated" `
        (Invoke-Script $scopeFixture "make-packages.ps1" $scopeArgs) "fail" `
        @("expected one complete scope section 'helper'")
}
$emptyRegion = $originalTemplate -replace '(?s)(@SCOPE:helper:98-up@\r\n).*?(@SCOPE:helper:end@)', '$1$2'
[IO.File]::WriteAllText($scopeTemplate, $emptyRegion, [Text.Encoding]::ASCII)
Test-Case "98-up fails for an empty template variant" `
    (Invoke-Script $scopeFixture "make-packages.ps1" $scopeArgs) "fail" `
    @("empty variant in scope section 'helper'")
[IO.File]::WriteAllText($scopeTemplate, $originalTemplate, [Text.Encoding]::ASCII)

# The noboot scope: the older systems as in full, no USB boot as in 98-up.
$nobootArgs = @("-Flavour", "release", "-ReleaseScope", "noboot", "-ClassDir", "$scopeFixture-class", "-ScopedInstallerOut", "custom installer")
Test-Case "noboot packages the older systems and the early wizard, with the complete base name" `
    (Invoke-Script $scopeFixture "make-packages.ps1" $nobootArgs) "pass" `
    @("98-me, nt-x86, nt-x64, 95, nt3-4, with", "SHA256.TXT and zip checked", "tools\rdcutree\RDCUTR31.EXE")
$nobootDownload = Join-Path $scopeFixture "out/dl/base/release"
foreach ($family in @("nt-x86", "nt-x64")) {
    $template = if ($family -eq "nt-x86") { "txtsetup.oem" } else { "txtsetup-amd64.oem" }
    $oem = Join-Path $nobootDownload "$family/txtsetup.oem"
    # Case count: 2
    Test-Fact "noboot carries the $family F6 description byte for byte" (
        (Test-Path -LiteralPath $oem -PathType Leaf) -and
        (Get-FileHash -LiteralPath $oem).Hash -eq
            (Get-FileHash -LiteralPath (Join-Path $scopeFixture "src/wdm/$template")).Hash)
}
Test-Fact "noboot keeps 95 and nt3-4 and the early wizard and has no BOOT folder" (
    (Test-Path -LiteralPath (Join-Path $nobootDownload "95") -PathType Container) -and
    (Test-Path -LiteralPath (Join-Path $nobootDownload "nt3-4") -PathType Container) -and
    -not (Test-Path -LiteralPath (Join-Path $nobootDownload "winwdm")) -and
    (Test-Path -LiteralPath (Join-Path $nobootDownload "tools/rdcuinst/RDCUWZ31.EXE") -PathType Leaf) -and
    -not (Test-Path -LiteralPath (Join-Path $nobootDownload "BOOT")) -and
    (Test-Path -LiteralPath (Join-Path $scopeFixture "out/dl/rdcu-release.zip") -PathType Leaf))
Test-Case "noboot writes both F6 images beside the zip" `
    (Test-F6Kit $scopeFixture $nobootDownload) "pass"
$nobootReadme = [IO.File]::ReadAllText((Join-Path $scopeFixture "out/pkg/release/tools/rdcuinst/README.TXT"))
$nobootBat = [IO.File]::ReadAllText((Join-Path $scopeFixture "out/pkg/release/INSTALL.BAT"))
Test-Fact "noboot README keeps the Windows 95 instructions" `
    ($nobootReadme -match 'On Windows 95 the drivers run under rdc-winwdm' -and
     $nobootReadme -match '(?m)^\s*RDCUDI\.EXE\s+Windows 95, 98 SE and ME only' -and $nobootReadme -notmatch '@SCOPE:')
Test-Fact "noboot INSTALL.BAT omits boot instructions" `
    ($nobootBat.Contains('USB boot will be available in release 2.') -and $nobootBat -notmatch '/boot:|nt31|F6 floppy|@SCOPE:')
Write-Text (Join-Path $nobootDownload "BOOT/SETUP-NT/NT4X/TXTSETUP.OEM") @("old Setup media")
Write-TreeSums $nobootDownload
Test-Case "noboot detects BOOT payload with corrected tree sums" `
    (Invoke-Script $scopeFixture "make-packages.ps1" ($nobootArgs + @("-CheckDownloads"))) "fail" `
    @("legacy payload under noboot: BOOT/SETUP-NT/NT4X/TXTSETUP.OEM")
Remove-Item -LiteralPath (Join-Path $nobootDownload "BOOT") -Recurse -Force
Write-TreeSums $nobootDownload
Test-Case "noboot accepts the carried older systems in its downloads check" `
    (Invoke-Script $scopeFixture "make-packages.ps1" ($nobootArgs + @("-CheckDownloads"))) "pass"
$imageDir = Join-Path $scopeFixture "out/dl/f6/release"
foreach ($name in @("OTHER.IMG", "OTHER.IMG.SHA256", "extra/stray.img")) {
    $stray = Join-Path $imageDir $name
    Write-Text $stray @("unexpected download")
    # Case count: 3
    Test-Case "noboot detects $name beside the F6 downloads" `
        (Invoke-Script $scopeFixture "make-packages.ps1" ($nobootArgs + @("-CheckDownloads"))) "fail" `
        @("Unexpected floppy image", $name)
    Remove-Item -LiteralPath $stray
}
$nobootDeny = [IO.File]::ReadAllText((Join-Path $repo "scripts/release-scope-deny-noboot.txt"))
Test-Fact "noboot permits the 95 payload" ("95/rdcuxhci.inf" -notmatch $nobootDeny)
Test-Fact "noboot permits the nt3-4 payload" ("nt3-4/rdcuxhci.inf" -notmatch $nobootDeny)
Test-Fact "noboot permits a class file for Windows 95 and NT 3.1 to 4.0" (("USBDRV/printer/95/rdcuprn.sys" -notmatch $nobootDeny) -and ("USBDRV/serial/nt3-4/rdcuser.sys" -notmatch $nobootDeny))
Test-Fact "noboot permits the storage set in 95 and nt3-4 (record 0072, section 2.5)" (("95/rdcumsc.sys" -notmatch $nobootDeny) -and ("95/rdcumsio.pdr" -notmatch $nobootDeny) -and ("nt3-4/rdcumscw.inf" -notmatch $nobootDeny))
foreach ($scope in @("98-up", "noboot")) {
    $denyFile = if ($scope -eq "98-up") { "release-scope-deny.txt" } else { "release-scope-deny-noboot.txt" }
    $deny = [IO.File]::ReadAllText((Join-Path $repo "scripts/$denyFile"))
    # Case count: 2
    Test-Fact "$scope permits the two family F6 descriptions" (
        ("nt-x86/txtsetup.oem" -notmatch $deny) -and ("NT-X64/TXTSETUP.OEM" -notmatch $deny))
    foreach ($image in @("rdcuf632.img", "RDCUF664.IMG", "rdc-usb-f6-2kxp-x86-0.1.9.0.img", "rdc-usb-f6-2kxp-x64-0.1.9.0.img",
                         "rdc-usb-f6-xp-x64-0.2.1.0.img",
                         "BOOT/IMAGES/RDCUXP.IMG", "nt-x86/rdcuf632.img", "USBDRV/hid/any.img", "rdcu-f6-x86.img")) {
        # Case count: 18
        Test-Fact "$scope rejects $image" ($image -match $deny)
    }
    foreach ($stray in @("txtsetup.oem", "98-me/txtsetup.oem", "95/txtsetup.oem", "nt3-4/txtsetup.oem",
                         "cm/txtsetup.oem", "USBDRV/hid/nt-x86/txtsetup.oem", "BOOT/SETUP-NT/X86/TXTSETUP.OEM")) {
        # Case count: 14
        Test-Fact "$scope rejects $stray" ($stray -match $deny)
    }
}
Test-Fact "noboot rejects BOOT payload" ("BOOT/SETUP-NT/NT4X/TXTSETUP.OEM" -match $nobootDeny)
# The six NT floppy images and RDCUDISK.SYS are boot media wherever they are.
foreach ($bootName in @("RDCUNT4.IMG", "RDCUNT35.IMG", "RDCUNT31.IMG", "RDCUNT4X.IMG", "RDCUN35X.IMG", "RDCUN31X.IMG", "RDCUDISK.SYS")) {
    # Case count: 7
    Test-Fact "noboot rejects $bootName outside BOOT" (("tools/rdcuinst/$bootName" -match "(?i)$nobootDeny") -and ($bootName -match "(?i)$nobootDeny"))
}
Test-Fact "noboot still permits the carried older systems' files beside those names" (("95/rdcuxhcw.inf" -notmatch "(?i)$nobootDeny") -and ("USBDRV/hid/95/hidclass.sys" -notmatch "(?i)$nobootDeny") -and ("nt3-4/cm/rdcucm.sys" -notmatch "(?i)$nobootDeny"))
$nobootImage = Join-Path $nobootDownload "tools/rdcuinst/RDCUNT4X.IMG"
Write-Text $nobootImage @("an NT floppy image")
Write-TreeSums $nobootDownload
Test-Case "noboot detects an NT floppy image outside BOOT in its downloads check" `
    (Invoke-Script $scopeFixture "make-packages.ps1" ($nobootArgs + @("-CheckDownloads"))) "fail" `
    @("legacy payload under noboot: tools/rdcuinst/RDCUNT4X.IMG")
Remove-Item -LiteralPath $nobootImage
Write-TreeSums $nobootDownload

$strayF6 = Join-Path $imageDir "stray.img"
try {
    Write-Text $strayF6 @("stray image")
    Test-Case "a kit build refuses a stray image already in its destination" `
        (Invoke-Script $scopeFixture "make-packages.ps1" $nobootArgs) "fail" `
        @("Unexpected floppy image in", "stray.img", "F6 images failed")
} finally { Remove-Item -LiteralPath $strayF6 }


}
if (Select-CheckGroup 15) {
$treeFixture = New-PkgFixture "pkg-tree" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
Add-PkgTree $treeFixture
Test-Case "full stages the two USB Tree architectures, the early-NT image and readme" (Invoke-Packages $treeFixture) "pass" `
    @("tools\rdcutree\RDCUTR32.EXE", "tools\rdcutree\RDCUTR64.EXE", "tools\rdcutree\RDCUTR31.EXE", "tools\rdcutree\README.TXT")
$treeCheck = @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")
$stagedTree = Join-Path $treeFixture "out\pkg\release\tools\rdcutree"
Write-Text (Join-Path $stagedTree "RDCUTR64.EXE") (@("different amd64 Tree") + $silentLines)
Test-Case "download checking rejects a staged Tree that differs from its build" `
    (Invoke-Script $treeFixture "make-packages.ps1" $treeCheck) "fail" `
    @("tools\rdcutree\RDCUTR64.EXE does not match out\tree\amd64\RDCUTR64.EXE")
Remove-Item -LiteralPath (Join-Path $stagedTree "RDCUTR64.EXE")
Test-Case "download checking rejects a missing staged Tree image" `
    (Invoke-Script $treeFixture "make-packages.ps1" $treeCheck) "fail" `
    @("missing or empty USB Tree file in the package: tools\rdcutree\RDCUTR64.EXE")
Remove-Item -LiteralPath (Join-Path $treeFixture "out\tree\amd64\RDCUTR64.EXE")
Test-Case "a missing USB Tree build output stops packaging" (Invoke-Packages $treeFixture) "fail" `
    @("tools\rdcutree\RDCUTR64.EXE: its source")

$ufx = New-PkgFixture "pkg-with-uas" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
$partsRel = "src\installer\rdcu_inst_parts.c"
Copy-Item -LiteralPath (Join-Path $repo $partsRel) -Destination (Join-Path $ufx $partsRel)
Test-Case "a build that carries UAS stages the driver and the 98/ME bridge" (Invoke-Packages $ufx) "pass" `
    @("98-me\rdcuas.sys", "98-me\rdcuas.inf", "98-me\rdcuasio.pdr", "98-me\rdcuasio.inf",
      "nt-x86\rdcuas.sys", "nt-x86\rdcuas.inf", "nt-x64\rdcuas.sys", "nt-x64\rdcuas.inf",
      "out\basic\uas\rdcuas.sys, basic set", "out\basic\uas\amd64\rdcuas.sys, basic set",
      "out\basic\uas\rdcuas.inf, basic set", "out\basic\uas\rdcuasio.pdr, basic set",
      "out\basic\uas\rdcuasio.inf, basic set")
$checkUasDownload = @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")
$r = Invoke-Script $ufx "make-packages.ps1" $checkUasDownload
Test-Case "the carried UAS download passes its own check" $r "pass" @("SHA256.TXT and zip checked")
$ntUas = Join-Path $ufx "out\pkg\release\nt-x86"
foreach ($name in @("rdcuas.inf", "rdcuas.sys")) {
    Move-Item -LiteralPath (Join-Path $ntUas $name) -Destination (Join-Path $ufx $name)
}
$r = Invoke-Script $ufx "make-packages.ps1" $checkUasDownload
Test-Case "the download check names a missing carried UAS pair" $r "fail" @("missing UAS part file for this installer build: nt-x86/rdcuas.sys")
foreach ($name in @("rdcuas.inf", "rdcuas.sys")) {
    Move-Item -LiteralPath (Join-Path $ufx $name) -Destination (Join-Path $ntUas $name)
}
# The UAS set is in the family folders (design record 0072, section 2.2): a
# copy left in the earlier USBDRV\uas\ folder is refused.
$oldUas = Join-Path $ufx "out\pkg\release\USBDRV\uas\98-me"
New-Item -ItemType Directory -Path $oldUas | Out-Null
Copy-Item -LiteralPath (Join-Path $ufx "out\pkg\release\98-me\rdcuas.inf") -Destination $oldUas
$r = Invoke-Script $ufx "make-packages.ps1" $checkUasDownload
Test-Case "the download check refuses the UAS set in the earlier USBDRV folder" $r "fail" @("unexpected UAS part file for this installer build: USBDRV/uas/98-me/rdcuas.inf")
Remove-Item -LiteralPath (Join-Path $ufx "out\pkg\release\USBDRV\uas") -Recurse
Remove-Item -LiteralPath (Join-Path $ufx "out\pkg\release\98-me\rdcuasio.pdr")
$r = Invoke-Script $ufx "make-packages.ps1" $checkUasDownload
Test-Case "the download check names a missing carried UAS bridge" $r "fail" @("missing UAS part file for this installer build: 98-me/rdcuasio.pdr")
Test-Case "a download from an enabled installer package requires the staged UAS bridge" `
    (Invoke-Script $ufx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-DownloadsOnly")) "fail" `
    @("missing UAS part file for this installer build: 98-me/rdcuasio.pdr")
Remove-Item -LiteralPath (Join-Path $ufx "out\basic\uas\amd64\rdcuas.sys")
Test-Case "a build that carries UAS requires its amd64 image" (Invoke-Packages $ufx) "fail" `
    @("nt-x64\rdcuas.sys: its source")
}
if (Select-CheckGroup 13) {
Test-Fact "the test set's files are in no family folder" `
    ((Test-Path -LiteralPath $releasePackage -PathType Container) -and
     @(Get-ChildItem -LiteralPath $releasePackage -Recurse -File -Filter "rdcuuac1.*" | Where-Object { $_.Directory.FullName -notlike "*\out\pkg\release\USBDRV\test\uac1\98-me" }).Count -eq 0)
}
if (Select-CheckGroup 15) {
$brokenFe = New-PkgFixture "pkg-fe-missing-edit" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
$brokenFeSource = Join-Path $brokenFe "out/wdm/x86/release/rdcuxhci.inf"
$brokenFeText = [IO.File]::ReadAllText($brokenFeSource).Replace("usbui.dll,,,16`r`n", '')
[IO.File]::WriteAllText($brokenFeSource, $brokenFeText, [Text.Encoding]::ASCII)
Test-Case "packaging fails when a required first edition INF edit is missing" `
    (Invoke-Packages $brokenFe) "fail" `
    @("98-me/fe/rdcuxhci.inf: expected 1 occurrence(s) of '[Xhci.CopyUI] / usbui.dll,,,16'")

# The family folders' catalog rule (design record 0049): a 32-bit INF names
# no catalog, and a 64-bit one that copies a .sys names one.
$cfx = New-PkgFixture "pkg-cat32-ok" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
$catalogHostInf = Join-Path $cfx "out/wdm/x86/release/rdcuxhci.inf"
$catalogHostText = [IO.File]::ReadAllText($catalogHostInf)
[IO.File]::WriteAllText($catalogHostInf, $catalogHostText.Replace("[Version]`r`n", "[Version]`r`nCatalogFile.NTamd64=rdcuxhci.cat`r`n"), [Text.Encoding]::ASCII)
Test-Case "a 32-bit INF whose catalog is decorated for amd64 alone names none for x86, and the packaging passes" (Invoke-Packages $cfx) "pass" `
    @("98-me, nt-x86, nt-x64") @("names catalog rdcuxhci.cat for x86")
$cfx = New-PkgFixture "pkg-cat32-bad" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
$catalogHostInf = Join-Path $cfx "out/wdm/x86/release/rdcuxhci.inf"
[IO.File]::WriteAllText($catalogHostInf, $catalogHostText.Replace("[Version]`r`n", "[Version]`r`nCatalogFile=rdcuxhci.cat`r`n"), [Text.Encoding]::ASCII)
Test-Case "a 32-bit INF naming a catalog for x86 stops the packaging" (Invoke-Packages $cfx) "fail" `
    @("names catalog rdcuxhci.cat for x86", "question 44")
$cfx = New-PkgFixture "pkg-cat64-ok" @("[Version]", "Signature=`"`$Windows NT`$`"")
Test-Case "a 64-bit INF that copies no .sys may name no catalog, and the packaging passes" (Invoke-Packages $cfx) "pass" `
    @("98-me, nt-x86, nt-x64") @("copies a .sys but names no catalog")
$cfx = New-PkgFixture "pkg-cat64-bad" @("[Version]", "Signature=`"`$Windows NT`$`"", "[SourceDisksNames.amd64]", "1 = `"disk`",,,", "[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1")
Test-Case "a 64-bit INF that copies a .sys and names no catalog stops the packaging" (Invoke-Packages $cfx) "fail" `
    @("nt-x64\rdcuxhci.inf: copies a .sys but names no catalog for amd64")
}
if (Select-CheckGroup 13) {
# The downloads (roadmap task 13.5): the base tree is the package's bytes,
# summed and made anew.
$dl = Join-Path $fx "out\dl\base\release"
$dlImage = Join-Path $dl "nt-x64\rdcuxhci.sys"
$dlSums = if (Test-Path -LiteralPath (Join-Path $dl "SHA256.TXT")) { [System.IO.File]::ReadAllText((Join-Path $dl "SHA256.TXT")) } else { "" }
$dlHash = if (Test-Path -LiteralPath $dlImage -PathType Leaf) { (Get-FileHash -Algorithm SHA256 -LiteralPath $dlImage).Hash.ToLowerInvariant() } else { "" }
Test-Fact "the base download is the package's bytes, with SHA256.TXT, and the stale file is gone" `
    ($dlHash -ne "" -and $dlSums.Contains($dlHash + "  nt-x64/rdcuxhci.sys") -and
     -not (Test-Path -LiteralPath (Join-Path $dl "stale.txt")))
Test-Case "a download passes its own check" (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")) "pass" `
    @("out\dl\base\release: SHA256.TXT and zip checked")
# Change only the archive so the tree and manifest checks still pass.
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$dlZip = Join-Path $fx "out\dl\rdcu-release-partial.zip"
$cleanZip = [IO.File]::ReadAllBytes($dlZip)
try {
    foreach ($fault in @("missing", "extra", "duplicate", "renamed", "changed", "sums")) {
        [IO.File]::WriteAllBytes($dlZip, $cleanZip)
        $archive = [IO.Compression.ZipFile]::Open($dlZip, [IO.Compression.ZipArchiveMode]::Update)
        try {
            $entry = $archive.GetEntry("nt-x64/rdcuxhci.sys")
            $message = switch ($fault) {
                "missing" {
                    $entry.Delete()
                    "zip entry count differs from the tree"
                }
                "extra" {
                    [void]$archive.CreateEntry("extra.txt")
                    "zip entry name or order differs from the tree: extra.txt"
                }
                "duplicate" {
                    [void]$archive.CreateEntry($entry.FullName)
                    "zip entry name or order differs from the tree: $($entry.FullName)"
                }
                "renamed" {
                    $entry.Delete()
                    [void]$archive.CreateEntry("nt-x64/renamed.sys")
                    "zip entry name or order differs from the tree: nt-x64/renamed.sys"
                }
                { $_ -in "changed", "sums" } {
                    if ($fault -eq "sums") { $entry = $archive.GetEntry("SHA256.TXT") }
                    $stream = $entry.Open()
                    try { $stream.SetLength(0); $stream.WriteByte(65) } finally { $stream.Dispose() }
                    "zip entry hash differs from the tree: $($entry.FullName)"
                }
            }
        } finally { $archive.Dispose() }
        # Case count: 6
        Test-Case "base zip with $fault entry fails" `
            (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")) "fail" `
            @($message)
    }
} finally {
    [IO.File]::WriteAllBytes($dlZip, $cleanZip)
}
# Keep the package, tree, manifest and zip in agreement. A comparison
# alone cannot detect an unwanted file carried by every copy.
$extPath = "eXtDrV/probe.inf"
$extFile = Join-Path $dl $extPath
Write-Text $extFile @("fixture")
Write-Text (Join-Path $fx "out/pkg/release/$extPath") @("fixture")
$sha = (Get-FileHash -LiteralPath $extFile).Hash.ToLowerInvariant()
Add-Content -LiteralPath (Join-Path $dl "SHA256.TXT") -Value "$sha  $extPath" -Encoding ASCII
$archive = [IO.Compression.ZipFile]::OpenRead($dlZip)
try {
    [string[]]$members = @($archive.Entries | ForEach-Object { $_.FullName }) + $extPath
    $stamp = $archive.Entries[0].LastWriteTime
} finally { $archive.Dispose() }
[Array]::Sort($members, [StringComparer]::Ordinal)
Remove-Item -LiteralPath $dlZip
$archive = [IO.Compression.ZipFile]::Open($dlZip, [IO.Compression.ZipArchiveMode]::Create)
try {
    foreach ($rel in $members) {
        $entry = $archive.CreateEntry($rel)
        $entry.LastWriteTime = $stamp
        $source = [IO.File]::OpenRead((Join-Path $dl $rel))
        try {
            $stream = $entry.Open()
            try { $source.CopyTo($stream) } finally { $stream.Dispose() }
        } finally { $source.Dispose() }
    }
} finally { $archive.Dispose() }
Test-Case "base download refuses EXTDRV in the tree, manifest and ZIP" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")) "fail" `
    @("EXTDRV is forbidden in the download tree", "EXTDRV is forbidden in SHA256.TXT", "EXTDRV is forbidden in the zip")
[void](Invoke-Packages $fx)
if (Test-Path -LiteralPath $dlImage -PathType Leaf) {
    Remove-Item -LiteralPath $dlImage
    Test-Case "a file removed from a download stops its check" (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")) "fail" `
        @("SHA256.TXT lists nt-x64\rdcuxhci.sys, which is not in the folder")
} else {
    # Case count: 0
    Test-Fact "the download contains the image to remove for the missing-file case" $false
}
[void](Invoke-Packages $fx)
Write-Text (Join-Path $dl "USBDRV\floppy\98-me\rdcuflp9.inf") @("changed")
Test-Case "a file changed in a download stops its check" (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")) "fail" `
    @("USBDRV\floppy\98-me\rdcuflp9.inf does not match the SHA-256 SHA256.TXT gives")
[void](Invoke-Packages $fx)
Write-Text (Join-Path $dl "extra.txt") @("extra")
Test-Case "a file a download's SHA256.TXT does not list stops its check" (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")) "fail" `
    @("extra.txt is in the folder but SHA256.TXT does not list it")
Test-Case "a downloads-only run makes the base download from the staged package and class pin" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-DownloadsOnly")) "pass" @("out\dl\base\release")
foreach ($longName in @("USBDRV/toolongname.sys", "USBDRV/rdc-usb-function-driver.cer",
    "USBDRV/gamepad/nt-x64/rdc-usb-function-drivers.cer")) {
    $longPath = Join-Path $releasePackage $longName
    Write-Text $longPath @("long offer file name")
    # Case count: 3
    Test-Case "the 8.3 check rejects $longName" `
        (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")) "fail" `
        @("${longName}: not an 8.3 name")
    Remove-Item -LiteralPath $longPath
}
$exactCert = "USBDRV/rdc-usb-function-drivers.cer"
$exactCertPath = Join-Path $releasePackage $exactCert
Write-Text $exactCertPath @("shared certificate")
# This development fixture has no release certificate in its inventory.
$exactCertCheck = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")
Test-Case "the exact shared certificate path is exempt from the 8.3 check" $exactCertCheck "fail" `
    @("unexpected offered driver path: $exactCert") @("${exactCert}: not an 8.3 name")
Remove-Item -LiteralPath $exactCertPath
$baseZip = Join-Path $fx "out\dl\rdcu-release-partial.zip"
# Inject a missing source in both ZIP writers after summing and tree checks.
$pkgScript = Join-Path $fx "scripts\make-packages.ps1"
$pkgText = [System.IO.File]::ReadAllText($pkgScript)
$sourceArg = "(Join-Path `$Dir `$rel.Replace('/', '\')), `$rel,"
$pinnedSourceArg = "[IO.File]::OpenRead((Join-Path `$Dir `$rel.Replace('/', '\')))"
if (-not $pkgText.Contains($sourceArg) -or -not $pkgText.Contains($pinnedSourceArg)) {
    throw "archive source arguments not found"
}
try {
    $badSource = $pkgText.Replace($sourceArg, "(Join-Path `$Dir 'missing-file'), `$rel,").Replace(
        $pinnedSourceArg, "[IO.File]::OpenRead((Join-Path `$Dir 'missing-file'))")
    [System.IO.File]::WriteAllText($pkgScript, $badSource, [System.Text.Encoding]::ASCII)
    Test-Case "an archive-write exception fails the download run" `
        (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-DownloadsOnly")) "fail" @("zip could not be made")
    Test-Fact "an archive-write exception removes the temporary and stale final zip" `
        (-not (Test-Path -LiteralPath $baseZip) -and -not (Test-Path -LiteralPath "$baseZip.tmp"))
    # A new stale final zip proves validation failure removes it too.
    Write-Text $baseZip @("stale")
    $writeCall = '        Write-DownloadZip $dst $tmp $releaseDay'
    if (-not $pkgText.Contains($writeCall)) { throw "archive write call not found" }
    $badWrite = $writeCall + "`r`n" + '    [System.IO.File]::WriteAllText($tmp, "invalid archive")'
    [System.IO.File]::WriteAllText($pkgScript, $pkgText.Replace($writeCall, $badWrite), [System.Text.Encoding]::ASCII)
    Test-Case "failed archive validation fails the download run" `
        (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-DownloadsOnly")) "fail" @("zip cannot be read")
    Test-Fact "failed archive validation removes the temporary and stale final zip" `
        (-not (Test-Path -LiteralPath $baseZip) -and -not (Test-Path -LiteralPath "$baseZip.tmp"))
} finally {
    [System.IO.File]::WriteAllText($pkgScript, $pkgText, [System.Text.Encoding]::ASCII)
}
Test-Case "a download can be rebuilt after archive failures" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-DownloadsOnly")) "pass" @("SHA256.TXT and zip checked")
Test-Fact "a successful download leaves only the final zip" `
    ((Test-Path -LiteralPath $baseZip -PathType Leaf) -and -not (Test-Path -LiteralPath "$baseZip.tmp"))
if (Test-Path -LiteralPath $baseZip -PathType Leaf) {
    Remove-Item -LiteralPath $baseZip
    Test-Case "base check requires its zip" (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")) "fail" @("zip is missing")
} else {
    # Case count: 0
    Test-Fact "the download contains the zip to remove for the missing-zip case" $false
}
$r = Invoke-Packages $fx
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
if ($r.Code -eq 0 -and (Test-Path -LiteralPath $baseZip -PathType Leaf)) {
    $z = [System.IO.Compression.ZipFile]::Open($baseZip, [System.IO.Compression.ZipArchiveMode]::Update)
    try {
        $stream = $z.Entries[0].Open()
        try { $stream.SetLength(0); $stream.WriteByte(65) } finally { $stream.Dispose() }
    } finally { $z.Dispose() }
    Test-Case "base check rejects changed zip bytes" (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-CheckDownloads")) "fail" @("zip entry hash differs")
} else {
    # Case count: 0
    Test-Fact "the package rebuild creates a base zip for the changed-bytes case" $false
}
[void](Invoke-Packages $fx)
if (Test-Path -LiteralPath $releasePackage -PathType Container) {
    Copy-Item -LiteralPath $releasePackage -Destination (Join-Path $fx "out\pkg\qemu") -Recurse
}
Test-Case "qemu base tree and zip are made" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "qemu", "-NoFloppy", "-DownloadsOnly")) "pass" @("out\dl\base\qemu", "SHA256.TXT and zip checked")
Test-Case "qemu base tree and zip pass their check" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "qemu", "-NoFloppy", "-CheckDownloads")) "pass" @("SHA256.TXT and zip checked")
# Collect the actual package fixture through build-rc. Rig and signing steps
# only create fixture files, so no certificate or host installer is run.
Copy-Item -LiteralPath (Join-Path $repo "scripts\build-rc.ps1") -Destination (Join-Path $fx "scripts")
foreach ($path in @("msvc\VC98\BIN\CL.EXE", "w2k\libfre\i386\usbd.lib",
                   "wdk\bin\x86\amd64\cl.exe", "nt4\lib\i386\free\USER32.LIB")) {
    Write-Text (Join-Path $fx "kits\$path") @("fixture kit")
}
Write-Text (Join-Path $fx "out\usbd\x86\rdcuusbd.sys") @("fixture USBD")
foreach ($rig in @(
    @{ Batch = "winwdm-usbd\build-rdcuusbt.cmd"; Arg = 3; Files = @("rdcuusbt.sys", "rdcuabst.sys") },
    @{ Batch = "build-e0cm.cmd"; Arg = 2; Files = @("E0CM.EXE") },
    @{ Batch = "startprog\build-rdcumsg.cmd"; Arg = 3; Files = @("RDCUMSG.EXE") },
    @{ Batch = "rdcu-nt\build-rdcudev.cmd"; Arg = 3; Files = @("x86\RDCUDEV.EXE", "amd64\RDCUDEV.EXE") }
)) {
    $folder = "%~$($rig.Arg)"
    $batch = @("@echo off", "mkdir `"$folder`"")
    if ($rig.Files.Count -eq 2 -and $rig.Files[0].Contains("\")) {
        $batch += @("mkdir `"$folder\x86`"", "mkdir `"$folder\amd64`"")
    }
    foreach ($file in $rig.Files) { $batch += "echo fixture>`"$folder\$file`"" }
    Write-Text (Join-Path $fx "tests\guests\$($rig.Batch)") ($batch + "exit /b 0")
}
Write-Text (Join-Path $fx "tests\guests\installer\make_pkg.py") @("from pathlib import Path",
    "import sys", "Path(sys.argv[sys.argv.index('--to') + 1]).mkdir()")
Write-Text (Join-Path $fx "tests\guests\rdcu-nt\make-package.ps1") @(
    'param($Build, $Flavour, $Out, $Wdk)',
    'foreach ($file in @("x86\rdcuxhci.sys", "x86\rdcuxhci.inf", "x86\rdcuxhci.cat", "amd64\rdcuxhci.sys", "amd64\rdcuxhci.cat", "rdcutest.cer")) {',
    '    $path = Join-Path $Out $file',
    '    New-Item -ItemType Directory (Split-Path $path) -Force | Out-Null',
    '    Set-Content -LiteralPath $path -Value fixture',
    '}')
Write-Text (Join-Path $fx "scripts\rc-sign-hook.ps1") @('param($Rc, $Root, $Wdk)', 'exit 0')
Write-Text (Join-Path $fx "scripts\rc-fixture.ps1") @(
    'param($Root, [switch]$MissingPartial)',
    'function New-SelfSignedCertificate { @{ Thumbprint = "" } }',
    '$env:RDCU_DRIVERVER_DATE = "11/29/2026"',
    '$options = @{}',
    'if (-not $MissingPartial) {',
    '    & (Join-Path $PSScriptRoot "make-packages.ps1") -Root $Root -ClassDir "$Root-class" -NoFloppy -DownloadsOnly',
    '    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }',
    '    Set-Content -LiteralPath (Join-Path $Root "out\dl\rdcu-release.zip") -Value "a stale complete zip" -Encoding ASCII',
    '    $options.BootInputs = ""',
    '}',
    '& (Join-Path $PSScriptRoot "build-rc.ps1") -Root $Root -ClassDir "$Root-class" @options `',
    '    -Msvc "$Root\kits\msvc" -W2kDdk "$Root\kits\w2k" -Nt4Ddk "$Root\kits\nt4" -Wdk "$Root\kits\wdk"',
    'exit $LASTEXITCODE')
Test-Case "full RC checks both partial downloads and completes collection without BOOT inputs" `
    (Invoke-Script $fx "rc-fixture.ps1") "pass" @("SHA256.TXT and zip checked", "out\rc holds")
$rcManifest = Join-Path $fx "out\rc\MANIFEST.txt"
Test-Fact "full RC collects both partial archives even when a stale complete ZIP exists" `
    ((Test-Path -LiteralPath $rcManifest) -and
     ((Get-Content -LiteralPath $rcManifest -Raw) -match '(?ms)^dl/rdcu-qemu-partial\.zip\t.*^dl/rdcu-release-partial\.zip\t') -and
     (Test-Path -LiteralPath (Join-Path $fx "out\dl\rdcu-release.zip")) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\rc\dl\rdcu-release.zip")))

Remove-Item -LiteralPath (Join-Path $fx "out\dl\rdcu-release-partial.zip")
$savedCut = $env:RDCU_DRIVERVER_DATE
$savedBootInputs = $env:RDCU_BOOT_INPUTS
try {
    $env:RDCU_DRIVERVER_DATE = "11/29/2026"
    $env:RDCU_BOOT_INPUTS = $null
    Test-Case "standalone full RC gives the BOOT inputs hint when its partial archive is missing" `
        (Invoke-Script $fx "rc-fixture.ps1" @("-MissingPartial")) "fail" `
        @("rdcu-release-partial.zip is missing", "pass the same -BootInputs or RDCU_BOOT_INPUTS")
} finally {
    $env:RDCU_DRIVERVER_DATE = $savedCut
    $env:RDCU_BOOT_INPUTS = $savedBootInputs
}

}
if (Select-CheckGroup 16) {
$fx = New-PkgFixture "pkg-test-missing" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
Remove-Item -LiteralPath (Join-Path $fx "out\class\uac1\rdcuuac1.sys")
Test-Case "a file of the test set missing from its build stops the packaging" (Invoke-Packages $fx) "fail" `
    @("USBDRV\test\uac1\98-me\rdcuuac1.sys: its source", "its INF names rdcuuac1.sys, which is not in the folder")
$fx = New-PkgFixture "pkg-test-notice" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
Write-Text (Join-Path $fx "out\class\uac1\rdcuuac1.inf") @("[Version]")
Test-Case "a test set INF without its notices stops the packaging" (Invoke-Packages $fx) "fail" `
    @("USBDRV\test\uac1\98-me\rdcuuac1.inf: no SPDX-License-Identifier line or no Copyright line")
# The storage and UAS payload is required now: a bridge file its build did
# not make stops every family that carries it (design record 0072, section
# 2.2).
$fx = New-PkgFixture "pkg-stor-missing" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
Remove-Item -LiteralPath (Join-Path $fx "out\class\msc\rdcumsio.pdr")
Test-Case "a storage bridge file missing from its build stops the packaging" (Invoke-Packages $fx) "fail" `
    @("98-me\rdcumsio.pdr: its source")
$fx = New-PkgFixture "pkg-stor-notice" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
Write-Text (Join-Path $fx "out\class\msc\rdcumsc.inf") @("[Version]")
Test-Case "a storage INF without its notices stops the packaging" (Invoke-Packages $fx) "fail" `
    @("98-me\rdcumsc.inf: out\class\msc\rdcumsc.inf carries no SPDX-License-Identifier line or no Copyright line")

$makePackages = Join-Path $fx "scripts/make-packages.ps1"
$retiredOutput = & {
    $ErrorActionPreference = "Continue"
    & $powershell -NoProfile -ExecutionPolicy Bypass -File $makePackages -Root $fx -Download external 2>&1 |
        ForEach-Object { "$_" }
}
Test-Case "make-packages refuses the retired external download argument" `
    @{ Code = $LASTEXITCODE; Output = (($retiredOutput -join "`n") -replace '\s+', ' ') } "fail" `
    @("Cannot validate argument on parameter 'Download'", '"external"', '"base"', "ParameterArgumentValidationError")

$packageAst = [System.Management.Automation.Language.Parser]::ParseFile(
    (Join-Path $repo "scripts/make-packages.ps1"), [ref]$null, [ref]$null)
$serialFunctions = $packageAst.FindAll({
    param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
        $node.Name -in @("Get-ClassSerialPaths", "Test-ClassSerialSet")
}, $false)
foreach ($serialFunction in $serialFunctions) {
    . ([scriptblock]::Create($serialFunction.Extent.Text))
}
. (Join-Path $repo "scripts/driverver.ps1")
$serialRelease = [version]"0.2.0.0"
$serialOldRelease = [version]"0.1.9.0"
foreach ($family in @("98-me", "nt-x86", "95")) {
    $members = @(Get-ClassSerialPaths $family)
    $serialFiles = @{}
    # Case count: 3
    Test-Fact "old release permits an absent $family serial set" (Test-ClassSerialSet $serialFiles $serialOldRelease $family)
    # Case count: 3
    Test-Fact "current release requires the $family serial set" (-not (Test-ClassSerialSet $serialFiles $serialRelease $family))
    $serialFiles[$members[0]] = @{}
    $serialFiles[$members[1]] = @{}
    # Case count: 3
    Test-Fact "old release permits the $family serial pair" (Test-ClassSerialSet $serialFiles $serialOldRelease $family)
    $serialFiles[$members[2]] = @{}
    # Case count: 3
    Test-Fact "the complete $family serial set is permitted" (Test-ClassSerialSet $serialFiles $serialRelease $family)
    foreach ($missing in $members) {
        $serialFiles.Remove($missing)
        # Case count: 9
        Test-Fact "the $family serial set requires $missing" (-not (Test-ClassSerialSet $serialFiles $serialRelease $family))
        $serialFiles[$missing] = @{}
    }
    $serialFiles.Remove($members[0])
    # Case count: 3
    Test-Fact "old release rejects $family companions without the main INF" (-not (Test-ClassSerialSet $serialFiles $serialOldRelease $family))
}
# The 64-bit set (task 8.16): whole or absent by the release's content, at
# either version; no pair or other part of it.
$members = @(Get-ClassSerialPaths "nt-x64")
Test-Fact "the 64-bit serial set has four members, the catalog last" (
    $members.Count -eq 4 -and $members[3] -ceq "USBDRV/serial/nt-x64/rdcuser.cat")
foreach ($version in @($serialRelease, $serialOldRelease)) {
    $serialFiles = @{}
    # Case count: 2
    Test-Fact "release $version permits an absent nt-x64 serial set" (Test-ClassSerialSet $serialFiles $version "nt-x64")
    foreach ($m in $members) { $serialFiles[$m] = @{} }
    # Case count: 2
    Test-Fact "release $version permits the complete nt-x64 serial set" (Test-ClassSerialSet $serialFiles $version "nt-x64")
    foreach ($missing in $members) {
        $serialFiles.Remove($missing)
        # Case count: 8
        Test-Fact "release $version refuses the nt-x64 serial set without $missing" (-not (Test-ClassSerialSet $serialFiles $version "nt-x64"))
        $serialFiles[$missing] = @{}
    }
    $serialFiles = @{ $members[0] = @{}; $members[1] = @{} }
    # Case count: 2
    Test-Fact "release $version refuses an nt-x64 serial pair" (-not (Test-ClassSerialSet $serialFiles $version "nt-x64"))
}

$releaseScopeDeny = [IO.File]::ReadAllText((Join-Path $repo "scripts/release-scope-deny.txt"))
foreach ($rel in @("USBDRV/audio/98-me/rdcuaud.sys", "USBDRV/audio/nt-x86/rdcuaud.sys",
                   "USBDRV/audio/nt-x64/rdcuaud.sys", "USBDRV/midi/nt-x64/rdcumidi.sys", "USBDRV/printer/98-me/rdcuprn.sys",
                   "USBDRV/printer/98-me/rdcuprmn.dll", "USBDRV/serial/nt-x86/rdcuser.sys",
                   "USBDRV/serial/98-me/rdcusrpd.vxd", "USBDRV/serial/nt-x86/rdcuserc.inf",
                   "USBDRV/serial/nt-x64/rdcuser.sys", "USBDRV/serial/nt-x64/rdcuser.cat")) {
    # Case count: 11
    Test-Fact "98-up permits released payload $rel" ($rel -notmatch $releaseScopeDeny)
}
foreach ($rel in @("winwdm/rdcumidi.sys", "98-me/rdcuprn.sys", "USBDRV/serial/nt-x64/rdcusrpd.vxd",
                   "nt-x86/rdcuaud.sys", "USBDRV/audio/nt-arm64/rdcuaud.sys",
                   "95/rdcuxhci.inf", "nt3-4/rdcuxhci.inf", "USBDRV/storage/95/rdcumsc.sys",
                   "USBDRV/serial/nt3-4/rdcuser.sys", "USBDRV/midi/95/rdcumd95.inf",
                   "backup/rdcumsiw.inf", "USBDRV/serial/nt-x86/rdcusrpd.vxd", "USBDRV/serial/95/rdcusrpd.vxd")) {
    # Case count: 13
    Test-Fact "98-up rejects misplaced legacy payload $rel" ($rel -match $releaseScopeDeny)
}

}
if (Select-CheckGroup 17) {
# A new file at the pin must be checked even without a local manifest row.
$inventoryFixture = New-Fixture "fd-download-inventory"
$pinRepo = Join-Path $inventoryFixture "fd"
$payload = Join-Path $inventoryFixture "download"
$pad = "gamepad/nt-x64/rdcupad.sys"
$audio = "audio/nt-x64/rdcuaud.sys"
$cerSource = "rdc-usb-function-drivers.cer"
$cerDest = "USBDRV/$cerSource"
. (Join-Path $repo "scripts/driverver.ps1")
Test-Fact "the release inventory places the shared certificate at $cerDest" `
    ((Get-ClassReleaseCertificatePath (Get-ClassReleaseFiles $script:ClassReleasePin)) -ceq $cerDest)
$trustSource = [IO.File]::ReadAllText((Join-Path $repo "src/installer/rdcu_inst_eng.c"))
$trustFiles = Get-ClassReleaseFiles $script:ClassReleasePin
Test-Fact "installer certificate and catalog digests match the release inventory" `
    (@(Test-InstallerClassTrustPins $trustSource $trustFiles).Count -eq 0)
$trustCatalogs = @("nt-x64/rdcuas.cat",
    "USBDRV/midi/nt-x64/rdcumidi.cat", "USBDRV/audio/nt-x64/rdcuaud.cat")
foreach ($rel in @($cerDest) + ($trustCatalogs | Where-Object { $trustFiles.ContainsKey($_) })) {
    $drift = $trustFiles.Clone()
    $drift[$rel] = @{ Hash = ('0' * 64); Source = $trustFiles[$rel].Source }
    $faults = @(Test-InstallerClassTrustPins $trustSource $drift)
    # Case count: 4
    Test-Fact "the installer trust check rejects digest drift for $rel" `
        ($faults.Count -eq 1 -and $faults[0].Contains($rel))
}
$certName = "FN_TRUST_CERT_SHA256"
$certDefinition = [regex]::Match($trustSource, "(?m)^#define ${certName}\b[^\r\n]*").Value
$missing = $trustFiles.Clone()
$missing.Remove($cerDest)
$faults = @(Test-InstallerClassTrustPins $trustSource $missing)
Test-Fact "the installer trust check rejects a missing release inventory row" `
    ($faults.Count -eq 1 -and $faults[0].Contains($cerDest))
$faults = @(Test-InstallerClassTrustPins ($trustSource.Replace($certDefinition, "")) $trustFiles)
Test-Fact "the installer trust check rejects a missing digest definition" `
    ($faults.Count -eq 1 -and $faults[0].Contains($certName))
$faults = @(Test-InstallerClassTrustPins ($trustSource + "`n" + $certDefinition) $trustFiles)
Test-Fact "the installer trust check rejects a duplicate digest definition" `
    ($faults.Count -eq 1 -and $faults[0].Contains($certName))
# Task 8.16: the 64-bit serial catalog's digest is the zero placeholder for a
# release without the set, and the release's digest for one with it. Both
# releases are made here, so the cases do not depend on which one is pinned.
$serialCatRel = "USBDRV/serial/nt-x64/rdcuser.cat"
$serialCatName = "FN_TRUST_SERIAL_CAT_SHA256"
$serialCatLine = [regex]::Match($trustSource, "(?m)^#define ${serialCatName}\b[^\r\n]*").Value
$serialDigest = "ab" * 32
$serialPinned = $trustSource.Replace($serialCatLine, "#define $serialCatName `"$serialDigest`"")
$serialBlank = $trustSource.Replace($serialCatLine, "#define $serialCatName `"$('0' * 64)`"")
$withSerial = $trustFiles.Clone()
$withSerial[$serialCatRel] = @{ Hash = $serialDigest; Source = "serial/nt-x64/rdcuser.cat" }
$withoutSerial = $trustFiles.Clone()
$withoutSerial.Remove($serialCatRel)
Test-Fact "the installer trust check accepts the serial catalog placeholder for a release without the set" (
    @(Test-InstallerClassTrustPins $serialBlank $withoutSerial).Count -eq 0)
$faults = @(Test-InstallerClassTrustPins $serialPinned $withoutSerial)
Test-Fact "the installer trust check rejects a serial catalog digest the release does not have" `
    ($faults.Count -eq 1 -and $faults[0].Contains("$serialCatName must be the zero placeholder"))
$faults = @(Test-InstallerClassTrustPins $serialBlank $withSerial)
Test-Fact "the installer trust check rejects the placeholder once the release has the serial catalog" `
    ($faults.Count -eq 1 -and $faults[0].Contains("$serialCatName must match $serialCatRel"))
Test-Fact "the installer trust check accepts the serial catalog digest of the release" `
    (@(Test-InstallerClassTrustPins $serialPinned $withSerial).Count -eq 0)
$serialRow = [regex]::Match($trustSource, '(?m)^[ \t]*\{ "rdcuser", [^\r\n]*').Value
$faults = @(Test-InstallerClassTrustPins ($trustSource.Replace($serialRow, "")) $trustFiles)
Test-Fact "the installer trust check rejects fnTrustRows without the serial row" `
    ($serialRow -ne "" -and $faults.Count -eq 1 -and $faults[0].Contains("fnTrustRows must use $serialCatName for rdcuser"))
$trustOperands = @(
    @{ Function = "fn_trust_add"; Name = $certName; Path = $cerDest; Operand = "$certName);" }
    @{ Function = "fn_catalog_signer"; Name = $certName; Path = $cerDest
       Operand = "inst_eq(digest, $certName)" }
    @{ Function = "fn_trust_needed"; Name = "FN_TRUST_UAS_CAT_SHA256"; Path = $trustCatalogs[0]
       Operand = "FN_TRUST_UAS_CAT_SHA256))" }
)
foreach ($use in $trustOperands) {
    $literal = '"' + $trustFiles[$use.Path].Hash + '"'
    $replaced = $trustSource.Replace($use.Operand, $use.Operand.Replace($use.Name, $literal))
    $faults = @(Test-InstallerClassTrustPins $replaced $trustFiles)
    # Case count: 3
    Test-Fact "the installer trust check rejects a digest literal in $($use.Function)" `
        ($faults.Count -eq 1 -and $faults[0].Contains($use.Function) -and $faults[0].Contains($use.Name))
}
$midiDigest = "FN_TRUST_MIDI_CAT_SHA256"
$literal = '"' + $trustFiles[$trustCatalogs[1]].Hash + '"'
$replaced = $trustSource.Replace("$midiDigest, INST_FN_MIDI", "$literal, INST_FN_MIDI")
$faults = @(Test-InstallerClassTrustPins $replaced $trustFiles)
Test-Fact "the installer trust check rejects a digest literal in fnTrustRows" `
    (@($faults | Where-Object { $_ -like "*fnTrustRows*$midiDigest*" }).Count -eq 1)
$withLiteral = $trustSource.Replace('static int fn_trust_needed(void)' + "`r`n{",
    'static int fn_trust_needed(void)' + "`r`n{" + "`r`n" + "    if (inst_eq(hash, $literal)) return 1;")
$faults = @(Test-InstallerClassTrustPins $withLiteral $trustFiles)
Test-Fact "the installer trust check rejects a second digest predicate" `
    ($faults.Count -eq 1 -and $faults[0].Contains("fn_trust_needed"))
$fdFiles = @{ $cerDest = @{ Source = $cerSource } }
$fixtureFiles = [ordered]@{
    $pad = "pinned pad"
    "uas/nt-x64/rdcuas.inf" = "pinned UAS INF"
    "uas/nt-x64/rdcuas.sys" = "pinned UAS image"
    "uas/nt-x64/rdcuas.cat" = "pinned UAS catalog"
    $audio = "pinned Audio"
    "tools/rdcucam.exe" = "viewer"
    $cerSource = "pinned certificate"
}
foreach ($rel in $fixtureFiles.Keys) {
    Write-Text (Join-Path $pinRepo "releases/$rel") @($fixtureFiles[$rel])
}
foreach ($rel in @("LICENSE", "LICENSE-docs.md", "MANIFEST.md", "README.md", "README.TXT", "release-notes.md")) {
    Write-Text (Join-Path $pinRepo "releases/$rel") @("function-driver release documentation")
}
[void](Invoke-FixtureGit $pinRepo @("init", "-q"))
[void](Invoke-FixtureGit $pinRepo @("-c", "core.autocrlf=false", "add", "-A"))
[void](Invoke-FixtureGit $pinRepo @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qm", "release fixture"))
$fixturePin = (Invoke-FixtureGit $pinRepo @("rev-parse", "HEAD")).Trim()
# The pin keeps a game pad file; the package carries none (design record 0288).
foreach ($rel in @($audio, "uas/nt-x64/rdcuas.inf", "uas/nt-x64/rdcuas.sys", "uas/nt-x64/rdcuas.cat")) {
    # The UAS set is in the family folder (design record 0072, section 2.2).
    $dest = if ($rel -like "uas/*") { $rel.Substring(4) } else { "USBDRV/$rel" }
    Write-Text (Join-Path $payload $dest) @($fixtureFiles[$rel])
}
foreach ($family in @("98-me", "nt-x86")) {
    Write-Text (Join-Path $payload "USBDRV/video/$family/rdcucam.exe") @($fixtureFiles["tools/rdcucam.exe"])
}
$cerPath = Join-Path $payload $cerDest
Write-Text $cerPath @($fixtureFiles[$cerSource])
$fdFiles[$cerDest].Hash = (Get-FileHash -LiteralPath $cerPath -Algorithm SHA256).Hash
Test-Fact "the function-driver inventory accepts exact signed release files" `
    (@(Test-ClassDownloadInventory $payload $pinRepo $fixturePin $fdFiles -CarriesUas $true).Count -eq 0)

# Exercise the entry-point gates with an existing but different class pin.
foreach ($script in @("make-packages.ps1", "sign-test.ps1", "check-driverver.ps1",
                      "driverver.ps1", "class-release-files.sha256")) {
    Copy-Item -LiteralPath (Join-Path $repo "scripts/$script") -Destination (Join-Path $inventoryFixture "scripts/$script")
}
Write-Text (Join-Path $inventoryFixture "src/wdm/class.commit") @($fixturePin)
$priorCut = $env:RDCU_DRIVERVER_DATE
try {
    $env:RDCU_DRIVERVER_DATE = "11/30/2026"
    $pinFault = "src/wdm/class.commit does not match the function-driver release inventory pin"
    Write-Text (Join-Path $inventoryFixture "out/pkg/release/nt-x86/rdcuxhci.inf") @(
        "[Version]", "DriverVer=11/30/2026,0.1.1.0")
    Test-Case "the staged DriverVer check rejects a different function-driver pin" `
        (Invoke-Script $inventoryFixture "check-driverver.ps1" @("-Release")) "fail" @($pinFault)
    Test-Case "release packaging rejects a different function-driver pin" `
        (Invoke-Script $inventoryFixture "make-packages.ps1" @("-Release", "-DownloadsOnly")) "fail" @($pinFault)
    $signOutput = & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $inventoryFixture "scripts/sign-test.ps1") -Release
    Test-Case "package signing rejects a different function-driver pin before signing" `
        @{ Code = $LASTEXITCODE; Output = (@($signOutput) -join "`n") } "fail" @($pinFault)
    $env:RDCU_DRIVERVER_DATE = $null
    $missingKey = Join-Path $inventoryFixture "absent-developer.pfx"
    $signOutput = & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $inventoryFixture "scripts/sign-test.ps1") -Pfx $missingKey
    Test-Case "development signing passes the pin gate with a different pin" `
        @{ Code = $LASTEXITCODE; Output = (@($signOutput) -join "`n") } "fail" @("no test key at") @($pinFault)

    # An invalid key stops after the complete signing plan, before any tool or
    # certificate-store write. Model the catalog left by an earlier pass.
    $fakeKey = Join-Path $runDir "developer-fixture.pfx"
    $fakePasswordFile = Join-Path $runDir "developer-fixture-password.txt"
    $fakeWdk = Join-Path $inventoryFixture "fixture-wdk"
    $signPackage = Join-Path $inventoryFixture "sign-package"
    Write-Text $fakeKey @("not a PFX")
    Write-Text $fakePasswordFile @("fixture")
    foreach ($tool in @("makecat.exe", "SignTool.exe")) {
        Write-Text (Join-Path $fakeWdk "bin/x86/$tool") @("fixture, never executed")
    }
    Write-Text (Join-Path $signPackage "nt-x64/rdcuxhci.inf") @("[Version]")
    Write-Text (Join-Path $signPackage "nt-x64/rdcuxhci.sys") @("fixture host driver")
    $signUas = Join-Path $signPackage "nt-x64"
    Write-Text (Join-Path $signUas "rdcuas.inf") @("[Version]", "CatalogFile=rdcuas.cat")
    Write-Text (Join-Path $signUas "rdcuas.cat") @("catalog from earlier development signing")
    $signOutput = & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $inventoryFixture "scripts/sign-test.ps1") `
        -Package $signPackage -Wdk $fakeWdk -Pfx $fakeKey -PasswordFile $fakePasswordFile
    Test-Case "development signing plans an existing catalog again with a different pin" `
        @{ Code = $LASTEXITCODE; Output = (@($signOutput) -join "`n") } "fail" @(
            "rdcuas.inf: nt-x64\rdcuas.cat over rdcuas.inf", "could not be opened")

    # The pinned signed UAS set in nt-x64\ beside rdcuxhci.inf keeps its
    # function-driver signature: the plan leaves it out, and holds it to the
    # pinned bytes (design record 0072, section 2.2).
    $pinnedSign = Join-Path $inventoryFixture "sign-pinned"
    $pinnedScripts = Join-Path $pinnedSign "scripts"
    New-Item -ItemType Directory -Path $pinnedScripts | Out-Null
    foreach ($script in @("sign-test.ps1", "driverver.ps1", "common.psm1")) {
        Copy-Item -LiteralPath (Join-Path $inventoryFixture "scripts/$script") -Destination (Join-Path $pinnedScripts $script)
    }
    Write-Text (Join-Path $pinnedSign "src/wdm/class.commit") @($fixturePin)
    $pinnedPackage = Join-Path $pinnedSign "pkg"
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuxhci.inf") @("[Version]", "CatalogFile=rdcuxhci.cat")
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuxhci.sys") @("fixture host driver")
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuas.inf") @("[Version]", "CatalogFile.NTamd64=rdcuas.cat", "[SourceDisksFiles]", "rdcuas.sys=1")
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuas.sys") @("pinned UAS image")
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuas.cat") @("pinned UAS catalog")
    Write-Text (Join-Path $pinnedPackage "USBDRV/$cerSource") @("pinned certificate")
    $pinnedRows = @("# Pin $fixturePin, releases/MANIFEST.md.")
    foreach ($rel in @("nt-x64/rdcuas.inf", "nt-x64/rdcuas.sys", "nt-x64/rdcuas.cat", "USBDRV/$cerSource")) {
        $hash = (Get-FileHash -LiteralPath (Join-Path $pinnedPackage $rel) -Algorithm SHA256).Hash.ToLowerInvariant()
        $source = if ($rel -like "USBDRV/*") { $cerSource } else { "uas/$rel" }
        $pinnedRows += "$hash  $rel  $source"
    }
    Write-Text (Join-Path $pinnedScripts "class-release-files.sha256") $pinnedRows
    $signOutput = & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $pinnedScripts "sign-test.ps1") `
        -Package $pinnedPackage -Wdk $fakeWdk -Pfx $fakeKey -PasswordFile $fakePasswordFile
    Test-Case "test signing leaves the pinned UAS set in nt-x64 out of its plan" `
        @{ Code = $LASTEXITCODE; Output = (@($signOutput) -join "`n") } "fail" @(
            "rdcuxhci.inf: nt-x64\rdcuxhci.cat over rdcuxhci.inf", "could not be opened") @(
            "rdcuas.inf: nt-x64\rdcuas.cat", "rdcuas.inf names", "rdcuas.cat is named by no INF")
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuas.sys") @("re-signed UAS image")
    # The refusal is a terminating error, written to stderr: read it as text.
    $savedPreference = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try {
        $signOutput = @(& $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $pinnedScripts "sign-test.ps1") `
            -Package $pinnedPackage -Wdk $fakeWdk -Pfx $fakeKey -PasswordFile $fakePasswordFile 2>&1 | ForEach-Object { "$_" })
    } finally { $ErrorActionPreference = $savedPreference }
    Test-Case "test signing refuses a changed pinned UAS image in nt-x64" `
        @{ Code = $LASTEXITCODE; Output = (@($signOutput) -join "`n") } "fail" @(
            "nt-x64/rdcuas.sys: bytes differ from the pinned function-driver release file") @("could not be opened")
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuas.sys") @("pinned UAS image")
    function Invoke-PinnedSign {
        $savedPreference = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        try {
            $out = @(& $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $pinnedScripts "sign-test.ps1") `
                -Package $pinnedPackage -Wdk $fakeWdk -Pfx $fakeKey -PasswordFile $fakePasswordFile 2>&1 | ForEach-Object { "$_" })
        } finally { $ErrorActionPreference = $savedPreference }
        return @{ Code = $LASTEXITCODE; Output = ($out -join "`n") }
    }
    # Another INF of nt-x64 may neither make the pinned catalog nor cover a
    # pinned file.
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuoth.inf") @("[Version]", "CatalogFile=rdcuas.cat")
    Test-Case "test signing refuses an INF that names the pinned UAS catalog" (Invoke-PinnedSign) "fail" @(
        "rdcuoth.inf names the catalog rdcuas.cat, a pinned function-driver file this signing must not write") @("could not be opened")
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuoth.inf") @("[Version]", "CatalogFile=rdcuoth.cat", "[SourceDisksFiles]", "rdcuas.sys=1")
    Test-Case "test signing refuses an INF whose catalog covers the pinned UAS image" (Invoke-PinnedSign) "fail" @(
        "rdcuoth.inf names rdcuas.sys in [SourceDisksFiles], a pinned function-driver file this signing must not cover") @("could not be opened")
    Remove-Item -LiteralPath (Join-Path $pinnedPackage "nt-x64/rdcuoth.inf")
    # The inventory holds all three rows or none.
    $fullRows = [IO.File]::ReadAllLines((Join-Path $pinnedScripts "class-release-files.sha256"))
    Write-Text (Join-Path $pinnedScripts "class-release-files.sha256") @($fullRows | Where-Object { $_ -notlike "*  nt-x64/rdcuas.cat  *" })
    Test-Case "test signing refuses a pinned UAS inventory without its catalog row" (Invoke-PinnedSign) "fail" @(
        "The pinned UAS inventory lacks the row nt-x64/rdcuas.cat") @("could not be opened")
    Write-Text (Join-Path $pinnedScripts "class-release-files.sha256") @($fullRows | Where-Object { $_ -notlike "*  nt-x64/rdcuas.*" })
    Test-Case "test signing refuses UAS files in nt-x64 that the pinned inventory does not name" (Invoke-PinnedSign) "fail" @(
        "The pinned UAS inventory lacks the row nt-x64/rdcuas.inf") @("could not be opened")
    Write-Text (Join-Path $pinnedScripts "class-release-files.sha256") $fullRows
    # A package whose installer carries UAS must carry the whole pinned set.
    Write-Text (Join-Path $pinnedSign "src/installer/rdcu_inst_parts.c") @("#define INST_CARRIES_UAS 1")
    foreach ($name in @("rdcuas.inf", "rdcuas.sys", "rdcuas.cat")) { Remove-Item -LiteralPath (Join-Path $pinnedPackage "nt-x64/$name") }
    Test-Case "test signing refuses a UAS package without the pinned set" (Invoke-PinnedSign) "fail" @(
        "nt-x64/rdcuas.cat: missing pinned function-driver release file") @("could not be opened")
    # Losing the rows and the files together still fails while UAS is carried.
    Write-Text (Join-Path $pinnedScripts "class-release-files.sha256") @($fullRows | Where-Object { $_ -notlike "*  nt-x64/rdcuas.*" })
    Test-Case "test signing refuses a UAS package with neither the pinned rows nor the set" (Invoke-PinnedSign) "fail" @(
        "The pinned UAS inventory lacks the row nt-x64/rdcuas.inf") @("could not be opened")
    # A package whose installer does not carry UAS and that holds none of it
    # needs no UAS rows.
    Write-Text (Join-Path $pinnedSign "src/installer/rdcu_inst_parts.c") @("#define INST_CARRIES_UAS 0")
    Test-Case "test signing needs no UAS rows for a package without UAS" (Invoke-PinnedSign) "fail" @(
        "could not be opened") @("lacks the row")
    # The UAS set's paths stay reserved in every plan: another INF may not
    # make rdcuas.cat there even when the package carries no UAS.
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuoth.inf") @("[Version]", "CatalogFile=rdcuas.cat")
    Test-Case "test signing reserves the UAS catalog in a package without UAS" (Invoke-PinnedSign) "fail" @(
        "rdcuoth.inf names the catalog rdcuas.cat, a pinned function-driver file this signing must not write") @("could not be opened")
    Remove-Item -LiteralPath (Join-Path $pinnedPackage "nt-x64/rdcuoth.inf")
    Write-Text (Join-Path $pinnedSign "src/installer/rdcu_inst_parts.c") @("#define INST_CARRIES_UAS 1")
    Write-Text (Join-Path $pinnedScripts "class-release-files.sha256") $fullRows
    # Task 8.16: the 64-bit serial set keeps the release's signature, as
    # audio's: left out of the plan with its pinned rows, refused without.
    # The pinned UAS set as first written, so only the serial set differs.
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuas.inf") @("[Version]", "CatalogFile.NTamd64=rdcuas.cat", "[SourceDisksFiles]", "rdcuas.sys=1")
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuas.sys") @("pinned UAS image")
    Write-Text (Join-Path $pinnedPackage "nt-x64/rdcuas.cat") @("pinned UAS catalog")
    $serialSign = Join-Path $pinnedPackage "USBDRV/serial/nt-x64"
    Write-Text (Join-Path $serialSign "rdcuser2.inf") @("[Version]", "CatalogFile.NTamd64=rdcuser.cat", "[SourceDisksFiles]", "rdcuser.sys=1")
    Write-Text (Join-Path $serialSign "rdcuser.sys") @("pinned serial image")
    Write-Text (Join-Path $serialSign "rdcuser.cat") @("pinned serial catalog")
    Test-Case "test signing refuses a 64-bit serial set without its pinned inventory" (Invoke-PinnedSign) "fail" @(
        "No pinned signature inventory for USBDRV\serial\nt-x64") @("could not be opened")
    $serialRows = foreach ($name in @("rdcuser2.inf", "rdcuser.sys", "rdcuser.cat")) {
        $hash = (Get-FileHash -LiteralPath (Join-Path $serialSign $name) -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  USBDRV/serial/nt-x64/$name  serial/nt-x64/$name"
    }
    Write-Text (Join-Path $pinnedScripts "class-release-files.sha256") (@($fullRows) + @($serialRows))
    Test-Case "test signing leaves the pinned 64-bit serial set out of its plan" (Invoke-PinnedSign) "fail" @(
        "could not be opened") @("rdcuser.cat over", "No pinned signature inventory")
    Remove-Item -LiteralPath (Join-Path $pinnedPackage "USBDRV/serial") -Recurse
    Write-Text (Join-Path $pinnedScripts "class-release-files.sha256") $fullRows
    # A copy of the set left in the earlier USBDRV folder is refused.
    foreach ($name in @("rdcuas.inf", "rdcuas.sys", "rdcuas.cat")) {
        Write-Text (Join-Path $pinnedPackage "nt-x64/$name") @($(if ($name -eq "rdcuas.inf") { "[Version]" } elseif ($name -eq "rdcuas.sys") { "pinned UAS image" } else { "pinned UAS catalog" }))
    }
    Write-Text (Join-Path $pinnedPackage "USBDRV/uas/nt-x64/rdcuas.sys") @("pinned UAS image")
    Test-Case "test signing refuses a UAS set left in USBDRV/uas/nt-x64" (Invoke-PinnedSign) "fail" @(
        "UAS files outside nt-x64's pinned set: USBDRV/uas/nt-x64/rdcuas.sys") @("could not be opened")
} finally {
    $env:RDCU_DRIVERVER_DATE = $priorCut
}

$driverVerFixture = New-Fixture "driverver-package-flavours"
$flavours = Join-Path $driverVerFixture "out/pkg"
New-Item -ItemType Directory -Path $flavours | Out-Null
Write-Text (Join-Path $driverVerFixture "src/wdm/class.commit") @($fixturePin)
Write-Text (Join-Path $driverVerFixture "src/installer/rdcu_inst_parts.c") @("#define INST_CARRIES_UAS 0")
$releaseInf = Join-Path $driverVerFixture "fixture.inf"
Write-Text $releaseInf @("[Version]", "DriverVer=11/30/2026,0.1.1.0")
$releaseInfHash = (Get-FileHash -LiteralPath $releaseInf -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Text (Join-Path $driverVerFixture "scripts/class-release-files.sha256") @(
    "# Pin $fixturePin, releases/MANIFEST.md.",
    "$releaseInfHash  nt-x86/rdcuflpn.inf  floppy/nt-x86/rdcuflpn.inf")
Test-Case "the staged DriverVer check requires a package flavour" `
    (Invoke-Script $driverVerFixture "check-driverver.ps1") "fail" @("no package flavour directories")
foreach ($flavour in @("release", "qemu")) {
    Write-Binary (Join-Path $flavours "$flavour/nt-x86/rdcuflpn.inf") ([IO.File]::ReadAllBytes($releaseInf))
}
Test-Case "the staged DriverVer check counts the pinned INFs compared across flavours" `
    (Invoke-Script $driverVerFixture "check-driverver.ps1") "pass" @(
        "2 pinned function-driver INF(s) matched across 2 package flavour(s)")

$script:classDownloadOmissions[$audio] = "fixture omission"
try {
    $faults = @(Test-ClassDownloadInventory $payload $pinRepo $fixturePin $fdFiles -CarriesUas $true)
    Test-Fact "the function-driver inventory rejects an omission for a carried Audio file" `
        ($faults.Count -eq 1 -and $faults[0] -like ("USBDRV/{0}: unneeded function-driver omission*" -f $audio))
} finally {
    $script:classDownloadOmissions.Remove($audio)
}

Write-Text (Join-Path $inventoryFixture "src/installer/rdcu_inst_parts.c") @("#define INST_CARRIES_UAS 0")
$uasFilesInPayload = @{}
foreach ($file in (Get-ChildItem -LiteralPath (Join-Path $payload "nt-x64") -File -Filter "rdcuas.*")) {
    $uasFilesInPayload[$file.FullName] = [IO.File]::ReadAllBytes($file.FullName)
    Remove-Item -LiteralPath $file.FullName
}
$carriesUasInFixture = Get-PackageUasPart $inventoryFixture
Test-Fact "the function-driver inventory accepts absent UAS files when the installer disables UAS" `
    (@(Test-ClassDownloadInventory $payload $pinRepo $fixturePin $fdFiles -CarriesUas $carriesUasInFixture).Count -eq 0)
foreach ($path in $uasFilesInPayload.Keys) { [IO.File]::WriteAllBytes($path, $uasFilesInPayload[$path]) }

$unmappedPaths = @("tools/newtool.exe", "audio/tools/newtool.exe")
foreach ($rel in $unmappedPaths) { Write-Text (Join-Path $pinRepo "releases/$rel") @("new tool") }
[void](Invoke-FixtureGit $pinRepo @("-c", "core.autocrlf=false", "add", "-A"))
[void](Invoke-FixtureGit $pinRepo @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qm", "unmapped release files"))
$unmappedPin = (Invoke-FixtureGit $pinRepo @("rev-parse", "HEAD")).Trim()
$faults = @(Test-ClassDownloadInventory $payload $pinRepo $unmappedPin $fdFiles -CarriesUas $true)
foreach ($rel in $unmappedPaths) {
    # Case count: 2
    Test-Fact "the function-driver inventory rejects a pinned file without a package destination: $rel" `
        ($faults.Count -eq $unmappedPaths.Count -and $faults -ccontains "No Windows package destination for releases/$rel")
    Remove-Item -LiteralPath (Join-Path $pinRepo "releases/$rel")
}

$stray = Join-Path $payload "USBDRV/$pad"
Write-Text $stray @($fixtureFiles[$pad])
Test-Fact "the function-driver inventory rejects a game pad file the package carries" `
    ((@(Test-ClassDownloadInventory $payload $pinRepo $fixturePin $fdFiles -CarriesUas $true) -join ' ') -match 'unneeded function-driver omission')
Remove-Item -LiteralPath $stray
foreach ($rel in @("USBDRV/$audio", $cerDest, "USBDRV/video/nt-x86/rdcucam.exe", "nt-x64/rdcuas.cat")) {
    $path = Join-Path $payload $rel
    $bytes = [IO.File]::ReadAllBytes($path)
    Remove-Item -LiteralPath $path
    if ($rel -eq $cerDest) {
        Test-Fact "the package rejects a missing function-driver certificate" `
            ((@(Test-ClassReleaseFiles $payload $fdFiles) -join ' ') -match 'missing pinned function-driver release file')
    }
    # Case count: 4
    Test-Fact "the function-driver inventory rejects missing $rel" `
        ((@(Test-ClassDownloadInventory $payload $pinRepo $fixturePin $fdFiles -CarriesUas $true) -join ' ') -match 'missing pinned function-driver release file')
    [IO.File]::WriteAllBytes($path, $bytes)
}
foreach ($rel in @("USBDRV/$audio", $cerDest, "nt-x64/rdcuas.inf",
                       "nt-x64/rdcuas.sys", "nt-x64/rdcuas.cat")) {
    $path = Join-Path $payload $rel
    $bytes = [IO.File]::ReadAllBytes($path)
    Write-Text $path @("altered")
    if ($rel -eq $cerDest) {
        Test-Fact "the package rejects a changed function-driver certificate" `
            ((@(Test-ClassReleaseFiles $payload $fdFiles) -join ' ') -match 'bytes differ from the pinned function-driver release file')
    }
    # Case count: 5
    Test-Fact "the function-driver inventory rejects changed $rel" `
        ((@(Test-ClassDownloadInventory $payload $pinRepo $fixturePin $fdFiles -CarriesUas $true) -join ' ') -match 'bytes differ from the pinned function-driver release blob')
    [IO.File]::WriteAllBytes($path, $bytes)
}
Test-Fact "the package accepts one copy of the pinned function-driver certificate" `
    (@(Test-ClassReleaseFiles $payload $fdFiles).Count -eq 0)
foreach ($rel in @("nt-x64/$cerSource", "BOOT/legacy/$cerSource", "USBDRV/copy.cer")) {
    $path = Join-Path $payload $rel
    Write-Text $path @($fixtureFiles[$cerSource])
    # Case count: 3
    Test-Fact "the package rejects an extra function-driver certificate at $rel" `
        ((@(Test-ClassReleaseFiles $payload $fdFiles) -join ' ') -match 'unexpected copy')
    # Case count: 3
    Test-Fact "the download inventory rejects an extra function-driver certificate at $rel" `
        ((@(Test-ClassDownloadInventory $payload $pinRepo $fixturePin $fdFiles -CarriesUas $true) -join ' ') -match 'unexpected copy')
    Remove-Item -LiteralPath $path
}
}
if (Select-CheckGroup 19) {
# The receipt follows the pin's tree even when the checkout and out folder
# contain a receipt from a later commit. The fixture supplies the FD scripts.
$fx = New-PkgFixture "pkg-storage-receipt" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys=1"))
$cls = "$fx-class"
$msOut = Join-Path $fx "out\class\msc"
$msPinPath = Join-Path $fx "src\wdm\class.commit"
$msValidator = Join-Path $cls "scripts\msboot-receipt.ps1"
$msNames = @("rdcumsc.sys", "rdcumsio.pdr", "rdcumsc.inf", "rdcumsio.inf", "RDCUMSBT.TXT")
Write-Text $msValidator @(
    'function Get-FixtureReceipt([string]$Dir, [string]$Revision) {',
    '    $rows = @("RDCU9XFD 1", "FD $Revision", "BRIDGE 0", "HANDOFF 0")',
    '    foreach ($name in @("RDCUMSC.SYS", "RDCUMSIO.PDR", "RDCUMSC.INF", "RDCUMSIO.INF")) {',
    '        $hash = (Get-FileHash -LiteralPath (Join-Path $Dir $name)).Hash.ToLowerInvariant()',
    '        $rows += "$name $hash"',
    '    }',
    '    ($rows -join "`r`n") + "`r`n"',
    '}',
    'function Confirm-MsBootReceipt([string]$Dir, [string]$Revision) {',
    '    $actual = [IO.File]::ReadAllText((Join-Path $Dir "RDCUMSBT.TXT"))',
    '    if ($actual -cne (Get-FixtureReceipt $Dir $Revision)) { throw "fixture receipt mismatch" }',
    '    Write-Host "fixture receipt checked in $Dir"',
    '}'
)
$fixtureX86 = Join-Path $cls "fixture-ms\x86"
[void](New-Item -ItemType Directory -Path $fixtureX86 -Force)
foreach ($name in $msNames[0..3]) {
    Copy-Item -LiteralPath (Join-Path $msOut $name) -Destination $fixtureX86
}
Write-Text (Join-Path $cls "fixture-ms\amd64\rdcumsc.sys") @("amd64 storage image")
Write-Text (Join-Path $cls "scripts\build-test.ps1") @(
    'param([string]$Msvc, [string]$Ddk, [string]$Out)',
    '[void](New-Item -ItemType Directory -Force -Path $Out)',
    'Set-Content -LiteralPath (Join-Path $Out "rdcuuac1.sys") -Value "fixture" -Encoding ASCII',
    'Set-Content -LiteralPath (Join-Path $Out "rdcuuac1.inf") -Value @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) fixture", "[Version]", ''Signature="$Chicago$"'') -Encoding ASCII'
)
Write-Text (Join-Path $cls "src\test\audio\uac1\README.TXT") @("fixture")
foreach ($name in @("rdcuuac1.imports", "rdcumsc.imports", "rdcumsc.amd64.imports")) {
    Write-Text (Join-Path $cls "scripts\imports\$name") @("fixture")
}
Copy-Item -LiteralPath (Join-Path $repo "scripts\build-class.ps1") -Destination (Join-Path $fx "scripts")
Write-Text (Join-Path $fx "scripts\check-wwinf.ps1") @('param([string]$Root)', 'exit 0')
$msWinInf = Join-Path $fx "src\wdm\class\rdcumscw.inf"
$msWinLines = @(Get-Content -LiteralPath (Join-Path $msOut "rdcumscw.inf"))
Write-Text $msWinInf ($msWinLines[0..2] + @("DriverVer=@DRIVERVER_DATE@,0.1.0.0") + $msWinLines[3..4])
Write-Text (Join-Path $fx "src\wdm\class\rdcumsiw.inf") @("[Version]", "DriverVer=@DRIVERVER_DATE@,0.1.0.0")
$msBuildArgs = @("-ClassDir", $cls)
Write-Text (Join-Path $cls "scripts\build-msfe.ps1") @(
    '[CmdletBinding()]',
    'param([string]$Msvc, [string]$Ddk, [string]$Ddk98, [string]$CoreDir, [string]$Wdk, [string]$Out)',
    'foreach ($name in @("x86\rdcumsc.sys", "x86\rdcumsio.pdr", "amd64\rdcumsc.sys")) {',
    '    $target = Join-Path $Out $name',
    '    [void](New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target))',
    '    Copy-Item -LiteralPath (Join-Path $PSScriptRoot "..\fixture-ms\$name") -Destination $target',
    '}'
)
$msSource = Join-Path $cls "src\basic\storage"
Write-Text (Join-Path $msSource "rdcumsc.inf") @(Get-Content -LiteralPath (Join-Path $fixtureX86 "rdcumsc.inf"))
$msIoLines = @(Get-Content -LiteralPath (Join-Path $fixtureX86 "rdcumsio.inf"))
Write-Text (Join-Path $msSource "rdcumsio.inf") ($msIoLines[0..2] + @("DriverVer=@DRIVERVER_DATE@,0.1.0.0") + $msIoLines[3..4])
# Keep the validator in the checkout but outside the old pin's tree.
[void](Invoke-FixtureGit $cls @("add", "--", "fixture-ms", "scripts/build-msfe.ps1", "scripts/build-test.ps1", "scripts/imports", "src"))
[void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qm", "storage fixture without receipt"))
$msOldPin = (Invoke-FixtureGit $cls @("rev-parse", "HEAD")).Trim()
Write-Text $msPinPath @($msOldPin)
$msReceipt = Join-Path $msOut "RDCUMSBT.TXT"
$msRel = "98-me/RDCUMSBT.TXT"
$msDownload = Join-Path $fx "out\dl\base\release"
. (Join-Path $fx "scripts\driverver.ps1")
$msDate = Get-DriverVerDate
# The fake host build and the class build must use the same DriverVer date.
$msHostInf = Join-Path $fx "out\wdm\x86\release\rdcuxhci.inf"
$msHostText = [IO.File]::ReadAllText($msHostInf)
[IO.File]::WriteAllText($msHostInf, (Set-DriverVerDate $msHostText $msDate), [Text.Encoding]::ASCII)
Write-Text $msReceipt @("stale receipt")
Test-Case "class build at the older pin stages storage without requesting a receipt" (Invoke-Script $fx "build-class.ps1" $msBuildArgs) "pass" @("storage INFs and rdcumscw.inf and rdcumsiw.inf, of rdc-usb-function-drivers at $msOldPin")
foreach ($rel in @("rdcumsc.sys", "rdcumsio.pdr", "amd64\rdcumsc.sys")) {
    $builtRel = if ($rel -like "amd64\*") { $rel } else { "x86\$rel" }
    $built = (Get-FileHash -LiteralPath (Join-Path $cls "fixture-ms\$builtRel")).Hash
    $staged = (Get-FileHash -LiteralPath (Join-Path $msOut $rel)).Hash
    # Case count: 3
    Test-Fact "older build stages the built $rel" ($staged -eq $built)
}
Test-Fact "older build keeps rdcumsc.inf bytes" (
    (Get-FileHash -LiteralPath (Join-Path $msSource "rdcumsc.inf")).Hash -eq
    (Get-FileHash -LiteralPath (Join-Path $msOut "rdcumsc.inf")).Hash)
foreach ($name in @("rdcumsio.inf", "rdcumscw.inf", "rdcumsiw.inf")) {
    $lines = @(Get-Content -LiteralPath (Join-Path $msOut $name))
    # Case count: 3
    Test-Fact "older build stamps $name" ($lines -ccontains "DriverVer=$msDate,0.1.0.0")
}
Test-Fact "older build omits the storage receipt" (-not (Test-Path -LiteralPath $msReceipt))
Test-Case "storage package accepts the older build without a receipt" (Invoke-Packages $fx) "pass"
foreach ($name in $msNames[0..3]) {
    # Case count: 4
    Test-Fact "older package includes 98-me/$name" (Test-Path -LiteralPath (Join-Path $msDownload "98-me/$name") -PathType Leaf)
}
Test-Fact "older build packages without a storage receipt" (-not (Test-Path -LiteralPath (Join-Path $msDownload $msRel)))

Write-Text (Join-Path $cls "scripts\build-msfe.ps1") @(
    'param([string]$Msvc, [string]$Ddk, [string]$Ddk98, [string]$CoreDir, [string]$Wdk, [string]$Out, [switch]$BootReceipt)',
    'if (!$BootReceipt) { throw "expected -BootReceipt" }',
    '[void](New-Item -ItemType Directory -Force -Path $Out)',
    'Copy-Item -Path (Join-Path $PSScriptRoot "..\fixture-ms\*") -Destination $Out -Recurse',
    '. (Join-Path $PSScriptRoot "msboot-receipt.ps1")',
    '$pin = (& git -C $PSScriptRoot rev-parse HEAD).Trim()',
    'if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }',
    '$x86 = Join-Path $Out "x86"',
    '[IO.File]::WriteAllText((Join-Path $x86 "RDCUMSBT.TXT"), (Get-FixtureReceipt $x86 $pin), [Text.Encoding]::ASCII)'
)
[void](Invoke-FixtureGit $cls @("add", "-A"))
[void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qm", "receipt fixture"))
$msNewPin = (Invoke-FixtureGit $cls @("rev-parse", "HEAD")).Trim()
Write-Text $msReceipt @("stale receipt")
Test-Case "storage package uses the older pin's tree despite a receipt in the checkout and output" (Invoke-Packages $fx) "pass"
Test-Fact "older pin omits the storage receipt" (-not (Test-Path -LiteralPath (Join-Path $msDownload $msRel)))

Write-Text $msPinPath @($msNewPin)
Test-Case "class build stages and checks the storage receipt" (Invoke-Script $fx "build-class.ps1" $msBuildArgs) "pass" @("fixture receipt checked in $msOut")
Test-Case "storage package checks the copied receipt" (Invoke-Packages $fx) "pass" @("fixture receipt checked in $(Join-Path $fx 'out\pkg\release\98-me')")
$msSums = @(Get-Content -LiteralPath (Join-Path $msDownload "SHA256.TXT"))
foreach ($name in $msNames) {
    $rel = "98-me/$name"
    $built = (Get-FileHash -LiteralPath (Join-Path $fx "obj\class\msc\x86\$name")).Hash
    $staged = (Get-FileHash -LiteralPath (Join-Path $msOut $name)).Hash
    $download = (Get-FileHash -LiteralPath (Join-Path $msDownload $rel)).Hash
    # Case count: 5
    Test-Fact "$rel keeps the FD build bytes and is summed" ($built -eq $staged -and $staged -eq $download -and
        $msSums -ccontains "$($download.ToLowerInvariant())  $rel")
}
Test-Fact "receipt is only in the 98-me family" (@(Get-ChildItem -LiteralPath $msDownload -Recurse -File -Filter "RDCUMSBT.TXT").Count -eq 1)
Remove-Item -LiteralPath $msReceipt
Test-Case "receipt-capable pin requires the storage receipt" (Invoke-Packages $fx) "fail" @("98-me storage boot receipt")
Write-Text $msReceipt @("wrong receipt")
Test-Case "storage package refuses a receipt that fails validation" (Invoke-Packages $fx) "fail" @("fixture receipt mismatch")
Add-Content -LiteralPath $msValidator -Encoding ASCII -Value "# changed validator"
Test-Case "storage package refuses a validator that differs from the pin" (Invoke-Packages $fx) "fail" @("scripts/msboot-receipt.ps1 differs from the class pin")
[void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qam", "different validator"))
$msOtherHead = (Invoke-FixtureGit $cls @("rev-parse", "HEAD")).Trim()
Test-Case "class build identifies a checkout at the wrong revision" (Invoke-Script $fx "build-class.ps1" $msBuildArgs) "fail" @("requires the class checkout at pin $msNewPin (HEAD is $msOtherHead)")

}
if (Select-CheckGroup 20) {
# Exercise the UAS script rewrite without running the real FD toolchain.
$fx = New-Fixture "class-uas-include"
$cls = Join-Path $fx "fixture's class"
New-Item -ItemType Directory -Path $cls | Out-Null
[void](Invoke-FixtureGit $cls @("init", "-q"))
Write-Text (Join-Path $cls ".gitattributes") @("*.ps1 text eol=crlf")
Write-Text (Join-Path $cls "scripts\build-test.ps1") @(
    'param([string]$Msvc, [string]$Ddk, [string]$Out)',
    '[void](New-Item -ItemType Directory -Force -Path $Out)',
    'foreach ($name in @("rdcuuac1.sys", "rdcuuac1.inf")) {',
    '    Set-Content -LiteralPath (Join-Path $Out $name) "fixture" -Encoding ASCII',
    '}'
)
Write-Text (Join-Path $cls "src\test\audio\uac1\README.TXT") @("fixture")
foreach ($name in @("rdcuuac1.imports", "rdcuas.imports", "rdcuas.amd64.imports")) {
    Write-Text (Join-Path $cls "scripts\imports\$name") @("fixture")
}
foreach ($name in @("rdcuas.inf", "rdcuasio.inf")) {
    Write-Text (Join-Path $cls "src\basic\uas\$name") @("[Version]", "DriverVer=@DRIVERVER_DATE@,0.1.0.0")
}
Write-Text (Join-Path $cls "src\include\fixture.h") @("fixture header")
$uaRel = "scripts/build-uasfe.ps1"
$uaScript = Join-Path $cls $uaRel
Write-Text $uaScript @(
    'param([string]$Msvc, [string]$Ddk, [string]$Ddk98, [string]$Wdk, [string]$Out)',
    '$ErrorActionPreference = "Stop"',
    '$header = Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "..\src\include\fixture.h")',
    '$Inc = Split-Path -Parent $header.Path',
    '$Storage = "fixture-storage"',
    '$flags = @("/I$Storage", "/DRDCUMS_IB_UAS")',
    'foreach ($arch in @("x86", "amd64")) {',
    '    $dir = (New-Item -ItemType Directory -Force -Path (Join-Path $Out $arch)).FullName',
    '    Set-Content -LiteralPath (Join-Path $dir "rdcuas.sys") "fixture" -Encoding ASCII',
    '}',
    'Set-Content -LiteralPath (Join-Path $Out "x86\rdcuasio.pdr") $flags -Encoding ASCII',
    'Write-Host "UAS fixture ran from $PSCommandPath"'
)
$uaPinFile = Join-Path $fx "src\wdm\class.commit"
[void](Invoke-FixtureGit $cls @("add", "-A"))
[void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qm", "UAS fixture"))
$uaPin = Invoke-FixtureGit $cls @("rev-parse", "HEAD")
$uaBlob = Invoke-FixtureGit $cls @("rev-parse", ($uaPin + ":" + $uaRel))
Write-Text $uaPinFile @($uaPin)
Write-Text (Join-Path $fx "scripts\check-wwinf.ps1") @('param([string]$Root)', 'exit 0')

# Substitute only the blob identity in the fixture's copy of the wrapper.
# Git supplies the pinned and on-disk identities with the usual CRLF filter.
$uaBuild = Join-Path $fx "scripts\build-class.ps1"
$uaWrapper = [IO.File]::ReadAllText((Join-Path $repo "scripts\build-class.ps1"))
[IO.File]::WriteAllText($uaBuild, $uaWrapper.Replace("9300b9aed76ff0bf272967e11df6df0715c31510", $uaBlob), [Text.Encoding]::ASCII)
$uaArgs = @("-ClassDir", $cls)
$uaCopy = Join-Path $fx "obj\basic\uas\build-uasfe-pin.ps1"
$uaPdr = Join-Path $fx "out\basic\uas\rdcuasio.pdr"
$uaOriginalHash = (Get-FileHash -LiteralPath $uaScript).Hash
$uaResult = Invoke-Script $fx "build-class.ps1" $uaArgs
Test-Case "class build uses a generated UAS script for the affected blob" $uaResult "pass" @("UAS fixture ran from $uaCopy")
$uaFlags = @("/Ifixture-storage", "/I$(Join-Path $cls 'src\include')", "/DRDCUMS_IB_UAS")
Test-Fact "patched UAS compile uses the FD include directory" (
    (Test-Path -LiteralPath $uaPdr -PathType Leaf) -and
    ((Get-Content -LiteralPath $uaPdr) -join "|") -ceq ($uaFlags -join "|"))
Test-Fact "UAS rewrite leaves the class checkout bytes intact" (
    (Get-FileHash -LiteralPath $uaScript).Hash -ceq $uaOriginalHash)

Add-Content -LiteralPath $uaScript -Value "# different blob" -Encoding ASCII
$uaResult = Invoke-Script $fx "build-class.ps1" $uaArgs
Test-Case "class build refuses a working-tree edit of the affected UAS script" $uaResult "fail" @("The UAS build script must match the pin") @("UAS fixture ran")
[void](New-Item -ItemType Directory -Path (Join-Path $cls "src\class"))
[void](Invoke-FixtureGit $cls @("mv", "src/basic/uas", "src/class/uas"))
[void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qam", "legacy UAS layout and different build script"))
Write-Text $uaPinFile @(Invoke-FixtureGit $cls @("rev-parse", "HEAD"))
$uaResult = Invoke-Script $fx "build-class.ps1" $uaArgs
Test-Case "class build executes another pinned UAS blob directly and reads the legacy INF folder" $uaResult "pass" @("UAS fixture ran from $uaScript")
Test-Fact "different UAS blob leaves no generated script" (-not (Test-Path -LiteralPath $uaCopy))

# Build and package Audio from pins before and after it was published.
$audioFx = New-PkgFixture "pkg-release-offers" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys=1"))
$audioClass = "$audioFx-class"
$fakePin = (Invoke-FixtureGit $audioClass @("rev-parse", "HEAD")).Trim()
$fixtureInventory = Join-Path $audioFx "scripts/class-release-files.sha256"
$audioOffer = "audio/nt-x64/rdcuaud.cat"
$midiOffer = "midi/nt-x86/rdcumidi.inf"
$rows = foreach ($offer in @($audioOffer, $midiOffer)) {
    "$('0' * 64)  USBDRV/$offer  $offer"
}
Write-Text $fixtureInventory (@("# Pin $fakePin, releases/MANIFEST.md.") + $rows)
Test-Case "base packaging requires the pinned Audio tree" (Invoke-Packages $audioFx) "fail" @("lacks releases/$audioOffer")
$releaseArgs = @("-Release", "-DownloadsOnly", "-Flavour", "release", "-ReleaseScope", "98-up", "-ClassDir", $audioClass)
$savedAudioDate = $env:RDCU_DRIVERVER_DATE
try {
    $env:RDCU_DRIVERVER_DATE = "01/02/2026"
    Test-Case "release download assembly requires the pinned Audio tree" (Invoke-Script $audioFx "make-packages.ps1" $releaseArgs) "fail" @("lacks releases/$audioOffer")
} finally {
    $env:RDCU_DRIVERVER_DATE = $savedAudioDate
}
Write-Text (Join-Path $audioClass "releases/$audioOffer") @("fixture catalog")
[void](Invoke-FixtureGit $audioClass @("add", "-A"))
[void](Invoke-FixtureGit $audioClass @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qm", "publish Audio"))
$newPin = (Invoke-FixtureGit $audioClass @("rev-parse", "HEAD")).Trim()
Write-Text $fixtureInventory (@("# Pin $newPin, releases/MANIFEST.md.") + $rows)
Write-Text (Join-Path $audioFx "src/wdm/class.commit") @($newPin)
Test-Case "base packaging requires the other pinned offer trees" (Invoke-Packages $audioFx) "fail" @("lacks releases/$midiOffer")

# Task 8.16: the 64-bit serial set is carried whole or not at all, by the
# pinned release's own content, at any Windows version.
$serFx = New-PkgFixture "pkg-serial-x64" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys=1"))
$serClass = "$serFx-class"
$serPkg = Join-Path $serFx "out\pkg\release\USBDRV\serial\nt-x64"
Set-FixtureReleasePin $serFx
Test-Case "a release before the 64-bit serial set still packages" (Invoke-Packages $serFx) "pass" @("out\pkg\release: 98-me, nt-x86, nt-x64, 95, nt3-4,")
Test-Fact "a release before the 64-bit serial set gives no USBDRV\serial\nt-x64" (-not (Test-Path -LiteralPath $serPkg))
$serHead = @([IO.File]::ReadAllLines((Join-Path $serFx "scripts/class-release-files.sha256")) | Where-Object { -not $_.StartsWith("# Pin ") })
# A release that has INFs has every offered INF: the class INFs this
# package carries are published with the serial set, as a release does.
$serPkgRoot = Join-Path $serFx "out\pkg\release"
$serOthers = @(Get-ChildItem -LiteralPath (Join-Path $serPkgRoot "USBDRV") -Recurse -File -Filter "*.inf" |
    ForEach-Object { $_.FullName.Substring($serPkgRoot.Length + 1).Replace('\', '/') })
foreach ($rel in $serOthers) {
    $to = Join-Path $serClass ("releases/" + $rel.Substring("USBDRV/".Length))
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $to) | Out-Null
    Copy-Item -LiteralPath (Join-Path $serPkgRoot $rel) -Destination $to
}
$serAll = @("rdcuser2.inf", "rdcuser.sys", "rdcuserc.inf", "rdcuser.cat")
function Publish-SerialX64([string[]]$Names) {
    # The release blobs are the bytes the package carries.
    Write-Text (Join-Path $serClass ".gitattributes") @("releases/** -text")
    $dir = Join-Path $serClass "releases/serial/nt-x64"
    if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
    foreach ($n in $Names) {
        $body = if ($n -like "*.inf") {
            @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]",
              'Signature="$Windows NT$"', "CatalogFile.NTamd64=rdcuser.cat", "[SourceDisksNames]", '1 = "disk",,,',
              "[SourceDisksFiles]", "rdcuser.sys=1", "; $n")
        } else { @("fixture $n") }
        Write-Text (Join-Path $dir $n) $body
    }
    $null = Invoke-FixtureGit $serClass @("add", "-A")
    $null = Invoke-FixtureGit $serClass @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid",
        "commit", "-q", "--allow-empty", "-m", "serial x64: $($Names -join ' ')")
    $pin = (Invoke-FixtureGit $serClass @("rev-parse", "HEAD")).Trim()
    Write-Text (Join-Path $serFx "src/wdm/class.commit") @($pin)
    $rows = foreach ($n in $Names) {
        $hash = (Get-FileHash -LiteralPath (Join-Path $dir $n) -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  USBDRV/serial/nt-x64/$n  serial/nt-x64/$n"
    }
    $rows = @($rows) + @(foreach ($rel in $serOthers) {
        $source = $rel.Substring("USBDRV/".Length)
        $hash = (Get-FileHash -LiteralPath (Join-Path $serClass "releases/$source") -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  $rel  $source"
    })
    Write-Text (Join-Path $serFx "scripts/class-release-files.sha256") (@($serHead[0], "# Pin $pin, releases/MANIFEST.md.") + @($serHead | Select-Object -Skip 1) + @($rows))
}
Publish-SerialX64 $serAll
Test-Case "a release with the 64-bit serial set packages it in USBDRV\serial\nt-x64" (Invoke-Packages $serFx) "pass" @(
    "USBDRV\serial\nt-x64\rdcuser.cat", "rdc-usb-function-drivers releases/serial/nt-x64/rdcuser.cat, release set")
$serCopied = @($serAll | Where-Object {
    $from = Join-Path $serClass "releases/serial/nt-x64/$_"
    $to = Join-Path $serPkg $_
    (Test-Path -LiteralPath $to -PathType Leaf) -and (Get-FileHash -LiteralPath $to).Hash -eq (Get-FileHash -LiteralPath $from).Hash
})
Test-Fact "the 64-bit serial set, its catalog included, keeps the release's bytes" ($serCopied.Count -eq 4)
foreach ($missing in $serAll) {
    Publish-SerialX64 @($serAll | Where-Object { $_ -ne $missing })
    # Case count: 4
    Test-Case "a 64-bit serial set without $missing stops the packaging" (Invoke-Packages $serFx) "fail" @(
        "serial/nt-x64: invalid serial set (rdcuser2.inf, rdcuser.sys, rdcuserc.inf, rdcuser.cat)")
}
Publish-SerialX64 @("rdcuser2.inf")
Test-Case "a 64-bit serial set of its INF alone stops the packaging" (Invoke-Packages $serFx) "fail" @(
    "serial/nt-x64: invalid serial set")


}
if (Select-CheckGroup 21) {
$fx = New-PkgFixture "pkg-video" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys=1"))
$cls = "$fx-class"
$vdBuildArgs = @("-ClassDir", $cls)
$vdOut = Join-Path $fx "out\class\video"
Copy-Item -LiteralPath (Join-Path $repo "scripts\build-class.ps1") -Destination (Join-Path $fx "scripts")
Write-Text (Join-Path $fx "scripts\check-wwinf.ps1") @('param([string]$Root)', 'exit 0')
Write-Text (Join-Path $fx "src\wdm\class\rdcuvdu.inf") (Get-Content -LiteralPath (Join-Path $repo "src\wdm\class\rdcuvdu.inf"))
Write-PreSerialVersionHeader $fx
# The fake host build and the class build must use the same DriverVer date.
$vdHostInf = Join-Path $fx "out\wdm\x86\release\rdcuxhci.inf"
$vdHostText = [IO.File]::ReadAllText($vdHostInf)
[IO.File]::WriteAllText($vdHostInf, (Set-DriverVerDate $vdHostText (Get-DriverVerDate)), [Text.Encoding]::ASCII)
Write-Text (Join-Path $cls "scripts\build-test.ps1") @(
    'param([string]$Msvc, [string]$Ddk, [string]$Out)',
    '[void](New-Item -ItemType Directory -Force -Path $Out)',
    'Set-Content -LiteralPath (Join-Path $Out "rdcuuac1.sys") "fixture"',
    'Set-Content -LiteralPath (Join-Path $Out "rdcuuac1.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) fixture", "[Version]", ''Signature="$Chicago$"'') -Encoding ASCII'
)
Write-Text (Join-Path $cls "src\test\audio\uac1\README.TXT") @("fixture")
foreach ($name in @("rdcuuac1.imports", "rdcuvdu.imports")) {
    Write-Text (Join-Path $cls "scripts\imports\$name") @("fixture")
}
# Keep the import directory identical across pins to isolate the script gate.
Write-Text (Join-Path $cls "scripts\imports\rdcucam.imports") @("kernel32.dll!ExitProcess")
Write-Binary (Join-Path $cls "viewer-fixture.pe") (New-PeFixture "x86" @(@{ Module = "kernel32.dll"; Names = @("ExitProcess") }))
Write-Text (Join-Path $cls "scripts\build-video.ps1") @(
    'param([string]$Msvc, [string]$Ddk, [string]$Out)',
    '$x86 = (New-Item -ItemType Directory -Force -Path (Join-Path $Out "x86")).FullName',
    'Set-Content -LiteralPath (Join-Path $x86 "rdcuvdu.sys") "fixture video"',
    '$viewer = Join-Path $PSScriptRoot "build-viewer.ps1"',
    'if (Test-Path -LiteralPath $viewer) { & $viewer -Out $Out }'
)
[void](Invoke-FixtureGit $cls @("add", "-A"))
[void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qm", "video fixture"))
$vdOldPin = (Invoke-FixtureGit $cls @("rev-parse", "HEAD")).Trim()
Write-Text (Join-Path $fx "src\wdm\class.commit") @($vdOldPin)

# The class builds clear the unrelated storage output supplied by the package fixture.
$vdStorage = Join-Path $fx "out\class\msc"
$vdSavedStorage = Join-Path $fx "fixture-msc"
Move-Item -LiteralPath $vdStorage -Destination $vdSavedStorage
Test-Case "class build stages the webcam driver at a pin without a viewer" (Invoke-Script $fx "build-class.ps1" $vdBuildArgs) "pass" @("out\class\video: rdcuvdu.sys")
Move-Item -LiteralPath $vdSavedStorage -Destination $vdStorage
$vdRels = @("USBDRV\video\98-me", "USBDRV\video\nt-x86")
$vdPkg = Join-Path $fx "out\pkg\release"
Test-Case "packaging carries the webcam driver without a viewer" (Invoke-Packages $fx) "pass" `
    @("USBDRV\video\98-me\rdcuvdu.inf", "USBDRV\video\98-me\rdcuvdu.sys", "USBDRV\video\nt-x86\rdcuvdu.inf", "USBDRV\video\nt-x86\rdcuvdu.sys") @("rdcucam.exe")
Test-Fact "offered files never appear in ordinary family folders" (
    @(Get-ChildItem -LiteralPath $vdPkg -Recurse -File | Where-Object {
        $_.Name -match '^rdcu(flp[9m]|prnm|ptpm|cdcm?|rnds|rtsm|vdu|uac1)\.' -and
        -not $_.FullName.StartsWith((Join-Path $vdPkg "USBDRV") + "\")
    }).Count -eq 0)
Test-Fact "the webcam offer contains both its INF and SourceDisksFiles image" (
    (Test-Path -LiteralPath (Join-Path $vdPkg "USBDRV\video\98-me\rdcuvdu.inf") -PathType Leaf) -and
    (Test-Path -LiteralPath (Join-Path $vdPkg "USBDRV\video\98-me\rdcuvdu.sys") -PathType Leaf))
Test-Fact "the driver-only package has no viewer" (@(Get-ChildItem -LiteralPath $vdPkg -Recurse -File -Filter "rdcucam.exe").Count -eq 0)

$vdViewerScript = Join-Path $cls "scripts\build-viewer.ps1"
Write-Text $vdViewerScript @(
    'param([string]$Out)',
    'Copy-Item -LiteralPath (Join-Path $PSScriptRoot "..\viewer-fixture.pe") -Destination (Join-Path $Out "x86\rdcucam.exe")'
)
[void](Invoke-FixtureGit $cls @("add", "scripts/build-viewer.ps1"))
[void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qm", "viewer fixture"))
$vdViewerPin = (Invoke-FixtureGit $cls @("rev-parse", "HEAD")).Trim()
$vdPinnedArgs = $vdBuildArgs + @("-ClassCommit", $vdViewerPin)
$vdExe = Join-Path $vdOut "rdcucam.exe"

Move-Item -LiteralPath $vdStorage -Destination $vdSavedStorage
Test-Case "class build stages the viewer selected by the pin" (Invoke-Script $fx "build-class.ps1" $vdPinnedArgs) "pass" @("out\class\video\rdcucam.exe")
Move-Item -LiteralPath $vdSavedStorage -Destination $vdStorage
$vdHash = if (Test-Path -LiteralPath $vdExe -PathType Leaf) { (Get-FileHash -LiteralPath $vdExe).Hash.ToLowerInvariant() } else { "" }
Test-Fact "class build keeps the viewer build bytes" ($vdHash -and $vdHash -eq (Get-FileHash -LiteralPath (Join-Path $fx "obj\class\video\x86\rdcucam.exe")).Hash.ToLowerInvariant())
$vdPackageResult = Invoke-Packages $fx
Test-Case "packaging carries the webcam driver and viewer together" $vdPackageResult "pass" @("USBDRV\video\98-me\rdcucam.exe", "USBDRV\video\nt-x86\rdcucam.exe")
$vdSumsPath = Join-Path $fx "out\dl\base\release\SHA256.TXT"
$vdSums = if (Test-Path -LiteralPath $vdSumsPath -PathType Leaf) { Get-Content -LiteralPath $vdSumsPath }
foreach ($dir in $vdRels) {
    $rel = "$dir\rdcucam.exe"
    $vdPkgExe = Join-Path $vdPkg $rel
    # Case count: 2
    Test-Fact "$rel has the staged bytes and a SHA-256 line" ((Test-Path -LiteralPath $vdPkgExe -PathType Leaf) -and
        $vdHash -eq (Get-FileHash -LiteralPath $vdPkgExe).Hash.ToLowerInvariant() -and
        $vdPackageResult.Output -match ("(?m)^  " + [regex]::Escape($rel) + "  \d+ bytes  $vdHash$"))
    # Case count: 2
    Test-Fact "$rel is summed in the base download" ($vdSums -ccontains "$vdHash  $($rel.Replace('\', '/'))")
}
Test-Fact "the viewer goes only to the two x86 video folders" (@(Get-ChildItem -LiteralPath $vdPkg -Recurse -File -Filter "rdcucam.exe").Count -eq 2)

# Scan the viewer images in isolation: other package fixtures use text for binaries.
$vdImportFx = New-Fixture "pkg-video-imports"
$vdViewerPaths = @("out\class\video\rdcucam.exe")
foreach ($dir in $vdRels) {
    $vdViewerPaths += "out\pkg\release\$dir\rdcucam.exe", "out\dl\base\release\$dir\rdcucam.exe"
}
foreach ($rel in $vdViewerPaths) {
    Write-Binary (Join-Path $vdImportFx $rel) ([IO.File]::ReadAllBytes((Join-Path $fx $rel)))
}
$vdListRel = "out\class\video\rdcucam.imports"
$vdImportFail = @($vdViewerPaths | ForEach-Object { "$($_): no import list" })
Test-Case "the import check refuses all viewer copies without the class list" (Invoke-Imports $vdImportFx) "fail" $vdImportFail
$vdStagedList = Join-Path $fx $vdListRel
if (Test-Path -LiteralPath $vdStagedList -PathType Leaf) {
    Write-Binary (Join-Path $vdImportFx $vdListRel) ([IO.File]::ReadAllBytes($vdStagedList))
}
$vdImportPass = @($vdViewerPaths | ForEach-Object { "$_ (x86): 1 imports, each in its list" })
Test-Case "staged, packaged and downloaded viewers use the class import list" (Invoke-Imports $vdImportFx) "pass" $vdImportPass

$vdOrphan = "out\class\video\rdcucam.exe requires rdcuvdu.inf and rdcuvdu.sys"
$vdStagedInf = Join-Path $vdOut "rdcuvdu.inf"
$vdStagedInfText = [IO.File]::ReadAllText($vdStagedInf)
[IO.File]::WriteAllText($vdStagedInf, $vdStagedInfText.Replace("rdcuvdu.sys", "other.sys"), [Text.Encoding]::ASCII)
Test-Case "packaging reports only the wrong webcam INF image with a viewer present" (Invoke-Packages $fx) "fail" `
    @("out\class\video\rdcuvdu.inf names other.sys in [SourceDisksFiles]", "1 package fault(s)") @($vdOrphan)
[IO.File]::WriteAllText($vdStagedInf, $vdStagedInfText, [Text.Encoding]::ASCII)

Remove-Item -LiteralPath (Join-Path $vdOut "rdcuvdu.sys")
Test-Case "packaging refuses the viewer when the webcam image is missing" (Invoke-Packages $fx) "fail" @($vdOrphan)
Remove-Item -LiteralPath (Join-Path $vdOut "rdcuvdu.inf")
Test-Case "packaging refuses the viewer alone" (Invoke-Packages $fx) "fail" @($vdOrphan)

Test-Case "a pin without the viewer skips it even when the checkout builds it" (Invoke-Script $fx "build-class.ps1" $vdBuildArgs) "pass" `
    @("out\class\video: rdcuvdu.sys") @("out\class\video\rdcucam.exe")
Test-Fact "building the older pin clears the staged viewer and its list" ((-not (Test-Path -LiteralPath $vdExe)) -and
    (-not (Test-Path -LiteralPath (Join-Path $fx $vdListRel))))

Write-Text $vdViewerScript @('param([string]$Out)')
[void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qam", "missing viewer output"))
Test-Case "class build checks the viewer script against its pin" (Invoke-Script $fx "build-class.ps1" $vdPinnedArgs) "fail" @("scripts/build-viewer.ps1", "differ from those of $vdViewerPin")
$vdMissingPin = (Invoke-FixtureGit $cls @("rev-parse", "HEAD")).Trim()
Test-Case "class build requires the pinned viewer output" (Invoke-Script $fx "build-class.ps1" ($vdBuildArgs + @("-ClassCommit", $vdMissingPin))) "fail" `
    @("obj\class\video\x86\rdcucam.exe was not made")

[void](Invoke-FixtureGit $cls @("checkout", "-q", $vdViewerPin, "--", "scripts/build-viewer.ps1"))
[void](Invoke-FixtureGit $cls @("rm", "--", "scripts/imports/rdcucam.imports"))
[void](Invoke-FixtureGit $cls @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-qm", "missing viewer import list"))
$vdNoListPin = (Invoke-FixtureGit $cls @("rev-parse", "HEAD")).Trim()
$vdPinnedList = Join-Path $cls "scripts\imports\rdcucam.imports"
Test-Case "class build refuses a viewer pin without its import list" (Invoke-Script $fx "build-class.ps1" ($vdBuildArgs + @("-ClassCommit", $vdNoListPin))) "fail" `
    @("has no import list $vdPinnedList")
Test-Fact "the viewer without an import list is built but never staged" `
    ((Test-Path -LiteralPath (Join-Path $fx "obj\class\video\x86\rdcucam.exe") -PathType Leaf) -and
     (-not (Test-Path -LiteralPath $vdExe)))

}
if (-not $DownloadsOnly) {

if (Select-CheckGroup 22) {
$fx = New-Fixture "imports-class-list"
Write-Binary (Join-Path $fx "out/class/drv/rdcudrv.sys") (New-PeFixture "x86" @($ntos))
Write-Text (Join-Path $fx "out/class/drv/rdcudrv.imports") @("# fixture", "ntoskrnl.exe!IoCreateDevice", "ntoskrnl.exe!KeBugCheckEx")
Test-Case "a class driver's image is held to its own repository's list" (Invoke-Script $fx "check-imports.ps1" @()) "pass" @("rdcudrv.sys (x86): 2 imports, each in its list")
Write-Text (Join-Path $fx "out/class/drv/rdcudrv.imports") @("# fixture", "ntoskrnl.exe!NoSuchName")
Test-Case "an import its repository's list lacks stops the build" (Invoke-Script $fx "check-imports.ps1" @()) "fail" `
    @("rdcudrv.imports does not allow")
Remove-Item -LiteralPath (Join-Path $fx "out/class/drv/rdcudrv.imports")
Test-Case "a class driver's image with no list stops the build" (Invoke-Script $fx "check-imports.ps1" @()) "fail" `
    @("rdcudrv.sys: no import list")
# An amd64 image of rdc-usb-function-drivers is held to its .amd64.imports list
# beside it (design record 0012, section 11.12), never to the x86 one.
$fx = New-Fixture "imports-class-amd64"
Write-Binary (Join-Path $fx "out/class/drv/rdcudrv.sys") (New-PeFixture "x86" @($ntos))
Write-Binary (Join-Path $fx "out/class/drv/amd64/rdcudrv.sys") (New-PeFixture "amd64" @($ntos))
Write-Text (Join-Path $fx "out/class/drv/rdcudrv.imports") @("# fixture", "ntoskrnl.exe!IoCreateDevice", "ntoskrnl.exe!KeBugCheckEx")
Write-Text (Join-Path $fx "out/class/drv/rdcudrv.amd64.imports") @("# fixture", "ntoskrnl.exe!IoCreateDevice", "ntoskrnl.exe!KeBugCheckEx")
Test-Case "a class driver's amd64 image is held to its own repository's amd64 list" (Invoke-Script $fx "check-imports.ps1" @()) "pass" `
    @("rdcudrv.sys (x86): 2 imports, each in its list", "rdcudrv.sys (amd64): 2 imports, each in its list")
Write-Text (Join-Path $fx "out/class/drv/rdcudrv.amd64.imports") @("# fixture", "ntoskrnl.exe!IoCreateDevice")
Test-Case "an import the amd64 list lacks stops the build, though the x86 list has it" (Invoke-Script $fx "check-imports.ps1" @()) "fail" `
    @("KeBugCheckEx, which rdcudrv.amd64.imports does not allow") @("which rdcudrv.imports does not allow")
Remove-Item -LiteralPath (Join-Path $fx "out/class/drv/rdcudrv.amd64.imports")
Test-Case "a class driver's amd64 image with no amd64 list stops the build; the x86 list is not taken for it" (Invoke-Script $fx "check-imports.ps1" @()) "fail" `
    @("rdcudrv.sys: no import list", "rdcudrv.sys-amd64.allow") @("rdcudrv.sys (amd64): 2 imports")
$fx = New-Fixture "imports-basic-uas"
$uasDir = Join-Path $fx "out/basic/uas"
Write-Binary (Join-Path $uasDir "rdcuas.sys") (New-PeFixture "x86" @($ntos))
Write-Binary (Join-Path $fx "out/pkg/release/nt-x64/rdcuas.sys") (New-PeFixture "amd64" @($ntos))
$uasImports = @("ntoskrnl.exe!IoCreateDevice", "ntoskrnl.exe!KeBugCheckEx")
Write-Text (Join-Path $uasDir "rdcuas.imports") $uasImports
Write-Text (Join-Path $uasDir "rdcuas.amd64.imports") $uasImports
Test-Case "UAS build and package copies use the lists in out/basic/uas" (Invoke-Imports $fx) "pass" `
    @("rdcuas.sys (x86): 2 imports, each in its list", "rdcuas.sys (amd64): 2 imports, each in its list")
Remove-Item -LiteralPath (Join-Path $uasDir "rdcuas.amd64.imports")
Write-Text (Join-Path $fx "out/class/uas/rdcuas.amd64.imports") $uasImports
Test-Case "the UAS import check ignores a stale list in the class folder" (Invoke-Imports $fx) "fail" `
    @("rdcuas.sys: no import list", "rdcuas.sys-amd64.allow")
$fx = New-PkgFixture "pkg-header-comment" ($infHead + @("[SourceDisksFiles.amd64] ; the amd64 files", "rdcuxhci.sys = 1", "rdcumiss.sys = 1"))
Test-Case "a file named under a section header with a comment, missing from its folder, stops the packaging" (Invoke-Packages $fx) "fail" `
    @("nt-x64: its INF or txtsetup.oem names rdcumiss.sys, which is not in the folder")
$fx = New-PkgFixture "pkg-missing-f6-tag" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
$oem = Join-Path $fx "src/wdm/txtsetup-amd64.oem"
$badTag = [IO.File]::ReadAllText($oem).Replace('\rdcuxhci.sys,', '\missing.sys,')
[IO.File]::WriteAllText($oem, $badTag, [Text.Encoding]::ASCII)
Test-Case "packaging checks the F6 disk tag independently of its file list" (Invoke-Packages $fx) "fail" @("nt-x64/txtsetup.oem names missing d1 tag file missing.sys")
$fx = New-PkgFixture "pkg-next-header-comment" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1 ; the image", "[Strings] ; the strings", "Disk = `"RDC; USB Driver Disk`""))
Test-Case "a following section header with a comment ends the section: its entries are not taken for files" (Invoke-Packages $fx) "pass" `
    @("nt-x64\rdcuxhci.sys") @("names Disk")

# In an INF a line beginning with # is an entry, not a comment (that rule is
# txtsetup.oem's alone): a file it names must be in the folder.
$fx = New-PkgFixture "pkg-hash-entry" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1", "#miss.sys = 1"))
Test-Case "an INF entry naming #miss.sys, missing from its folder, stops the packaging" (Invoke-Packages $fx) "fail" `
    @("nt-x64: its INF or txtsetup.oem names #miss.sys, which is not in the folder")

# The older systems' folders, 95\ and nt3-4\ (design record 0053, section 11;
# maintainers: "95\ and nt3-4\ (Recommended)"). A tree with no installer
# source places each file in the folders of the systems that read it.
$x64Plain = $infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1")
$fx = New-PkgFixture "pkg-ww-clean" $x64Plain
Test-Case "95\ and nt3-4\ are made with the two INFs, dated, and the two images; the HID minidriver said not carried" (Invoke-Packages $fx) "pass" `
    @("95\rdcuxhcw.inf", "95\rdcuxhci.sys", "95\rdcuehcw.inf", "95\rdcuehci.sys", "95\rdcupg.dll",
      "nt3-4\rdcuxhcw.inf", "nt3-4\rdcuxhci.sys", "nt3-4\rdcuehcw.inf", "nt3-4\rdcuehci.sys", "out\pkg\release: 98-me, nt-x86, nt-x64, 95, nt3-4,",
      "HID minidriver is not carried", "HID class stand-in is not carried") @("winwdm\", "95\rdcucmw.inf", "nt3-4\rdcucmw.inf", "95\cm\rdcucmw.inf", "nt3-4\cm\rdcucmw.inf", "nt3-4\rdcupg.dll", "95\rdcucmf.inx", "95\rdcuusbd.sys")
Test-Fact "the old folder winwdm\ is not made, nor its staging left in the package" `
    (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\winwdm")) -and -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\older-stage")))
# A file's SHA-256, or a text no hash equals where the file is not there,
# so that a fact about a file the packaging did not make fails as a case.
foreach ($wwFam in @("95", "nt3-4")) {
    $wwOutPath = Join-Path $fx "out\pkg\release\$wwFam\rdcuxhcw.inf"
    $wwOut = if (Test-Path -LiteralPath $wwOutPath -PathType Leaf) { [System.IO.File]::ReadAllText($wwOutPath) } else { "" }
    # Case count: 2
    Test-Fact "$wwFam\rdcuxhcw.inf carries the DriverVer date of the build's rdcuxhci.inf and no placeholder" `
        ($wwOut.Contains("DriverVer=01/02/2026,0.1.0.0") -and -not $wwOut.Contains("@DRIVERVER_DATE@"))
    # Case count: 2
    Test-Fact "$wwFam\rdcuxhci.sys is the same bytes as 98-me\rdcuxhci.sys" `
        ((Get-FixtureHash (Join-Path $fx "out\pkg\release\$wwFam\rdcuxhci.sys")) -eq (Get-FixtureHash (Join-Path $fx "out\pkg\release\98-me\rdcuxhci.sys")))
}
Test-Fact "95\rdcupg.dll is in 95\ alone" `
    ((Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\95\rdcupg.dll") -PathType Leaf) -and -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\nt3-4\rdcupg.dll")))
Test-Fact "no older systems' INF is in another family's folder" `
    (@(Get-ChildItem -LiteralPath (Join-Path $fx "out\pkg\release") -Recurse -File | Where-Object {
        ($_.Name -in @("rdcuxhcw.inf", "rdcuehcw.inf") -and $_.Directory.Name -notin @("95", "nt3-4")) -or
        ($_.Name -ieq "rdcucmw.inf" -and ($_.Directory.Name -ne "cm" -or $_.Directory.Parent.Name -notin @("95", "nt3-4"))) }).Count -eq 0)
$fx = New-PkgFixture "pkg-ww-usbd" $x64Plain
Write-Text (Join-Path $fx "src\wdm\usbd\rdcu_usbd.c") @("/* fixture */")
Test-Case "with src\wdm\usbd in the tree and no rdcuusbd.sys built, the packaging stops" (Invoke-Packages $fx) "fail" @("95\rdcuusbd.sys: its source")
Write-Text (Join-Path $fx "out\usbd\x86\rdcuusbd.sys") @("usbd image")
Test-Case "with src\wdm\usbd in the tree, 95\ and nt3-4\ carry rdcuusbd.sys" (Invoke-Packages $fx) "pass" @("95\rdcuusbd.sys", "nt3-4\rdcuusbd.sys")
Write-Text (Join-Path $fx "scripts\imports\systems-winwdm.list") @("# fixture", "rdcuxhci.sys-x86.allow  NT 4.0 SP1", "rdcuehci.sys-x86.allow  NT 4.0 SP1")
Test-Case "an image of 95\ and nt3-4\ whose import list systems-winwdm.list does not name stops the packaging, for both folders" (Invoke-Packages $fx) "fail" `
    @("95\rdcuusbd.sys: scripts\imports\systems-winwdm.list names no rdcuusbd.sys-x86.allow", "nt3-4\rdcuusbd.sys: scripts\imports\systems-winwdm.list names no rdcuusbd.sys-x86.allow")
$fx = New-PkgFixture "pkg-ww-named" $x64Plain
Write-Text (Join-Path $fx "src\wdm\ehci\rdcuehcw.inf") @("[Version]", "DriverVer=@DRIVERVER_DATE@,0.1.0.0", "[SourceDisksFiles]", "rdcuehci.sys=1", "rdcumiss.sys=1")
Test-Case "a file an older systems' INF names, missing from 95\ and nt3-4\, stops the packaging" (Invoke-Packages $fx) "fail" @("95 and nt3-4: its INF names rdcumiss.sys, which is not in the folder")
$fx = New-PkgFixture "pkg-ww-noplace" $x64Plain
Write-Text (Join-Path $fx "src\wdm\rdcuxhcw.inf") @("[Version]", "DriverVer=01/01/2026,0.1.0.0", "[SourceDisksFiles]", "rdcuxhci.sys=1")
Test-Case "an older systems' INF without the date's placeholder stops the packaging" (Invoke-Packages $fx) "fail" @("95\rdcuxhcw.inf: src\wdm\rdcuxhcw.inf holds no @DRIVERVER_DATE@")
$fx = New-PkgFixture "pkg-ww-nodate" $x64Plain
$datedHostInf = Join-Path $fx "out/wdm/x86/release/rdcuxhci.inf"
Write-Text $datedHostInf @([IO.File]::ReadAllLines($datedHostInf) | Where-Object { $_ -notmatch '^DriverVer=' })
Test-Case "a build's rdcuxhci.inf with no DriverVer date stops the packaging" (Invoke-Packages $fx) "fail" @("95 and nt3-4: no DriverVer date in")
$fx = New-PkgFixture "pkg-ww-hidmini" $x64Plain
Write-Text (Join-Path $fx "out\class\hidmini\rdcuhdu.inf") @("[Version]", "DriverVer=01/02/2026,0.1.0.0", "[SourceDisksFiles]", "rdcuhdu.sys=1")
Write-Text (Join-Path $fx "out\class\hidmini\rdcuhdu.sys") @("hid minidriver image")
Test-Case "the HID minidriver without its HID class stand-in is not carried (it could not load)" (Invoke-Packages $fx) "pass" `
    @("HID minidriver is not carried", "must make both") @("USBDRV\hid\95\rdcuhdu.inf", "USBDRV\hid\95\rdcuhdu.sys", "USBDRV\hid\nt3-4\rdcuhdu.inf", "USBDRV\hid\nt3-4\rdcuhdu.sys")
Write-Text (Join-Path $fx "out\class\hidclass\hidclass.sys") @("hid class stand-in image")
Test-Case "the HID minidriver and its class stand-in, both made, go to USBDRV\hid\95\ and USBDRV\hid\nt3-4\ together" (Invoke-Packages $fx) "pass" `
    @("USBDRV\hid\95\rdcuhdu.inf", "USBDRV\hid\95\rdcuhdu.sys", "USBDRV\hid\nt3-4\rdcuhdu.inf", "USBDRV\hid\nt3-4\rdcuhdu.sys", "rdc-usb-function-drivers, out\class\hidmini",
      "USBDRV\hid\95\hidclass.sys", "USBDRV\hid\nt3-4\hidclass.sys", "rdc-usb-function-drivers, out\class\hidclass") @("HID minidriver is not carried", "HID class stand-in is not carried")
Remove-Item -LiteralPath (Join-Path $fx "out\class\hidmini\rdcuhdu.sys")
Test-Case "the HID minidriver's INF without its image stops the packaging" (Invoke-Packages $fx) "fail" @("USBDRV\hid\95\rdcuhdu.sys: its source")
$fx = New-PkgFixture "pkg-ww-stgser" $x64Plain
Write-Text (Join-Path $fx "out\class\msc\rdcumscw.inf") @("[Version]", "[SourceDisksFiles]", "rdcumsc.sys=1")
Write-Text (Join-Path $fx "out\class\msc\rdcumsc.sys") @("storage image")
Write-Text (Join-Path $fx "out\class\msc\rdcumsiw.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (c) 2026 Retro Driver Consortium.", "[Version]", "DriverVer=01/02/2026,0.1.0.0", "[SourceDisksFiles]", "RDCUMSIO.PDR=1")
Write-Text (Join-Path $fx "out\class\msc\rdcumsio.pdr") @("storage port driver file")
Write-Text (Join-Path $fx "out\class\serial\rdcuserw.inf") @("[Version]", "DriverVer=01/02/2026,0.1.0.0", "[SourceDisksFiles]", "rdcuser.sys=1", ";95 [Ports95]", "; note")
Write-Text (Join-Path $fx "out\class\serial\rdcuser.sys") @("serial image")
Write-Text (Join-Path $fx "scripts\imports\systems-winwdm.list") @("# fixture", "rdcuxhci.sys-x86.allow  NT 4.0 SP1", "rdcuehci.sys-x86.allow  NT 4.0 SP1", "rdcumsc.sys-x86.allow  NT 4.0 SP1", "rdcuser.sys-x86.allow  NT 4.0 SP1")
Test-Case "the storage and serial sets, both made, go to 95\ and nt3-4\ (the port driver pair to 95\ alone)" (Invoke-Packages $fx) "pass" `
    @("95\rdcumscw.inf", "95\rdcumsc.sys", "95\rdcumsiw.inf", "95\rdcumsio.pdr", "95\rdcuserw.inf", "95\rdcuser.sys",
      "nt3-4\rdcumscw.inf", "nt3-4\rdcumsc.sys", "nt3-4\rdcuserw.inf", "nt3-4\rdcuser.sys") `
    @("rdcumscw.inf is not carried", "rdcuserw.inf is not carried", "storage port driver pair is not carried", "95\rdcumsio.inf", "nt3-4\rdcumsiw.inf", "nt3-4\rdcumsio.pdr")
$ser95 = @(Get-ChildItem -LiteralPath (Join-Path $fx "out") -Recurse -File -Filter "rdcuserw.inf" | Where-Object { $_.FullName -match "\\(95|nt3-4)\\" })
Test-Fact "the Windows 95 lines are in use in the 95 copy of the serial INF alone" ($ser95.Count -ge 2 -and
    @($ser95 | Where-Object { ([IO.File]::ReadAllText($_.FullName) -match '(?m)^\[Ports95\]') -ne ($_.FullName -like "*\95\*") }).Count -eq 0)
Remove-Item -LiteralPath (Join-Path $fx "out\class\msc\rdcumsio.pdr")
Test-Case "one of the storage port driver pair alone stops the packaging" (Invoke-Packages $fx) "fail" @("95 and nt3-4: out\class\msc holds one of rdcumsiw.inf and rdcumsio.pdr but not the other")
Write-Text (Join-Path $fx "out\class\msc\rdcumsio.pdr") @("storage port driver file")
Remove-Item -LiteralPath (Join-Path $fx "out\class\msc\rdcumsiw.inf")
Test-Case "one of the storage port driver pair alone (the INF) stops the packaging" (Invoke-Packages $fx) "fail" @("95 and nt3-4: out\class\msc holds one of rdcumsiw.inf and rdcumsio.pdr but not the other")
Write-Text (Join-Path $fx "out\class\msc\rdcumsiw.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (c) 2026 Retro Driver Consortium.", "[Version]", "DriverVer=01/02/2026,0.1.0.0", "[SourceDisksFiles]", "RDCUMSIO.PDR=1")
Remove-Item -LiteralPath (Join-Path $fx "out\class\msc\rdcumsc.sys")
Test-Case "a storage INF without its image stops the packaging" (Invoke-Packages $fx) "fail" @("95\rdcumsc.sys: its source")
Write-Text (Join-Path $fx "out\class\msc\rdcumsc.sys") @("storage image")
Remove-Item -LiteralPath (Join-Path $fx "out\class\msc\rdcumsiw.inf")
Remove-Item -LiteralPath (Join-Path $fx "out\class\msc\rdcumsio.pdr")
Test-Case "the storage front end without its port driver pair stops the packaging" (Invoke-Packages $fx) "fail" @("95 and nt3-4: the storage set is a partial one")
Write-Text (Join-Path $fx "out\class\msc\rdcumsiw.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (c) 2026 Retro Driver Consortium.", "[Version]", "DriverVer=01/02/2026,0.1.0.0", "[SourceDisksFiles]", "RDCUMSIO.PDR=1")
Write-Text (Join-Path $fx "out\class\msc\rdcumsio.pdr") @("storage port driver file")
Remove-Item -LiteralPath (Join-Path $fx "out\class\msc\rdcumscw.inf")
Test-Case "the storage port driver pair without the storage front end stops the packaging" (Invoke-Packages $fx) "fail" @("95 and nt3-4: the storage set is a partial one")

# Record 0082: every nonempty partial printer subset is refused.
$fx = New-PkgFixture "pkg-printer" $x64Plain
$printerOldPin = [System.IO.File]::ReadAllText((Join-Path $fx "src/wdm/class.commit"))
Write-Text (Join-Path "$fx-class" "docs/design/0058-printer-older-systems.md") @("printer capability")
[void](Invoke-FixtureGit "$fx-class" @("add", "-A"))
[void](Invoke-FixtureGit "$fx-class" @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-q", "-m", "Printer capability"))
Write-Text (Join-Path $fx "src/wdm/class.commit") @((Invoke-FixtureGit "$fx-class" @("rev-parse", "HEAD")).Trim())

Add-Content -LiteralPath (Join-Path $fx "scripts/imports/systems-winwdm.list") -Value "rdcuprn.sys-x86.allow NT 4.0 SP1"
$prnNames = @("rdcuprnw.inf", "rdcuprn.sys", "rdcuprmn.dll")
for ($mask = 1; $mask -le 7; $mask++) {
    for ($j = 0; $j -lt 3; $j++) {
        $file = Join-Path $fx ("out/class/printer/" + $prnNames[$j])
        if ($mask -band (1 -shl $j)) { Write-Text $file @("printer fixture") }
        elseif (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
    }
    if ($mask -eq 7) {
        Test-Case "the complete printer set is carried" (Invoke-Packages $fx) "pass" @("95\rdcuprnw.inf", "95\rdcuprn.sys", "95\rdcuprmn.dll", "nt3-4\rdcuprnw.inf", "nt3-4\rdcuprn.sys", "nt3-4\rdcuprmn.dll")
    } else {
        # Case count: 6
        Test-Case "partial printer set $mask fails" (Invoke-Packages $fx) "fail" @("must be all three or none")
    }
}

$printerPin = [System.IO.File]::ReadAllText((Join-Path $fx "src/wdm/class.commit")).Trim()
Write-Text (Join-Path $fx "src/wdm/class.commit") @($printerOldPin.Trim())
Test-Case "older pin refuses leftover printer artifacts" (Invoke-Packages $fx) "fail" @("selected class commit has no older printer route")
Write-Text (Join-Path $fx "src/wdm/class.commit") @($printerPin)
$oldOverridePin = $env:RDCU_DRIVERVER_DATE
try {
    $env:RDCU_DRIVERVER_DATE = "01/02/2026"
    Test-Case "release refuses a development class override" (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-ClassCommit", $printerPin, "-Release")) "fail" @("A release cannot override the class pin")
} finally {
    $env:RDCU_DRIVERVER_DATE = $oldOverridePin
}
}

$x64Plain = $infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1")
if (Select-CheckGroup 23) {
# Record 0097: exercise both audio layouts through the real package script.
$fx = New-PkgFixture "pkg-audio" $x64Plain
$avOut = Join-Path $fx "out\class\ntav"
$avPkg = Join-Path $fx "out\pkg\release"
$avStamp = Join-Path $avOut "class.commit"
$avPin = (Invoke-FixtureGit "$fx-class" @("rev-parse", "HEAD")).Trim()
$avImages = @("rdcuaud.sys", "rdcumidi.sys")
$avNtInfs = @("rdcuauwn.inf", "rdcumdwn.inf")
$av95Infs = @("rdcuau95.inf", "rdcumd95.inf")
$avError = "95 and nt3-4: incomplete audio and MIDI set or wrong class commit"

# Stamp the audio INFs and make kit sidecars with the same version on every run.
. (Join-Path $repo "scripts\driverver.ps1")
Write-PreSerialVersionHeader $fx
$avVersion = [regex]::Escape((Get-WindowsVersion $fx))

# Without the installer's source in the tree each file goes flat in the folders
# of the systems that read it: the images in both, the NT INFs in nt3-4\, the
# Windows 95 INFs in 95\.
$avPaths = @(($avImages) | ForEach-Object { "95\$_"; "nt3-4\$_" })
$avPaths += @($avNtInfs | ForEach-Object { "nt3-4\$_" })
$avPaths += @($av95Infs | ForEach-Object { "95\$_" })
Test-Case "packaging succeeds without audio" (Invoke-Packages $fx) "pass"
foreach ($path in $avPaths) {
    # Case count: 8
    Test-Fact "absent audio set leaves no $path" (-not (Test-Path -LiteralPath (Join-Path $avPkg $path)))
}
Test-Fact "absent audio set creates no Windows 95 audio folder" (-not (Test-Path -LiteralPath (Join-Path $avPkg "95\audio95")) -and -not (Test-Path -LiteralPath (Join-Path $avPkg "winwdm")))

foreach ($name in $av95Infs) {
    $dest = Join-Path $fx "src\wdm\class\$name"
    [void](New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dest))
    Copy-Item -LiteralPath (Join-Path $repo "src\wdm\class\$name") -Destination $dest
}
foreach ($name in $avNtInfs) {
    $inf = [IO.File]::ReadAllText((Join-Path $repo "src\wdm\class\$name"))
    Write-Text (Join-Path $avOut $name) @((Set-DriverVerDate $inf "01/02/2026" $fx).TrimEnd() -split "\r?\n")
}
$avMap = Join-Path $fx "scripts\imports\systems-winwdm.list"
foreach ($name in $avImages) {
    Write-Binary (Join-Path $avOut $name) (New-PeFixture "x86" @($ntos))
    Add-Content -LiteralPath $avMap -Encoding ASCII -Value "$name-x86.allow NT 4.0 SP1"
}
Write-Text (Join-Path $fx "docs\gap-analysis\winwdm-names.csv") @(
    "module,name,NT 4.0 SP1", "ntoskrnl.exe,IoCreateDevice,ntoskrnl.exe", "ntoskrnl.exe,KeBugCheckEx,ntoskrnl.exe"
)
foreach ($row in (Get-Content -LiteralPath $avMap | Where-Object { $_ -match "^\S+\.allow " })) {
    $list = ($row -split "\s+", 2)[0]
    Write-Text (Join-Path $fx "scripts\imports\$list") @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!KeBugCheckEx all")
}
Test-Case "complete audio set without class stamp is refused" (Invoke-Packages $fx) "fail" @($avError)
Write-Text $avStamp @(("0" * 40))
Test-Case "complete audio set from a different pin is refused" (Invoke-Packages $fx) "fail" @($avError)
Write-Text $avStamp @($avPin)
foreach ($name in ($avImages + $avNtInfs)) {
    $file = Join-Path $avOut $name
    $bytes = [IO.File]::ReadAllBytes($file)
    Remove-Item -LiteralPath $file
    # Case count: 4
    Test-Case "audio set missing $name is refused" (Invoke-Packages $fx) "fail" @($avError)
    Write-Binary $file $bytes
}

$avMidi = Join-Path $avOut "rdcumidi.sys"
$avMidiBytes = [IO.File]::ReadAllBytes($avMidi)
Write-Binary $avMidi (New-PeFixture "x86" @(@{ Module = "ntoskrnl.exe"; Names = @("PlantedImport") }))
Test-Case "hosted MIDI image outside the allowlist is refused" (Invoke-Packages $fx) "fail" @("95 and nt3-4: hosted audio and MIDI import check failed", "PlantedImport")
Write-Binary $avMidi $avMidiBytes

Test-Case "complete audio set goes to both hosted routes" (Invoke-Packages $fx) "pass"
foreach ($pair in @(
    @{ Dir = (Join-Path $avPkg "nt3-4"); Names = $avImages + $avNtInfs },
    @{ Dir = (Join-Path $avPkg "95"); Names = $avImages + $av95Infs }
)) {
    foreach ($name in $pair.Names) {
        $file = Join-Path $pair.Dir $name
        if ($name -like "*.inf") {
            $text = if (Test-Path -LiteralPath $file) { [IO.File]::ReadAllText($file) } else { "" }
            # Case count: 4
            Test-Fact "$file carries the package's date and version" ($text -match "(?m)^DriverVer\s*=\s*01/02/2026,$avVersion\r?$")
        } else {
            # Case count: 4
            Test-Fact "$file is the checked x86 image" ((Get-FixtureHash $file) -eq (Get-FixtureHash (Join-Path $avOut $name)))
        }
    }
}
$avMisplaced = @(Get-ChildItem -LiteralPath (Join-Path $fx "out\pkg\release") -Recurse -File |
    Where-Object {
        ($_.Name -in $avNtInfs -and $_.Directory.Name -ne "nt3-4") -or
        ($_.Name -in $av95Infs -and $_.Directory.Name -ne "95")
    })
Test-Fact "NT and Windows 95 audio INFs stay in their own route folders" ($avMisplaced.Count -eq 0)


# Run the real class build against a pin with no audio capability and stale
# output from the previous build. Stand in only for the unrelated UAC1 build
# and INF check so this case needs no driver kits.
Copy-Item -LiteralPath (Join-Path $repo "scripts\build-class.ps1") -Destination (Join-Path $fx "scripts")
Write-Text (Join-Path "$fx-class" "scripts\build-test.ps1") @(
    'param([string]$Msvc, [string]$Ddk, [string]$Out)',
    '[void](New-Item -ItemType Directory -Force -Path $Out)',
    'foreach ($name in @("rdcuuac1.sys", "rdcuuac1.inf")) { Set-Content (Join-Path $Out $name) "fixture" }'
)
Write-Text (Join-Path "$fx-class" "src\test\audio\uac1\README.TXT") @("fixture")
Write-Text (Join-Path "$fx-class" "scripts\imports\rdcuuac1.imports") @("fixture")
Write-Text (Join-Path $fx "scripts\check-wwinf.ps1") @('param([string]$Root)', 'exit 0')
Write-Text $avStamp @(("0" * 40))
$avBuild = Invoke-Script $fx "build-class.ps1" @("-ClassDir", "$fx-class")
Test-Case "class build skips audio on an older pin" $avBuild "pass" @("out\class\ntav: the class pin has no complete audio and MIDI build")
Test-Fact "older pin clears the previous class build's audio output" (-not (Test-Path -LiteralPath $avOut))

}
if (Select-CheckGroup 24) {
# The installer entry points and their programs are a complete set.
# This fixture has no core programs, regardless of the caller's core path.
function Invoke-EntryPackages {
    param([string]$Fixture)
    return Invoke-Script $Fixture "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$Fixture-class", "-CoreDir", $Fixture)
}
$fx = New-PkgFixture "pkg-entry" $x64Plain
$installerSources = [ordered]@{}
foreach ($n in @("RDCUINST.EXE", "RDCUWIZ.EXE", "RDCUWZ31.EXE", "RDCUSCR.EXE", "RDCUFIN.EXE")) {
    $installerSources["tools\rdcuinst\$n"] = "out\installer\x86\$n"
}
foreach ($n in @("RDCUIN64.EXE", "RDCUWZ64.EXE", "RDCUSC64.EXE", "RDCUFN64.EXE")) {
    $installerSources["tools\rdcuinst\$n"] = "out\installer\amd64\$n"
}
$installerSources["tools\rdcuinst\RDCUDI.EXE"] = "out\installer\win16\RDCUDI.EXE"
$installerSources["tools\rdcuinst\README.TXT"] = "src\installer\README.TXT"
$installerSources["SETUP.EXE"] = "out\installer\x86\SETUP.EXE"
$installerSources["INSTALL.BAT"] = "src\installer\INSTALL.BAT"
foreach ($rel in @("tools\rdcuinst\README.TXT", "INSTALL.BAT")) {
    Copy-Item -LiteralPath (Join-Path $repo $installerSources[$rel]) -Destination (Join-Path $fx $installerSources[$rel])
}
Test-Case "installer source text without binaries leaves out the entire set" (Invoke-EntryPackages $fx) "pass" `
    @("no installer executable was built")
foreach ($rel in $installerSources.Keys) {
    # Case count: 13
    Test-Fact "no installer build leaves out $rel" (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\$rel")))
    if ($rel -like "*.EXE") { Write-Text (Join-Path $fx $installerSources[$rel]) (@("fixture $rel") + $silentLines) }
}
Test-Case "the complete installer set is packaged with both root entry points" (Invoke-EntryPackages $fx) "pass" @($installerSources.Keys)
foreach ($rel in $installerSources.Keys) {
    $src = Join-Path $fx $installerSources[$rel]
    $dst = Join-Path $fx "out\pkg\release\$rel"
    if ($rel -notlike "*.EXE") {
        $content = [IO.File]::ReadAllText($dst)
        $fullText = if ($rel -eq "INSTALL.BAT") { "nt31, nt35, nt351, nt4" } else { "On Windows 95 the drivers run under rdc-winwdm" }
        # Case count: 2
        Test-Fact "$rel renders full scope" ($content.Contains($fullText) -and $content -notmatch '@SCOPE:')
        continue
    }
    # Case count: 11
    Test-Fact "$rel matches its source" ((Get-FileHash -LiteralPath $src).Hash -eq (Get-FileHash -LiteralPath $dst).Hash)
}
foreach ($rel in $installerSources.Keys) {
    $src = Join-Path $fx $installerSources[$rel]
    $saved = [System.IO.File]::ReadAllBytes($src)
    Remove-Item -LiteralPath $src
    $result = Invoke-EntryPackages $fx
    # Case count: 13
    Test-Case "the installer set without $rel stops packaging" $result "fail" @("incomplete installer set", "missing $rel")
    # Case count: 13
    Test-Fact "a partial installer set copies no entry points" (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\SETUP.EXE")))
    [System.IO.File]::WriteAllBytes($src, $saved)
}

}
if (Select-CheckGroup 25) {
# The connection manager's cm\ folders, the mark service and RDCUQUAL
# (design record 0017, section 7.2 and step 10; roadmap task 13.6). The
# fixture's parts are marked present by a file of each part's source; their
# build output is stand-ins; its installer table is the repository's own
# instPkgFiles, copied out of src\installer\rdcu_inst_core.c, or $Table.
$pkgTableText = [regex]::Match([System.IO.File]::ReadAllText((Join-Path $repo "src\installer\rdcu_inst_core.c")),
    'const\s+INST_PKG_FILE\s+instPkgFiles\s*\[\s*\]\s*=\s*\{.*?\n\};', [System.Text.RegularExpressions.RegexOptions]::Singleline).Value
Test-Fact "the repository's instPkgFiles is found in src\installer\rdcu_inst_core.c" ($pkgTableText -ne "")
# These check fixtures simulate a source-only function-driver pin. The
# release-owned rows have their own inventory fixtures above.
# The released offers of the three families that read them; the older systems' class
# folders, USBDRV\<class>\95\ and \nt3-4\, stay in the table.
$releaseRoutes = '"USBDRV\\\\(?:(?:audio|gamepad|midi|serial)\\\\(?!95\\\\|nt3-4\\\\)[^"]+|printer\\\\98-me\\\\rdcupr(?:n|mn)\.[^"]+)"'
$pkgTableText = $pkgTableText -replace $releaseRoutes, 'NULL'


# Count the table's rows with a non-NULL fourth (95) or fifth (nt3-4) family path.
$pkgRows = [regex]::Replace($pkgTableText, '(?s)/\*.*?\*/', '')
$pkgPath = '"(?:[^"\\]|\\.)*"'
$winwdmRow = '\{\s*(?:(?:NULL|' + $pkgPath + ')\s*,\s*){3}(?:' + $pkgPath + '\s*[,}]|NULL\s*,\s*' + $pkgPath + '\s*\})'
$winwdmRowCount = [regex]::Matches($pkgRows, $winwdmRow).Count
$winwdmTableSummary = "95\ and nt3-4\ held to instPkgFiles: $winwdmRowCount row(s) with a 95 or nt3-4 path"
function Add-PkgCm {
    param([string]$Fixture, [string]$Table = $pkgTableText, [string[]]$X64CmInf = @())
    foreach ($s in @("src\wdm\cm\sources", "src\vxd\pfw\rdcu_pfw.c", "src\wdm\pfw\sources", "src\wdm\mark\rdcumark.c")) { Write-Text (Join-Path $Fixture $s) @("fixture") }
    Write-Text (Join-Path $Fixture "src\wdm\mark\README.TXT") @("RDCUMARK fixture")
    Write-Text (Join-Path $Fixture "src\installer\rdcu_inst_core.c") @("/* fixture */", "#include `"rdcu_inst_core.h`"", "", $Table, "")
    $disk = @("[SourceDisksNames]", "1 = `"disk`",rdcucm.sys,,")
    $c86 = Join-Path $Fixture "out\wdm\x86\release\cm"
    Write-Text (Join-Path $c86 "rdcucm.inf") (@("[Version]", "Signature=`"`$CHICAGO`$`"") + $disk + @("[SourceDisksFiles]", "rdcucm.sys=1", "rdcuhlpr.sys=1", "rdcucm.inf=1"))
    Write-Text (Join-Path $c86 "rdcucmf.inf") (@("[Version]", "Signature=`"`$Windows NT`$`"") + $disk + @("[SourceDisksFiles]", "rdcucm.sys=1"))
    Write-Text (Join-Path $c86 "rdcucm.sys") @("x86 cm image")
    $c64 = Join-Path $Fixture "out\wdm\amd64\release\cm"
    if ($X64CmInf.Count -eq 0) { $X64CmInf = @("[Version]", "Signature=`"`$CHICAGO`$`"", "CatalogFile=rdcucm.cat") + $disk + @("[SourceDisksFiles]", "rdcucm.sys=1", "rdcucm.inf=1") }
    Write-Text (Join-Path $c64 "rdcucm.inf") $X64CmInf
    Write-Text (Join-Path $c64 "rdcucmf.inf") (@("[Version]", "Signature=`"`$Windows NT`$`"", "CatalogFile=rdcucmf.cat") + $disk + @("[SourceDisksFiles]", "rdcucm.sys=1"))
    Write-Text (Join-Path $c64 "rdcucm.sys") @("amd64 cm image")
    Write-Text (Join-Path $Fixture "out\vxd\x86\RDCUPFW.VXD") @("pfw vxd")
    Write-Text (Join-Path $Fixture "out\wdm\x86\release\pfw\rdcupfw.sys") @("pfw sys")
    Write-Text (Join-Path $Fixture "out\wdm\mark\x86\RDCUMARK.EXE") @("mark x86")
    Write-Text (Join-Path $Fixture "out\wdm\mark\amd64\RDCUMK64.EXE") @("mark amd64")
}
$x64Plain = $infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1")
$fx = New-PkgFixture "pkg-cm-clean" $x64Plain
Add-PkgCm $fx
$r = Invoke-Packages $fx
Test-Case "the cm\ folders, tools\rdcumark and the table check: a clean fixture" $r "pass" `
    @("98-me\cm\RDCUPFW.VXD", "nt-x86\cm\rdcucmf.inx", "nt-x86\cm\rdcuhlpr.sys", "nt-x86\cm\RDCUPFW.SYS", "nt-x64\cm\rdcucmf.inx",
      "tools\rdcumark\RDCUMK64.EXE", "tools\rdcumark\README.TXT", "held to instPkgFiles: 12 distinct path(s) of the families' rows under cm\", "tools\rdcuqual is not made",
      "95\cm\rdcucmw.inf", "95\cm\rdcucm.sys", "nt3-4\cm\rdcucmw.inf", "nt3-4\cm\rdcucm.sys", "nt3-4\cm\rdcucmf.inx", "95\RDCUPFW.VXD", $winwdmTableSummary)
foreach ($ww in @("95", "nt3-4")) {
    # Case count: 2
    Test-Fact "$ww\cm\rdcucm.sys is the same bytes as 98-me\cm\rdcucm.sys" `
        ((Get-FixtureHash (Join-Path $fx "out\pkg\release\$ww\cm\rdcucm.sys")) -eq (Get-FixtureHash (Join-Path $fx "out\pkg\release\98-me\cm\rdcucm.sys")))
}
# Roadmap task 18.10 (maintainers: "Align in next release"): nothing of the
# connection manager is left loose in 95\ or nt3-4\.
Test-Fact "the connection manager is in 95\cm\ and nt3-4\cm\, not loose in 95\ or nt3-4\" `
    (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\95\rdcucmw.inf")) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\95\rdcucm.sys")) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\nt3-4\rdcucmw.inf")) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\nt3-4\rdcucm.sys")) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\nt3-4\rdcucmf.inx")))
Test-Fact "rdcucmw.inf is in 95\cm\ and nt3-4\cm\ alone" `
    (@(Get-ChildItem -LiteralPath (Join-Path $fx "out\pkg\release") -Recurse -File -Filter "rdcucmw.inf" | Where-Object {
        $_.Directory.Name -ne "cm" -or $_.Directory.Parent.Name -notin @("95", "nt3-4") }).Count -eq 0 -and
     @(Get-ChildItem -LiteralPath (Join-Path $fx "out\pkg\release") -Recurse -File -Filter "rdcucmw.inf").Count -eq 2)
Test-Fact "95 stages the Windows 95 VxD from the same build as 98-me"  `
    ((Get-FixtureHash (Join-Path $fx "out\pkg\release\95\RDCUPFW.VXD")) -eq (Get-FixtureHash (Join-Path $fx "out\pkg\release\98-me\cm\RDCUPFW.VXD")))
# The table says where each file goes (instPkgFiles, the fourth path for 95\
# and the fifth for nt3-4\): the filter INX and the NT-only files in nt3-4\
# alone, the VxD in 95\ alone, nothing of either in the old winwdm\.
Test-Fact "the table's two paths: rdcucmf.inx is in nt3-4\cm\ alone and RDCUPFW.VXD in 95\ alone" `
    ((Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\nt3-4\cm\rdcucmf.inx") -PathType Leaf) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\95\cm\rdcucmf.inx")) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\95\rdcucmf.inx")) -and
     (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\95\RDCUPFW.VXD") -PathType Leaf) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\nt3-4\RDCUPFW.VXD")))
Test-Fact "the older systems' files are in no folder named winwdm" `
    (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\winwdm")))
Test-Fact "no cm\tbnet\ folder and no catalog is made by the packaging" `
    (@(Get-ChildItem -LiteralPath (Join-Path $fx "out\pkg\release") -Recurse | Where-Object { $_.Name -ieq "tbnet" -or $_.Extension -ieq ".cat" }).Count -eq 0)
Test-Fact "98-me\cm\ holds no helper and no filter INF" `
    (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\98-me\cm\rdcuhlpr.sys")) -and -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\98-me\cm\rdcucmf.inx")))
# 95\ and nt3-4\ held to the table's fourth and fifth paths (design record
# 0057, section 6; question 1263).

$fx = New-PkgFixture "pkg-offer-row-mismatch" $x64Plain
Add-PkgCm $fx ($pkgTableText.Replace('USBDRV\\floppy\\98-me\\rdcuflp9.inf',
                                    'USBDRV\\floppy\\98-me\\rdcuzzz.inf'))
Test-Case "the offered paths in the package and installer table must agree" (Invoke-Packages $fx) "fail" `
    @("instPkgFiles names USBDRV/floppy/98-me/rdcuzzz.inf for 98-me",
      "USBDRV/floppy/98-me/rdcuflp9.inf is declared by the package, but no row of instPkgFiles names it")

$fx = New-PkgFixture "pkg-ww-norow" $x64Plain
Add-PkgCm $fx ($pkgTableText -replace '\{\s*"rdcuehcw\.inf",[^\n]*\n', '')
Test-Case "a file of 95\ and nt3-4\ that no row of instPkgFiles names stops the packaging" (Invoke-Packages $fx) "fail" `
    @("95\rdcuehcw.inf: in the package, but no row of instPkgFiles")
$fx = New-PkgFixture "pkg-ww-rowmade" $x64Plain
Add-PkgCm $fx ($pkgTableText -replace '(instPkgFiles\[\]\s*=\s*\{)', "`$1`r`n    { `"rdcuxyz.sys`", { NULL, NULL, NULL, `"rdcuxyz.sys`" } },")
Test-Case "a row of instPkgFiles for 95\ that the packaging does not make stops the packaging" (Invoke-Packages $fx) "fail" `
    @("95\rdcuxyz.sys: a row of instPkgFiles (rdcuxyz.sys), but the packaging makes no such file")
$fx = New-PkgFixture "pkg-ww-rowmade-nt" $x64Plain
Add-PkgCm $fx ($pkgTableText -replace '(instPkgFiles\[\]\s*=\s*\{)', "`$1`r`n    { `"rdcuxyz.sys`", { NULL, NULL, NULL, NULL, `"rdcuxyz.sys`" } },")
Test-Case "a row of instPkgFiles for nt3-4\ that the packaging does not make stops the packaging" (Invoke-Packages $fx) "fail" `
    @("nt3-4\rdcuxyz.sys: a row of instPkgFiles (rdcuxyz.sys), but the packaging makes no such file")
$fx = New-PkgFixture "pkg-ww-rowclass" $x64Plain
Add-PkgCm $fx ($pkgTableText -replace '(instPkgFiles\[\]\s*=\s*\{)', "`$1`r`n    { `"rdcuxyz.sys`", { NULL, NULL, NULL, `"USBDRV\\zzz\\95\\rdcuxyz.sys`", `"USBDRV\\zzz\\nt3-4\\rdcuxyz.sys`" } },")
Test-Case "a class row's two paths, USBDRV\<class>\95\ and \nt3-4\, are each held to the packaging" (Invoke-Packages $fx) "fail" `
    @("USBDRV\zzz\95\rdcuxyz.sys: a row of instPkgFiles (rdcuxyz.sys), but the packaging makes no such file")
# With the installer's own table in the tree, the class files go where its
# fourth and fifth paths say: the hosted audio and MIDI set (design record
# 0097) to USBDRV\audio\ and USBDRV\midi\, each in 95\ and nt3-4\, each INF
# beside the image it names, and the two folders' import lists held.
$fx = New-PkgFixture "pkg-ww-class-table" $x64Plain
Add-PkgCm $fx
$avDirT = Join-Path $fx "out\class\ntav"
$avMapT = Join-Path $fx "scripts\imports\systems-winwdm.list"
Write-Text (Join-Path $avDirT "class.commit") @((Invoke-FixtureGit "$fx-class" @("rev-parse", "HEAD")).Trim())
foreach ($pair in @(@("rdcuauwn.inf", "rdcuaud.sys"), @("rdcumdwn.inf", "rdcumidi.sys"))) {
    Write-Text (Join-Path $avDirT $pair[0]) @("[Version]", "DriverVer=01/02/2026,0.1.0.0", "[SourceDisksFiles]", "$($pair[1])=1")
    Write-Binary (Join-Path $avDirT $pair[1]) (New-PeFixture "x86" @($ntos))
}
foreach ($pair in @(@("rdcuau95.inf", "rdcuaud.sys"), @("rdcumd95.inf", "rdcumidi.sys"))) {
    Write-Text (Join-Path $fx "src\wdm\class\$($pair[0])") @("[Version]", "DriverVer=@DRIVERVER_DATE@,0.1.0.0", "[SourceDisksFiles]", "$($pair[1])=1")
}
Write-Text (Join-Path $fx "docs\gap-analysis\winwdm-names.csv") @("module,name,NT 4.0 SP1", "ntoskrnl.exe,IoCreateDevice,ntoskrnl.exe", "ntoskrnl.exe,KeBugCheckEx,ntoskrnl.exe")
$avListT = @("# fixture", "rdcuxhci.sys-x86.allow  NT 4.0 SP1", "rdcuehci.sys-x86.allow  NT 4.0 SP1", "rdcucm.sys-x86.allow  NT 4.0 SP1", "rdcumsc.sys-x86.allow  NT 4.0 SP1", "rdcuaud.sys-x86.allow  NT 4.0 SP1", "rdcumidi.sys-x86.allow  NT 4.0 SP1")
Write-Text $avMapT $avListT
foreach ($row in ($avListT | Where-Object { $_ -match "^\S+\.allow " })) {
    Write-Text (Join-Path $fx ("scripts\imports\" + ($row -split "\s+", 2)[0])) @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!KeBugCheckEx all")
}
Test-Case "with the table, the hosted audio and MIDI set goes to USBDRV\<class>\95\ and \nt3-4\, each INF beside its image" (Invoke-Packages $fx) "pass" `
    @("USBDRV\audio\95\rdcuaud.sys", "USBDRV\audio\95\rdcuau95.inf", "USBDRV\midi\95\rdcumidi.sys", "USBDRV\midi\95\rdcumd95.inf",
      "USBDRV\audio\nt3-4\rdcuaud.sys", "USBDRV\audio\nt3-4\rdcuauwn.inf", "USBDRV\midi\nt3-4\rdcumidi.sys", "USBDRV\midi\nt3-4\rdcumdwn.inf", $winwdmTableSummary) `
    @("winwdm\", "audio95\", "no row of instPkgFiles")
Test-Fact "the Windows 95 audio INFs are not in nt3-4\ nor the NT ones in 95\" `
    (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\USBDRV\audio\nt3-4\rdcuau95.inf")) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\USBDRV\audio\95\rdcuauwn.inf")) -and
     (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\USBDRV\midi\95\rdcumd95.inf") -PathType Leaf))
Write-Text $avMapT @("# fixture", "rdcuxhci.sys-x86.allow  NT 4.0 SP1", "rdcuehci.sys-x86.allow  NT 4.0 SP1", "rdcucm.sys-x86.allow  NT 4.0 SP1", "rdcumsc.sys-x86.allow  NT 4.0 SP1", "rdcumidi.sys-x86.allow  NT 4.0 SP1")
Test-Case "an image in USBDRV\<class>\95\ and \nt3-4\ without its import list stops the packaging, for both folders" (Invoke-Packages $fx) "fail" `
    @("USBDRV\audio\95\rdcuaud.sys: scripts\imports\systems-winwdm.list names no rdcuaud.sys-x86.allow", "USBDRV\audio\nt3-4\rdcuaud.sys: scripts\imports\systems-winwdm.list names no rdcuaud.sys-x86.allow")
# With the installer's own table, the storage set (the UAS driver of these
# systems, design record 0072, section 2.5; task 18.7) goes to 95\ and
# nt3-4\ themselves, beside the controller drivers, and nothing of it to
# USBDRV\storage\95\ or \nt3-4\.
$fx = New-PkgFixture "pkg-ww-msc-table" $x64Plain
Add-PkgCm $fx
$mscDirT = Join-Path $fx "out\class\msc"
Write-Text (Join-Path $mscDirT "rdcumscw.inf") @("[Version]", "[SourceDisksFiles]", "rdcumsc.sys=1")
Write-Binary (Join-Path $mscDirT "rdcumsc.sys") (New-PeFixture "x86" @($ntos))
Write-Text (Join-Path $mscDirT "rdcumsiw.inf") @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (c) 2026 Retro Driver Consortium.", "[Version]", "DriverVer=01/02/2026,0.1.0.0", "[SourceDisksFiles]", "RDCUMSIO.PDR=1")
Write-Text (Join-Path $mscDirT "rdcumsio.pdr") @("storage port driver file")
Write-Text (Join-Path $fx "docs\gap-analysis\winwdm-names.csv") @("module,name,NT 4.0 SP1", "ntoskrnl.exe,IoCreateDevice,ntoskrnl.exe", "ntoskrnl.exe,KeBugCheckEx,ntoskrnl.exe")
$mscListT = @("# fixture", "rdcuxhci.sys-x86.allow  NT 4.0 SP1", "rdcuehci.sys-x86.allow  NT 4.0 SP1", "rdcucm.sys-x86.allow  NT 4.0 SP1", "rdcumsc.sys-x86.allow  NT 4.0 SP1")
Write-Text (Join-Path $fx "scripts\imports\systems-winwdm.list") $mscListT
foreach ($row in ($mscListT | Where-Object { $_ -match "^\S+\.allow " })) {
    Write-Text (Join-Path $fx ("scripts\imports\" + ($row -split "\s+", 2)[0])) @("ntoskrnl.exe!IoCreateDevice all", "ntoskrnl.exe!KeBugCheckEx all")
}
Test-Case "with the table, the storage set goes to 95\ and nt3-4\ beside the controller drivers (the port driver pair to 95\ alone)" (Invoke-Packages $fx) "pass" `
    @("95\rdcumscw.inf", "95\rdcumsc.sys", "95\rdcumsiw.inf", "95\rdcumsio.pdr", "nt3-4\rdcumscw.inf", "nt3-4\rdcumsc.sys", $winwdmTableSummary) `
    @("USBDRV\storage\95", "USBDRV\storage\nt3-4", "nt3-4\rdcumsiw.inf", "nt3-4\rdcumsio.pdr", "no row of instPkgFiles")
Test-Fact "with the table, no USBDRV\storage\95\ or \nt3-4\ folder is made" `
    (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\USBDRV\storage\95")) -and
     -not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\USBDRV\storage\nt3-4")) -and
     (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\95\rdcumsio.pdr") -PathType Leaf) -and
     (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\nt3-4\rdcumsc.sys") -PathType Leaf))
# The download check holds the staged package to the same places: a storage
# file left in USBDRV\storage\95\, or a set made partial after staging,
# stops it.
$mscOld = Join-Path $fx "out\pkg\release\USBDRV\storage\95"
New-Item -ItemType Directory -Path $mscOld -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $fx "out\pkg\release\95\rdcumsc.sys") -Destination (Join-Path $mscOld "rdcumsc.sys")
Test-Case "the download check refuses a storage file in USBDRV\storage\95\" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CheckDownloads")) "fail" `
    @("USBDRV\storage\95: the storage set of Windows 95 and NT 3.1 to 4.0 is in 95\ and nt3-4\")
Remove-Item -LiteralPath $mscOld -Recurse -Force
$msc95 = Join-Path $fx "out\pkg\release\95"
$mscSub = Join-Path $msc95 "backup"
New-Item -ItemType Directory -Path $mscSub -Force | Out-Null
foreach ($name in @("rdcumscw.inf", "rdcumsc.sys", "rdcumsiw.inf", "rdcumsio.pdr")) { Move-Item -LiteralPath (Join-Path $msc95 $name) -Destination $mscSub }
Test-Case "the download check refuses the whole storage set moved below 95\ (Setup reads it at the root)" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CheckDownloads")) "fail" `
    @("95\backup\rdcumsc.sys: a file of the storage set outside 95\'s root")
foreach ($name in @("rdcumscw.inf", "rdcumsc.sys", "rdcumsiw.inf", "rdcumsio.pdr")) { Move-Item -LiteralPath (Join-Path $mscSub $name) -Destination $msc95 }
Remove-Item -LiteralPath $mscSub -Recurse -Force
$msc34 = Join-Path $fx "out\pkg\release\nt3-4"
$mscSub = Join-Path $msc34 "backup"
New-Item -ItemType Directory -Path $mscSub -Force | Out-Null
foreach ($name in @("rdcumscw.inf", "rdcumsc.sys")) { Move-Item -LiteralPath (Join-Path $msc34 $name) -Destination $mscSub }
Test-Case "the download check refuses the storage set moved below nt3-4\" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CheckDownloads")) "fail" `
    @("nt3-4\backup\rdcumsc.sys: a file of the storage set outside nt3-4\'s root")
foreach ($name in @("rdcumscw.inf", "rdcumsc.sys")) { Move-Item -LiteralPath (Join-Path $mscSub $name) -Destination $msc34 }
Remove-Item -LiteralPath $mscSub -Recurse -Force
$mscSub = Join-Path $fx "out\pkg\release\backup\95"
New-Item -ItemType Directory -Path $mscSub -Force | Out-Null
foreach ($name in @("rdcumscw.inf", "rdcumsc.sys", "rdcumsiw.inf", "rdcumsio.pdr")) { Move-Item -LiteralPath (Join-Path $msc95 $name) -Destination $mscSub }
Test-Case "the download check refuses the four Windows 95 files of the storage set moved to backup\95\" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CheckDownloads")) "fail" `
    @("backup\95\rdcumscw.inf: an INF of the storage set of Windows 95 and NT 3.1 to 4.0 outside its place")
foreach ($name in @("rdcumscw.inf", "rdcumsc.sys", "rdcumsiw.inf", "rdcumsio.pdr")) { Move-Item -LiteralPath (Join-Path $mscSub $name) -Destination $msc95 }
Remove-Item -LiteralPath (Join-Path $fx "out\pkg\release\backup") -Recurse -Force
Remove-Item -LiteralPath (Join-Path $fx "out\pkg\release\95\rdcumsio.pdr")
Test-Case "the download check refuses a storage set made partial after staging (95\rdcumsiw.inf without rdcumsio.pdr)" `
    (Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CheckDownloads")) "fail" `
    @("95\: the storage set is a partial one", "missing rdcumsio.pdr")
$fx = New-PkgFixture "pkg-ww-rowmissing" $x64Plain
Add-PkgCm $fx
Write-Text (Join-Path $fx "src\wdm\usbd\rdcu_usbd.c") @("/* fixture */")
Write-Text (Join-Path $fx "out\usbd\x86\rdcuusbd.sys") @("usbd image")
Write-Text (Join-Path $fx "scripts\imports\systems-winwdm.list") @("# fixture", "rdcuxhci.sys-x86.allow  NT 4.0 SP1", "rdcuehci.sys-x86.allow  NT 4.0 SP1", "rdcucm.sys-x86.allow  NT 4.0 SP1", "rdcuusbd.sys-x86.allow  NT 4.0 SP1", "rdcumsc.sys-x86.allow  NT 4.0 SP1")
Test-Case "with usbd's part carried, 95\ and nt3-4\ meet every row of the table" (Invoke-Packages $fx) "pass" `
    @("95\rdcuusbd.sys", "nt3-4\rdcuusbd.sys", $winwdmTableSummary)
$fx = New-PkgFixture "pkg-cm-norow" $x64Plain
Add-PkgCm $fx ($pkgTableText -replace '\{\s*"nt\\\\rdcucmf\.inf",[^\n]*\n', '')
Test-Case "a file of a cm\ folder that no row of instPkgFiles names for its family stops the packaging" (Invoke-Packages $fx) "fail" `
    @("nt-x86\cm\rdcucmf.inx: in the package, but no row of instPkgFiles")
$fx = New-PkgFixture "pkg-cm-rowmissing" $x64Plain
Add-PkgCm $fx ($pkgTableText -replace '(instPkgFiles\[\]\s*=\s*\{)', "`$1`r`n    { `"rdcuxyz.sys`", { `"cm\\rdcuxyz.sys`", NULL, NULL } },")
Test-Case "a row of instPkgFiles under cm\ that the package lacks stops the packaging" (Invoke-Packages $fx) "fail" `
    @("98-me\cm\rdcuxyz.sys: a row of instPkgFiles (rdcuxyz.sys), but not in the package")
$fx = New-PkgFixture "pkg-cm-catalog" $x64Plain
Add-PkgCm $fx $pkgTableText (@("[Version]", "Signature=`"`$CHICAGO`$`"", "[SourceDisksNames]", "1 = `"disk`",rdcucm.sys,,", "[SourceDisksFiles]", "rdcucm.sys=1", "rdcucm.inf=1"))
Test-Case "a catalog row whose catalog no INF of the folder names stops the packaging" (Invoke-Packages $fx) "fail" `
    @("nt-x64\cm\rdcucm.cat: a row of instPkgFiles, but no INF of nt-x64\cm names that catalog")
# The catalog of the 64-bit folder is the one scripts\sign-test.ps1 makes:
# CatalogFile.NTamd64, else .NT, else the bare key; an x86 decoration names
# nothing there.
$x64CmDisk = @("[SourceDisksNames]", "1 = `"disk`",rdcucm.sys,,", "[SourceDisksFiles]", "rdcucm.sys=1", "rdcucm.inf=1")
$fx = New-PkgFixture "pkg-cm-catalog-x86" $x64Plain
Add-PkgCm $fx $pkgTableText (@("[Version]", "Signature=`"`$CHICAGO`$`"", "CatalogFile.NTx86=rdcucm.cat") + $x64CmDisk)
Test-Case "a 64-bit INF whose catalog is decorated for x86 alone does not meet the catalog row" (Invoke-Packages $fx) "fail" `
    @("nt-x64\cm\rdcucm.cat: a row of instPkgFiles, but no INF of nt-x64\cm names that catalog")
$fx = New-PkgFixture "pkg-cm-catalog-amd64" $x64Plain
Add-PkgCm $fx $pkgTableText (@("[Version]", "Signature=`"`$CHICAGO`$`"", "CatalogFile=rdcuold.cat", "CatalogFile.NTamd64=rdcucm.cat") + $x64CmDisk)
Test-Case "CatalogFile.NTamd64 overrides the bare key in the 64-bit folder" (Invoke-Packages $fx) "pass" @("held to instPkgFiles") @("rdcuold.cat")
$fx = New-PkgFixture "pkg-cm-named" $x64Plain
Add-PkgCm $fx
Write-Text (Join-Path $fx "out\wdm\x86\release\cm\rdcucmf.inf") @("[Version]", "[SourceDisksFiles]", "rdcucm.sys=1", "rdcumiss.sys=1")
Test-Case "a file the filter INF names, missing from its cm\ folder, stops the packaging" (Invoke-Packages $fx) "fail" `
    @("nt-x86\cm: its INF names rdcumiss.sys, which is not in the folder")
$fx = New-PkgFixture "pkg-cm-mark" $x64Plain
Add-PkgCm $fx
Remove-Item -LiteralPath (Join-Path $fx "out\wdm\mark\amd64\RDCUMK64.EXE")
Test-Case "a mark service image missing from its build stops the packaging" (Invoke-Packages $fx) "fail" @("tools\rdcumark\RDCUMK64.EXE: its source")
$fx = New-PkgFixture "pkg-cm-table" $x64Plain
Add-PkgCm $fx ($pkgTableText -replace '(instPkgFiles\[\]\s*=\s*\{)', "`$1`r`n    { `"rdcuxyz.sys`", { `"a`", `"b`" } },")
Test-Case "an instPkgFiles row the check cannot read stops the packaging" (Invoke-Packages $fx) "fail" @("instPkgFiles holds text that is not a row of three family paths")
# Thunderbolt networking's cm\tbnet\ (design record 0032, section 7.2): the
# part marked present by src\wdm\net\ndis5\sources, its build output
# stand-ins, each architecture's INF naming both images as the real ones do.
function Add-PkgNet {
    param([string]$Fixture, [string[]]$X64NetInf = @())
    Write-Text (Join-Path $Fixture "src\wdm\net\ndis5\sources") @("fixture")
    Add-Content -LiteralPath (Join-Path $Fixture "scripts\imports\systems-winwdm.list") -Encoding ASCII -Value "rdcunet.sys-x86.allow  NT 4.0 SP1"
    $disk = @("[SourceDisksNames]", "1 = `"disk`",rdcunet.sys,,", "[SourceDisksFiles]", "rdcunet.sys=1", "rdcunet6.sys=1")
    $n86 = Join-Path $Fixture "out\wdm\x86\release\net"
    Write-Text (Join-Path $n86 "rdcunet.inf") (@("[Version]", "Signature=`"`$Windows NT`$`"") + $disk)
    Write-Text (Join-Path $n86 "rdcunet.sys") @("x86 ndis5 image")
    Write-Text (Join-Path $n86 "rdcunet6.sys") @("x86 ndis6 image")
    $n64 = Join-Path $Fixture "out\wdm\amd64\release\net"
    if ($X64NetInf.Count -eq 0) { $X64NetInf = @("[Version]", "Signature=`"`$Windows NT`$`"", "CatalogFile=rdcunet.cat") + $disk }
    Write-Text (Join-Path $n64 "rdcunet.inf") $X64NetInf
    Write-Text (Join-Path $n64 "rdcunet.sys") @("amd64 ndis5 image")
    Write-Text (Join-Path $n64 "rdcunet6.sys") @("amd64 ndis6 image")
}
$fx = New-PkgFixture "pkg-net-clean" $x64Plain
Add-PkgCm $fx
Add-PkgNet $fx
Test-Case "cm\tbnet\ in each family, held to its INF and to instPkgFiles: a clean fixture" (Invoke-Packages $fx) "pass" `
    @("98-me\cm\tbnet\rdcunet.sys", "nt-x86\cm\tbnet\rdcunet6.sys", "nt-x64\cm\tbnet\rdcunet6.sys", "nt-x64\cm\tbnet\rdcunet.inf", "held to instPkgFiles: 21 distinct path(s)")
Test-Fact "98-me\cm\tbnet\ holds no rdcunet6.sys, and the x64 INF in nt-x64\cm\tbnet\ is the amd64 one" `
    (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\98-me\cm\tbnet\rdcunet6.sys")) -and
     ([System.IO.File]::ReadAllText((Join-Path $fx "out\pkg\release\nt-x64\cm\tbnet\rdcunet.inf")).Contains("CatalogFile=rdcunet.cat")))
$fx = New-PkgFixture "pkg-net-image" $x64Plain
Add-PkgCm $fx
Add-PkgNet $fx
Remove-Item -LiteralPath (Join-Path $fx "out\wdm\x86\release\net\rdcunet6.sys")
Test-Case "an NDIS 6 image missing from the build stops the packaging" (Invoke-Packages $fx) "fail" `
    @("nt-x86\cm\tbnet\rdcunet6.sys: its source", "nt-x86\cm\tbnet: its INF names rdcunet6.sys, which is not in the folder")
$fx = New-PkgFixture "pkg-net-catalog" $x64Plain
Add-PkgCm $fx
Add-PkgNet $fx (@("[Version]", "Signature=`"`$Windows NT`$`"", "[SourceDisksNames]", "1 = `"disk`",rdcunet.sys,,", "[SourceDisksFiles]", "rdcunet.sys=1", "rdcunet6.sys=1"))
Test-Case "a 64-bit network INF that names no catalog does not meet the catalog row" (Invoke-Packages $fx) "fail" `
    @("nt-x64\cm\tbnet\rdcunet.cat: a row of instPkgFiles, but no INF of nt-x64\cm\tbnet names that catalog")
$fx = New-PkgFixture "pkg-net-nocm" $x64Plain
Add-PkgNet $fx
Test-Case "src\wdm\net without the connection manager stops the packaging" (Invoke-Packages $fx) "fail" `
    @("cm\tbnet\: src\wdm\net is in the tree but the connection manager")
$fx = New-PkgFixture "pkg-net-hosted" $x64Plain
Add-PkgCm $fx
Add-PkgNet $fx
Test-Case "Thunderbolt networking is packaged for the native families" (Invoke-Packages $fx) "pass" `
    @("98-me\cm\tbnet\rdcunet.sys", "nt-x86\cm\tbnet\rdcunet.sys", "nt-x64\cm\tbnet\rdcunet.sys")
foreach ($olderFam in @("95", "nt3-4")) {
    # Case count: 2
    Test-Fact "no hosted Thunderbolt networking folder in $olderFam" `
        (-not (Test-Path -LiteralPath (Join-Path $fx "out\pkg\release\$olderFam\cm\tbnet")))
}
}
if (Select-CheckGroup 26) {
# RDCUQUAL from a stand-in core: a git repository holding the field guide,
# its head pinned by src\wdm\core.commit, its build output beside.
function New-QualCore {
    # $Bat: "lf" commits rdcuqual\QUALREP.BAT with LF line ends, as the core's
    # blob holds it; "none" commits no QUALREP.BAT; "empty" commits one of no bytes.
    param([string]$Fixture, [string]$Bat = "lf")
    $core = "$Fixture-core"
    Write-Text (Join-Path $core "rdcuqual\hardware-testing.md") @("# field guide (fixture)")
    $batPath = Join-Path $core "rdcuqual\QUALREP.BAT"
    if ($Bat -eq "lf") { [System.IO.File]::WriteAllBytes($batPath, [System.Text.Encoding]::ASCII.GetBytes("@echo off`nRDCUQUAL --probe-only --no-page --log-stamp --done-flag QUALREP.FLG`npause`n")) }
    elseif ($Bat -eq "empty") { [System.IO.File]::WriteAllBytes($batPath, [byte[]]@()) }
    elseif ($Bat -eq "dir") { Write-Text (Join-Path $batPath "inner.txt") @("not a batch file") }
    Write-Text (Join-Path $core "rdcuqual\main.c") @("/* fixture */")
    Write-Text (Join-Path $core "src\xhci\xhci_pirq.h") @("/* fixture */")
    [void](Invoke-FixtureGit $core @("init", "-q"))
    # The blob keeps LF, as the core's does; no CRLF conversion warning.
    [void](Invoke-FixtureGit $core @("config", "core.autocrlf", "false"))
    [void](Invoke-FixtureGit $core @("add", "-A"))
    [void](Invoke-FixtureGit $core @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-q", "-m", "fixture"))
    Write-Text (Join-Path $Fixture "src\wdm\core.commit") @("# fixture", (Invoke-FixtureGit $core @("rev-parse", "HEAD")).Trim())
    Write-Text (Join-Path $core "out\rdcuqual-build\rdcuqual\rdcuqual.exe") @("rdcuqual image")
    return $core
}
$fx = New-PkgFixture "pkg-qual" $x64Plain
$core = New-QualCore $fx
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "RDCUQUAL and its field guide go to tools\rdcuqual once the core carries the guide" $r "pass" `
    @("tools\rdcuqual\RDCUQUAL.EXE", "tools\rdcuqual\RDCUQUAL.TXT", ", tools\rdcuqual") @("tools\rdcuqual is not made")
Test-Case "QUALREP.BAT of the pinned commit goes to tools\rdcuqual" $r "pass" `
    @("tools\rdcuqual\QUALREP.BAT  ") @("tools\rdcuqual is not made", "QUALREP.BAT: rdc-usb-core")
$qualBatPkg = Join-Path $fx "out\pkg\release\tools\rdcuqual\QUALREP.BAT"
$qualBatText = if (Test-Path -LiteralPath $qualBatPkg -PathType Leaf) { [System.IO.File]::ReadAllText($qualBatPkg, [System.Text.Encoding]::ASCII) } else { "" }
Test-Fact "the package's QUALREP.BAT has DOS CRLF line ends only and the guide's command line" `
    (($qualBatText -replace "`r`n", "") -notmatch "[`r`n]" -and $qualBatText.Contains("RDCUQUAL --probe-only --no-page --log-stamp --done-flag QUALREP.FLG`r`n"))
Write-Text (Join-Path $core "rdcuqual\main.c") @("/* changed */")
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "a core whose rdcuqual\ has changed from its pin stops the packaging" $r "fail" @("tools\rdcuqual: rdc-usb-core has 1 changed file(s) among the inputs of RDCUQUAL")
$fx = New-PkgFixture "pkg-qual-input" $x64Plain
$core = New-QualCore $fx
Write-Text (Join-Path $core "src\xhci\xhci_pirq.h") @("/* changed and committed */")
[void](Invoke-FixtureGit $core @("-c", "user.name=fixture", "-c", "user.email=fixture@invalid", "commit", "-q", "-a", "-m", "later"))
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "a core whose head differs from its pin in an input of RDCUQUAL outside rdcuqual\ stops the packaging" $r "fail" `
    @("tools\rdcuqual: rdc-usb-core's inputs of RDCUQUAL") @("tools\rdcuqual\RDCUQUAL.EXE  ")
$fx = New-PkgFixture "pkg-qual-exe" $x64Plain
$core = New-QualCore $fx
Remove-Item -LiteralPath (Join-Path $core "out\rdcuqual-build\rdcuqual\rdcuqual.exe")
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "a core that carries the guide but whose RDCUQUAL is not built stops the packaging" $r "fail" @("tools\rdcuqual\RDCUQUAL.EXE: its source")
# The package is held to both files when the pinned commit holds the guide
# (task 13.6): a core whose working tree has lost the guide the pin holds
# would otherwise print "is not made" and pass; a program of no bytes is no
# program.
$fx = New-PkgFixture "pkg-qual-lost" $x64Plain
$core = New-QualCore $fx
Remove-Item -LiteralPath (Join-Path $core "rdcuqual\hardware-testing.md")
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "a core whose working tree lacks the guide its pinned commit holds stops the packaging" $r "fail" `
    @("tools\rdcuqual\RDCUQUAL.EXE: the package does not hold it", "tools\rdcuqual\RDCUQUAL.TXT: the package does not hold it", "tools\rdcuqual\QUALREP.BAT: the package does not hold it")
$fx = New-PkgFixture "pkg-qual-nobat" $x64Plain
$core = New-QualCore $fx "none"
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "a pinned core that holds the guide but not QUALREP.BAT stops the packaging" $r "fail" `
    @("tools\rdcuqual\QUALREP.BAT: rdc-usb-core at", "holds rdcuqual\hardware-testing.md but not rdcuqual/QUALREP.BAT")
$fx = New-PkgFixture "pkg-qual-dirbat" $x64Plain
$core = New-QualCore $fx "dir"
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "a pinned core with a directory at rdcuqual/QUALREP.BAT stops the packaging" $r "fail" `
    @("is not one regular file")
$fx = New-PkgFixture "pkg-qual-slash" $x64Plain
$core = New-QualCore $fx
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", ($core + "\"))
Test-Case "a -CoreDir with a trailing backslash still gives the package QUALREP.BAT" $r "pass" `
    @("tools\rdcuqual\QUALREP.BAT  ") @("QUALREP.BAT: rdc-usb-core")
$fx = New-PkgFixture "pkg-qual-relative" $x64Plain
$core = New-QualCore $fx
# PowerShell's location is the fixture's parent while the process directory is the
# repository, so a relative -CoreDir is right only against the location.
$relOut = & $powershell -NoProfile -ExecutionPolicy Bypass -Command ("Set-Location -LiteralPath '" + (Split-Path -Parent $core) + "'; [System.Environment]::CurrentDirectory = '" + $repo + "'; & '" + (Join-Path $fx "scripts\make-packages.ps1") + "' -Root '" + $fx + "' -Flavour release -NoFloppy -ClassDir '" + $fx + "-class' -CoreDir '.\" + (Split-Path -Leaf $core) + "'; exit `$LASTEXITCODE")
$r = @{ Code = $LASTEXITCODE; Output = (@($relOut) -join "`n") }
Test-Case "a relative -CoreDir read after the location moved still gives the package QUALREP.BAT" $r "pass" `
    @("tools\rdcuqual\QUALREP.BAT  ") @("QUALREP.BAT: rdc-usb-core")
$fx = New-PkgFixture "pkg-qual-emptybat" $x64Plain
$core = New-QualCore $fx "empty"
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "a pinned core whose QUALREP.BAT is empty stops the packaging" $r "fail" `
    @("tools\rdcuqual\QUALREP.BAT: rdcuqual/QUALREP.BAT at", "is empty")
$fx = New-PkgFixture "pkg-qual-nocommit" $x64Plain
$core = New-QualCore $fx
Remove-Item -LiteralPath (Join-Path $core "rdcuqual\hardware-testing.md")
Write-Text (Join-Path $fx "src\wdm\core.commit") @("# fixture", "0123456789abcdef0123456789abcdef01234567")
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "a pin whose commit the core cannot read does not let the package go without RDCUQUAL" $r "fail" `
    @("tools\rdcuqual: git could not read 0123456789abcdef0123456789abcdef01234567")
$fx = New-PkgFixture "pkg-qual-nocore" $x64Plain
$core = New-QualCore $fx
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", "$fx-nosuchcore")
Test-Case "a core checkout that is not there, with a valid pin, does not let the package go without RDCUQUAL" $r "fail" `
    @("tools\rdcuqual: rdc-usb-core at $fx-nosuchcore is not there")
$fx = New-PkgFixture "pkg-qual-empty" $x64Plain
$core = New-QualCore $fx
[System.IO.File]::WriteAllBytes((Join-Path $core "out\rdcuqual-build\rdcuqual\rdcuqual.exe"), [byte[]]@())
$r = Invoke-Script $fx "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-ClassDir", "$fx-class", "-CoreDir", $core)
Test-Case "an RDCUQUAL program of no bytes stops the packaging" $r "fail" @("tools\rdcuqual\RDCUQUAL.EXE: the package does not hold it (or it is empty)") @("tools\rdcuqual\RDCUQUAL.TXT: the package does not hold it")

}
if (Select-CheckGroup 27) {
# The floppy takes the catalog an INF names by a quoted value with a comment.
$f6Builder = Join-Path $repo "scripts/make-f6-floppy.ps1"
$fx = Join-Path $runDir "floppy-quoted-catalog"
$pk = Join-Path $fx "nt-x64"
Write-Text (Join-Path $pk "txtsetup.oem") @("[Disks]", "d1 = `"disk`", \rdcuxhci.sys, \", "[Files.scsi.RDCUXHCI]", "driver = d1, rdcuxhci.sys, rdcuxhci", "inf    = d1, rdcuxhci.inf")
Write-Text (Join-Path $pk "rdcuxhci.inf") @("[Version]", "Signature=`"`$Windows NT`$`"", "CatalogFile.NTamd64 = `"rdcuxhci.cat`" ; the catalog")
Write-Text (Join-Path $pk "rdcuxhci.sys") @("amd64 image")
Write-Text (Join-Path $pk "rdcuxhci.cat") @("catalog")
Write-Text (Join-Path $pk "rdcuflpn.inf") @("[Version]")
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder -Package $pk -Out (Join-Path $fx "f6.img")
Test-Case "the F6 floppy holds the catalog its INF names by a quoted value with a comment, and no class INF" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "pass" `
    @("f6.img, 4 files")

# The 32-bit floppy's disk d2: the four files of the user's own CD, named
# by -CdI386 and required with it; never in a package (stand-ins here).
$fx = Join-Path $runDir "floppy-d2"
$pk = Join-Path $fx "nt-x86"
Write-Text (Join-Path $pk "txtsetup.oem") @("[Disks]", "d1 = `"disk`", \rdcuxhci.sys, \", "d2 = `"CD files`", \usbd.sy_, \", "[Files.scsi.RDCUXW2K]", "driver = d1, rdcuxhci.sys, rdcuxhci", "dll = d1, rdcuhlpr.sys", "inf    = d1, rdcuxhci.inf", "driver = d2, usbstor.sys, usbstor")
Write-Text (Join-Path $pk "rdcuxhci.inf") @("[Version]", "Signature=`"`$Windows NT`$`"")
Write-Text (Join-Path $pk "rdcuxhci.sys") @("x86 image")
Write-Text (Join-Path $pk "rdcuhlpr.sys") @("x86 helper")
$cd = Join-Path $fx "cd\I386"
foreach ($n in @("USBD.SY_", "HIDCLASS.SY_", "HIDPARSE.SY_")) { Write-Text (Join-Path $cd $n) @("stand-in $n") }
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder -Package $pk -Out (Join-Path $fx "f6.img")
Test-Case "a floppy with a disk d2 is not made without -CdI386" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "fail" `
    @("the four files of the Windows CD its default choice RDCUXW2K takes")
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder -Package $pk -Out (Join-Path $fx "f6.img") -CdI386 $cd
Test-Case "a CD folder without USBSTOR.SY_ stops the 32-bit floppy" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "fail" `
    @("no USBSTOR.SY_ in")
Write-Text (Join-Path $cd "USBSTOR.SY_") @("stand-in USBSTOR.SY_")
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder -Package $pk -Out (Join-Path $fx "f6.img") -CdI386 $cd
Test-Case "the 32-bit floppy holds the four files of the CD folder" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "pass" `
    @("f6.img, 8 files")
Test-Fact "the four files of the CD are not put in the package folder" `
    (@(Get-ChildItem -LiteralPath $pk -File | Where-Object { $_.Name -like "*.SY_" }).Count -eq 0)

$f6Args = @("-Package", $pk, "-Out", (Join-Path $fx "release.img"), "-NoCdFiles")
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder @f6Args
Test-Case "release x86 floppy leaves space for the CD files" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "pass" @("release.img, 4 files", "bytes free")
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder @f6Args -CdI386 $cd
Test-Case "release x86 floppy refuses -CdI386" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "fail" @("mutually exclusive")
$inf = Join-Path $pk "rdcuxhci.inf"
Write-Text $inf @("[Version]", "CatalogFile.NTamd64=rdcuxhci.cat")
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder @f6Args
Test-Case "the x86 F6 floppy ignores an AMD64-only catalog" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "pass" @("release.img, 4 files")
Write-Text $inf @("[Version]", "CatalogFile.NTx86=rdcuxhci.cat")
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder @f6Args
Test-Case "the x86 F6 floppy rejects an effective x86 catalog" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "fail" @("unexpected catalog")
Write-Text $inf @("[Version]")
$oemPath = Join-Path $pk "txtsetup.oem"
$oemWithD2 = [IO.File]::ReadAllBytes($oemPath)
Write-Text $oemPath @([IO.File]::ReadAllLines($oemPath) | Where-Object { $_ -notmatch "^d2\s*=" })
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder @f6Args
Test-Case "release floppy requires disk d2" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "fail" @("requires a disk d2")
[IO.File]::WriteAllBytes($oemPath, $oemWithD2)
Write-Binary (Join-Path $pk "rdcuxhci.sys") (New-Object byte[] (1350 * 1024))
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File $f6Builder @f6Args
Test-Case "release x86 floppy refuses insufficient space" @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "fail" @("131072 free bytes")

# The tree's own 32-bit floppy (design record 0058, question 1256): RDCUXW2K
# carries the x86 helper on a driver line with a service name and no
# [Config.rdcuhlpr], so text-mode Setup makes its service Start 0 and the
# first start from a USB disk loads it; RDCUXHCI keeps its dll line.
$oemReal = @(Get-Content -LiteralPath (Join-Path $repo "src\wdm\txtsetup.oem"))
function Get-OemSection {
    param([string[]]$Lines, [string]$Name)
    $in = $false
    $out = @()
    foreach ($l in $Lines) {
        if ($l -match '^\s*\[(.+?)\]') { $in = ($Matches[1] -eq $Name); continue }
        if ($in -and $l -notmatch '^\s*#' -and $l.Trim() -ne "") { $out += $l.Trim() }
    }
    return ,$out
}
$w2k = Get-OemSection $oemReal "Files.scsi.RDCUXW2K"
Test-Fact "RDCUXW2K carries the x86 helper on a driver line with its service name" `
    (@($w2k | Where-Object { $_ -match '^driver\s*=\s*d1,\s*rdcuhlpr\.sys,\s*rdcuhlpr$' }).Count -eq 1)
Test-Fact "RDCUXW2K carries no dll line for the helper" `
    (@($w2k | Where-Object { $_ -match '^dll\s*=.*rdcuhlpr\.sys' }).Count -eq 0)
Test-Fact "RDCUXW2K's helper line comes after rdcuxhci.sys's driver line, which setupldr loads" `
    (($w2k.Count -ge 2) -and ($w2k[0] -match '^driver\s*=\s*d1,\s*rdcuxhci\.sys,\s*rdcuxhci$'))
Test-Fact "the floppy has no [Config.rdcuhlpr], so the helper's service is Start 0" `
    (@($oemReal | Where-Object { $_ -match '^\s*\[Config\.rdcuhlpr\]' }).Count -eq 0)
Test-Fact "RDCUXHCI keeps the helper on its dll line" `
    (@((Get-OemSection $oemReal "Files.scsi.RDCUXHCI") | Where-Object { $_ -match '^dll\s*=\s*d1,\s*rdcuhlpr\.sys$' }).Count -eq 1)

}
if (Select-CheckGroup 28) {
# The reuse of a test program (tests\testcache.ps1): its cases, on files of their own and a
# stand-in toolchain (tests\test-testcache.ps1), run with RDCU_REBUILD=1 in their
# environment, as a caller may have it, which the cases set for themselves.
$savedRebuild = $env:RDCU_REBUILD
$savedErrorAction = $ErrorActionPreference
$env:RDCU_REBUILD = "1"
try {
    # Windows PowerShell turns native stderr into error records under 2>&1.
    # Record this case's failure and continue to the other checks.
    $ErrorActionPreference = "Continue"
    $out = & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $repo "tests\test-testcache.ps1") -WorkDir $runDir 2>&1
    $tcCode = $LASTEXITCODE
} finally {
    $ErrorActionPreference = $savedErrorAction
    $env:RDCU_REBUILD = $savedRebuild
}
Test-Case "the reuse of a test program behaves as its cases expect, RDCU_REBUILD=1 inherited (tests\test-testcache.ps1)" `
    @{ Code = $tcCode; Output = (@($out) -join "`n") } "pass" @("cases, 0 failed")
# The scheduler of the build on several processes (scripts\stepsched.ps1): its cases, on stand-in steps.
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $repo "tests\test-stepsched.ps1") -WorkDir $runDir -Workers ([Math]::Max(1, $Workers * 3)) 2>&1
Test-Case "the step scheduler behaves as its cases expect (tests\test-stepsched.ps1)" `
    @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") } "pass" @("cases, 0 failed")
# The host suites' compiler runs in a child cmd with the toolchain's own environment
# (Invoke-ToolCmd), and tests\run-host-tests.ps1 stamps that environment: the variables
# the child's lines set, %PATH% expanded, and the toolchain's folders on its PATH.
Import-Module (Join-Path $repo "scripts\build-programs.psm1") -Force
$tk = "X:\kit"
$te = Get-ToolEnvTable @{ Msvc6 = $tk; Wdk = "X:\wdk"; Watcom = ""; Ddk98 = "" } "msvc6"
Test-Fact "the host suites' stamp reads the toolchain's own INCLUDE and LIB, not this process's" `
    (($te.Vars["INCLUDE"] -eq "$tk\VC98\Include") -and ($te.Vars["LIB"] -eq "$tk\VC98\Lib"))
Test-Fact "the host suites' stamp reads the toolchain's PATH, this process's expanded after its folders" `
    (($te.Vars["PATH"] -eq "$tk\VC98\Bin;$tk\Common\MSDev98\Bin;$($env:PATH)") -and
     ((@($te.ToolDirs) -join "|") -eq "$tk\VC98\Bin|$tk\Common\MSDev98\Bin"))

}
if (Select-CheckGroup 29) {
# ---- the names check (scripts\check-names.ps1; design record 0017, B2 and B4) ----

$asc = [System.Text.Encoding]::ASCII
$wide = [System.Text.Encoding]::Unicode
# An image the import check passes, with a string appended after it.
# The images of these cases sit outside the outputs the check's table of
# parts lists (out\wdm\<arch>\<flavour>\cm), so no arrival is asked of
# them; the check reads every rdcucm.sys by name wherever it is.
$fx = New-Fixture "names-planted-image"
Write-Binary (Join-Path $fx "out/names/release/rdcucm.sys") (New-NamesImage ($asc.GetBytes("xhcicm.sys")))
Write-Text (Join-Path $fx "scripts/imports/rdcucm.sys-x86.allow") ($ntosList)
Test-Case "a string xhcicm.sys planted in rdcucm.sys stops the build at the names check" (Invoke-Build $fx) "fail" `
    @("== names check", "out\names\release\rdcucm.sys: narrow string at offset", "'xhcicm.sys' names xhcicm", "names check failed") @("BUILD PASSED")
$fx = New-Fixture "names-planted-net"
Write-Binary (Join-Path $fx "out/names/release/rdcunet6.sys") (New-NamesImage ($wide.GetBytes("xhcinet6 3.6.0.0")))
Test-Case "a wide xhcinet6 planted in rdcunet6.sys fails the names check (design record 0032, B2)" (Invoke-Names $fx) "fail" `
    @("out\names\release\rdcunet6.sys: wide string at offset", "names xhcinet")
$fx = New-Fixture "names-planted-netinf"
Write-Text (Join-Path $fx "src/wdm/net/rdcunet.inf") @("[Version]", "; as xhcinet.inf does")
Test-Case "an INF of src\wdm\net naming xhcinet.inf fails the names check" (Invoke-Names $fx) "fail" `
    @("src\wdm\net\rdcunet.inf: line 2", "names xhcinet")

$fx = New-Fixture "names-kept"
Write-Binary (Join-Path $fx "out/names/release/rdcucm.sys") (New-NamesImage ($asc.GetBytes("xHCI98")))
Write-Text (Join-Path $fx "scripts/imports/rdcucm.sys-x86.allow") ($ntosList)
# The repository's own row of the vendor text, as it stands.
$keptRow = @([System.IO.File]::ReadAllLines((Join-Path $repo "scripts\names\kept.allow")) | Where-Object { $_.StartsWith("rdcucm.sys | xHCI98 | ") })
Test-Fact "the repository's kept list holds the row of the vendor text xHCI98 in rdcucm.sys" ($keptRow.Count -eq 1)
Write-Text (Join-Path $fx "scripts/names/kept.allow") (@("# fixture") + $keptRow)
Test-Case "the kept XDomain vendor text xHCI98 in rdcucm.sys passes, by the repository's kept row" (Invoke-Build $fx) "pass" `
    @("OK: names check: 1 image(s) and 0 INF or .def file(s)", "1 kept string(s) by 1 row(s)", "BUILD PASSED")
Write-Binary (Join-Path $fx "out/names/release/rdcucm.sys") (New-NamesImage ($asc.GetBytes("xHCI98 planted")))
Test-Case "the kept text inside a longer string is not the kept string" (Invoke-Names $fx) "fail" `
    @("'xHCI98 planted' names xHCI98", "the row is stale")
Write-Binary (Join-Path $fx "out/names/release/rdcucm.sys") (New-NamesImage ($asc.GetBytes("rdcucm")))
Test-Case "a kept row whose image no longer holds its string is stale" (Invoke-Names $fx) "fail" @("'xHCI98' is kept in rdcucm.sys, but no rdcucm.sys read holds it")
Remove-Item -LiteralPath (Join-Path $fx "out/names/release/rdcucm.sys")
Write-Binary (Join-Path $fx "out/tools/RDCUMARK.EXE") (New-NamesImage ($asc.GetBytes("xHCI98")))
Test-Case "the kept text in another image than its row names fails" (Invoke-Names $fx) "fail" `
    @("out\tools\RDCUMARK.EXE: narrow string", "'xHCI98' names xHCI98")
Remove-Item -LiteralPath (Join-Path $fx "out/tools/RDCUMARK.EXE")
Test-Case "in a full scan, a kept row whose file is not found at all is stale" (Invoke-Names $fx) "fail" `
    @("'xHCI98' is kept in rdcucm.sys, but no rdcucm.sys was found to read; the row is stale")
Write-Binary (Join-Path $fx "out/other/RDCUPFW.SYS") (New-NamesImage ($asc.GetBytes("rdcupfw")))
Test-Case "in a scan of -Path files, a kept row for a file not among them is not judged" `
    (Invoke-Script $fx "check-names.ps1" @("-Path", (Join-Path $fx "out/other/RDCUPFW.SYS"))) "pass" @("OK: names check: 1 image(s)", "the files named")

}
if (Select-CheckGroup 30) {
# ---- the older systems' INF check (scripts\check-wwinf.ps1; record 0053, Q1108) ----

function Invoke-WwInf { param([string]$Fixture, [string[]]$Arguments = @()) return Invoke-Script $Fixture "check-wwinf.ps1" $Arguments }
# An INF of the form, line by line; each case below changes one thing.
$wwGood = @("[Version]", 'Signature="$CHICAGO$"', "Class=HIDClass", "ClassGUID={745a17a0-74d3-11d0-b6fe-00a0c90f57da}",
            "Provider=%P%", "DriverVer=@DRIVERVER_DATE@,0.1.0.0", "[DestinationDirs]", "M.Copy=10,System32\Drivers",
            "[SourceDisksNames]", "1=%P%,,,", "[SourceDisksFiles]", "rdcuxx.sys=1", "[Manufacturer]", "%P%=Mods",
            "[Mods]", "%D%=M,USB\Class_03&SubClass_01", "%D%=M,USB\Class_03", "[M]", "AddReg=M.AddReg",
            "[M.Copy]", "rdcuxx.sys", "[M.AddReg]", "HKR,,DevLoader,,*WDMKIT", "HKR,,NTMPDriver,,rdcuxx.sys", "[M.NT]", "CopyFiles=M.Copy",
            "[M.NT.Services]", "AddService=rdcuxx,0x00000002,M.Service", "[M.Service]", "ServiceType=1", "StartType=3", "ErrorControl=1",
            "ServiceBinary=%12%\rdcuxx.sys", "[Strings]", 'P="fixture"', 'D="fixture device"')
$fx = New-Fixture "wwinf"
$wwInf = Join-Path $fx "src/wdm/class/rdcuxx.inf"
Test-Case "with no INF in src\wdm\class the older systems' INF check passes and says so" (Invoke-WwInf $fx) "pass" @("no INF in src\wdm\class")
Write-Text $wwInf $wwGood
Test-Case "an INF of the form passes, its image named" (Invoke-WwInf $fx) "pass" @("1 INF(s): rdcuxx.inf (rdcuxx.sys)")
$wwCases = @(
    @{ Name = "a Windows 95 CopyFiles directive"; From = "[M]"; To = "[M]`r`nCopyFiles=M.Copy"; Has = @("[m] must omit CopyFiles on Windows 95") },
    @{ Name = "an INF naming *NTKERN"; From = "HKR,,DevLoader,,*WDMKIT"; To = "HKR,,DevLoader,,*ntkern"; Has = @("names *NTKERN", "does not write HKR,,DevLoader,,*WDMKIT once") },
    @{ Name = "a decorated models entry"; From = "%P%=Mods"; To = "%P%=Mods,NTx86.5.1"; Has = @("names a decoration") },
    @{ Name = "a decorated models section"; From = "[Strings]"; To = "[Mods.NTx86.5.1]`r`n%D%=M,USB\Class_03`r`n[Strings]"; Has = @("[mods.ntx86.5.1] is a decorated models section") },
    @{ Name = "no .NT install section"; From = "[M.NT]"; To = "[M.Other]"; Has = @("[m.nt] is missing") },
    @{ Name = "an .NTx86 install section beside .NT"; From = "[M.NT.Services]"; To = "[M.NTx86]`r`nCopyFiles=M.Copy`r`n[M.NT.Services]"; Has = @("[m.ntx86] is there") },
    @{ Name = "a service without the flag 0x2"; From = "AddService=rdcuxx,0x00000002,M.Service"; To = "AddService=rdcuxx,0,M.Service"; Has = @("adds no service with the flag 0x2") },
    @{ Name = "a ServiceBinary of another file"; From = "ServiceBinary=%12%\rdcuxx.sys"; To = "ServiceBinary=%12%\other.sys"; Has = @("has no ServiceBinary %12%\rdcuxx.sys") },
    @{ Name = "an NTMPDriver of another file"; From = "HKR,,NTMPDriver,,rdcuxx.sys"; To = "HKR,,NTMPDriver,,other.sys"; Has = @("does not write HKR,,NTMPDriver,,rdcuxx.sys once") },
    @{ Name = "a dated DriverVer"; From = "DriverVer=@DRIVERVER_DATE@,0.1.0.0"; To = "DriverVer=01/01/2026,0.1.0.0"; Has = @("DriverVer is not @DRIVERVER_DATE@") },
    @{ Name = "two files in [SourceDisksFiles]"; From = "rdcuxx.sys=1"; To = "rdcuxx.sys=1`r`nmore.sys=1"; Has = @("names 2 file(s), not one image") },
    @{ Name = "an image name past 8.3"; From = "rdcuxx.sys=1"; To = "rdcuxxlong.sys=1"; Has = @("the image rdcuxxlong.sys is not a .sys within 8.3") },
    @{ Name = "a PCI id in the models"; From = "%D%=M,USB\Class_03`r`n"; To = "%D%=M,PCI\CC_0C0300`r`n"; Has = @("id 'PCI\CC_0C0300' is not a USB\ id") },
    @{ Name = "a DevLoader written on NT"; From = "[M.NT]`r`nCopyFiles=M.Copy"; To = "[M.NT]`r`nCopyFiles=M.Copy`r`nAddReg=M.AddReg"; Has = @("[m.nt] writes a DevLoader") },
    @{ Name = "the image not copied on NT"; From = "[M.NT]`r`nCopyFiles=M.Copy"; To = "[M.NT]"; Has = @("[m.nt] does not copy rdcuxx.sys") },
    @{ Name = "a Windows NT signature"; From = 'Signature="$CHICAGO$"'; To = 'Signature="$Windows NT$"'; Has = @("has no Signature") },
    @{ Name = "no Class"; From = "Class=HIDClass`r`n"; To = ""; Has = @("[Version] has no single Class") },
    @{ Name = "no DriverVer"; From = "DriverVer=@DRIVERVER_DATE@,0.1.0.0`r`n"; To = ""; Has = @("DriverVer is not @DRIVERVER_DATE@") },
    @{ Name = "two DriverVer lines"; From = "DriverVer=@DRIVERVER_DATE@,0.1.0.0"; To = "DriverVer=@DRIVERVER_DATE@,0.1.0.0`r`nDriverVer=@DRIVERVER_DATE@,0.2.0.0"; Has = @("DriverVer is not @DRIVERVER_DATE@") },
    @{ Name = "a DWORD type in a class INF's Windows 95 section"; From = "HKR,,NTMPDriver,,rdcuxx.sys"; To = "HKR,,NTMPDriver,,rdcuxx.sys`r`nHKR,,RdcUsbX,0x00010001,1"; Has = @("[m.addreg], which Windows 95 reads, writes RdcUsbX with the flags 0x00010001") },
    @{ Name = "an .NTx86.Services section beside .NT.Services"; From = "[M.Service]"; To = "[M.NTx86.Services]`r`nAddService=rdcuxx,0,M.Service`r`n[M.Service]"; Has = @("[m.ntx86.services] is there") }
)
$wwText = ($wwGood -join "`r`n") + "`r`n"
foreach ($c in $wwCases) {
    # Case count: 21
    Test-Fact "the fixture INF holds the text the case '$($c.Name)' changes" ($wwText.Contains($c.From))
    [System.IO.File]::WriteAllBytes($wwInf, [System.Text.Encoding]::ASCII.GetBytes($wwText.Replace($c.From, $c.To)))
    # Case count: 21
    Test-Case "$($c.Name) fails the older systems' INF check" (Invoke-WwInf $fx) "fail" (@("older systems' INF check: 1 of 1") + $c.Has)
}
Write-Text $wwInf $wwGood
Write-Text (Join-Path $fx "src/wdm/class/rdcuxxxxx.inf") $wwGood
Test-Case "an INF name past 8.3 fails" (Invoke-WwInf $fx) "fail" @("rdcuxxxxx.inf: the file name is not within 8.3")
Test-Case "with -Path, the file named alone is read" (Invoke-WwInf $fx @("-Path", $wwInf)) "pass" @("1 INF(s): rdcuxx.inf (rdcuxx.sys)")
Test-Case "the repository's own INFs of src\wdm\class pass" (Invoke-Script $fx "check-wwinf.ps1" @("-Path", (Join-Path $repo "src\wdm\class\rdcuhdu.inf"))) "pass" @("rdcuhdu.inf (rdcuhdu.sys)")
# Record 0082: the installer prestages the Windows 95 monitor.
$prnInf = Join-Path $fx "src/wdm/class/rdcuprnw.inf"
$prnText = [System.IO.File]::ReadAllText((Join-Path $repo "src/wdm/class/rdcuprnw.inf"))
Write-Text $prnInf @($prnText)
Test-Case "older printer INF passes" (Invoke-WwInf $fx @("-Path", $prnInf)) "pass" @("rdcuprnw.inf (rdcuprn.sys)")
foreach ($change in @(
    @{ From = "rdcuprmn.dll=1"; To = ""; Has = "must carry rdcuprmn.dll once" },
    @{ From = "[RDCUPRN.NT]`r`nCopyFiles=RDCUPRN.Copy"; To = "[RDCUPRN.NT]`r`nCopyFiles=RDCUPRN.Copy,@rdcuprmn.dll"; Has = "NT section must not copy its monitor" }
)) {
    [System.IO.File]::WriteAllText($prnInf, $prnText.Replace($change.From, $change.To), [System.Text.Encoding]::ASCII)
    # Case count: 2
    Test-Case "printer invariant $($change.Has)" (Invoke-WwInf $fx @("-Path", $prnInf)) "fail" @($change.Has)
}
Remove-Item -LiteralPath $prnInf
$unitInf = Join-Path $fx "src/wdm/class/rdcumsiw.inf"
$unitText = [IO.File]::ReadAllText((Join-Path $repo "src/wdm/class/rdcumsiw.inf"))
Write-Text $unitInf @($unitText)
Test-Case "Windows 95 storage-unit INF passes" (Invoke-WwInf $fx @("-Path", $unitInf)) "pass" @("rdcumsiw.inf (rdcumsio.pdr)")
[IO.File]::WriteAllText($unitInf, $unitText.Replace("[Child]", "[Child]`r`nCopyFiles=@RDCUMSIO.PDR"), [Text.Encoding]::ASCII)
Test-Case "Windows 95 storage-unit INF cannot copy the port driver" (Invoke-WwInf $fx @("-Path", $unitInf)) "fail" @("[child] must use the prestaged Windows 95 port driver")
# HOSTCTL's raw scan of ids (hostctl.c, infIds) and its one AddReg line
# (infValue), for every INF (design record 0053, section 11).
$fx = New-Fixture "wwinf-scan"
$wwInf = Join-Path $fx "src/wdm/class/rdcuxx.inf"
Write-Text $wwInf $wwGood
$wwScanCases = @(
    @{ Name = "a USB class id in a comment"; From = "[M.Copy]"; To = "; as USB\Class_09 has it`r`n[M.Copy]"; Has = @("spells a hardware id outside a models line") },
    @{ Name = "a PCI vendor id in another section"; From = "[M.Copy]`r`nrdcuxx.sys"; To = "[M.Copy]`r`nrdcuxx.sys`r`nPCI\VEN_8086.sys"; Has = @("spells a hardware id outside a models line") },
    @{ Name = "a USB vendor id in a models line's comment"; From = "%D%=M,USB\Class_03`r`n"; To = "%D%=M,USB\Class_03 ; not USB\VID_1234`r`n"; Has = @("spells a hardware id outside a models line") },
    @{ Name = "two AddReg lines in the Windows 95 form"; From = "AddReg=M.AddReg"; To = "AddReg=M.AddReg`r`nAddReg=M.AddReg"; Has = @("[m] has more than one AddReg line") }
)
foreach ($c in $wwScanCases) {
    # Case count: 4
    Test-Fact "the fixture INF holds the text the case '$($c.Name)' changes" ($wwText.Contains($c.From))
    [System.IO.File]::WriteAllBytes($wwInf, [System.Text.Encoding]::ASCII.GetBytes($wwText.Replace($c.From, $c.To)))
    # Case count: 4
    Test-Case "$($c.Name) fails the older systems' INF check" (Invoke-WwInf $fx) "fail" (@("older systems' INF check: 1 of 1") + $c.Has)
}
# An INF of src\wdm\class that is not for these systems (rdcuvdu.inf, the webcam driver's, which
# serves Windows 98 and later) is not read; the same text under another name is.
$fx = New-Fixture "wwinf-notolder"
Write-Text (Join-Path $fx "src/wdm/class/rdcuxx.inf") $wwGood
Write-Text (Join-Path $fx "src/wdm/class/rdcuvdu.inf") "not an INF of the older form`r`n"
Test-Case "rdcuvdu.inf, not for the older systems, is left out of the older systems' INF check" (Invoke-WwInf $fx) "pass" @("1 INF(s)")
Write-Text (Join-Path $fx "src/wdm/class/rdcuyy.inf") "not an INF of the older form`r`n"
Test-Case "the same text under another name fails the older systems' INF check" (Invoke-WwInf $fx) "fail" @("older systems' INF check: 1 of 2")
# A class INF with no Windows 95 install section fails (design record 0071;
# question 1807): the storage front end serves Windows 95 too, so no class
# INF is read by its .NT section alone.
$wwNtOnly = @("[Version]", 'Signature="$CHICAGO$"', "Class=HIDClass", "ClassGUID={745a17a0-74d3-11d0-b6fe-00a0c90f57da}",
              "Provider=%P%", "DriverVer=@DRIVERVER_DATE@,0.1.0.0", "[DestinationDirs]", "M.Copy=10,System32\Drivers",
              "[SourceDisksNames]", "1=%P%,,,", "[SourceDisksFiles]", "rdcuxx.sys=1", "[Manufacturer]", "%P%=Mods",
              "[Mods]", "%D%=M,USB\Class_03&SubClass_01", "[M.NT]", "CopyFiles=M.Copy", "[M.Copy]", "rdcuxx.sys",
              "[M.NT.Services]", "AddService=rdcuxx,0x00000002,M.Service", "[M.Service]", "ServiceType=1", "StartType=3", "ErrorControl=1",
              "ServiceBinary=%12%\rdcuxx.sys", "[Strings]", 'P="fixture"', 'D="fixture device"')
$fx = New-Fixture "wwinf-ntonly"
Write-Text (Join-Path $fx "src/wdm/class/rdcumscw.inf") $wwNtOnly
Test-Case "a class INF with no Windows 95 install section fails" (Invoke-WwInf $fx) "fail" @("older systems' INF check: 1 of 1", "the install section [m] is missing")
# This repository's own images' INFs (src\wdm\rdcuxhcw.inf and the others
# of check-wwinf.ps1's $busInfs), each held to its Windows 98 INF.
$ww98 = @("[Version]", 'Signature="$CHICAGO$"', "Class=USB", "ClassGUID={36FC9E60-C465-11CF-8056-444553540000}", "Provider=%P%",
          "DriverVer=@DRIVERVER_DATE@,0.1.0.0", "[Manufacturer]", "%P%=Xm,NTx86.5.1", "[Xm]", "%D%=X.Dev,PCI\CC_0C0330",
          "%D%=X.Dev,PCI\VEN_1B36&DEV_000D", "%R%=R.Dev,USB\RDCUXHCI_ROOT_HUB", "[Xm.NTx86.5.1]", "%D%=X.Dev,PCI\CC_0C0330",
          "[SourceDisksNames]", "1=%P%,,,", "[SourceDisksFiles]", "rdcuxhci.sys=1", "rdcuhlpr.sys=1",
          "[X.Dev]", "AddReg=X.AddReg", "CopyFiles=X.Copy", "[X.AddReg]", "HKR,,DevLoader,,*NTKERN", "HKR,,NTMPDriver,,rdcuxhci.sys",
          'HKR,,EnumPropPages,,"sysclass.dll,USBControllerPropPage"', "HKR,,RdcUsbA,0x00010003,1", "[X.Copy]", "rdcuxhci.sys",
          "[X.Dev.NTx86]", "AddReg=X.NTVals,X.NTMore", "CopyFiles=X.Copy", "[X.NTVals]", "HKR,,RdcUsbA,0x00010003,1",
          'HKR,,EnumPropPages32,,"usbui.dll,USBControllerPropPageProvider"', "[X.NTMore]", "HKR,,RdcUsbB,0x00010003,2",
          "[X.Dev.NTx86.Services]", "AddService=rdcuxhci,0x00000002,X.Svc", "[X.Svc]", "ServiceBinary=%12%\rdcuxhci.sys",
          "[R.Dev]", "AddReg=R.AddReg", "[R.AddReg]", "HKR,,DevLoader,,*NTKERN", "HKR,,NTMPDriver,,rdcuxhci.sys",
          "[R.Dev.NTx86]", "[R.Dev.NTx86.Services]", "AddService=rdcuxhci,0x00000002,X.Svc", "[Strings]", 'P="fixture"', 'D="fixture"', 'R="fixture"')
$wwBus = @("[Version]", 'Signature="$CHICAGO$"', "Class=USB", "ClassGUID={36FC9E60-C465-11CF-8056-444553540000}", "Provider=%P%",
           "DriverVer=@DRIVERVER_DATE@,0.1.0.0", "[Manufacturer]", "%P%=Xm", "[Xm]", "%D%=X.Dev,PCI\CC_0C0330",
           "%D%=X.Dev,PCI\VEN_1B36&DEV_000D", "%R%=R.Dev,USB\RDCUXHCI_ROOT_HUB",
           "[DestinationDirs]", "Pages.CopyFiles=11", "[Pages.CopyFiles]", "rdcupg.dll",
           "[SourceDisksNames]", "1=%P%,,,", "[SourceDisksFiles]", "rdcuxhci.sys=1", "rdcupg.dll=1",
           "[X.Dev]", "AddReg=X.Load,X.Vals", "CopyFiles=X.Copy", "[X.Load]", "HKR,,DevLoader,,*WDMKIT", "HKR,,NTMPDriver,,rdcuxhci.sys",
           "[X.Vals]", "HKR,,RdcUsbA,3,01,00,00,00", "[X.Copy]", "rdcuxhci.sys,,rdcuxhci.tmp",
           "[X.Dev.NT]", "AddReg=X.NTVals", "CopyFiles=X.Copy", "[X.NTVals]", "HKR,,RdcUsbA,0x00010003,1", "HKR,,RdcUsbB,0x00010003,2",
           "[X.Dev.NT.Services]", "AddService=rdcuxhci,0x00000002,X.Svc", "[X.Svc]", "ServiceBinary=%12%\rdcuxhci.sys",
           "[R.Dev]", "AddReg=X.Load", "[R.Dev.NT]", "[R.Dev.NT.Services]", "AddService=rdcuxhci,0x00000002,X.Svc",
           "[Strings]", 'P="fixture"', 'D="fixture"', 'R="fixture"')
$fx = New-Fixture "wwinf-bus"
$busInf = Join-Path $fx "src/wdm/rdcuxhcw.inf"
Write-Text (Join-Path $fx "src/wdm/rdcuxhci.inf") $ww98
Test-Case "a Windows 98 INF of this repository's without its older systems' INF fails" (Invoke-WwInf $fx) "fail" @("src\wdm\rdcuxhcw.inf: missing, beside src\wdm\rdcuxhci.inf")
Write-Text $busInf $wwBus
Test-Case "an image's INF of the form, its ids and values its Windows 98 INF's, passes" (Invoke-WwInf $fx) "pass" @("1 INF(s): rdcuxhcw.inf (rdcuxhci.sys; ids and values as rdcuxhci.inf's)")
$wwBusText = ($wwBus -join "`r`n") + "`r`n"
$wwBusCases = @(
    @{ Name = "a missing property-page DLL source entry"; From = "rdcupg.dll=1`r`n"; To = ""; Has = @("[SourceDisksFiles] must name rdcupg.dll once") },
    @{ Name = "a property-page DLL destination outside the system directory"; From = "Pages.CopyFiles=11"; To = "Pages.CopyFiles=10"; Has = @("Pages.CopyFiles must target the system directory") },
    @{ Name = "a child's section that copies the image"; From = "[R.Dev]`r`nAddReg=X.Load"; To = "[R.Dev]`r`nAddReg=X.Load`r`nCopyFiles=X.Copy"; Has = @("[r.dev] copies files") },
    @{ Name = "a controller's section that does not copy the image"; From = "[X.Dev]`r`nAddReg=X.Load,X.Vals`r`nCopyFiles=X.Copy"; To = "[X.Dev]`r`nAddReg=X.Load,X.Vals"; Has = @("[x.dev] does not copy rdcuxhci.sys") },
    @{ Name = "an id of the Windows 98 INF left out"; From = "%D%=X.Dev,PCI\VEN_1B36&DEV_000D`r`n"; To = ""; Has = @("rdcuxhci.inf names PCI\VEN_1B36&DEV_000D in its undecorated models; this file does not") },
    @{ Name = "an id the Windows 98 INF does not have"; From = "%D%=X.Dev,PCI\CC_0C0330`r`n"; To = "%D%=X.Dev,PCI\CC_0C0330`r`n%D%=X.Dev,PCI\CC_0C0320`r`n"; Has = @("PCI\CC_0C0320 is neither in rdcuxhci.inf's undecorated models nor one this file adds") },
    @{ Name = "a value other than the Windows 98 INF's on Windows 95"; From = "[X.Vals]`r`nHKR,,RdcUsbA,3,01,00,00,00"; To = "[X.Vals]`r`nHKR,,RdcUsbA,3,00,00,00,00"; Has = @("[x.dev] on Windows 95 writes \rdcusba as 65539|0, rdcuxhci.inf's [x.dev] on Windows 98 as 65539|1") },
    @{ Name = "a value of the Windows 2000 path missing from the NT path"; From = "HKR,,RdcUsbB,0x00010003,2`r`n"; To = ""; Has = @("[x.dev.nt] on NT does not write \rdcusbb, which rdcuxhci.inf's [x.dev.ntx86] writes on Windows 2000") },
    @{ Name = "a value the Windows 98 INF does not write"; From = "[X.Vals]`r`nHKR,,RdcUsbA,3,01,00,00,00"; To = "[X.Vals]`r`nHKR,,RdcUsbA,3,01,00,00,00`r`nHKR,,RdcUsbC,3,01,00,00,00"; Has = @("[x.dev] on Windows 95 writes \rdcusbc, which rdcuxhci.inf's [x.dev] does not write on Windows 98") },
    @{ Name = "a DWORD type in a section Windows 95 reads"; From = "[X.Vals]`r`nHKR,,RdcUsbA,3,01,00,00,00"; To = "[X.Vals]`r`nHKR,,RdcUsbA,0x00010003,1"; Has = @("[x.vals], which Windows 95 reads, writes RdcUsbA with the flags 0x00010003: Windows 95's setup has no such type") },
    @{ Name = "a Windows 95 value of one byte of binary"; From = "[X.Vals]`r`nHKR,,RdcUsbA,3,01,00,00,00"; To = "[X.Vals]`r`nHKR,,RdcUsbA,3,01"; Has = @("[x.dev] on Windows 95 writes \rdcusba as 3|01, rdcuxhci.inf's [x.dev] on Windows 98 as 65539|1") },
    @{ Name = "a Windows 95 value of four bytes in the wrong order"; From = "[X.Vals]`r`nHKR,,RdcUsbA,3,01,00,00,00"; To = "[X.Vals]`r`nHKR,,RdcUsbA,3,00,00,00,01"; Has = @("[x.dev] on Windows 95 writes \rdcusba as 65539|16777216, rdcuxhci.inf's [x.dev] on Windows 98 as 65539|1") },
    @{ Name = "a USB class id in an image's INF"; From = "%R%=R.Dev,USB\RDCUXHCI_ROOT_HUB"; To = "%R%=R.Dev,USB\Class_09"; Has = @("id 'USB\Class_09' is neither a PCI id nor this project's own child id") },
    @{ Name = "a section bound by a controller's id and a child's"; From = "%R%=R.Dev,USB\RDCUXHCI_ROOT_HUB"; To = "%R%=X.Dev,USB\RDCUXHCI_ROOT_HUB"; Has = @("[x.dev] is bound by a controller's PCI id and a child's id both") },
    @{ Name = "an id bound to a second install section"; From = "%R%=R.Dev,USB\RDCUXHCI_ROOT_HUB`r`n"; To = "%R%=R.Dev,USB\RDCUXHCI_ROOT_HUB`r`n%D%=R.Dev,PCI\CC_0C0330`r`n"; Has = @("id 'PCI\CC_0C0330' is bound to [x.dev] and to [r.dev]") }
)
foreach ($c in $wwBusCases) {
    # Case count: 15
    Test-Fact "the fixture image INF holds the text the case '$($c.Name)' changes" ($wwBusText.Contains($c.From))
    [System.IO.File]::WriteAllBytes($busInf, [System.Text.Encoding]::ASCII.GetBytes($wwBusText.Replace($c.From, $c.To)))
    # Case count: 15
    Test-Case "$($c.Name) fails the older systems' INF check" (Invoke-WwInf $fx) "fail" (@("older systems' INF check: 1 of 1") + $c.Has)
}
Remove-Item -LiteralPath (Join-Path $fx "src/wdm/rdcuxhci.inf")
Write-Text $busInf $wwBus
Test-Case "an image's older systems' INF without its Windows 98 INF fails" (Invoke-WwInf $fx) "fail" @("src\wdm\rdcuxhcw.inf: src\wdm\rdcuxhci.inf, the Windows 98 INF it is held to, is missing")
# rdcuehcw.inf's own ids beyond rdcuehci.inf's (design record 0052,
# section 8): each must be there.
$fx = New-Fixture "wwinf-ehci"
$toEhci = { param([string]$t) $t.Replace("rdcuxhci", "rdcuehci").Replace("RDCUXHCI_ROOT_HUB", "RDCUEHCI_ROOT_HUB").Replace("PCI\CC_0C0330", "PCI\CC_0C0320").Replace("%D%=X.Dev,PCI\VEN_1B36&DEV_000D`r`n", "") }
$eh98 = & $toEhci (($ww98 -join "`r`n") + "`r`n")
$ehBus = (& $toEhci $wwBusText).Replace("%D%=X.Dev,PCI\CC_0C0320`r`n", "%D%=X.Dev,PCI\CC_0C0300`r`n%D%=X.Dev,PCI\CC_0C0310`r`n%D%=X.Dev,PCI\CC_0C0320`r`n%D%=X.Dev,PCI\VEN_1033&DEV_00E0`r`n%D%=X.Dev,PCI\VEN_1106&DEV_3104`r`n%D%=X.Dev,PCI\VEN_8086&DEV_24CD`r`n%D%=X.Dev,PCI\VEN_8086&DEV_293A`r`n%D%=X.Dev,PCI\VEN_8086&DEV_293C`r`n").Replace("%R%=R.Dev,USB\RDCUEHCI_ROOT_HUB`r`n", "%R%=R.Dev,USB\RDCUUHCI_ROOT_HUB`r`n%R%=R.Dev,USB\RDCUOHCI_ROOT_HUB`r`n%R%=R.Dev,USB\RDCUEHCI_ROOT_HUB`r`n")
$ehBus += "[Ehci.Settings.AddReg]`r`nHKR,,RdcUsbInterruptMode,0x00010003,0`r`n[Ehci.Settings95.AddReg]`r`nHKR,,RdcUsbInterruptMode,3,00,00,00,00`r`n"
$ehInf = Join-Path $fx "src/wdm/ehci/rdcuehcw.inf"
Write-Text (Join-Path $fx "src/wdm/ehci/rdcuehci.inf") @($eh98.TrimEnd("`r", "`n") -split "`r`n")
[System.IO.File]::WriteAllBytes($ehInf, [System.Text.Encoding]::ASCII.GetBytes($ehBus))
Test-Case "rdcuehcw.inf with its UHCI and OHCI lines beside rdcuehci.inf's passes" (Invoke-WwInf $fx) "pass" @("1 INF(s): rdcuehcw.inf (rdcuehci.sys; ids and values as rdcuehci.inf's)")
foreach ($line in @("%D%=X.Dev,PCI\CC_0C0300", "%D%=X.Dev,PCI\CC_0C0310", "%R%=R.Dev,USB\RDCUUHCI_ROOT_HUB", "%R%=R.Dev,USB\RDCUOHCI_ROOT_HUB",
        "%D%=X.Dev,PCI\VEN_1033&DEV_00E0", "%D%=X.Dev,PCI\VEN_1106&DEV_3104", "%D%=X.Dev,PCI\VEN_8086&DEV_24CD", "%D%=X.Dev,PCI\VEN_8086&DEV_293A", "%D%=X.Dev,PCI\VEN_8086&DEV_293C")) {
    $id = ($line -split ",")[1]
    # Case count: 9
    Test-Fact "the fixture rdcuehcw.inf holds $line" ($ehBus.Contains("$line`r`n"))
    [System.IO.File]::WriteAllBytes($ehInf, [System.Text.Encoding]::ASCII.GetBytes($ehBus.Replace("$line`r`n", "")))
    # Case count: 9
    Test-Case "rdcuehcw.inf without its line for $id fails" (Invoke-WwInf $fx) "fail" @("$id, which this file adds beyond rdcuehci.inf's ids, is not in its models")
}
# The real EHCI pair, held value for value to rdcuehci.inf: rdcuehcw.inf now
# writes RdcUsbForceBulkOnly 0 (function-drivers record 0057), as rdcuehci.inf
# does.
$fx = New-Fixture "wwinf-ehci-values"
$ehInf = Join-Path $fx "src/wdm/ehci/rdcuehcw.inf"
Write-Text (Join-Path $fx "src/wdm/ehci/rdcuehci.inf") ([System.IO.File]::ReadAllLines((Join-Path $repo "src/wdm/ehci/rdcuehci.inf")))
$ehBus = [System.IO.File]::ReadAllText((Join-Path $repo "src/wdm/ehci/rdcuehcw.inf"))
[System.IO.File]::WriteAllBytes($ehInf, [System.Text.Encoding]::ASCII.GetBytes($ehBus))
Test-Case "the real EHCI INF pair passes, its values rdcuehci.inf's" (Invoke-WwInf $fx) "pass" @("1 INF(s): rdcuehcw.inf")
$ehValueCases = @(
    @{ Name = "NT Bulk-Only set to one"; From = "HKR,,RdcUsbForceBulkOnly,0x00010003,0"; To = "HKR,,RdcUsbForceBulkOnly,0x00010003,1"; Has = @("on NT writes \rdcusbforcebulkonly as 65539|1, rdcuehci.inf's [ehci.dev.ntx86] on Windows 2000 as 65539|0") },
    @{ Name = "Windows 95 Bulk-Only set to one"; From = "HKR,,RdcUsbForceBulkOnly,3,00,00,00,00"; To = "HKR,,RdcUsbForceBulkOnly,3,01,00,00,00"; Has = @("on Windows 95 writes \rdcusbforcebulkonly as 65539|1, rdcuehci.inf's [ehci.dev] on Windows 98 as 65539|0") },
    @{ Name = "Windows 95 Bulk-Only value missing"; From = "HKR,,RdcUsbForceBulkOnly,3,00,00,00,00`r`n"; To = ""; Has = @("on Windows 95 does not write \rdcusbforcebulkonly, which rdcuehci.inf's [ehci.dev] writes on Windows 98") },
    @{ Name = "NT Bulk-Only value missing"; From = "HKR,,RdcUsbForceBulkOnly,0x00010003,0`r`n"; To = ""; Has = @("on NT does not write \rdcusbforcebulkonly, which rdcuehci.inf's [ehci.dev.ntx86] writes on Windows 2000") },
    @{ Name = "another EHCI value differs"; From = "HKR,,RdcUsbBulkOnlyOwnId,0x00010003,1"; To = "HKR,,RdcUsbBulkOnlyOwnId,0x00010003,0"; Has = @("on NT writes \rdcusbbulkonlyownid as 65539|0, rdcuehci.inf's [ehci.dev.ntx86] on Windows 2000 as 65539|1") }
)
foreach ($c in $ehValueCases) {
    # Case count: 5
    Test-Fact "the EHCI INF holds the text the case '$($c.Name)' changes" ($ehBus.Contains($c.From))
    [System.IO.File]::WriteAllBytes($ehInf, [System.Text.Encoding]::ASCII.GetBytes($ehBus.Replace($c.From, $c.To)))
    # Case count: 5
    Test-Case "$($c.Name) fails the older systems' INF check" (Invoke-WwInf $fx) "fail" (@("older systems' INF check: 1 of 1") + $c.Has)
}
# The real xHCI pair matches value for value, including Bulk-Only 0
# (design record 0079, section 8, question 1920).
$fx = New-Fixture "wwinf-xhci-values"
$xhInf = Join-Path $fx "src/wdm/rdcuxhcw.inf"
Write-Text (Join-Path $fx "src/wdm/rdcuxhci.inf") ([System.IO.File]::ReadAllLines((Join-Path $repo "src/wdm/rdcuxhci.inf")))
$xhBus = [System.IO.File]::ReadAllText((Join-Path $repo "src/wdm/rdcuxhcw.inf"))
[System.IO.File]::WriteAllBytes($xhInf, [System.Text.Encoding]::ASCII.GetBytes($xhBus))
Test-Case "the real xHCI INF pair passes, its values rdcuxhci.inf's" (Invoke-WwInf $fx) "pass" @("1 INF(s): rdcuxhcw.inf")
$xhValueCases = @(
    @{ Name = "a missing xHCI controller-page registration"; From = "AddReg=Xhci.Load,Xhci.AddReg,Controller.Page"; To = "AddReg=Xhci.Load,Xhci.AddReg"; Has = @("[xhci.dev] must register rdcupg.dll,ControllerPage once") },
    @{ Name = "an xHCI NT controller that copies the property-page DLL"; From = "[Xhci.Dev.NT]`r`nAddReg=Xhci.AddReg.NT,Xhci.BotKeep.AddReg`r`nCopyFiles=Xhci.CopyFiles"; To = "[Xhci.Dev.NT]`r`nAddReg=Xhci.AddReg.NT,Xhci.BotKeep.AddReg`r`nCopyFiles=Xhci.CopyFiles,Pages.CopyFiles"; Has = @("rdcupg.dll must be copied by the Windows 95 controller alone") },
    @{ Name = "xHCI NT Bulk-Only set to one"; From = "HKR,,RdcUsbForceBulkOnly,0x00010003,0"; To = "HKR,,RdcUsbForceBulkOnly,0x00010003,1"; Has = @("on NT writes \rdcusbforcebulkonly as 65539|1") },
    @{ Name = "xHCI Windows 95 Bulk-Only set to one"; From = "HKR,,RdcUsbForceBulkOnly,3,00,00,00,00"; To = "HKR,,RdcUsbForceBulkOnly,3,01,00,00,00"; Has = @("on Windows 95 writes \rdcusbforcebulkonly as 65539|1") },
    @{ Name = "xHCI another value differs"; From = "HKR,,RdcUsbBulkOnlyOwnId,0x00010003,1"; To = "HKR,,RdcUsbBulkOnlyOwnId,0x00010003,0"; Has = @("on NT writes \rdcusbbulkonlyownid as 65539|0") }
)
foreach ($c in $xhValueCases) {
    # Case count: 5
    Test-Fact "the xHCI INF holds the text the case '$($c.Name)' changes" ($xhBus.Contains($c.From))
    [System.IO.File]::WriteAllBytes($xhInf, [System.Text.Encoding]::ASCII.GetBytes($xhBus.Replace($c.From, $c.To)))
    # Case count: 5
    Test-Case "$($c.Name) fails the older systems' INF check" (Invoke-WwInf $fx) "fail" (@("older systems' INF check: 1 of 1") + $c.Has)
}
# The shared serial INF's Windows 95 lines (design record 0280): comments to
# HOSTCTL, a Ports child in the Windows 95 folder's copy.
$fx = New-Fixture "wwinf-serial-95"
$serInf = Join-Path $fx "src/wdm/class/rdcuserw.inf"
$serText = [System.IO.File]::ReadAllText((Join-Path $repo "src/wdm/class/rdcuserw.inf"))
Write-Text $serInf ($serText.TrimEnd("`r", "`n") -split "`r`n")
Test-Case "the real shared serial INF passes" (Invoke-WwInf $fx) "pass" @("1 INF(s): rdcuserw.inf")
$ser95Cases = @(
    @{ Name = "a Ports child line NT would read"; From = ';95 %Port%='; To = '%Port%='; Has = @("is not a USB\ id") },
    @{ Name = "no Ports child for Windows 95"; From = ';95 %Port%='; To = '; %Port%='; Has = @("the Windows 95 lines must bind RDCUSER\PORT alone") },
    @{ Name = "another id in the Windows 95 lines"; From = 'RDCUSER.Port,RDCUSER\PORT'; To = 'RDCUSER.Port,RDCUSER\OTHER'; Has = @("the Windows 95 lines must bind RDCUSER\PORT alone") },
    @{ Name = "a Ports child without VCOMM's loader"; From = ',*vcomm'; To = ',*WDMKIT'; Has = @("must register *vcomm and the prestaged rdcusrpd.vxd") },
    @{ Name = "a Ports child without its port driver"; From = 'PortDriver,,rdcusrpd.vxd'; To = 'PortDriver,,rdcuser.sys'; Has = @("must register *vcomm and the prestaged rdcusrpd.vxd") },
    @{ Name = "a Ports child that asks for a disk"; From = ';95 AddReg=RDCUSER.Port.AddReg'; To = ";95 AddReg=RDCUSER.Port.AddReg`r`n;95 CopyFiles=RDCUSER.Copy"; Has = @("must register *vcomm and the prestaged rdcusrpd.vxd") },
    @{ Name = "a Windows 95 line in the NT service"; From = 'StartType=3'; To = "StartType=3`r`n;95 LoadOrderGroup=x"; Has = @("a Windows 95 line changes [rdcuser.service]") }
)
foreach ($c in $ser95Cases) {
    # Case count: 7
    Test-Fact "the serial INF holds the text the case '$($c.Name)' changes" ($serText.Contains($c.From))
    [System.IO.File]::WriteAllBytes($serInf, [System.Text.Encoding]::ASCII.GetBytes($serText.Replace($c.From, $c.To)))
    # Case count: 7
    Test-Case "$($c.Name) fails the older systems' INF check" (Invoke-WwInf $fx) "fail" (@("older systems' INF check: 1 of 1") + $c.Has)
}
. (Join-Path $repo "scripts/driverver.ps1")
$serDir = Join-Path $fx "staged95"
Write-Text (Join-Path $serDir "rdcuserw.inf") @("[Version]", "DriverVer=01/02/2026,0.2.0.0", "; RDCU_SERIAL_PORTS_PLACEHOLDER: not final")
Test-Fact "release packaging refuses the Ports placeholder" ((@(Test-DriverVerDates -Dir $serDir -Date "01/02/2026" -Release) -join "`n") -match "still has the Ports placeholder")
Test-Fact "other packaging keeps the Ports placeholder" (@(Test-DriverVerDates -Dir $serDir -Date "01/02/2026").Count -eq 0)
# Invoke-Script gives -Root the fixture; this run's -Root is the repository,
# which is only read.
$out = & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $fx "scripts\check-wwinf.ps1") -Root $repo
$r = @{ Code = $LASTEXITCODE; Output = (@($out) -join "`n") }
Test-Case "the repository's own older systems' INFs pass, each INF named" $r "pass" `
    @("OK: older systems' INF check: 10 INF(s): rdcuau95.inf (rdcuaud.sys), rdcuhdu.inf (rdcuhdu.sys), rdcumd95.inf (rdcumidi.sys), rdcumscw.inf (rdcumsc.sys), rdcumsiw.inf (rdcumsio.pdr), rdcuprnw.inf (rdcuprn.sys), rdcuserw.inf (rdcuser.sys), rdcuxhcw.inf (rdcuxhci.sys; ids and values as rdcuxhci.inf's), rdcuehcw.inf (rdcuehci.sys; ids and values as rdcuehci.inf's), rdcucmw.inf (rdcucm.sys; ids and values as rdcucm.inf's)")


}
if (Select-CheckGroup 31) {
# ---- the path check (scripts\check-paths.ps1) ----

$fx = New-Fixture "paths-planted"
Write-Text (Join-Path $fx "scripts/imports/rdcupath.sys-x86.allow") ($ntosList)
Write-Binary (Join-Path $fx "out/paths/release/rdcupath.sys") (New-NamesImage ($asc.GetBytes("q:\some\where\rdcupath.pdb")))
Test-Case "a .pdb's path planted in an image stops the build at the path check" (Invoke-Build $fx) "fail" `
    @("== path check", "rdcupath.sys carries the build path q:\some\where\rdcupath.pdb", "path check failed") @("BUILD PASSED")
Write-Binary (Join-Path $fx "out/paths/release/rdcupath.sys") (New-NamesImage ($wide.GetBytes("$fx\out")))
Test-Case "the tree's root, wide, fails" (Invoke-Script $fx "check-paths.ps1") "fail" @("rdcupath.sys carries the build path")
Write-Binary (Join-Path $fx "out/paths/release/rdcupath.sys") (New-NamesImage ($asc.GetBytes("rdcupath.pdb")))
Test-Case "a name with no folder passes" (Invoke-Script $fx "check-paths.ps1") "pass" @("OK: path check: 1 image(s), no build path; 0 let through")
$row = "rdcupath.sys | qemu | \kit\wdm.h | a kit's header"
Write-Text (Join-Path $fx "scripts/paths/kept.allow") @($row)
Test-Case "a row that lets nothing through is stale" (Invoke-Script $fx "check-paths.ps1") "fail" @("line 1: a row that lets nothing through")
Write-Binary (Join-Path $fx "out/paths/qemu/rdcupath.sys") (New-NamesImage ($asc.GetBytes("q:\kit\wdm.h")))
Test-Case "a kept path in its flavour passes" (Invoke-Script $fx "check-paths.ps1") "pass" @("2 image(s), no build path; 1 let through")
Write-Binary (Join-Path $fx "out/paths/release/rdcupath.sys") (New-NamesImage ($asc.GetBytes("q:\kit\wdm.h")))
Test-Case "and in the release image fails" (Invoke-Script $fx "check-paths.ps1") "fail" @("release\rdcupath.sys carries the build path q:\kit\wdm.h")
Write-Text (Join-Path $fx "scripts/paths/kept.allow") @($row.Replace("qemu", "release"))
Test-Case "a row for a release image is refused" (Invoke-Script $fx "check-paths.ps1") "fail" @("lets a path through in an image of no test build")

$fx = New-Fixture "names-missing-image"
Write-Text (Join-Path $fx "src/wdm/cm/sources") @("TARGETNAME=rdcucm")
foreach ($o in @("x86/release", "x86/qemu", "amd64/release")) {
    Write-Binary (Join-Path $fx "out/wdm/$o/cm/rdcucm.sys") (New-NamesImage ($asc.GetBytes("rdcucm")))
}
Test-Case "with src\wdm\cm arrived, a flavour of rdcucm.sys not built fails the full scan" (Invoke-Names $fx) "fail" `
    @("out\wdm\amd64\qemu\cm\rdcucm.sys is missing") @("x86\release\cm\rdcucm.sys is missing")
Write-Binary (Join-Path $fx "out/wdm/amd64/qemu/cm/rdcucm.sys") (New-NamesImage ($asc.GetBytes("rdcucm")))
Test-Case "with its four flavours built, it passes" (Invoke-Names $fx) "pass" @("4 image(s)", "1 part(s) arrived, every output present")
$fx = New-Fixture "names-output-no-arrival"
Write-Binary (Join-Path $fx "out/wdm/x86/release/cm/rdcucm.sys") (New-NamesImage ($asc.GetBytes("rdcucm")))
Test-Case "a listed output of rdcucm.sys present while src\wdm\cm\sources is absent fails the full scan" (Invoke-Names $fx) "fail" `
    @("out\wdm\x86\release\cm\rdcucm.sys is there but rdcucm.sys, the connection manager (src\wdm\cm) has not arrived", "an output without its part's arrival is refused")

$fx = New-Fixture "names-mark-outputs"
Write-Text (Join-Path $fx "src/wdm/mark/rdcumark.c") @("int mark;")
Write-Binary (Join-Path $fx "out/wdm/mark/x86/RDCUMARK.EXE") (New-NamesImage ($asc.GetBytes("rdcumark")))
Test-Case "with src\wdm\mark arrived, RDCUMK64.EXE not built fails the full scan" (Invoke-Names $fx) "fail" `
    @("out\wdm\mark\amd64\RDCUMK64.EXE is missing") @("x86\RDCUMARK.EXE is missing")
Write-Binary (Join-Path $fx "out/wdm/mark/amd64/RDCUMK64.EXE") (New-NamesImage ($asc.GetBytes("rdcumark")))
Test-Case "with both images built, it passes" (Invoke-Names $fx) "pass" @("2 image(s)", "1 part(s) arrived, every output present")

$fx = New-Fixture "names-wide"
Write-Binary (Join-Path $fx "out/wdm/x86/release/RDCUPFW.SYS") (New-NamesImage ($wide.GetBytes("\Device\XhciCm0")))
Test-Case "a wide \Device\XhciCm0 in RDCUPFW.SYS fails" (Invoke-Names $fx) "fail" @("wide string at offset", "'\Device\XhciCm0' names XhciCm")
Write-Binary (Join-Path $fx "out/wdm/x86/release/RDCUPFW.SYS") (New-NamesImage ($wide.GetBytes("\Device\RdcuCm0")))
Test-Case "the same image with the decided name passes" (Invoke-Names $fx) "pass" @("OK: names check: 1 image(s)")

$fx = New-Fixture "names-inf-def"
Write-Text (Join-Path $fx "src/wdm/cm/rdcucm.inf") @("[Version]", "; installed as xhci98.inf does", "Signature=`"`$Windows NT`$`"")
Test-Case "an INF comment line naming xhci98.inf fails, by its line" (Invoke-Names $fx) "fail" @("src\wdm\cm\rdcucm.inf: line 2: '; installed as xhci98.inf does' names xhci98")
Write-Text (Join-Path $fx "src/wdm/cm/rdcucm.inf") @("[Version]", "Signature=`"`$Windows NT`$`"")
Write-Text (Join-Path $fx "src/vxd/pfw/rdcupfw.def") @("VXD RDCUPFW DYNAMIC", "DESCRIPTION 'XHCIPFW.VXD, planted'")
Test-Case "a .def in the parts' folders naming XHCIPFW fails" (Invoke-Names $fx) "fail" @("src\vxd\pfw\rdcupfw.def: line 2", "names XHCIPF")
Write-Text (Join-Path $fx "src/vxd/pfw/rdcupfw.def") @("VXD RDCUPFW DYNAMIC")
Write-Text (Join-Path $fx "src/wdm/cm/rdcu_cm_qryos.c") @("/* IOCTL_XHCICM_QUERY, an identifier the images do not carry */", "int q;")
Test-Case "a C source is not read: an identifier the images do not carry stays there" (Invoke-Names $fx) "pass" @("OK: names check: 0 image(s) and 2 INF or .def file(s)")

$fx = New-Fixture "names-kept-row"
Write-Text (Join-Path $fx "scripts/names/kept.allow") @("# fixture", "rdcucm.sys | rdcucm | a row whose string names nothing")
Test-Case "a kept row whose string holds none of the names is refused" (Invoke-Names $fx) "fail" @("holds none of the names, so the row keeps nothing")
Write-Text (Join-Path $fx "scripts/names/kept.allow") @("# fixture", "rdcucm.sys | xHCI98")
Test-Case "a kept row without its reason is refused" (Invoke-Names $fx) "fail" @("not <file name> | <string> | <reason>")

}
if (Select-CheckGroup 32) {
# ---- the platform check -------------------------------------------------------------

$platform = { param($f) Invoke-Script $f "check-platform.ps1" }
$fx = New-Fixture "platform"
Test-Case "a tree with no use and no list passes" (& $platform $fx) "pass" @("OK: platform check", "0 use(s)")
Write-Text (Join-Path $fx "src/wdm/a.c") @("/* IoIsWdmVersionAvailable(1, 0x10) */", "int a;")
Test-Case "a comment is no use" (& $platform $fx) "pass" @("1 C files, 0 use(s)")
Write-Text (Join-Path $fx "src/wdm/a.c") @("int a(void) { return IoIsWdmVersionAvailable(1, 0x10); }")
Test-Case "a use no list has fails, by its file and arguments" (& $platform $fx) "fail" @("src/wdm/a.c | (1,0x10): 1 use(s) of IoIsWdmVersionAvailable that the list does not have", "ask rdcuplat.h")
Test-Case "and stops the build" (Invoke-Build $fx) "fail" @("platform check: 1 problem(s)")
$row = "src/wdm/a.c | (1,0x10) | 1 | platform | planted"
Write-Text (Join-Path $fx "scripts/platform/wdm-version.allow") @("# fixture", $row)
Test-Case "the same use listed passes" (& $platform $fx) "pass" @("1 use(s) of IoIsWdmVersionAvailable, each listed")
Write-Text (Join-Path $fx "src/wdm/sub/b.h") @("#define IS_NT IoIsWdmVersionAvailable(1, 0x10)")
Test-Case "a macro of it in a header of a folder below fails" (& $platform $fx) "fail" @("src/wdm/sub/b.h | (1,0x10)")
Remove-Item -LiteralPath (Join-Path $fx "src/wdm/sub") -Recurse -Force
Write-Text (Join-Path $fx "src/wdm/a.c") @("int a(void) { return IoIsWdmVersionAvailable(1, 0x10) || IoIsWdmVersionAvailable(1,`t0x10); }")
Test-Case "a second use where one is listed fails" (& $platform $fx) "fail" @("2 uses, the list has 1: a new use")
Write-Text (Join-Path $fx "src/wdm/a.c") @("int a(void) { return IoIsWdmVersionAvailable(1, 16); }")
Test-Case "another spelling is another use, and the listed one is gone" (& $platform $fx) "fail" @("src/wdm/a.c | (1,16)", "src/wdm/a.c | (1,0x10): listed, and no such use is there")
Write-Text (Join-Path $fx "src/wdm/a.c") @("int (*a)(unsigned char, unsigned char) = IoIsWdmVersionAvailable;")
Write-Text (Join-Path $fx "src/wdm/b.c") @("int b(void) { return IoIsW\", "dmVersion\", "Available(1, 0x10); }")
Test-Case "a name spliced over three lines fails" (& $platform $fx) "fail" @("src/wdm/b.c | (1,0x10)")
Write-Text (Join-Path $fx "src/wdm/b.c") @("unsigned short *b = L`"IoIsWdm`" L`"VersionAvailable`";")
Test-Case "a name in two literals next to each other fails" (& $platform $fx) "fail" @("src/wdm/b.c | string")
Remove-Item -LiteralPath (Join-Path $fx "src/wdm/b.c")
Test-Case "its address taken fails" (& $platform $fx) "fail" @("src/wdm/a.c | named")
Write-Text (Join-Path $fx "src/wdm/a.c") @("int a(void) { return IoIsWdmVersionAvailable(1, 0x10) && IoIsWdmVersionAvailable(1, 0x20); }")
Write-Text (Join-Path $fx "scripts/platform/wdm-version.allow") @($row, $row)
Test-Case "a row listed twice and a use not listed fail" (& $platform $fx) "fail" @("is listed twice", "src/wdm/a.c | (1,0x20)")
Write-Text (Join-Path $fx "scripts/platform/wdm-version.allow") @("src/wdm/a.c | (1,0x10) | 1 | because | planted", "src/wdm/a.c | (1,0x20) | one | which | planted")
Test-Case "a class that is none and a count that is none fail" (& $platform $fx) "fail" @("the class 'because' is none of", "line 2: not <file>")

# ---- the lists check: the sentence of ticked tasks and the status lint --------------

$fx = New-Fixture "lists"
$road = Join-Path $fx "docs/roadmap.md"
function Invoke-Lists { param([string]$Fixture, [string[]]$Arguments = @()) return Invoke-Script $Fixture "check-lists.ps1" $Arguments }
Test-Case "the lists check passes where the sentences name the ticked tasks" (Invoke-Lists $fx) "pass" @("OK: lists check: 2 ticked tasks")
Write-Text $road @("# fixture", "", "Tasks 0.1 and 0.2 are ticked.", "", "- [x] 0.1 a", "- [x] 0.2 b", "- [x] 0.3 c")
Test-Case "a task ticked and not in the roadmap's sentence fails, with the sentence it should be" (Invoke-Lists $fx) "fail" @("docs/roadmap.md:3: stale", 'should read "Tasks 0.1, 0.2 and 0.3 are ticked"')
Test-Case "and in the build it stops before any folder is built" (Invoke-Build $fx) "fail" @("lists check") @($folderStep)
Test-Case "-Fix rewrites it" (Invoke-Lists $fx @("-Fix")) "pass" @("fixed docs/roadmap.md")
Test-Case "and the sentence is then right, its CRLF line ends kept" (Invoke-Lists $fx) "pass" @("OK: lists check: 3 ticked tasks")
Test-Fact "-Fix kept every line end CRLF" (-not [regex]::IsMatch([System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($road)), "(?<!\r)\n"))
Write-Text (Join-Path $fx "AGENTS.md") @("# fixture", "", "Tasks 0.1 and 0.3 are ticked.")
Test-Case "a stale sentence in AGENTS.md fails" (Invoke-Lists $fx) "fail" @("AGENTS.md:3: stale")
Write-Text (Join-Path $fx "AGENTS.md") @("# fixture", "", "Tasks 0.1 and 0.2 are ticked on readings; tasks 0.1 to 0.4 are begun.")
Test-Case "a begun list naming a ticked task fails" (Invoke-Lists $fx) "fail" @("AGENTS.md:3: a begun list names ticked tasks 0.1, 0.2, 0.3")
Write-Text (Join-Path $fx "AGENTS.md") @("# fixture", "", "Tasks 0.1, 0.2 and 0.3 are ticked.")
Write-Text $road @("# fixture", "", "Tasks 0.1, 0.2 and 0.3 are ticked.", "", "- [x] 0.1 a", "- [x] 0.2 b", "- [x] 0.3 c", "", "## Open questions", "", "1. **One.** Answered: yes.", "   - Adopted for the work, open to the maintainers: (a).", "2. **Two.** Open. (proposed; roadmap question 1)")
Test-Case "the lint warns of a phrase in a decided entry and a reference to it, and the exit stays 0" (Invoke-Lists $fx @("-Lint")) "pass" @("WARNING: docs/roadmap.md:12:", "WARNING: docs/roadmap.md:13:", "2 findings")
Test-Case "with -Strict the same findings fail" (Invoke-Lists $fx @("-Lint", "-Strict")) "fail" @("2 findings")
Test-Case "the build runs the lint and passes on the warnings" (Invoke-Build $fx) "pass" @("lists lint (warnings only)", "WARNING: docs/roadmap.md:12:")

# The roadmap's two files: the task numbers are held across both.
$road2 = Join-Path $fx "docs/roadmap-release-2.md"
Write-Text $road @("# fixture", "", "Tasks 0.1, 0.2 and 0.3 are ticked.", "", "- [x] 0.1 a", "- [x] 0.2 b", "- [x] 0.3 c", "- [ ] 0.3-R c read", "- [ ] 1.1 d")
Test-Case "a number in both files fails, naming both places" (Invoke-Lists $fx) "fail" @("task 1.1 is listed twice, at docs/roadmap.md:9 and at docs/roadmap-release-2.md:3")
Write-Text $road @("# fixture", "", "Tasks 0.1, 0.2 and 0.3 are ticked.", "", "- [x] 0.1 a", "- [x] 0.2 b", "- [x] 0.3 c", "- [ ] 0.3-R c read")
Write-Text $road2 @("# fixture, release 2", "", "- [ ] 1.2 d")
Test-Case "a number missing from a phase fails" (Invoke-Lists $fx) "fail" @("task 1.1 is missing (phase 1 runs to 1.2)")
Write-Text $road2 @("# fixture, release 2", "", "- [x] 1.1 d")
Test-Case "a task ticked in the release 2 file counts in the ticked list" (Invoke-Lists $fx) "fail" @("docs/roadmap.md:3: stale", 'should read "Tasks 0.1, 0.2, 0.3 and 1.1 are ticked"')
Write-Text $road @("# fixture", "", "Tasks 0.1, 0.2, 0.3 and 1.1 are ticked.", "", "- [x] 0.1 a", "- [x] 0.2 b", "- [x] 0.3 c", "- [ ] 0.4-R c read")
Test-Case "a reading task after the wrong task fails" (Invoke-Lists $fx) "fail" @("reading task 0.4-R at docs/roadmap.md:8 does not follow task 0.4 directly", "has no task 0.4")
Write-Text (Join-Path $fx "AGENTS.md") @("# fixture", "", "Tasks 0.1, 0.2, 0.3 and 1.1 are ticked.")
Write-Text $road @("# fixture", "", "Tasks 0.1, 0.2, 0.3 and 1.1 are ticked.", "", "- [x] 0.1 a", "- [x] 0.2 b", "- [x] 0.3 c", "- [ ] 0.3-R c read", "", "## Open questions", "", "1. **One.** Answered: yes.", "   - Adopted for the work, open to the maintainers: (a).", "2. **Two.** Open. (proposed; roadmap question 1)")
Test-Case "the numbers pass with a reading task, and the lint reads the release 2 file too" (Invoke-Lists $fx) "pass" @("OK: lists check: 4 ticked tasks", "4 task numbers")

# Issue and design numbers are independent, with one file per number in each.
$fx = New-Fixture "lists-numbered-docs"
Write-Text (Join-Path $fx "docs/issues/0001-first.md") @("# First issue")
Write-Text (Join-Path $fx "docs/design/0001-first.md") @("# First design")
Test-Case "an issue and design record can share a number" (Invoke-Lists $fx) "pass" @("OK: lists check")
Write-Text (Join-Path $fx "docs/issues/0001-second.md") @("# Second issue")
Write-Text (Join-Path $fx "docs/design/0001-second.md") @("# Second design")
Test-Case "duplicate issue and design numbers fail, naming both files in each pair" (Invoke-Lists $fx) "fail" `
    @("duplicate number 0001 in docs/issues/0001-first.md, docs/issues/0001-second.md",
      "duplicate number 0001 in docs/design/0001-first.md, docs/design/0001-second.md")

$fx = New-Fixture "lists-numbered-prefix"
Write-Text (Join-Path $fx "docs/design/0002-first.md") @("# First design")
Write-Text (Join-Path $fx "docs/design/0002_second.md") @("# Second design")
Test-Case "a duplicate number followed by an underscore fails" (Invoke-Lists $fx) "fail" `
    @("duplicate number 0002 in", "docs/design/0002-first.md", "docs/design/0002_second.md")

}
if (Select-CheckGroup 33) {
# ---- the F6 check (scripts\check-f6-oem.py) -------------------------------------

# The check's own altered-copy cases, run against the repository's two files.
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
function Test-F6MutationSummary([string]$Output) {
    return $Output -match '(?m)^check-f6-oem self-test: [1-9][0-9]* altered copies, 0 not caught; the tree''s own inputs pass$' -and
           $Output -match '(?m)^check-f6-oem package self-test: [1-9][0-9]* mutations, 0 not caught$'
}
$sourceSummary = "check-f6-oem self-test: 1 altered copies, 0 not caught; the tree's own inputs pass"
$packageSummary = "check-f6-oem package self-test: 1 mutations, 0 not caught"
Test-Fact "the F6 summary requires source mutations" (
    -not (Test-F6MutationSummary ($sourceSummary.Replace("1 altered", "0 altered") + "`n" + $packageSummary)))
Test-Fact "the F6 summary requires package mutations" (
    -not (Test-F6MutationSummary ($sourceSummary + "`n" + $packageSummary.Replace("1 mutations", "0 mutations"))))
$out = @(& $python "-I" (Join-Path $repo "scripts\check-f6-oem.py") "--self-test" | ForEach-Object { "$_" })
Test-Fact "the F6 self-test catches every source and package mutation" (
    $LASTEXITCODE -eq 0 -and (Test-F6MutationSummary ($out -join "`n")))

$out = @(& $python "-I" "-B" (Join-Path $repo "scripts\check-ntboot.py") "--self-test" | ForEach-Object { "$_" })
Test-Case "the NT boot check's self-test passes" @{ Code = $LASTEXITCODE; Output = ($out -join "`n") } "pass" `
    @("cases, 0 failed", "the tree's own inputs pass")

# A fixture with the two files as the tree holds them: the check passes them,
# and a fault planted in the 32-bit file stops the build at the F6 check,
# before any folder is built. The fixture's scripts\ holds the check itself,
# which reads src\wdm's two files from the fixture's own root.
function Write-F6Oem {
    param([string]$Fixture)
    foreach ($name in @("txtsetup.oem", "txtsetup-amd64.oem")) {
        Copy-Item -LiteralPath (Join-Path $repo "src/wdm/$name") -Destination (Join-Path $Fixture "src/wdm/$name")
    }
}

$fx = New-Fixture "f6-valid"
Write-F6Oem $fx
$out = @(& $python "-I" (Join-Path $fx "scripts\check-f6-oem.py") | ForEach-Object { "$_" })
Test-Case "the F6 check passes the two files a fixture holds" @{ Code = $LASTEXITCODE; Output = ($out -join "`n") } "pass" @("OK: check-f6-oem:")

$fx = New-Fixture "f6-fault"
Write-F6Oem $fx
$oem32 = Join-Path $fx "src\wdm\txtsetup.oem"
$oemText = [System.IO.File]::ReadAllText($oem32)
[System.IO.File]::WriteAllBytes($oem32, [System.Text.Encoding]::ASCII.GetBytes($oemText.Replace("driver = d2, usbd.sys, usbd", "driver = d2, usbd.sys,")))
Test-Case "an import copy whose service key is empty stops the build at the F6 check" (Invoke-Build $fx) "fail" `
    @("== F6 check", "[Files.scsi.RDCUXW2K] must contain these directives", "driver = d2, usbd.sys,") @($folderStep, "BUILD PASSED")

}
if (Select-CheckGroup 34) {
# ---- the key check (scripts\check-keys.ps1; design record 0049) ---------------------
#
# The key forms are made from their bytes here, never written whole in this
# file, so that the tracked tree itself holds none of them.

function Get-HexBytes([string]$Hex) {
    $h = $Hex -replace '\s', ''
    $b = New-Object byte[] ($h.Length / 2)
    for ($i = 0; $i -lt $b.Length; $i++) { $b[$i] = [Convert]::ToByte($h.Substring(2 * $i, 2), 16) }
    return ,$b
}
function Join-Bytes2([byte[][]]$Parts) {
    $l = New-Object System.Collections.Generic.List[byte]
    foreach ($p in $Parts) { $l.AddRange($p) }
    return ,$l.ToArray()
}
function Invoke-Keys { param([string]$Fixture, [string[]]$Arguments = @()) return Invoke-Script $Fixture "check-keys.ps1" $Arguments }
$pfxStart = Get-HexBytes "30820A1B 020103 30820A10 06092A864886F70D010701 A0820A01"
$pemText = "-----BEGIN " + "RSA PRIVATE" + " KEY-----"

$fx = New-Fixture "keys-clean"
Test-Case "the key check passes a clean tree, its detector's cases run" (Invoke-Keys $fx) "pass" @("OK: key check:", "no private key and no key file", "detector cases passed")
Test-Case "and the clean tree's build runs it" (Invoke-Build $fx) "pass" @("== key check", "OK: key check:", "BUILD PASSED")

$fx = New-Fixture "keys-tracked-pem"
Write-Text (Join-Path $fx "docs/using/note.md") @("# note", "", $pemText, "MIIEpAIBAAKCAQEA", ("-----END " + "RSA PRIVATE" + " KEY-----"))
[void](Invoke-FixtureGit $fx @("add", "docs/using/note.md"))
Test-Fact "the planted note is tracked" (Test-Tracked $fx "docs/using/note.md")
Test-Case "a PEM private key block in a tracked file stops the build at the key check" (Invoke-Build $fx) "fail" `
    @("== key check", "docs\using\note.md holds a PEM private key block", "key check failed") @("BUILD PASSED")

$fx = New-Fixture "keys-untracked-pfx"
Write-Binary (Join-Path $fx "src/wdm/blob.dat") $pfxStart
Test-Fact "the planted file is not tracked" (-not (Test-Tracked $fx "src/wdm/blob.dat"))
Test-Case "a PKCS #12 file's start in a file not yet added fails" (Invoke-Keys $fx) "fail" @("src\wdm\blob.dat holds the start of a PKCS #12 file")

$fx = New-Fixture "keys-forced-pfx"
Write-Binary (Join-Path $fx "keys/test.pfx") ([byte[]](0, 0, 0, 0))
[void](Invoke-FixtureGit $fx @("add", "-f", "keys/test.pfx"))
Test-Fact "the .pfx, ignored, was added by force and is tracked" (Test-Tracked $fx "keys/test.pfx")
Test-Case "a tracked file named .pfx fails whatever it holds" (Invoke-Keys $fx) "fail" @("keys\test.pfx holds a key file's name")

$fx = New-Fixture "keys-out-and-obj"
Write-Binary (Join-Path $fx "out/pkg/release/nt-x64/rdcuxhci.cat") (Get-HexBytes "3082 03A1 06092A864886F70D010702 A0820392 020101")
Write-Binary (Join-Path $fx "out/pkg/release/nt-x64/rdcutest.cer") (Get-HexBytes "308203A1 30820289 A0030201 02")
Test-Case "a signed catalog's and a certificate's start under out\ pass" (Invoke-Keys $fx) "pass" @("OK: key check:")
Write-Binary (Join-Path $fx "out/pkg/release/nt-x64/rdcuxhci.sys") (Join-Bytes2 @((Get-HexBytes "4D5A9000 07020000 00240000"), $asc.GetBytes("RSA2")))
Test-Case "a CryptoAPI private key blob in a package's image fails" (Invoke-Keys $fx) "fail" @("out\pkg\release\nt-x64\rdcuxhci.sys holds a CryptoAPI private key blob")
Remove-Item -LiteralPath (Join-Path $fx "out/pkg/release/nt-x64/rdcuxhci.sys")
Write-Binary (Join-Path $fx "out/pkg/rdcu-f6-x64.p12") ([byte[]](1))
Test-Case "a file named .p12 under out\ fails" (Invoke-Keys $fx) "fail" @("out\pkg\rdcu-f6-x64.p12 holds a key file's name")
Remove-Item -LiteralPath (Join-Path $fx "out/pkg/rdcu-f6-x64.p12")
Write-Binary (Join-Path $fx "obj/wdm/build.log") ($wide.GetBytes("signing`r`n" + [Convert]::ToBase64String($pfxStart) + "`r`n"))
Test-Case "a Base64 PKCS #12 file in a UTF-16 .log under obj\ fails" (Invoke-Keys $fx) "fail" @("obj\wdm\build.log holds a Base64 PKCS #12 file")
Remove-Item -LiteralPath (Join-Path $fx "obj/wdm/build.log")
Write-Binary (Join-Path $fx "obj/wdm/rdcuxhci.obj") $pfxStart
Write-Binary (Join-Path $fx "external/kits/sample.bin") $pfxStart
Test-Case "the same bytes in an .obj under obj\ and in ignored external\ are not read" (Invoke-Keys $fx) "pass" @("OK: key check:")

$fx = New-Fixture "keys-path"
Write-Binary (Join-Path $fx "pkg/nt-x64/cm/rdcucm.dat") (Get-HexBytes "1EF1B5B0 00000000 02000000 00000000")
Test-Case "with -Path, a PVK header in a file of the folder fails" (Invoke-Keys $fx @("-Path", (Join-Path $fx "pkg"))) "fail" @("rdcucm.dat holds a PVK file header")
Write-Binary (Join-Path $fx "pkg/nt-x64/cm/rdcucm.dat") (Get-HexBytes "308204BD 020100 300D06092A864886F70D0101010500 048204A7")
Test-Case "and an unencrypted PKCS #8 RSA key" (Invoke-Keys $fx @("-Path", (Join-Path $fx "pkg"))) "fail" @("rdcucm.dat holds an unencrypted PKCS #8 RSA private key")
Write-Binary (Join-Path $fx "pkg/nt-x64/cm/rdcucm.dat") (Get-HexBytes "060B2A864886F70D010C0A0101")
Test-Case "and a PKCS #12 key bag type" (Invoke-Keys $fx @("-Path", (Join-Path $fx "pkg"))) "fail" @("rdcucm.dat holds a PKCS #12 key bag type")
Remove-Item -LiteralPath (Join-Path $fx "pkg/nt-x64/cm/rdcucm.dat")
Test-Case "with -Path, a folder with none passes" (Invoke-Keys $fx @("-Path", (Join-Path $fx "pkg"))) "pass" @("OK: key check: 0 file(s) read")
Test-Case "with -Path, a folder that is not there fails" (Invoke-Keys $fx @("-Path", (Join-Path $fx "nowhere"))) "fail" @("key check: no folder")

}
if (Select-CheckGroup 35) {
# ---- the DriverVer date (scripts\driverver.ps1, scripts\check-driverver.ps1) ----

. (Join-Path $repo "scripts\driverver.ps1")
$savedDate = $env:RDCU_DRIVERVER_DATE
$env:RDCU_DRIVERVER_DATE = $null
Test-Fact "with RDCU_DRIVERVER_DATE not set, the build uses the local date" ((Get-DriverVerDate) -eq (Get-Date).ToString("MM/dd/yyyy", [Globalization.CultureInfo]::InvariantCulture))
$env:RDCU_DRIVERVER_DATE = "02/03/2026"
Test-Fact "with RDCU_DRIVERVER_DATE set, the build's date is that date" ((Get-DriverVerDate) -eq "02/03/2026")
$env:RDCU_DRIVERVER_DATE = "2/3/2026"
$badDate = $false
try { [void](Get-DriverVerDate) } catch { $badDate = $true }
Test-Fact "a RDCU_DRIVERVER_DATE that is not written MM/dd/yyyy stops the build" $badDate
$env:RDCU_DRIVERVER_DATE = "13/45/2026"
$badDate = $false
try { [void](Get-DriverVerDate) } catch { $badDate = $true }
Test-Fact "a RDCU_DRIVERVER_DATE that is not a calendar date stops the build" $badDate
$env:RDCU_DRIVERVER_DATE = $savedDate
Test-Fact "the token in a DriverVer line is replaced by the date" ((Set-DriverVerDate "[Version]`r`nDriverVer=@DRIVERVER_DATE@,0.1.0.0`r`n" "02/03/2026") -ceq "[Version]`r`nDriverVer=02/03/2026,0.1.0.0`r`n")
Test-Fact "a date in a DriverVer line (a file that predates the token) is replaced, the version kept" ((Set-DriverVerDate "[Version]`r`nDriverVer=09/08/2025,0.1.0.0`r`n" "02/03/2026") -ceq "[Version]`r`nDriverVer=02/03/2026,0.1.0.0`r`n")
Test-Fact "an INF with no DriverVer line is left as it is" ((Set-DriverVerDate "[Version]`r`n; DriverVer=09/08/2025,0.1.0.0`r`n" "02/03/2026") -ceq "[Version]`r`n; DriverVer=09/08/2025,0.1.0.0`r`n")

function Invoke-DriverVer { param([string]$Fixture, [string[]]$Arguments = @()) return Invoke-Script $Fixture "check-driverver.ps1" $Arguments }
$dvOk = @("[Version]", "Signature=`"`$Windows NT`$`"", "DriverVer=02/03/2026,0.1.0.0", "[Strings]", 'P="fixture"')
$fx = New-Fixture "driverver"
Test-Case "with no out\pkg the DriverVer check fails and says where it looked" (Invoke-DriverVer $fx) "fail" @("DriverVer check:", "out\pkg is not a folder")
Write-Text (Join-Path $fx "out\pkg\release\98-me\a.inf") $dvOk
Write-Text (Join-Path $fx "out\pkg\release\nt-x86\b.inf") $dvOk
Write-Text (Join-Path $fx "out\pkg\release\nt-x86\cm\c.inx") $dvOk
Write-Text (Join-Path $fx "out\pkg\release\nt-x86\none.inf") @("[Version]", "Signature=`"`$Windows NT`$`"")
Test-Case "INFs of one date pass, an INF with no DriverVer line not counted" (Invoke-DriverVer $fx) "pass" @("OK: DriverVer check: 3 staged INF(s), one date 02/03/2026")
Test-Case "with -Date, the same date passes" (Invoke-DriverVer $fx @("-Date", "02/03/2026")) "pass" @("one date 02/03/2026")
Test-Case "with -Date, another date fails" (Invoke-DriverVer $fx @("-Date", "02/04/2026")) "fail" @("3 INF(s) carry 02/03/2026, not 02/04/2026")
Test-Case "a -Date that is not a date fails" (Invoke-DriverVer $fx @("-Date", "2/4/2026")) "fail" @("is not a date written MM/dd/yyyy")
Write-Text (Join-Path $fx "out\pkg\release\nt-x86\b.inf") @("[Version]", "DriverVer=@DRIVERVER_DATE@,0.1.0.0")
Test-Case "a staged INF that still holds the date token fails" (Invoke-DriverVer $fx) "fail" @("b.inf: still carries @DRIVERVER_DATE@", "1 fault(s)")
Write-Text (Join-Path $fx "out\pkg\release\nt-x86\b.inf") @("[Version]", "DriverVer=02/03/2026,@RDCU_WINDOWS_VERSION@")
Test-Case "a staged INF that still holds the version token fails" (Invoke-DriverVer $fx) "fail" @("b.inf: still carries @RDCU_WINDOWS_VERSION@", "1 fault(s)")
Write-Text (Join-Path $fx "out\pkg\release\nt-x86\b.inf") @("[Version]", "DriverVer=02/04/2026,0.1.0.0")
Test-Case "staged INFs of two dates fail, the dates named" (Invoke-DriverVer $fx) "fail" @("2 different dates, not one", "02/03/2026 in 2 INF(s)", "02/04/2026 in 1 INF(s)")
Write-Text (Join-Path $fx "out\pkg\release\nt-x86\b.inf") @("[Version]", "DriverVer=13/45/2026,0.1.0.0")
Test-Case "a DriverVer date that is not a date fails" (Invoke-DriverVer $fx) "fail" @("b.inf: DriverVer date '13/45/2026' is not a date")
Write-Text (Join-Path $fx "out\pkg\release\nt-x86\b.inf") @("[Version]", "DriverVer=02/03/2026,0.1.0.0", "DriverVer=02/03/2026,0.2.0.0")
Test-Case "two DriverVer lines in one INF fail" (Invoke-DriverVer $fx) "fail" @("b.inf: 2 DriverVer lines, not one")
Write-Text (Join-Path $fx "out\pkg\release\nt-x86\b.inf") $dvOk
$env:RDCU_DRIVERVER_DATE = $null
Test-Case "with -Release, missing explicit date is rejected before reading the INFs" `
    (Invoke-DriverVer $fx @("-Release", "-Path", "missing")) "fail" `
    @("-Release requires -Date or RDCU_DRIVERVER_DATE") @("is not a folder")
Test-Case "with -Release, an explicit -Date also works without a date in the environment" `
    (Invoke-DriverVer $fx @("-Release", "-Date", "02/03/2026")) "pass" @("one date 02/03/2026")
$env:RDCU_DRIVERVER_DATE = "13/45/2026"
$invalidCut = Invoke-DriverVer $fx @("-Release", "-Path", "missing")
Test-Case "with -Release, an invalid cut date is rejected before reading the INFs" $invalidCut "fail" @("RDCU_DRIVERVER_DATE is not a date written MM/dd/yyyy")
Test-Fact "the invalid release cut date gives exit 2" ($invalidCut.Code -eq 2)
$env:RDCU_DRIVERVER_DATE = "02/03/2026"
Test-Case "with -Release, the requested cut date passes" (Invoke-DriverVer $fx @("-Release")) "pass" @("one date 02/03/2026")
foreach ($f in @("98-me\a.inf", "nt-x86\b.inf", "nt-x86\cm\c.inx")) {
    Write-Text (Join-Path $fx "out\pkg\release\$f") @("[Version]", "DriverVer=01/01/2026,0.1.0.0")
}
Test-Case "without -Release, a common old date passes" (Invoke-DriverVer $fx) "pass" @("one date 01/01/2026")
Test-Case "with -Release, a date other than the cut date fails" (Invoke-DriverVer $fx @("-Release")) "fail" @("3 INF(s) carry 01/01/2026, not 02/03/2026")
Test-Case "-Source does not go with -Release" (Invoke-DriverVer $fx @("-Source", "-Release")) "fail" @("-Date and -Release do not go with it")
Write-Text (Join-Path $fx "src\wdm\x.inf") @("[Version]", "DriverVer=@DRIVERVER_DATE@,0.1.0.0")
Test-Case "with -Source, a tracked INF with the token passes" (Invoke-DriverVer $fx @("-Source")) "pass" @("OK: DriverVer check: 1 tracked INF(s)")
Write-Text (Join-Path $fx "src\wdm\y.inf") @("[Version]", "DriverVer=02/03/2026,0.1.0.0")
Test-Case "with -Source, a tracked INF with a date fails" (Invoke-DriverVer $fx @("-Source")) "fail" @("y.inf: DriverVer is '02/03/2026', not @DRIVERVER_DATE@")
Test-Case "the repository's own tracked INFs carry the token" (Invoke-DriverVer $repo @("-Source")) "pass" @("OK: DriverVer check:")

# The version check exercises the actual command against a fixture, including
# each resource form and a source version that does not use the header.
$unversioned = New-Fixture "release-version-unstamped"
Write-Text (Join-Path $unversioned "src\driver.inf") @("[Version]")
Test-Case "an INF without DriverVer does not require a release header" `
    (Invoke-Script $unversioned "check-version.ps1") "pass" @("no release source")
Write-Text (Join-Path $unversioned "src\driver.inf") @("[Version]", "DriverVer=@DRIVERVER_DATE@,@RDCU_WINDOWS_VERSION@")
Test-Case "an INF with a release stamp requires the header" `
    (Invoke-Script $unversioned "check-version.ps1") "fail" @("rdcu_version.h")
$vfx = New-Fixture "release-version"
$headerName = "src\include\rdcu_version.h"
$headerLines = Get-Content -LiteralPath (Join-Path $repo $headerName)
Write-Text (Join-Path $vfx $headerName) $headerLines
$rcName = Join-Path $vfx "src\driver.rc"
$rcLines = @('#include "rdcu_version.h"', '1 VERSIONINFO', 'FILEVERSION XHCI_VER_CSV',
    'PRODUCTVERSION XHCI_VER_CSV', 'VALUE "FileVersion", XHCI_VER_STR "\0"', 'VALUE "ProductVersion", XHCI_VER_STR "\0"')
Write-Text $rcName $rcLines
$infName = Join-Path $vfx "src\driver.inf"
$infLines = @("[Version]", "DriverVer=@DRIVERVER_DATE@,@RDCU_WINDOWS_VERSION@")
Write-Text $infName $infLines
$manifestName = Join-Path $vfx "src\installer\application.manifest"
$manifestLines = @('<assembly manifestVersion="1.0">',
    '  <assemblyIdentity version="@RDCU_WINDOWS_VERSION@" name="RdcUsb.fixture"/>',
    '  <dependency><dependentAssembly>',
    '    <assemblyIdentity version="6.0.0.0" name="Microsoft.Windows.Common-Controls"/>',
    '  </dependentAssembly></dependency>',
    '</assembly>')
Write-Text $manifestName $manifestLines
Write-Text (Join-Path $vfx "src\tree\tree.manifest") $manifestLines
$vxdRel = 'src\vxd\pfw\rdcu_pfw_data.c'
$vxdLines = Get-Content -LiteralPath (Join-Path $repo $vxdRel)
Write-Text (Join-Path $vfx $vxdRel) $vxdLines
$shimRel = 'src\wdm\usbd\rdcu_usbd.rc'
$shimName = Join-Path $vfx $shimRel
$shimLines = Get-Content -LiteralPath (Join-Path $repo $shimRel)
Write-Text $shimName $shimLines
# The expected release version is read from the header the fixture uses.
$hdrText = $headerLines -join "`n"
$relParts = @(foreach ($part in 'MAJOR', 'MINOR', 'PATCH', 'BUILD') {
    $found = @([regex]::Matches($hdrText, "(?m)^\s*#\s*define\s+RDCU_VERSION_$part\s+(\d+)\b"))
    if ($found.Count -ne 1) { throw "the version header must define RDCU_VERSION_$part exactly once, found $($found.Count)" }
    $found[0].Groups[1].Value
})
$relVer = $relParts -join '.'
$oldRel = (@($relParts[0], $relParts[1], $relParts[2], $(if ($relParts[3] -eq '0') { '1' } else { '0' })) -join '.')
if ($oldRel -eq $relVer) { throw "the stale fixture version equals the current one" }
function Invoke-VersionCheck { return Invoke-Script $vfx "check-version.ps1" }
Test-Case "release version sources use the header and Common Controls keeps its own version" (Invoke-VersionCheck) "pass" @("OK: release version check: $relVer")
# The release download's readme (tasks 13.11 and 13.13): the version and the
# release date it states, read from the download itself.
$dlReadme = Join-Path $vfx "dl\readme.txt"
$dlReadmeLines = @(
    "RDC USB for Windows $relVer",
    'Released 2026-01-02.',
    '',
    "1. What is new in $relVer",
    "Download rdc-usb-windows-$relVer.zip.")
function Invoke-ReadmeCheck([string]$Date = "2026-01-02") {
    return Invoke-Script $vfx "check-version.ps1" @("-ReleaseFiles", "-ReadmeOnly", "-DownloadReadme", $dlReadme, "-ReleaseDate", $Date)
}
Write-Text $dlReadme $dlReadmeLines
Test-Case "the release download's readme with the right version and date passes" (Invoke-ReadmeCheck) "pass" @("OK: release readme: $relVer, 2026-01-02")
Test-Case "a release download's readme with another release date fails" (Invoke-ReadmeCheck "2026-01-03") "fail" @("expected one 2026-01-03")
Write-Text $dlReadme @($dlReadmeLines | ForEach-Object { $_.Replace("RDC USB for Windows $relVer", "RDC USB for Windows $oldRel") })
Test-Case "a release download's readme with a stale version fails" (Invoke-ReadmeCheck) "fail" @("expected one $relVer")
Write-Text $dlReadme @($dlReadmeLines | ForEach-Object { $_.Replace("rdc-usb-windows-$relVer.zip", "rdc-usb-windows-$oldRel.zip") })
Test-Case "a release download's readme naming another version's archive fails" (Invoke-ReadmeCheck) "fail" @("expected release version $relVer, found $oldRel")
Write-Text $dlReadme @($dlReadmeLines + "Also rdc-usb-windows-$relVer-external.zip.")
Test-Case "a release download's readme naming the retired external archive fails" (Invoke-ReadmeCheck) "fail" @("names rdc-usb-windows-$relVer-external.zip")
Remove-Item -LiteralPath $dlReadme
Test-Case "a release download without its readme fails" (Invoke-ReadmeCheck) "fail" @("missing release readme")

# The list of the other USB driver packages (task 13.16).
$opFx = Join-Path $runDir "otherpkgs"
New-Item -ItemType Directory -Path (Join-Path $opFx "docs\using") | Out-Null
$opList = Join-Path $opFx "docs\using\otherpkgs.txt"
$opPage = Join-Path $opFx "docs\using\controller-coexistence.md"
Copy-Item -LiteralPath (Join-Path $repo "docs\using\controller-coexistence.md") -Destination $opPage
$opLines = Get-Content -LiteralPath (Join-Path $repo "docs\using\otherpkgs.txt")
New-Item -ItemType Directory -Path (Join-Path $opFx "scripts") | Out-Null
foreach ($opScript in @("check-otherpkgs.ps1", "common.psm1")) {
    Copy-Item -LiteralPath (Join-Path $repo "scripts\$opScript") -Destination (Join-Path $opFx "scripts\$opScript")
}
function Invoke-OtherPkgsCheck { return Invoke-Script $opFx "check-otherpkgs.ps1" }
function Set-OtherPkgs([string[]]$Lines) { Write-Text $opList $Lines }
Set-OtherPkgs $opLines
Test-Case "the list of other USB driver packages passes its check" (Invoke-OtherPkgsCheck) "pass" @("OK: other packages list")
Set-OtherPkgs @($opLines | Where-Object { $_ -notmatch '^ROW \| nusb:storage ' })
Test-Case "a relation naming a package with no row fails" (Invoke-OtherPkgsCheck) "fail" @("nusb:storage has no ROW")
Set-OtherPkgs @($opLines | Where-Object { $_ -notmatch '^ROW \| xhci98:all ' -and $_ -notmatch '\| xhci98:all \|' })
Test-Case "a package the coexistence page names must have its row" (Invoke-OtherPkgsCheck) "fail" @("no row xhci98:all")
Set-OtherPkgs @($opLines | Where-Object { $_ -notmatch '^(EXCLUDES|COEXISTS) \| rdc:xhci \| vendor:via ' })
Test-Case "a row in no relation fails" (Invoke-OtherPkgsCheck) "fail" @("vendor:via is in no EXCLUDES or COEXISTS line")
Set-OtherPkgs @($opLines | ForEach-Object { if ($_ -like 'EXCLUDES | rdc:ehci | nusb:usb2 *') { $_.Replace('EXCLUDES', 'COEXISTS') } else { $_ } })
Test-Case "a relation the installer's rules fix, reversed, fails" (Invoke-OtherPkgsCheck) "fail" @("rdc:ehci with nusb:usb2 on W98SE must be EXCLUDES")
Set-OtherPkgs @($opLines + 'COEXISTS | rdc:xhci | xhci98:all | W7 | wrong')
Test-Case "a pair on a system both excluded and coexisting fails" (Invoke-OtherPkgsCheck) "fail" @("as both EXCLUDES and COEXISTS")
Set-OtherPkgs @($opLines + 'COEXISTS | rdc:xhci | vendor:via | W11 | no such system')
Test-Case "a system code outside the header's list fails" (Invoke-OtherPkgsCheck) "fail" @("system W11 is not in the header's code list")
Set-OtherPkgs @($opLines + 'MAYBE | rdc:xhci | vendor:via | W7 | no such relation')
Test-Case "a line of an unknown relation fails" (Invoke-OtherPkgsCheck) "fail" @("unknown line 'MAYBE'")
Set-OtherPkgs @($opLines + 'COEXISTS | rdc:uhci | vendor:via | W7 | no such driver')
Test-Case "an RDC id outside the list fails" (Invoke-OtherPkgsCheck) "fail" @("rdc:uhci is not one of")
Set-OtherPkgs @($opLines + '# updated 2026-01-02')
Test-Case "a date in the list fails" (Invoke-OtherPkgsCheck) "fail" @("a date")
Write-Text (Join-Path $vfx "tests\host\host-test.manifest") @(
    '<assembly manifestVersion="1.0">',
    '  <assemblyIdentity version="1.0.0.0" name="RdcUsb.HostTest"/>',
    '</assembly>')
Test-Case "the host-test manifest can keep its own version" (Invoke-VersionCheck) "pass" @("OK: release version check:")
$otherHostManifest = Join-Path $vfx "tests\host\other.manifest"
Copy-Item -LiteralPath (Join-Path $vfx "tests\host\host-test.manifest") -Destination $otherHostManifest
Test-Case "the host-test identity requires the release version token at another path" (Invoke-VersionCheck) "fail" @(
    'tests/host/other.manifest:2: expected one @RDCU_WINDOWS_VERSION@')
Remove-Item -LiteralPath $otherHostManifest
Write-Text $manifestName @($manifestLines | ForEach-Object { $_.Replace('@RDCU_WINDOWS_VERSION@', '1.0.0.0') })
Test-Case "a release manifest still requires the release version token" (Invoke-VersionCheck) "fail" @(
    'src/installer/application.manifest:2: expected one @RDCU_WINDOWS_VERSION@')
Write-Text $manifestName @($manifestLines[0], '  <assemblyIdentity name="RdcUsb.fixture"',
    '    version="1.0.0.0"/>', '</assembly>')
Test-Case "a multiline identity reports the line of its version attribute" (Invoke-VersionCheck) "fail" @(
    'src/installer/application.manifest:3: expected one @RDCU_WINDOWS_VERSION@')
Write-Text $manifestName @($manifestLines[0], '  <assemblyIdentity name="RdcUsb.fixture"/>', '</assembly>')
Test-Case "a missing version reports the line of its identity" (Invoke-VersionCheck) "fail" @(
    'src/installer/application.manifest:2: expected one @RDCU_WINDOWS_VERSION@')
Write-Text $manifestName $manifestLines
Write-Text $rcName $rcLines[1..($rcLines.Count - 1)]
Test-Case "a version resource needs the release header include" (Invoke-VersionCheck) "fail" @("driver.rc: version resource must include rdcu_version.h")
Write-Text $rcName $rcLines
Write-Text $shimName @($shimLines | ForEach-Object { $_.Replace('RDCU_USBD_VER_CSV 0,', 'RDCU_USBD_VER_CSV 1,') })
Test-Case "the legacy shim must keep major zero" (Invoke-VersionCheck) "fail" @(
    'src/wdm/usbd/rdcu_usbd.rc:', '0,RDCU_VERSION_MINOR,RDCU_VERSION_PATCH,RDCU_VERSION_BUILD')
Write-Text $shimName $shimLines
foreach ($change in @(
    @{ Path = $rcName; Lines = $rcLines; Before = 'FILEVERSION XHCI_VER_CSV'; After = 'FILEVERSION 9,9,9,9'; Has = 'XHCI_VER_CSV' },
    @{ Path = $rcName; Lines = $rcLines; Before = 'VALUE "ProductVersion", XHCI_VER_STR "\0"'; After = 'VALUE "ProductVersion", "9.9.9.9\0"'; Has = 'XHCI_VER_STR' },
    @{ Path = $infName; Lines = $infLines; Before = '@RDCU_WINDOWS_VERSION@'; After = '9.9.9.9'; Has = 'driver.inf:' },
    @{ Path = (Join-Path $vfx $vxdRel); Lines = $vxdLines; Before = 'RDCU_VERSION_MAJOR, RDCU_VERSION_MINOR, 0,'; After = '9, 9, 0,'; Has = 'missing release version binding:' },
    @{ Path = (Join-Path $vfx $headerName); Lines = $headerLines; Before = '#define XHCI_VER_CSV RDCU_VERSION_MAJOR,RDCU_VERSION_MINOR,RDCU_VERSION_PATCH,RDCU_VERSION_BUILD'; After = '#define XHCI_VER_CSV 9,9,9,9'; Has = 'rdcu_version.h:' }
)) {
    Write-Text $change.Path @($change.Lines | ForEach-Object { $_.Replace($change.Before, $change.After) })
    # Case count: 5
    Test-Case "release version check refuses $($change.After)" (Invoke-VersionCheck) "fail" @($change.Has)
    Write-Text $change.Path $change.Lines
}
$changedHeader = $headerLines -creplace '^#define RDCU_VERSION_PATCH [0-9]+$', '#define RDCU_VERSION_PATCH 99'
Write-Text (Join-Path $vfx $headerName) $changedHeader
$changedVersion = Get-WindowsVersion $vfx
Test-Fact "the stamped INF follows a change in the header" (($changedVersion.Split('.')[2] -eq '99') -and
    ((Set-DriverVerDate ($infLines -join "`r`n") '02/03/2026' $vfx) -cmatch "DriverVer=02/03/2026,$([regex]::Escape($changedVersion))$"))

Import-Module (Join-Path $repo "scripts\build-programs.psm1") -Force
$programStage = Join-Path $vfx "obj\program"
New-ProgramStage -Root $vfx -Stage $programStage -CoreDir "" | Out-Null
$sourceManifest = ($manifestLines -join "`r`n") + "`r`n"
$expectedManifest = $sourceManifest.Replace('@RDCU_WINDOWS_VERSION@', $changedVersion)
foreach ($relativeManifest in @("installer\application.manifest", "tree\tree.manifest")) {
    $stagedManifest = [IO.File]::ReadAllText((Join-Path $programStage $relativeManifest))
    # Case count: 2
    Test-Fact "program staging stamps $relativeManifest and preserves Common Controls" ($stagedManifest -ceq $expectedManifest)
    # Case count: 2
    Test-Fact "program staging leaves the source $relativeManifest intact" `
        ([IO.File]::ReadAllText((Join-Path $vfx "src\$relativeManifest")) -ceq $sourceManifest)
}

# A synthetic LE image exports its DDB from the data object at a nonzero
# offset. Test both version bytes using different major and minor numbers.
$pfwAllow = Join-Path $vfx "scripts\imports\rdcupfw.vxd-x86.allow"
Write-Text $pfwAllow @('VXD!0001.0002 fixture')
$pfwCheck = "pfw\check-pfw.ps1"
$pfwCheckPath = Join-Path $vfx "scripts\$pfwCheck"
New-Item -ItemType Directory -Path (Split-Path -Parent $pfwCheckPath) | Out-Null
Copy-Item -LiteralPath (Join-Path $repo "scripts\$pfwCheck") -Destination $pfwCheckPath
$pfwImage = Join-Path $vfx "obj\rdcupfw.vxd"
$pfwHeader = $headerLines -creplace '^#define RDCU_VERSION_MAJOR [0-9]+$', '#define RDCU_VERSION_MAJOR 3' `
    -creplace '^#define RDCU_VERSION_MINOR [0-9]+$', '#define RDCU_VERSION_MINOR 17'
Write-Text (Join-Path $vfx $headerName) $pfwHeader
$pfwVersion = Get-WindowsVersion $vfx
# A service byte pattern in data is outside the code scan.
$leImage = New-LeFixture -FixedService @{ Device = 1; Service = 2 } -DataServices @(@{ Device = 3; Service = 4 })
$leHeader = [int][BitConverter]::ToUInt32($leImage, 0x3C)
$leObjects = $leHeader + [int][BitConverter]::ToUInt32($leImage, $leHeader + 0x40)
Set-U32 $leImage ($leObjects + 8) 0x2045
Set-U32 $leImage ($leObjects + 32) 0x2047
$entry = 0x200
Set-U32 $leImage ($leHeader + 0x5C) ($entry - $leHeader)
Set-U16 $leImage ($leHeader + 0xC2) 0x400
$leImage[$entry] = 1
$leImage[$entry + 1] = 3
Set-U16 $leImage ($entry + 2) 2
Set-U32 $leImage ($entry + 5) 0x30
$ddb = 0x1430 # Data object at 0x1400, DDB entry at offset 0x30.
Set-U16 $leImage ($ddb + 4) 0x400
Set-Ascii $leImage ($ddb + 12) 'RDCUPFW '
Set-Ascii $leImage 0x1480 "RDCUPFW.VXD $pfwVersion"
foreach ($case in @(
    @{ Major = 3; Minor = 17; Result = "pass"; Message = "passes (DDB RDCUPFW" },
    @{ Major = 2; Minor = 17; Result = "fail"; Message = "the DDB's version is 2.17, expected 3.17" },
    @{ Major = 3; Minor = 16; Result = "fail"; Message = "the DDB's version is 3.16, expected 3.17" }
)) {
    $leImage[$ddb + 8] = $case.Major
    $leImage[$ddb + 9] = $case.Minor
    Write-Binary $pfwImage $leImage
    # Case count: 3
    Test-Case "the VxD checker handles DDB version $($case.Major).$($case.Minor)" `
        (Invoke-Script $vfx $pfwCheck @("-Image", $pfwImage)) $case.Result @($case.Message)
}

# The packaging writes one date into the class drivers' INFs and stops on a
# stale INF of another date.
$fx = New-PkgFixture "pkg-date" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
$clsInf = @("; SPDX-License-Identifier: GPL-2.0-or-later", "; Copyright (C) 2026 fixture", "[Version]", "Signature=`"`$Windows NT`$`"")
$cls9xInf = $clsInf[0..2] + @('Signature="$Chicago$"')
Write-Text (Join-Path "$fx-class" "src\class\inf\rdcuflp9.inf") ($cls9xInf + @("DriverVer=@DRIVERVER_DATE@,0.1.0.0"))
Write-Text (Join-Path "$fx-class" "src\class\inf\rdcucdc.inf") ($clsInf + @("DriverVer=09/08/2025,0.1.0.0"))
Write-Text (Join-Path $fx "out\class\uac1\rdcuuac1.inf") ($cls9xInf + @("DriverVer=@DRIVERVER_DATE@,0.1.2.0", "[SourceDisksFiles]", "rdcuuac1.sys=1"))
Test-Case "the packaging writes its date into the class drivers' INFs and the test set's, and the check passes" (Invoke-Packages $fx) "pass" `
    @("out\pkg\release: 98-me, nt-x86, nt-x64, 95, nt3-4,")
function Get-PkgText {
    param([string]$Fixture, [string]$Rel)
    $f = Join-Path $Fixture "out\pkg\release\$Rel"
    if (Test-Path -LiteralPath $f -PathType Leaf) { return [System.IO.File]::ReadAllText($f) }
    return ""
}
Test-Fact "USBDRV\floppy\98-me\rdcuflp9.inf carries the build's date, not the token" ((Get-PkgText $fx "USBDRV\floppy\98-me\rdcuflp9.inf").Contains("DriverVer=01/02/2026,0.1.0.0") -and -not (Get-PkgText $fx "USBDRV\floppy\98-me\rdcuflp9.inf").Contains("@DRIVERVER_DATE@"))
Test-Fact "USBDRV\cdc\nt-x86\rdcucdc.inf, dated by an older pin, carries the build's date" ((Get-PkgText $fx "USBDRV\cdc\nt-x86\rdcucdc.inf").Contains("DriverVer=01/02/2026,0.1.0.0"))
Test-Fact "the test set's INF carries the build's date" ((Get-PkgText $fx "USBDRV\test\uac1\98-me\rdcuuac1.inf").Contains("DriverVer=01/02/2026,0.1.2.0"))
Test-Fact "the INFs of the package carry one date" (@(Test-DriverVerDates -Dir @((Join-Path $fx "out\pkg\release"))).Count -eq 0)
function Invoke-ReleasePackages { param([string]$Fixture) return Invoke-Script $Fixture "make-packages.ps1" @("-Flavour", "release", "-NoFloppy", "-Release", "-ClassDir", "$Fixture-class") }
$env:RDCU_DRIVERVER_DATE = "01/02/2026"
Test-Case "with -Release, a development tree cannot reach package assembly" (Invoke-ReleasePackages $fx) "fail" @("does not match the function-driver release inventory pin")
Set-FixtureReleasePin $fx
Test-Case "with -Release, stamped INFs pass and a partial base download fails" (Invoke-ReleasePackages $fx) "fail" `
    @("out\pkg\release: 98-me, nt-x86, nt-x64, 95, nt3-4,", "cannot make a complete release base zip") @("DriverVer:")
$fx = New-PkgFixture "pkg-date-placeholder" ($infHead + @("[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
$datedHostInf = Join-Path $fx "out/wdm/x86/release/rdcuxhci.inf"
$datedHostText = Set-DriverVerDate ([IO.File]::ReadAllText($datedHostInf)) "01/01/2026"
[IO.File]::WriteAllText($datedHostInf, $datedHostText, [Text.Encoding]::ASCII)
Test-Case "without -Release, a package carrying one old date is made" (Invoke-Packages $fx) "pass" @("out\pkg\release: 98-me, nt-x86, nt-x64, 95, nt3-4,")
Set-FixtureReleasePin $fx
Test-Case "with -Release, a package carrying another date stops the packaging" (Invoke-ReleasePackages $fx) "fail" `
    @("DriverVer:", "carry 01/01/2026, not 01/02/2026")
$fx = New-PkgFixture "pkg-date-stale" ($infHead + @("DriverVer=03/04/2026,0.1.0.0", "[SourceDisksFiles.amd64]", "rdcuxhci.sys = 1"))
Test-Case "a stale INF built on another date stops the packaging" (Invoke-Packages $fx) "fail" @("DriverVer: the INFs carry 2 different dates, not one", "01/02/2026 in", "03/04/2026 in")
$env:RDCU_DRIVERVER_DATE = $savedDate

}
}

if (Select-CheckGroup 38) {
function Invoke-98MeCheck {
    param([switch]$RequireOffers)
    $flags = @(if ($RequireOffers) { "-RequireOffers" })
    $out = & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $repo "scripts/check-98me.ps1") -Root $offerPkg @flags
    return @{ Code = $LASTEXITCODE; Output = ($out -join "`n") }
}

$offerPkg = Join-Path $runDir "98me-offers"
New-Item -ItemType Directory -Path $offerPkg | Out-Null
Test-Case "an empty root permits zero 98-me offers by default" (Invoke-98MeCheck) "pass" @("0 file(s)")
Test-Case "an empty root fails when 98-me offers are required" (Invoke-98MeCheck -RequireOffers) "fail" `
    @("no 98-ME offer files found", $offerPkg) @("OK:")
$printer = Join-Path $offerPkg "USBDRV/printer/98-me"
$audio = Join-Path $offerPkg "USBDRV/test/uac1/98-me"
Write-Text (Join-Path $printer "README.TXT") @("printer")
Write-Text (Join-Path $audio "readme.txt") @("audio")
Test-Case "offer READMEs alone do not satisfy the 98-me requirement" (Invoke-98MeCheck -RequireOffers) "fail" `
    @("no 98-ME offer files found")
Write-Text (Join-Path $printer "printer.inf") @("[Version]", 'Signature="$Chicago$" ; package signature')
Write-Binary (Join-Path $audio "audio.sys") (New-PeFixture -Arch x86)
Write-Binary (Join-Path $offerPkg "USBDRV/audio/nt-x64/audio.sys") (New-PeFixture -Arch amd64)
Write-Text (Join-Path $offerPkg "98-me/printer.inf") @("[Version]", 'Signature="$Chicago$"')
Test-Case "clean 98-me offers pass with separate controller and NT families" (Invoke-98MeCheck -RequireOffers) "pass" @("2 file(s), 1 PE image(s), 1 INF(s)")

$duplicate = Join-Path $audio "PRINTER.INF"
Copy-Item -LiteralPath (Join-Path $printer "printer.inf") -Destination $duplicate
Test-Case "mixed-case, byte-identical 98-me offer names collide" (Invoke-98MeCheck) "fail" @("duplicate basename", "printer.inf", "PRINTER.INF")
Remove-Item -LiteralPath $duplicate

Write-Binary (Join-Path $audio "audio.sys") (New-PeFixture -Arch amd64)
Test-Case "amd64 in a 98-me offer fails" (Invoke-98MeCheck) "fail" @("audio.sys", "PE machine 0x8664", "expected i386")

Write-Binary (Join-Path $audio "audio.sys") (New-PeFixture -Arch x86)
Write-Text (Join-Path $printer "printer.inf") @("[Version]", 'Signature="$Windows NT$"', "[Strings]", 'Signature="$Chicago$"')
Test-Case "NT-only INF in a 98-me offer fails" (Invoke-98MeCheck) "fail" @("printer.inf", "9x Signature in [Version]")
Write-Text (Join-Path $printer "printer.inf") @("[Version]", 'Signature="$Chicago$" ; package signature')

# The UAS set in 98-me is staged into the shared offer folder too (design
# record 0072, section 2.4): held to the same rules there.
Write-Binary (Join-Path $offerPkg "98-me/rdcuas.sys") (New-PeFixture -Arch amd64)
Test-Case "amd64 UAS image in 98-me fails" (Invoke-98MeCheck) "fail" @("98-me", "rdcuas.sys", "PE machine 0x8664")
Write-Binary (Join-Path $offerPkg "98-me/rdcuas.sys") (New-PeFixture -Arch x86)
Write-Text (Join-Path $printer "RDCUAS.SYS") @("same name as the UAS image")
Test-Case "an offer named as a 98-me UAS file collides" (Invoke-98MeCheck) "fail" @("duplicate basename", "rdcuas.sys", "RDCUAS.SYS")
Remove-Item -LiteralPath (Join-Path $printer "RDCUAS.SYS")
Test-Case "the 98-me UAS image counts with the offers" (Invoke-98MeCheck -RequireOffers) "pass" @("3 file(s), 2 PE image(s), 1 INF(s)")
}

if (Select-CheckGroup 41) {
# Hosted serial model IDs against independent bridge tables.
$class = Join-Path $runDir "serial-wwinf-class"
$inf = Join-Path $runDir "rdcuserw.inf"
function Invoke-SerialWwInf {
    $result = & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $repo "scripts/check-serial-wwinf.ps1") -Path $inf -ClassDir $class -WorkingTree
    return @{ Code = $LASTEXITCODE; Output = ($result -join [Environment]::NewLine) }
}

Write-Text (Join-Path $class "src/manufacturer/serial/ftdi/rdcusrft.c") @(
    'static const AC_ID g_Ids[] = {',
    '    { 0x0403, 0x6001, AC_FAM_FTDI },',
    '    { 0x0403, 0x6010, AC_FAM_FTDI },',
    '    { 0, 0, 0 }',
    '};')
$models = @(
    '[Manufacturer]',
    '%Mfg%=SerModels',
    '[SerModels]',
    '%Generic%=RDCUSER,USB\Class_02&SubClass_02',
    '%Ftdi%=RDCUSER,USB\VID_0403&PID_6001',
    '%Ftdi%=RDCUSER,USB\VID_0403&PID_6010',
    '%Ftdi%=RDCUSER,USB\VID_0403&PID_6010&MI_00',
    '%Ftdi%=RDCUSER,USB\VID_0403&PID_6010&MI_01')
Write-Text $inf $models
Test-Case "hosted serial INF covers the bridge tables and split interfaces" (Invoke-SerialWwInf) "pass" @("5 IDs (2 bridges, 2 split interfaces)")

Write-Text $inf @($models | Where-Object { $_ -notlike '*PID_6001' })
Test-Case "hosted serial INF refuses a missing bare bridge ID" (Invoke-SerialWwInf) "fail" @('missing USB\VID_0403&PID_6001')

Write-Text $inf ($models + '%Ftdi%=RDCUSER,USB\VID_0403&PID_FFFF')
Test-Case "hosted serial INF refuses an unknown bridge ID" (Invoke-SerialWwInf) "fail" @('unexpected USB\VID_0403&PID_FFFF')

Write-Text $inf @($models | Where-Object { $_ -notlike '*&MI_01' })
Test-Case "hosted serial INF refuses a missing split interface ID" (Invoke-SerialWwInf) "fail" @('missing USB\VID_0403&PID_6010&MI_01')
}

# ---- result ------------------------------------------------------------------------

if (Select-CheckGroup 36) {
$bootPython = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
if (-not $DownloadsOnly) {
    & $bootPython -I -B (Join-Path $PSScriptRoot "..\scripts\check-maker.py") --self-test
    Test-Case "the maker check's made images, good and altered" @{ Code = $LASTEXITCODE; Output = "" } "pass"
    & $bootPython -I (Join-Path $PSScriptRoot "test-arrival-checks.py") $runDir
    Test-Case "the arrival snapshot evidence and installer guard fixtures" @{ Code = $LASTEXITCODE; Output = "" } "pass"
    & $bootPython -I -B (Join-Path $PSScriptRoot "test-cut-run.py")
    Test-Case "the release cut runner fixtures" @{ Code = $LASTEXITCODE; Output = "" } "pass"
}
$bootErrorAction = $ErrorActionPreference
$ErrorActionPreference = "Continue"
try {
    $bootResult = @(& $bootPython -I (Join-Path $PSScriptRoot "test-boot-package.py") $runDir $powershell 2>&1 |
        ForEach-Object { "$_" })
    $bootExit = $LASTEXITCODE
} finally {
    $ErrorActionPreference = $bootErrorAction
}
$bootResult | ForEach-Object { Write-Host $_ }
Test-Case "the BOOT packaging and media fixtures" @{ Code = $bootExit; Output = ($bootResult -join "`n") } "pass" `
    @("test_download_media_and_refusals", "test_signed_x64_download", "OK") @("skipped=")

}
if ($probeMade) {
    if (Select-CheckGroup 37) {
        Test-Fact "a file under -WorkDir that this run did not make is still there" (Test-Path -LiteralPath $probeFile -PathType Leaf)
    }
    Remove-Item -LiteralPath $probeDir -Recurse -Force
}

Write-Host ""
# Only the run's own folder is removed: whatever else is under -WorkDir is
# not this run's.
if ($Keep) {
    Write-Host "Scratch trees kept in $runDir"
} else {
    Remove-Item -LiteralPath $runDir -Recurse -Force
}
if ($script:failed -gt 0) {
    Write-Host ("{0} of {1} cases FAILED" -f $script:failed, $script:ran)
    exit 1
}
Write-Host ("All {0} cases passed" -f $script:ran)
exit 0
