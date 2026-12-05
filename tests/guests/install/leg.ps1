param(
    [Parameter(Mandatory=$true, Position=0)][string]$Leg,
    [Alias('Print')][switch]$DryRun
)
$ErrorActionPreference = 'Stop'
$started = Get-Date
$stage = Split-Path -Parent $PSScriptRoot
$id = $env:GUESTQ_ID
if ($id -cnotmatch '^[A-Za-z0-9][A-Za-z0-9_.-]*$' -or $id.EndsWith('.')) {
    throw 'GUESTQ_ID must name a queue job'
}
$runs = Join-Path $stage 'runs'
$work = Join-Path $runs $id
$log = Join-Path $runs "$id.log"
if (-not $DryRun) { New-Item -ItemType Directory -Path $runs -Force | Out-Null }
function Say([string]$Line) {
    Write-Host $Line
    if (-not $DryRun) { Add-Content -LiteralPath $log -Value $Line -Encoding ASCII }
}
$rc = 4
try {
    $site = Get-Content -Raw -LiteralPath (Join-Path $stage 'site.json') | ConvertFrom-Json
    if (-not $site.python -or -not $site.placement -or $site.queue_machine -cne $env:GUESTQ_MACHINE) {
        throw 'site.json must match the queue machine and supply placement and Python'
    }
    $port = 0
    if (-not [int]::TryParse($env:GUESTQ_PORTBASE, [ref]$port) -or $port -lt 5900 -or $port -gt 65516) {
        throw 'Use the GUESTQ_PORTBASE assigned by guestq'
    }
    $argv = @('-B', '-I', '-u', (Join-Path $PSScriptRoot 'run_install.py'), $Leg,
              '--stage', $stage, '--port', "$port", '--work', $work)
    if ($DryRun) { $argv += '--dry-run' }
    Say ('command ' + (ConvertTo-Json -Compress -InputObject (@($site.python) + $argv)))
    $ErrorActionPreference = 'Continue'
    & $site.python @argv 2>&1 | ForEach-Object { Say "$_" }
    $rc = $LASTEXITCODE
    if ($rc -notin 0,1,4) { $rc = 4 }
} catch {
    Say $_.Exception.Message
}
Say "exit $rc; end $((Get-Date).ToString('HH:mm:ss')); seconds $([int]((Get-Date) - $started).TotalSeconds)"
exit $rc
