# SPDX-License-Identifier: GPL-2.0-or-later
# Keep quoted resource text within the old resource compiler's dialog limit.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string[]]$Path)

$ErrorActionPreference = "Stop"
$tokens = '(?s)/\*.*?\*/|//[^\r\n]*|"(?:[^"\\\r\n]|\\[^\r\n]|"")*"'
$errors = 0
foreach ($file in $Path) {
    $text = [IO.File]::ReadAllText((Resolve-Path -LiteralPath $file).Path)
    foreach ($match in [regex]::Matches($text, $tokens)) {
        if (-not $match.Value.StartsWith('"')) { continue }
        $literal = $match.Value.Substring(1, $match.Length - 2)
        # Escaped and doubled quotes encode one byte, as do other RC escapes.
        $value = $literal -replace '""|\\(?:[0-7]{1,3}|x[0-9a-fA-F]{1,2}|.)', '_'
        $bytes = [Text.Encoding]::ASCII.GetByteCount($value)
        if ($bytes -gt 255) {
            $line = 1 + [regex]::Matches($text.Substring(0, $match.Index), '\n').Count
            Write-Output "${file}:${line}: resource string is $bytes bytes (limit 255)"
            $errors++
        }
    }
}
if ($errors -ne 0) { exit 1 }
Write-Output "OK: resource strings: $($Path.Count) RC file(s), 255-byte limit"
exit 0
