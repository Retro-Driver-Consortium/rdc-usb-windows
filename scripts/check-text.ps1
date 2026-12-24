# check-text.ps1 - the text check (roadmap task 0.4): every source file is
# ASCII with CRLF line endings, with no byte of 0x80 or above and no control
# byte other than TAB, CR and LF (AGENTS.md, "Commits and tracked text").
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-text.ps1 [-Root <tree>]
#
# What counts as source: every file git tracks, and every file not yet added
# that .gitignore does not exclude (common.psm1, Get-SourceFiles), except
# for published release binaries and the rig's captured PNG templates.
# Documents are held to the same rule as source.
#
# The working tree's bytes are read, not the index's, because those are the
# bytes each toolchain reads. A file git stores with LF endings and checks out
# with CRLF passes; a clone whose git settings check it out with LF fails here,
# which is the point.
#
# Adapted in part from xHCI98 (https://github.com/yeokm1/xhci98), scripts/check-source-charset.ps1; see docs/legal-provenance.md.
#
# Exit 0 when every file is clean, 1 otherwise.

[CmdletBinding()]
param(
    # The tree to check. The self-tests point it at a scratch copy.
    [string]$Root = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }

# One function over bytes, so the detector can be proved on every run
# without touching a disk (adapted from xHCI98's
# scripts\check-source-charset.ps1, Get-CharsetFaults and its self-test).
function Get-TextFaults {
    param([byte[]]$Bytes)

    $faults = New-Object System.Collections.Generic.List[string]
    # Line and column are what make a fault actionable: a control byte is
    # invisible in an editor, and a non-ASCII byte usually looks exactly like
    # the character it should have been.
    $line = 1
    $col = 1
    for ($i = 0; $i -lt $Bytes.Length; $i++) {
        $b = $Bytes[$i]
        $where = "offset {0} (line {1}, column {2})" -f $i, $line, $col
        if ($b -ge 0x80) {
            $faults.Add(("byte 0x{0:X2} at {1}: not ASCII" -f $b, $where))
        } elseif ($b -eq 0x0A) {
            if ($i -eq 0 -or $Bytes[$i - 1] -ne 0x0D) {
                $faults.Add("LF without CR at $where")
            }
        } elseif ($b -eq 0x0D) {
            if ($i + 1 -ge $Bytes.Length -or $Bytes[$i + 1] -ne 0x0A) {
                $faults.Add("CR without LF at $where")
            }
        } elseif ($b -lt 0x20 -and $b -ne 0x09) {
            $faults.Add(("control byte 0x{0:X2} at {1}" -f $b, $where))
        } elseif ($b -eq 0x7F) {
            # DEL is not printable; the rule names the bytes it lets through.
            $faults.Add(("control byte 0x7F at {0}" -f $where))
        }
        if ($b -eq 0x0A) { $line++; $col = 1 } else { $col++ }
    }
    return ,$faults.ToArray()
}

# A detector whose failure path has not run proves nothing by passing, so its
# cases run on every invocation; they cost microseconds.
function Assert-SelfTest {
    param([string]$What, [bool]$Condition)
    if (-not $Condition) {
        Write-Err "text check self-test failed: $What"
        Write-Host "The detector is broken, so a clean scan would prove nothing."
        exit 1
    }
}

Assert-SelfTest "CRLF text with a TAB passes" `
    ((Get-TextFaults ([byte[]](0x61, 0x09, 0x62, 0x0D, 0x0A, 0x63))).Count -eq 0)
Assert-SelfTest "an empty file passes" `
    ((Get-TextFaults ([byte[]]@())).Count -eq 0)
Assert-SelfTest "a bare LF is caught" `
    ((Get-TextFaults ([byte[]](0x61, 0x0A, 0x62))).Count -eq 1)
Assert-SelfTest "a bare CR is caught" `
    ((Get-TextFaults ([byte[]](0x61, 0x0D, 0x62))).Count -eq 1)
Assert-SelfTest "a CR at the end of the file is caught" `
    ((Get-TextFaults ([byte[]](0x61, 0x0D))).Count -eq 1)
Assert-SelfTest "a byte of 0x80 is caught" `
    ((Get-TextFaults ([byte[]](0x61, 0x80))).Count -eq 1)
Assert-SelfTest "a UTF-8 section sign is caught as two bytes" `
    ((Get-TextFaults ([byte[]](0xC2, 0xA7))).Count -eq 2)
Assert-SelfTest "a UTF-8 BOM is caught" `
    ((Get-TextFaults ([byte[]](0xEF, 0xBB, 0xBF, 0x61))).Count -eq 3)
Assert-SelfTest "a NUL is caught" `
    ((Get-TextFaults ([byte[]](0x61, 0x00, 0x62))).Count -eq 1)
Assert-SelfTest "a BEL is caught" `
    ((Get-TextFaults ([byte[]](0x61, 0x07, 0x62))).Count -eq 1)
