[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Base,
    [Parameter(Mandatory=$true)][string]$Plan
)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$receipt = Get-Content -LiteralPath $Plan -Raw | ConvertFrom-Json
$paths = @($receipt.Images) + @($receipt.Catalogs | ForEach-Object { $_.Path })
if ($paths.Count -eq 0) { throw "The signing receipt is empty" }
$cert = [Security.Cryptography.X509Certificates.X509Certificate2]::new((Join-Path $Base "nt-x64\rdcutest.cer"))
try {
    if ($cert.Thumbprint -ne $receipt.Thumbprint -or $cert.HasPrivateKey) {
        throw "The shipped certificate differs from the signing receipt"
    }
} finally { $cert.Dispose() }

foreach ($relative in $paths) {
    $signature = Get-AuthenticodeSignature -LiteralPath (Join-Path $Base $relative)
    $untrusted = $signature.Status -eq "UnknownError" -and
        $signature.StatusMessage -like "*root certificate which is not trusted*"
    if (($signature.Status -ne "Valid" -and -not $untrusted) -or
        $null -eq $signature.SignerCertificate -or
        $signature.SignerCertificate.Thumbprint -ne $receipt.Thumbprint) {
        throw "$relative failed Authenticode verification ($($signature.Status))"
    }
    Write-Host "$relative has a verified signature by $($receipt.Thumbprint)"
}
