# stepsched.ps1 - the scheduler behind build.ps1 -Jobs N: runs the steps of the
# build that do not depend on one another as processes of their own, at most N
# at once, and writes each step's output to the build's log whole, in the order
# of the steps, as a run one step after another writes it (docs\build-and-test.md,
# "Steps on several processes"). Dot-sourced by build.ps1 (when -Jobs is not 1
# and the build runs, or for -ShowPlan) and by tests\test-stepsched.ps1.
#
# Each step is one of two kinds, given by the build's plan:
#   S  serial: it starts when every step before it has ended, and every step
#      after it starts when it has ended.
#   P  parallel: it starts when the last S step before it has ended, whatever
#      the other P steps do.
#
# Invoke-StepsParallel takes the steps' names, their prerequisites
# (Get-StepDeps) and a script block that gives, for step n, the program,
# arguments, environment changes and working folder to start. Each program is
# created suspended, put in a job object this function owns (which ends its
# processes when its last handle closes), and then let run, so no program or
# child of it ever runs outside the job; if the job cannot be had nothing is
# started and the build stops. The program's standard output and error go to one
# file, so a step's lines come in the order it wrote them, and its standard input
# is NUL. The function writes each file to the host when the step and every step
# before it have ended, and returns the number of the first step, in the order of
# the steps, that did not end with exit code 0, or 0; that step's exit code is in
# $script:StepsFailedCode. Nothing after that step is written, and on a failure,
# on Ctrl+C and on any other way out the job is terminated and waited for before
# the scratch folder is removed.
#
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

Set-StrictMode -Version 2.0

$script:StepsFailedCode = 0
$script:StepsUncaught = 0
$script:StepsSubstLeft = $false
$script:SubstAfterRead = $null     # test hooks: a block run after the last read of a mapping, and one that removes it
$script:SubstRemove = $null

function Get-StepDeps {
    # For each step (kinds "S" or "P", in order) the numbers of the steps that
    # must have ended before it starts: an S step waits for every step before
    # it; a P step for the last S step before it.
    param([string[]]$Kinds, [hashtable]$Exclude = @{})
    $deps = New-Object System.Collections.Generic.List[object]
    $lastS = 0
    for ($i = 1; $i -le $Kinds.Count; $i++) {
        if ($Kinds[$i - 1] -eq "S") {
            $all = @()
            if ($i -gt 1) { $all = @(1..($i - 1)) }
            if ($Exclude.ContainsKey($i)) { $all = @($all | Where-Object { $Exclude[$i] -notcontains $_ }) }
            $deps.Add([int[]]$all)
            $lastS = $i
        } else {
            if ($lastS -gt 0) { $deps.Add([int[]]@($lastS)) } else { $deps.Add([int[]]@()) }
        }
    }
    return , $deps.ToArray()
}

