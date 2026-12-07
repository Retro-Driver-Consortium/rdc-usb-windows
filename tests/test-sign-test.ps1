# test-sign-test.ps1 - self-tests of scripts\sign-test.ps1's -PasswordFile
# (roadmap questions 1344 and 1345; design record 0012, section 5): where the
# password file may lie, what it may hold, and that the password never
# reaches the script's output.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File tests\test-sign-test.ps1
#       [-WorkDir <scratch directory>] [-Wdk <WDK 7.1 folder>] [-Keep]
#
# The cases copy the signing scripts and the function-driver pin and
# inventory into a scratch tree that stands for the repository
# (the parent of its scripts\ folder). The cases keep the keys and
# password files in a folder beside that tree. Every key is a
# throwaway one made by the case run itself under a password drawn by this
# run from the system's cryptographic generator; the password is never
# written to the output. The trees go in a folder of this run's own, made
# new under -WorkDir (or %TEMP%), and only that folder is removed afterwards.
# The repository itself is never written to.
#
# -Create runs New-SelfSignedCertificate, which puts a certificate in the
# current user's store; sign-test.ps1 deletes it again, and each case checks
# that it is gone. The last case signs a small amd64 image and its stamped catalog
# with WDK 7.1's MakeCat and SignTool, and runs only with -Wdk (or
# RDCU_WDK71); without it, it is said not to have run.
#
# Exit 0 when every case behaved as expected, 1 otherwise.

[CmdletBinding()]
param(
    [string]$WorkDir = "",
    [string]$Wdk = "",
    [switch]$Keep
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "pe-fixture.psm1") -Force

$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "..")).Path
if ($WorkDir -eq "") { $WorkDir = [System.IO.Path]::GetTempPath() }
if (-not (Test-Path -LiteralPath $WorkDir -PathType Container)) { New-Item -ItemType Directory -Path $WorkDir | Out-Null }
$WorkDir = (Resolve-Path -LiteralPath $WorkDir).Path
$runDir = Join-Path $WorkDir ("rdcu-signtest-" + [guid]::NewGuid().ToString("N"))
if (Test-Path -LiteralPath $runDir) { Write-Host "ERROR: $runDir already exists; nothing was written."; exit 1 }
New-Item -ItemType Directory -Path $runDir | Out-Null
if ($Wdk -eq "" -and $env:RDCU_WDK71) { $Wdk = $env:RDCU_WDK71 }
$powershell = (Get-Process -Id $PID).Path

# The stand-in repository and the folder outside it.
$fx = Join-Path $runDir "tree"
$out = Join-Path $runDir "keys"
foreach ($d in @($fx, (Join-Path $fx "scripts"), $out)) { New-Item -ItemType Directory -Path $d | Out-Null }
foreach ($f in @("sign-test.ps1", "common.psm1", "check-keys.ps1", "driverver.ps1", "stamp-catalog-date.py", "class-release-files.sha256")) {
    Copy-Item -LiteralPath (Join-Path $repo "scripts\$f") -Destination (Join-Path $fx "scripts\$f")
}
New-Item -ItemType Directory -Path (Join-Path $fx "src\wdm") | Out-Null
Copy-Item -LiteralPath (Join-Path $repo "src\wdm\class.commit") -Destination (Join-Path $fx "src\wdm\class.commit")
# The stand-in package carries no UAS set, which the signing reads from the
# installer's declaration (design record 0072, section 2.4): this one declares none.
New-Item -ItemType Directory -Path (Join-Path $fx "src\installer") | Out-Null
[System.IO.File]::WriteAllText((Join-Path $fx "src\installer\rdcu_inst_parts.c"), "#define INST_CARRIES_UAS    0`r`n")
$sign = Join-Path $fx "scripts\sign-test.ps1"

