# DriverVer and release version stamping for the Windows build and packages.
#
# Windows INF templates carry date and version tokens. The build takes the
# date from RDCU_DRIVERVER_DATE (MM/dd/yyyy) or the local calendar and the
# version from src/include/rdcu_version.h. Released function-driver INFs keep their
# original date, version and bytes.
#
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

$script:DriverVerToken = "@DRIVERVER_DATE@"
$script:WindowsVersionToken = "@RDCU_WINDOWS_VERSION@"
$script:WindowsVersionParts = @("MAJOR", "MINOR", "PATCH", "BUILD")

function Get-WindowsVersion {
    param([string]$Root)
    $header = Join-Path $Root "src\include\rdcu_version.h"
    $text = [IO.File]::ReadAllText($header)
    $parts = foreach ($part in $script:WindowsVersionParts) {
        $definitions = [regex]::Matches($text, "(?m)^[ 	]*#define[ 	]+RDCU_VERSION_$part\b[^\r\n]*")
        if ($definitions.Count -ne 1 -or $definitions[0].Value -cnotmatch "^[ 	]*#define[ 	]+RDCU_VERSION_$part[ 	]+(0|[1-9][0-9]{0,2})[ 	]*$" -or [int]$Matches[1] -gt 255) {
            throw "${header}: RDCU_VERSION_$part must be defined once as a decimal byte"
        }
        $Matches[1]
    }
    return ($parts -join ".")
}

function Test-DriverVerDate {
    # True when $Text is a calendar date written MM/dd/yyyy.
    param([string]$Text)
    if ($Text -notmatch '^[0-9]{2}/[0-9]{2}/[0-9]{4}$') { return $false }
    $d = [datetime]::MinValue
    return [datetime]::TryParseExact($Text, "MM/dd/yyyy", [Globalization.CultureInfo]::InvariantCulture, [Globalization.DateTimeStyles]::None, [ref]$d)
}

function Get-DriverVerDate {
    # Use the local cut date unless the caller supplied it.
    $v = $env:RDCU_DRIVERVER_DATE
    if ([string]::IsNullOrEmpty($v)) { return (Get-Date).ToString("MM/dd/yyyy", [Globalization.CultureInfo]::InvariantCulture) }
    if (-not (Test-DriverVerDate $v)) { throw "RDCU_DRIVERVER_DATE is '$v', not a date written MM/dd/yyyy" }
    return $v
}

function Get-PinnedReleaseDay {
    # No pin means the caller is using its developer-build behavior.
    if ([string]::IsNullOrEmpty($env:RDCU_DRIVERVER_DATE)) { return }
    return [datetime]::ParseExact((Get-DriverVerDate), "MM/dd/yyyy", [Globalization.CultureInfo]::InvariantCulture)
}

function Set-DriverVerDate {
    # Fill the Windows version token when present. Set the date for both
    # Windows templates and dependency INFs. The date token in a DriverVer line
    # becomes $Date; a DriverVer line that already carries a date (a file of a
    # pin that predates the token) has that date replaced; a text with no
    # DriverVer line is returned as it is.
    param([string]$Text, [string]$Date, [string]$Root)
    if ($Text.Contains($script:WindowsVersionToken)) {
        $Text = $Text.Replace($script:WindowsVersionToken, (Get-WindowsVersion $Root))
    }
    if ($Text.Contains($script:DriverVerToken)) { return $Text.Replace($script:DriverVerToken, $Date) }
    return [regex]::Replace($Text, '(?im)^([ \t]*DriverVer[ \t]*=[ \t]*)[0-9]{2}/[0-9]{2}/[0-9]{4}([ \t]*,)', ('${1}' + $Date + '${2}'))
}

function Get-Windows95Inf {
    # The Windows 95 folder's form of an INF shared with NT 3.1 to 4.0: the
    # lines kept as ";95 " comments for NT are taken into use.
    param([string]$Text)
    return [regex]::Replace($Text, '(?m)^;95 ', '')
}

