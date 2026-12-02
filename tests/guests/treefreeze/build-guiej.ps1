param([string]$Msvc6 = $env:RDCU_MSVC6)
$ErrorActionPreference = 'Stop'
if (!$Msvc6) {
    $setting = Get-Content -LiteralPath 'E:/rdc-usb-scratch/postsplit/build-env.txt' |
        Where-Object { $_ -like 'RDCU_MSVC6=*' } | Select-Object -First 1
    $Msvc6 = $setting -replace '^RDCU_MSVC6=', ''
}
$kit = (Resolve-Path -LiteralPath $Msvc6).Path
$vc = Join-Path $kit VC98
$env:PATH = "$vc/Bin;$kit/Common/MSDev98/Bin;$env:PATH"
$env:INCLUDE = "$vc/Include"
$env:LIB = "$vc/Lib"
$output = Join-Path $PSScriptRoot .build
New-Item -ItemType Directory -Path $output -Force | Out-Null
$env:TEMP = $output
$env:TMP = $output
Push-Location -LiteralPath $output
try {
    & "$vc/Bin/cl.exe" /nologo /W3 /WX /O1 /MT /Foguiej.obj /FeGUIEJ.EXE "$PSScriptRoot/guiej.c" user32.lib advapi32.lib /link /subsystem:console,4.0 /incremental:no
    if ($LASTEXITCODE) { throw 'GUIEJ build failed' }
    Copy-Item -LiteralPath GUIEJ.EXE -Destination $PSScriptRoot -Force
    $hash = (Get-FileHash -LiteralPath GUIEJ.EXE).Hash.ToLowerInvariant()
    # The pin stage.py checks; written only by a successful build.
    [IO.File]::WriteAllText((Join-Path $PSScriptRoot 'guiej.sha256'), "$hash`r`n")
    $hash
} finally {
    Pop-Location
}

