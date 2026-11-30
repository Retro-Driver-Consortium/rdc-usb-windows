# build-rc.ps1 - the release candidate's collection, out\rc: what the final
# guest round needs from this repository's whole build, in one folder with a
# manifest. Run it after scripts\build.ps1 has passed (build.ps1 -Rc runs it as
# its last step), or directly:
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-rc.ps1
#       [-Root <tree>] [-Out <folder>] [-ClassDir <checkout>]
#       [-Msvc <dir>] [-Nt4Ddk <dir>] [-W2kDdk <dir>] [-Wdk <dir>]
#       [-PasswordFile <file>]
#       [-Pfx <file>] [-SignHook <script>] [-PreflightOnly]
#       [-Download base[,external]] [-ExternalDir <checkout>]
#
# Before step 1, create and immediately remove a throwaway certificate with
# make-package.ps1's parameters in Cert:\CurrentUser\My, including its key
# and public CA copy. Failure exits 1 with the cause and instructions to run
# the -Rc step in an interactive session. -PreflightOnly exits after this
# check, before kits, inputs or outputs are touched (also for host checks).
# Run the collection in an interactive session over the whole build's out\.
#
# The collection requires the build's RDCU_DRIVERVER_DATE (MM/dd/yyyy).
# -PreflightOnly can run without a date.
#
# In order:
#   1. the rig programs (the guest readings' test programs, not tracked, which
#      the packages do not carry), each by its own batch file, into out\test\:
#        winwdm-usbd\  rdcuusbt.sys and rdcuabst.sys (tests\guests\winwdm-usbd\
#                      build-rdcuusbt.cmd; MSVC 6.0 and the Windows 2000 DDK)
#        e0cm\         E0CM.EXE (tests\guests\build-e0cm.cmd; MSVC 6.0)
#        rdcumsg\      RDCUMSG.EXE (tests\guests\startprog\build-rdcumsg.cmd;
#                      MSVC 6.0 and the NT 4.0 DDK)
#        rdcudev\      x86\RDCUDEV.EXE and amd64\RDCUDEV.EXE
#                      (tests\guests\rdcu-nt\build-rdcudev.cmd; MSVC 6.0 and
#                      WDK 7.1)
#   2. the package flavours, copied from the whole build's out\ (the build
#      must have made them: scripts\make-packages.ps1, scripts\build-usbd.ps1):
#        release\      out\pkg\release
#        qemu\         out\pkg\qemu
#        usbd\x86\     out\usbd\x86 (rdcuusbd.sys)
#        pkg-cm\       tests\guests\installer\make_pkg.py --cm --tbnet over the
#                      same out\, release flavour (98-me, nt-x86, tools\rdcumark,
#                      the connection manager and Thunderbolt networking)
#        pkg-cm-qemu\  the same, qemu flavour
#        tool\         x86\RDCUDEV.EXE and amd64\RDCUDEV.EXE, as the guests'
#                      tool folder holds them
#        test\         winwdm-usbd\, e0cm\ and rdcumsg\ of step 1 (RDCUDEV.EXE is in tool\ alone)
#        wdm-qemu\     x86\, amd64\ and rdcutest.cer, the qemu flavour's driver package the
#                      NT guest readings install (tests\guests\rdcu-nt\make-package.ps1
#                      over out\wdm, with its own throwaway certificate, not the test key)
#        dl\<set>\<flavour>\  the release downloads (roadmap task 13.5), the
#                      sets -Download names: base\, made by the build, and,
#                      asked for, external\, made here by
#                      make-packages.ps1 -DownloadsOnly -Release -Download external
#                      (-ExternalDir, else RDCU_EXTERNAL_DIR, else
#                      ..\rdc-usb-external-drivers), each with its SHA256.TXT
#   3. the signing hook (scripts\rc-sign-hook.ps1, or -SignHook): called once
#      with -Rc <out\rc>, -PasswordFile, -Pfx and -Wdk. With no -PasswordFile
#      it signs nothing, and says so. With one it copies release\ and qemu\
#      to pkg64\release and pkg64\qemu and runs scripts\sign-test.ps1 over
#      each copy (the test key, outside the repository), so that the signed
#      64-bit packages are in the manifest of step 4.
#   4. out\rc\MANIFEST.txt: every file under out\rc, its size and SHA-256, one
#      per line (name, tab, size, tab, hash), sorted by name; its first lines
#      say whether the signing hook signed anything.
#
# Kits come through the tools\ fallback, as build-usbd.ps1 reads them: -Msvc,
# else RDCU_MSVC6, else tools\MSVC600; -Nt4Ddk, else RDCU_NT4DDK, else
# tools\nt4ddk; -W2kDdk, else RDCU_W2KDDK, else
# tools\ntddk; -Wdk, else RDCU_WDK71, else tools\WinDDK71. A missing kit, a
# missing input of the whole build or a failed step stops the run with exit 1.
# out\rc is made again each run (an earlier one is removed first); nothing is
# written outside out\ (but for the preflight certificate and one that wdm-qemu's
# make-package.ps1 keeps in the user's store while it runs), and the test key
# signs nothing unless -PasswordFile names its password file (the hook, step 3).
#
# Exit 0 when out\rc and its manifest are made.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$Out = "",
    [string]$ClassDir = "",
    [string]$Msvc = "",
    [string]$Nt4Ddk = "",
    [string]$W2kDdk = "",
    [string]$Wdk = "",
    [string]$PasswordFile = "",
    [string]$Pfx = "",
    [string]$SignHook = "",
    [switch]$PreflightOnly,
    [string[]]$Download = @("base"),
    [string]$ExternalDir = "",
    [string]$BootInputs = $env:RDCU_BOOT_INPUTS,
    [ValidateSet("full", "98-up")]
    [string]$ReleaseScope = "full"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force

