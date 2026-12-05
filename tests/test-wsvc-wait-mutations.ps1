# Build test_wsvc with altered copies of record 0235's wait code.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$CoreDir)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$root = Split-Path -Parent $PSScriptRoot
Import-Module (Join-Path $root "scripts\build-programs.psm1") -Force
$kits = Get-Kits $root
$stage = Join-Path $root ("obj\wsvc-wait-mutations\" + [Guid]::NewGuid())
$runner = Join-Path $PSScriptRoot "run-host-tests.ps1"
& powershell -NoProfile -File $runner -CoreDir $CoreDir -Suite test_wsvc -CheckStage -StageDir $stage
if ($LASTEXITCODE -ne 0) { throw "Could not stage test_wsvc" }

$test = Join-Path $stage "test"
$pure = Join-Path $stage "wdm\rdcu_wsvc_pure.c"
$live = Join-Path $test "test_wsvc_wait.inc"
$variants = @(
    @{ Name = "cap-removed"; File = $pure; Old = "return --Poll->Left == 0;"; New = "return Poll->Left == 0;" },
    @{ Name = "cap-raised"; File = $pure; Old = "polls * 4UL + 64UL;"; New = "polls * 8UL + 128UL;" },
    @{ Name = "verification-skipped"; File = $pure; Old = "if (Poll->Stalls == 320UL)"; New = "if (Poll->Stalls == 0UL)" },
    @{ Name = "event-cap-bypassed"; File = $pure; Old = "slice != 0 && RdcuWsvcPollDue(&poll, now, Ops->Stall)"; New = "slice == 0 && RdcuWsvcPollDue(&poll, now, Ops->Stall)" },
    @{ Name = "sleep-cap-bypassed"; File = $live; Old = "waited && RdcuWsvcPollDue(&poll, now, RdcuSvcStall)"; New = "!waited && RdcuWsvcPollDue(&poll, now, RdcuSvcStall)" },
    @{ Name = "sleep-fallback-skipped"; File = $live; Old = "stalls = (need - gone) * 20UL;"; New = "stalls = 0;" },
    @{ Name = "kernel-cap-bypassed"; File = $live; Old = "if (RdcuWsvcPollDue(&poll, RdcuSvcClockMs(), RdcuSvcStall))"; New = "if (!RdcuWsvcPollDue(&poll, RdcuSvcClockMs(), RdcuSvcStall))" },
    @{ Name = "gate-wait-bypassed"; File = $live; Old = "if (!HcdWaitEventBounded(&hc->PowerGate,"; New = "if (HcdWaitEventBounded(&hc->PowerGate," },
    @{ Name = "gate-stop-ignored"; File = $live; Old = "if (hc->Core->ThreadStop) {"; New = "if (!hc->Core->ThreadStop) {" },
    @{ Name = "start-wait-bypassed"; File = $live; Old = "!HcdWaitEventBounded(&done,"; New = "HcdWaitEventBounded(&done," },
    @{ Name = "detach-at-join"; File = $live; Old = "status = HcdEnumDetachBounded(hc->Core, 5000UL);"; New = "status = hc->Core->ThreadRunning ? RDCU_E_TIMEOUT : RDCU_OK;" }
)
$checked = 0
$manifest = Join-Path $PSScriptRoot "host\check_test_manifest.py"
foreach ($v in $variants) {
    $original = [IO.File]::ReadAllText($v.File)
    if ([regex]::Matches($original, [regex]::Escape($v.Old)).Count -ne 1) {
        throw "Expected exactly one mutation site for $($v.Name)"
    }
    try {
        [IO.File]::WriteAllText($v.File, $original.Replace($v.Old, $v.New), [Text.Encoding]::ASCII)
        foreach ($tool in @("msvc6", "wdk71")) {
            $why = Test-ToolKit $kits $tool
            if ($null -ne $why) { throw $why }
            $work = Join-Path $stage "$($v.Name)-$tool"
            [void](New-Item -ItemType Directory -Path $work)
            $res = Join-Path $work "host-test.res"
            $exe = Join-Path $work "test_wsvc.exe"
            $scratch = Join-Path $work "tmp"
            $r = Invoke-ToolCmd $kits $tool $test "rc /fo`"$res`" host-test.rc" -ScriptDir $work -TempDir $scratch
            if ($r.Code -ne 0) { throw ($r.Output -join "`n") }
            $flags = if ($tool -eq "msvc6") { "/Za" } else { "" }
            $link = if ($tool -eq "wdk71") { "/link /MANIFEST:NO" } else { "" }
            $command = "cl /nologo /W3 /WX $flags /DXHCI_HOST_TEST /Fe`"$exe`" /Fo`"$work\\`" /I..\wdm /I..\coreinc test_wsvc.c ..\wdm\rdcu_wsvc_pure.c `"$res`" $link"
            $r = Invoke-ToolCmd $kits $tool $test $command -ScriptDir $work -TempDir $scratch
            if ($r.Code -ne 0 -or !(Test-Path -LiteralPath $exe)) { throw ($r.Output -join "`n") }
            & python -I -B $manifest $exe
            if ($LASTEXITCODE -ne 0) { throw "Invalid test manifest for $($v.Name), $tool" }
            $output = & $exe 2>&1 | ForEach-Object { "$_" }
            if ($LASTEXITCODE -le 0 -or
                !(($output -join "`n") -match 'exceeded its (slice|poll) cap|\d+ checks, [1-9]\d* failures')) {
                throw "$($v.Name), ${tool}: expected a test failure. $output"
            }
            Write-Host "$($v.Name), ${tool}: rejected"
            $checked++
        }
    } finally {
        [IO.File]::WriteAllText($v.File, $original, [Text.Encoding]::ASCII)
    }
}
Write-Host "$checked altered copies rejected."
