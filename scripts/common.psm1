# common.psm1 - helpers the build and its checks share. Import it with
# Import-Module; it is a module rather than a script to dot-source because
# PowerShell refuses to dot-source a file whose language mode differs from
# the caller's, and a module may be loaded across that line.
#
# Get-RepoRoot and the Write-Step, Write-Ok and Write-Err shapes are adapted
# from xHCI98's scripts\common.ps1 (the colours dropped, so a log reads the
# same as the console).
# Adapted in part from xHCI98 (https://github.com/yeokm1/xhci98), scripts/common.ps1; see docs/legal-provenance.md.
#
# Windows PowerShell 5.1 is the floor: it ships with every Windows the build
# host is expected to be, so the checks need nothing installed.

Set-StrictMode -Version 2.0

function Get-RepoRoot {
    return (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "..")).Path
}

function Get-Wdk71MakeCat {
    param([string]$Root = (Get-RepoRoot), [string]$Wdk)
    if (-not $Wdk) { $Wdk = $env:RDCU_WDK71 }
    if (-not $Wdk) { $Wdk = Join-Path $Root "tools\WinDDK71" }
    $makecat = [IO.Path]::Combine($Wdk, "bin\x86\makecat.exe")
    # The caller can change directories before invoking MakeCat.
    try {
        return $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($makecat)
    } catch [System.Management.Automation.DriveNotFoundException] {
        # Leave the attempted path for the caller's missing-tool diagnostic.
        return $makecat
    }
}

function Write-Step {
    param([string]$Message)
    Write-Host ""
    Write-Host "== $Message"
}

function Write-Ok {
    param([string]$Message)
    Write-Host "OK: $Message"
}

# The environment variable that names the rdc-usb-function-drivers checkout:
# RDCU_FUNCTION_DIR; RDCU_CLASS_DIR, its name while the repository was
# rdc-usb-class-drivers, is still read for one release, with a notice.
# Returns the folder named, or $null when neither is set.
function Get-FunctionDriversEnvDir {
    if ($env:RDCU_FUNCTION_DIR) { return $env:RDCU_FUNCTION_DIR }
    if ($env:RDCU_CLASS_DIR) {
        Write-Host "WARNING: RDCU_CLASS_DIR is deprecated and is read for one more release; set RDCU_FUNCTION_DIR instead" -ForegroundColor Yellow
        return $env:RDCU_CLASS_DIR
    }
    return $null
}

function Write-Err {
    param([string]$Message)
    Write-Host "ERROR: $Message"
}

function Invoke-Git {
    # A git failure must stop the caller: a check that read an empty file list
    # because git could not run would report a clean tree it never looked at.
    param([string]$Root, [string[]]$Arguments)
    # stderr is left to the console: under Windows PowerShell 5.1 a 2>&1
    # redirect turns each stderr line into an error record, which stops a
    # caller running with ErrorActionPreference Stop on a mere warning.
    $out = & git -C $Root @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw ("git {0} failed in {1} (exit {2})" -f ($Arguments -join " "), $Root, $LASTEXITCODE)
    }
    if ($null -eq $out) { return "" }
    return ($out -join "`n")
}

function Get-SourceFiles {
    # The files the rules apply to: every file git tracks, and every file not
    # yet added that .gitignore does not exclude, so a new file is checked
    # before it is committed rather than after. Paths come back relative to
    # $Root with forward slashes, as git prints them.
    #
    # A gitlink (an embedded repository, as rdc-usb-core will be, task 0.6) is
    # skipped: it is a directory here, and its own repository checks its text.
    param([string]$Root)

    $gitlinks = @{}
    $staged = Invoke-Git $Root @("ls-files", "-s", "-z")
    foreach ($entry in ($staged -split "`0")) {
        if ($entry -match "^160000 [0-9a-f]+ \d+`t(.+)$") { $gitlinks[$Matches[1]] = $true }
    }

    $listed = Invoke-Git $Root @("ls-files", "-z", "--cached", "--others", "--exclude-standard")
    $files = New-Object System.Collections.Generic.List[string]
    $seen = @{}
    foreach ($rel in ($listed -split "`0")) {
        if ($rel -eq "" -or $rel.EndsWith("/")) { continue }
        if ($gitlinks.ContainsKey($rel) -or $seen.ContainsKey($rel)) { continue }
        $seen[$rel] = $true
        # A tracked file deleted in the working tree has no bytes to check;
        # the commit that deletes it is what git will record.
        if (-not (Test-Path -LiteralPath (Join-Path $Root $rel) -PathType Leaf)) { continue }
        $files.Add($rel)
    }
    return ,$files.ToArray()
}

