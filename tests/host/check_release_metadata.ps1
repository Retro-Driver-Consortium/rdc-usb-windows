# Build and inspect developer and pinned Tree images and unsigned MakeCat catalogs.
# No image is run or signed. All fixture files stay in a new folder in -WorkDir.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$WorkDir,
    [Parameter(Mandatory = $true)][string]$CoreDir,
    [string]$Msvc6 = "",
    [string]$Wdk = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "../..")).Path
$scripts = Join-Path $repo "scripts"
Import-Module (Join-Path $scripts "common.psm1") -Force
$compilerStamp = '\b[A-Z][a-z]{2} [ 0-9][0-9] [0-9]{4} [0-9]{2}:[0-9]{2}:[0-9]{2}\x00'
# The month boundary belongs to the compiler clock format.
foreach ($case in @(
    @{ Text = "Nov 29 2026 12:34:56"; Match = $true },
    @{ Text = "Feb  3 2031 01:02:03"; Match = $true },
    @{ Text = "xNov 29 2026 12:34:56"; Match = $false },
    @{ Text = "Release 1 (0.1.1.0), 2026-11-30"; Match = $false },
    @{ Text = "DriverVer=11/30/2026,0.1.1.0"; Match = $false },
    @{ Text = "DriverVer = 11/30/2026 , 0.1.1.0"; Match = $false },
    @{ Text = "DriverVer=@DRIVERVER_DATE@,@RDCU_WINDOWS_VERSION@"; Match = $false }
)) {
    if ([regex]::IsMatch(($case.Text + [char]0), $compilerStamp) -ne $case.Match) {
        throw "Unexpected compiler clock match for '$($case.Text)'"
    }
}
Write-Host "PASS: compiler clock pattern distinguishes compiler stamps, release lines and DriverVer forms"
$makecat = Get-Wdk71MakeCat -Root $repo -Wdk $Wdk
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
$work = Join-Path (Resolve-Path -LiteralPath $WorkDir).Path ("release-metadata-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $work | Out-Null

$oldPin = $env:RDCU_DRIVERVER_DATE
$oldTmp = $env:TMP
$oldTemp = $env:TEMP
$env:TMP = $work
$env:TEMP = $work
Push-Location -LiteralPath $work
try {
    Copy-Item -LiteralPath (Join-Path $repo "src") -Destination $work -Recurse
    $cdf = @(
        "[CatalogHeader]", "Name=fixture.cat", "PublicVersion=0x0000001", "EncodingType=0x00010001",
        "CATATTR1=0x10010001:OSAttr:2:5.2,2:6.0,2:6.1,2:6.2,2:6.3,2:10.0", "[CatalogFiles]",
        "<HASH>member.txt=member.txt", "<HASH>member.txtATTR1=0x10010001:File:member.txt"
    )
    $ascii = [Text.Encoding]::ASCII
    [IO.File]::WriteAllLines((Join-Path $work "fixture.cdf"), $cdf, $ascii)
    [IO.File]::WriteAllText((Join-Path $work "member.txt"), "fixture", $ascii)
    & $makecat fixture.cdf
    if ($LASTEXITCODE -ne 0) { throw "MakeCat failed for the release-date fixture" }
    $source = [IO.File]::ReadAllBytes((Join-Path $work "fixture.cat"))
    $field = [regex]::Matches($ascii.GetString($source), '\x17\x0d[0-9]{12}Z')
    if ($field.Count -ne 1) { throw "Expected one CTL UTCTime in the unsigned fixture" }

    $stamps = @("2026-11-29 00:00:00", "2031-02-03 00:00:00")
    $culture = [Globalization.CultureInfo]::InvariantCulture
    $powershell = (Get-Process -Id $PID).Path
    $treeArgs = @("-Root", $work, "-CoreDir", $CoreDir)
    if ($Msvc6) { $treeArgs += @("-Msvc6", $Msvc6) }
    if ($Wdk) { $treeArgs += @("-Wdk", $Wdk) }
    $images = @("x86/RDCUTR32.EXE", "amd64/RDCUTR64.EXE")
    foreach ($i in 0, 1) {
        $stamp = $stamps[$i]
        $day = [datetime]::ParseExact($stamp, "yyyy-MM-dd HH:mm:ss", $culture)
        $env:RDCU_DRIVERVER_DATE = $day.ToString("MM/dd/yyyy", $culture)
        & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts "build-tree.ps1") @treeArgs
        if ($LASTEXITCODE -ne 0) { throw "Tree build failed for $stamp" }
        foreach ($image in $images) {
            $data = $ascii.GetString([IO.File]::ReadAllBytes((Join-Path $work "out/tree/$image")))
            if (-not $data.Contains($stamp + [char]0) -or $data.Contains($stamps[1 - $i] + [char]0)) {
                throw "$image does not carry the expected stamp $stamp"
            }
        }

        $catalog = Join-Path $work "stamped.cat"
        [IO.File]::WriteAllBytes($catalog, $source)
        & $python -I (Join-Path $scripts "stamp-catalog-date.py") $catalog $day.ToString("yyyy-MM-dd", $culture)
        if ($LASTEXITCODE -ne 0) { throw "Catalog stamp failed for $stamp" }
        $expected = [byte[]]$source.Clone()
        $utcTime = $ascii.GetBytes($day.ToString("yyMMddHHmmss'Z'", $culture))
        $utcTime.CopyTo($expected, $field[0].Index + 2)
        $actual = [IO.File]::ReadAllBytes($catalog)
        if ([Convert]::ToBase64String($actual) -cne [Convert]::ToBase64String($expected)) {
            throw "Catalog does not carry the expected ThisUpdate for $stamp with all other bytes intact"
        }
        Write-Host "PASS: x86 Tree, amd64 Tree and unsigned catalog for $stamp"
    }

    $env:RDCU_DRIVERVER_DATE = $null
    $started = (Get-Date).AddSeconds(-1)
    & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $scripts "build-tree.ps1") @treeArgs
    if ($LASTEXITCODE -ne 0) { throw "Developer Tree build failed" }
    $finished = Get-Date
    foreach ($image in $images) {
        $data = $ascii.GetString([IO.File]::ReadAllBytes((Join-Path $work "out/tree/$image")))
        $current = @([regex]::Matches($data, $compilerStamp) | Where-Object {
            $stamp = [datetime]::MinValue
            [datetime]::TryParseExact(($_.Value.TrimEnd([char]0) -replace ' +', ' '), "MMM d yyyy HH:mm:ss",
                $culture, [Globalization.DateTimeStyles]::None, [ref]$stamp) -and
                $stamp -ge $started -and $stamp -le $finished
        })
        if ($current.Count -eq 0) { throw "$image does not carry the developer compiler date and time" }
    }
    Write-Host "PASS: unpinned x86 and amd64 Tree images use compiler date and time"

    # Appended data violates the outer DER shape and leaves the input intact.
    $malformed = [byte[]]($source + 0)
    [IO.File]::WriteAllBytes($catalog, $malformed)
    $ErrorActionPreference = "Continue"
    try {
        $output = & $python -I (Join-Path $scripts "stamp-catalog-date.py") $catalog "2026-11-29" 2>&1 | Out-String
    } finally { $ErrorActionPreference = "Stop" }
    if ($LASTEXITCODE -ne 1 -or "$output" -notmatch "catalog DER header" -or
        [Convert]::ToBase64String([IO.File]::ReadAllBytes($catalog)) -cne [Convert]::ToBase64String($malformed)) {
        throw "Malformed catalog did not fail before it was written"
    }
    Write-Host "PASS: malformed catalog rejected without a write"
} finally {
    Pop-Location
    $env:RDCU_DRIVERVER_DATE = $oldPin
    $env:TMP = $oldTmp
    $env:TEMP = $oldTemp
}
