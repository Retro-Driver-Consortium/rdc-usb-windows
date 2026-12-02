# make-package.ps1 - the driver package the rdcuxhci guest readings install
# (tests/guests/rdcu-nt/README.md), made from one build's output.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File make-package.ps1
#       -Build <out\wdm folder> -Flavour release|qemu -Out <folder> -Wdk <WDK 7.1 folder>
#       [-UasDir <out\basic\uas folder>]
#
# -UasDir adds the amd64 UAS INF and image and signs them with the same key
# through rdcuas.cat, for the installer guest package.
#
# For each architecture, <Out>\<arch>\ gets the build's rdcuxhci.inf and
# rdcuxhci.sys as they are (x86: and the helper rdcuhlpr.sys), and
# rdcuxhci.cat, made with WDK 7.1's MakeCat over those files. The amd64 image also
# carries an embedded signature: 64-bit Vista and later load a kernel
# driver only when it is signed, and in test-signing mode accept a test
# signature. Both catalogs and the amd64 image are signed with a throwaway
# certificate made here for this package alone: a self-signed code-signing
# certificate, SHA-1 (Vista and 7 without later updates read no SHA-256
# signature), made in the current user's store, used once by WDK 7.1's
# SignTool from that store, and then deleted with its private key, and the
# public copy New-SelfSignedCertificate puts in the intermediate CA store
# deleted too, by its thumbprint (no other certificate is touched). Only its
# public half is kept, as <Out>\rdcutest.cer, which the guest adds to its
# Root and TrustedPublisher stores. No key is written to a file, and none is
# kept. The x86 image is left unsigned: 32-bit Windows loads it unsigned.
#
# The build's own output is only read. Exit 0 when the package is made.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Build,
    [Parameter(Mandatory = $true)][ValidateSet("release", "qemu")][string]$Flavour,
    [Parameter(Mandatory = $true)][string]$Out,
    [Parameter(Mandatory = $true)][string]$Wdk,
    [string]$UasDir = ""
)

$ErrorActionPreference = "Stop"
foreach ($arch in @("x86", "amd64")) {
    $pending = Join-Path $Build "$arch\$Flavour\rdcuxhci.pending"
    if (Test-Path -LiteralPath $pending) {
        throw "$arch ${Flavour}: xHCI output has a pending rebuild ($pending); rebuild before packaging"
    }
}
Import-Module (Join-Path $PSScriptRoot "..\..\..\scripts\common.psm1") -Force
$makecat = Get-Wdk71MakeCat -Wdk $Wdk
$signtool = [IO.Path]::Combine((Split-Path -Parent $makecat), "SignTool.exe")
foreach ($t in @($makecat, $signtool)) {
    if (-not (Test-Path -LiteralPath $t -PathType Leaf)) { throw "not found: $t" }
}
if ($UasDir -ne "") {
    foreach ($f in @("rdcuas.inf", "amd64\rdcuas.sys")) {
        if (-not (Test-Path -LiteralPath (Join-Path $UasDir $f) -PathType Leaf)) {
            throw "the UAS build has no $UasDir\$f"
        }
    }
}
if (Test-Path -LiteralPath $Out) { throw "$Out exists already: a package is made into a new folder" }
New-Item -ItemType Directory -Path $Out | Out-Null
$Out = (Resolve-Path -LiteralPath $Out).Path

# The systems each catalog is for, as the catalog's OSAttr (2 = NT; 5.0
# 2000, 5.1 XP, 5.2 XP x64 and Server 2003, 6.0 Vista, 6.1 7, 6.2 8, 6.3
# 8.1, 10.0 Windows 10).
$osattr = @{ "x86" = "2:5.0,2:5.1,2:6.0,2:6.1,2:6.2,2:6.3,2:10.0";
             "amd64" = "2:5.2,2:6.0,2:6.1,2:6.2,2:6.3,2:10.0" }

