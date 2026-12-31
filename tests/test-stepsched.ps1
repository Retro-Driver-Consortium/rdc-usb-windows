# test-stepsched.ps1 - the cases of the scheduler behind build.ps1 -Jobs
# (scripts\stepsched.ps1), on stand-in steps of the system, no compiler:
# the log of steps run on several processes is the log of steps run one at a time
# (the same lines in the order of the steps, the same result, with the steps' end
# times in any order); a failing step ends the run at the first failing step of
# the order, writes nothing after it and stops the steps still running; a slower
# earlier failure wins over a faster later one; a serial step waits for every step
# before it and a parallel step for the last serial step before it; no more than
# N steps run at once; a step the scheduler starts first is still written in its
# place; the processes of the steps end when the build's own process is killed;
# and the real build's plan (build.ps1 -ShowPlan): every step has a kind, the
# folders' builds are parallel, the packages hold up the checks of the images and
# wait for every build, and the plan is the same for -Jobs 1 and the default.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File <folder>\test-stepsched.ps1
#       [-WorkDir <dir>]
#
# Exit 0 when every case behaved as expected; 1 otherwise.
#
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

# -Workers N: the most processes a case may run at once; the cases that overlap steps need 6 and are left out below that.
param([string]$WorkDir = "", [int]$Workers = 6)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$scripts = Join-Path $PSScriptRoot "..\scripts"
. (Join-Path $scripts "stepsched.ps1")
$ps = (Get-Process -Id $PID).Path
if ($WorkDir -eq "") { $WorkDir = [System.IO.Path]::GetTempPath() }
$base = Join-Path $WorkDir ("rdcu-stepsched-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $base | Out-Null
$script:failed = 0
$script:cases = 0
function Report([string]$What, [bool]$Ok) {
    $script:cases++
    if ($Ok) { Write-Host "ok: $What" } else { Write-Host "FAILED: $What"; $script:failed++ }
}

function ConvertFrom-BuildPlan([string[]]$Plan) {
    foreach ($line in $Plan) {
        if ($line -match '^(\d+) ([SP]) \[([0-9,]*)\] (\d+) (.+)$') {
            [pscustomobject]@{ N = [int]$Matches[1]; Kind = $Matches[2]; Deps = $Matches[3]; Weight = [int]$Matches[4]; Name = $Matches[5] }
        }
    }
}

function Add-MmioFixture([string]$Dir) {
    Import-Module (Join-Path $scripts "common.psm1")
    $root = (Resolve-Path -LiteralPath (Join-Path $scripts "..")).ProviderPath
    # The check needs the EHCI folder, the staged source files and the build flags.
    New-Item -ItemType Directory -Path (Join-Path $Dir "src\wdm\ehci") -Force | Out-Null
    foreach ($file in @(Get-EhciOwnStageFiles $root)) {
        $target = Join-Path $Dir ($file.FullName.Substring($root.Length + 1))
        New-Item -ItemType Directory -Path (Split-Path -Parent $target) -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $target
    }
    foreach ($name in @("check-mmio-width.ps1", "build-ehci.ps1")) {
        Copy-Item -LiteralPath (Join-Path $scripts $name) -Destination (Join-Path $Dir "scripts")
    }
}

function New-Sleeper([string]$Dir) {
    # The sleeper notes its own process id and start time in a file beside it, so that
    # the test finds its sleepers without asking WMI, which a network logon refuses.
    $path = Join-Path $Dir "sleeper.ps1"
    $lines = @(
        "`$me = Get-Process -Id `$PID",
        "[IO.File]::WriteAllText((Join-Path '$Dir' ('sleeper-' + `$PID + '.pid')), (`$PID.ToString() + ' ' + `$me.StartTime.Ticks))",
        "Start-Sleep -Seconds 180")
    [IO.File]::WriteAllLines($path, $lines, [Text.Encoding]::ASCII)
    return $path
}

function Get-Sleepers([string]$Path) {
    # The sleepers of New-Sleeper's script $Path still running: the process id and start
    # time each noted, and the process of that id started at that time and not exited.
    $dir = Split-Path -Parent $Path
    foreach ($f in @(Get-ChildItem -LiteralPath $dir -Filter "sleeper-*.pid" -File -ErrorAction SilentlyContinue)) {
        $parts = ([IO.File]::ReadAllText($f.FullName)).Trim() -split " "
        if ($parts.Count -ne 2) { continue }
        $proc = Get-Process -Id ([int]$parts[0]) -ErrorAction SilentlyContinue
        if ($null -eq $proc) { continue }
        try {
            if ($proc.HasExited -or $proc.StartTime.Ticks -ne [int64]$parts[1]) { continue }
        } catch { continue }
        [pscustomobject]@{ ProcessId = $proc.Id }
    }
}

function New-Case([string]$Name) {
    $dir = Join-Path $base $Name
    New-Item -ItemType Directory -Path $dir | Out-Null
    return $dir
}

function New-StubCommand {
    # Step n runs the stand-in of Specs[n-1]: it notes its start, waits Ms
    # milliseconds, writes its lines (Out to standard output, Err to standard
    # error), makes the file Marker when it has one, notes its end and exits
    # with Code.
    param([object[]]$Specs, [string]$Dir)
    return {
        param([int]$n)
        $s = $Specs[$n - 1]
        $ev = Join-Path $Dir "ev-$n.txt"
        $code = "`$ProgressPreference = 'SilentlyContinue'`r`n"
        $code += "Add-Content -LiteralPath '$ev' -Value ('start ' + [DateTime]::UtcNow.Ticks)`r`n"
        $code += "Start-Sleep -Milliseconds $($s.Ms)`r`n"
        foreach ($l in @($s.Out)) { if ($null -ne $l) { $code += "[Console]::Out.WriteLine('$l')`r`n" } }
        foreach ($l in @($s.Err)) { if ($null -ne $l) { $code += "[Console]::Error.WriteLine('$l')`r`n" } }
        if ($s.Marker) { $code += "Set-Content -LiteralPath '$($s.Marker)' -Value x`r`n" }
        $code += "Add-Content -LiteralPath '$ev' -Value ('end ' + [DateTime]::UtcNow.Ticks)`r`n"
        $code += "exit $($s.Code)`r`n"
        $enc = [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($code))
        return @{ Exe = $ps; Args = @("-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-EncodedCommand", $enc) }
    }.GetNewClosure()
}

function Get-Stamps {
    param([string]$Dir, [int]$N)
    $f = Join-Path $Dir "ev-$N.txt"
    if (-not (Test-Path -LiteralPath $f)) { return $null }
    $r = @{ Start = [int64]0; End = [int64]0 }
    foreach ($line in @(Get-Content -LiteralPath $f)) {
        $p = $line -split " "
        if ($p[0] -eq "start") { $r.Start = [int64]$p[1] } elseif ($p[0] -eq "end") { $r.End = [int64]$p[1] }
    }
    return $r
}

function Invoke-Run {
    # The scheduler on the stand-ins; the lines written, the result and the failing step's exit code.
    param([string[]]$Names, [object[]]$Specs, [string[]]$Kinds, [int]$Jobs, [string]$Dir, [int[]]$Priority = @())
    $cmd = New-StubCommand $Specs $Dir
    $deps = Get-StepDeps $Kinds
    $out = @(Invoke-StepsParallel -Names $Names -Deps $deps -Jobs $Jobs -Command $cmd -Priority $Priority -WorkDir (Join-Path $Dir "work") 6>&1)
    $result = [int]$out[$out.Count - 1]
    $lines = @()
    if ($out.Count -gt 1) { $lines = @($out[0..($out.Count - 2)] | ForEach-Object { ("$_").TrimEnd("`r") }) }
    return @{ Result = $result; Lines = $lines; Code = $script:StepsFailedCode }
}

function New-Spec([int]$Ms, [int]$Code, [string[]]$Out = @(), [string[]]$Err = @(), [string]$Marker = "") {
    return @{ Ms = $Ms; Code = $Code; Out = $Out; Err = $Err; Marker = $Marker }
}

function Test-ErrorFile([string]$ErrPath, [string]$ScriptPath) {
    # The error file of an uncaught error in the build's step, whole: only line ends and the script's own path are
    # made alike; line and column are those of the statement in the script.
    if (-not (Test-Path -LiteralPath $ErrPath)) { return @{ Got = "(no error file)"; Want = ""; Same = $false } }
    $errText = [System.IO.File]::ReadAllText($ErrPath)
    $patchedLines = @([System.IO.File]::ReadAllText($ScriptPath) -split "\r?\n")
    $quietLine = 0
    for ($q = 0; $q -lt $patchedLines.Count; $q++) { if ($patchedLines[$q].Contains('if ($Quiet) { & $Step.Run $Step.Data }')) { $quietLine = $q; break } }
    $quietText = $patchedLines[$quietLine]
    $quietCol = $quietText.IndexOf('& $Step.Run') + 1
    $got = ($errText -replace "\r\n", "`n").Replace($ScriptPath, "<script>")
    $want = (@(
        ' Write-Error "boom"; Write-Host "after boom"  : boom',
        ('At <script>:' + ($quietLine + 1) + ' char:' + $quietCol),
        ('+ ' + $quietText),
        ('+' + (" " * $quietCol) + ("~" * '& $Step.Run $Step.Data'.Length)),
        '    + CategoryInfo          : NotSpecified: (:) [Write-Error], WriteErrorException',
        '    + FullyQualifiedErrorId : Microsoft.PowerShell.Commands.WriteErrorException') -join "`n")
    return @{ Got = $got; Want = $want; Same = ($got -ceq $want) }
}
Initialize-RdcuJob
# The system's drive mappings, read here with no help from the scheduler.
function Get-TestSubst {
    $map = @{}
    foreach ($line in @(& (Join-Path ([System.Environment]::SystemDirectory) "subst.exe") 2>$null)) {
        if ("$line" -match '^([A-Za-z]):\\: => (.+)$') { $map[$Matches[1].ToUpperInvariant()] = $Matches[2].Trim() }
    }
    return $map
}
function Get-FreeDriveLetters([int]$Count) {
    $taken = Get-TestSubst
    $free = @()
    foreach ($l in "ZYXWVUTSRQPONM".ToCharArray()) {
        if ($free.Count -ge $Count) { break }
        if (-not $taken.ContainsKey("$l") -and -not (Test-Path -LiteralPath ("$l" + ":\"))) { $free += "$l" }
    }
    return $free
}
$substExe = Join-Path ([System.Environment]::SystemDirectory) "subst.exe"
function Remove-ByTarget([string]$Letter, [string]$Target) {
    # Removes a mapping only while the letter is aimed at that target (so a mapping that is not ours is never removed).
    $now = Get-TestSubst
    if ($now.ContainsKey($Letter) -and $now[$Letter] -ieq $Target) { [void][RdcuJob]::RemoveDrive($Letter + ":", $Target) }
}
try {
    $multi = $Workers -ge 6
    if (-not $multi) { Report "the cases that overlap steps are left out: fewer than six workers allowed" $true }
    if ($multi) {
        # The prerequisites of each kind.
        $d = Get-StepDeps @("S", "P", "P", "S", "P", "S")
        Report "an S step waits for every step before it" ((@($d[3]) -join ",") -eq "1,2,3" -and (@($d[5]) -join ",") -eq "1,2,3,4,5" -and @($d[0]).Count -eq 0)
        Report "a P step waits for the last S step before it" ((@($d[1]) -join ",") -eq "1" -and (@($d[2]) -join ",") -eq "1" -and (@($d[4]) -join ",") -eq "4")
        $d = Get-StepDeps @("P", "P")
        Report "P steps with no S step before them wait for nothing" (@($d[0]).Count -eq 0 -and @($d[1]).Count -eq 0)

        # The log is the log of a run one step at a time, for any number of processes.
        $names = @("one", "two", "three", "four", "five", "six", "seven")
        $kinds = @("P", "P", "P", "P", "P", "P", "P")
        $specs = @(
            (New-Spec 900 0 @("one a", "one b")), (New-Spec 100 0 @("two a") @("two err")), (New-Spec 300 0 @()),
            (New-Spec 50 0 @("four a")), (New-Spec 700 0 @("five a", "five b", "five c")), (New-Spec 10 0 @("six a")),
            (New-Spec 400 0 @("seven a"))
        )
        $dir1 = New-Case "log1"
        $dir4 = New-Case "log4"
        $r1 = Invoke-Run $names $specs $kinds 1 $dir1
        $r4 = Invoke-Run $names $specs $kinds 4 $dir4
        $expected = @()
        for ($i = 0; $i -lt 7; $i++) {
            foreach ($l in @($specs[$i].Out)) { $expected += $l }
            foreach ($l in @($specs[$i].Err)) { $expected += $l }
        }
        Report "the steps' results are 0 with one process and with four" ($r1.Result -eq 0 -and $r4.Result -eq 0)
        Report "one process and four give one log" (($r1.Lines -join "`n") -eq ($r4.Lines -join "`n"))
        $sort = { param($x) @($x | Sort-Object) }
        Report "the log has every line of every step, and no other" (((& $sort $r4.Lines) -join "`n") -eq ((& $sort $expected) -join "`n"))
        $one = @($r4.Lines)
        Report "step 1's lines come before step 2's although step 2 ended first" ($one.IndexOf("one b") -ge 0 -and $one.IndexOf("one b") -lt $one.IndexOf("two a"))
        $s1 = Get-Stamps $dir4 1; $s2 = Get-Stamps $dir4 2
        Report "step 2 ended before step 1 with four processes" ($s2.End -lt $s1.End)
        $s1 = Get-Stamps $dir1 1; $s2 = Get-Stamps $dir1 2
        Report "step 2 started after step 1 ended with one process" ($s2.Start -ge $s1.End)

        # A line that ends in a carriage return is written as it came (a step's child writes such lines).
        $dir = New-Case "cr"
        $cmdCr = {
            param([int]$n)
            $code = "[Console]::Out.Write('a' + [char]13 + [char]10); [Console]::Out.Write('b' + [char]10); exit 0"
            return @{ Exe = $ps; Args = @("-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-EncodedCommand", [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($code))) }
        }
        $o = @(Invoke-StepsParallel -Names @("a") -Deps (Get-StepDeps @("P")) -Jobs 1 -Command $cmdCr -WorkDir (Join-Path $dir "work") 6>&1)
        Report "a line ends at a line feed or a carriage return and a line feed, as a program's lines do" ($o.Count -ge 3 -and "$($o[0])" -eq "a" -and "$($o[1])" -eq "b")

        # Each step has the environment, the working folder and the arguments it was given, and no input.
        $dir = New-Case "env"
        $stub = Join-Path $dir "stub.ps1"
        [System.IO.File]::WriteAllText($stub, "[Console]::Out.WriteLine('step ' + `$args[1] + ' tmp=' + `$env:TMP + ' temp=' + `$env:TEMP + ' cwd=' + [System.IO.Directory]::GetCurrentDirectory() + ' x=' + `$env:RDCU_STEPSCHED_X + ' arg=' + `$args[0] + ' in=' + [Console]::In.ReadToEnd().Length)`r`n", (New-Object System.Text.ASCIIEncoding))
        $cmdEnv = {
            param([int]$n)
            $own = Join-Path $dir "own$n"
            New-Item -ItemType Directory -Path $own | Out-Null
            return @{ Exe = $ps; Args = @("-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", $stub, "a b `"c`" 50%", "$n"); Env = @{ TMP = $own; TEMP = $own; RDCU_STEPSCHED_X = "x$n" }; Cwd = $own }
        }.GetNewClosure()
        $savedX = $env:RDCU_STEPSCHED_X
        $env:RDCU_STEPSCHED_X = "caller"
        try {
            $o = @(Invoke-StepsParallel -Names @("a", "b") -Deps (Get-StepDeps @("P", "P")) -Jobs 2 -Command $cmdEnv -WorkDir (Join-Path $dir "work") 6>&1 | ForEach-Object { ("$_").TrimEnd("`r") })
        } finally { $env:RDCU_STEPSCHED_X = $savedX }
        $own1 = Join-Path $dir "own1"; $own2 = Join-Path $dir "own2"
        Report "each step has its own TMP, TEMP and working folder, its own variable, its arguments as given, and an empty input" ($o.Count -ge 3 -and
            $o[0] -eq "step 1 tmp=$own1 temp=$own1 cwd=$own1 x=x1 arg=a b `"c`" 50% in=0" -and $o[1] -eq "step 2 tmp=$own2 temp=$own2 cwd=$own2 x=x2 arg=a b `"c`" 50% in=0")

        # The first failing step in the order of the steps ends the run.
        $dir = New-Case "fail"
        $m4 = Join-Path $dir "m4"; $m5 = Join-Path $dir "m5"; $m6 = Join-Path $dir "m6"
        $specs = @(
            (New-Spec 50 0 @("a")), (New-Spec 1200 0 @("b")), (New-Spec 100 7 @("c bad")),
            (New-Spec 4000 0 @("d") @() $m4), (New-Spec 4000 0 @("e") @() $m5), (New-Spec 4000 0 @("f") @() $m6)
        )
        $r = Invoke-Run @("a", "b", "c", "d", "e", "f") $specs @("P", "P", "P", "P", "P", "P") 6 $dir
        Report "a failing step gives its number and its exit code" ($r.Result -eq 3 -and $r.Code -eq 7)
        Report "the log ends with the failing step's lines" ($r.Lines[$r.Lines.Count - 1] -eq "c bad" -and $r.Lines -contains "a" -and $r.Lines -contains "b")
        Start-Sleep -Milliseconds 4500
        Report "the steps still running at the failure are stopped" (-not (Test-Path -LiteralPath $m4) -and -not (Test-Path -LiteralPath $m5) -and -not (Test-Path -LiteralPath $m6))
        Report "no step after the failing one is written" ($r.Lines -notcontains "d" -and $r.Lines -notcontains "e" -and $r.Lines -notcontains "f")

        # A slower earlier failure wins over a faster later one.
        $dir = New-Case "twofail"
        $specs = @((New-Spec 50 0 @("a")), (New-Spec 1200 5 @("b bad")), (New-Spec 10 9 @("c bad")), (New-Spec 10 0 @("d")))
        $r = Invoke-Run @("a", "b", "c", "d") $specs @("P", "P", "P", "P") 4 $dir
        Report "the first failure of the order is the one reported" ($r.Result -eq 2 -and $r.Code -eq 5 -and $r.Lines -notcontains "c bad" -and $r.Lines[$r.Lines.Count - 1] -eq "b bad")

        # Serial steps wait, parallel steps overlap.
        $dir = New-Case "barrier"
        $specs = @(
            (New-Spec 300 0), (New-Spec 900 0), (New-Spec 200 0), (New-Spec 300 0), (New-Spec 200 0), (New-Spec 200 0), (New-Spec 100 0)
        )
        $r = Invoke-Run @("s1", "p2", "p3", "s4", "p5", "p6", "s7") $specs @("S", "P", "P", "S", "P", "P", "S") 4 $dir
        $t = 1..7 | ForEach-Object { Get-Stamps $dir $_ }
        Report "the barrier run passed" ($r.Result -eq 0)
        Report "a parallel step starts after the serial step before it ended" ($t[1].Start -ge $t[0].End -and $t[2].Start -ge $t[0].End)
        Report "parallel steps overlap" ($t[2].Start -lt $t[1].End)
        Report "a serial step starts after every step before it ended" ($t[3].Start -ge $t[1].End -and $t[3].Start -ge $t[2].End -and $t[6].Start -ge $t[4].End -and $t[6].Start -ge $t[5].End)
        Report "a parallel step after a serial step starts after it ended" ($t[4].Start -ge $t[3].End -and $t[5].Start -ge $t[3].End)

        # A step's exact lines: non-ASCII text, an empty line and a trailing carriage return reach the log as written.
        $dir = New-Case "exact"
        $stubText = Join-Path $dir "exact.ps1"
        [System.IO.File]::WriteAllText($stubText, "param([string]`$log)`r`n`$w = New-Object System.IO.StreamWriter(`$log, `$false, (New-Object System.Text.UTF8Encoding(`$false)))`r`n`$w.NewLine = [string][char]10`r`n`$w.WriteLine('caf' + [char]0xE9 + ' ' + [char]0x20AC)`r`n`$w.WriteLine('')`r`n`$w.WriteLine('tail' + [char]13)`r`n`$w.Dispose()`r`nexit 0`r`n", (New-Object System.Text.ASCIIEncoding))
        $cmdExact = {
            param([int]$n, [string]$log)
            return @{ Exe = $ps; Args = @("-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", $stubText, $log) }
        }.GetNewClosure()
        $o = @(Invoke-StepsParallel -Names @("a") -Deps (Get-StepDeps @("P")) -Jobs 1 -Command $cmdExact -WorkDir (Join-Path $dir "work") 6>&1 | ForEach-Object { "$_" })
        Report "a step's log is read as UTF-8, with its empty line, one line each" ($o.Count -ge 4 -and $o[0] -eq ("caf" + [char]0xE9 + " " + [char]0x20AC) -and $o[1] -eq "" -and $o[2] -eq "tail" -and $o[$o.Count - 1] -eq "0")

        # An error a step does not catch is written after its lines and ends the build with a distinct result.
        $dir = New-Case "uncaught"
        $stubErr = Join-Path $dir "err.ps1"
        [System.IO.File]::WriteAllText($stubErr, "param([string]`$log)`r`n[System.IO.File]::WriteAllText(`$log, 'before' + [char]10)`r`n[System.IO.File]::WriteAllText(`$log + '.err', 'the step threw')`r`nexit 1`r`n", (New-Object System.Text.ASCIIEncoding))
        $cmdErr = {
            param([int]$n, [string]$log)
            return @{ Exe = $ps; Args = @("-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", $stubErr, $log) }
        }.GetNewClosure()
        $o = @(Invoke-StepsParallel -Names @("a") -Deps (Get-StepDeps @("P")) -Jobs 1 -Command $cmdErr -WorkDir (Join-Path $dir "work") 6>&1 | ForEach-Object { "$_" })
        Report "an uncaught error of a step is written after its lines and marked" ($o[0] -eq "before" -and $o[1] -eq "the step threw" -and $script:StepsUncaught -eq 1 -and $o[$o.Count - 1] -eq "1")

        # What a step leaves running after its program has ended is ended, and the step ends.
        $dir = New-Case "descendant"
        $sleeper = New-Sleeper $dir
        $stubDesc = Join-Path $dir "desc.ps1"
        # The stub notes the sleeper's process id and start time itself, so that the case knows it started before it judges.
        $descText = "`$c = Start-Process -FilePath '$ps' -ArgumentList @('-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File', ('`"' + '$sleeper' + '`"')) -WindowStyle Hidden -PassThru`r`n" +
            "[IO.File]::WriteAllText('$dir\sleeper-' + `$c.Id + '.pid', (`$c.Id.ToString() + ' ' + `$c.StartTime.Ticks))`r`nexit 0`r`n"
        [System.IO.File]::WriteAllText($stubDesc, $descText, (New-Object System.Text.ASCIIEncoding))
        $cmdDesc = {
            param([int]$n, [string]$log)
            return @{ Exe = $ps; Args = @("-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", $stubDesc) }
        }.GetNewClosure()
        $r = Invoke-StepsParallel -Names @("a") -Deps (Get-StepDeps @("P")) -Jobs 1 -Command $cmdDesc -WorkDir (Join-Path $dir "work") 6>&1 | Where-Object { $_ -is [int] }
        # The sleeper was started and has noted itself (its PID file) before the judging, so that one the scheduler failed to end cannot pass unseen.
        $noted = $false
        for ($k = 0; $k -lt 100; $k++) {
            if (@(Get-ChildItem -LiteralPath $dir -Filter "sleeper-*.pid" -File -ErrorAction SilentlyContinue).Count -ge 1) { $noted = $true; break }
            Start-Sleep -Milliseconds 100
        }
        $left = @()
        for ($k = 0; $k -lt 50; $k++) {
            $left = @(Get-Sleepers $sleeper)
            if ($left.Count -eq 0) { break }
            Start-Sleep -Milliseconds 100
        }
        foreach ($p in $left) { try { Stop-Process -Id $p.ProcessId -Force } catch { } }
        Report "a program a step started and left running is ended with the step, which ends" ($noted -and $left.Count -eq 0 -and "$r" -eq "0")

        # Stopping the build the way Ctrl+C does, with the calling shell alive, ends what the steps started and leaves no folder.
        $dir = New-Case "stop"
        $sleeper = New-Sleeper $dir
        $stubStop = Join-Path $dir "stop.ps1"
        [System.IO.File]::WriteAllText($stubStop, "Start-Process -FilePath '$ps' -ArgumentList @('-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File', ('`"' + '$sleeper' + '`"')) -WindowStyle Hidden | Out-Null`r`nStart-Sleep -Seconds 60`r`n", (New-Object System.Text.ASCIIEncoding))
        $workStop = Join-Path $dir "work"
        $shell = [powershell]::Create()
        [void]$shell.AddScript(". '$(Join-Path $scripts "stepsched.ps1")'; `$cmd = { param([int]`$n, [string]`$log) return @{ Exe = '$ps'; Args = @('-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File', '$stubStop') } }; Invoke-StepsParallel -Names @('a', 'b') -Deps (Get-StepDeps @('P', 'P')) -Jobs 2 -Command `$cmd -WorkDir '$workStop'")
        $async = $shell.BeginInvoke()
        $running = @()
        for ($k = 0; $k -lt 100; $k++) {
            Start-Sleep -Milliseconds 200
            $running = @(Get-Sleepers $sleeper)
            if ($running.Count -ge 2) { break }
        }
        Report "the steps' descendants started" ($running.Count -eq 2)
        $shell.Stop()
        $left = @()
        for ($k = 0; $k -lt 100; $k++) {
            Start-Sleep -Milliseconds 200
            $left = @(Get-Sleepers $sleeper)
            if ($left.Count -eq 0 -and -not (Test-Path -LiteralPath $workStop)) { break }
        }
        foreach ($p in $left) { try { Stop-Process -Id $p.ProcessId -Force } catch { } }
        $shell.Dispose()
        Report "a stop with the calling shell alive ends the steps and their descendants and removes the scheduler's folder" ($left.Count -eq 0 -and -not (Test-Path -LiteralPath $workStop))

        # A barrier that fails starts no builder after it.
        $dir = New-Case "barrierfail"
        $m2 = Join-Path $dir "m2"; $m3 = Join-Path $dir "m3"
        $specs = @((New-Spec 100 0 @("check")), (New-Spec 200 1 @("barrier failed")), (New-Spec 100 0 @("builder") @() $m2), (New-Spec 100 0 @("builder") @() $m3))
        $r = Invoke-Run @("check", "barrier", "b1", "b2") $specs @("P", "S", "P", "P") 4 $dir
        Start-Sleep -Milliseconds 800
        Report "a failed barrier ends the run at the barrier and no builder started" ($r.Result -eq 2 -and -not (Test-Path -LiteralPath $m2) -and -not (Test-Path -LiteralPath $m3) -and -not (Test-Path -LiteralPath (Join-Path $dir "ev-3.txt")) -and -not (Test-Path -LiteralPath (Join-Path $dir "ev-4.txt")))

        # Steps that name one lock do not overlap; others do.
        $dir = New-Case "lock"
        $specs = @((New-Spec 600 0), (New-Spec 600 0), (New-Spec 600 0))
        $cmdL = New-StubCommand $specs $dir
        $null = @(Invoke-StepsParallel -Names @("a", "b", "c") -Deps (Get-StepDeps @("P", "P", "P")) -Jobs 3 -Command $cmdL -Locks @("kit", "kit", "") -WorkDir (Join-Path $dir "work") 6>&1)
        $t = 1..3 | ForEach-Object { Get-Stamps $dir $_ }
        Report "two steps with one lock do not overlap, and a step with none runs beside them" (($t[1].Start -ge $t[0].End -or $t[0].Start -ge $t[1].End) -and $t[2].Start -lt $t[0].End)

        # At most N at once.
        $dir = New-Case "cap"
        $specs = 1..8 | ForEach-Object { New-Spec 700 0 }
        $r = Invoke-Run (1..8 | ForEach-Object { "s$_" }) $specs (1..8 | ForEach-Object { "P" }) 3 $dir
        $t = 1..8 | ForEach-Object { Get-Stamps $dir $_ }
        $most = 0
        foreach ($x in $t) { $n = @($t | Where-Object { $_.Start -le $x.Start -and $_.End -gt $x.Start }).Count; if ($n -gt $most) { $most = $n } }
        Report "no more than three steps ran at once, and three did" ($r.Result -eq 0 -and $most -eq 3)

        # The step started first is written in its place.
        $dir = New-Case "weight"
        $specs = @((New-Spec 100 0 @("a")), (New-Spec 100 0 @("b")), (New-Spec 100 0 @("c")))
        $r = Invoke-Run @("a", "b", "c") $specs @("P", "P", "P") 1 $dir @(0, 0, 9)
        $t = 1..3 | ForEach-Object { Get-Stamps $dir $_ }
        Report "the heavier step starts first and the log keeps the order" ($t[2].Start -lt $t[0].Start -and $t[0].Start -lt $t[1].Start -and ($r.Lines -join "|") -eq "a|b|c")

        # The steps' processes end with the build's.
        $dir = New-Case "orphan"
        $sleeper = New-Sleeper $dir
        $driver = Join-Path $dir "driver.ps1"
        $driverText = @"
    `$ErrorActionPreference = 'Stop'
    . '$(Join-Path $scripts "stepsched.ps1")'
    `$cmd = { param([int]`$n) return @{ Exe = '$ps'; Args = @('-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File', '$sleeper') } }
    `$null = Invoke-StepsParallel -Names @('a', 'b') -Deps (Get-StepDeps @('P', 'P')) -Jobs 2 -Command `$cmd -WorkDir '$(Join-Path $dir "work")'
"@
        [System.IO.File]::WriteAllText($driver, $driverText, (New-Object System.Text.ASCIIEncoding))
        $sched = Start-Process -FilePath $ps -ArgumentList @("-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-File", ('"' + $driver + '"')) -PassThru -WindowStyle Hidden
        $null = $sched.Handle
        $running = @()
        for ($k = 0; $k -lt 100; $k++) {
            Start-Sleep -Milliseconds 200
            $running = @(Get-Sleepers $sleeper)
            if ($running.Count -ge 2) { break }
        }
        Report "the steps' programs started" ($running.Count -eq 2)
        try { $sched.Kill() } catch { }
        $left = @()
        for ($k = 0; $k -lt 50; $k++) {
            Start-Sleep -Milliseconds 200
            $left = @(Get-Sleepers $sleeper)
            if ($left.Count -eq 0) { break }
        }
        foreach ($p in $left) { try { Stop-Process -Id $p.ProcessId -Force } catch { } }
        Report "the steps' programs end when the build's process is killed" ($left.Count -eq 0)

        # A drive mapping a step's program made is removed with the step's tree: when an earlier step fails,
        # when the build is cancelled, and a mapping that was there before or is aimed elsewhere is left.
        function New-SubstFixture([string]$Case, [int]$Need = 3) {
            $dir = New-Case $Case
            $letters = @(Get-FreeDriveLetters $Need)
            if ($letters.Count -lt $Need) { $letters = @() }
            $fx = @{ Dir = $dir; Letters = $letters; Pushed = @(); Prefix = (Join-Path $dir "uacwdm-"); Marker = (Join-Path $dir "mapped.txt") }
            $fx.Own = $fx.Prefix + "one"; $fx.Other = Join-Path $dir "elsewhere"; $fx.Pre = $fx.Prefix + "before"
            foreach ($d in @($fx.Own, $fx.Other, $fx.Pre)) { New-Item -ItemType Directory -Path $d | Out-Null }
            if ($letters.Count -eq 0) { return $fx }
            # A mapping that is already there (this build's prefix, but not made by the step).
            if ($letters.Count -ge 3) { & $substExe ($letters[2] + ":") $fx.Pre | Out-Null }
            # The step's program: two mappings, one under the prefix and one elsewhere, then it waits.
            $code = "`$ProgressPreference = 'SilentlyContinue'`r`n"
            $code += "& '$substExe' '$($letters[0]):' '$($fx.Own)'`r`n"
            if ($letters.Count -ge 2) { $code += "& '$substExe' '$($letters[1]):' '$($fx.Other)'`r`n" }
            $code += "Set-Content -LiteralPath '$($fx.Marker)' -Value x`r`nStart-Sleep -Seconds 120`r`n"
            $fx.Mapper = [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($code))
            # A program that maps one drive under the prefix and ends, as a builder that cannot undo it would.
            $code = "`$ProgressPreference = 'SilentlyContinue'`r`n& '$substExe' '$($letters[0]):' '$($fx.Own)'`r`nexit 0`r`n"
            $fx.QuickMapper = [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($code))
            # The step that fails once the mapping is there.
            $code = "`$ProgressPreference = 'SilentlyContinue'`r`n"
            $code += "for (`$k = 0; `$k -lt 300 -and -not (Test-Path -LiteralPath '$($fx.Marker)'); `$k++) { Start-Sleep -Milliseconds 100 }`r`nexit 1`r`n"
            $fx.Failer = [Convert]::ToBase64String([System.Text.Encoding]::Unicode.GetBytes($code))
            return $fx
        }
        function Remove-SubstFixture($fx) {
            # A definition pushed over a letter by a case (its own target is the one the case names) comes off first,
            # then the mapping under it.
            foreach ($l in @($fx.Pushed)) { if ($l) { Remove-ByTarget $l[0] $l[1] } }
            for ($x = 0; $x -lt $fx.Letters.Count; $x++) { Remove-ByTarget $fx.Letters[$x] @($fx.Own, $fx.Other, $fx.Pre)[$x] }
        }
        function Get-SubstOutcome($fx) {
            $now = Get-TestSubst
            return @{ Own = $now.ContainsKey($fx.Letters[0]); Other = $now.ContainsKey($fx.Letters[1]); Pre = $now.ContainsKey($fx.Letters[2]) }
        }
        function New-ProcessStep([string]$Encoded, [string[]]$Subst = @()) {
            return @{ Exe = $ps; Args = @("-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-EncodedCommand", $Encoded); Subst = $Subst }
        }

        $fx = New-SubstFixture "subst-fail"
        if ($fx.Letters.Count -lt 3) { Report "the failing-step drive-mapping case is left out: three free drive letters are needed" $true }
        if ($fx.Letters.Count -eq 3) {
            try {
                # Step 2 maps the drives and waits; step 1 fails once they are mapped, and step 2 is killed.
                $stepFail = New-ProcessStep $fx.Failer; $stepMap = New-ProcessStep $fx.Mapper @($fx.Prefix)
                $cmd = { param([int]$n) if ($n -eq 1) { return $stepFail } return $stepMap }.GetNewClosure()
                $out = @(Invoke-StepsParallel -Names @("fails", "maps") -Deps (Get-StepDeps @("P", "P")) -Jobs 2 -Command $cmd -WorkDir (Join-Path $fx.Dir "work") 6>&1)
                $o = Get-SubstOutcome $fx
                Report "an earlier step fails while a later step's drive mapping is live: the step is ended and its mapping is removed, with the letter and target written" ([int]@($out | Where-Object { $_ -is [int] })[-1] -eq 1 -and (Test-Path -LiteralPath $fx.Marker) -and -not $o.Own -and (@($out | Where-Object { "$_" -like ("step 2 left the drive mapping " + $fx.Letters[0] + ": => " + $fx.Own + "*") }).Count -eq 1))
                Report "a mapping aimed elsewhere, and one that was there before the step, are not removed" ($o.Other -and $o.Pre)
            } finally { Remove-SubstFixture $fx }
        }

        $fx = New-SubstFixture "subst-cancel"
        if ($fx.Letters.Count -lt 3) { Report "the cancelled-run drive-mapping case is left out: three free drive letters are needed" $true }
        if ($fx.Letters.Count -eq 3) {
            try {
                # The build ends on an error of its own (as on Ctrl+C) while the mapping is live.
                $stepMap = New-ProcessStep $fx.Mapper @($fx.Prefix)
                $marker = $fx.Marker
                $cmd = {
                    param([int]$n)
                    if ($n -eq 1) { return $stepMap }
                    for ($k = 0; $k -lt 300 -and -not (Test-Path -LiteralPath $marker); $k++) { Start-Sleep -Milliseconds 100 }
                    throw "cancelled"
                }.GetNewClosure()
                $thrown = ""
                $said = Join-Path $fx.Dir "said.txt"
                try { $null = @(Invoke-StepsParallel -Names @("maps", "cancel") -Deps (Get-StepDeps @("P", "P")) -Jobs 2 -Command $cmd -WorkDir (Join-Path $fx.Dir "work") 6>$said) } catch { $thrown = "$($_.Exception.Message)" }
                $o = Get-SubstOutcome $fx
                Report "the scheduler ends with the mapping live (cancelled): its mapping is removed and the others are left" ($thrown -eq "cancelled" -and (Test-Path -LiteralPath $fx.Marker) -and -not $o.Own -and $o.Other -and $o.Pre -and (Test-Path -LiteralPath $said) -and ([System.IO.File]::ReadAllText($said) -match ("step 1 left the drive mapping " + $fx.Letters[0] + ": => ")))
            } finally { Remove-SubstFixture $fx }
        }

        # The mapping is swapped after the scheduler's last read of it: the removal is by letter and target
        # together, so the replacement (another target on that letter) is left alone.
        $fx = New-SubstFixture "subst-swap" 1
        if ($fx.Letters.Count -lt 1) { Report "the swapped-mapping case is left out: a free drive letter is needed" $true }
        if ($fx.Letters.Count -ge 1) {
            try {
                $stepMap = New-ProcessStep $fx.QuickMapper @($fx.Prefix)
                $cmd = { param([int]$n) return $stepMap }.GetNewClosure()
                $swapTo = $fx.Other; $swapLetter = $fx.Letters[0]; $swapExe = $substExe
                $script:SubstAfterRead = { param($l, $t) & $swapExe ($swapLetter + ":") /d | Out-Null; & $swapExe ($swapLetter + ":") $swapTo | Out-Null }.GetNewClosure()
                try { $null = @(Invoke-StepsParallel -Names @("maps") -Deps (Get-StepDeps @("P")) -Jobs 1 -Command $cmd -WorkDir (Join-Path $fx.Dir "work") 6>&1) } finally { $script:SubstAfterRead = $null }
                $now = Get-TestSubst
                Report "a letter given to another target after the last read is not removed" ($now.ContainsKey($fx.Letters[0]) -and $now[$fx.Letters[0]] -ieq $fx.Other)
            } finally { $script:SubstAfterRead = $null; Remove-ByTarget $fx.Letters[0] $fx.Other; Remove-SubstFixture $fx }
        }

        # A removal that fails once keeps the step's snapshot, the cleanup after the run removes the mapping, and
        # a mapping that cannot be removed at all is reported (the build fails when it is otherwise successful).
        $fx = New-SubstFixture "subst-retry" 1
        if ($fx.Letters.Count -lt 1) { Report "the retried-removal case is left out: a free drive letter is needed" $true }
        if ($fx.Letters.Count -ge 1) {
            try {
                $stepMap = New-ProcessStep $fx.QuickMapper @($fx.Prefix)
                $cmd = { param([int]$n) return $stepMap }.GetNewClosure()
                $script:RemoveCalls = 0
                $script:SubstRemove = { param($l, $t) $script:RemoveCalls++; if ($script:RemoveCalls -eq 1) { return $false }; return [RdcuJob]::RemoveDrive($l + ":", $t) }
                try { $out = @(Invoke-StepsParallel -Names @("maps") -Deps (Get-StepDeps @("P")) -Jobs 1 -Command $cmd -WorkDir (Join-Path $fx.Dir "work") 6>&1) } finally { $script:SubstRemove = $null }
                $now = Get-TestSubst
                Report "a removal that failed is tried again after the run, and the mapping is gone" ($script:RemoveCalls -eq 2 -and -not $now.ContainsKey($fx.Letters[0]) -and -not $script:StepsSubstLeft)
            } finally { $script:SubstRemove = $null; Remove-SubstFixture $fx }
        }
        $fx = New-SubstFixture "subst-stuck" 1
        if ($fx.Letters.Count -lt 1) { Report "the stuck-mapping case is left out: a free drive letter is needed" $true }
        if ($fx.Letters.Count -ge 1) {

            try {
                $stepMap = New-ProcessStep $fx.QuickMapper @($fx.Prefix)
                $cmd = { param([int]$n) return $stepMap }.GetNewClosure()
                $script:SubstRemove = { param($l, $t) return $false }
                try { $out = @(Invoke-StepsParallel -Names @("maps") -Deps (Get-StepDeps @("P")) -Jobs 1 -Command $cmd -WorkDir (Join-Path $fx.Dir "work") 6>&1) } finally { $script:SubstRemove = $null }
                $now = Get-TestSubst
                Report "a mapping that cannot be removed is still there and is reported as left" ($script:StepsSubstLeft -and $now.ContainsKey($fx.Letters[0]))
            } finally { $script:SubstRemove = $null; Remove-SubstFixture $fx }
        }

        # Another definition is pushed over the owned one after the last read: the owned definition is removed
        # (the check is on every definition of the letter, not on the one in effect) and the pushed one stays.
        $fx = New-SubstFixture "subst-push" 1
        if ($fx.Letters.Count -lt 1) { Report "the pushed-definition case is left out: a free drive letter is needed" $true }
        if ($fx.Letters.Count -ge 1) {
            try {
                $stepMap = New-ProcessStep $fx.QuickMapper @($fx.Prefix)
                $cmd = { param([int]$n) return $stepMap }.GetNewClosure()
                $pushLetter = $fx.Letters[0]; $pushTo = "\??\" + $fx.Other
                $fx.Pushed = @(, @($pushLetter, $fx.Other))
                $script:SubstAfterRead = { param($l, $t) [void][RdcuJob]::AddDrive($pushLetter + ":", $pushTo) }.GetNewClosure()
                try { $null = @(Invoke-StepsParallel -Names @("maps") -Deps (Get-StepDeps @("P")) -Jobs 1 -Command $cmd -WorkDir (Join-Path $fx.Dir "work") 6>&1) } finally { $script:SubstAfterRead = $null }
                $defs = @([RdcuJob]::QueryDrive($pushLetter + ":"))
                Report "the owned definition is gone from under a definition pushed over it, and the pushed one stays" ($defs.Count -eq 1 -and $defs[0] -ieq $pushTo -and -not $script:StepsSubstLeft)
            } finally { $script:SubstAfterRead = $null; Remove-SubstFixture $fx }
        }

        # A removal fails once and a definition is pushed over the owned one meanwhile: the retry after the run works
        # from what was recorded (letter and exact target), not from what subst.exe shows, so the owned definition
        # is still found under the pushed one, removed, and the pushed one stays.
        $fx = New-SubstFixture "subst-retry-push" 1
        if ($fx.Letters.Count -lt 1) { Report "the retry-under-a-pushed-definition case is left out: a free drive letter is needed" $true }
        if ($fx.Letters.Count -ge 1) {
            try {
                $stepMap = New-ProcessStep $fx.QuickMapper @($fx.Prefix)
                $cmd = { param([int]$n) return $stepMap }.GetNewClosure()
                $pushLetter = $fx.Letters[0]; $pushTo = "\??\" + $fx.Other
                $fx.Pushed = @(, @($pushLetter, $fx.Other))
                $ctl = @{ Calls = 0 }
                $script:SubstAfterRead = { param($l, $t) if ($ctl.Calls -eq 0) { [void][RdcuJob]::AddDrive($pushLetter + ":", $pushTo) } }.GetNewClosure()
                $script:SubstRemove = { param($l, $t) $ctl.Calls++; if ($ctl.Calls -eq 1) { return $false }; return [RdcuJob]::RemoveDrive($l + ":", $t) }
                try { $null = @(Invoke-StepsParallel -Names @("maps") -Deps (Get-StepDeps @("P")) -Jobs 1 -Command $cmd -WorkDir (Join-Path $fx.Dir "work") 6>&1) } finally { $script:SubstAfterRead = $null; $script:SubstRemove = $null }
                $defs = @([RdcuJob]::QueryDrive($pushLetter + ":"))
                Report "a retry finds the owned definition under a pushed one, removes it and leaves the pushed one" ($ctl.Calls -eq 2 -and $defs.Count -eq 1 -and $defs[0] -ieq $pushTo -and -not $script:StepsSubstLeft)
            } finally { $script:SubstAfterRead = $null; $script:SubstRemove = $null; Remove-SubstFixture $fx }
        }

    }

    # The real build's plan.
    $build = Join-Path $scripts "build.ps1"
    $plan = @(& $ps -NoProfile -ExecutionPolicy Bypass -File $build -ShowPlan)
    $rows = @(ConvertFrom-BuildPlan $plan)
    Report "every step of the plan has a number, a kind and a name" ($rows.Count -eq $plan.Count -and $rows.Count -gt 25 -and (@($rows | ForEach-Object { $_.N }) -join ",") -eq ((1..$rows.Count) -join ","))
    Report "the self-tests of the checks come first" ($rows[0].Name -eq "self-tests of the checks")
    $builds = @($rows | Where-Object { $_.Name -like "build *" -or $_.Name -like "RDCUQUAL*" })
    Report "every folder's build is parallel" ($builds.Count -ge 8 -and @($builds | Where-Object { $_.Kind -ne "P" }).Count -eq 0)
    $pk = @($rows | Where-Object { $_.Name -like "packages and base downloads*" })
    Report "the packages are serial, and wait for every step before them" ($pk.Count -eq 1 -and $pk[0].Kind -eq "S" -and $pk[0].Deps -eq ((1..($pk[0].N - 1)) -join ","))
    $after = @($rows | Where-Object { $_.N -gt $pk[0].N })
    Report "the checks of what was built wait for the packages alone" ($after.Count -ge 5 -and @($after | Where-Object { $_.Kind -ne "P" -or $_.Deps -ne "$($pk[0].N)" }).Count -eq 0)
    $names = @($rows | ForEach-Object { $_.Name })
    Report "the maker, import, names, native NDIS, path and key checks follow the packages" ((@($after | ForEach-Object { $_.Name }) -join "|") -eq "maker check over the download|import check, flavour release|import check, flavour qemu|names check|native NDIS check|path check|key check")
    Report "no step is named twice" (@($names | Select-Object -Unique).Count -eq $names.Count)
    # A folder the plan does not know stays serial, whatever its name begins with.
    $dir = New-Case "unknown"
    $fs = Join-Path $dir "scripts"
    New-Item -ItemType Directory -Path $fs | Out-Null
    foreach ($f in @("build.ps1", "common.psm1", "driverver.ps1", "stepsched.ps1")) { Copy-Item -LiteralPath (Join-Path $scripts $f) -Destination $fs }
    $text = [System.IO.File]::ReadAllText((Join-Path $fs "build.ps1"))
    $anchor = '    @{ Folder = "src/vxd";'
    Report "the build's table of folders can be patched for the case" ($text.Contains($anchor))
    $text = $text.Replace($anchor, '    @{ Folder = "src/zzz"; Toolchain = "none" },' + "`r`n" + $anchor)
    [System.IO.File]::WriteAllText((Join-Path $fs "build.ps1"), $text, (New-Object System.Text.ASCIIEncoding))
    foreach ($d2 in @("src\zzz", "src\vxd")) { New-Item -ItemType Directory -Path (Join-Path $dir $d2) -Force | Out-Null }
    [System.IO.File]::WriteAllText((Join-Path $dir "src\zzz\a.c"), "int a;`r`n")
    [System.IO.File]::WriteAllText((Join-Path $dir "src\vxd\a.c"), "int a;`r`n")
    $up = @(& $ps -NoProfile -ExecutionPolicy Bypass -File (Join-Path $fs "build.ps1") -Root $dir -ShowPlan -Jobs 2 -ReleaseScope 98-up)
    $zrow = @($up | Where-Object { $_ -like "* build src/zzz*" })
    $vrow = @($up | Where-Object { $_ -like "* build src/vxd*" })
    Report "an unknown folder with source is a serial step and a known one is parallel" ($zrow.Count -eq 1 -and $zrow[0] -match "^\d+ S " -and $vrow.Count -eq 1 -and $vrow[0] -match "^\d+ P ")

    # A step of a build on several processes takes the checkouts the barrier published.
    $dir = New-Case "pins"
    $fs = Join-Path $dir "scripts"
    New-Item -ItemType Directory -Path $fs | Out-Null
    foreach ($f in @("build.ps1", "common.psm1", "driverver.ps1", "stepsched.ps1")) { Copy-Item -LiteralPath (Join-Path $scripts $f) -Destination $fs }
    [System.IO.File]::WriteAllText((Join-Path $fs "build-wdm.ps1"), "param([string]`$Root, [string]`$CoreDir)`r`nWrite-Host ('stand-in core ' + `$CoreDir)`r`nWrite-Host ('x' + [char]13 + [char]10 + 'y')`r`n[Console]::Error.WriteLine('native error line')`r`nexit 0`r`n", (New-Object System.Text.ASCIIEncoding))
    New-Item -ItemType Directory -Path (Join-Path $dir "src\wdm") -Force | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $dir "src\wdm\a.c"), "int a;`r`n")
    $pp = @(& $ps -NoProfile -ExecutionPolicy Bypass -File (Join-Path $fs "build.ps1") -Root $dir -ShowPlan -Jobs 2 -SkipSelfTests -ReleaseScope 98-up)
    $pinRows = @(ConvertFrom-BuildPlan $pp)
    $bn = @($pinRows | Where-Object { $_.Name -like "the pinned checkouts,*" })
    $wn = @($pinRows | Where-Object { $_.Name -like "build src/wdm: *" })
    $tn = @($pinRows | Where-Object { $_.Name -eq "text check" })
    Report "the fixture's plan has the barrier, the src/wdm build and the text check" ($bn.Count -eq 1 -and $wn.Count -eq 1 -and $tn.Count -eq 1)
    if ($bn.Count -eq 1 -and $wn.Count -eq 1 -and $tn.Count -eq 1) {
        $bnum = $bn[0].N
        $wnum = $wn[0].N
        $tnum = $tn[0].N
        $pins = Join-Path $dir "pins.txt"
        $stepArgs = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Join-Path $fs "build.ps1"), "-Root", $dir, "-ReleaseScope", "98-up", "-SkipSelfTests", "-Jobs", "2", "-StepDate", "20260101", "-PinsFile", $pins)
        $o = @(& $ps @stepArgs -RunStep $bnum -StepLog (Join-Path $dir "b.log") 2>&1)
        Report "the barrier publishes the checkouts" ($LASTEXITCODE -eq 0 -and (Test-Path -LiteralPath $pins))
        $o = @(& $ps @stepArgs -RunStep $wnum -StepLog (Join-Path $dir "w.log") 2>&1)
        $wl = [System.IO.File]::ReadAllText((Join-Path $dir "w.log"))
        Report "a builder takes the checkout the barrier published, and does not stop for want of one" ($LASTEXITCODE -eq 0 -and $wl -match "stand-in core " -and $wl -notmatch "was not made")
        Report "a native program's standard error is the step's output, and a line break inside one object does not leave a carriage return" ($wl -match "native error line" -and $wl -match "x\ny" -and $wl -notmatch "\r")
        $wlLines = @($wl -split "\r?\n")
        Report "the step's log ends with the program's lines exactly, the native one as its message alone with no diagnostics, and no error file" ((@($wlLines | Select-Object -Last 4) -join "|") -eq "x|y|native error line|" -and $wl -notmatch "NativeCommandError|CategoryInfo|FullyQualifiedErrorId|At line|powershell\.exe :" -and -not (Test-Path -LiteralPath (Join-Path $dir "w.log.err")))
        # An error of PowerShell's own in a step ends the step, as in a run one step after another.
        $fs2 = Join-Path $dir "scripts2"
        New-Item -ItemType Directory -Path $fs2 | Out-Null
        foreach ($f in @("build.ps1", "common.psm1", "driverver.ps1", "stepsched.ps1")) { Copy-Item -LiteralPath (Join-Path $fs $f) -Destination $fs2 }
        $bt = [System.IO.File]::ReadAllText((Join-Path $fs2 "build.ps1"))
        $anchor = 'Invoke-Step "text check" (Join-Path $PSScriptRoot "check-text.ps1") @("-Root", $Root)'
        Report "the build's parallel text check step can be patched for the case" ($bt.Contains($anchor) -and $tn[0].Kind -eq "P")
        [System.IO.File]::WriteAllText((Join-Path $fs2 "build.ps1"), $bt.Replace($anchor, 'Write-Error "boom"; Write-Host "after boom"'), (New-Object System.Text.ASCIIEncoding))
        $stepArgs2 = @($stepArgs); $stepArgs2[4] = Join-Path $fs2 "build.ps1"
        $o = @(& $ps @stepArgs2 -RunStep $tnum -StepLog (Join-Path $dir "e.log") 2>&1)
        $el = [System.IO.File]::ReadAllText((Join-Path $dir "e.log"))
        Report "a PowerShell error in a step that nothing handles ends the step with exit 1 and a marked error, and nothing after it runs" ($LASTEXITCODE -eq 1 -and (Test-Path -LiteralPath (Join-Path $dir "e.log.err")) -and $el -notmatch "after boom")
        $ec = Test-ErrorFile (Join-Path $dir "e.log.err") (Join-Path $fs2 "build.ps1")
        Report "the error file of an error the step does not catch is exactly the error as PowerShell renders it, and nothing of a native program" $ec.Same
        if (-not $ec.Same) { Write-Host "  error file: [$($ec.Got)]"; Write-Host "  wanted:     [$($ec.Want)]" }
        # The same with a work folder whose name is long: the error file does not depend on the width of the console.
        # Padded just enough for the script's absolute path to be 121 characters (longer than a line of 120).
        $padL = [Math]::Max(1, 121 - (Join-Path (Join-Path (Join-Path $base "long-") "scripts") "build.ps1").Length)
        $dirL = New-Case ("long-" + ("x" * $padL))
        $fsL = Join-Path $dirL "scripts"
        New-Item -ItemType Directory -Path $fsL | Out-Null
        foreach ($f in @("build.ps1", "common.psm1", "driverver.ps1", "stepsched.ps1")) { Copy-Item -LiteralPath (Join-Path $fs $f) -Destination $fsL }
        $btL = [System.IO.File]::ReadAllText((Join-Path $fsL "build.ps1"))
        # The copied script renders at the width of a console line unless a step asks for more, whatever the host is.
        $btL = $btL.Replace('Set-StrictMode -Version 2.0', 'Set-StrictMode -Version 2.0' + "`r`n" + '$PSDefaultParameterValues[''Out-String:Width''] = 120')
        Report "the long-path fixture's script was patched to render at 120 and to fail in the text check" ($btL.Contains("Out-String:Width") -and $btL.Contains($anchor))
        [System.IO.File]::WriteAllText((Join-Path $fsL "build.ps1"), $btL.Replace($anchor, 'Write-Error "boom"; Write-Host "after boom"'), (New-Object System.Text.ASCIIEncoding))
        $longArgs = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Join-Path $fsL "build.ps1"), "-Root", $dirL, "-ReleaseScope", "98-up", "-SkipSelfTests", "-Jobs", "2")
        $longPlan = @(& $ps @longArgs -ShowPlan)
        $textLong = @(ConvertFrom-BuildPlan $longPlan | Where-Object { $_.Name -eq "text check" })
        $o = @(& $ps @longArgs -StepDate 20260101 -PinsFile (Join-Path $dirL "pins.txt") -RunStep $textLong[0].N -StepLog (Join-Path $dirL "e.log") 2>&1)
        $exitL = $LASTEXITCODE
        $ecL = Test-ErrorFile (Join-Path $dirL "e.log.err") (Join-Path $fsL "build.ps1")
        Report "the long-path fixture's script path is longer than a console line" ((Join-Path $fsL "build.ps1").Length -ge 121)
        $logL = if (Test-Path -LiteralPath (Join-Path $dirL "e.log")) { [System.IO.File]::ReadAllText((Join-Path $dirL "e.log")) } else { "" }
        Report "the error file is the same error when the path of the script is longer than a console line, and the step ended with exit 1 before what follows the error" ($exitL -eq 1 -and $ecL.Same -and $logL -notmatch "after boom")
        if (-not $ecL.Same) { Write-Host "  error file: [$($ecL.Got)]"; Write-Host "  wanted:     [$($ecL.Want)]" }
        $stepArgs[$stepArgs.Count - 1] = Join-Path $dir "pins2.txt"
        [System.IO.File]::WriteAllText((Join-Path $dir "src\wdm\core.commit"), ("a" * 40) + "`r`n")
        $o = @(& $ps @stepArgs -RunStep $bnum -StepLog (Join-Path $dir "b2.log") 2>&1)
        Report "a pin that names no commit of the checkout fails the barrier and publishes nothing" ($LASTEXITCODE -eq 1 -and -not (Test-Path -LiteralPath (Join-Path $dir "pins2.txt")))
    }

    # RDCU_PYTHON in a step's process: a path (a separator or a drive in it) is made whole against where the
    # build was started, in every form Windows has (root-relative, drive-relative, folder-relative); a bare
    # name is left to the search path; a whole path is left as it is. These run builds of two workers.
    if ($Workers -lt 2) {
        Report "the RDCU_PYTHON cases are left out: fewer than two workers allowed" $true
    } else {
    $dir = New-Case "pypath"
    $fs = Join-Path $dir "scripts"
    New-Item -ItemType Directory -Path $fs | Out-Null
    foreach ($f in @("build.ps1", "common.psm1", "driverver.ps1", "stepsched.ps1")) { Copy-Item -LiteralPath (Join-Path $scripts $f) -Destination $fs }
    $bt = [System.IO.File]::ReadAllText((Join-Path $fs "build.ps1"))
    $anchor = 'Invoke-Step "text check" (Join-Path $PSScriptRoot "check-text.ps1") @("-Root", $Root)'
    Report "the build's text check step can be patched to show RDCU_PYTHON" ($bt.Contains($anchor))
    [System.IO.File]::WriteAllText((Join-Path $fs "build.ps1"), $bt.Replace($anchor, 'Write-Host ("PY=" + $env:RDCU_PYTHON)'), (New-Object System.Text.ASCIIEncoding))
    Add-MmioFixture $dir
    $dirFull = (Resolve-Path -LiteralPath $dir).ProviderPath
    $drive = $dirFull.Substring(0, 2)
    $driveRoot = $drive + "\"
    $forms = @(
        @{ In = "\tools\py\python.exe"; Out = ($driveRoot + "tools\py\python.exe") },
        @{ In = "/tools/py/python.exe"; Out = ($driveRoot + "tools\py\python.exe") },
        @{ In = ($drive + "python.exe"); Out = (Join-Path $dirFull "python.exe") },
        @{ In = ($drive + "py\python.exe"); Out = (Join-Path $dirFull "py\python.exe") },
        @{ In = "tools\py\python.exe"; Out = (Join-Path $dirFull "tools\py\python.exe") },
        @{ In = ($dirFull + "\python.exe"); Out = ($dirFull + "\python.exe") },
        @{ In = "python"; Out = "python" }
    )
    $savedPy = [Environment]::GetEnvironmentVariable("RDCU_PYTHON")
    Push-Location -LiteralPath $dirFull
    try {
        foreach ($form in $forms) {
            [Environment]::SetEnvironmentVariable("RDCU_PYTHON", $form.In)
            $o = @(& $ps -NoProfile -ExecutionPolicy Bypass -File (Join-Path $fs "build.ps1") -Root $dirFull -SourceChecksOnly -Jobs 2 -SkipSelfTests -ReleaseScope 98-up 2>&1)
            $got = @($o | Where-Object { "$_" -like "PY=*" })
            Report ("RDCU_PYTHON '" + $form.In + "' reaches the step's process as '" + $form.Out + "'") ($got.Count -eq 1 -and "$($got[0])" -eq ("PY=" + $form.Out))
        }
    } finally {
        Pop-Location
        [Environment]::SetEnvironmentVariable("RDCU_PYTHON", $savedPy)
    }

    # A drive-relative name on a second drive, where the shell remembers a folder for that drive: a build one
    # step after another finds the program there, and so does one with steps on several processes.
    $sd = New-Case "pydrive"
    $sl = @(Get-FreeDriveLetters 1)
    if ($sl.Count -lt 1) { Report "the second-drive case is left out: a free drive letter is needed" $true }
    if ($sl.Count -eq 1) {
        $sub = Join-Path $sd "sub"
        New-Item -ItemType Directory -Path (Join-Path $sd "scripts") | Out-Null
        New-Item -ItemType Directory -Path $sub | Out-Null
        $sdFull = (Resolve-Path -LiteralPath $sd).ProviderPath
        $sub = Join-Path $sdFull "sub"
        # The core checkout the directory argument names holds src\include, at the drive's root and in the folder below it.
        foreach ($coreLike in @($sdFull, $sub)) { New-Item -ItemType Directory -Path (Join-Path $coreLike "src\include") -Force | Out-Null }
        Copy-Item -Path (Join-Path $scripts "*") -Destination (Join-Path $sdFull "scripts") -Recurse -Force
        Add-MmioFixture $sdFull
        $bt = [System.IO.File]::ReadAllText((Join-Path $sdFull "scripts\build.ps1"))
        $dated = '$dated = @{ RDCU_DRIVERVER_DATE = $buildDate }'
        Report "the build can be patched to remember a folder on a second drive" ($bt.Contains($dated) -and $bt.Contains($anchor))
        $bt = $bt.Replace($dated, ("if (`$RunStep -eq 0) { Set-Location -LiteralPath '" + $sl[0] + ":\sub'; Set-Location -LiteralPath '" + $sdFull + "' }; " + $dated))
        # Stop at the probe. Its Python path is a fixture, so later checks cannot run it.
        $bt = $bt.Replace($anchor, 'if ($RunStep -eq 0) { Write-Host ("PY=" + $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($env:RDCU_PYTHON)); Write-Host ("CORE=" + $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($CoreDir)) } else { Write-Host ("PY=" + $env:RDCU_PYTHON); Write-Host ("CORE=" + $CoreDir) }; $script:StepRc = 1')
        [System.IO.File]::WriteAllText((Join-Path $sdFull "scripts\build.ps1"), $bt, (New-Object System.Text.ASCIIEncoding))
        & $substExe ($sl[0] + ":") $sdFull | Out-Null
        Push-Location -LiteralPath $sdFull
        try {
            [Environment]::SetEnvironmentVariable("RDCU_PYTHON", ($sl[0] + ":python.exe"))
            $pys = @{}
            foreach ($j in @(1, 2)) {
                $o = @(& $ps -NoProfile -ExecutionPolicy Bypass -File (Join-Path $sdFull "scripts\build.ps1") -Root $sdFull -CoreDir ($sl[0] + ":") -SourceChecksOnly -Jobs $j -SkipSelfTests -ReleaseScope 98-up 2>&1)
                $got = @($o | Where-Object { "$_" -like "PY=*" -or "$_" -like "CORE=*" })
                $pys[$j] = if ($got.Count -eq 2) { ($got | ForEach-Object { "$_" }) -join " " } else { "(none)" }
                if ($got.Count -ne 2) { Write-Host ("  build output: " + (($o | Select-Object -First 8 | ForEach-Object { "$_" }) -join " | ")) }
            }
            $want = "PY=" + $sl[0] + ":\sub\python.exe CORE=" + $sl[0] + ":\sub"
            Report "a drive-relative RDCU_PYTHON and a bare-drive directory argument on a second drive are the same with steps on one process and on several (the step process is given the whole path)" ($pys[1] -eq $want -and $pys[2] -eq $want)
            if ($pys[1] -ne $want -or $pys[2] -ne $want) { Write-Host ("  serial: " + $pys[1] + "; parallel: " + $pys[2] + "; wanted " + $want) }
        } finally {
            Pop-Location
            [Environment]::SetEnvironmentVariable("RDCU_PYTHON", $savedPy)
            Remove-ByTarget $sl[0] $sdFull
        }
    }
    }

    # The converter's W9X build compiles copies of installer files in a folder of its own: every header
    # those files include by name must be among the copies (a build one step after another needs it as much).
    # The inventory is the list of files copied by name and the files copied one by one under di (the explicit
    # copy of the device-install header is part of it); every quoted include of every staged file is held to it.
    $bcText = [System.IO.File]::ReadAllText((Join-Path $scripts "build-bootconv.ps1"))
    $listMatch = [regex]::Match($bcText, 'foreach \(\$name in @\(([^)]*rdcu_inst_core\.c[^)]*)\)\)')
    $copied = @()
    if ($listMatch.Success) { $copied = @([regex]::Matches($listMatch.Groups[1].Value, '"([^"]+)"') | ForEach-Object { $_.Groups[1].Value }) }
    $diCopied = @([regex]::Matches($bcText, 'Copy-Item -LiteralPath \(Join-Path \$Root "src\\installer\\(di\\[^"\\]+)"\) -Destination \(Join-Path \$installer "di"\)') | ForEach-Object { $_.Groups[1].Value.Replace("\", "/") })
    $inventory = @($copied) + @($diCopied)
    Report "the converter's staged-file inventory holds the installer files copied by name and the explicit device-install header" ($copied.Count -ge 8 -and $diCopied.Count -eq 1 -and $diCopied[0] -eq "di/rdcu_di_core.h")
    $instDir = Join-Path $scripts "..\src\installer"
    $missing = @()
    foreach ($c in $inventory) {
        $cp = Join-Path $instDir $c
        if (-not (Test-Path -LiteralPath $cp)) { $missing += "$c (no such file)"; continue }
        foreach ($m in [regex]::Matches([System.IO.File]::ReadAllText($cp), '(?m)^\s*#\s*include\s+"([^"]+)"')) {
            $h = $m.Groups[1].Value.Replace("\", "/")
            # A quoted include is found beside the file that names it.
            $rel = if ($c -like "*/*") { (Split-Path -Parent $c).Replace("\", "/") + "/" + $h } else { $h }
            if ($inventory -notcontains $h -and $inventory -notcontains $rel) { $missing += "$h (included by $c)" }
        }
    }
    Report "every header the converter's copies of installer files include by name is copied with them, the device-install header's own includes too" ($missing.Count -eq 0)
    if ($missing.Count -ne 0) { Write-Host ("  missing: " + ($missing -join "; ")) }
    # Without the explicit copy of the device-install header the check names it.
    $trimInv = @($copied)
    $lost = @()
    foreach ($m in [regex]::Matches([System.IO.File]::ReadAllText((Join-Path $instDir "rdcu_inst_core.h")), '(?m)^\s*#\s*include\s+"([^"]+)"')) {
        if ($trimInv -notcontains $m.Groups[1].Value) { $lost += $m.Groups[1].Value }
    }
    Report "the inventory without the explicit device-install copy is short of that header" ($lost -contains "di/rdcu_di_core.h")

    $plan1 = @(& $ps -NoProfile -ExecutionPolicy Bypass -File $build -ShowPlan -Jobs 1)
    Report "-Jobs 1 has no barrier step, and the default has one" ($plan1.Count -eq $plan.Count - 1 -and @($plan | Where-Object { $_ -like "*the pinned checkouts*" }).Count -eq 1 -and @($plan1 | Where-Object { $_ -like "*the pinned checkouts*" }).Count -eq 0)
    $barrier = @($rows | Where-Object { $_.Name -like "the pinned checkouts*" })[0]
    $first = @($rows | Where-Object { $_.Name -like "build src/vxd*" })[0]
    $beforeBarrier = @($rows | Where-Object { $_.N -lt $barrier.N -and $_.Name -ne "self-tests of the checks" })
    $expectedDeps = ($beforeBarrier | ForEach-Object { $_.N }) -join ","
    Report "the builders wait for the barrier, and the barrier waits for the source checks and the core's tests but not the self-tests" ($barrier.Kind -eq "S" -and $first.Deps -eq "$($barrier.N)" -and $barrier.Deps -eq $expectedDeps)
    $unknown = @($rows | Where-Object { $_.Kind -eq "S" } | ForEach-Object { $_.Name })
    Report "the serial steps are the barrier, the packages and none else" ($unknown.Count -eq 2)
    . (Join-Path $scripts "altpar.ps1")
    Report "the altered copies' default workers: half the processors, at least 1, at most 8" ((Get-AlterJobs 0 1) -eq 1 -and (Get-AlterJobs 0 2) -eq 1 -and (Get-AlterJobs 0 8) -eq 4 -and (Get-AlterJobs 0 16) -eq 8 -and (Get-AlterJobs 0 32) -eq 8 -and (Get-AlterJobs 0 128) -eq 8 -and (Get-AlterJobs 3 32) -eq 3)
    $null = @(& $ps -NoProfile -ExecutionPolicy Bypass -File $build -Jobs -1 -ShowPlan)
    Report "-Jobs below 0 is refused" ($LASTEXITCODE -eq 2)
    $planRc = @(& $ps -NoProfile -ExecutionPolicy Bypass -File $build -ShowPlan -SkipSelfTests -ReleaseScope 98-up)
    Report "the 98-up plan has no bootconv step and no self-tests" (@($planRc | Where-Object { $_ -like "*bootconv*" -or $_ -like "*self-tests*" }).Count -eq 0 -and $planRc.Count -gt 15)
    $planSrc = @(& $ps -NoProfile -ExecutionPolicy Bypass -File $build -ShowPlan -SourceChecksOnly)
    Report "the source checks' plan includes the md2txt check" (@($planSrc | Where-Object { $_ -like "*md2txt check" }).Count -eq 1)
    Report "the source checks' plan holds no build" ($planSrc.Count -ge 10 -and @($planSrc | Where-Object { $_ -like "* build *" -or $_ -like "*packages*" -or $_ -like "*import check*" }).Count -eq 0)
} finally {
    Remove-Item -LiteralPath $base -Recurse -Force -ErrorAction SilentlyContinue
}
Write-Host ("test-stepsched: {0} cases, {1} failed" -f $script:cases, $script:failed)
if ($script:failed -ne 0) { exit 1 }
exit 0