function Get-InfDriverVer {
    # The first field of each DriverVer line of the INF text (outside comments).
    param([string]$Text)
    $found = New-Object System.Collections.Generic.List[string]
    foreach ($l in ($Text -split "`r`n|`n")) {
        if ($l -match '^[ \t]*DriverVer[ \t]*=[ \t]*([^,;\r\n]*?)[ \t]*(,|;|$)') { $found.Add($Matches[1]) }
    }
    return $found.ToArray()
}

$script:ClassReleaseInventory = Join-Path $PSScriptRoot "class-release-files.sha256"
$script:ClassReleasePin = if (Test-Path -LiteralPath $script:ClassReleaseInventory -PathType Leaf) {
    $pins = @(Get-Content -LiteralPath $script:ClassReleaseInventory -TotalCount 3 |
        Where-Object { $_ -cmatch '^# Pin [a-f0-9]{40}, releases/MANIFEST\.md\.$' })
    if ($pins.Count -ne 1) { throw "class-release-files.sha256 requires one release pin header" }
    $pins[0].Substring(6, 40)
}

function Get-ClassCommit {
    param([string]$Root)
    $path = Join-Path $Root "src\wdm\class.commit"
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { return "" }
    $lines = @(Get-Content -LiteralPath $path | Where-Object { $_ -notmatch "^\s*(#|$)" })
    if ($lines.Count -ne 1 -or $lines[0].Trim() -cnotmatch "^[a-f0-9]{40}$") {
        throw "src/wdm/class.commit must name one 40-digit commit"
    }
    return $lines[0].Trim()
}

function Assert-ClassReleasePin {
    param([string]$Pin)
    if (-not $script:ClassReleasePin -or $Pin -cne $script:ClassReleasePin) {
        throw "src/wdm/class.commit does not match the function-driver release inventory pin"
    }
}
$script:ClassReleaseDate = "12/31/2026"

function Get-ClassReleaseFiles {
    param([string]$Pin)
    $files = @{}
    if ($Pin -and $Pin -ceq $script:ClassReleasePin) {
        foreach ($line in [IO.File]::ReadAllLines($script:ClassReleaseInventory)) {
            if ($line.StartsWith("#")) { continue }
            if ($line -cnotmatch '^([a-f0-9]{64})  ([A-Za-z0-9_/-]+\.[A-Za-z0-9]+)  ([A-Za-z0-9_/-]+\.[A-Za-z0-9]+)$' -or
                $files.ContainsKey($Matches[2])) {
                throw "Invalid class-release-files.sha256 row: $line"
            }
            $files[$Matches[2]] = @{ Hash = $Matches[1]; Source = $Matches[3] }
        }
        if ($files.Count -eq 0) { throw "class-release-files.sha256 has no release file hashes" }
    }
    return $files
}

