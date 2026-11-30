# check-keys.ps1 - the key check: no private key reaches a tracked file, a
# package or a log (roadmap task 8.6; AGENTS.md, "What not to do"; design
# record 0049, section 2, item 2).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-keys.ps1
#       [-Root <tree>] [-Path <folder> ...]
#
# With no -Path (the build's form), it reads: every file git tracks and every
# file not yet added that .gitignore does not exclude (common.psm1,
# Get-SourceFiles), so a key is caught before it is committed; every file
# under out\, the packages, the F6 floppy images and the build's images
# among them; and every .log file under obj\, where the folders' builds
# write their logs. With -Path, every file under each folder named, as
# scripts\sign-test.ps1 reads the package it has just signed.
#
# A file fails when its name ends in .pfx, .p12, .pvk or .snk, whatever it
# holds, or when anywhere in it there is:
#   - the start of a PKCS #12 file: a SEQUENCE, the version 3, a SEQUENCE and
#     the PKCS #7 data type 1.2.840.113549.1.7.1 (RFC 7292, section 4);
#   - a PKCS #12 key bag or shrouded key bag type, 1.2.840.113549.1.12.10.1.1
#     or .2 (RFC 7292, appendix D), which a .pfx carries in clear;
#   - an unencrypted PKCS #8 RSA private key: the version 0 and the
#     rsaEncryption algorithm with NULL parameters, then the key's OCTET
#     STRING (RFC 5208, section 5; RFC 8017, appendix A.1);
#   - a PVK file's header: the magic 0xB0B5F11E, a reserved 0, the key type
#     1 or 2;
#   - a CryptoAPI private key blob: PRIVATEKEYBLOB (7), version 2, reserved
#     0, CALG_RSA_SIGN (0x2400) or CALG_RSA_KEYX (0xA400), then "RSA2";
#   - a PEM private key block, with no label or the RSA, DSA, EC, ENCRYPTED
#     or OPENSSH one (RFC 7468, sections 10 and 11);
#   - the Base64 form of a PKCS #12 file's first nine bytes with two-byte
#     lengths, as certutil -encode or a log would write it.
# The text forms are read as bytes and as UTF-16LE at both alignments: a
# PowerShell log may be written in UTF-16. A certificate (.cer), a signed
# image and a signed catalog hold public data alone and pass.
#
# What this does not see: a password; a key in a form not listed above; a
# key encrypted inside another container; anything outside the tree. The
# detector's own cases (each form made in memory, and a certificate's start
# that must not match) run first, on every invocation, so a clean scan
# proves the detector worked.
#
# Exit 0 when nothing is found, 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string[]]$Path = @()
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path

$keyExt = @(".pfx", ".p12", ".pvk", ".snk")
$latin1 = [System.Text.Encoding]::GetEncoding(28591)
$opts = [System.Text.RegularExpressions.RegexOptions]::Singleline -bor [System.Text.RegularExpressions.RegexOptions]::CultureInvariant
# DER lengths: one byte below 0x80, 0x81 and one byte, 0x82 and two, or the
# indefinite form 0x80 (BER).
$len = '(?:[\x00-\x7F]|\x80|\x81.|\x82..)'
$binary = @(
    @{ What = "the start of a PKCS #12 file"; Re = New-Object System.Text.RegularExpressions.Regex ('\x30' + $len + '\x02\x01\x03\x30' + $len + '\x06\x09\x2A\x86\x48\x86\xF7\x0D\x01\x07\x01'), $opts },
    @{ What = "a PKCS #12 key bag type"; Re = New-Object System.Text.RegularExpressions.Regex '\x06\x0B\x2A\x86\x48\x86\xF7\x0D\x01\x0C\x0A\x01[\x01\x02]', $opts },
    @{ What = "an unencrypted PKCS #8 RSA private key"; Re = New-Object System.Text.RegularExpressions.Regex '\x02\x01\x00\x30\x0D\x06\x09\x2A\x86\x48\x86\xF7\x0D\x01\x01\x01\x05\x00\x04[\x81\x82]', $opts },
    @{ What = "a PVK file header"; Re = New-Object System.Text.RegularExpressions.Regex '\x1E\xF1\xB5\xB0\x00\x00\x00\x00[\x01\x02]\x00\x00\x00', $opts },
    @{ What = "a CryptoAPI private key blob"; Re = New-Object System.Text.RegularExpressions.Regex '\x07\x02\x00\x00\x00[\x24\xA4]\x00\x00RSA2', $opts }
)
$text = @(
    @{ What = "a PEM private key block"; Re = New-Object System.Text.RegularExpressions.Regex '-----BEGIN (?:RSA |DSA |EC |ENCRYPTED |OPENSSH )?PRIVATE KEY-----', $opts },
    @{ What = "a Base64 PKCS #12 file"; Re = New-Object System.Text.RegularExpressions.Regex 'MII[A-Za-z0-9+/]{2}[AQgw]IBAzCC', $opts }
)