# A candidate is collected from outputs built with the same explicit pin.
if (-not $PreflightOnly) {
    if ([string]::IsNullOrEmpty($env:RDCU_DRIVERVER_DATE)) {
        Write-Err "build-rc.ps1 requires RDCU_DRIVERVER_DATE (MM/dd/yyyy)"
        exit 1
    }
    . (Join-Path $PSScriptRoot "driverver.ps1")
    [void](Get-DriverVerDate)
}

# Match the guest packager's store, provider and signing parameters before
# spending time on builds or replacing any earlier collection (design record
# 0070). The removal is in a finally block so that cleanup still runs when
# creation throws after creating the certificate. Keep the returned thumbprint
# even if a later store read fails, and scan for this run's own subject when
# creation throws before returning it. The subject ends in
# a new identifier each run, so no other run's certificate is taken.
$preflightSubject = "CN=rdcu-nt guest reading throwaway test certificate preflight " + [guid]::NewGuid().ToString("N")
try {
    $myBefore = @(Get-ChildItem Cert:\CurrentUser\My | ForEach-Object { $_.Thumbprint })
    $caBefore = @(Get-ChildItem Cert:\CurrentUser\CA | ForEach-Object { $_.Thumbprint })
    $cleanupErrors = @()
    $createError = $null
    $createdThumbprint = $null
    try {
        $createdCertificate = New-SelfSignedCertificate -Type CodeSigningCert -Subject $preflightSubject `
            -KeyAlgorithm RSA -KeyLength 2048 -HashAlgorithm SHA1 -KeySpec Signature `
            -Provider "Microsoft Enhanced Cryptographic Provider v1.0" -KeyExportPolicy NonExportable `
            -CertStoreLocation Cert:\CurrentUser\My -NotBefore (Get-Date).AddYears(-3) -NotAfter (Get-Date).AddYears(2)
        $createdThumbprint = $createdCertificate.Thumbprint
    } catch {
        # Kept, so that a removal that also fails is reported beside it.
        $createError = $_.Exception.Message
    } finally {
        foreach ($store in @("CA", "My")) {
            $before = if ($store -eq "CA") { $caBefore } else { $myBefore }
            $thumbprints = @()
            if ($createdThumbprint) { $thumbprints += $createdThumbprint }
            try {
                $thumbprints += @(Get-ChildItem "Cert:\CurrentUser\$store" |
                    Where-Object { $_.Subject -eq $preflightSubject -and $before -notcontains $_.Thumbprint } |
                    ForEach-Object { $_.Thumbprint })
            } catch {
                $cleanupErrors += $_.Exception.Message
            }
            foreach ($thumbprint in @($thumbprints | Select-Object -Unique)) {
                try {
                    $path = "Cert:\CurrentUser\$store\$thumbprint"
                    # The returned thumbprint is tried in both stores; a store that does not hold it has nothing to remove.
                    if (Test-Path -LiteralPath $path) {
                        if ($store -eq "My") { Remove-Item -LiteralPath $path -DeleteKey }
                        else { Remove-Item -LiteralPath $path }
                    }
                    if (Test-Path -LiteralPath $path) { throw "the throwaway certificate is still in the store $store" }
                } catch {
                    # A refused CA cleanup must not leave the private key untried.
                    $cleanupErrors += $_.Exception.Message
                }
            }
        }
    }
    $errors = @()
    if ($createError) { $errors += $createError }
    $errors += $cleanupErrors
    if ($errors.Count -gt 0) { throw ($errors -join "; ") }
} catch {
    $cause = ($_.Exception.Message -replace '\s+', ' ').Trim()
    Write-Err "Certificate preflight failed: $cause. Run the -Rc step in an interactive session."
    exit 1
}
if ($PreflightOnly) { Write-Ok "Certificate preflight passed"; exit 0 }

if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
$outRoot = Join-Path $Root "out"
if ($Out -eq "") { $Out = Join-Path $outRoot "rc" }
if ($ClassDir -eq "") { $ClassDir = if (($fdEnv = Get-FunctionDriversEnvDir)) { $fdEnv } else { Join-Path $Root "..\rdc-usb-function-drivers" } }
if ($Msvc -eq "") { $Msvc = if ($env:RDCU_MSVC6) { $env:RDCU_MSVC6 } else { Join-Path $Root "tools\MSVC600" } }
if ($Nt4Ddk -eq "") { $Nt4Ddk = if ($env:RDCU_NT4DDK) { $env:RDCU_NT4DDK } else { Join-Path $Root "tools\nt4ddk" } }
if ($W2kDdk -eq "") { $W2kDdk = if ($env:RDCU_W2KDDK) { $env:RDCU_W2KDDK } else { Join-Path $Root "tools\ntddk" } }
if ($Wdk -eq "") { $Wdk = if ($env:RDCU_WDK71) { $env:RDCU_WDK71 } else { Join-Path $Root "tools\WinDDK71" } }
if ($SignHook -eq "") { $SignHook = Join-Path $PSScriptRoot "rc-sign-hook.ps1" }

# The collection is removed and made again each run, so it must lie under
# out\ and apart from what it is collected from.
# Resolved once, against this session's location, and used for every later step.
$Out = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out)

function Get-RealPath {
    # A path with every junction or symbolic link in it replaced by its
    # target (the components not there yet are kept as they are), so that
    # two names for one folder compare equal.
    param([string]$Path, [int]$Depth = 0)
    if ($Depth -gt 16) { Write-Err "$Path has links nested too deep. The release candidate step stops here."; exit 1 }
    $full = [System.IO.Path]::GetFullPath($Path).TrimEnd("\")
    # The root (a drive, or \\server\share) is kept whole; only what follows is walked.
    $root = [System.IO.Path]::GetPathRoot($full)
    $cur = $root.TrimEnd("\")
    $rest = $full.Substring($root.Length)
    $parts = @($rest.Split("\") | Where-Object { $_ -ne "" })
    for ($i = 0; $i -lt $parts.Count; $i++) {
        $next = $cur + "\" + $parts[$i]
        if (Test-Path -LiteralPath $next) {
            $item = Get-Item -LiteralPath $next -Force
            if (($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0) {
                $t = @($item.Target)
                if ($t.Count -eq 0 -or "$($t[0])" -eq "") {
                    Write-Err "$next is a link whose target cannot be read. The release candidate step stops here."
                    exit 1
                }
                $tp = "$($t[0])"
                if (-not [System.IO.Path]::IsPathRooted($tp)) { $tp = $cur + "\" + $tp }
                $next = (Get-RealPath $tp ($Depth + 1)).TrimEnd("\")
            }
        }
        $cur = $next
    }
    return $cur.TrimEnd("\")
}

$outFull = Get-RealPath $Out
$outRootFull = Get-RealPath $outRoot
if (-not $outFull.StartsWith($outRootFull + "\", [System.StringComparison]::OrdinalIgnoreCase)) {
    Write-Err "-Out $Out is not a folder under $outRootFull. The release candidate step stops here."
    exit 1
}
foreach ($inp in @("pkg", "usbd", "test", "wdm", "installer", "tree", "vxd", "ehci", "class", "dl")) {
    $inFull = Get-RealPath (Join-Path $outRoot $inp)
    if ($outFull -eq $inFull -or $outFull.StartsWith($inFull + "\", [System.StringComparison]::OrdinalIgnoreCase) -or $inFull.StartsWith($outFull + "\", [System.StringComparison]::OrdinalIgnoreCase)) {
        Write-Err "-Out $Out overlaps out\$inp, which the collection reads. The release candidate step stops here."
        exit 1
    }
}

function Stop-Rc {
    param([string]$Message)
    Write-Err "$Message. The release candidate step stops here."
    exit 1
}

function Invoke-Cmd {
    # One batch file, with its kit folders as arguments; its exit code is the verdict.
    param([string]$Title, [string]$Batch, [string[]]$Arguments)
    Write-Step $Title
    if (-not (Test-Path -LiteralPath $Batch -PathType Leaf)) { Stop-Rc "$Batch is not there" }
    # cmd strips the outer quotes of a line that starts with one, so each
    # path is quoted for it and the whole line once more (a path with spaces).
    $line = "`"$Batch`""
    foreach ($a in $Arguments) { $line += " `"$a`"" }
    # The line is handed over as it is (Windows PowerShell doubles quotes
    # inside an argument of a call).
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $env:ComSpec
    $psi.Arguments = "/c `"$line`""
    $psi.UseShellExecute = $false
    $proc = [System.Diagnostics.Process]::Start($psi)
    $proc.WaitForExit()
    if ($proc.ExitCode -ne 0) { Stop-Rc "$Title failed (exit $($proc.ExitCode))" }
}

function Copy-Tree {
    # Folders and files of $From to $To, the compiler's intermediate files
    # (.obj, .lib, .exp) left out.
    param([string]$From, [string]$To)
    if (-not (Test-Path -LiteralPath $From -PathType Container)) { Stop-Rc "$From is not there: the whole build has not made it" }
    New-Item -ItemType Directory -Path $To -Force | Out-Null
    Copy-Item -Path (Join-Path $From "*") -Destination $To -Recurse -Force -Exclude "*.obj", "*.lib", "*.exp"
}

function Copy-TreeAll {
    # Every file of $From to $To, none left out, and each source file there
    # afterwards: the downloads carry the makers' .lib files (and others the
    # package copy above leaves out), which the collection must keep.
    param([string]$From, [string]$To)
    if (-not (Test-Path -LiteralPath $From -PathType Container)) { Stop-Rc "$From is not there: the download was not made" }
    New-Item -ItemType Directory -Path $To -Force | Out-Null
    Copy-Item -Path (Join-Path $From "*") -Destination $To -Recurse -Force
    $fromFull = (Resolve-Path -LiteralPath $From).Path.TrimEnd("\")
    foreach ($f in (Get-ChildItem -LiteralPath $From -Recurse -File -Force)) {
        $rel = $f.FullName.Substring($fromFull.Length + 1)
        $d = Join-Path $To $rel
        if (-not (Test-Path -LiteralPath $d -PathType Leaf)) { Stop-Rc "$rel of the download is not in the collection after the copy" }
        if ((Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $d).Hash) {
            Stop-Rc "$rel of the download differs from $($f.FullName) after the copy"
        }
    }
}

$requiredKits = @(@("MSVC 6.0", (Join-Path $Msvc "VC98\BIN\CL.EXE")),
                  @("Windows 2000 DDK", (Join-Path $W2kDdk "libfre\i386\usbd.lib")),
                  @("WDK 7.1", (Join-Path $Wdk "bin\x86\amd64\cl.exe")))
if ($ReleaseScope -eq "full") {
    $requiredKits += ,@("NT 4.0 DDK", (Join-Path $Nt4Ddk "lib\i386\free\USER32.LIB"))
}
foreach ($k in $requiredKits) {
    if (-not (Test-Path -LiteralPath $k[1] -PathType Leaf)) { Stop-Rc "kit $($k[0]) is not there ($($k[1])); name it or link it into tools\" }
}
if (-not (Test-Path -LiteralPath (Join-Path $outRoot "pkg\release") -PathType Container)) { Stop-Rc "out\pkg\release is not there: run scripts\build.ps1 first" }
$prerequisites = @("pkg\qemu")
if ($ReleaseScope -eq "full") {
    $pending = Join-Path $outRoot "usbd\x86\rdcuusbd.pending"
    if (Test-Path -LiteralPath $pending) { Stop-Rc "USBD output has a pending rebuild ($pending); rebuild before collecting the candidate" }
    $prerequisites += "usbd\x86\rdcuusbd.sys"
}
foreach ($f in $prerequisites) {
    if (-not (Test-Path -LiteralPath (Join-Path $outRoot $f))) { Stop-Rc "out\$f is not there: run scripts\build.ps1 first" }
}

# A choice given through -File arrives as one comma-separated string
# (scripts\build.ps1 -RcDownload passes it so), a direct call as an array;
# both are taken, and a name other than the two sets is refused.
$Download = @($Download | ForEach-Object { $_ -split "," } | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne "" })
foreach ($d in $Download) { if ($d -notin @("base", "external")) { Stop-Rc "-Download names $d, not base or external" } }
if (@($Download).Count -eq 0) { $Download = @("base") }

$partialBase = $ReleaseScope -eq "full" -and [string]::IsNullOrEmpty($BootInputs)
function Test-RcDownloads([string]$Set) {
    $checkArgs = @("-Root", $Root, "-ClassDir", $ClassDir, "-ReleaseScope", $ReleaseScope, "-CheckDownloads", "-Download", $Set)
    if ($Set -eq "base" -and $partialBase) { $checkArgs += "-NoFloppy" }
    else { $checkArgs += "-Release" }
    if ($ExternalDir -ne "") { $checkArgs += @("-ExternalDir", $ExternalDir) }
    if ($BootInputs -ne "") { $checkArgs += @("-BootInputs", $BootInputs) }
    & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "make-packages.ps1") @checkArgs
    if ($LASTEXITCODE -ne 0) { Stop-Rc "$ReleaseScope $Set download check failed (exit $LASTEXITCODE)" }
}
function Stop-MissingZip([string]$Zip, [string]$Set) {
    if ($Set -eq "base" -and $partialBase) {
        Stop-Rc "$Zip is missing. If the build used -BootInputs, pass the same -BootInputs or RDCU_BOOT_INPUTS to build-rc.ps1."
    }
    Stop-Rc "$Zip is not there: the download zip was not made"
}
if ($partialBase -and $Download -contains "base") {
    foreach ($fl in @("release", "qemu")) {
        $partial = Join-Path $outRoot "dl\rdcu-$fl-partial.zip"
        if (-not (Test-Path -LiteralPath $partial -PathType Leaf)) { Stop-MissingZip $partial "base" }
    }
}
if ($ReleaseScope -eq "98-up" -or ($partialBase -and $Download -contains "base")) { Test-RcDownloads "base" }

# 1. The rig programs.
$testDir = Join-Path $outRoot "test"
foreach ($d in @("winwdm-usbd", "e0cm", "rdcumsg", "rdcudev")) {
    $p = Join-Path $testDir $d
    if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force }
}
$guests = Join-Path $Root "tests\guests"
if ($ReleaseScope -eq "full") {
    Invoke-Cmd "rig program: rdcuusbt.sys and rdcuabst.sys" (Join-Path $guests "winwdm-usbd\build-rdcuusbt.cmd") @($Msvc, $W2kDdk, (Join-Path $testDir "winwdm-usbd"))
}
Invoke-Cmd "rig program: E0CM.EXE" (Join-Path $guests "build-e0cm.cmd") @($Msvc, (Join-Path $testDir "e0cm"))
if ($ReleaseScope -eq "full") {
    Invoke-Cmd "rig program: RDCUMSG.EXE" (Join-Path $guests "startprog\build-rdcumsg.cmd") @($Msvc, $Nt4Ddk, (Join-Path $testDir "rdcumsg"))
}
Invoke-Cmd "rig program: RDCUDEV.EXE, x86 and amd64" (Join-Path $guests "rdcu-nt\build-rdcudev.cmd") @($Msvc, $Wdk, (Join-Path $testDir "rdcudev"))
$rigFiles = @("e0cm\E0CM.EXE", "rdcudev\x86\RDCUDEV.EXE", "rdcudev\amd64\RDCUDEV.EXE")
$rigDirs = @("e0cm")
if ($ReleaseScope -eq "full") {
    $rigFiles += @("winwdm-usbd\rdcuusbt.sys", "winwdm-usbd\rdcuabst.sys", "rdcumsg\RDCUMSG.EXE")
    $rigDirs += @("winwdm-usbd", "rdcumsg")
}
foreach ($f in $rigFiles) {
    if (-not (Test-Path -LiteralPath (Join-Path $testDir $f) -PathType Leaf)) { Stop-Rc "the rig programs' build made no $f" }
}

# 2. The collection.
Write-Step "collect out\rc"
if (Test-Path -LiteralPath $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
New-Item -ItemType Directory -Path $Out | Out-Null
$Out = (Resolve-Path -LiteralPath $Out).Path
Copy-Tree (Join-Path $outRoot "pkg\release") (Join-Path $Out "release")
Copy-Tree (Join-Path $outRoot "pkg\qemu") (Join-Path $Out "qemu")
if ($ReleaseScope -eq "full") {
    Copy-Tree (Join-Path $outRoot "usbd\x86") (Join-Path $Out "usbd\x86")
}
Copy-Tree (Join-Path $testDir "rdcudev") (Join-Path $Out "tool")
foreach ($d in $rigDirs) { Copy-Tree (Join-Path $testDir $d) (Join-Path $Out "test\$d") }

# The qemu flavour's driver package of the NT guest readings (x86\, amd64\, rdcutest.cer): make-package.ps1
# makes the folder itself, which must not be there, and signs with a throwaway certificate of its own.
Write-Step "wdm-qemu: tests\guests\rdcu-nt\make-package.ps1, flavour qemu"
if (-not (Test-Path -LiteralPath (Join-Path $outRoot "wdm") -PathType Container)) { Stop-Rc "out\wdm is not there: run scripts\build.ps1 first" }
& (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $guests "rdcu-nt\make-package.ps1") -Build (Join-Path $outRoot "wdm") -Flavour qemu -Out (Join-Path $Out "wdm-qemu") -Wdk $Wdk | Out-Null
if ($LASTEXITCODE -ne 0) { Stop-Rc "make-package.ps1 -Flavour qemu failed (exit $LASTEXITCODE)" }
foreach ($f in @("x86\rdcuxhci.sys", "x86\rdcuxhci.inf", "x86\rdcuxhci.cat", "amd64\rdcuxhci.sys", "amd64\rdcuxhci.cat", "rdcutest.cer")) {
    if (-not (Test-Path -LiteralPath (Join-Path $Out "wdm-qemu\$f") -PathType Leaf)) { Stop-Rc "the qemu driver package has no $f" }
}

if (-not (Test-Path -LiteralPath $ClassDir -PathType Container)) {
    Stop-Rc "rdc-usb-function-drivers' checkout is not at $ClassDir (-ClassDir or RDCU_FUNCTION_DIR)"
}
$makePkg = Join-Path $guests "installer\make_pkg.py"
foreach ($fl in @("release", "qemu")) {
    $to = if ($fl -eq "release") { Join-Path $Out "pkg-cm" } else { Join-Path $Out "pkg-cm-qemu" }
    Write-Step "make_pkg.py --cm --tbnet, flavour $fl"
    & python $makePkg --out $outRoot --to $to --flavour $fl --cm --tbnet --class $ClassDir --release-scope $ReleaseScope
    if ($LASTEXITCODE -ne 0) { Stop-Rc "make_pkg.py --cm --tbnet --flavour $fl failed (exit $LASTEXITCODE)" }
}

# The downloads (roadmap task 13.5): out\dl\<set>\<flavour>, each tree's
# SHA256.TXT with it. The base set is made by the build
# (scripts\make-packages.ps1 -Download base); the external set is made here,
# from the package already made, when asked for.
if ($Download -contains "external") {
    $mpArgs = @("-Root", $Root, "-ReleaseScope", $ReleaseScope, "-DownloadsOnly", "-Release", "-Download", "external")
    if ($ExternalDir -ne "") { $mpArgs += @("-ExternalDir", $ExternalDir) }
    Write-Step "downloads: make-packages.ps1 -DownloadsOnly -Release -Download external"
    & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "make-packages.ps1") @mpArgs
    if ($LASTEXITCODE -ne 0) { Stop-Rc "make-packages.ps1 -DownloadsOnly -Release -Download external failed (exit $LASTEXITCODE)" }
}
foreach ($set in $Download) {
    if ($ReleaseScope -eq "98-up" -and $set -eq "external") { Test-RcDownloads $set }
    foreach ($fl in @("release", "qemu")) {
        $src = Join-Path $outRoot ("dl\{0}\{1}" -f $set, $fl)
        $dst = Join-Path $Out ("dl\{0}\{1}" -f $set, $fl)
        if (-not (Test-Path -LiteralPath $src -PathType Container)) { Stop-Rc "$src is not there: the download was not made" }
        Copy-TreeAll $src $dst
        $zipName = if ($set -eq "external") { "rdcu-$fl-external.zip" }
                   elseif ($partialBase) { "rdcu-$fl-partial.zip" }
                   else { "rdcu-$fl.zip" }
        $zipSrc = Join-Path $outRoot ("dl\" + $zipName)
        $zipDst = Join-Path $Out ("dl\" + $zipName)
        if (-not (Test-Path -LiteralPath $zipSrc -PathType Leaf)) {
            $partial = Join-Path $outRoot "dl\rdcu-$fl-partial.zip"
            if ($set -eq "base" -and $zipSrc -ne $partial -and (Test-Path -LiteralPath $partial -PathType Leaf)) {
                Stop-Rc "$partial is a developer partial base download. Rebuild with -BootInputs or RDCU_BOOT_INPUTS to make the complete base download required by the release candidate."
            }
            Stop-MissingZip $zipSrc $set
        }
        Copy-Item -LiteralPath $zipSrc -Destination $zipDst -Force
        if ((Get-FileHash -Algorithm SHA256 -LiteralPath $zipSrc).Hash -ne (Get-FileHash -Algorithm SHA256 -LiteralPath $zipDst).Hash) {
            Stop-Rc "$zipName differs after the copy"
        }
    }
}

# 3. The signing hook.
Write-Step "signing hook"
if (-not (Test-Path -LiteralPath $SignHook -PathType Leaf)) { Stop-Rc "the signing hook $SignHook is not there" }
$hookArgs = @("-Rc", $Out, "-Root", $Root, "-Wdk", $Wdk)
if ($PasswordFile -ne "") { $hookArgs += @("-PasswordFile", $PasswordFile) }
if ($Pfx -ne "") { $hookArgs += @("-Pfx", $Pfx) }
$hookOut = & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File $SignHook @hookArgs
if ($LASTEXITCODE -ne 0) { Stop-Rc "the signing hook failed (exit $LASTEXITCODE)" }
$hookOut | ForEach-Object { Write-Host $_ }
$signed = if (@($hookOut | Where-Object { "$_" -like "SIGNED:*" }).Count -gt 0) { "yes" } else { "no" }

# 4. The manifest.
Write-Step "manifest"
$manifest = Join-Path $Out "MANIFEST.txt"
$base = $Out.TrimEnd("\")
$lines = @()
foreach ($f in (Get-ChildItem -LiteralPath $Out -Recurse -File | Where-Object { $_.Name -ne "MANIFEST.txt" })) {
    $rel = $f.FullName.Substring($base.Length + 1).Replace("\", "/")
    $hash = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    $lines += "$rel`t$($f.Length)`t$hash"
}
$lines = @($lines | Sort-Object { $_.Split("`t")[0] } -CaseSensitive)
$head = @("rc manifest: name, size, SHA-256", "signed: $signed", "files: $($lines.Count)")
if ($ReleaseScope -eq "98-up") { $head += "release scope: $ReleaseScope" }
[System.IO.File]::WriteAllText($manifest, ((@($head) + $lines) -join "`r`n") + "`r`n", [System.Text.Encoding]::ASCII)
Write-Ok "out\rc holds $($lines.Count) files, signed: $signed; manifest $manifest"
exit 0