# Setup uses these digests for the certificate and the signed x64 sets.
function Test-InstallerClassTrustPins {
    param([string]$Source, [hashtable]$Files)
    $pins = [ordered]@{
        FN_TRUST_CERT_SHA256 = "USBDRV/rdc-usb-function-drivers.cer"
        FN_TRUST_UAS_CAT_SHA256 = "nt-x64/rdcuas.cat"
        FN_TRUST_MIDI_CAT_SHA256 = "USBDRV/midi/nt-x64/rdcumidi.cat"
    }
    $audio = "USBDRV/audio/nt-x64/rdcuaud.cat"
    if ($Files.ContainsKey($audio)) {
        $pins["FN_TRUST_AUDIO_CAT_SHA256"] = $audio
    }
    # The 64-bit serial set comes with a later release: until the pinned
    # release has its catalog, the digest is the zero placeholder.
    $serialCat = "USBDRV/serial/nt-x64/rdcuser.cat"
    $serialCatName = "FN_TRUST_SERIAL_CAT_SHA256"
    if ($Files.ContainsKey($serialCat)) {
        $pins[$serialCatName] = $serialCat
    }
    $serialPort = "USBDRV/serial/98-me/rdcusrpd.vxd"
    if ($Files.ContainsKey($serialPort)) {
        $pins["FN_SERIAL_PORT_SHA256"] = $serialPort
    }
    $serialInf = "USBDRV/serial/98-me/rdcuser9.inf"
    if ($Files.ContainsKey($serialInf)) {
        $pins["FN_SERIAL_INF_SHA256"] = $serialInf
    }
    # Preserve string and character literals while removing C comments.
    $code = [regex]::Replace($Source, '("(?:\\.|[^"\\])*"|''(?:\\.|[^''\\])*'')|/\*[\s\S]*?\*/|//[^\r\n]*', {
        param($match)
        if ($match.Groups[1].Success) { return $match.Value }
        return ' '
    })
    foreach ($name in $pins.Keys) {
        $rel = $pins[$name]
        $definitions = [regex]::Matches($code, "(?m)^[ \t]*#[ \t]*define[ \t]+${name}\b[^\r\n]*")
        if (-not $Files.ContainsKey($rel) -or $definitions.Count -ne 1 -or
            $definitions[0].Value -cnotmatch '^[ \t]*#[ \t]*define[ \t]+[A-Z0-9_]+[ \t]+"([a-f0-9]{64})"[ \t]*$' -or
            $Matches[1] -cne $Files[$rel].Hash) {
            "$name must match $rel in class-release-files.sha256"
        }
    }
    if (-not $Files.ContainsKey($serialCat)) {
        $definitions = [regex]::Matches($code, "(?m)^[ \t]*#[ \t]*define[ \t]+${serialCatName}\b[^\r\n]*")
        if ($definitions.Count -ne 1 -or
            $definitions[0].Value -cnotmatch ('^[ \t]*#[ \t]*define[ \t]+[A-Z0-9_]+[ \t]+"' + ('0' * 64) + '"[ \t]*$')) {
            "$serialCatName must be the zero placeholder while class-release-files.sha256 has no $serialCat"
        }
    }
    $uses = [ordered]@{
        fn_trust_add = @{
            Name = "FN_TRUST_CERT_SHA256"
            Pattern = 'return\s+trust_add\(\s*INST_TRUST_FD\s*,\s*"rdc-usb-function-drivers"\s*,\s*path\s*,\s*FN_TRUST_CERT_SHA256\s*\)\s*;'
        }
        fn_catalog_signer = @{
            Name = "FN_TRUST_CERT_SHA256"
            Pattern = 'if\s*\(\s*inst_eq\(digest,\s*FN_TRUST_CERT_SHA256\s*\)\s*\)'
        }
        fn_trust_needed = @{
            Name = "FN_TRUST_UAS_CAT_SHA256"
            Pattern = 'if\s*\(\s*pkg_path\("rdcuas\.cat",\s*catalog,\s*sizeof\(catalog\)\)\s*&&\s*other_hash\(catalog,\s*hash\)\s*==\s*1\s*&&\s*inst_eq\(hash,\s*FN_TRUST_UAS_CAT_SHA256\s*\)\s*\)'
        }
    }
    foreach ($function in $uses.Keys) {
        $use = $uses[$function]
        $bodies = [regex]::Matches($code, "(?ms)^static int ${function}\([^\r\n)]*\)\s*\{(.*?)^\}")
        if ($bodies.Count -ne 1 -or $bodies[0].Groups[1].Value -cnotmatch $use.Pattern -or
            $bodies[0].Groups[1].Value -cmatch '"[a-fA-F0-9]{64}"') {
            "$function must use $($use.Name) for the trust check"
        }
    }
    $rows = [regex]::Matches($code, '(?ms)^\} fnTrustRows\[\]\s*=\s*\{(.*?)^\};')
    $catalogs = [ordered]@{
        "rdcumidi" = "FN_TRUST_MIDI_CAT_SHA256"
        "rdcuas" = "FN_TRUST_UAS_CAT_SHA256"
        "rdcuaud" = "FN_TRUST_AUDIO_CAT_SHA256"
        "rdcuser" = $serialCatName
    }
    foreach ($service in $catalogs.Keys) {
        $digest = $catalogs[$service]
        $pattern = '\{\s*"' + $service + '"\s*,\s*"[^"]+"\s*,\s*"[^"]+"\s*,\s*(' + $digest + ')\s*,'
        if ($rows.Count -ne 1 -or
            [regex]::Matches($rows[0].Groups[1].Value, $pattern).Count -ne 1 -or
            $rows[0].Groups[1].Value -cmatch '"[a-fA-F0-9]{64}"') {
            "fnTrustRows must use $digest for $service"
        }
    }
}

