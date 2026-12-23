# sign-test.ps1 - the 64-bit package's test signature (roadmap task 8.6;
# design record 0012, section 5), made with this project's test key:
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\sign-test.ps1
#       -Package <out\pkg\<flavour>> [-Pfx <file>] [-PasswordFile <file>]
#       [-Wdk <WDK 7.1 folder>] [-Release]
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\sign-test.ps1
#       -Create [-Pfx <file>] [-PasswordFile <file>]
#
# The key. This project's test certificate and its key are kept in one
# password-protected .pfx file outside the repository, as xHCI98 keeps its
# own (maintainers; roadmap question 127): -Pfx names it, else the
# environment variable RDCU_TESTSIGN_PFX. A path that resolves inside this
# repository is refused, ignored by git or not, so the key can never be
# committed: the .pfx (for -Create, its folder) and the repository root are
# compared where the filesystem resolves them, through junctions, links and
# drive or UNC aliases, a path that cannot be resolved is refused, and so is
# a .pfx with a second hard link. Keep it off a synchronised folder too. The password is read at run time from the
# console (Read-Host -AsSecureString), never echoed, written, logged or
# passed on a command line, and asked again at every run.
#
# -PasswordFile <file> (roadmap questions 1344 and 1345; design record 0012,
# section 5): the password is read from that file instead of the console,
# for this project's test key only, so that a signing run needs no one at
# the console. Release signing never uses it: how a release is signed is the
# maintainers' own step, by hand, and this script signs no release. The file
# is the caller's, made before the run (for -Create too: the script never
# writes it); it holds the password as printable ASCII on its first line,
# with an optional line end after it, and nothing else. It is held to the
# .pfx's rules: resolved where the filesystem resolves it and refused when
# that lies inside this repository, when it cannot be resolved, when it is
# not a file, or when it has a second hard link; and it may be neither the
# .pfx nor the .cer, by name or, where they are there, by the object each
# is. It is opened when the password is needed, shared for reading alone,
# the handle checked to be the object those checks were made on (by the
# identity read when its name was resolved) with one link, and closed once
# read. It is read unbuffered into one buffer of the script's own, at most 1024
# bytes, its bytes put into a SecureString one by one, and that buffer
# zeroed; the password is never made a managed string, never written to
# the output, a log or a transcript, and passed on no command line; an error
# about the file names the file, never what it holds. -Create reads it once,
# where the console asks twice. Without -PasswordFile the console asks, as
# above.
#
# -Create makes the .pfx: a self-signed code-signing certificate, subject
# "CN=rdc-usb drivers - test signing (not trusted)" (maintainers; roadmap
# question 125), RSA 2048 with a SHA-1 signature (Vista and 7 without later
# updates read no SHA-256 signature), made by Windows in the current user's
# certificate store, exported to the .pfx under the password, asked twice,
# and then deleted from the store with its key. It refuses to write over a
# .pfx that is there: a second key would make the packages signed with the
# first unverifiable against its certificate. The certificate's public half
# is written beside it as <name>.cer. The thumbprint, which is not secret,
# is printed.
#
# Signing (design record 0049, section 2, item 1). What is signed is what
# the package's own INFs say, in <Package>\nt-x64\ and in every folder below
# it: every .sys gets an embedded signature first (64-bit Vista and later
# load a kernel driver only with one), with WDK 7.1's SignTool, SHA-1; then
# in each folder every .inf and .inx is read, and the catalog it names
# ([Version] CatalogFile.NTamd64, else CatalogFile.NT, else CatalogFile) is
# made there with WDK 7.1's MakeCat over that INF and every file its
# [SourceDisksFiles] and [SourceDisksFiles.amd64] name, and signed. An INF
# that names no catalog gets none, and is said so (the INF-only packages,
# roadmap question 182). The signed function-drivers release already
# supplies USBDRV\audio\nt-x64 and USBDRV\serial\nt-x64 whole, so they are
# outside this signing plan.
# For ordinary packages, RDCU_DRIVERVER_DATE
# (MM/dd/yyyy) sets each unsigned catalog's ThisUpdate to midnight UTC
# before signing, using RDCU_PYTHON or python and stamp-catalog-date.py.
# -Release requires that date. Before anything is signed it stops where a named
# file is not in the INF's own folder, where [SourceDisksNames] gives a path
# or [SourceDisksFiles] a subfolder, where a catalog name is not a plain
# .cat name, where two INFs of one folder name one catalog, and where a .cat
# in the tree is named by no INF there; rdcuxhci.inf and rdcuxhci.sys must
# be in nt-x64\. Today's nt-x64\ gives rdcuxhci.sys signed and rdcuxhci.cat
# over rdcuxhci.inf and rdcuxhci.sys, as before. It writes the certificate's
# public half as nt-x64\rdcutest.cer, which a machine in test-signing mode
# adds to its Root and TrustedPublisher stores. The pinned UAS, gamepad,
# MIDI, audio and serial sets retain their function-driver signatures and
# shared certificate. At the end it runs the key
# check (scripts\check-keys.ps1 -Path) over the package. For the
# signing, the .pfx is read first without touching the store (it must hold
# one certificate with its private key and nothing else, and that
# certificate must not be in the current user's store already); then it is
# imported into the current user's store, not exportable, SignTool reaches
# it there by its thumbprint, and that certificate alone is deleted from the
# store with its key when the script ends, signed or not, Ctrl+C included.
# -Create likewise removes only the certificate it made, by the thumbprint
# New-SelfSignedCertificate returned, from My and from the intermediate CA
# store, and writes both files with -NoClobber. Base packaging creates the
# X64 floppy from the separate ready folder signed with -BootX64.
#
# This is a test signature only: Windows loads the package on 64-bit Vista
# and later only in test-signing mode (bcdedit /set testsigning on) with the
# certificate in its Root and TrustedPublisher stores. It is not a release
# signature, and no real signing key is used or looked for.
#
# Exit 0 when the .pfx is made or the folder signed; 1 otherwise.

