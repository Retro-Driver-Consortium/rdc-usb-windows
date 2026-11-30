# test-msbq.ps1 - the host test of RDCUMSBV.VXD's pure decisions (design
# record 0049, section 13): src\vxd\msbv\rdcumsbq.c, the ownership of
# a controller decided from its devnode's driver key and the PCI
# configuration mechanism's address, by tests\host\rdcumsbq.c. Built with
# MSVC 6.0 (x86: /W4 /WX, as C with /Za, unoptimized and with /O2), with
# Open Watcom 2's wcl386 and, where RDCU_WDK71 names the WDK 7.1, with its
# amd64 compiler; run on the build host; then the altered copies of
# rdcumsbq.c, each of which must fail. The VxD's host (rdcumsbh.c) is read
# by no host test; scripts\build-msbv-own.ps1 builds it.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\test-msbq.ps1
#       [-NoMutants] [-Out <dir>]
#
# Every test is built at every run. Exit 0 when each test built with no
# warning and passed and every altered copy was caught; 1 otherwise. Without
# WATCOM or the WDK 7.1 (RDCU_WDK71, else tools\WinDDK71) that leg is not
# run and the run says so.
#
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

[CmdletBinding()]
param(
    [switch]$NoMutants,
    [string]$Out = "",
    [int]$AlterJobs = 0
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$Root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "..")).Path
# The altered copies run on -AlterJobs workers (altpar.ps1): half the processors, at most 4, when not given; 1 runs them one after another.
. (Join-Path $PSScriptRoot "altpar.ps1")
$AltJobs = Get-AlterJobs $AlterJobs
# Kits: RDCU_MSVC6 and WATCOM win when set; else tools\MSVC600 or tools\msvc6, and tools\watcom.
if (-not $env:RDCU_MSVC6) { foreach ($kitName in @("MSVC600", "msvc6")) { $kitDir = Join-Path $Root "tools\$kitName"; if (Test-Path -LiteralPath (Join-Path $kitDir "VC98\BIN\CL.EXE")) { $env:RDCU_MSVC6 = $kitDir; break } } }
if (-not $env:WATCOM) { $kitDir = Join-Path $Root "tools\watcom"; if (Test-Path -LiteralPath $kitDir) { $env:WATCOM = $kitDir } }
# RDCU_WDK71 wins when set; else tools\WinDDK71 (the amd64 legs run without an environment variable).
if (-not $env:RDCU_WDK71) { $kitDir = Join-Path $Root "tools\WinDDK71"; if (Test-Path -LiteralPath (Join-Path $kitDir "bin\x86\amd64\cl.exe")) { $env:RDCU_WDK71 = $kitDir } }
if ($Out -eq "") { $Out = Join-Path $Root "out\msbq-test" }
# A full path: the altered copies run in working folders of their own (altpar.ps1).
$Out = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out)
$Storage = Join-Path $Root "src\vxd\msbv"
$Test = Join-Path $Root "tests\host\rdcumsbq.c"
$Units = @{ "rdcumsbq.c" = $Storage }

$m = $env:RDCU_MSVC6
if (-not $m) { Write-Host "test-msbq.ps1: RDCU_MSVC6 not set"; exit 1 }
if (-not (Test-Path -LiteralPath "$m\VC98\BIN\CL.EXE")) { Write-Host "test-msbq.ps1: no MSVC 6.0 at $m"; exit 1 }