function Get-PackageUasPart {
    param([string]$Root)
    $parts = Join-Path $Root "src\installer\rdcu_inst_parts.c"
    $defines = @([IO.File]::ReadAllLines($parts) | Where-Object {
        $_ -cmatch '^\s*#\s*define\s+INST_CARRIES_UAS\b'
    })
    if ($defines.Count -ne 1 -or $defines[0] -cnotmatch '^\s*#\s*define\s+INST_CARRIES_UAS\s+([01])\s*$') {
        throw "${parts}: expected one INST_CARRIES_UAS definition set to 0 or 1"
    }
    return ($Matches[1] -eq "1")
}

function Remove-ClassReleaseUas {
    param([hashtable]$Files)
    foreach ($rel in @($Files.Keys | Where-Object { $Files[$_].Source -like "uas/*" })) {
        $Files.Remove($rel)
    }
}

function Get-ClassReleaseCertificatePath {
    param([hashtable]$Files, [switch]$AllowMissing)
    $paths = @($Files.Keys | Where-Object { $Files[$_]["Source"] -ceq "rdc-usb-function-drivers.cer" })
    if ($paths.Count -gt 1 -or ($paths.Count -eq 0 -and $Files.Count -gt 0 -and -not $AllowMissing)) {
        throw "Expected one destination for the shared function-driver certificate"
    }
    return $paths
}

