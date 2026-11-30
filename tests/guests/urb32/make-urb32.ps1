# make-urb32.ps1 - the package of the test-only driver urb32t.sys and its
# client U32CLI.EXE (tests/guests/urb32/README.md), from build-urb32.cmd's
# output. Test scaffolding.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File make-urb32.ps1
#       -Bin <build-urb32.cmd output> -Out <folder> -Wdk <WDK 7.1 folder>
#
# For each architecture, <Out>\<arch>\ gets urb32t.inf with the DriverVer
# date written in place of the placeholder, urb32t.sys, the filter urb32f.sys
# (installed by the guest script, with no INF), U32CLI.EXE and
# urb32t.cat made over the INF and the image with WDK 7.1's MakeCat. The
# amd64 images and both catalogs are signed with a throwaway certificate, as
# tests/guests/rdcu-nt/make-package.ps1 does: self-signed, code signing,
# SHA-1, made in the current user's store, used by WDK 7.1's SignTool, then
# deleted with its private key. Only its public half is kept, as
# <Out>\urb32t.cer, which the guest adds to Root and TrustedPublisher. No
# key is written to a file, and none is kept. Exit 0 when the package is made.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Bin,
    [Parameter(Mandatory = $true)][string]$Out,
    [Parameter(Mandatory = $true)][string]$Wdk
)

$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "..\..\..\scripts\common.psm1") -Force
. (Join-Path $PSScriptRoot "..\..\..\scripts\driverver.ps1")
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "..\..\..")).Path
$makecat = Get-Wdk71MakeCat -Wdk $Wdk
$signtool = [IO.Path]::Combine((Split-Path -Parent $makecat), "SignTool.exe")
foreach ($t in @($makecat, $signtool)) {
    if (-not (Test-Path -LiteralPath $t -PathType Leaf)) { throw "not found: $t" }
}
if (Test-Path -LiteralPath $Out) { throw "$Out exists already: a package is made into a new folder" }
New-Item -ItemType Directory -Path $Out | Out-Null
$Out = (Resolve-Path -LiteralPath $Out).Path
$osattr = @{ "x86" = "2:6.0,2:6.1,2:6.2,2:6.3,2:10.0"; "amd64" = "2:6.0,2:6.1,2:6.2,2:6.3,2:10.0" }
$date = Get-DriverVerDate

$cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject "CN=urb32 guest test throwaway certificate" `
    -KeyAlgorithm RSA -KeyLength 2048 -HashAlgorithm SHA1 -KeySpec Signature `
    -Provider "Microsoft Enhanced Cryptographic Provider v1.0" -KeyExportPolicy NonExportable `
    -CertStoreLocation Cert:\CurrentUser\My -NotBefore (Get-Date).AddYears(-3) -NotAfter (Get-Date).AddYears(2)
$thumb = $cert.Thumbprint
try {
    function Sign([string]$Path) {
        $o = & $signtool sign /q /s My /sha1 $thumb /fd sha1 $Path 2>&1 | Out-String
        if ($LASTEXITCODE -ne 0) { throw "SignTool could not sign ${Path}: $o" }
    }
    foreach ($arch in @("x86", "amd64")) {
        $src = Join-Path $Bin $arch
        $dst = Join-Path $Out $arch
        New-Item -ItemType Directory -Path $dst | Out-Null
        foreach ($f in @("urb32t.sys", "urb32f.sys", "U32CLI.EXE")) {
            Copy-Item -LiteralPath (Join-Path $src $f) -Destination (Join-Path $dst $f)
        }
        $inf = [System.IO.File]::ReadAllText((Join-Path $src "urb32t.inf"))
        if (-not $inf.Contains("@DRIVERVER_DATE@")) { throw "urb32t.inf holds no placeholder" }
        [System.IO.File]::WriteAllText((Join-Path $dst "urb32t.inf"), (Set-DriverVerDate $inf $date $Root),
                                       (New-Object System.Text.ASCIIEncoding))
        if ($arch -eq "amd64") { Sign (Join-Path $dst "urb32t.sys"); Sign (Join-Path $dst "urb32f.sys") }
        $cdf = @("[CatalogHeader]", "Name=urb32t.cat", "PublicVersion=0x0000001", "EncodingType=0x00010001",
                 "CATATTR1=0x10010001:OSAttr:$($osattr[$arch])", "[CatalogFiles]")
        foreach ($f in @("urb32t.inf", "urb32t.sys")) { $cdf += @("<HASH>$f=$f", "<HASH>${f}ATTR1=0x10010001:File:$f") }
        [System.IO.File]::WriteAllLines((Join-Path $dst "urb32t.cdf"), [string[]]$cdf, (New-Object System.Text.ASCIIEncoding))
        Push-Location -LiteralPath $dst
        try {
            $o = & $makecat -v urb32t.cdf 2>&1 | Out-String
            if ($LASTEXITCODE -ne 0 -or -not (Test-Path urb32t.cat)) { throw "MakeCat failed in ${dst}: $o" }
        } finally { Pop-Location }
        Remove-Item -LiteralPath (Join-Path $dst "urb32t.cdf")
        Sign (Join-Path $dst "urb32t.cat")
    }
    Export-Certificate -Cert $cert -FilePath (Join-Path $Out "urb32t.cer") -Type CERT | Out-Null
} finally {
    Remove-Item -LiteralPath ("Cert:\CurrentUser\My\" + $thumb) -DeleteKey
}
if (Test-Path -LiteralPath ("Cert:\CurrentUser\My\" + $thumb)) { throw "the throwaway certificate is still in the store" }

$lines = @("urb32 test package of $Bin", "throwaway certificate thumbprint $thumb (deleted with its key)")
foreach ($f in Get-ChildItem -LiteralPath $Out -Recurse -File) {
    $lines += ("{0}  {1}  {2}" -f (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLower(),
               $f.Length, $f.FullName.Substring($Out.Length + 1))
}
[System.IO.File]::WriteAllLines((Join-Path $Out "PACKAGE.TXT"), [string[]]$lines, (New-Object System.Text.ASCIIEncoding))
$lines | ForEach-Object { Write-Host $_ }
exit 0