function Initialize-RdcuJob {
    if ("RdcuJob" -as [type]) { return }
    Add-Type -TypeDefinition @"
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
public static class RdcuJob {
    [StructLayout(LayoutKind.Sequential)]
    struct BASIC {
        public long PerProcessUserTimeLimit; public long PerJobUserTimeLimit; public uint LimitFlags;
        public UIntPtr MinimumWorkingSetSize; public UIntPtr MaximumWorkingSetSize; public uint ActiveProcessLimit;
        public UIntPtr Affinity; public uint PriorityClass; public uint SchedulingClass;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct IOC { public ulong a, b, c, d, e, f; }
    [StructLayout(LayoutKind.Sequential)]
    struct EXT {
        public BASIC Basic; public IOC Io; public UIntPtr ProcessMemoryLimit; public UIntPtr JobMemoryLimit;
        public UIntPtr PeakProcessMemoryUsed; public UIntPtr PeakJobMemoryUsed;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct ACCT {
        public long TotalUserTime, TotalKernelTime, ThisPeriodUser, ThisPeriodKernel;
        public uint PageFaults, TotalProcesses, ActiveProcesses, TerminatedProcesses;
    }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct STARTUPINFO {
        public int cb; public string lpReserved; public string lpDesktop; public string lpTitle;
        public int dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
        public short wShowWindow, cbReserved2; public IntPtr lpReserved2, hStdInput, hStdOutput, hStdError;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct PROCESS_INFORMATION { public IntPtr hProcess, hThread; public int dwProcessId, dwThreadId; }
    [StructLayout(LayoutKind.Sequential)]
    struct SECURITY_ATTRIBUTES { public int nLength; public IntPtr lpSecurityDescriptor; public int bInheritHandle; }

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern IntPtr CreateJobObject(IntPtr attributes, string name);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool DefineDosDeviceW(uint flags, string name, string target);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern uint QueryDosDeviceW(string name, char[] buffer, uint max);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool SetInformationJobObject(IntPtr job, int infoClass, IntPtr info, uint length);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool QueryInformationJobObject(IntPtr job, int infoClass, out ACCT info, uint length, IntPtr returned);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool TerminateJobObject(IntPtr job, uint code);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool TerminateProcess(IntPtr process, uint code);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern uint ResumeThread(IntPtr thread);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern uint WaitForSingleObject(IntPtr handle, uint ms);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool GetExitCodeProcess(IntPtr process, out uint code);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool CloseHandle(IntPtr handle);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern IntPtr CreateFileW(string name, uint access, uint share, ref SECURITY_ATTRIBUTES sa, uint disposition, uint flags, IntPtr template);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool CreateProcessW(string app, System.Text.StringBuilder cmd, IntPtr pa, IntPtr ta, bool inherit, uint flags, byte[] env, string cwd, ref STARTUPINFO si, out PROCESS_INFORMATION pi);

    // Removes the drive mapping "L:" only while it is aimed at target (DDD_REMOVE_DEFINITION | DDD_EXACT_MATCH_ON_REMOVE).
    public static bool RemoveDrive(string drive, string target) {
        return DefineDosDeviceW(0x1 | 0x2 | 0x4, drive, "\\??\\" + target);
    }
    // Puts another definition on the drive, above the others (raw NT target).
    public static bool AddDrive(string drive, string ntTarget) {
        return DefineDosDeviceW(0x1, drive, ntTarget);
    }
    // Every definition of the drive "L:", the one in effect first; none when it has none.
    public static string[] QueryDrive(string drive) {
        char[] buffer = new char[8192];
        uint n = QueryDosDeviceW(drive, buffer, (uint)buffer.Length);
        if (n == 0) {
            int e = Marshal.GetLastWin32Error();
            if (e == 2) return new string[0];
            throw new Win32Exception(e, "QueryDosDevice " + drive);
        }
        return new string(buffer, 0, (int)n).Split(new char[] { (char)0 }, StringSplitOptions.RemoveEmptyEntries);
    }
    // A job that ends every process in it when its last handle closes.
    public static IntPtr Create() {
        IntPtr job = CreateJobObject(IntPtr.Zero, null);
        if (job == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error(), "CreateJobObject");
        EXT info = new EXT();
        info.Basic.LimitFlags = 0x2000;
        int size = Marshal.SizeOf(typeof(EXT));
        IntPtr mem = Marshal.AllocHGlobal(size);
        try {
            Marshal.StructureToPtr(info, mem, false);
            if (!SetInformationJobObject(job, 9, mem, (uint)size)) {
                int e = Marshal.GetLastWin32Error(); CloseHandle(job);
                throw new Win32Exception(e, "SetInformationJobObject");
            }
        } finally { Marshal.FreeHGlobal(mem); }
        return job;
    }
    // Creates the program suspended, puts it in the job, then lets it run: it
    // never runs, nor does a child of it, outside the job. Standard input is
    // NUL; standard output and error are the file logFile. env is the whole
    // environment as NAME=value strings. Returns the process handle.
    public static IntPtr Start(IntPtr job, string exe, string commandLine, string cwd, string[] env, string logFile) {
        SECURITY_ATTRIBUTES sa = new SECURITY_ATTRIBUTES();
        sa.nLength = Marshal.SizeOf(typeof(SECURITY_ATTRIBUTES)); sa.bInheritHandle = 1;
        IntPtr nul = CreateFileW("NUL", 0x80000000, 3, ref sa, 3, 0x80, IntPtr.Zero);
        if (nul == new IntPtr(-1)) throw new Win32Exception(Marshal.GetLastWin32Error(), "open NUL");
        IntPtr outH = CreateFileW(logFile, 0x40000000, 3, ref sa, 2, 0x80, IntPtr.Zero);
        if (outH == new IntPtr(-1)) { int e = Marshal.GetLastWin32Error(); CloseHandle(nul); throw new Win32Exception(e, "create " + logFile); }
        PROCESS_INFORMATION pi = new PROCESS_INFORMATION();
        try {
            STARTUPINFO si = new STARTUPINFO();
            si.cb = Marshal.SizeOf(typeof(STARTUPINFO));
            si.dwFlags = 0x100;
            si.hStdInput = nul; si.hStdOutput = outH; si.hStdError = outH;
            byte[] block = null;
            if (env != null) {
                string joined = String.Join("\0", env) + "\0\0";
                block = System.Text.Encoding.Unicode.GetBytes(joined);
            }
            System.Text.StringBuilder mutable = new System.Text.StringBuilder(commandLine, Math.Max(commandLine.Length + 1, 32768));
            if (!CreateProcessW(exe, mutable, IntPtr.Zero, IntPtr.Zero, true, 0x4 | 0x400, block, cwd, ref si, out pi))
                throw new Win32Exception(Marshal.GetLastWin32Error(), "CreateProcess " + exe);
            if (!AssignProcessToJobObject(job, pi.hProcess)) {
                int e = Marshal.GetLastWin32Error();
                TerminateProcess(pi.hProcess, 1); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
                throw new Win32Exception(e, "AssignProcessToJobObject (the build cannot contain its steps)");
            }
            if (ResumeThread(pi.hThread) == 0xFFFFFFFF) {
                int e = Marshal.GetLastWin32Error();
                TerminateProcess(pi.hProcess, 1); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
                throw new Win32Exception(e, "ResumeThread");
            }
            CloseHandle(pi.hThread);
            return pi.hProcess;
        } finally { CloseHandle(nul); CloseHandle(outH); }
    }
    public static bool Exited(IntPtr process) { return WaitForSingleObject(process, 0) == 0; }
    public static int ExitCode(IntPtr process) { uint c; if (!GetExitCodeProcess(process, out c)) return -1; return unchecked((int)c); }
    public static bool Terminate(IntPtr job) { return TerminateJobObject(job, 1); }
    public static int Active(IntPtr job) {
        ACCT a; if (!QueryInformationJobObject(job, 1, out a, (uint)Marshal.SizeOf(typeof(ACCT)), IntPtr.Zero)) return -1;
        return (int)a.ActiveProcesses;
    }
}
"@
}

function ConvertTo-WinArgument {
    # One argument of a command line, quoted as the C runtime reads it back.
    param([string]$Text)
    if ($Text -ne "" -and $Text -notmatch '[\s"]') { return $Text }
    $q = New-Object System.Text.StringBuilder
    [void]$q.Append('"')
    $slashes = 0
    foreach ($c in $Text.ToCharArray()) {
        if ($c -eq '\') { $slashes++; continue }
        if ($c -eq '"') { [void]$q.Append('\', 2 * $slashes + 1); [void]$q.Append('"') }
        else { [void]$q.Append('\', $slashes); [void]$q.Append($c) }
        $slashes = 0
    }
    [void]$q.Append('\', 2 * $slashes)
    [void]$q.Append('"')
    return $q.ToString()
}

function Get-StepEnvironment {
    # The caller's environment with the given names set or (a null value) removed,
    # as NAME=value strings in the order Windows asks for.
    param([hashtable]$Set)
    $vars = @{}
    foreach ($e in [System.Environment]::GetEnvironmentVariables().GetEnumerator()) { $vars["$($e.Key)"] = "$($e.Value)" }
    if ($Set) {
        foreach ($k in @($Set.Keys)) {
            foreach ($existing in @($vars.Keys)) { if ($existing -ieq $k) { $vars.Remove($existing) } }
            if ($null -ne $Set[$k]) { $vars[$k] = "$($Set[$k])" }
        }
    }
    $keys = @($vars.Keys | Sort-Object { $_.ToUpperInvariant() })
    return [string[]]@($keys | ForEach-Object { "$_=$($vars[$_])" })
}

function Get-SubstMappings {
    # The drive mappings of the system now (subst.exe with no arguments): drive letter -> target folder.
    $map = @{}
    $subst = Join-Path ([System.Environment]::SystemDirectory) "subst.exe"
    $lines = @(& $subst 2>$null)
    # A listing that failed is not an empty one: nothing is known then.
    if ($LASTEXITCODE -ne 0) { throw "the list of drive mappings could not be read (subst.exe exit $LASTEXITCODE)" }
    foreach ($line in $lines) {
        if ("$line" -match '^([A-Za-z]):\\: => (.+)$') { $map[$Matches[1].ToUpperInvariant()] = $Matches[2].Trim() }
    }
    return $map
}

function Remove-StepSubst {
    # A step names the folders (Subst) that a drive mapping its programs make is aimed at. When the step's
    # programs have all ended (a program killed with its job cannot undo its own mapping) the mappings that
    # were not there when the step started and are aimed under one of those folders are the step's: each is
    # recorded (letter and exact target) once, then removed by letter and target together (DefineDosDevice with
    # an exact match, so a letter given to another target since is never touched) and checked gone, which means
    # the exact target is in no definition of the letter (QueryDosDevice; a definition pushed over it does not
    # hide it). A mapping that was there before, or aimed elsewhere, is not this build's and is left.
    # The record is made once, from the list subst.exe gives when the step's programs have ended; removal and the
    # check that it is gone work from the record and QueryDosDevice. What is recorded stays, and is worked on again by the cleanup after the run, until it is verified gone.
    param([int]$I)
    if (-not $substBefore.ContainsKey($I)) { return }
    if (-not $substOwned.ContainsKey($I)) {
        $before = $substBefore[$I]
        $prefixes = @($substPrefix[$I])
        $now = Get-SubstMappings
        $found = New-Object System.Collections.ArrayList
        foreach ($letter in @($now.Keys | Sort-Object)) {
            $target = $now[$letter]
            if ($before.ContainsKey($letter) -and $before[$letter] -ieq $target) { continue }
            $mine = $false
            foreach ($p in $prefixes) { if ($target.StartsWith($p, [System.StringComparison]::OrdinalIgnoreCase)) { $mine = $true } }
            if (-not $mine) { continue }
            Write-Host ("step {0} left the drive mapping {1}: => {2}; removing it" -f $I, $letter, $target)
            [void]$found.Add(@{ Letter = $letter; Target = $target })
        }
        $substOwned[$I] = $found
    }
    $remaining = New-Object System.Collections.ArrayList
    foreach ($entry in @($substOwned[$I])) {
        $letter = $entry.Letter
        $nt = '\??\' + $entry.Target
        $defs = @([RdcuJob]::QueryDrive("${letter}:") | Where-Object { $_ -ieq $nt })
        if ($defs.Count -eq 0) { continue }
        if ($script:SubstAfterRead) { & $script:SubstAfterRead $letter $entry.Target }
        if ($script:SubstRemove) { $null = & $script:SubstRemove $letter $entry.Target }
        else { $null = [RdcuJob]::RemoveDrive("${letter}:", $entry.Target) }
        $still = @([RdcuJob]::QueryDrive("${letter}:") | Where-Object { $_ -ieq $nt })
        if ($still.Count -gt 0) {
            Write-Host ("warning: the drive mapping {0}: => {1} could not be removed" -f $letter, $entry.Target)
            [void]$remaining.Add($entry)
        }
    }
    $substOwned[$I] = $remaining
    if ($remaining.Count -eq 0) { $substBefore.Remove($I); $substOwned.Remove($I) }
}

function Test-StepLockBusy {
    # A step names the locks it needs ("a;b"): it waits while a running step holds any of them, and takes all or none.
    param([int]$I)
    $mine = @($Locks[$I - 1] -split ";" | Where-Object { $_ -ne "" })
    if ($mine.Count -eq 0) { return $false }
    foreach ($r in 1..$count) {
        if ($state[$r] -ne "run") { continue }
        foreach ($l in @($Locks[$r - 1] -split ";" | Where-Object { $_ -ne "" })) { if ($mine -contains $l) { return $true } }
    }
    return $false
}

function Invoke-StepsParallel {
    param(
        [string[]]$Names,
        [object[]]$Deps,
        [int]$Jobs,
        [scriptblock]$Command,
        [int[]]$Priority = @(),
        [string[]]$Locks = @(),
        [string]$WorkDir,
        [string]$TimesFile = ""
    )
    $count = $Names.Count
    if ($Jobs -lt 1) { $Jobs = 1 }
    if ($Priority.Count -ne $count) { $Priority = [int[]]@(0) * $count }
    if ($Locks.Count -ne $count) { $Locks = [string[]]@("") * $count }
    Initialize-RdcuJob
    New-Item -ItemType Directory -Force -Path $WorkDir | Out-Null
    $stepJobs = New-Object IntPtr[] ($count + 1)       # one job for each step: its whole tree is the step
    $exitSeen = New-Object 'System.Diagnostics.Stopwatch[]' ($count + 1)
    $script:StepsLeftover = $false
    $script:StepsSubstLeft = $false
    $state = New-Object string[] ($count + 1)       # "", "run" or "done"
    $procs = New-Object IntPtr[] ($count + 1)
    $codes = New-Object int[] ($count + 1)
    $clocks = New-Object 'System.Diagnostics.Stopwatch[]' ($count + 1)
    $seconds = New-Object double[] ($count + 1)
    $rawFiles = New-Object string[] ($count + 1)
    $stepLogs = New-Object string[] ($count + 1)
    for ($i = 1; $i -le $count; $i++) {
        $state[$i] = ""
        $rawFiles[$i] = Join-Path $WorkDir ("step-{0}.raw" -f $i)
        $stepLogs[$i] = Join-Path $WorkDir ("step-{0}.log" -f $i)
    }
    $cwd = [System.Environment]::CurrentDirectory
    # A step's process writes in the console's code page, as a program run in this one's place would.
    $utf8 = New-Object System.Text.UTF8Encoding($false)
    $logEncoding = [System.Text.Encoding]::Default
    try { $logEncoding = [System.Text.Encoding]::GetEncoding([Console]::OutputEncoding.CodePage) } catch { }
    $substBefore = @{}      # step -> the drive mappings there when it started (steps that name Subst)
    $substOwned = @{}       # step -> the mappings found to be its own (letter, exact target) and not yet verified gone
    $substPrefix = @{}      # step -> the folders its drive mappings are aimed under
    $forceFail = $false
    $printed = 0
    $firstBad = 0      # the lowest step seen to have failed (not yet written)
    try {
        while ($true) {
            # Steps that have ended.
            for ($i = 1; $i -le $count; $i++) {
                if ($state[$i] -eq "run" -and [RdcuJob]::Exited($procs[$i])) {
                    # A step has ended when its program has and nothing it started is left; what is left
                    # after ten seconds is ended, and a step whose tree cannot be ended has failed.
                    $left = [RdcuJob]::Active($stepJobs[$i])
                    if ($left -ne 0) {
                        if ($null -eq $exitSeen[$i]) { $exitSeen[$i] = [System.Diagnostics.Stopwatch]::StartNew() }
                        if ($exitSeen[$i].Elapsed.TotalSeconds -lt 10) { continue }
                        $ended = [RdcuJob]::Terminate($stepJobs[$i])
                        $wait = [System.Diagnostics.Stopwatch]::StartNew()
                        while ([RdcuJob]::Active($stepJobs[$i]) -ne 0 -and $wait.Elapsed.TotalSeconds -lt 5) { Start-Sleep -Milliseconds 50 }
                        if (-not $ended -or [RdcuJob]::Active($stepJobs[$i]) -ne 0) {
                            $script:StepsLeftover = $true
                            Write-Host ("warning: programs of step {0} could not be ended" -f $i)
                            $forceFail = $true
                        }
                    }
                    if ([RdcuJob]::Active($stepJobs[$i]) -eq 0) { try { Remove-StepSubst $i } catch { Write-Host "warning: $($_.Exception.Message)" } }
                    $codes[$i] = [RdcuJob]::ExitCode($procs[$i])
                    if ($forceFail -and $codes[$i] -eq 0) { $codes[$i] = 1 }
                    $forceFail = $false
                    $clocks[$i].Stop()
                    $seconds[$i] = $clocks[$i].Elapsed.TotalSeconds
                    $state[$i] = "done"
                    if ($codes[$i] -ne 0 -and ($firstBad -eq 0 -or $i -lt $firstBad)) { $firstBad = $i }
                }
            }
            # The log, in the order of the steps.
            while ($printed -lt $count -and $state[$printed + 1] -eq "done") {
                $n = $printed + 1
                # What the step wrote to its log (UTF-8), then what its process wrote on its own account (the console's
                # code page; nothing, unless the process failed before it could), then an error it did not catch.
                foreach ($f in @(@($stepLogs[$n], $utf8), @($rawFiles[$n], $logEncoding))) {
                    if (Test-Path -LiteralPath $f[0]) {
                        $text = [System.IO.File]::ReadAllText($f[0], $f[1])
                        if ($text.Length -gt 0) {
                            # Lines end at a line feed or a carriage return and a line feed, as a program's lines reach
                            # PowerShell in a run one step after another.
                            $lines = $text -split "\r?\n"
                            $last = $lines.Count
                            if ($lines[$last - 1] -eq "") { $last-- }
                            for ($k = 0; $k -lt $last; $k++) { Write-Host $lines[$k] }
                        }
                    }
                }
                $errFile = $stepLogs[$n] + ".err"
                if (Test-Path -LiteralPath $errFile) {
                    foreach ($errLine in ([System.IO.File]::ReadAllText($errFile, $utf8) -split "\r?\n")) { Write-Host $errLine }
                    $script:StepsUncaught = $n
                }
                $printed = $n
                if ($codes[$n] -ne 0) {
                    $script:StepsFailedCode = $codes[$n]
                    return $n
                }
            }
            if ($printed -eq $count) { return 0 }
            # Steps to start.
            $running = @(1..$count | Where-Object { $state[$_] -eq "run" }).Count
            $ready = @()
            if ($running -lt $Jobs) {
                for ($i = 1; $i -le $count; $i++) {
                    if ($state[$i] -ne "") { continue }
                    if ($firstBad -ne 0 -and $i -gt $firstBad) { continue }
                    # A step that names a lock waits while another step with the same name runs (they write one kit).
                    if (Test-StepLockBusy $i) { continue }
                    $ok = $true
                    foreach ($d in $Deps[$i - 1]) { if ($state[$d] -ne "done" -or $codes[$d] -ne 0) { $ok = $false; break } }
                    if ($ok) { $ready += $i }
                }
                $ready = @($ready | Sort-Object -Property @{ Expression = { -$Priority[$_ - 1] } }, @{ Expression = { $_ } })
                foreach ($i in $ready) {
                    if ($running -ge $Jobs) { break }
                    if (Test-StepLockBusy $i) { continue }
                    $c = & $Command $i $stepLogs[$i]
                    $line = (@($c.Exe) + @($c.Args) | ForEach-Object { ConvertTo-WinArgument "$_" }) -join " "
                    $envSet = $null
                    if ($c.ContainsKey("Env")) { $envSet = $c.Env }
                    $envBlock = Get-StepEnvironment $envSet
                    $clocks[$i] = [System.Diagnostics.Stopwatch]::StartNew()
                    $stepCwd = $cwd
                    if ($c.ContainsKey("Cwd") -and $c.Cwd) { $stepCwd = $c.Cwd }
                    if ($c.ContainsKey("Subst") -and @($c.Subst).Count -gt 0) {
                        $substBefore[$i] = Get-SubstMappings
                        $substPrefix[$i] = @($c.Subst)
                    }
                    $stepJobs[$i] = [RdcuJob]::Create()
                    try { $procs[$i] = [RdcuJob]::Start($stepJobs[$i], $c.Exe, $line, $stepCwd, $envBlock, $rawFiles[$i]) }
                    catch { [void][RdcuJob]::CloseHandle($stepJobs[$i]); $stepJobs[$i] = [IntPtr]::Zero; throw }
                    $state[$i] = "run"
                    $running++
                }
            }
            if ($running -eq 0) {
                throw "the step scheduler is stalled: no step can start and none is running (step $($printed + 1) of $count)"
            }
            Start-Sleep -Milliseconds 100
        }
    } finally {
        # Every program of every step ends, and is waited for, before the scratch is removed; the scratch stays
        # (and the build is told) when a program could not be ended.
        $clock = [System.Diagnostics.Stopwatch]::StartNew()
        for ($i = 1; $i -le $count; $i++) {
            if ($stepJobs[$i] -ne [IntPtr]::Zero) {
                if (-not [RdcuJob]::Terminate($stepJobs[$i])) { $script:StepsLeftover = $true }
            }
        }
        for ($i = 1; $i -le $count; $i++) {
            if ($stepJobs[$i] -ne [IntPtr]::Zero) {
                while ([RdcuJob]::Active($stepJobs[$i]) -ne 0 -and $clock.Elapsed.TotalSeconds -lt 30) { Start-Sleep -Milliseconds 50 }
                if ([RdcuJob]::Active($stepJobs[$i]) -ne 0) { $script:StepsLeftover = $true }
                else {
                    try { Remove-StepSubst $i } catch { Write-Host "warning: $($_.Exception.Message)" }
                    if ($substBefore.ContainsKey($i)) { $script:StepsSubstLeft = $true; Write-Host ("warning: a drive mapping of step {0} is still there" -f $i) }
                }
            }
        }
        if ($script:StepsLeftover) { Write-Host "warning: programs of the build's steps could not be ended; their folders are left in place" }
        $timeRows = @(1..$count | Where-Object { $state[$_] -eq "done" } | ForEach-Object { "{0}`t{1:N1}`t{2}`t{3}" -f $_, $seconds[$_], $codes[$_], $Names[$_ - 1] })
        for ($i = 1; $i -le $count; $i++) { try { if ($procs[$i] -ne [IntPtr]::Zero) { [void][RdcuJob]::CloseHandle($procs[$i]) } } catch { } }
        for ($i = 1; $i -le $count; $i++) { try { if ($stepJobs[$i] -ne [IntPtr]::Zero) { [void][RdcuJob]::CloseHandle($stepJobs[$i]) } } catch { } }
        # A handle of an ended program may be closed a moment after its job is empty.
        if (-not $script:StepsLeftover) {
            for ($try = 0; $try -lt 50 -and (Test-Path -LiteralPath $WorkDir); $try++) {
                Remove-Item -LiteralPath $WorkDir -Recurse -Force -ErrorAction SilentlyContinue
                if (Test-Path -LiteralPath $WorkDir) { Start-Sleep -Milliseconds 100 }
            }
        }
        if ($TimesFile -ne "" -and $timeRows.Count -gt 0) {
            $head = "# step`tseconds`texit`tname"
            [System.IO.File]::WriteAllText($TimesFile, ($head + "`r`n" + ($timeRows -join "`r`n") + "`r`n"), (New-Object System.Text.ASCIIEncoding))
        }
    }
}