function Test-ClassReleaseCertificatePlacement {
    param([string]$Package, [hashtable]$Files)
    $rel = Get-ClassReleaseCertificatePath $Files -AllowMissing
    if (-not $rel) { return }
    $prefix = (Get-Item -LiteralPath $Package).FullName.TrimEnd('\').Length + 1
    $expected = Join-Path $Package $rel
    $name = Split-Path -Leaf $expected
    $size = if (Test-Path -LiteralPath $expected -PathType Leaf) {
        (Get-Item -LiteralPath $expected -Force).Length
    }
    foreach ($file in (Get-ChildItem -LiteralPath $Package -File -Recurse -Force)) {
        $actual = $file.FullName.Substring($prefix).Replace('\', '/')
        if ($actual -ceq $rel) { continue }
        if ($file.Name -ieq $name -or ($file.Length -eq $size -and
            (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -eq $Files[$rel].Hash)) {
            "${actual}: unexpected copy of the shared function-driver certificate (expected only at $rel)"
        }
    }
}

function Get-ClassReleaseInfHashes {
    param([hashtable]$Files)
    $hashes = @{}
    foreach ($rel in $Files.Keys) {
        if ($rel -like "*.inf") { $hashes[$rel] = $Files[$rel].Hash }
    }
    return $hashes
}

# Compare all release files, including the signed x64 UAS INF, SYS and CAT.
function Test-ClassReleaseFiles {
    param([string]$Package, [hashtable]$Files)
    Test-ClassReleaseCertificatePlacement $Package $Files
    foreach ($rel in ($Files.Keys | Sort-Object)) {
        $path = Join-Path $Package $rel
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            "${rel}: missing pinned function-driver release file"
        } elseif ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $Files[$rel].Hash) {
            "${rel}: bytes differ from the pinned function-driver release file"
        }
    }
}

# Source paths absent from the package, with the reason.
$script:classDownloadOmissions = [ordered]@{
    "LICENSE" = "the Windows package has its own licence file"
    "LICENSE-docs.md" = "the Windows package has its own documentation licence file"
    "MANIFEST.md" = "the Windows package has its own inventory"
    "README.md" = "the Windows package has its own documentation"
    "README.TXT" = "the Windows package has its own documentation"
    "release-notes.md" = "the Windows package has its own release notes"
    "gamepad/*" = "the game pad driver is rdc-winhid's (design record 0288)"
}

function Test-ClassDownloadInventory {
    param([string]$Package, [string]$Repo, [string]$Pin, [hashtable]$Files,
          [Parameter(Mandatory=$true)][bool]$CarriesUas)
    Test-ClassReleaseCertificatePlacement $Package $Files
    $entries = @(& git -C $Repo ls-tree -r $Pin -- releases)
    if ($LASTEXITCODE -ne 0 -or $entries.Count -eq 0) {
        throw "Cannot read releases/ at function-driver pin $Pin (use -ClassDir)"
    }
    $paths = [Collections.Generic.List[string]]::new()
    $blobs = [Collections.Generic.List[string]]::new()
    $matchedOmissions = @{}
    foreach ($entry in $entries) {
        if ($entry -cnotmatch '^100644 blob ([a-f0-9]{40})\treleases/(.+)$') {
            throw "Unexpected function-driver release entry: $entry"
        }
        $blob = $Matches[1]
        $source = $Matches[2]
        $omissions = @($script:classDownloadOmissions.Keys | Where-Object { $source -clike $_ })
        foreach ($pattern in $omissions) { $matchedOmissions[$pattern] = $true }
        if (-not $CarriesUas -and $source -clike 'uas/*') { continue }
        $destinations = switch -Regex -CaseSensitive ($source) {
            '^tools/rdcucam\.exe$' { "USBDRV/video/98-me/rdcucam.exe"; "USBDRV/video/nt-x86/rdcucam.exe"; break }
            '^rdc-usb-function-drivers\.cer$' {
                Get-ClassReleaseCertificatePath $Files
                break
            }
            # The UAS set is in the family folders (design record 0072,
            # section 2.2), as the Bulk-Only set and the NT floppy INF are.
            '^uas/((?:98-me|nt-x86|nt-x64)/[^/]+)$' { $Matches[1]; break }
            '^(?:storage/98-me/(?!rdcurtsm\.inf$)|floppy/nt-x(?:86|64)/)(.+)$' {
                $source -replace '^[^/]+/', ''
                if ($source -ceq "storage/98-me/rdcumsc.sys") { "USBDRV/$source" }
                break
            }
            '^(?:[a-z0-9_-]+/)+(?:98-me|nt-x86|nt-x64)/[^/]+$' { "USBDRV/$source"; break }
        }
        if (-not $destinations) {
            # The omitted source documents at the release root have no package destination.
            if ($omissions.Count -eq 0 -or $source -clike '*/*') {
                "No Windows package destination for releases/$source"
            }
            continue
        }
        foreach ($rel in $destinations) {
            $path = Join-Path $Package $rel
            $present = Test-Path -LiteralPath $path -PathType Leaf
            if ($omissions.Count -gt 0) {
                if ($present) {
                    "${rel}: unneeded function-driver omission ($($omissions -join ', ')); releases/$source is present at its package destination"
                }
            } elseif (-not $present) {
                "${rel}: missing pinned function-driver release file ($source)"
            } else {
                $paths.Add($path.Replace([char]92, [char]47))
                $blobs.Add($blob)
            }
        }
    }
    foreach ($pattern in $script:classDownloadOmissions.Keys) {
        # A later pin has no gamepad/ files at all (design record 0288).
        if ($pattern -cne "gamepad/*" -and -not $matchedOmissions.ContainsKey($pattern)) {
            "Function-driver omission matches no file at pin ${Pin}: $pattern"
        }
    }
    if ($paths.Count -gt 0) {
        $actual = @($paths | & git -C $Package hash-object --no-filters --stdin-paths)
        if ($LASTEXITCODE -ne 0 -or $actual.Count -ne $paths.Count) {
            throw "Cannot hash the Windows package's function-driver files"
        }
        for ($i = 0; $i -lt $paths.Count; $i++) {
            if ($actual[$i] -cne $blobs[$i]) { "$($paths[$i]): bytes differ from the pinned function-driver release blob" }
        }
    }
}

function Test-DriverVerDates {
    # The faults of the INFs (.inf and .inx) under $Dir, as strings; none when
    # they are right. A staged folder (default): no INF holds the token, each
    # DriverVer line is a date, every date is the same, it is $Date when
    # given (or the selected cut date with $Release). With $Source: the
    # tracked form instead, each DriverVer line is the token.
    param([string[]]$Dir, [string]$Date = "", [switch]$Release, [switch]$Source, [hashtable]$ClassInfHashes = @{})
    if ($Release -and $Date -eq "") { $Date = Get-DriverVerDate }
    $errs = New-Object System.Collections.Generic.List[string]
    $dates = @{}
    $count = 0
    $pinnedCount = 0
    foreach ($d in $Dir) {
        $remaining = $ClassInfHashes.Clone()
        $prefix = $d.TrimEnd('\', '/').Length + 1
        foreach ($f in @(Get-ChildItem -LiteralPath $d -Recurse -File | Where-Object { $_.Extension -in @(".inf", ".inx") } | Sort-Object FullName)) {
            $text = [System.IO.File]::ReadAllText($f.FullName, [System.Text.Encoding]::ASCII)
            if ($ClassInfHashes.Count -gt 0) {
                $rel = $f.FullName.Substring($prefix).Replace('\', '/')
                $ref = $rel
                if ($ClassInfHashes.ContainsKey($ref)) {
                    $remaining.Remove($ref)
                    $pinnedCount++
                    if ((Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash -ne $ClassInfHashes[$ref]) {
                        $errs.Add("${rel}: bytes or DriverVer differ from the pinned function-driver release INF")
                    }
                    continue
                }
                if ($rel -like "USBDRV/*" -and $rel -notmatch "^USBDRV/[^/]+/(95|nt3-4)/" -and $rel -notin @("USBDRV/video/98-me/rdcuvdu.inf", "USBDRV/video/nt-x86/rdcuvdu.inf")) {
                    $errs.Add("${rel}: no pinned function-driver release INF")
                    continue
                }
            }
            $lines = @(Get-InfDriverVer $text)
            if ($Source) {
                foreach ($v in $lines) {
                    if ($v -ne $script:DriverVerToken) { $errs.Add("$($f.FullName): DriverVer is '$v', not $($script:DriverVerToken) (the tree holds the placeholder; the build stamps the date)") }
                }
                if ($lines.Count -gt 0) { $count++ }
                continue
            }
            foreach ($token in @($script:DriverVerToken, $script:WindowsVersionToken)) {
                if ($text.Contains($token)) { $errs.Add("$($f.FullName): still carries $token (the build did not stamp it)") }
            }
            if ($Release -and $text.Contains("RDCU_SERIAL_PORTS_PLACEHOLDER")) { $errs.Add("$($f.FullName): still has the Ports placeholder") }
            if ($lines.Count -eq 0) { continue }
            $count++
            if ($lines.Count -ne 1) { $errs.Add("$($f.FullName): $($lines.Count) DriverVer lines, not one"); continue }
            $v = $lines[0]
            if ($v -eq $script:DriverVerToken) { continue }
            if (-not (Test-DriverVerDate $v)) { $errs.Add("$($f.FullName): DriverVer date '$v' is not a date written MM/dd/yyyy"); continue }
            if (-not $dates.ContainsKey($v)) { $dates[$v] = New-Object System.Collections.Generic.List[string] }
            $dates[$v].Add($f.FullName)
        }
        foreach ($rel in ($remaining.Keys | Sort-Object)) {
            $errs.Add("${rel}: missing pinned function-driver release INF")
        }
    }
    $script:DriverVerCounted = $count
    $script:DriverVerPinnedCounted = $pinnedCount
    $script:DriverVerDates = @($dates.Keys)
    if ($Source) { return $errs.ToArray() }
    if ($dates.Count -gt 1) {
        $parts = @($dates.Keys | Sort-Object | ForEach-Object { "$_ in $($dates[$_].Count) INF(s), e.g. $($dates[$_][0])" })
        $errs.Add("the INFs carry $($dates.Count) different dates, not one: " + ($parts -join "; "))
    }
    if ($Date -ne "") {
        foreach ($k in $dates.Keys) { if ($k -ne $Date) { $errs.Add("$($dates[$k].Count) INF(s) carry $k, not $Date, e.g. $($dates[$k][0])") } }
    }
    return $errs.ToArray()
}