function New-Password {
    # 32 characters from the system's cryptographic generator, letters and
    # digits, each byte taken only below the largest multiple of 62 so that
    # every character is equally likely.
    $alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
    $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    $sb = New-Object System.Text.StringBuilder
    $b = New-Object byte[] 1
    try {
        while ($sb.Length -lt 32) {
            $rng.GetBytes($b)
            if ($b[0] -lt 248) { [void]$sb.Append($alphabet[$b[0] % 62]) }
        }
    } finally { $rng.Dispose() }
    return $sb.ToString()
}

function Write-Ascii([string]$Path, [string]$Text) {
    [System.IO.File]::WriteAllBytes($Path, [System.Text.Encoding]::ASCII.GetBytes($Text))
}

$pw = New-Password
$pwOther = New-Password

$script:failed = 0
$script:ran = 0
$script:leaked = @()
$stores = @("Cert:\CurrentUser\My", "Cert:\CurrentUser\CA")
$subject = "CN=rdc-usb drivers - test signing (not trusted)"
$junction = Join-Path $out "j"
$thumb = ""

function Invoke-Sign([string[]]$Arguments) {
    # Every stream of the run, as one text. Its standard input is empty, so a
    # run that fell back to the console would read no password and stop.
    # What the run writes to its error stream is read as output, not raised
    # here.
    # The current user's My and CA stores before and after: a certificate the
    # run left there is this run's, counted against the case and removed
    # (from My with its key) in the run's last step. A store that cannot be
    # read stops the whole run, which then fails.
    $before = Get-StoreEntries
    $ErrorActionPreference = "Continue"
    $o = "" | & $powershell -NoProfile -ExecutionPolicy Bypass -File $sign @Arguments *>&1 | Out-String
    $code = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
    $new = @(Get-StoreEntries | Where-Object { $before -notcontains $_ })
    $script:leaked += $new
    return @{ Exit = $code; Out = $o; Leaked = $new }
}