function Find-Key {
    # What the bytes hold of the forms above, by name; empty when nothing.
    param([byte[]]$Bytes)
    $found = @()
    $s = $latin1.GetString($Bytes)
    foreach ($p in $binary) { if ($p.Re.IsMatch($s)) { $found += $p.What } }
    $views = @($s)
    if ($Bytes.Length -ge 2) {
        $views += [System.Text.Encoding]::Unicode.GetString($Bytes, 0, $Bytes.Length - ($Bytes.Length % 2))
        $views += [System.Text.Encoding]::Unicode.GetString($Bytes, 1, ($Bytes.Length - 1) - (($Bytes.Length - 1) % 2))
    }
    foreach ($p in $text) {
        foreach ($v in $views) { if ($p.Re.IsMatch($v)) { $found += $p.What; break } }
    }
    return ,$found
}

# ---- the detector's own cases ----------------------------------------------------

function ConvertFrom-Hex([string]$Hex) {
    $h = $Hex -replace '\s', ''
    $b = New-Object byte[] ($h.Length / 2)
    for ($i = 0; $i -lt $b.Length; $i++) { $b[$i] = [Convert]::ToByte($h.Substring(2 * $i, 2), 16) }
    return ,$b
}

function Join-Bytes([byte[][]]$Parts) {
    $l = New-Object System.Collections.Generic.List[byte]
    foreach ($p in $Parts) { $l.AddRange($p) }
    return ,$l.ToArray()
}

$pad = ConvertFrom-Hex "4D5A9000 03000000 04000000 FFFF0000"
$pfxHead = ConvertFrom-Hex "30820A1B 020103 30820A10 06092A864886F70D010701 A0820A01"
$cases = @(
    @{ Name = "PKCS #12 start"; Bytes = (Join-Bytes @($pad, $pfxHead, $pad)); Want = "the start of a PKCS #12 file" },
    @{ Name = "PKCS #12 start, one-byte lengths"; Bytes = (Join-Bytes @($pad, (ConvertFrom-Hex "3070 020103 3069 06092A864886F70D010701"))); Want = "the start of a PKCS #12 file" },
    @{ Name = "shrouded key bag"; Bytes = (Join-Bytes @($pad, (ConvertFrom-Hex "060B2A864886F70D010C0A0102"))); Want = "a PKCS #12 key bag type" },
    @{ Name = "PKCS #8 RSA key"; Bytes = (Join-Bytes @($pad, (ConvertFrom-Hex "308204BD 020100 300D06092A864886F70D0101010500 048204A7"))); Want = "an unencrypted PKCS #8 RSA private key" },
    @{ Name = "PVK header"; Bytes = (ConvertFrom-Hex "1EF1B5B0 00000000 02000000 00000000"); Want = "a PVK file header" },
    @{ Name = "CryptoAPI key blob"; Bytes = (Join-Bytes @($pad, (ConvertFrom-Hex "07020000 00240000"), $latin1.GetBytes("RSA2"))); Want = "a CryptoAPI private key blob" },
    @{ Name = "PEM block"; Bytes = $latin1.GetBytes("x`r`n-----BEGIN " + "PRIVATE KEY-----`r`n"); Want = "a PEM private key block" },
    @{ Name = "PEM block, UTF-16LE, odd offset"; Bytes = (Join-Bytes @((ConvertFrom-Hex "41"), [System.Text.Encoding]::Unicode.GetBytes("-----BEGIN RSA " + "PRIVATE KEY-----"))); Want = "a PEM private key block" },
    @{ Name = "Base64 PKCS #12"; Bytes = $latin1.GetBytes("log: " + [Convert]::ToBase64String($pfxHead) + "`r`n"); Want = "a Base64 PKCS #12 file" },
    # A certificate's start (SEQUENCE, SEQUENCE, [0] version 2) and a
    # PKCS #7 signed-data type, as a signed image or catalog carries: neither
    # is a key.
    @{ Name = "certificate and signed data"; Bytes = (Join-Bytes @($pad, (ConvertFrom-Hex "308203A1 30820289 A0030201 02 06092A864886F70D010702 020101"))); Want = "" }
)
$selfFail = 0
foreach ($c in $cases) {
    $f = Find-Key $c.Bytes
    $ok = if ($c.Want -eq "") { $f.Count -eq 0 } else { $f -contains $c.Want }
    if (-not $ok) { Write-Err "key check: the detector's case '$($c.Name)' gave [$($f -join ', ')], not [$($c.Want)]"; $selfFail++ }
}
if ($selfFail -ne 0) { Write-Err "key check: the detector's own cases failed, so a clean scan would prove nothing"; exit 1 }