# Each altered copy: a name, its file, the fragment and its replacement.
$Mutants = @(
    @{ Name = "dma-zero-size"; File = "rdcumsbq.c"; Old = "Size != 0 &&"; New = "Size <= 0x40000000UL &&" },
    @{ Name = "dma-size-limit"; File = "rdcumsbq.c"; Old = "Size <= 0x40000000UL &&"; New = "Size <= 0x80000000UL &&" },
    @{ Name = "dma-align-limit"; File = "rdcumsbq.c"; Old = "Align <= 0x40000000UL &&"; New = "Align <= 0x80000000UL &&" },
    @{ Name = "dma-align-power"; File = "rdcumsbq.c"; Old = "(Align & (Align - 1)) == 0"; New = "(Align & (Align - 1)) != 0" },
    @{ Name = "dma-boundary-power"; File = "rdcumsbq.c"; Old = "(Boundary & (Boundary - 1)) == 0"; New = "(Boundary & (Boundary - 1)) != 0" },
    @{ Name = "dma-size-boundary"; File = "rdcumsbq.c"; Old = "Size <= Boundary));"; New = "Size < Boundary));" },
    @{ Name = "dma-page-floor"; File = "rdcumsbq.c"; Old = "unsigned long a = Align < 4096 ? 4096 : Align, s = 1"; New = "unsigned long a = Align < 4096 ? 8192 : Align, s = 1" },
    @{ Name = "dma-limit-inclusive"; File = "rdcumsbq.c"; Old = "s = 1, maxpg = 0x100000UL"; New = "s = 1, maxpg = 0xFFFFFUL" },
    @{ Name = "dma-first-inclusive"; File = "rdcumsbq.c"; Old = "maxpg = Boundary / 4096;"; New = "maxpg = Boundary / 4096 - 1;" },
    @{ Name = "dma-first-threshold"; File = "rdcumsbq.c"; Old = "Boundary >= 0x400000UL"; New = "Boundary > 0x400000UL" },
    @{ Name = "dma-first-align"; File = "rdcumsbq.c"; Old = "a < Boundary &&"; New = "a <= Boundary &&" },
    @{ Name = "dma-first-half"; File = "rdcumsbq.c"; Old = "Size <= Boundary / 2"; New = "Size < Boundary / 2" },
    @{ Name = "dma-first-full"; File = "rdcumsbq.c"; Old = "Size <= Boundary / 2"; New = "Size <= Boundary" },
    @{ Name = "dma-size-round"; File = "rdcumsbq.c"; Old = "while (s < Size)"; New = "while (s <= Size)" },
    @{ Name = "dma-size-align"; File = "rdcumsbq.c"; Old = "if (s > a) a = s;"; New = "if (s > a) a = 4096;" },
    @{ Name = "dma-page-round"; File = "rdcumsbq.c"; Old = "(Size + 4095) / 4096"; New = "Size / 4096" },
    @{ Name = "dma-mask-pages"; File = "rdcumsbq.c"; Old = "a / 4096 - 1 : 0"; New = "a / 4096 : 0" },
    @{ Name = "dma-phys-zero"; File = "rdcumsbq.c"; Old = "|| Phys == 0 ||"; New = "|| Phys == 1 ||" },
    @{ Name = "dma-phys-wrap"; File = "rdcumsbq.c"; Old = "Size - 1 > 0xFFFFFFFFUL - Phys"; New = "Size - 1 > 0xFFFFFFFFUL" },
    @{ Name = "dma-phys-last"; File = "rdcumsbq.c"; Old = "Size - 1 > 0xFFFFFFFFUL - Phys"; New = "Size > 0xFFFFFFFFUL - Phys" },
    @{ Name = "dma-phys-align"; File = "rdcumsbq.c"; Old = "(Phys & (a - 1)) != 0"; New = "(Phys & (a - 1)) == 0" },
    @{ Name = "dma-phys-window"; File = "rdcumsbq.c"; Old = "(last & ~(Boundary - 1))"; New = "(Phys & ~(Boundary - 1))" },
    @{ Name = "dma-phys-floor"; File = "rdcumsbq.c"; Old = "unsigned long a = Align < 4096 ? 4096 : Align, last;"; New = "unsigned long a = Align < 4096 ? 1 : Align, last;" },
    @{ Name = "clock-frac-lost"; File = "rdcumsbq.c"; Old = "C->Frac %= RDCUMS_BQ_PIT_HZ;"; New = "C->Frac = 0;" },
    @{ Name = "clock-sys-ignored"; File = "rdcumsbq.c"; Old = "C->Ms = s;"; New = "C->Sys = s;" },
    @{ Name = "clock-sys-back"; File = "rdcumsbq.c"; Old = "((s - C->Ms) & 0x80000000UL) == 0) {"; New = "C->Sys != 0) {" },
    @{ Name = "clock-frac-kept-on-sys"; File = "rdcumsbq.c"; Old = "        C->Ms = s;`r`n        C->Frac = 0;"; New = "        C->Ms = s;" },
    @{ Name = "clock-pit-whole"; File = "rdcumsbq.c"; Old = "(Clocks / RDCUMS_BQ_PIT_HZ) * 1000UL"; New = "0UL" },
    @{ Name = "retry-clock-loses-wrap"; File = "rdcumsbq.c"; Old = "C->MsHigh++;"; New = "C->MsHigh = 0;" },
    @{ Name = "retry-clock-wrong-unit"; File = "rdcumsbq.c"; Old = "(C->Ms & 0xFFFFFUL) * 625UL) >> 16"; New = "(C->Ms & 0xFFFFFUL) * 625UL) >> 17" },
    @{ Name = "clock-sys-max"; File = "rdcumsbq.c"; Old = "C->Ms = (C->Ms + C->Frac / RDCUMS_BQ_PIT_HZ) & 0xFFFFFFFFUL;"; New = "C->Ms = C->Ms & 0xFFFFFFFFUL;" },
    @{ Name = "step-cap"; File = "rdcumsbq.c"; Old = "if (S->Step == 0 || S->Step > 16UL) {"; New = "if (S->Step == 0 || S->Step > 17UL) {" },
    @{ Name = "step-backward"; File = "rdcumsbq.c"; Old = "if (d != 0 && (d & 0x80000000UL) == 0 && (S->Step == 0 || d < S->Step)) {"; New = "if (d != 0 && (S->Step == 0 || d < S->Step)) {" },
    @{ Name = "step-min"; File = "rdcumsbq.c"; Old = "(S->Step == 0 || d < S->Step)"; New = "(S->Step == 0 || d > S->Step)" },
    @{ Name = "admit-none"; File = "rdcumsbq.c"; Old = "return Deadline == 0 ||"; New = "return Deadline == 1 ||" },
    @{ Name = "admit-at"; File = "rdcumsbq.c"; Old = "return Deadline == 0 || ((Now - Deadline) & 0x80000000UL) != 0;"; New = "return Deadline == 0 || ((Now - Deadline - 1UL) & 0x80000000UL) != 0;" },
    @{ Name = "drain-presenting"; File = "rdcumsbq.c"; Old = "return (Parked != 0 || Presenting)"; New = "return (Parked != 0 || Presenting > 1)" },
    @{ Name = "drain-budget"; File = "rdcumsbq.c"; Old = "&& ((Now - DrainEnd) & 0x80000000UL) != 0;"; New = "&& Now != DrainEnd + 1000UL;" },
    @{ Name = "lock-if-every"; File = "rdcumsbq.c"; Old = "    if (L->Depth == 0) {
        L->SavedIf"; New = "    if (L->Depth < 2) {
        L->SavedIf" },
    @{ Name = "lock-inner-unmasks"; File = "rdcumsbq.c"; Old = "return L->Depth == 0 && L->SavedIf != 0;"; New = "return L->SavedIf != 0;" },
    @{ Name = "lock-if-ignored"; File = "rdcumsbq.c"; Old = "(Eflags & 0x200UL) != 0 ? 1UL : 0UL"; New = "(Eflags & 0x2UL) != 0 ? 1UL : 0UL" },
    @{ Name = "lock-underflow"; File = "rdcumsbq.c"; Old = "    if (L->Depth == 0) {
        return 0;"; New = "    if (L->Depth == 0xFFFFFFFFUL) {
        return 0;" },
    @{ Name = "own-unreadable-ours"; File = "rdcumsbq.c"; Old = "if (Value == 0 || Len == 0) {`r`n        return 0;"; New = "if (Value == 0 || Len == 0) {`r`n        return 1;" },
    @{ Name = "own-sys-kept"; File = "rdcumsbq.c"; Old = "RdcuMsBqIs(End - 4, End, RDCUMS_BQ_SYS)"; New = "RdcuMsBqIs(End, End, RDCUMS_BQ_SYS)" },
    @{ Name = "own-ehci-dropped"; File = "rdcumsbq.c"; Old = "RdcuMsBqIs(Name, End, RDCUMS_BQ_EHCI)"; New = "0" },
    @{ Name = "own-case-kept"; File = "rdcumsbq.c"; Old = "if (C >= 'A' && C <= 'Z') {"; New = "if (C >= 'A') {" },
    @{ Name = "own-sep-kept"; File = "rdcumsbq.c"; Old = "if (Value[N] == '\\' || Value[N] == '/') {"; New = "if (Value[N] == '\\') {" },
    @{ Name = "own-length-lost"; File = "rdcumsbq.c"; Old = "for (N = 0; N < Len && Value[N] != '\0'; N++) {"; New = "for (N = 0; Value[N] != '\0'; N++) {" },
    @{ Name = "pci-enable-lost"; File = "rdcumsbq.c"; Old = "return 0x80000000UL |"; New = "return 0UL |" },
    @{ Name = "pci-offset-mask"; File = "rdcumsbq.c"; Old = "(Off & 0xFCUL);"; New = "(Off & 0xFFUL);" },
    @{ Name = "location-bus"; File = "rdcumsbq.c"; Old = "v[0] == (Bdf >> 8)"; New = "1" },
    @{ Name = "location-parent"; File = "rdcumsbq.c"; Old = "return Native[n] == '\0';"; New = "return 1;" },
    @{ Name = "class-truncated"; File = "rdcumsbq.c"; Old = "n == 0 || n == Len"; New = "n == 0" },
    @{ Name = "fat-primary"; File = "rdcumsbq.c"; Old = "i < 4; i++) {`r`n            unsigned long base"; New = "i < 1; i++) {`r`n            unsigned long base" },
    @{ Name = "fat-relative"; File = "rdcumsbq.c"; Old = "? ext : cur"; New = "? cur : ext" },
    @{ Name = "fat-bounds"; File = "rdcumsbq.c"; Old = "sizes[i] - 1 > LastLba - first"; New = "LastLba < first" },
    @{ Name = "fat-gpt-cache"; File = "rdcumsbq.c"; Old = "cached = 0xFFFFFFFFUL;`r`n            if (BqBpb"; New = "cached = lba;`r`n            if (BqBpb" }
)

function Invoke-Quiet {
    # Runs a script block with errors of native programs not stopping the run.
    param([scriptblock]$Block)
    $old = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try { & $Block } finally { $ErrorActionPreference = $old }
}

function Build-One {
    # The test with the units of the tree, or, where $From holds a copy of
    # one, that copy in its place; the image or "".
    param([string]$Dir, [string]$Tool, [string[]]$Opt, [string]$From = "")
    New-Item -ItemType Directory -Force -Path $Dir | Out-Null
    $exe = Join-Path $Dir "rdcumsbq.exe"
    $log = Join-Path $Dir "rdcumsbq.build.log"
    if (Test-Path -LiteralPath $exe) { Remove-Item -LiteralPath $exe -Force }
    $testCopy = Join-Path $Dir "test.c"
    [IO.File]::WriteAllText($testCopy, [IO.File]::ReadAllText($Test), [Text.Encoding]::ASCII)
    $srcs = @($testCopy)
    foreach ($u in $Units.Keys) {
        if ($From -ne "" -and (Test-Path -LiteralPath (Join-Path $From $u))) { $srcs += (Join-Path $From $u) } else { $srcs += (Join-Path $Units[$u] $u) }
    }
    $incs = @($Storage)
    if ($Tool -eq "ow") {
        $code = Invoke-Quiet { & wcl386.exe -zq -w3 -we -bt=nt @Opt @($incs | ForEach-Object { "-i=$_" }) "-fe=$exe" "-fo=$Dir\" @srcs *> $log; $LASTEXITCODE }
    } else {
        $code = Invoke-Quiet { & cl.exe /nologo /W4 /WX @Opt @($incs | ForEach-Object { "/I$_" }) "/Fe$exe" "/Fo$Dir\" @srcs *> $log; $LASTEXITCODE }
    }
    if ($code -ne 0 -or -not (Test-Path -LiteralPath $exe)) {
        Get-Content -LiteralPath $log | Select-Object -First 15 | ForEach-Object { Write-Host "   $_" }
        return ""
    }
    return $exe
}

function Run-One {
    param([string]$Exe)
    $text = @(Invoke-Quiet { & $Exe 2>&1 | ForEach-Object { "$_" } })
    return @{ Code = $LASTEXITCODE; Text = $text }
}

function Run-Leg {
    param([string]$Name, [string]$Tool, [string[]]$Opt)
    $exe = Build-One (Join-Path $Out $Name) $Tool $Opt
    if ($exe -eq "") { Write-Host "$Name`: BUILD FAILED"; return $false }
    $r = Run-One $exe
    $fails = @($r.Text | Where-Object { $_ -match "^FAIL: " })
    $last = if ($r.Text.Count -gt 0) { $r.Text[$r.Text.Count - 1] } else { "" }
    foreach ($f in $fails) { Write-Host "   $f" }
    Write-Host "$Name`: exit $($r.Code), $last"
    return ($r.Code -eq 0 -and $last -match "^rdcumsbq: \d+ checks, 0 failures$")
}

$bad = $false
$oldEnv = @{}
foreach ($k in @("PATH", "INCLUDE", "LIB", "LIBPATH", "CL", "_CL_", "LINK", "_LINK_", "WCL386", "WCC386", "WLINK")) { $oldEnv[$k] = [Environment]::GetEnvironmentVariable($k) }
try {
    foreach ($k in @("LIBPATH", "CL", "_CL_", "LINK", "_LINK_", "WCL386", "WCC386", "WLINK")) { [Environment]::SetEnvironmentVariable($k, $null) }
    $env:PATH = "$m\VC98\BIN;$m\Common\MSDev98\Bin;$($oldEnv['PATH'])"
    $env:INCLUDE = "$m\VC98\INCLUDE"
    $env:LIB = "$m\VC98\LIB"
    $legs = @(@{ Name = "msvc6-c"; Opt = @("/MD", "/Za", "/Od") }, @{ Name = "msvc6-o2"; Opt = @("/MD", "/Za", "/O2") })
    foreach ($l in $legs) { if (-not (Run-Leg $l.Name "cl" $l.Opt)) { $bad = $true } }

    if (-not $NoMutants -and -not $bad) {
        # Each copy's verdict: "caught", else what went wrong (altpar.ps1).
        $verdicts = Invoke-AlteredCopies -Items $Mutants -Jobs $AltJobs -WorkDir (Join-Path $Out "altpar") -Body {
            param($mu)
            $text = [System.IO.File]::ReadAllText((Join-Path $Units[$mu.File] $mu.File))
            $at = $text.IndexOf($mu.Old, [System.StringComparison]::Ordinal)
            if ($at -lt 0) { Write-Host "altered copy $($mu.Name): its fragment is not in $($mu.File)"; return "not applied" }
            if ($text.IndexOf($mu.Old, $at + 1, [System.StringComparison]::Ordinal) -ge 0) { Write-Host "altered copy $($mu.Name): its fragment is in $($mu.File) more than once"; return "not applied" }
            $dir = Join-Path $Out ("mutant-" + $mu.Name)
            New-Item -ItemType Directory -Force -Path $dir | Out-Null
            [System.IO.File]::WriteAllText((Join-Path $dir $mu.File), $text.Substring(0, $at) + $mu.New + $text.Substring($at + $mu.Old.Length), (New-Object System.Text.ASCIIEncoding))
            $exe = Build-One $dir "cl" @("/MD", "/Za", "/Od") $dir
            if ($exe -eq "") { Write-Host "altered copy $($mu.Name): BUILD FAILED"; return "build failed" }
            $r = Run-One $exe
            # Caught by a failed check, or by a fault (an exit code below 0).
            $said = @($r.Text | Where-Object { $_ -match "^FAIL: " })
            if ($r.Code -ge 0 -and ($r.Code -eq 0 -or $said.Count -eq 0)) { Write-Host "altered copy $($mu.Name): NOT CAUGHT"; return "not caught" }
            return "caught"
        }
        $caught = @($verdicts | Where-Object { $_ -eq "caught" }).Count
        if ($caught -ne $Mutants.Count) { $bad = $true }
        Write-Host "altered copies: $caught of $($Mutants.Count) caught"
    }

    if (-not $env:WATCOM) {
        Write-Host "ow: NOT RUN (WATCOM)"
    } else {
        $bin = Join-Path $env:WATCOM "binnt64"
        if (-not (Test-Path -LiteralPath (Join-Path $bin "wcl386.exe"))) { $bin = Join-Path $env:WATCOM "binnt" }
        $env:PATH = "$bin;$($env:WATCOM)\binw;$($oldEnv['PATH'])"
        $env:INCLUDE = "$($env:WATCOM)\h;$($env:WATCOM)\h\nt"
        $env:LIB = $null
        if (-not (Run-Leg "ow" "ow" @("-ox"))) { $bad = $true }
    }

    $w = $env:RDCU_WDK71
    if (-not $w -or -not (Test-Path -LiteralPath "$w\bin\x86\amd64\cl.exe")) {
        Write-Host "wdk71-amd64: NOT RUN (RDCU_WDK71, tools\WinDDK71)"
    } else {
        $env:PATH = "$w\bin\x86\amd64;$w\bin\x86;$($oldEnv['PATH'])"
        $env:INCLUDE = "$w\inc\crt;$w\inc\api"
        $env:LIB = "$w\lib\crt\amd64;$w\lib\win7\amd64"
        if (-not (Run-Leg "wdk71-amd64" "cl" @("/MT", "/O2"))) { $bad = $true }
    }
} finally {
    foreach ($k in $oldEnv.Keys) { [Environment]::SetEnvironmentVariable($k, $oldEnv[$k]) }
}

if ($bad) { exit 1 }
exit 0