[CmdletBinding()]
param(
    [string]$Package = "",
    [string]$Pfx = "",
    [string]$PasswordFile = "",
    [switch]$Create,
    [string]$Wdk = "",
    [switch]$BootX64,
    [switch]$Release,
    [string]$CutPlan = "",
    [Security.SecureString]$ReleasePassword,
    [string]$ReleaseCertificate = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force

if ($CutPlan -and (-not $Release -or $Create -or $BootX64)) {
    throw "-CutPlan requires -Release and a Windows package"
}
if ($ReleasePassword -or $ReleaseCertificate) {
    if (-not $CutPlan -or -not $ReleasePassword -or -not $ReleaseCertificate -or $PasswordFile) {
        throw "Release signing requires the cut plan, secure password and public certificate"
    }
}
$catalogDay = ""
if ($Release -and [string]::IsNullOrEmpty($env:RDCU_DRIVERVER_DATE)) {
    Write-Err "-Release requires RDCU_DRIVERVER_DATE (MM/dd/yyyy)"
    exit 1
}
if (-not $BootX64 -and -not $Create) {
    . (Join-Path $PSScriptRoot "driverver.ps1")
    try {
        $classPin = Get-ClassCommit (Split-Path -Parent $PSScriptRoot)
        if ($Release) { Assert-ClassReleasePin $classPin }
        $fdFiles = Get-ClassReleaseFiles $classPin
    } catch {
        Write-Err $_.Exception.Message
        exit 1
    }
}
if (-not $BootX64 -and -not $Create -and $env:RDCU_DRIVERVER_DATE) {
    $releaseDay = Get-PinnedReleaseDay
    if ($releaseDay.Year -lt 1950 -or $releaseDay.Year -gt 2049) {
        throw "RDCU_DRIVERVER_DATE is outside the CTL UTCTime range (1950 through 2049)"
    }
    $catalogDay = $releaseDay.ToString("yyyy-MM-dd", [Globalization.CultureInfo]::InvariantCulture)
    $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
    $catalogStamper = Join-Path $PSScriptRoot "stamp-catalog-date.py"
    if (-not (Get-Command $python -CommandType Application -ErrorAction SilentlyContinue) -or
        -not (Test-Path -LiteralPath $catalogStamper -PathType Leaf)) {
        throw "Python and stamp-catalog-date.py are required to stamp the unsigned catalog date"
    }
}

$subject = "CN=rdc-usb drivers - test signing (not trusted)"
$myStore = "Cert:\CurrentUser\My"

# ---- where the key is: filesystem-resolved, outside the repository -----------------
#
# A path is compared by where the filesystem resolves it, not by its
# spelling: GetFinalPathNameByHandle follows junctions, symbolic links,
# mapped drives, UNC and device-path aliases to the one name the volume
# gives the object. The existing .pfx is resolved, or for -Create the folder
# it is to be made in; the repository root is resolved the same way. A path
# that cannot be opened and resolved is refused, and so is a .pfx with a
# second hard link, whose other name may lie inside the repository.

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;
public static class RdcuFinalPath {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern SafeFileHandle CreateFileW(string name, uint access, uint share, IntPtr sa, uint disposition, uint flags, IntPtr template);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern uint GetFinalPathNameByHandleW(SafeFileHandle h, StringBuilder buf, uint len, uint flags);
    [StructLayout(LayoutKind.Sequential)]
    struct BY_HANDLE_FILE_INFORMATION {
        public uint Attributes; public uint CreatedLow, CreatedHigh, AccessedLow, AccessedHigh, WrittenLow, WrittenHigh;
        public uint VolumeSerial; public uint SizeHigh; public uint SizeLow; public uint Links;
        public uint IndexHigh; public uint IndexLow;
    }
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool GetFileInformationByHandle(SafeFileHandle h, out BY_HANDLE_FILE_INFORMATION info);
    // The final path of an existing file or folder, or null; links is its hard-link count.
    public static string Resolve(string path, out uint links) {
        string id;
        return Resolve(path, out links, out id);
    }
    // The same, with the identity (volume serial number and file index) read
    // from the same handle, so that the name, the link count and the identity
    // are of one object.
    public static string Resolve(string path, out uint links, out string id) {
        links = 0;
        id = null;
        // 0x02000000 FILE_FLAG_BACKUP_SEMANTICS, so a folder opens too; share read, write, delete; OPEN_EXISTING.
        using (SafeFileHandle h = CreateFileW(path, 0, 7, IntPtr.Zero, 3, 0x02000000, IntPtr.Zero)) {
            if (h.IsInvalid) return null;
            StringBuilder b = new StringBuilder(32768);
            uint n = GetFinalPathNameByHandleW(h, b, (uint)b.Capacity, 0);
            if (n == 0 || n >= b.Capacity) return null;
            BY_HANDLE_FILE_INFORMATION info;
            if (!GetFileInformationByHandle(h, out info)) return null;
            links = info.Links;
            id = info.VolumeSerial.ToString("X8") + ":" + info.IndexHigh.ToString("X8") + info.IndexLow.ToString("X8");
            string s = b.ToString();
            if (s.StartsWith(@"\\?\UNC\")) return @"\\" + s.Substring(8);
            if (s.StartsWith(@"\\?\")) return s.Substring(4);
            return s;
        }
    }
    // The volume serial number and file index of an existing file or folder,
    // which name the object whatever path reached it, or null.
    public static string Identity(string path) {
        using (SafeFileHandle h = CreateFileW(path, 0, 7, IntPtr.Zero, 3, 0x02000000, IntPtr.Zero)) {
            if (h.IsInvalid) return null;
            BY_HANDLE_FILE_INFORMATION info;
            if (!GetFileInformationByHandle(h, out info)) return null;
            return info.VolumeSerial.ToString("X8") + ":" + info.IndexHigh.ToString("X8") + info.IndexLow.ToString("X8");
        }
    }
    // The same identity, and the hard-link count, of a handle already open.
    public static string HandleIdentity(SafeFileHandle h, out uint links) {
        links = 0;
        BY_HANDLE_FILE_INFORMATION info;
        if (h == null || h.IsInvalid || !GetFileInformationByHandle(h, out info)) return null;
        links = info.Links;
        return info.VolumeSerial.ToString("X8") + ":" + info.IndexHigh.ToString("X8") + info.IndexLow.ToString("X8");
    }
}
"@

function Resolve-Final([string]$Path) {
    $links = [uint32]0
    $id = $null
    $r = [RdcuFinalPath]::Resolve($Path, [ref]$links, [ref]$id)
    return @{ Path = $r; Links = $links; Id = $id }
}

function Test-Inside([string]$Final, [string]$Root) {
    # Inside when the resolved path lies under the resolved root, or when the
    # folder it is in, or any folder above that, is the root's own folder by
    # identity (a share of the local disk, as \\localhost\E$\..., resolves
    # to its UNC name, but its folders are the same objects). A folder on the
    # way up that cannot be opened counts as inside: what cannot be resolved
    # is refused.
    $f = $Final.TrimEnd("\") + "\"
    $r = $Root.TrimEnd("\") + "\"
    if ($f.StartsWith($r, [System.StringComparison]::OrdinalIgnoreCase)) { return $true }
    $rootId = [RdcuFinalPath]::Identity($Root)
    if ($null -eq $rootId) { return $true }
    $d = $Final
    while ($true) {
        $id = [RdcuFinalPath]::Identity($d)
        if ($null -eq $id -or $id -eq $rootId) { return $true }
        $up = Split-Path -Parent $d
        if ([string]::IsNullOrEmpty($up) -or $up -eq $d) { return $false }
        $d = $up
    }
}

if ($Pfx -eq "" -and $env:RDCU_TESTSIGN_PFX) { $Pfx = $env:RDCU_TESTSIGN_PFX }
if ($Pfx -eq "") { Write-Err "no test key named: give -Pfx <file> or set RDCU_TESTSIGN_PFX (a .pfx outside this repository; -Create makes one)"; exit 1 }
if (-not [System.IO.Path]::IsPathRooted($Pfx)) { $Pfx = Join-Path (Get-Location).Path $Pfx }
$Pfx = [System.IO.Path]::GetFullPath($Pfx)
$repoFinal = (Resolve-Final (Get-RepoRoot)).Path
if ($null -eq $repoFinal) { Write-Err "the repository's own folder could not be resolved"; exit 1 }

if ($Create) {
    $leaf = Split-Path -Leaf $Pfx
    $parent = Resolve-Final (Split-Path -Parent $Pfx)
    if ($null -eq $parent.Path) { Write-Err "the folder of $Pfx does not exist or could not be resolved"; exit 1 }
    if (Test-Inside $parent.Path $repoFinal) { Write-Err "the test key must be outside this repository; $Pfx resolves into it ($($parent.Path))"; exit 1 }
    $Pfx = Join-Path $parent.Path $leaf
} else {
    $r = Resolve-Final $Pfx
    if ($null -eq $r.Path) { Write-Err "no test key at $Pfx, or it could not be resolved (-Create makes one)"; exit 1 }
    if (Test-Inside $r.Path $repoFinal) { Write-Err "the test key must be outside this repository; $Pfx resolves into it ($($r.Path))"; exit 1 }
    if ($r.Links -ne 1) { Write-Err "$Pfx has $($r.Links) hard links; keep the test key in a file with one name"; exit 1 }
    $Pfx = $r.Path
}

# The password file, for the test key alone, held to the .pfx's rules.
if ($PasswordFile -ne "") {
    if (-not [System.IO.Path]::IsPathRooted($PasswordFile)) { $PasswordFile = Join-Path (Get-Location).Path $PasswordFile }
    $PasswordFile = [System.IO.Path]::GetFullPath($PasswordFile)
    $r = Resolve-Final $PasswordFile
    if ($null -eq $r.Path) { Write-Err "no password file at $PasswordFile, or it could not be resolved (the caller makes it; the script never writes it)"; exit 1 }
    if (-not (Test-Path -LiteralPath $r.Path -PathType Leaf)) { Write-Err "$PasswordFile is not a file"; exit 1 }
    if (Test-Inside $r.Path $repoFinal) { Write-Err "the password file must be outside this repository; $PasswordFile resolves into it ($($r.Path))"; exit 1 }
    if ($r.Links -ne 1) { Write-Err "$PasswordFile has $($r.Links) hard links; keep the password file in a file with one name"; exit 1 }
    $PasswordFile = $r.Path
    # The object those checks were made on, by the identity read from the
    # same handle that resolved its name: the file read later must be it.
    $script:pwId = $r.Id
    if ($null -eq $script:pwId) { Write-Err "$PasswordFile could not be resolved"; exit 1 }
    # Neither the .pfx nor its .cer, by name and, where either is there, by
    # the object it is (a link or another name of the same file included).
    foreach ($k in @($Pfx, [System.IO.Path]::ChangeExtension($Pfx, ".cer"))) {
        $same = [string]::Equals($PasswordFile, $k, [System.StringComparison]::OrdinalIgnoreCase)
        if (-not $same -and (Test-Path -LiteralPath $k)) {
            $kId = [RdcuFinalPath]::Identity($k)
            $same = ($null -eq $kId -or $kId -eq $script:pwId)
        }
        if ($same) { Write-Err "the password file may be neither the .pfx nor its .cer, and each of them must be readable to tell"; exit 1 }
    }
}

function Read-PasswordFile([string]$Path) {
    # Opened only here, when the password is needed, so that no exit of the
    # script before it leaves the file open; shared for reading alone, so it
    # can be neither written, renamed nor deleted while it is read; and the
    # handle must be the object the checks above were made on, with one
    # link. Unbuffered (a buffer of one byte, which the stream reads past
    # straight into the caller's array), so that no stream buffer holds a
    # copy of the password: the one buffer is this script's own. The bytes go
    # into the SecureString one by one, and the buffer is zeroed whatever
    # happens, a failed read included; no managed string of the password is
    # made. A message names the file, never a byte of it.
    $s = New-Object System.Security.SecureString
    $max = 1024
    $buf = New-Object byte[] ($max + 1)
    $ok = $false
    $stream = $null
    try {
        try {
            $stream = New-Object System.IO.FileStream($Path, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::Read, 1, [System.IO.FileOptions]::None)
        } catch { throw "the password file $Path could not be opened for reading" }
        $hl = [uint32]0
        $hid = [RdcuFinalPath]::HandleIdentity($stream.SafeFileHandle, [ref]$hl)
        if ($null -eq $hid -or $hid -ne $script:pwId -or $hl -ne 1) { throw "the password file $Path is not the file that was checked, or has gained a second hard link" }
        $n = 0
        while ($n -lt $buf.Length) {
            $got = $stream.Read($buf, $n, $buf.Length - $n)
            if ($got -le 0) { break }
            $n += $got
        }
        if ($n -gt $max) { throw "the password file $Path is longer than $max bytes; write the password alone, as ASCII" }
        $end = $n
        if ($end -gt 0 -and $buf[$end - 1] -eq 10) { $end-- }
        if ($end -gt 0 -and $buf[$end - 1] -eq 13) { $end-- }
        for ($i = 0; $i -lt $end; $i++) {
            if ($buf[$i] -lt 0x20 -or $buf[$i] -gt 0x7E) { throw "the password file $Path holds a byte that is not printable ASCII before its one line end (a second line, a byte-order mark or another encoding); write the password alone, as ASCII" }
            $s.AppendChar([char]$buf[$i])
        }
        if ($s.Length -eq 0) { throw "the password file $Path is empty; an empty password is refused" }
        $s.MakeReadOnly()
        $ok = $true
        return $s
    } finally {
        [Array]::Clear($buf, 0, $buf.Length)
        if ($null -ne $stream) { $stream.Dispose() }
        if (-not $ok) { $s.Dispose() }
    }
}

function Read-Password([string]$Prompt) {
    if ($PasswordFile -ne "") { return (Read-PasswordFile $PasswordFile) }
    $s = Read-Host -AsSecureString $Prompt
    if ($null -eq $s -or $s.Length -eq 0) { throw "an empty password is refused" }
    return $s
}

function Test-SamePassword($A, $B) {
    # Compared in the unmanaged copies, never as managed strings: the length
    # first, then every UTF-16 unit, all of them whatever differs, and both
    # copies zeroed and freed whatever happens.
    $pa = [IntPtr]::Zero
    $pb = [IntPtr]::Zero
    try {
        $pa = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($A)
        $pb = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($B)
        if ($A.Length -ne $B.Length) { return $false }
        $diff = 0
        for ($i = 0; $i -lt $A.Length; $i++) {
            $diff = $diff -bor ([Runtime.InteropServices.Marshal]::ReadInt16($pa, 2 * $i) -bxor [Runtime.InteropServices.Marshal]::ReadInt16($pb, 2 * $i))
        }
        return ($diff -eq 0)
    } finally {
        if ($pa -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pa) }
        if ($pb -ne [IntPtr]::Zero) { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pb) }
    }
}

function Get-StoreThumbprints {
    return @(Get-ChildItem $myStore | ForEach-Object { $_.Thumbprint })
}

# ---- -Create: the .pfx -----------------------------------------------------------
#
# What this run puts in the store is removed in one finally, whatever stops
# the run (an error, Ctrl+C): the certificate New-SelfSignedCertificate made,
# by the thumbprint it returned, from the current user's My store, and its
# public copy from the intermediate CA store, where New-SelfSignedCertificate
# puts one, each only where that thumbprint was not there when the run began.
# No other certificate is touched, whatever its subject; when the run stops
# before the thumbprint is known, nothing is removed. The two files are
# created with -NoClobber, so one that appears after the first check is not
# written over, and a .pfx made by this run is deleted again when its .cer
# cannot be made.

if ($Create) {
    $cerPath = [System.IO.Path]::ChangeExtension($Pfx, ".cer")
    if ([string]::Equals($cerPath, $Pfx, [System.StringComparison]::OrdinalIgnoreCase)) { Write-Err "the .pfx may not be named .cer: its certificate is written beside it as <name>.cer"; exit 1 }
    foreach ($f in @($Pfx, $cerPath)) {
        if (Test-Path -LiteralPath $f) { Write-Err "$f is there already; a test key is never written over (move it away first if a new key is meant)"; exit 1 }
    }
    try {
        $p1 = Read-Password "Password for the new test key"
        # A password file is read once: there is no typing to confirm.
        if ($PasswordFile -eq "") {
            $p2 = Read-Password "The same password again"
            if (-not (Test-SamePassword $p1 $p2)) { throw "the two passwords differ; nothing was made" }
        }
    } catch { Write-Err $_.Exception.Message; exit 1 }
    $caStore = "Cert:\CurrentUser\CA"
    $myBefore = Get-StoreThumbprints
    $caBefore = @(Get-ChildItem $caStore | ForEach-Object { $_.Thumbprint })
    $madePfx = $false
    $result = 1
    $thumb = ""
    try {
        $cert = New-SelfSignedCertificate -Type CodeSigningCert -Subject $subject `
            -KeyAlgorithm RSA -KeyLength 2048 -HashAlgorithm SHA1 -KeySpec Signature `
            -Provider "Microsoft Enhanced Cryptographic Provider v1.0" -KeyExportPolicy Exportable `
            -CertStoreLocation $myStore -NotBefore (Get-Date).AddYears(-1) -NotAfter (Get-Date).AddYears(10)
        $thumb = $cert.Thumbprint
        Export-PfxCertificate -Cert ("$myStore\" + $thumb) -FilePath $Pfx -Password $p1 -NoClobber | Out-Null
        $madePfx = $true
        Export-Certificate -Cert $cert -FilePath $cerPath -Type CERT -NoClobber | Out-Null
        $result = 0
    } catch {
        Write-Err $_.Exception.Message
    } finally {
        if ($thumb -ne "") {
            # The public copy first, without -DeleteKey: the key belongs to the
            # certificate in My, removed with it.
            if ($caBefore -notcontains $thumb -and (Test-Path -LiteralPath "$caStore\$thumb")) {
                Remove-Item -LiteralPath "$caStore\$thumb" -ErrorAction SilentlyContinue
            }
            if ($myBefore -notcontains $thumb -and (Test-Path -LiteralPath "$myStore\$thumb")) {
                Remove-Item -LiteralPath "$myStore\$thumb" -DeleteKey -ErrorAction SilentlyContinue
            }
        }
        if ($result -ne 0 -and $madePfx) { Remove-Item -LiteralPath $Pfx -ErrorAction SilentlyContinue }
    }
    if ($thumb -ne "") {
        foreach ($s in @($myStore, $caStore)) {
            if (Test-Path -LiteralPath "$s\$thumb") { Write-Err "the certificate made by this run is still in $s (thumbprint $thumb); delete it with Remove-Item"; exit 1 }
        }
    }
    if ($result -ne 0) { exit 1 }
    Write-Ok "test key made: $Pfx (certificate $cerPath), thumbprint $thumb, subject $subject"
    exit 0
}

# ---- signing ---------------------------------------------------------------------

if ($Package -eq "") { Write-Err "no -Package"; exit 1 }
$makecat = Get-Wdk71MakeCat -Wdk $Wdk
$signtool = [IO.Path]::Combine((Split-Path -Parent $makecat), "SignTool.exe")
foreach ($t in @($makecat, $signtool)) {
    if (-not (Test-Path -LiteralPath $t -PathType Leaf)) { Write-Err "not found: $t (WDK 7.1; -Wdk or RDCU_WDK71)"; exit 1 }
}
$Package = (Resolve-Path -LiteralPath $Package).Path.TrimEnd('\')
$dir = if ($BootX64) { $Package } else { Join-Path $Package "nt-x64" }
if ($BootX64) {
    $wanted = @("RDCUXHCI.CAT", "RDCUXHCI.INF", "RDCUXHCI.SYS", "TXTSETUP.OEM")
    $actual = @(Get-ChildItem -LiteralPath $dir -Force)
    if ($actual.Count -ne $wanted.Count -or @($actual | Where-Object {
        $_.PSIsContainer -or ($_.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $_.Name -cnotin $wanted
    }).Count -ne 0) { Write-Err "-BootX64 requires a separate copy of the ready X64 Setup folder"; exit 1 }
    $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
    & $python -I (Join-Path $PSScriptRoot "boot-package.py") media --root (Get-RepoRoot) --boot $dir --family X64
    if ($LASTEXITCODE -ne 0) { Write-Err "BOOT X64 input check failed"; exit 1 }
}
foreach ($f in @("rdcuxhci.inf", "rdcuxhci.sys")) {
    if (-not (Test-Path -LiteralPath (Join-Path $dir $f) -PathType Leaf)) { Write-Err "no $f in $dir (scripts\make-packages.ps1 makes it)"; exit 1 }
}
$dir = (Resolve-Path -LiteralPath $dir).Path

# ---- the plan: what is signed, read from the package's own INFs -------------------
#
# Read before the key's password is asked for, so that a package this script
# would sign only in part stops with nothing signed (design record 0049,
# section 2, item 1). The INF reading is make-packages.ps1's: a semicolon
# outside a double-quoted string starts a comment, on a section header as on
# an entry.

function Remove-IniComment([string]$Line) {
    $q = $false
    for ($i = 0; $i -lt $Line.Length; $i++) {
        $c = $Line[$i]
        if ($c -eq '"') { $q = -not $q }
        elseif ($c -eq ';' -and -not $q) { $Line = $Line.Substring(0, $i); break }
    }
    return $Line.Trim()
}

function Get-IniSection([string[]]$Lines, [string]$Section) {
    $out = @()
    $in = $false
    foreach ($l in $Lines) {
        $t = Remove-IniComment $l
        if ($t -match '^\[([^\]]+)\]$') { $in = ($Matches[1].Trim() -ieq $Section); continue }
        if (-not $in -or $t -eq "") { continue }
        $out += $t
    }
    return $out
}

function Split-IniFields([string]$Value) {
    # The comma-separated fields of an entry's value: a comma inside a
    # double-quoted string, as in a quoted disk description, is part of the
    # field, not a separator (the INF syntax rules).
    $fields = @()
    $q = $false
    $start = 0
    for ($i = 0; $i -lt $Value.Length; $i++) {
        $c = $Value[$i]
        if ($c -eq '"') { $q = -not $q }
        elseif ($c -eq ',' -and -not $q) { $fields += $Value.Substring($start, $i - $start); $start = $i + 1 }
    }
    $fields += $Value.Substring($start)
    return $fields
}

function Get-IniValue([string]$Field) {
    $f = $Field.Trim()
    if ($f.Length -ge 2 -and $f.StartsWith('"') -and $f.EndsWith('"')) { $f = $f.Substring(1, $f.Length - 2) }
    return $f.Trim()
}

function Get-Rel([string]$Full) {
    # A path under the package's 64-bit folder, as nt-x64\<...>.
    return $Full.Substring($Package.Length + 1)
}

$problems = @()
$images = @()
$plan = @()
$folders = @($dir) + @(Get-ChildItem -LiteralPath $dir -Directory -Recurse -Force | ForEach-Object { $_.FullName } | Sort-Object)
if (-not $BootX64) {
    $offers = Join-Path $Package "USBDRV"
    if (Test-Path -LiteralPath $offers -PathType Container) {
        $folders += @(Get-ChildItem -LiteralPath $offers -Directory -Recurse -Force |
            Where-Object { $_.Name -eq "nt-x64" } | Sort-Object FullName |
            ForEach-Object { $_.FullName })
    }
}
# The function-driver release supplies already signed Have Disk sets, and
# the signed UAS set that sits in nt-x64\ beside rdcuxhci.inf (design record
# 0072, section 2.2): its files keep their pinned bytes and signature, and
# are left out of the folder's signing plan.
$pinnedHere = @{}
$pinnedFamily = @()
$uasProtect = @{}
if (-not $BootX64) {
    $fdCert = Get-ClassReleaseCertificatePath $fdFiles -AllowMissing
    $presigned = @($fdFiles.Keys | Where-Object {
        $_ -match '^USBDRV/(audio|gamepad|midi|serial)/nt-x64/[^/]+\.cat$' -and
        (Test-Path -LiteralPath (Join-Path $Package (Split-Path -Parent $_)) -PathType Container)
    } | ForEach-Object { Split-Path -Parent $_ })
    # The pinned UAS set (design record 0072, section 2.4). Whether the
    # package must carry it is read first: the installer's declaration, or
    # any of the set in the package. A pinned release that must carry it
    # names all three files, each mapped from the release's uas/nt-x64/
    # file, and the package holds all three as pinned.
    $uasSet = @("nt-x64/rdcuas.inf", "nt-x64/rdcuas.sys", "nt-x64/rdcuas.cat")
    $uasRows = @($fdFiles.Keys | Where-Object { $_ -in $uasSet -or $fdFiles[$_].Source -like "uas/nt-x64/*" })
    $present = @($uasSet | Where-Object { Test-Path -LiteralPath (Join-Path $Package $_) -PathType Leaf })
    $carries = $true
    try { $carries = Get-PackageUasPart (Split-Path -Parent $PSScriptRoot) } catch { $carries = $true }
    # The signing walks nt-x64 and USBDRV: a UAS file there is one of the
    # three, nowhere else (the earlier USBDRV/uas/nt-x64 included).
    $strayUas = @(@($dir, (Join-Path $Package "USBDRV")) | Where-Object { Test-Path -LiteralPath $_ -PathType Container } |
        ForEach-Object { Get-ChildItem -LiteralPath $_ -Recurse -File -Force -Filter "rdcuas*" } |
        ForEach-Object { $_.FullName.Substring($Package.Length + 1).Replace([char]92, [char]47) } |
        Where-Object { $_ -notin $uasSet })
    if ($strayUas.Count -gt 0) { throw "UAS files outside nt-x64's pinned set: $($strayUas -join ', ')" }
    $pinnedFamily = @()
    if ($fdFiles.Count -gt 0 -and ($carries -or $present.Count -gt 0 -or $uasRows.Count -gt 0)) {
        foreach ($rel in $uasSet) {
            if (-not $fdFiles.ContainsKey($rel) -or $fdFiles[$rel].Source -cne "uas/$rel") {
                throw "The pinned UAS inventory lacks the row $rel (from releases/uas/$rel)"
            }
        }
        $elsewhere = @($uasRows | Where-Object { $_ -notin $uasSet -and $fdFiles[$_].Source -like "uas/nt-x64/*" })
        if ($elsewhere.Count -gt 0) {
            throw "The pinned UAS inventory maps a release file of uas/nt-x64/ elsewhere: $($elsewhere -join ', ')"
        }
        if ($carries -or $present.Count -gt 0) { $pinnedFamily = $uasSet }
    }
    # Whatever the package carries and the inventory names, no INF of this
    # plan may make or cover a file of the UAS set's paths.
    foreach ($rel in $uasSet) { $uasProtect[[IO.Path]::GetFullPath((Join-Path $Package $rel)).ToLowerInvariant()] = $true }
    foreach ($kind in @("audio", "gamepad", "midi", "serial")) {
        $path = Join-Path $Package "USBDRV\$kind\nt-x64"
        if ($path -in $folders -and
            -not (@($presigned | ForEach-Object { Join-Path $Package $_ }) -contains $path)) {
            throw "No pinned signature inventory for USBDRV\$kind\nt-x64"
        }
    }
    if (($presigned.Count -gt 0 -or $pinnedFamily.Count -gt 0) -and $fdCert -and
        (Test-Path -LiteralPath (Join-Path $Package $fdCert) -PathType Leaf)) {
        foreach ($rel in @($fdFiles.Keys)) {
            if ($rel -ne $fdCert -and $pinnedFamily -notcontains $rel -and
                (Split-Path -Parent $rel).Replace('\', '/') -notin
                @($presigned | ForEach-Object { $_.Replace('\', '/') })) {
                $fdFiles.Remove($rel)
            }
        }
        $faults = @(Test-ClassReleaseFiles $Package $fdFiles)
        if ($faults.Count -gt 0) { throw ($faults -join "`r`n") }
        $skip = @($presigned | ForEach-Object { Join-Path $Package $_ })
        $folders = @($folders | Where-Object { $_ -notin $skip })
        foreach ($rel in $pinnedFamily) { $pinnedHere[[IO.Path]::GetFullPath((Join-Path $Package $rel)).ToLowerInvariant()] = $true }
    } elseif ($presigned.Count -gt 0 -or $pinnedFamily.Count -gt 0) {
        throw "The pinned x64 function-driver sets require their shared certificate"
    } elseif ($Release -and @($folders | Where-Object {
        $_.Replace([char]92, [char]47) -match '/USBDRV/(audio|gamepad|midi|serial)/nt-x64$' -and
        @(Get-ChildItem -LiteralPath $_ -Filter '*.cat' -File).Count -gt 0
    }).Count -gt 0) {
        throw "Signed x64 function-driver sets require their pinned inventory"
    } elseif ($Release -and (Test-Path -LiteralPath (Join-Path $dir "rdcuas.cat") -PathType Leaf)) {
        throw "Signed x64 function-driver sets require their pinned inventory"
    }
}
if ($CutPlan) {
    $folders = @($folders | Where-Object {
        $_ -eq $dir -or $_.StartsWith("$dir\", [StringComparison]::OrdinalIgnoreCase)
    })
}
$protectedNames = @{}
foreach ($k in @($pinnedHere.Keys) + @($uasProtect.Keys)) { $protectedNames[$k] = $true }
foreach ($fd in $folders) {
    $here = @(Get-ChildItem -LiteralPath $fd -File -Force | Sort-Object Name |
        Where-Object { -not $pinnedHere.ContainsKey([IO.Path]::GetFullPath($_.FullName).ToLowerInvariant()) })
    $images += @($here | Where-Object { $_.Extension -ieq ".sys" } | ForEach-Object { $_.FullName })
    $cats = @{}
    foreach ($inf in @($here | Where-Object { @(".inf", ".inx") -contains $_.Extension.ToLowerInvariant() })) {
        $rel = Get-Rel $inf.FullName
        $lines = [System.IO.File]::ReadAllLines($inf.FullName)
        $version = @(Get-IniSection $lines "Version")
        $cat = ""
        foreach ($key in @("CatalogFile.NTamd64", "CatalogFile.NT", "CatalogFile")) {
            foreach ($l in $version) {
                $kv = @($l -split "=", 2)
                if ($kv.Count -eq 2 -and $kv[0].Trim() -ieq $key) { $cat = Get-IniValue $kv[1]; break }
            }
            if ($cat -ne "") { break }
        }
        if ($cat -eq "") { Write-Host "  $rel names no catalog: none is made for it"; continue }
        if ($cat -notmatch '^[A-Za-z0-9_\-]+\.cat$') { $problems += "$rel names the catalog '$cat', which is not a plain .cat file name in its folder"; continue }
        if ($cats.ContainsKey($cat.ToLowerInvariant())) { $problems += "$rel and $($cats[$cat.ToLowerInvariant()]) both name the catalog $cat"; continue }
        $cats[$cat.ToLowerInvariant()] = $rel
        # The UAS INF of a package without the pinned set signs its own files
        # (a development pin); any other INF keeps off the UAS set's paths.
        $ownUas = $fd -eq $dir -and $inf.Name -ieq "rdcuas.inf"
        if (-not $ownUas -and $protectedNames.ContainsKey([IO.Path]::GetFullPath((Join-Path $fd $cat)).ToLowerInvariant())) {
            $problems += "$rel names the catalog $cat, a pinned function-driver file this signing must not write"
            continue
        }
        foreach ($s in @("SourceDisksNames", "SourceDisksNames.amd64")) {
            foreach ($l in (Get-IniSection $lines $s)) {
                $kv = @($l -split "=", 2)
                if ($kv.Count -lt 2) { continue }
                $v = @(Split-IniFields $kv[1])
                if ($v.Count -ge 4 -and (Get-IniValue $v[3]) -ne "") { $problems += "$rel gives the path '$(Get-IniValue $v[3])' in [$s]; a catalog over files outside the INF's own folder is not made" }
            }
        }
        $members = @($inf.Name)
        foreach ($s in @("SourceDisksFiles", "SourceDisksFiles.amd64")) {
            foreach ($l in (Get-IniSection $lines $s)) {
                $kv = @($l -split "=", 2)
                $name = Get-IniValue $kv[0]
                if ($kv.Count -eq 2) {
                    $v = @(Split-IniFields $kv[1])
                    if ($v.Count -ge 2 -and (Get-IniValue $v[1]) -ne "") { $problems += "$rel puts $name in the subfolder '$(Get-IniValue $v[1])' in [$s]; a catalog over files outside the INF's own folder is not made"; continue }
                }
                if ($name -eq "" -or $name -match '[\\/:]') { $problems += "$rel names '$name' in [$s], which is not a file name"; continue }
                if (-not (Test-Path -LiteralPath (Join-Path $fd $name) -PathType Leaf)) { $problems += "$rel names $name in [$s], which is not in its folder"; continue }
                if (-not $ownUas -and $protectedNames.ContainsKey([IO.Path]::GetFullPath((Join-Path $fd $name)).ToLowerInvariant())) {
                    $problems += "$rel names $name in [$s], a pinned function-driver file this signing must not cover"
                    continue
                }
                if ($members -notcontains $name) { $members += $name }
            }
        }
        $cdf = [System.IO.Path]::GetFileNameWithoutExtension($cat) + ".cdf"
        if ($BootX64) { $members += "TXTSETUP.OEM" }
        if (Test-Path -LiteralPath (Join-Path $fd $cdf)) { $problems += "$(Get-Rel (Join-Path $fd $cdf)) is there, the name the catalog's definition is written under" }
        $plan += @{ Dir = $fd; Inf = $rel; Cat = $cat; Cdf = $cdf; Members = $members }
    }
    foreach ($c in @($here | Where-Object { $_.Extension -ieq ".cat" })) {
        if (-not $cats.ContainsKey($c.Name.ToLowerInvariant())) { $problems += "$(Get-Rel $c.FullName) is named by no INF in its folder" }
    }
}
if ($problems.Count -ne 0) {
    foreach ($p in $problems) { Write-Err $p }
    Write-Err "nothing was signed"
    exit 1
}
foreach ($e in $plan) { Write-Host ("  {0}: {1} over {2}" -f $e.Inf, (Get-Rel (Join-Path $e.Dir $e.Cat)), ($e.Members -join ", ")) }

# The .pfx is read first without touching the store: it must hold exactly one
# certificate, with its private key, and that certificate must not be in the
# current user's store already, so that removing it afterwards can only
# remove what this run added.
try {
    $pw = if ($ReleasePassword) { $ReleasePassword } else { Read-Password "Password of the test key" }
} catch { Write-Err "Could not read the signing password"; exit 1 }
try {
    $data = Get-PfxData -FilePath $Pfx -Password $pw
} catch {
    $pw = $null
    Write-Err "the test key at $Pfx could not be opened (a wrong password, or not a .pfx)"
    exit 1
}
$ends = @($data.EndEntityCertificates)
$others = @($data.OtherCertificates)
if ($ends.Count -ne 1 -or $others.Count -ne 0) {
    $pw = $null
    Write-Err "the test key at $Pfx must hold one certificate with its private key and nothing else ($($ends.Count) with a key, $($others.Count) other)"
    exit 1
}
$thumb = $ends[0].Thumbprint
if ($ReleasePassword) {
    $public = [Security.Cryptography.X509Certificates.X509Certificate2]::new($ReleaseCertificate)
    try {
        if ($public.HasPrivateKey -or $public.Thumbprint -ne $thumb -or
            $thumb -ne "72631CD4C2BBFE8D2B9DC2128ED4F7147C363C55") {
            throw "Unexpected release signing certificate"
        }
    } finally { $public.Dispose() }
}

$result = 1
$importStarted = $false
$mutex = [Threading.Mutex]::new($false, "Local\RDCU-sign-$thumb")
$locked = $false
try {
    try { $locked = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
    if (-not $locked) { throw "Another signing process is using $thumb" }
    if ((Get-StoreThumbprints) -contains $thumb) {
        throw "Signing certificate $thumb already exists in CurrentUser\My"
    }
    $importStarted = $true
    try {
        $imported = @(Import-PfxCertificate -FilePath $Pfx -CertStoreLocation $myStore -Password $pw)
    } catch { throw "Could not import the signing certificate" }
    finally {
        if (-not $ReleasePassword) { $pw.Dispose() }
        $pw = $null
    }
    $cert = @($imported | Where-Object { $_.Thumbprint -eq $thumb -and $_.HasPrivateKey })
    if ($cert.Count -ne 1) { throw "the test key's certificate $thumb was not imported with its private key" }
    $cert = $cert[0]
    if ($cert.Subject -ne $subject) { Write-Host "NOTE: the test key's subject is '$($cert.Subject)', not '$subject'" }
    function Invoke-Sign([string]$Path) {
        $o = & $signtool sign /q /s My /sha1 $thumb /fd sha1 $Path 2>&1 | Out-String
        if ($LASTEXITCODE -ne 0) { throw "SignTool could not sign ${Path}: $o" }
    }
    # The catalog's systems, as its OSAttr: 2 = NT; 5.2 XP x64 and Server
    # 2003 x64, 6.0 Vista, 6.1 7, 6.2 8, 6.3 8.1, 10.0 Windows 10.
    $osattr = "2:5.2,2:6.0,2:6.1,2:6.2,2:6.3,2:10.0"
    foreach ($i in $images) { Invoke-Sign $i }
    foreach ($e in $plan) {
        $cdf = @("[CatalogHeader]", "Name=$($e.Cat)", "PublicVersion=0x0000001", "EncodingType=0x00010001",
                 "CATATTR1=0x10010001:OSAttr:$osattr", "[CatalogFiles]")
        foreach ($f in $e.Members) {
            $cdf += @("<HASH>$f=$f", "<HASH>${f}ATTR1=0x10010001:File:$f")
            if ($BootX64) {
                $name = $f.ToUpperInvariant()
                $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $e.Dir $f)).Hash.ToLowerInvariant()
                $cdf += "<HASH>${f}ATTR2=0x10010001:RdcSha256:${name}:$hash"
            }
        }
        $cdfPath = Join-Path $e.Dir $e.Cdf
        [System.IO.File]::WriteAllLines($cdfPath, [string[]]$cdf, (New-Object System.Text.ASCIIEncoding))
        Push-Location -LiteralPath $e.Dir
        try {
            if (Test-Path -LiteralPath $e.Cat) { Remove-Item -LiteralPath $e.Cat }
            $o = & $makecat -v $e.Cdf 2>&1 | Out-String
            if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $e.Cat)) { throw "MakeCat failed for $($e.Inf): $o" }
        } finally {
            Pop-Location
            Remove-Item -LiteralPath $cdfPath -ErrorAction SilentlyContinue
        }
        $catalog = Join-Path $e.Dir $e.Cat
        if ($catalogDay -ne "") {
            & $python -I $catalogStamper $catalog $catalogDay
            if ($LASTEXITCODE -ne 0) { throw "Could not stamp the unsigned catalog for $($e.Inf)" }
        }
        Invoke-Sign $catalog
    }
    if (-not $BootX64) { Export-Certificate -Cert $cert -FilePath (Join-Path $dir "rdcutest.cer") -Type CERT | Out-Null }
    # The pinned function-driver files are as the release has them after
    # signing too.
    if ($pinnedFamily.Count -gt 0) {
        $after = @{}
        foreach ($rel in $pinnedFamily) { $after[$rel] = $fdFiles[$rel] }
        $faults = @(Test-ClassReleaseFiles $Package $after)
        if ($faults.Count -gt 0) { throw "after signing: $($faults -join '; ')" }
    }
    foreach ($f in (@($images) + @($plan | ForEach-Object { Join-Path $_.Dir $_.Cat }))) {
        $s = Get-AuthenticodeSignature -LiteralPath $f
        if ($null -eq $s.SignerCertificate -or $s.SignerCertificate.Thumbprint -ne $thumb) { throw "$(Get-Rel $f) carries no signature by $thumb" }
    }
    if ($BootX64) {
        & $python -I (Join-Path $PSScriptRoot "boot-package.py") media --root (Get-RepoRoot) --boot $dir --family X64 --signed
        if ($LASTEXITCODE -ne 0) { throw "signed BOOT X64 output check failed" }
    }
    $result = 0
} catch {
    Write-Err $_.Exception.Message
} finally {
    $pw = $null
    # Only the test key's own certificate, which was not in the store when
    # this run began: whatever stopped the run, and however much of the
    # import was done.
    try {
        if ($importStarted -and (Test-Path -LiteralPath ("$myStore\" + $thumb))) {
            Remove-Item -LiteralPath ("$myStore\" + $thumb) -DeleteKey
        }
    } finally {
        if ($locked) { $mutex.ReleaseMutex() }
        $mutex.Dispose()
    }
}
if ($result -ne 0) { exit 1 }

foreach ($f in (Get-ChildItem -LiteralPath $folders -File -Force | Sort-Object FullName)) {
    Write-Host ("  {0}  {1} bytes  {2}" -f (Get-Rel $f.FullName), $f.Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant())
}

# Check the signed folder for private key material (design record 0049, Q2).
$powershell = (Get-Process -Id $PID).Path
& $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "check-keys.ps1") -Path $Package
if ($LASTEXITCODE -ne 0) { Write-Err "the key check found key material in $Package"; exit 1 }
if ($CutPlan) {
    $receipt = @{
        Thumbprint = $thumb
        Images = @($images | ForEach-Object { (Get-Rel $_).Replace('\', '/') })
        Catalogs = @($plan | ForEach-Object {
            @{ Path = (Get-Rel (Join-Path $_.Dir $_.Cat)).Replace('\', '/'); Members = @($_.Members) }
        })
    }
    [IO.File]::WriteAllText($CutPlan, (ConvertTo-Json $receipt -Depth 5), [Text.Encoding]::ASCII)
}
Write-Ok "nt-x64 test-signed by the certificate $thumb ($($cert.Subject)): $($images.Count) image(s), $($plan.Count) catalog(s)"
exit 0