Assert-SelfTest "a DEL is caught" `
    ((Get-TextFaults ([byte[]](0x61, 0x7F))).Count -eq 1)

function Test-ScreenTemplatePath {
    param([string]$RelativePath)
    return ($RelativePath -replace '\\', '/') -cmatch '^tests/guests/(screen-templates/((fatal|nonfatal|titled)-exception-(98se|me)|copying-files-(98se|usbd-98se|e1g60i32-me)|insert-copy-98se|ctrl-me2-last|desktop-98se-poller-(tray|focused|rescan|im4)|windows-protection-error|start-search-vista(64)?|winx-menu-8164|fnh-vista-800|fnh-vista-idle-800|fnh-vista-dark-800|desktop-vista-balloon-800|desktop-vista-clear-800|desktop-vista-dark-800|activation-vista-800|restart-vista-800|scanfix-vista-800|run-vista-dropdown-800|run-81-dropdown-1024|desktop-81-dither-1024|desktop-81-pointer-1024|desktop-81-toast-pointer-1024|desktop-764-ref-800|desktop-1064pc-ref-1024|desktop-vista-dither-800|desktop-vista-dark-pointer-800|toast-81-1024|desktop-81-clear-1024|desktop-(vista64|98se-sl|me)|me-unsafe-removal)|rigcore/corpus/[a-z0-9-]+)\.png$'
}

Assert-SelfTest "captured PNG paths may use slash or backslash" `
    ((Test-ScreenTemplatePath 'tests/guests/screen-templates/start-search-vista.png') -and
     (Test-ScreenTemplatePath 'tests\guests\screen-templates\desktop-vista64.png'))
Assert-SelfTest "other PNG paths are still checked as text" `
    (-not (Test-ScreenTemplatePath 'tests\guests\screen-templates\other.png'))

# The README's photographs are JPEG assets in images/ (.gitattributes -text).
function Test-ReadmePhotoPath {
    param([string]$RelativePath)
    return ($RelativePath -replace '\\', '/') -cmatch '^images/[a-z0-9-]+\.jpg$'
}

Assert-SelfTest "README photographs under images/ are not read as text" `
    ((Test-ReadmePhotoPath 'images/thinkpad-p14s-usb4-nvme.jpg') -and
     (Test-ReadmePhotoPath 'images\p14s.jpg'))
Assert-SelfTest "other JPEG paths are still checked as text" `
    ((-not (Test-ReadmePhotoPath 'docs/images/p14s.jpg')) -and
     (-not (Test-ReadmePhotoPath 'images/sub/p14s.jpg')))

# An issue may keep a picture beside it, named by the issue's number.
function Test-IssuePicturePath {
    param([string]$RelativePath)
    return ($RelativePath -replace '\\', '/') -cmatch '^docs/issues/[0-9]{4}-[a-z0-9-]+\.png$'
}

Assert-SelfTest "issue pictures are not read as text" `
    ((Test-IssuePicturePath 'docs/issues/0119-nt351-uninstall-checkbox.png') -and
     (Test-IssuePicturePath 'docs\issues\0119-nt351-uninstall-checkbox.png'))
Assert-SelfTest "other PNG paths under docs are still checked as text" `
    ((-not (Test-IssuePicturePath 'docs/issues/picture.png')) -and
     (-not (Test-IssuePicturePath 'docs/0119-picture.png')))

$files = Get-SourceFiles $Root
$checked = 0
$bad = New-Object System.Collections.Generic.List[string]
foreach ($rel in $files) {
    if (($rel -replace '\\', '/') -match '^releases/[^/]+/.+\.(sys|cat|cer|dll|exe|pdr|vxd|mpd|386)$') { continue }
    if (Test-ReadmePhotoPath $rel) {
        $head = [System.IO.File]::ReadAllBytes((Join-Path $Root $rel))
        if ($head.Length -lt 3 -or $head[0] -ne 0xFF -or $head[1] -ne 0xD8 -or $head[2] -ne 0xFF) {
            $bad.Add("  ${rel}: missing JPEG signature")
        }
        continue
    }
    $bytes = [System.IO.File]::ReadAllBytes((Join-Path $Root $rel))
    # The rig's captured screen templates and the replay corpus's screens are PNG assets.
    if ((Test-ScreenTemplatePath $rel) -or (Test-IssuePicturePath $rel)) {
        if ($bytes.Length -lt 8 -or [BitConverter]::ToString($bytes, 0, 8) -ne '89-50-4E-47-0D-0A-1A-0A') {
            $bad.Add("  ${rel}: missing PNG signature")
        }
        continue
    }
    $checked++
    $faults = Get-TextFaults $bytes
    # One line per file past a few faults: a file saved with LF endings or in
    # another encoding would otherwise print one line per line of the file.
    if ($faults.Count -gt 4) {
        $bad.Add(("  {0}: {1} faults, the first {2}" -f $rel, $faults.Count, $faults[0]))
    } else {
        foreach ($f in $faults) { $bad.Add("  ${rel}: $f") }
    }
}

if ($bad.Count -gt 0) {
    Write-Err "text check: source must be ASCII with CRLF endings, with no control byte but TAB, CR and LF:"
    foreach ($entry in $bad) { Write-Host $entry }
    Write-Host "Spell a non-ASCII character out in ASCII ('section', not the sign; '-', not a dash)."
    Write-Host "LF-only endings usually mean the file was checked out or written without CRLF."
    exit 1
}

Write-Ok ("text check: {0} files, ASCII with CRLF endings" -f $checked)
exit 0