# ---- what is read ------------------------------------------------------------------

$files = New-Object System.Collections.Generic.List[string]
if ($Path.Count -eq 0) {
    try {
        foreach ($rel in (Get-SourceFiles $Root)) { $files.Add((Join-Path $Root ($rel -replace '/', '\'))) }
    } catch {
        Write-Err "key check: $($_.Exception.Message); the tracked files could not be listed"
        exit 1
    }
    $out = Join-Path $Root "out"
    if (Test-Path -LiteralPath $out -PathType Container) {
        foreach ($f in (Get-ChildItem -LiteralPath $out -Recurse -File -Force)) { $files.Add($f.FullName) }
    }
    $obj = Join-Path $Root "obj"
    if (Test-Path -LiteralPath $obj -PathType Container) {
        foreach ($f in (Get-ChildItem -LiteralPath $obj -Recurse -File -Force -Filter "*.log")) { $files.Add($f.FullName) }
    }
} else {
    foreach ($p in $Path) {
        if (-not (Test-Path -LiteralPath $p -PathType Container)) { Write-Err "key check: no folder $p"; exit 1 }
        foreach ($f in (Get-ChildItem -LiteralPath $p -Recurse -File -Force)) { $files.Add($f.FullName) }
    }
}

$seen = @{}
$bad = 0
$read = 0
foreach ($f in $files) {
    $k = $f.ToLowerInvariant()
    if ($seen.ContainsKey($k)) { continue }
    $seen[$k] = $true
    $read++
    $why = @()
    if ($keyExt -contains ([System.IO.Path]::GetExtension($f).ToLowerInvariant())) { $why += "a key file's name" }
    $found = Find-Key ([System.IO.File]::ReadAllBytes($f))
    foreach ($w in $found) { $why += $w }
    if ($why.Count -gt 0) {
        $shown = if ($f.StartsWith($Root + "\", [System.StringComparison]::OrdinalIgnoreCase)) { $f.Substring($Root.Length + 1) } else { $f }
        Write-Err "key check: $shown holds $($why -join ', ')"
        $bad++
    }
}
if ($bad -ne 0) {
    Write-Err "key check: $bad of $read file(s) hold key material or a key file's name; a signing key may reach no tracked file, package or log (AGENTS.md, What not to do)"
    exit 1
}
Write-Ok "key check: $read file(s) read, no private key and no key file ($($cases.Count) detector cases passed)"
exit 0
