# Inline VMM dynalinks need to make register preservation explicit.

param([string]$Root = (Split-Path -Parent $PSScriptRoot))

$ErrorActionPreference = "Stop"
$Root = (Resolve-Path -LiteralPath $Root).Path
# Count calls, including multiple calls in the same assembly block.
# The check reads the text in order: it does not follow jumps, and in a
# reviewed file it holds the number of calls, not their register saves.
$reviewed = @{
    "src/vxd/msbv/rdcumsbh.c" = 6 # Legacy wrappers save individual registers and take service results.
    "src/vxd/msbv/rdcumsbo.c" = 4 # Issue 0111 tracks the missing register saves.
    "src/wdm/net/ndisn/rdcu_95_vmm.c" = 4 # Only the service's output registers are read after the call.
}
# Mask C comments and literals without changing line numbers. A semicolon
# starts a comment within the assembly. The nest group balances inner braces.
$nonCode = '(?s)/\*.*?\*/|//(?:(?>\\\r?\n)|[^\r\n])*|"(?:\\.|[^"\\])*"|''(?:\\.|[^''\\])*'''
$asm = '\b_{1,2}asm\b[ \t]*(?:\s*\{(?<body>(?:(?>;[^\r\n]*)|[^;{}]|(?<nest>\{)|(?<-nest>\}))*)(?(nest)(?!))\}|(?<body>[^\r\n]*))'
$call = '\bint\s+(?:20h|0x20)\b'
$instructions = "(?im)(?:^|[:{])[ \t]*(?<save>pushad|popad)\b(?![ \t]*:)|$call"
$failed = $false
foreach ($file in Get-ChildItem -LiteralPath (Join-Path $Root "src") -Recurse -File) {
    if ($file.Extension -notin @(".c", ".h")) { continue }
    $relative = $file.FullName.Substring($Root.Length + 1).Replace('\', '/')
    $expected = $reviewed[$relative]
    $callCount = 0
    $source = [IO.File]::ReadAllText($file.FullName)
    $source = [regex]::Replace($source, $nonCode, { param($m) $m.Value -replace '[^\r\n]', ' ' })
    foreach ($block in [regex]::Matches($source, $asm)) {
        $body = $block.Groups['body'].Value -replace ';[^\r\n]*'
        $calls = [regex]::Matches($body, "(?i)$call").Count
        if ($calls -eq 0) { continue }
        $callCount += $calls
        if ($null -ne $expected) { continue }

        $depth = 0
        $unprotected = $false
        foreach ($instruction in [regex]::Matches($body, $instructions)) {
            switch ($instruction.Groups['save'].Value) {
                'pushad' { $depth++ }
                'popad' { $depth-- }
                default { if ($depth -le 0) { $unprotected = $true } }
            }
        }
        if ($unprotected -or $depth -ne 0) {
            $line = 1 + [regex]::Matches($source.Substring(0, $block.Index), '\n').Count
            Write-Host ("FAIL: {0}:{1}: inline int 20h needs pushad and popad around each call" -f $relative, $line)
            $failed = $true
        }
    }
    if ($null -ne $expected -and $callCount -ne $expected) {
        Write-Host ("FAIL: {0}: expected {1} reviewed int 20h calls, found {2}" -f $relative, $expected, $callCount)
        $failed = $true
    }
}
if ($failed) { exit 1 }
Write-Host "OK: inline VMM dynalinks save and restore general registers or have a reviewed exception"
exit 0