function Get-SupersededCoreFiles {
    # The files of rdc-usb-core that this repository's
    # src\include replaces, so that a build stages this repository's copy
    # and not the core's: rdcu_streams.h, since the maintainers' split of the
    # streams header (roadmap question 123, design record 0011, section 5.6),
    # the arrived declarations unchanged in it. The core's copy stays until
    # the executor's move switches xhci_stream.c to rdcustream.h. Only a
    # name src\include under $Root holds is returned.
    param([string]$Root)
    return @(@("rdcu_streams.h") | Where-Object { Test-Path -LiteralPath (Join-Path $Root "src\include\$_") -PathType Leaf })
}

function Get-CoreStageFolders {
    # Paths relative to the core checkout, also used as Git pathspecs.
    return @("src/xhci", "src/include")
}

function Resolve-CoreRoot {
    # The core's checkout for a build: -CoreDir as given, else the
    # environment variable RDCU_CORE_ROOT, else ..\rdc-usb-core beside the
    # tree (design record 0018, question 390). Not resolved or checked here:
    # Get-CoreStageFiles checks it.
    param([string]$Root, [string]$CoreDir = "")
    if ($CoreDir -ne "") { return $CoreDir }
    if ($env:RDCU_CORE_ROOT) { return $env:RDCU_CORE_ROOT }
    return (Join-Path $Root "..\rdc-usb-core")
}

function Get-EhciOwnStageFiles {
    param([string]$Root)

    Get-ChildItem -LiteralPath (Join-Path $Root "src\wdm\ehci") -File | Where-Object {
        $_.Extension -in @(".c", ".h", ".rc") -or $_.Name -in @("sources", "makefile")
    }

    $shared = @(
        "src\include\rdcu_version.h"
        # The start-failure record's layout and builder (design record 0261).
        "src\include\rdcu_sfr.h"
        # The controller's \DosDevices names, their pure half, built by path from
        # src\wdm (design record 0020, section 3.1).
        "src\wdm\rdcu_dname.c"
        "src\wdm\rdcu_dname.h"
        # A whole CDC device's compatible-id triple, the pure half rdcuxhci.sys shares,
        # built by path from src\wdm (design record 0251).
        "src\wdm\rdcu_usbid.c"
        "src\wdm\rdcu_usbid.h"
        # Which kernel, asked by fact: the helper and its DriverEntry macro, built
        # by path from src\wdm (design record 0025, sections 3 and 9.3).
        "src\wdm\rdcuplat.c"
        "src\wdm\rdcuplat.h"
        "src\wdm\rdcuplatp.h"
        # The register window mapped and the mapping held to its address (design
        # record 0271, section 3.1).
        "src\wdm\rdcumap.h"
        # The start's check beside WINUSB's NT driver, its pure and kernel halves,
        # built by path from src\wdm (design record 0061, section 7 and step 5).
        "src\wdm\rdcu_coex.c"
        "src\wdm\rdcu_coex.h"
        "src\wdm\rdcu_coexk.c"
        "src\wdm\rdcu_coexk.h"
        # The log export's door, its pure half and the request's layout, built by
        # path from src\wdm and src\include (design record 0064, section 4).
        "src\wdm\rdcu_lgx.c"
        "src\wdm\rdcu_lgx.h"
        "src\include\rdculogx.h"
        # The one logging scale's table (design record 0064, section 9.3).
        "src\include\rdculvl.h"
    )
    foreach ($path in $shared) {
        Get-Item -LiteralPath (Join-Path $Root $path)
    }
}