# New-SelfSignedCertificate puts the certificate in the current user's My
# store and a public copy in the intermediate CA store. Both are removed at
# the end by the thumbprint it returns, each only where that thumbprint was
# not there before, so no other certificate is touched.
$myBefore = @(Get-ChildItem Cert:\CurrentUser\My | ForEach-Object { $_.Thumbprint })
$caBefore = @(Get-ChildItem Cert:\CurrentUser\CA | ForEach-Object { $_.Thumbprint })
$cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject "CN=rdcu-nt guest reading throwaway test certificate" `
    -KeyAlgorithm RSA -KeyLength 2048 -HashAlgorithm SHA1 -KeySpec Signature `
    -Provider "Microsoft Enhanced Cryptographic Provider v1.0" -KeyExportPolicy NonExportable `
    -CertStoreLocation Cert:\CurrentUser\My -NotBefore (Get-Date).AddYears(-3) -NotAfter (Get-Date).AddYears(2)
$thumb = $cert.Thumbprint
try {
    function Sign([string]$Path) {
        $o = & $signtool sign /q /s My /sha1 $thumb /fd sha1 $Path 2>&1 | Out-String
        if ($LASTEXITCODE -ne 0) { throw "SignTool could not sign ${Path}: $o" }
    }
    function Sign-Catalog([string]$Dir, [string]$Stem, [string[]]$Files, [string]$Systems) {
        $cdf = @("[CatalogHeader]", "Name=$Stem.cat", "PublicVersion=0x0000001", "EncodingType=0x00010001",
                 "CATATTR1=0x10010001:OSAttr:$Systems", "[CatalogFiles]")
        foreach ($f in $Files) { $cdf += @("<HASH>$f=$f", "<HASH>${f}ATTR1=0x10010001:File:$f") }
        [IO.File]::WriteAllLines((Join-Path $Dir "$Stem.cdf"), [string[]]$cdf, [Text.Encoding]::ASCII)
        Push-Location -LiteralPath $Dir
        try {
            $o = & $makecat -v "$Stem.cdf" 2>&1 | Out-String
            if ($LASTEXITCODE -ne 0 -or -not (Test-Path "$Stem.cat")) { throw "MakeCat failed in ${Dir}: $o" }
        } finally { Pop-Location }
        Remove-Item -LiteralPath (Join-Path $Dir "$Stem.cdf")
        Sign (Join-Path $Dir "$Stem.cat")
    }
    foreach ($arch in @("x86", "amd64")) {
        $src = Join-Path $Build "$arch\$Flavour"
        $dst = Join-Path $Out $arch
        New-Item -ItemType Directory -Path $dst | Out-Null
        # The x86 package also carries the helper rdcuhlpr.sys, which the
        # 32-bit INF names (src/wdm/hlpr/README.md); the amd64 build has none.
        $files = @("rdcuxhci.inf", "rdcuxhci.sys")
        if ($arch -eq "x86") { $files += "rdcuhlpr.sys" }
        foreach ($f in $files) {
            if (-not (Test-Path -LiteralPath (Join-Path $src $f))) { throw "the build has no $src\$f" }
            Copy-Item -LiteralPath (Join-Path $src $f) -Destination (Join-Path $dst $f)
        }
        if ($arch -eq "amd64") { Sign (Join-Path $dst "rdcuxhci.sys") }
        Sign-Catalog $dst "rdcuxhci" $files $osattr[$arch]
    }
    if ($UasDir -ne "") {
        $dst = Join-Path $Out "amd64"
        Copy-Item -LiteralPath (Join-Path $UasDir "rdcuas.inf") -Destination $dst
        Copy-Item -LiteralPath (Join-Path $UasDir "amd64\rdcuas.sys") -Destination $dst
        Sign (Join-Path $dst "rdcuas.sys")
        Sign-Catalog $dst "rdcuas" @("rdcuas.inf", "rdcuas.sys") $osattr["amd64"]
    }
    Export-Certificate -Cert $cert -FilePath (Join-Path $Out "rdcutest.cer") -Type CERT | Out-Null
} finally {
    if ($caBefore -notcontains $thumb -and (Test-Path -LiteralPath ("Cert:\CurrentUser\CA\" + $thumb))) {
        Remove-Item -LiteralPath ("Cert:\CurrentUser\CA\" + $thumb)
    }
    if ($myBefore -notcontains $thumb) { Remove-Item -LiteralPath ("Cert:\CurrentUser\My\" + $thumb) -DeleteKey }
}
foreach ($s in @("My", "CA")) {
    if (Test-Path -LiteralPath ("Cert:\CurrentUser\$s\" + $thumb)) { throw "the throwaway certificate is still in the store $s" }
}

$lines = @("package of $Build, flavour $Flavour", "throwaway certificate thumbprint $thumb (deleted with its key)")
foreach ($f in Get-ChildItem -LiteralPath $Out -Recurse -File) {
    $lines += ("{0}  {1}  {2}" -f (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLower(),
               $f.Length, $f.FullName.Substring($Out.Length + 1))
}
[System.IO.File]::WriteAllLines((Join-Path $Out "PACKAGE.TXT"), [string[]]$lines, (New-Object System.Text.ASCIIEncoding))
$lines | ForEach-Object { Write-Host $_ }
exit 0
