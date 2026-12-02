param([Parameter(Mandatory = $true)][string]$Leg,
      [ValidateSet('candidate')][string]$PkgTag = 'candidate', [switch]$Print)
$ErrorActionPreference = 'Stop'
$started = Get-Date
$stage = Split-Path -Parent $PSScriptRoot
$helper = Join-Path $PSScriptRoot 'x98_bridge.py'
if ($Leg -cnotmatch '^[a-z0-9][a-z0-9-]*$') { throw 'Invalid xHCI98 leg' }
if ($Print) {
    'site.python "{0}" {1} (standalone package tag {2})' -f $helper, $Leg, $PkgTag
    exit 0
}

$id = $env:GUESTQ_ID
$port = 0
if ($id -cnotmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*$' -or $id.EndsWith('.') -or
    -not [int]::TryParse($env:GUESTQ_PORTBASE, [ref]$port) -or
    $port -lt 5900 -or $port -gt 65516) {
    throw 'This leg requires its guestq job ID, port block and placement'
}
$out = Join-Path $stage "runs/$id"
if (Test-Path -LiteralPath $out) { throw "Run directory already exists for $id" }
New-Item -ItemType Directory -Path $out | Out-Null
$code = 4
$candidate = $null
$errorText = 'xHCI98 bridge did not return result.json'
try {
    $inputs = Get-Content -Raw -LiteralPath "$stage/inputs/inputs.json" | ConvertFrom-Json
    $candidate = $inputs.candidate.zip_sha256
    try {
        $site = Get-Content -Raw -LiteralPath "$stage/site.json" | ConvertFrom-Json
    } catch {
        throw "Cannot read site.json. $_"
    }
    $shell = (Get-Process -Id $PID).Path
    $ErrorActionPreference = 'Continue'
    & $site.python -B -I $helper $Leg $out $shell 2>&1 | ForEach-Object {
        Write-Output "$_"
        Add-Content -LiteralPath "$out.log" -Encoding ASCII -Value "$_"
    }
    if ($LASTEXITCODE -in 0, 1, 4) { $code = [int]$LASTEXITCODE }
} catch {
    $errorText = "xHCI98 bridge: $_"
} finally {
    if (-not (Test-Path -LiteralPath "$out/result.json")) {
        $checks = @{}
        try {
            $definitions = Get-Content -Raw -LiteralPath "$PSScriptRoot/x98/legs.json" -ErrorAction Stop |
                ConvertFrom-Json -ErrorAction Stop
            $definition = $definitions.PSObject.Properties[$Leg].Value
            if ($definition) {
                $required = Get-Content -Raw -LiteralPath "$PSScriptRoot/x98_checks.json" -ErrorAction Stop |
                    ConvertFrom-Json -ErrorAction Stop
                $names = @($required.common)
                if ($definition.guest -cin '98se', 'me') { $names += $required.'9x' }
                if ($definition.mode -ceq 'gone') { $names += $required.gone }
                foreach ($name in $names) { $checks[$name] = $null }
            }
        } catch {
            $errorText += " (leg definition could not be read: $_)"
        }
        @{
            leg = "x98-$Leg"; schema = 1; checks = $checks; flakes = @()
            candidate_sha256 = $candidate; previous_sha256 = $null; steps = @{}
            rig_error = $errorText
        } | ConvertTo-Json | Set-Content -LiteralPath "$out/result.json" -Encoding ASCII
        $code = 4
    }
    $end = 'exit {0}; end {1}; seconds {2}' -f $code, (Get-Date -Format HH:mm:ss),
        [int]((Get-Date) - $started).TotalSeconds
    Write-Output $end
    Add-Content -LiteralPath "$out.log" -Encoding ASCII -Value $end
}
exit $code
