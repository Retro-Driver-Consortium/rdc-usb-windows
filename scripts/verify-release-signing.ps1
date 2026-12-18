[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Base,
    [Parameter(Mandatory=$true)][string]$Plan,
    [string]$SignerThumbprint
)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
# Use the release certificate named in docs/using/release-notes.md and releases/README.md.
$approvedThumbprint = "72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55"
if (-not $PSBoundParameters.ContainsKey("SignerThumbprint")) {
    $SignerThumbprint = $approvedThumbprint
}
$receipt = Get-Content -LiteralPath $Plan -Raw | ConvertFrom-Json
$paths = @($receipt.Images) + @($receipt.Catalogs | ForEach-Object { $_.Path })
if ($paths.Count -eq 0) { throw "The signing receipt is empty" }
if ($SignerThumbprint -notmatch '\A[0-9a-fA-F]{40}\z') {
    throw "An approved SHA-1 signer thumbprint is required"
}
if ($receipt.PSObject.Properties["Thumbprint"] -and $receipt.Thumbprint -ne $SignerThumbprint) {
    throw "The signing receipt differs from the approved signer thumbprint"
}
$certPath = Join-Path $Base "nt-x64\rdcutest.cer"
if (Test-Path -LiteralPath $certPath) {
    $certBytes = [IO.File]::ReadAllBytes($certPath)
    # A returned package may supply arbitrary bytes. Load only a public certificate.
    if ([Security.Cryptography.X509Certificates.X509Certificate2]::GetCertContentType($certBytes) -ne "Cert") {
        throw "The package must carry a public signing certificate"
    }
    $cert = [Security.Cryptography.X509Certificates.X509Certificate2]::new($certBytes)
    try {
        if ($cert.Thumbprint -ne $SignerThumbprint -or $cert.HasPrivateKey) {
            throw "The shipped certificate differs from the approved signer thumbprint"
        }
    } finally { $cert.Dispose() }
}

foreach ($relative in $paths) {
    $signature = Get-AuthenticodeSignature -LiteralPath (Join-Path $Base $relative)
    $untrusted = $signature.Status -eq "UnknownError" -and
        $signature.StatusMessage -like "*root certificate which is not trusted*"
    if (($signature.Status -ne "Valid" -and -not $untrusted) -or
        $signature.SignatureType -ne "Authenticode" -or
        $null -eq $signature.SignerCertificate -or
        $signature.SignerCertificate.Thumbprint -ne $SignerThumbprint) {
        throw "$relative failed Authenticode verification ($($signature.Status))"
    }
    Write-Host "$relative has a verified signature by $SignerThumbprint"
}
