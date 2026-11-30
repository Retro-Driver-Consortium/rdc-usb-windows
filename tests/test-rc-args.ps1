# test-rc-args.ps1 - host checks of the release candidate arguments of
# build.ps1 and build-rc.ps1 and the download collector: -RcDownload as
# one comma-joined string (as powershell -File passes it) and its names, and
# -Out overlapping the downloads it collects. No kits, build or package.
# Run: powershell -NoProfile -ExecutionPolicy Bypass -File tests\test-rc-args.ps1

$ErrorActionPreference = "Stop"
$powershell = (Get-Process -Id $PID).Path
$build = (Resolve-Path (Join-Path $PSScriptRoot "..\scripts\build.ps1")).Path
$rc = (Resolve-Path (Join-Path $PSScriptRoot "..\scripts\build-rc.ps1")).Path
$scratch = Join-Path ([IO.Path]::GetTempPath()) ("rdcu-rc-args-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $scratch | Out-Null
$noCore = Join-Path $scratch "no-core"
$failed = 0
$extraCases = 0
# The path guard is independent of certificate preflight. Run its actual
# source alone so this argument test needs neither a certificate nor kits.
$rcText = [IO.File]::ReadAllText($rc)
$guardStart = $rcText.IndexOf('# The collection is removed')
$guardEnd = $rcText.IndexOf('function Stop-Rc')
$guard = Join-Path $scratch "guard.ps1"
[IO.File]::WriteAllText($guard, ('param([string]$Root, [string]$Out)' + "`r`n" +
    'function Write-Err { param($Message) Write-Host $Message }' + "`r`n" +
    '$outRoot = Join-Path $Root "out"' + "`r`n" +
    $rcText.Substring($guardStart, $guardEnd - $guardStart)), [Text.Encoding]::ASCII)
$cases = @(
    @{ Name = "whole build needs a pin"; File = $build; Args = @("-Rc"); Code = 1; Has = "-Rc requires RDCU_DRIVERVER_DATE" },
    @{ Name = "standalone collection needs a pin"; File = $rc; Args = @(); Code = 1; Has = "build-rc.ps1 requires RDCU_DRIVERVER_DATE" },
    # A name other than base or external is refused before any step.
    @{ Name = "bogus name"; File = $build; Args = @("-Rc", "-RcDownload", "base,bogus"); Code = 1; Has = "-RcDownload names bogus, not base or external" },
    # base,external as one string passes the names' check: the run goes on to
    # the next check, which stops it at the core that is not there.
    @{ Name = "comma string"; File = $build; Args = @("-Rc", "-RcDownload", "base,external", "-CoreDir", $noCore); Pin = "02/03/2031"; Code = 1; Has = "src\include" },
    @{ Name = "out over dl"; File = $guard; Args = @("-Root", $scratch, "-Out", (Join-Path $scratch "out\dl\base")); Code = 1; Has = "overlaps out\dl" }
)
$oldDate = $env:RDCU_DRIVERVER_DATE
try {
    foreach ($case in $cases) {
        $env:RDCU_DRIVERVER_DATE = $case.Pin
        $output = @(& $powershell -NoProfile -ExecutionPolicy Bypass -File $case.File @($case.Args) 2>&1 | ForEach-Object { "$_" })
        $code = $LASTEXITCODE
        $text = $output -join "`n"
        $ok = $code -eq $case.Code -and $text.Contains($case.Has) -and -not $text.Contains("-RcDownload names external")
        if ($ok) { Write-Host "PASS $($case.Name) (exit $code)" }
        else { $failed++; Write-Host "FAIL $($case.Name) (exit $code): $text" }
    }
    # Run the actual download collector alone: no certificate or kit is
    # needed to verify tree and archive collection.
    $rcText = [IO.File]::ReadAllText($rc)
    $copyStart = $rcText.IndexOf('function Copy-TreeAll')
    $copyEnd = $rcText.IndexOf('$requiredKits =', $copyStart)
    . ([scriptblock]::Create($rcText.Substring($copyStart, $copyEnd - $copyStart)))
    function Stop-Rc { param($Message) throw $Message }
    $collectStart = $rcText.IndexOf('foreach ($set in $Download)')
    $collectEnd = $rcText.IndexOf('# 3. The signing hook.', $collectStart)
    $collect = [scriptblock]::Create($rcText.Substring($collectStart, $collectEnd - $collectStart))
    $outRoot = Join-Path $scratch "out"
    $Out = Join-Path $outRoot "rc"
    $Download = @("base", "external")
    foreach ($set in $Download) {
        foreach ($fl in @("release", "qemu")) {
            $dir = Join-Path $outRoot "dl\$set\$fl"
            New-Item -ItemType Directory -Path $dir -Force | Out-Null
            [IO.File]::WriteAllText((Join-Path $dir "SHA256.TXT"), "fixture")
            if ($set -eq "external") {
                New-Item -ItemType Directory -Path (Join-Path $dir "EXTDRV") | Out-Null
                [IO.File]::WriteAllText((Join-Path $dir "EXTDRV\maker.lib"), "maker bytes")
            }
            $name = if ($set -eq "external") { "rdcu-$fl-external.zip" } else { "rdcu-$fl.zip" }
            [IO.File]::WriteAllText((Join-Path $outRoot "dl\$name"), "zip fixture $set $fl")
        }
    }
    & $collect
    $source = (Resolve-Path (Join-Path $outRoot "dl")).Path
    $equal = $true
    foreach ($file in Get-ChildItem -LiteralPath $source -Recurse -File) {
        $dest = Join-Path $Out ("dl\" + $file.FullName.Substring($source.Length + 1))
        if (-not (Test-Path -LiteralPath $dest) -or
            (Get-FileHash -LiteralPath $file.FullName).Hash -ne (Get-FileHash -LiteralPath $dest).Hash) { $equal = $false }
    }
    $extraCases++
    if ($equal) { Write-Host "PASS both sets and flavours collected with zips and maker .lib files" }
    else { $failed++; Write-Host "FAIL download collection differs" }
    Remove-Item -LiteralPath (Join-Path $outRoot "dl\rdcu-qemu-external.zip")
    $extraCases++
    try { & $collect; $failed++; Write-Host "FAIL a missing zip was accepted" }
    catch {
        if ($_.Exception.Message -like "*rdcu-qemu-external.zip*download zip was not made") {
            Write-Host "PASS a missing external zip stops collection and names the archive"
        }
        else { $failed++; Write-Host "FAIL unexpected collection error: $_" }
    }
    $Download = @("base")
    Remove-Item -LiteralPath (Join-Path $outRoot "dl\rdcu-release.zip")
    [IO.File]::WriteAllText((Join-Path $outRoot "dl\rdcu-release-partial.zip"), "partial fixture")
    $extraCases++
    try { & $collect; $failed++; Write-Host "FAIL a partial base download was accepted" }
    catch {
        if ($_.Exception.Message -like "*rdcu-release-partial.zip*developer partial base download*-BootInputs*RDCU_BOOT_INPUTS*") {
            Write-Host "PASS a partial base download stops collection and names the BOOT inputs"
        } else { $failed++; Write-Host "FAIL unexpected collection error: $_" }
    }
} finally {
    $env:RDCU_DRIVERVER_DATE = $oldDate
    Remove-Item -LiteralPath $scratch -Recurse -Force
}
Write-Host "$($cases.Count + $extraCases - $failed) of $($cases.Count + $extraCases) cases passed"
if ($failed -gt 0) { exit 1 }
exit 0
