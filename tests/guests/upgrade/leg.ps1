param([Parameter(Mandatory = $true)][string]$Leg, [switch]$Print)
$ErrorActionPreference = 'Stop'
$started = Get-Date
$suite = $PSScriptRoot
$stage = Split-Path -Parent $suite
$record = Get-Content -Raw -LiteralPath (Join-Path $suite 'suite.json') | ConvertFrom-Json
$definition = $record.legs | Where-Object { $_.id -ceq $Leg }
if (-not $definition) { throw "Unknown upgrade leg $Leg" }

$id = $env:GUESTQ_ID
$port = 0
if ($Print) {
    $id = 'render'
    $port = 47000
} elseif ($id -cnotmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*$' -or $id.EndsWith('.') -or
          -not [int]::TryParse($env:GUESTQ_PORTBASE, [ref]$port) -or
          $port -lt 5900 -or $port -gt 65516) {
    throw 'This leg requires its guestq job ID, port block and placement'
}
$out = Join-Path $stage "runs/$id"
$site = Join-Path $stage 'site.json'
$inputs = Join-Path $stage 'inputs'
$python = if ($Print) { '<site.python>' } else { $null }
$invoke = @('-B', '-u', (Join-Path $suite 'run_leg.py'), $Leg, '--site', $site,
            '--inputs', $inputs, '--work', $out, '--port', "$port")
if ($Print) {
    "placement $($definition.machine)"
    "$python " + (($invoke | ForEach-Object { '"' + $_ + '"' }) -join ' ')
    exit 0
}
if (Test-Path -LiteralPath $out) { throw "Run directory already exists for $id" }
New-Item -ItemType Directory -Path $out -Force | Out-Null
$code = 4
try {
    $config = Get-Content -Raw -LiteralPath $site | ConvertFrom-Json
    $placement = if ($Leg -cin $config.placement_overrides) { $config.placement } else { $definition.machine }
    if ($config.placement -cne $placement -or -not $config.queue_machine -or
        $config.queue_machine -cne $env:GUESTQ_MACHINE) {
        throw 'site.json must match the leg placement and queue machine'
    }
    $python = $config.python
    $ErrorActionPreference = 'Continue'
    & $python @invoke 2>&1 | ForEach-Object {
        Write-Output "$_"
        Add-Content -LiteralPath "$out.log" -Encoding ASCII -Value "$_"
    }
    if ($LASTEXITCODE -in 0, 1, 4) { $code = [int]$LASTEXITCODE }
} catch {
    Add-Content -LiteralPath "$out.log" -Encoding ASCII -Value "RIG $_"
} finally {
    if (-not (Test-Path -LiteralPath "$out/result.json")) {
        @{
            leg = $Leg; schema = 1; checks = @{}; flakes = @()
            candidate_sha256 = $null; previous_sha256 = $null; steps = @{}
            rig_error = 'Runner did not return result.json'
        } | ConvertTo-Json | Set-Content -LiteralPath "$out/result.json" -Encoding ASCII
        $code = 4
    }
    $end = 'exit {0}; end {1}; seconds {2}' -f $code, (Get-Date -Format HH:mm:ss),
        [int]((Get-Date) - $started).TotalSeconds
    Write-Output $end
    Add-Content -LiteralPath "$out.log" -Encoding ASCII -Value $end
}
exit $code