function Get-CoreStageFiles {
    # The core's files a build stages, flat, from the checkout $CoreRoot
    # (design record 0018, section 3): the C files and headers of each folder
    # of Get-CoreStageFolders in turn. The core keeps one copy of each file,
    # so a name found in two of those folders is a fault and stops the build
    # (this throws), as does a missing folder. The local headers listed by
    # Get-SupersededCoreFiles take precedence over the core's copies.
    # With -Names, only the files of those names, each of which must be found.
    # Returns the files as FileInfo objects, in the order read; a caller
    # takes them with @( ).
    param([string]$Root, [string]$CoreRoot, [string[]]$Names = @())
    if (-not (Test-Path -LiteralPath (Join-Path $CoreRoot "src\include") -PathType Container)) {
        throw "$CoreRoot holds no src\include: -CoreDir names rdc-usb-core's checkout, its root"
    }
    $superseded = @(Get-SupersededCoreFiles $Root)
    $seen = @{}
    $out = @()
    foreach ($f in Get-CoreStageFolders) {
        $dir = Join-Path $CoreRoot ($f.Replace("/", "\"))
        if (-not (Test-Path -LiteralPath $dir -PathType Container)) {
            throw "rdc-usb-core at $CoreRoot has no $f"
        }
        foreach ($c in @(Get-ChildItem -LiteralPath $dir -File | Sort-Object Name)) {
            if ($c.Extension -notin @(".c", ".h")) { continue }
            $k = $c.Name.ToLowerInvariant()
            if ($superseded -contains $k) { continue }
            if ($seen.ContainsKey($k)) { throw "$($c.Name) is in both $($seen[$k]) and $f of rdc-usb-core at $CoreRoot; the core keeps one copy of each file" }
            $seen[$k] = $f
            $out += $c
        }
    }
    if ($Names.Count -gt 0) {
        $want = @($Names | ForEach-Object { $_.ToLowerInvariant() })
        foreach ($n in $want) {
            if (-not $seen.ContainsKey($n)) { throw "rdc-usb-core at $CoreRoot has no $n in $((Get-CoreStageFolders) -join ', ')" }
        }
        $out = @($out | Where-Object { $want -contains $_.Name.ToLowerInvariant() })
    }
    return $out
}

function Set-ImagePdbName {
    # The name of the .pdb in an image the DDK's linker made, without the
    # folder it was built in (scripts\pe-paths.py; docs\build-and-test.md, "No
    # build path in an image"). Returns $true when done; a failure is printed.
    # RDCU_PYTHON, else python, as the builds' other Python steps.
    param([string]$Image)
    $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
    $o = @(& $python "-I" (Join-Path $PSScriptRoot "pe-paths.py") "pdb" $Image 2>&1 | ForEach-Object { "$_" })
    if ($LASTEXITCODE -eq 0) { return $true }
    $o | ForEach-Object { Write-Host "  $_" }
    return $false
}

function Copy-NamedSource {
    # A source file copied into a stage; a C file with a #line before its
    # first line naming it without its folder, so that a kit's macro that
    # takes __FILE__ puts no build path into the image. Line numbers stay.
    param([System.IO.FileInfo]$File, [string]$Stage)
    if ($File.Extension -ne ".c") { Copy-Item -LiteralPath $File.FullName -Destination $Stage; return }
    $line = [System.Text.Encoding]::ASCII.GetBytes("#line 1 ""$($File.Name)""`r`n")
    $body = [System.IO.File]::ReadAllBytes($File.FullName)
    [System.IO.File]::WriteAllBytes((Join-Path $Stage $File.Name), [byte[]]($line + $body))
}

function New-NamedKitHeaders {
    # A folder in a stage with the kit's headers whose inline routines take
    # __FILE__ in a checked build (WDK 7.1's wdm.h), each with a #line before
    # its first line naming it without the kit's folder. The caller puts it
    # first on the compiler's include path by the variable CL, which cl.exe
    # reads before its command line. The kit itself is not changed, and nothing
    # of it is tracked: the stage is under out\. Returns the folder.
    param([string]$Kit, [string]$Stage)
    $to = Join-Path $Stage "kitinc"
    [void](New-Item -ItemType Directory -Path $to -Force)
    foreach ($n in @("wdm.h")) {
        $from = Join-Path $Kit "inc\ddk\$n"
        if (-not (Test-Path -LiteralPath $from -PathType Leaf)) { throw "no $from" }
        $line = [System.Text.Encoding]::ASCII.GetBytes("#line 1 ""$n""`r`n")
        $body = [System.IO.File]::ReadAllBytes($from)
        [System.IO.File]::WriteAllBytes((Join-Path $to $n), [byte[]]($line + $body))
    }
    return $to
}

function Get-PinnedCheckout {
    # The checkout a build takes a pinned repository from: $Checkout itself
    # when its head is the commit the pin file names, with its working tree as
    # it stands; else a clone of it at that commit, obj\pins\<repository>-
    # <commit> under $Root, made once and used again. Multiple pins can
    # name the same commit or different commits of one repository. The
    # clone shares the checkout's objects and only reads the checkout.
    # Throws when the pin names no commit of it, or an existing clone
    # there is dirty or at a different commit.
    param([string]$Root, [string]$PinFile, [string]$Checkout)
    $pin = @(Get-Content -LiteralPath $PinFile | Where-Object { $_ -notmatch "^\s*(#|$)" })
    if ($pin.Count -ne 1 -or $pin[0].Trim() -notmatch "^[0-9a-f]{40}$") { throw "$PinFile holds no single 40-digit commit" }
    $pin = $pin[0].Trim()
    if (-not (Test-Path -LiteralPath $Checkout -PathType Container)) { throw "no checkout at $Checkout, which $PinFile pins" }
    $Checkout = (Resolve-Path -LiteralPath $Checkout).Path
    # git's own progress goes to stderr, which is no error here.
    $ErrorActionPreference = "Continue"
    $head = "$(& git -C $Checkout rev-parse HEAD 2>$null)".Trim()
    if ($head -eq $pin) { return $Checkout }
    & git -C $Checkout cat-file -e "$pin^{commit}" 2>$null
    if ($LASTEXITCODE -ne 0) { throw "$Checkout holds no commit $pin, which $PinFile names" }
    $top = "$(& git -C $Checkout rev-parse --show-toplevel 2>$null)".Trim()
    $to = Join-Path $Root ("obj\pins\{0}-{1}" -f [System.IO.Path]::GetFileName($top), $pin.Substring(0, 12))
    if (-not (Test-Path -LiteralPath $to -PathType Container)) {
        $tmp = "$to.$PID"
        $gitStep = "git clone"
        $gitOutput = @(& git clone -q --shared --no-checkout $top $tmp 2>&1)
        if ($LASTEXITCODE -eq 0) {
            $gitStep = "git checkout"
            $gitOutput = @(& git -C $tmp checkout -q --detach $pin 2>&1)
        }
        $gitExit = $LASTEXITCODE
        if ($gitExit -ne 0) {
            if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Recurse -Force }
            $detail = $gitOutput | ForEach-Object {
                if ($_ -is [System.Management.Automation.ErrorRecord]) { $_.TargetObject } else { $_ }
            } | Where-Object { $_ }
            throw "no clone of $top at $pin could be made in $tmp ($gitStep exit $gitExit): $($detail -join ' ')"
        }
        Move-Item -LiteralPath $tmp -Destination $to
    }
    $at = "$(& git -C $to rev-parse HEAD 2>$null)".Trim()
    $dirty = @(& git -C $to status --porcelain 2>$null)
    if ($LASTEXITCODE -ne 0 -or $at -ne $pin -or $dirty.Count -gt 0) { throw "$to is not a clean checkout of ${pin}: remove it" }
    Write-Host "$Checkout is at $head; built from its commit $pin, which $PinFile names, in $to"
    return $to
}

# Keep packaging blocked through cleanup, validation and publication.
function Start-BuildOutput([string]$Dest, [string]$Name, [string[]]$Files) {
    $clean = $true
    try {
        $directory = New-Item -ItemType Directory -Path $Dest -Force -ErrorAction Stop
        $pending = Join-Path $directory.FullName "$Name.pending"
        if (-not (Test-Path -LiteralPath $pending -PathType Leaf)) {
            [System.IO.File]::WriteAllText($pending, "")
        }
    } catch {
        Write-Err "cannot mark $Name output for rebuild in $Dest ($($_.Exception.Message))"
        # Invalidate the old files where possible even without a marker.
        $clean = $false
    }
    foreach ($file in $Files) {
        $published = Join-Path $Dest $file
        for ($attempt = 1; $attempt -le 3; $attempt++) {
            try {
                if (Test-Path -LiteralPath $published -ErrorAction Stop) {
                    Remove-Item -LiteralPath $published -Force -ErrorAction Stop
                }
                break
            } catch {
                if ($attempt -eq 3) {
                    Write-Err "cannot remove stale $published after $attempt attempts ($($_.Exception.Message))"
                    $clean = $false
                } else {
                    Start-Sleep -Milliseconds 200
                }
            }
        }
    }
    return $clean
}

function Complete-BuildOutput([string]$Dest, [string]$Name) {
    $pending = Join-Path $Dest "$Name.pending"
    try {
        Remove-Item -LiteralPath $pending -Force -ErrorAction Stop
    } catch {
        Write-Err "cannot clear rebuild marker $pending ($($_.Exception.Message))"
        return $false
    }
    return $true
}

# Check every package-table path that can feed the shared 9x media folder.
function Assert-9xOfferNames([string]$Root) {
    $text = [IO.File]::ReadAllText((Join-Path $Root 'src/installer/rdcu_inst_core.c'))
    $table = [regex]::Match($text, '(?s)const\s+INST_PKG_FILE\s+instPkgFiles\s*\[\s*\]\s*=\s*\{(.*?)\n\};')
    if (-not $table.Success) { throw "src/installer/rdcu_inst_core.c: package table instPkgFiles not found" }
    $body = [regex]::Replace($table.Groups[1].Value, '(?s)/\*.*?\*/', '')
    $seen = @{}
    $rows = [regex]::Matches($body, '\{\s*"[^"]+"\s*,\s*\{\s*"([^"]+)"')
    foreach ($row in $rows) {
        $rel = $row.Groups[1].Value.Replace('\\', '\')
        if ($rel -match '^USBDRV\x5c(?:test\x5c)?[^\x5c]+\x5c98-me\x5c([^\x5c]+)$' -and
            $rel -notlike 'USBDRV\storage\*' -and $Matches[1] -notlike 'README.*' -and $Matches[1] -ine 'README') {
            $leaf = $Matches[1]
            if ($seen.ContainsKey($leaf)) {
                throw "Shared 9x offer name collision: $($seen[$leaf]) and $rel"
            }
            $seen[$leaf] = $rel
        }
    }
}

Export-ModuleMember -Function Get-EhciOwnStageFiles, Assert-9xOfferNames, Start-BuildOutput, Complete-BuildOutput, Get-Wdk71MakeCat, Get-FunctionDriversEnvDir, Get-PinnedCheckout, New-NamedKitHeaders, Set-ImagePdbName, Copy-NamedSource, Get-RepoRoot, Write-Step, Write-Ok, Write-Err, Invoke-Git, Get-SourceFiles, Get-SupersededCoreFiles, Get-CoreStageFolders, Resolve-CoreRoot, Get-CoreStageFiles