function Get-StoreEntries {
    $e = @()
    # The test certificate's subject alone: what another program keeps there
    # is neither read nor touched.
    foreach ($s in $stores) { $e += @(Get-ChildItem -LiteralPath $s -ErrorAction Stop | Where-Object { $_.Subject -eq $subject } | ForEach-Object { "$s\" + $_.Thumbprint }) }
    return $e
}

function Test-HasPassword([string]$Text) {
    # Whole, or spread over lines or spaced out: every white-space character
    # is taken out first (the passwords are letters and digits alone).
    $flat = [System.Text.RegularExpressions.Regex]::Replace($Text, '\s', '')
    foreach ($s in @($pw, $pwOther)) {
        if ($Text.IndexOf($s, [System.StringComparison]::Ordinal) -ge 0 -or $flat.IndexOf($s, [System.StringComparison]::Ordinal) -ge 0) { return $true }
    }
    return $false
}

function Test-Case([string]$Name, $Run, [int]$WantExit, [string]$WantText, [string[]]$Absent = @()) {
    $script:ran++
    $why = @()
    if ($Run.Exit -ne $WantExit) { $why += "exit $($Run.Exit), wanted $WantExit" }
    if ($WantText -ne "" -and $Run.Out.IndexOf($WantText, [System.StringComparison]::OrdinalIgnoreCase) -lt 0) { $why += "the output does not say '$WantText'" }
    $shown = Test-HasPassword $Run.Out
    if ($shown) { $why += "a password is in the output" }
    if ($Run.Leaked.Count -ne 0) { $why += "left in the store: $($Run.Leaked -join ', ')" }
    foreach ($a in $Absent) { if (Test-Path -LiteralPath $a) { $why += "$a was made" } }
    if ($why.Count -eq 0) { Write-Host "PASS: $Name" }
    else {
        $script:failed++
        Write-Host "FAIL: $Name ($($why -join '; '))"
        # The output only when it holds no password in any form looked for.
        if (-not $shown) { Write-Host $Run.Out } else { Write-Host "(the output is not shown: it holds a password)" }
    }
}

function Test-StoreClean([string]$Name, [string]$Thumb) {
    $script:ran++
    if ($Thumb -eq "") { $script:failed++; Write-Host "FAIL: $Name (no thumbprint to look for)"; return }
    $left = @()
    foreach ($s in $stores) {
        if (Test-Path -LiteralPath "$s\$Thumb") { $left += $s }
    }
    if ($left.Count -eq 0) { Write-Host "PASS: $Name" } else { $script:failed++; Write-Host "FAIL: $Name (the certificate $Thumb is left in $($left -join ', '))" }
}

$good = Join-Path $out "good.pass"
Write-Ascii $good ($pw + "`r`n")
$pfx = Join-Path $out "k.pfx"
$cer = Join-Path $out "k.cer"

$oldDate = $env:RDCU_DRIVERVER_DATE
try {
    $env:RDCU_DRIVERVER_DATE = $null
    # ---- where the password file may lie ----------------------------------------------
    $inside = Join-Path $fx "inside.pass"
    Write-Ascii $inside $pw
    Test-Case "a password file inside the repository is refused (-Create)" (Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", $inside)) 1 "the password file must be outside this repository" @($pfx, $cer)

    New-Item -ItemType Junction -Path $junction -Target $fx | Out-Null
    Test-Case "a password file reached through a junction into the repository is refused" (Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", (Join-Path $junction "inside.pass"))) 1 "the password file must be outside this repository" @($pfx, $cer)
    # The link alone, not what it points at.
    [System.IO.Directory]::Delete($junction)

    Test-Case "a missing password file is refused (-Create)" (Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", (Join-Path $out "none.pass"))) 1 "no password file at" @($pfx, $cer)

    $linked = Join-Path $out "linked.pass"
    Write-Ascii $linked $pw
    New-Item -ItemType HardLink -Path (Join-Path $out "linked2.pass") -Target $linked | Out-Null
    Test-Case "a password file with a second hard link is refused" (Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", $linked)) 1 "has 2 hard links" @($pfx, $cer)

    Test-Case "a folder as the password file is refused" (Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", $out)) 1 "is not a file" @($pfx, $cer)

    $asCer = Join-Path $out "c.cer"
    Write-Ascii $asCer $pw
    Test-Case "the .cer as the password file is refused" (Invoke-Sign @("-Create", "-Pfx", (Join-Path $out "c.pfx"), "-PasswordFile", $asCer)) 1 "neither the .pfx nor its .cer" @((Join-Path $out "c.pfx"))

    # ---- what it may hold -------------------------------------------------------------
    $empty = Join-Path $out "empty.pass"
    Write-Ascii $empty "`r`n"
    Test-Case "an empty password file is refused" (Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", $empty)) 1 "is empty" @($pfx, $cer)

    $bom = Join-Path $out "bom.pass"
    [System.IO.File]::WriteAllBytes($bom, [byte[]](@(0xEF, 0xBB, 0xBF) + [System.Text.Encoding]::ASCII.GetBytes($pw)))
    Test-Case "a password file with a byte-order mark is refused, the password not shown" (Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", $bom)) 1 "not printable ASCII" @($pfx, $cer)

    $two = Join-Path $out "two.pass"
    Write-Ascii $two ($pw + "`r`n" + $pwOther + "`r`n")
    Test-Case "a password file of two lines is refused, neither shown" (Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", $two)) 1 "not printable ASCII" @($pfx, $cer)

    $long = Join-Path $out "long.pass"
    Write-Ascii $long ($pw * 33)
    Test-Case "a password file longer than 1024 bytes is refused, the password not shown" (Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", $long)) 1 "longer than 1024 bytes" @($pfx, $cer)

    # ---- -Create with the password file ----------------------------------------------
    $r = Invoke-Sign @("-Create", "-Pfx", $pfx, "-PasswordFile", $good)
    Test-Case "-Create with a password file outside the repository makes the key, the password not shown" $r 0 "test key made"
    $thumb = ""
    $script:ran++
    try {
        $sec = New-Object System.Security.SecureString
        foreach ($c in $pw.ToCharArray()) { $sec.AppendChar($c) }
        $data = Get-PfxData -FilePath $pfx -Password $sec
        $thumb = @($data.EndEntityCertificates)[0].Thumbprint
        if (-not (Test-Path -LiteralPath $cer)) { throw "no .cer beside the .pfx" }
        Write-Host "PASS: the key made opens under the password of the file"
    } catch { $script:failed++; Write-Host "FAIL: the key made opens under the password of the file ($($_.Exception.Message))" }
    Test-StoreClean "-Create leaves nothing in the store" $thumb

    # ---- signing with the password file ----------------------------------------------
    # A stand-in WDK for the cases that stop before any tool runs: sign-test.ps1
    # only looks for the two files before it reads the key.
    $fakeWdk = Join-Path $runDir "wdk"
    New-Item -ItemType Directory -Path (Join-Path $fakeWdk "bin\x86") | Out-Null
    foreach ($t in @("makecat.exe", "SignTool.exe")) { Write-Ascii (Join-Path $fakeWdk "bin\x86\$t") "" }
    $pkg = Join-Path $runDir "pkg"
    $x64 = Join-Path $pkg "nt-x64"
    New-Item -ItemType Directory -Path $x64 | Out-Null
    Write-Ascii (Join-Path $x64 "rdcuxhci.inf") ("[Version]`r`nSignature=`"`$Windows NT`$`"`r`nCatalogFile=rdcuxhci.cat`r`n`r`n[SourceDisksNames]`r`n1=`"disk`",,,`r`n`r`n[SourceDisksFiles]`r`nrdcuxhci.sys=1`r`n")
    [System.IO.File]::WriteAllBytes((Join-Path $x64 "rdcuxhci.sys"), (New-PeFixture -Arch amd64 -Imports @(@{ Module = "ntoskrnl.exe"; Names = @("IoCreateDevice") })))

    $catalogPath = Join-Path $x64 "rdcuxhci.cat"
    $r = Invoke-Sign @("-Release", "-Package", $pkg, "-Pfx", $pfx, "-PasswordFile", $good, "-Wdk", $fakeWdk)
    Test-Case "release signing without the cut date is refused" $r 1 "-Release requires RDCU_DRIVERVER_DATE" @($catalogPath)

    $wrong = Join-Path $out "wrong.pass"
    Write-Ascii $wrong $pwOther
    Test-Case "signing with a wrong password file stops, neither password shown" (Invoke-Sign @("-Package", $pkg, "-Pfx", $pfx, "-PasswordFile", $wrong, "-Wdk", $fakeWdk)) 1 "could not be opened" @((Join-Path $x64 "rdcuxhci.cat"))

    Test-Case "signing with a password file inside the repository is refused" (Invoke-Sign @("-Package", $pkg, "-Pfx", $pfx, "-PasswordFile", $inside, "-Wdk", $fakeWdk)) 1 "the password file must be outside this repository" @((Join-Path $x64 "rdcuxhci.cat"))

    Test-Case "signing with a missing password file is refused" (Invoke-Sign @("-Package", $pkg, "-Pfx", $pfx, "-PasswordFile", (Join-Path $out "none.pass"), "-Wdk", $fakeWdk)) 1 "no password file at" @((Join-Path $x64 "rdcuxhci.cat"))

    # The .cer beside the .pfx a symbolic link to the password file: refused
    # by the object it is, not its name. Making the link needs the right to
    # make symbolic links; without it the case is said not to have run.
    $sPfx = Join-Path $out "s.pfx"
    Copy-Item -LiteralPath $pfx -Destination $sPfx
    $made = $false
    try { New-Item -ItemType SymbolicLink -Path (Join-Path $out "s.cer") -Target $good -ErrorAction Stop | Out-Null; $made = $true } catch { }
    if ($made) {
        Test-Case "a .cer that is a symbolic link to the password file is refused" (Invoke-Sign @("-Package", $pkg, "-Pfx", $sPfx, "-PasswordFile", $good, "-Wdk", $fakeWdk)) 1 "neither the .pfx nor its .cer" @((Join-Path $x64 "rdcuxhci.cat"))
        Remove-Item -LiteralPath (Join-Path $out "s.cer")
    } else {
        Write-Host "NOT RUN: a .cer that is a symbolic link to the password file (no right to make a symbolic link here)"
    }

    if ($Wdk -ne "" -and (Test-Path -LiteralPath (Join-Path $Wdk "bin\x86\SignTool.exe"))) {
        $env:RDCU_DRIVERVER_DATE = "02/03/2001"
        $r = Invoke-Sign @("-Release", "-Package", $pkg, "-Pfx", $pfx, "-PasswordFile", $good, "-Wdk", $Wdk)
        Test-Case "release signing with the password file signs the image and the stamped catalog" $r 0 "test-signed by the certificate"
        $script:ran++
        if ((Test-Path -LiteralPath $catalogPath) -and
            [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($catalogPath)) -cmatch '\x17\x0d010203000000Z') {
            Write-Host "PASS: the signed catalog carries the pinned ThisUpdate"
        } else {
            $script:failed++
            Write-Host "FAIL: the signed catalog is missing the pinned ThisUpdate"
        }
        $script:ran++
        $bad = @()
        foreach ($f in @("rdcuxhci.sys", "rdcuxhci.cat")) {
            $s = Get-AuthenticodeSignature -LiteralPath (Join-Path $x64 $f)
            if ($null -eq $s.SignerCertificate -or $s.SignerCertificate.Thumbprint -ne $thumb) { $bad += $f }
        }
        if ($bad.Count -eq 0) { Write-Host "PASS: the image and the catalog carry the key's signature" } else { $script:failed++; Write-Host "FAIL: no signature by $thumb on $($bad -join ', ')" }
        Test-StoreClean "signing leaves nothing in the store" $thumb
    } else {
        Write-Host "NOT RUN: signing with the password file (no WDK 7.1: -Wdk or RDCU_WDK71)"
    }
} catch {
    $script:failed++
    Write-Host "FAIL: the run stopped: $($_.Exception.Message)"
} finally {
    $env:RDCU_DRIVERVER_DATE = $oldDate
    $pw = $null
    $pwOther = $null
    # A certificate a case left in the store is removed here only when it is
    # this run's own key: by its thumbprint, from My with its key.
    foreach ($e in @($script:leaked | Sort-Object -Unique)) {
        if ($thumb -ne "" -and $e.EndsWith("\" + $thumb) -and (Test-Path -LiteralPath $e)) {
            if ($e.StartsWith("Cert:\CurrentUser\My")) { Remove-Item -LiteralPath $e -DeleteKey -ErrorAction SilentlyContinue } else { Remove-Item -LiteralPath $e -ErrorAction SilentlyContinue }
        }
        if (Test-Path -LiteralPath $e) { $script:failed++; Write-Host "FAIL: $e is still in the store; delete it with Remove-Item" }
    }
    # The junction first, as a link alone, so that removing the tree never
    # walks through it.
    if (Test-Path -LiteralPath $junction) { [System.IO.Directory]::Delete($junction) }
    if (-not $Keep) {
        Remove-Item -LiteralPath $runDir -Recurse -Force -ErrorAction SilentlyContinue
        if (Test-Path -LiteralPath $runDir) { $script:failed++; Write-Host "FAIL: $runDir could not be removed whole; its key and password files are to be deleted by hand" }
    }
}

Write-Host ""
if ($script:failed -ne 0) { Write-Host "ERROR: $($script:failed) of $($script:ran) cases failed"; exit 1 }
Write-Host "OK: $($script:ran) cases passed"
exit 0
