# check-settings.ps1 - the settings check (roadmap task 0.5): every value a
# driver reads is written by its installation file and documented in
# docs\using\ (AGENTS.md, "The rules that define this repository").
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-settings.ps1 [-Root <tree>] [-CoreDir <dir>]
#
# scripts\README.md, "The settings check", states the convention this check
# holds the sources to; in short:
#
# What a driver reads is taken from its C source two ways, after lines are
# spliced as the compiler splices them. First, every string a literal
# spells, adjacent literals joined and escapes decoded as the compiler does,
# through object-like macros defined as strings: a string that is `RdcUsb`
# and a name is a setting read. One that differs from that prefix only in
# case, the bare prefix, or a fragment of it ("Rdc", "RdcU", "RdcUs") is
# refused, since each means a name the check could misread or not see.
# Second, at every call that hands the registry a value name (the system's
# registry read functions, the Name field of an RTL query table, and every
# function or macro of the driver's own that passes its parameter on to one
# of those) the name must be a literal, a macro defined as one, an element
# of a table of literals nothing changes (a function's own static one too),
# a member of a table of structures (read through a pointer when every
# object of its type is a const table the check read), a counted string
# set once from one
# of those and changed nowhere, or that function's own parameter, followed
# to its callers. Anything else, a reader called other than directly, and a
# token paste (##) that can make a reader's name, are refused: a name the
# check cannot read is not passed. That is the form xHCI98's drivers name
# their values in (`#define HCD_VALUE_ISOLATION L"XhciDeviceIsolation"`
# passed to hcdReadDword, a table of literals in src\cm\cm_reg.c), so its
# code fits the check as it arrives once the names carry the prefix. A
# table filled by a list macro is expanded as the preprocessor expands it;
# a folder with a core.commit has rdc-usb-core's headers, at that commit,
# read for their macros. A string every use of which is a key's path (the
# path argument of RtlQueryRegistryValues, an object name, and the driver's
# own functions that pass one on) is a key's name, not a value read. In
# assembler source a data string is read the same way, and a registry read
# service named at all is refused.
#
# What is written is taken from the driver's own installation files: the
# .inf and .reg files in the nearest folder at or above the source file, up
# to src\, that holds one. That folder is the driver; another driver's INF
# writes nothing for it. In an INF, each way Setup installs from it on each
# target (Windows 9x, NT x86, NT amd64) is followed as Setup selects it, and
# a value counts as written on that way only when an AddReg row it reaches
# writes it under a key the driver reads its settings from: the driver key
# (HKR in the install section), the hardware key (HKR in its .HW section),
# the service's Parameters key (HKR,Parameters in an AddService install
# section) or HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb. A value read is
# written on every target its driver's INFs install on, unless the
# exemption list (scripts\settings\exemptions.allow) says it is read on some
# targets only (or, with -nt5, on NT's 5.x versions only), that the driver
# writes it itself, that the test build alone reads it (held to code under
# #if defined(XHCI_FLAVOUR_QEMU)), that the driver answers a name its
# embedded core asks from the machine, never from the registry (held to no
# registry read of it, and to one source file), that a user-mode program
# writes it for the driver to answer (held to that program's write), or
# that it is another driver's setting read here too (held to that driver's
# installation file writing it). In a
# .reg file, a value
# line under HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb writes it.
# The NT NDIS 3.0 miniport's OEMSETUP.INF writes a DWORD through a value
# list passed to AddValueList for the adapter's Parameters key.
# Registry names are matched without case, as the registry matches them;
# [Strings] is substituted.
# An AddReg write under HKLM\SYSTEM\CurrentControlSet\Control\Print\Monitors\USB Printer Port (RDC)
# counts on Windows 9x only toward a user-mode program's setting name,
# because the USB printer port monitor stores its settings there.
#
# Remove-InfComment is adapted from xHCI98's scripts\inf-gate\check-inf.ps1.
# Adapted in part from xHCI98 (https://github.com/yeokm1/xhci98), scripts/inf-gate/check-inf.ps1; see docs/legal-provenance.md.
#
# What is documented is taken from docs\using\: the name written out whole,
# with its case, in any .md or .txt file there. The native NT QEMU
# startup outputs are checked against their named docs/testing/ page.
# Setup rows with numeric Minimum and Maximum in docs/using/settings.md
# must have those bounds, including the first and last values in a list.
#
# Not covered yet: settings kept in INI files or in an options string, as the
# WINusb code keeps them (roadmap task 1.4); that reader arrives with it.
#
# Exit 0 when every setting read is written and documented, 1 otherwise.

[CmdletBinding()]
param([string]$Root = "", [string]$CoreDir = "")

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
# rdc-usb-core's checkout, its root, as scripts\build.ps1 takes it.
$CoreDir = Resolve-CoreRoot -Root $Root -CoreDir $CoreDir

$prefix = "RdcUsb"
# The key every controller's driver reads at once (AGENTS.md names the
# setting names; design record 0001 the key).
$machineKey = "SYSTEM\CurrentControlSet\Services\RdcUsb"
# Keep this in step with rdcuprnw.inf ([Strings] Monitor) and
# W95_PRN_KEY in rdcu_inst_w95w.c.
$printerMonitorKey = "SYSTEM\CurrentControlSet\Control\Print\Monitors\USB Printer Port (RDC)"
$exemptionRel = "scripts/settings/exemptions.allow"
# Output-only diagnostic names used by the native NT boot rig (record 0267).
$ntInitRecords = 'RdcUsbQemu(?:(?:Svc)?LastInit(?:Status|Exit|StartMs|EndMs|WaitSec|Count|TableMs|MacMs|Open)|LastInitWriteStatus|Drv(?:EntryCount|RegStatus|WrapperNull)|InitEnterCount)'
# The test build's values (AGENTS.md: RdcUsbQemu... for the test build's
# values), and the macro that makes the test build: src\wdm\sources defines
# it for the qemu flavour alone.
$qemuPrefix = "RdcUsbQemu"
# With an area part kept before it (AGENTS.md: RdcUsbCm..., RdcUsbNet...,
# RdcUsbUas...), as the connection manager's RdcUsbCmQemuEcamFault (design
# record 0017, section 5.2).
$qemuName = '^RdcUsb(?:Cm|Net|Uas|Pfw)?Qemu[A-Za-z0-9]'
$qemuMarker = "XHCI_FLAVOUR_QEMU"
$qemuMarkers = @($qemuMarker, "RDCU_EHCI_FLAVOUR_QEMU")

# ---- C source: tokens ----------------------------------------------------------

$tokenPattern = New-Object regex ('(?<nl>\n)|(?<ws>[ \t\r\f\v]+)|(?<bc>/\*[\s\S]*?(?:\*/|\z))|(?<lc>//[^\n]*)' +
    '|(?<str>(?:u8|[LuU])?"(?:[^"\\\n]|\\[\s\S])*(?:"|(?=\n)|\z))' +
    "|(?<chr>(?:u8|[LuU])?'(?:[^'\\\n]|\\[\s\S])*(?:'|(?=\n)|\z))" +
    '|(?<id>[A-Za-z_][A-Za-z0-9_]*)|(?<num>\.?[0-9](?:[eEpP][+-]|[A-Za-z0-9_.])*)|(?<op>->|##|[\s\S])')
# A token is an object of this class, not a PowerShell object: there are
# millions of them and a PowerShell object costs several times as much to
# make. Its fields are the ones Get-CTokens documents.
if (-not ('RdcCToken' -as [type])) {
    Add-Type -TypeDefinition @'
public sealed class RdcCToken {
    public string K; public string T; public string V; public int L; public int D; public bool G; public bool A; public bool Q;
    public RdcCToken(string k, string t, string v, int l, int d, bool g, bool a, bool q) { K = k; T = t; V = v; L = l; D = d; G = g; A = a; Q = q; }
}
'@
}
$escapePattern = New-Object regex '\\(?:x([0-9A-Fa-f]+)|u([0-9A-Fa-f]{4})|U([0-9A-Fa-f]{8})|([0-7]{1,3})|\r?\n|([\s\S]))'
$simpleEscapes = @{ "n" = "`n"; "t" = "`t"; "r" = "`r"; "a" = [string][char]7; "b" = [string][char]8; "f" = [string][char]12; "v" = [string][char]11 }

function ConvertFrom-CString {
    # The string a literal's token spells, escapes decoded as the compiler
    # decodes them: L"Rdc\x55sbX" is the name RdcUsbX however it is spelt.
    param([string]$Raw)
    $q = $Raw.IndexOf('"')
    $body = $Raw.Substring($q + 1)
    if ($body.EndsWith('"')) { $body = $body.Substring(0, $body.Length - 1) }
    # With no backslash there is no escape to decode.
    if ($body.IndexOf('\') -lt 0) { return $body }
    return $escapePattern.Replace($body, {
        param($m)
        $g = $m.Groups
        $code = -1
        if ($g[1].Success) { $code = [Convert]::ToInt64($g[1].Value.Substring([Math]::Max(0, $g[1].Value.Length - 8)), 16) }
        elseif ($g[2].Success) { $code = [Convert]::ToInt64($g[2].Value, 16) }
        elseif ($g[3].Success) { $code = [Convert]::ToInt64($g[3].Value, 16) }
        elseif ($g[4].Success) { $code = [Convert]::ToInt64($g[4].Value, 8) }
        elseif ($g[5].Success) {
            $e = $g[5].Value
            if ($simpleEscapes.ContainsKey($e) -and $e -cmatch '^[ntrabfv]$') { return $simpleEscapes[$e] }
            return $e
        } else { return "" }
        if ($code -gt 0xFFFF) { return "?" }
        return [string][char]$code
    })
}

function Test-QemuCondition {
    # Whether a conditional's first branch is compiled in the qemu flavour
    # alone: #ifdef XHCI_FLAVOUR_QEMU, or an #if whose condition is
    # defined(XHCI_FLAVOUR_QEMU), or that and'ed (&&) with anything. A
    # condition with | or ? in it is not split, and no other form counts.
    # RDCU_EHCI_FLAVOUR_QEMU follows the same rule for the EHCI image.
    param([string]$Kind, [object[]]$Tok)
    if ($Kind -ceq "ifdef") { return ($Tok.Count -eq 1 -and $qemuMarkers -ccontains $Tok[0].T) }
    if ($Kind -cne "if") { return $false }
    foreach ($t in $Tok) { if ($t.K -eq "op" -and ($t.T -eq "|" -or $t.T -eq "?")) { return $false } }
    $parts = New-Object System.Collections.Generic.List[object]
    $cur = New-Object System.Collections.Generic.List[object]
    $depth = 0
    for ($i = 0; $i -lt $Tok.Count; $i++) {
        $t = $Tok[$i]
        if ($t.T -eq "(") { $depth++ } elseif ($t.T -eq ")") { $depth-- }
        if ($depth -eq 0 -and $t.T -eq "&" -and $i + 1 -lt $Tok.Count -and $Tok[$i + 1].T -eq "&" -and $Tok[$i + 1].G) {
            $parts.Add($cur.ToArray()); $cur = New-Object System.Collections.Generic.List[object]; $i++; continue
        }
        $cur.Add($t)
    }
    $parts.Add($cur.ToArray())
    foreach ($p in $parts) {
        $p = @($p)
        while ($p.Count -ge 2 -and $p[0].T -eq "(" -and (Find-Close $p 0) -eq $p.Count - 1) { $p = @(Get-Slice $p 1 ($p.Count - 2)) }
        $txt = (@($p | ForEach-Object { $_.T }) -join " ")
        foreach ($marker in $qemuMarkers) {
            if ($txt -ceq "defined ( $marker )" -or $txt -ceq "defined $marker") { return $true }
        }
    }
    return $false
}

function Get-CTokens {
    # Tokens of C source, comments dropped: K (str, chr, id, num, op), T (the
    # text), V (a literal's decoded string), L (line), D (the number of the
    # preprocessor directive it is part of, 0 for code), G (no space before
    # it, which tells a function-like macro from an object-like one), A (in
    # an #elif or #else branch), Q (in the first branch of a conditional
    # compiled in the qemu flavour alone, Test-QemuCondition). Every branch
    # is kept, so no read hides in one; A lets the structure be taken from
    # the first branch alone, since two branches that each open a brace
    # close it once.
    param([string]$Text)
    # Lines are spliced first, as the compiler's second phase splices them,
    # before any token is formed: a backslash-newline inside a reader's name
    # or a literal joins it, so a name split across lines is still the name.
    # Where each splice was is kept so that a token keeps the line it is on.
    $splices = New-Object System.Collections.Generic.List[int]
    $sb = New-Object System.Text.StringBuilder
    $last = 0
    foreach ($m in [regex]::Matches($Text, '\\\r?\n')) {
        [void]$sb.Append($Text, $last, $m.Index - $last)
        $splices.Add($sb.Length)
        $last = $m.Index + $m.Length
    }
    [void]$sb.Append($Text, $last, $Text.Length - $last)
    $Text = $sb.ToString()
    $sp = 0

    $tokens = New-Object System.Collections.Generic.List[object]
    $line = 1
    $dirNo = 0
    $inDir = $false
    $lineStart = $true
    $splice = $false
    $lastEnd = -1
    $conds = New-Object System.Collections.Generic.List[bool]
    $condQ = New-Object System.Collections.Generic.List[bool]
    $alt = $false
    $qemu = $false
    $dirStart = $false
    # The conditional whose condition is being read: its kind and the index
    # of its first token; read whole when the directive ends.
    $pendKind = ""
    $pendFrom = -1
    foreach ($m in $tokenPattern.Matches($Text)) {
        while ($sp -lt $splices.Count -and $splices[$sp] -le $m.Index) { $line++; $sp++ }
        $val = $m.Value
        $c0 = $val[0]
        # A blank starts no token but a blank run (the pattern's second
        # alternative), and a newline none but the first.
        if ($c0 -eq " " -or $c0 -eq "`t" -or $c0 -eq "`r" -or $c0 -eq [char]12 -or $c0 -eq [char]11) { continue }
        # The groups, in the pattern's order: 1 nl, 2 ws, 3 bc, 4 lc, 5 str,
        # 6 chr, 7 id, 8 num, 9 op.
        $g = $m.Groups
        if ($c0 -eq "`n") {
            if ($inDir -and -not $splice) {
                $inDir = $false
                if ($pendFrom -ge 0) {
                    $condQ[$condQ.Count - 1] = Test-QemuCondition $pendKind $tokens.GetRange($pendFrom, [Math]::Max(0, $tokens.Count - $pendFrom)).ToArray()
                    $qemu = $condQ.Contains($true)
                    $pendFrom = -1
                }
            }
            $splice = $false
            $line++
            $lineStart = $true
            continue
        }
        if ($g[4].Success) { continue }
        if ($g[3].Success) { $line += ([regex]::Matches($val, "`n")).Count; continue }
        $kind = if ($g[7].Success) { "id" } elseif ($g[5].Success) { "str" } elseif ($g[6].Success) { "chr" } elseif ($g[8].Success) { "num" } else { "op" }
        # A backslash with only blanks after it before the newline continues a
        # directive as some compilers allow; the splice above took the rest.
        if ($kind -eq "op" -and $val -eq '\') { $splice = $true; continue }
        $splice = $false
        if ($kind -eq "op" -and $val -eq '#' -and $lineStart) { $dirNo++; $inDir = $true; $dirStart = $true }
        elseif ($dirStart) {
            $dirStart = $false
            switch -CaseSensitive ($val) {
                { $_ -eq "if" -or $_ -eq "ifdef" -or $_ -eq "ifndef" } { $conds.Add($false); $condQ.Add($false); $pendKind = $_; $pendFrom = $tokens.Count + 1 }
                { $_ -eq "elif" -or $_ -eq "else" } { if ($conds.Count -gt 0) { $conds[$conds.Count - 1] = $true; $condQ[$condQ.Count - 1] = $false } }
                "endif" { if ($conds.Count -gt 0) { $conds.RemoveAt($conds.Count - 1); $condQ.RemoveAt($condQ.Count - 1) } }
            }
            $alt = $conds.Contains($true)
            $qemu = $condQ.Contains($true)
        }
        $value = if ($kind -eq "str") { ConvertFrom-CString $val } else { [NullString]::Value }
        $tokens.Add([RdcCToken]::new($kind, $val, $value, $line, $(if ($inDir) { $dirNo } else { 0 }), ($m.Index -eq $lastEnd), $alt, $qemu))
        if ($kind -eq "str") { $line += ([regex]::Matches($val, "`n")).Count }
        $lastEnd = $m.Index + $m.Length
        $lineStart = $false
    }
    return ,$tokens.ToArray()
}

function Get-Slice {
    param([object[]]$A, [int]$From, [int]$To)
    if ($From -gt $To -or $From -ge $A.Count) { return ,@() }
    return ,@($A[$From..([Math]::Min($To, $A.Count - 1))])
}

function Find-Close {
    # The index of the bracket closing the one at $Open, or -1. -SkipAlt
    # counts only the first branch of each conditional.
    param([object[]]$Tok, [int]$Open, [switch]$SkipAlt)
    $depth = 0
    for ($i = $Open; $i -lt $Tok.Count; $i++) {
        if ($Tok[$i].K -ne "op" -or ($SkipAlt -and $Tok[$i].A)) { continue }
        $t = $Tok[$i].T
        if ($t -eq "(" -or $t -eq "[" -or $t -eq "{") { $depth++ }
        elseif ($t -eq ")" -or $t -eq "]" -or $t -eq "}") { $depth--; if ($depth -eq 0) { return $i } }
    }
    return -1
}

function Split-TopLevel {
    # The token runs between top-level commas of $Tok[$From..$To].
    param([object[]]$Tok, [int]$From, [int]$To)
    $parts = New-Object System.Collections.Generic.List[object]
    $cur = New-Object System.Collections.Generic.List[object]
    $depth = 0
    for ($i = $From; $i -le $To; $i++) {
        $t = $Tok[$i]
        if ($t.K -eq "op") {
            if ($t.T -eq "(" -or $t.T -eq "[" -or $t.T -eq "{") { $depth++ }
            elseif ($t.T -eq ")" -or $t.T -eq "]" -or $t.T -eq "}") { $depth-- }
            elseif ($t.T -eq "," -and $depth -eq 0) { $parts.Add($cur.ToArray()); $cur = New-Object System.Collections.Generic.List[object]; continue }
        }
        $cur.Add($t)
    }
    if ($cur.Count -gt 0 -or $parts.Count -gt 0) { $parts.Add($cur.ToArray()) }
    return ,$parts.ToArray()
}

function Get-ParamNames {
    # The parameter names of a prototype's parameter list: the last
    # identifier of each, past any array brackets.
    param([object[]]$Tok, [int]$Open, [int]$Close)
    $names = @()
    foreach ($p in (Split-TopLevel $Tok ($Open + 1) ($Close - 1))) {
        $p = @($p)
        $name = ""
        $depth = 0
        for ($k = $p.Count - 1; $k -ge 0; $k--) {
            $t = $p[$k]
            if ($t.T -eq "]" -or $t.T -eq ")") { $depth++ } elseif ($t.T -eq "[" -or $t.T -eq "(") { $depth-- }
            elseif ($depth -eq 0 -and $t.K -eq "id") { $name = $t.T; break }
        }
        $names += $name
    }
    if ($names.Count -eq 1 -and ($names[0] -ceq "void" -or $names[0] -ceq "VOID")) { $names = @() }
    return ,$names
}

$cKeywords = @("if", "while", "for", "switch", "return", "sizeof", "defined", "do", "else", "case", "__declspec", "__pragma", "_Pragma")

function Test-Assignment {
    # Whether the tokens at $At assign to, or step, what stands before them:
    # = (not ==), an arithmetic or bitwise op=, <<=, >>=, ++ or --.
    param([object[]]$B, [int]$At)
    if ($At -ge $B.Count) { return $false }
    $a = $B[$At].T
    $n = ""; $n2 = ""
    if ($At + 1 -lt $B.Count -and $B[$At + 1].G) { $n = $B[$At + 1].T }
    if ($n -ne "" -and $At + 2 -lt $B.Count -and $B[$At + 2].G) { $n2 = $B[$At + 2].T }
    if ($B[$At].K -ne "op") { return $false }
    if ($a -eq "=") { return $n -ne "=" }
    if (@("+", "-", "*", "/", "%", "&", "|", "^") -contains $a -and $n -eq "=") { return $true }
    if (($a -eq "+" -and $n -eq "+") -or ($a -eq "-" -and $n -eq "-")) { return $true }
    if (($a -eq "<" -or $a -eq ">") -and $n -eq $a -and $n2 -eq "=") { return $true }
    return $false
}

function Test-Stepped {
    # ++ or -- just before the token at $At.
    param([object[]]$B, [int]$At)
    if ($At -lt 2) { return $false }
    $x = $B[$At - 2].T; $y = $B[$At - 1].T
    return ($B[$At - 1].G -and (($x -eq "+" -and $y -eq "+") -or ($x -eq "-" -and $y -eq "-")))
}

function Get-ChainEnd {
    # The index just past a name's member and element chain: u.Buffer[0],
    # names[i][j].
    param([object[]]$B, [int]$At)
    $j = $At + 1
    while ($j -lt $B.Count) {
        if (($B[$j].T -eq "." -or $B[$j].T -eq "->") -and $j + 1 -lt $B.Count -and $B[$j + 1].K -eq "id") { $j += 2; continue }
        if ($B[$j].T -eq "[") { $c = Find-Close $B $j; if ($c -lt 0) { return $B.Count }; $j = $c + 1; continue }
        break
    }
    return $j
}

function Get-EnclosingCall {
    # When $B[$From..$To-1] is one whole argument of a call by name: the
    # call's Name, the argument's Index and the Open parenthesis; else $null.
    param([object[]]$B, [int]$From, [int]$To)
    if ($From -lt 1 -or $To -ge $B.Count) { return $null }
    if (-not (($B[$From - 1].T -eq "(" -or $B[$From - 1].T -eq ",") -and ($B[$To].T -eq "," -or $B[$To].T -eq ")"))) { return $null }
    $depth = 0
    $idx = 0
    for ($k = $From - 1; $k -ge 0; $k--) {
        if ($B[$k].K -ne "op") { continue }
        $t = $B[$k].T
        if ($t -eq ")" -or $t -eq "]" -or $t -eq "}") { $depth++ }
        elseif ($t -eq "(" -or $t -eq "[" -or $t -eq "{") {
            if ($depth -eq 0) {
                if ($t -eq "(" -and $k -gt 0 -and $B[$k - 1].K -eq "id") { return @{ Name = $B[$k - 1].T; Index = $idx; Open = $k } }
                return $null
            }
            $depth--
        } elseif ($t -eq "," -and $depth -eq 0) { $idx++ }
    }
    return $null
}

# ---- C source: what the tokens mean -------------------------------------------

function New-CMap {
    # A map keyed by C names, which C matches with their case. A PowerShell
    # hashtable matches keys without case, so with one a function Param(...)
    # in one file would make every variable param in another a reader, and a
    # table names would stand for an array NAMES it is not.
    return New-Object System.Collections.Hashtable ([StringComparer]::Ordinal)
}

$script:macros = New-CMap
$script:macroCache = New-CMap
$script:siteNamesOf = $null
$script:siteNames = $null
$script:tables = New-CMap
$script:notTables = New-CMap
$script:structs = New-CMap
$script:structTables = New-CMap
# A table of structures' element type, and whether the table is const (its
# elements, and so their members, cannot be changed through it or through
# a pointer to an element).
$script:structTableType = New-CMap
$script:constTables = New-CMap
# Every file's code, for the declarations of a structure type (Test-OnlyTables).
$script:allCode = @()
# Where each structure type's name is in allCode: name -> a list of file index, token
# index pairs, in order; built by the first Test-OnlyTables after allCode is set.
$script:codeIndex = $null
# The functions whose whole body is one return of an expression, by name, for
# a value name that is such a function's answer (Resolve-ValueName); a name
# defined more than once, as a function or a macro, maps to $null.
$script:returnFns = New-CMap
# The calls a counted string's address may be handed to without making the
# name it holds unknown: the registry functions that read, write or delete a
# value by it, and the driver's own that pass it on to one. $null while the
# readers are being found, when every call is let through.
$script:countedSafe = $null

function Get-MacroStrings {
    # The strings an object-like macro is defined as, one per definition, or
    # $null when any definition is something else.
    param([string]$Name, [int]$Depth = 0)
    if ($script:macroCache.ContainsKey($Name)) { return $script:macroCache[$Name] }
    if (-not $script:macros.ContainsKey($Name) -or $Depth -gt 8) { return $null }
    $out = @()
    foreach ($def in $script:macros[$Name]) {
        if ($null -ne $def.Params) { return $null }
        $v = Get-StringValues (Remove-Wrapping $def.Body) ($Depth + 1)
        if ($null -eq $v) { return $null }
        $out += $v
    }
    $script:macroCache[$Name] = $out
    return ,$out
}

function Get-StringValues {
    # When every token is a literal or a macro defined as one, the strings
    # their concatenation can be; otherwise $null.
    param([object[]]$Tok, [int]$Depth = 0)
    if ($Tok.Count -eq 0) { return $null }
    $vals = @("")
    foreach ($t in $Tok) {
        if ($t.K -eq "str") { $parts = @($t.V) }
        elseif ($t.K -eq "id") { $parts = Get-MacroStrings $t.T $Depth; if ($null -eq $parts) { return $null } }
        else { return $null }
        $next = @()
        foreach ($a in $vals) { foreach ($b in $parts) { $next += ($a + $b) } }
        if ($next.Count -gt 64) { return $null }
        $vals = $next
    }
    return ,$vals
}

function Remove-Wrapping {
    # Strips enclosing parentheses and leading casts, (PWSTR)name or
    # ((PCWSTR)(L"x")), which change no value's text.
    param([object[]]$Tok)
    $t = @($Tok)
    while ($t.Count -gt 0 -and $t[0].T -eq "(") {
        $c = Find-Close $t 0
        if ($c -eq $t.Count - 1) { $t = Get-Slice $t 1 ($c - 1); continue }
        $cast = $c -gt 1
        for ($k = 1; $k -lt $c; $k++) { if (-not ($t[$k].K -eq "id" -or $t[$k].T -eq "*")) { $cast = $false } }
        if ($cast -and $c -lt $t.Count - 1) { $t = Get-Slice $t ($c + 1) ($t.Count - 1); continue }
        break
    }
    return ,$t
}

function Expand-CMacros {
    # The tokens with each call of a function-like macro replaced by its
    # body, its parameters by the arguments, ## pasted and the result
    # rescanned, as the preprocessor does; or $null where that cannot be
    # done exactly: a macro defined more than once, # (stringizing), a
    # variadic macro, the wrong number of arguments, a paste that makes no
    # single token, or nesting past eight. Object-like macros are left for
    # Get-StringValues. This is how a table filled by a list macro
    # (`{ XHCI_QK_VALUE_NAMES(HCD_QK_WIDE) }`) is read whole.
    param([object[]]$Tok, [int]$Depth = 0)
    if ($Depth -gt 8) { return $null }
    $out = New-Object System.Collections.Generic.List[object]
    $i = 0
    while ($i -lt $Tok.Count) {
        $t = $Tok[$i]
        if (-not ($t.K -eq "id" -and $i + 1 -lt $Tok.Count -and $Tok[$i + 1].T -eq "(" -and $script:macros.ContainsKey($t.T) -and $null -ne $script:macros[$t.T][0].Params)) {
            $out.Add($t); $i++; continue
        }
        $defs = @($script:macros[$t.T])
        if ($defs.Count -ne 1) { return $null }
        $params = @($defs[0].Params)
        if ($params -ccontains "__VA_ARGS__" -or $params -ccontains "") { return $null }
        $close = Find-Close $Tok ($i + 1)
        if ($close -lt 0) { return $null }
        $margs = @(Split-TopLevel $Tok ($i + 2) ($close - 1))
        if ($margs.Count -ne $params.Count) { return $null }
        $sub = New-Object System.Collections.Generic.List[object]
        foreach ($b in @($defs[0].Body)) {
            if ($b.T -eq "#") { return $null }
            $pi = if ($b.K -eq "id") { [Array]::IndexOf([string[]]$params, $b.T) } else { -1 }
            if ($pi -ge 0) { foreach ($a in @($margs[$pi])) { $sub.Add($a) } } else { $sub.Add($b) }
        }
        $k = 0
        while ($k -lt $sub.Count) {
            if ($sub[$k].T -ne "##") { $k++; continue }
            if ($k -eq 0 -or $k + 1 -ge $sub.Count) { return $null }
            $joined = @(Get-CTokens ($sub[$k - 1].T + $sub[$k + 1].T))
            if ($joined.Count -ne 1) { return $null }
            $j = $joined[0]
            $l = $sub[$k - 1]
            $sub[$k - 1] = [pscustomobject]@{ K = $j.K; T = $j.T; V = $j.V; L = $l.L; D = 0; G = $l.G; A = $l.A; Q = $l.Q }
            $sub.RemoveRange($k, 2)
        }
        $again = Expand-CMacros $sub.ToArray() ($Depth + 1)
        if ($null -eq $again) { return $null }
        foreach ($x in $again) { $out.Add($x) }
        $i = $close + 1
    }
    return ,$out.ToArray()
}

function Get-NameClass {
    # name, case, bare, fragment, or none, for a string a driver holds.
    param([string]$S)
    if ($S -match '^(?i)rdcusb[a-z0-9_]*$') {
        if ($S.Length -eq $prefix.Length) { return "bare" }
        if (-not $S.StartsWith($prefix, [StringComparison]::Ordinal)) { return "case" }
        return "name"
    }
    if ($S.Length -ge 3 -and $S.Length -lt $prefix.Length -and $prefix.StartsWith($S, [StringComparison]::OrdinalIgnoreCase)) { return "fragment" }
    return "none"
}

function Get-LiteralStrings {
    # Each run of adjacent literals (macros defined as strings among them),
    # with the strings it can be and its line.
    param([object[]]$Tok)
    $out = New-Object System.Collections.Generic.List[object]
    $i = 0
    while ($i -lt $Tok.Count) {
        $t = $Tok[$i]
        # A part is a literal or a name defined as strings. A name no macro
        # is defined under is no part, and one already read as strings is
        # one, without asking Get-MacroStrings. A name defined but not yet
        # read is asked about each time: a lookup that fails on the depth
        # limit can succeed once the names it reaches have been read.
        $isPart = $t.K -eq "str"
        if (-not $isPart -and $t.K -eq "id") {
            $nm = $t.T
            if ($script:macroCache.ContainsKey($nm)) { $isPart = $true }
            elseif ($script:macros.ContainsKey($nm) -and $null -ne (Get-MacroStrings $nm)) { $isPart = $true }
        }
        if (-not $isPart) { $i++; continue }
        $start = $i
        $hasLiteral = $false
        while ($i -lt $Tok.Count) {
            $t = $Tok[$i]
            if ($t.K -eq "str") { $hasLiteral = $true; $i++; continue }
            if ($t.K -ne "id") { break }
            $nm = $t.T
            if ($script:macroCache.ContainsKey($nm)) { $i++; continue }
            if (-not $script:macros.ContainsKey($nm) -or $null -eq (Get-MacroStrings $nm)) { break }
            $i++
        }
        if ($hasLiteral) {
            $vals = Get-StringValues (Get-Slice $Tok $start ($i - 1))
            if ($null -ne $vals) { $out.Add(@{ Values = $vals; Line = $Tok[$start].L; Start = $start; End = $i - 1 }) }
        }
    }
    return ,$out.ToArray()
}

function Find-TopLevel {
    param([object[]]$Tok, [string]$Op, [int]$From = 0)
    $depth = 0
    for ($i = $From; $i -lt $Tok.Count; $i++) {
        $t = $Tok[$i].T
        if ($Tok[$i].K -ne "op") { continue }
        if ($t -eq "(" -or $t -eq "[" -or $t -eq "{") { $depth++ } elseif ($t -eq ")" -or $t -eq "]" -or $t -eq "}") { $depth-- }
        elseif ($depth -eq 0 -and $t -eq $Op) { return $i }
    }
    return -1
}

function New-Resolution { return @{ Names = New-Object System.Collections.Generic.List[string]; Params = New-Object System.Collections.Generic.List[string]; Why = $null } }

function Merge-Resolution {
    param($Into, $From)
    foreach ($n in $From.Names) { $Into.Names.Add($n) }
    foreach ($p in $From.Params) { $Into.Params.Add($p) }
    if ($null -ne $From.Why -and $null -eq $Into.Why) { $Into.Why = $From.Why }
}

function Get-LocalTable {
    # A function-local static array of literals, X[] = { "a", "b", NULL },
    # declared in the context's own body: @{ Names; Why } when the body
    # declares X so, $null when it does not. Why is set when the
    # declaration or a use in the body keeps its names from being known: an
    # element that is neither a literal, a macro defined as one, NULL nor 0
    # (a table read in part is refused), the array not static, or an
    # element assigned, stepped, its address taken, or the array named whole
    # but in sizeof or a count.
    param([string]$Name, $Ctx)
    if ($Ctx.IsFile) { return $null }
    $b = $Ctx.Body
    $at = -1
    for ($i = 1; $i -lt $b.Count - 1; $i++) {
        if ($b[$i].K -ne "id" -or $b[$i].T -cne $Name -or $b[$i + 1].T -ne "[") { continue }
        if ($b[$i - 1].T -eq "." -or $b[$i - 1].T -eq "->") { continue }
        $c = Find-Close $b ($i + 1)
        if ($c -lt 0 -or $c + 2 -ge $b.Count -or $b[$c + 1].T -ne "=" -or $b[$c + 2].T -ne "{") { continue }
        if ($at -ge 0) { return @{ Names = @(); Why = "'$Name' is declared twice in $($Ctx.Name)" } }
        $at = $i
    }
    if ($at -lt 0) { return $null }
    $static = $false
    for ($k = $at - 1; $k -ge 0; $k--) {
        $x = $b[$k].T
        if ($x -eq ";" -or $x -eq "{" -or $x -eq "}") { break }
        if ($x -ceq "static") { $static = $true }
    }
    if (-not $static) { return @{ Names = @(); Why = "the array '$Name' in $($Ctx.Name) is not static, so its elements can be set before the read" } }
    $c = Find-Close $b ($at + 1)
    $end = Find-Close $b ($c + 2)
    if ($end -lt 0) { return @{ Names = @(); Why = "the initializer of '$Name' does not close" } }
    $names = @()
    foreach ($e in (Split-TopLevel $b ($c + 3) ($end - 1))) {
        $e = @(Remove-Wrapping @($e))
        if ($e.Count -eq 0) { continue }
        if ($e.Count -eq 1 -and ($e[0].T -ceq "NULL" -or $e[0].T -eq "0")) { continue }
        $v = Get-StringValues $e
        if ($null -eq $v) { return @{ Names = @(); Why = "the array '$Name' in $($Ctx.Name) holds something other than literals (line $($e[0].L)), so it can be read in part only" } }
        $names += $v
    }
    for ($i = 0; $i -lt $b.Count; $i++) {
        if ($b[$i].K -ne "id" -or $b[$i].T -cne $Name -or $i -eq $at) { continue }
        if ($i -gt 0 -and ($b[$i - 1].T -eq "." -or $b[$i - 1].T -eq "->")) { continue }
        $end2 = Get-ChainEnd $b $i
        $prev = if ($i -gt 0) { $b[$i - 1].T } else { "" }
        if ($prev -eq "&") { return @{ Names = @(); Why = "the address of '$Name', or of an element, is taken in $($Ctx.Name) (line $($b[$i].L))" } }
        if (Test-Stepped $b $i) { return @{ Names = @(); Why = "an element of '$Name' is stepped in $($Ctx.Name) (line $($b[$i].L))" } }
        if (Test-Assignment $b $end2) { return @{ Names = @(); Why = "'$Name' is assigned to in $($Ctx.Name) (line $($b[$i].L))" } }
        if ($end2 -eq $i + 1) {
            $next = if ($end2 -lt $b.Count) { $b[$end2].T } else { "" }
            $counted = ($prev -eq "sizeof") -or ($prev -eq "(" -and $next -eq ")" -and $i -ge 2 -and ($b[$i - 2].T -ceq "sizeof" -or $countMacros -ccontains $b[$i - 2].T))
            if (-not $counted) { return @{ Names = @(); Why = "'$Name' is named whole in $($Ctx.Name) (line $($b[$i].L)), so it can be handed on and changed" } }
        }
    }
    return @{ Names = $names; Why = $null }
}

function Get-PointerType {
    # The structure type a pointer P is declared to point to in a context
    # (its parameters, then its body): T *P, const T *P, T const *P, T *const
    # P. "" when it is declared so nowhere, or twice with different types.
    param([string]$Name, $Ctx)
    $found = ""
    foreach ($toks in @($Ctx.Decl, $Ctx.Body)) {
        if ($null -eq $toks) { continue }
        $b = @($toks)
        for ($i = 2; $i -lt $b.Count; $i++) {
            if ($b[$i].K -ne "id" -or $b[$i].T -cne $Name) { continue }
            $k = $i - 1
            if ($b[$k].T -ceq "const") { $k-- }
            if ($k -lt 1 -or $b[$k].T -ne "*") { continue }
            $k--
            if ($b[$k].T -ceq "const") { $k-- }
            if ($k -lt 0 -or $b[$k].K -ne "id" -or -not $script:structs.ContainsKey($b[$k].T)) { continue }
            if ($found -ne "" -and $found -cne $b[$k].T) { return "" }
            $found = $b[$k].T
        }
    }
    return $found
}

function Test-OnlyTables {
    # Whether every object of structure type $Type the sources hold is a const
    # table of structures the check read: no other variable or array of the
    # type (T x, T x[...]), no cast to a pointer to it, and no sizeof of it
    # (which an allocation would take). $null when so; else why not.
    param([string]$Type)
    $tabs = @($script:structTableType.Keys | Where-Object { $script:structTableType[$_] -ceq $Type })
    if ($tabs.Count -eq 0) { return "no table of $Type is read" }
    foreach ($n in $tabs) { if (-not $script:constTables[$n]) { return "the table '$n' of $Type is not const" } }
    if ($null -eq $script:codeIndex) {
        # Where each structure type's name is, so that the whole of every
        # file is not walked for each type asked about: a type here is a
        # name of $script:structs.
        $script:codeIndex = New-CMap
        for ($f = 0; $f -lt $script:allCode.Count; $f++) {
            $c = @($script:allCode[$f])
            for ($i = 0; $i -lt $c.Count; $i++) {
                if ($c[$i].K -ne "id" -or -not $script:structs.ContainsKey($c[$i].T)) { continue }
                $at = $script:codeIndex[$c[$i].T]
                if ($null -eq $at) { $at = New-Object System.Collections.Generic.List[int]; $script:codeIndex[$c[$i].T] = $at }
                $at.Add($f); $at.Add($i)
            }
        }
    }
    $where = $script:codeIndex[$Type]
    if ($null -eq $where) { return $null }
    $prevFile = -1
    $c = @()
    # Each place the type's name is, in file order and then token order.
    for ($w = 0; $w -lt $where.Count; $w += 2) {
        if ($where[$w] -ne $prevFile) { $prevFile = $where[$w]; $c = @($script:allCode[$prevFile]) }
        $i = $where[$w + 1]
        if ($i -gt 0 -and ($c[$i - 1].T -eq "struct" -or $c[$i - 1].T -eq "}")) { continue }
        $k = $i + 1
        if ($k -lt $c.Count -and $c[$k].T -ceq "const") { $k++ }
        if ($k -lt $c.Count -and $c[$k].T -eq "*") {
            # A cast, ( [const] T * [const] ): the parenthesis closes
            # right after the pointer, as no parameter list does.
            $m = $k + 1
            if ($m -lt $c.Count -and $c[$m].T -ceq "const") { $m++ }
            $open = ($i -gt 0 -and $c[$i - 1].T -eq "(") -or ($i -gt 1 -and $c[$i - 1].T -ceq "const" -and $c[$i - 2].T -eq "(")
            if ($open -and $m -lt $c.Count -and $c[$m].T -eq ")") { return "a cast to a pointer to $Type (line $($c[$i].L))" }
            continue
        }
        if ($i -gt 1 -and $c[$i - 1].T -eq "(" -and $c[$i - 2].T -ceq "sizeof") { return "sizeof($Type) is taken (line $($c[$i].L)), as an allocation of one would" }
        if ($k -lt $c.Count -and $c[$k].K -eq "id") {
            if ($tabs -ccontains $c[$k].T) { continue }
            if ($k + 1 -lt $c.Count -and $c[$k + 1].T -eq "(") { continue }   # a function returning T
            return "'$($c[$k].T)' is an object of $Type that is not a table the check read (line $($c[$k].L))"
        }
    }
    return $null
}

function Resolve-ValueName {
    # What a value-name argument can be: Names, the strings; Params, the
    # enclosing reader's parameters it passes on ("index:kind"); Why, set when
    # it is something the check cannot read.
    param([object[]]$Tok, $Ctx, [int]$Depth = 0)
    $r = New-Resolution
    if ($Depth -gt 8) { $r.Why = "macros nested too deep to follow"; return $r }
    $t = Remove-Wrapping $Tok
    $text = (@($t | ForEach-Object { $_.T }) -join " ")
    if ($t.Count -eq 0) { $r.Why = "an empty value name"; return $r }
    if ($t.Count -eq 1 -and ($t[0].T -ceq "NULL" -or $t[0].T -eq "0")) { return $r }
    $q = Find-TopLevel $t "?"
    if ($q -ge 0) {
        # c ? a : b, the colon the one that matches this question mark.
        $depth = 0; $c = -1
        for ($k = $q + 1; $k -lt $t.Count; $k++) {
            if ($t[$k].T -eq "?") { $depth++ } elseif ($t[$k].T -eq ":") { if ($depth -eq 0) { $c = $k; break }; $depth-- }
        }
        if ($c -lt 0) { $r.Why = "'$text' is a conditional the check cannot split"; return $r }
        Merge-Resolution $r (Resolve-ValueName (Get-Slice $t ($q + 1) ($c - 1)) $Ctx ($Depth + 1))
        Merge-Resolution $r (Resolve-ValueName (Get-Slice $t ($c + 1) ($t.Count - 1)) $Ctx ($Depth + 1))
        return $r
    }
    $vals = Get-StringValues $t
    if ($null -ne $vals) { foreach ($v in $vals) { $r.Names.Add($v) }; return $r }
    if ($t.Count -eq 1 -and $t[0].K -eq "id") {
        $n = $t[0].T
        $pi = [Array]::IndexOf([string[]]$Ctx.Params, $n)
        if ($pi -ge 0) { $r.Params.Add("${pi}:str"); return $r }
        if ($script:macros.ContainsKey($n)) {
            foreach ($def in $script:macros[$n]) {
                if ($null -ne $def.Params) { $r.Why = "'$n' is a function-like macro"; return $r }
                Merge-Resolution $r (Resolve-ValueName $def.Body $Ctx ($Depth + 1))
            }
            return $r
        }
    }
    if ($t.Count -ge 3 -and $t[0].K -eq "id" -and $t[1].T -eq "[" -and (Find-Close $t 1) -eq $t.Count - 1) {
        # An element of a static array of literals the reading function
        # declares itself: its own, whatever arrays of the name hold
        # elsewhere.
        $lt = Get-LocalTable $t[0].T $Ctx
        if ($null -ne $lt) {
            if ($null -ne $lt.Why) { $r.Why = "'$text' is an element of a table the check cannot read whole: $($lt.Why)"; return $r }
            foreach ($v in $lt.Names) { $r.Names.Add($v) }
            return $r
        }
    }
    if ($t.Count -eq 3 -and $t[0].K -eq "id" -and $t[1].T -eq "->" -and $t[2].K -eq "id") {
        # P->Member, P declared a pointer to a structure type every object
        # of which is a const table the check read: the member's names over
        # every such table.
        $type = Get-PointerType $t[0].T $Ctx
        if ($type -ne "") {
            $why = Test-OnlyTables $type
            if ($null -ne $why) { $r.Why = "'$text' points to a $type the check cannot show is one of its tables: $why"; return $r }
            $tabs = @($script:structTableType.Keys | Where-Object { $script:structTableType[$_] -ceq $type })
            foreach ($n in $tabs) {
                $key = "$n.$($t[2].T)"
                if ($script:notTables.ContainsKey($key)) { $r.Why = "'$text' points into '$n', whose member $($t[2].T) the check cannot read whole: $($script:notTables[$key])"; return $r }
                if (-not $script:tables.ContainsKey($key)) { $r.Why = "'$text' points into '$n', whose member $($t[2].T) holds no literal"; return $r }
            }
            foreach ($n in $tabs) { foreach ($v in $script:tables["$n.$($t[2].T)"]) { $r.Names.Add($v) } }
            return $r
        }
    }
    if ($t.Count -ge 6 -and $t[0].K -eq "id" -and $t[1].T -eq "[" -and $script:structTables.ContainsKey($t[0].T) -and ($script:structTables[$t[0].T] -eq "" -or $script:structTables[$t[0].T] -eq $Ctx.File)) {
        # A member of an element of a table of structures, name[i].Member.
        $c = Find-Close $t 1
        if ($c -eq $t.Count - 3 -and $t[$c + 1].T -eq "." -and $t[$c + 2].K -eq "id") {
            $key = "$($t[0].T).$($t[$c + 2].T)"
            if ($script:notTables.ContainsKey($key)) { $r.Why = "'$text' is a member of an element of '$($t[0].T)', whose names the check cannot know at the read: $($script:notTables[$key])"; return $r }
            if ($script:tables.ContainsKey($key)) { foreach ($v in $script:tables[$key]) { $r.Names.Add($v) }; return $r }
        }
    }
    if ($t.Count -ge 3 -and $t[0].K -eq "id" -and $t[1].T -eq "[" -and (Find-Close $t 1) -eq $t.Count - 1 -and $script:tables.ContainsKey($t[0].T)) {
        if ($script:notTables.ContainsKey($t[0].T)) { $r.Why = "'$text' is an element of '$($t[0].T)', whose names the check cannot know at the read: $($script:notTables[$t[0].T])"; return $r }
        foreach ($v in $script:tables[$t[0].T]) { $r.Names.Add($v) }
        return $r
    }
    if ($t.Count -ge 3 -and $t[0].K -eq "id" -and $t[1].T -eq "(" -and (Find-Close $t 1) -eq $t.Count - 1 -and $script:returnFns.ContainsKey($t[0].T)) {
        # A call of a function whose whole body returns one expression: the
        # names that expression can be, read in that function. Its answer
        # may not hang on its arguments, which the check does not carry in.
        $fn = $script:returnFns[$t[0].T]
        if ($null -eq $fn) { $r.Why = "'$text' calls $($t[0].T), which is defined more than once, or is also a macro"; return $r }
        $fb = @($fn.Body)
        $res = Resolve-ValueName (Get-Slice $fb 2 ($fb.Count - 3)) $fn ($Depth + 1)
        if ($null -ne $res.Why) { $r.Why = "'$text' calls $($t[0].T), whose answer the check cannot read: $($res.Why)"; return $r }
        if ($res.Params.Count -gt 0) { $r.Why = "'$text' calls $($t[0].T), which answers with a parameter of its own"; return $r }
        foreach ($v in $res.Names) { $r.Names.Add($v) }
        return $r
    }
    $r.Why = "'$text' is not a literal, a macro defined as one, an element of a table of literals or a parameter of the reader"
    return $r
}

$ustrInits = New-CMap
foreach ($k in @("RtlInitUnicodeString", "NdisInitUnicodeString", "NdisInitializeString", "RtlInitString", "RtlInitAnsiString")) { $ustrInits[$k] = 1 }
$ustrConsts = @("RTL_CONSTANT_STRING", "NDIS_STRING_CONST")

function Resolve-CountedName {
    # A value name passed as a counted string (UNICODE_STRING, NDIS_STRING):
    # &var, where var is set in the same function exactly once, from a name,
    # by one of the Init functions or a constant-string macro, and is changed
    # nowhere: no other assignment to it or to a member, no step, and its
    # address handed to no call but one that reads, writes or deletes a
    # registry value by it. A counted string set from a literal and then
    # changed holds a name the check cannot know, so it is refused rather
    # than taken at its first value. Or the reader's own parameter.
    param([object[]]$Tok, $Ctx)
    $r = New-Resolution
    $t = Remove-Wrapping $Tok
    $text = (@($t | ForEach-Object { $_.T }) -join " ")
    if ($t.Count -eq 1 -and $t[0].K -eq "id") {
        $pi = [Array]::IndexOf([string[]]$Ctx.Params, $t[0].T)
        if ($pi -ge 0) { $r.Params.Add("${pi}:ustr"); return $r }
    }
    if (-not ($t.Count -eq 2 -and $t[0].T -eq "&" -and $t[1].K -eq "id")) { $r.Why = "'$text' is not the address of a counted string the check can follow"; return $r }
    $var = $t[1].T
    $body = $Ctx.Body
    $inits = 0
    $bad = $null
    for ($i = 0; $i -lt $body.Count; $i++) {
        $b = $body[$i]
        if ($b.K -ne "id" -or $b.T -cne $var) { continue }
        if ($i -gt 0 -and ($body[$i - 1].T -eq "." -or $body[$i - 1].T -eq "->")) { continue }
        $prev = if ($i -gt 0) { $body[$i - 1].T } else { "" }
        # && is a logical and, not an address taken.
        if ($prev -eq "&" -and $i -ge 2 -and $body[$i - 2].T -eq "&" -and $body[$i - 1].G) { $prev = "&&" }
        $end = Get-ChainEnd $body $i
        $why = $null
        if ($prev -eq "&") {
            $call = Get-EnclosingCall $body ($i - 1) $end
            if ($end -eq $i + 1 -and $null -ne $call -and $ustrInits.ContainsKey($call.Name) -and $call.Index -eq 0) {
                $close = Find-Close $body $call.Open
                $cargs = Split-TopLevel $body ($call.Open + 1) ($close - 1)
                if ($cargs.Count -ge 2) { $inits++; Merge-Resolution $r (Resolve-ValueName $cargs[1] $Ctx) } else { $why = "set by $($call.Name) from nothing" }
            } elseif ($end -eq $i + 1 -and $null -ne $call -and ($null -eq $script:countedSafe -or $script:countedSafe.ContainsKey($call.Name))) {
                # Handed to a call that uses the name as it stands.
            } elseif ($null -ne $call -and $end -eq $i + 1) {
                $why = "handed by address to $($call.Name), which could change it"
            } else {
                $why = "taken by address (or a member's address taken)"
            }
        } elseif ($i -ge 2 -and $prev -eq "(" -and $body[$i - 2].T -ceq "DECLARE_CONST_UNICODE_STRING") {
            $close = Find-Close $body ($i - 1)
            $cargs = Split-TopLevel $body $i ($close - 1)
            if ($cargs.Count -ge 2) { $inits++; Merge-Resolution $r (Resolve-ValueName $cargs[1] $Ctx) } else { $why = "declared from nothing" }
        } elseif ($end -eq $i + 1 -and $end -lt $body.Count -and (Test-Assignment $body $end) -and $body[$end].T -eq "=") {
            if ($end + 2 -lt $body.Count -and $ustrConsts -ccontains $body[$end + 1].T -and $body[$end + 2].T -eq "(") {
                $close = Find-Close $body ($end + 2)
                $cargs = Split-TopLevel $body ($end + 3) ($close - 1)
                if ($cargs.Count -ge 1) { $inits++; Merge-Resolution $r (Resolve-ValueName $cargs[0] $Ctx) } else { $why = "set from nothing" }
            } else {
                $why = "assigned"
            }
        } elseif (Test-Assignment $body $end) {
            $why = if ($end -gt $i + 1) { "changed through a member or an element" } else { "assigned" }
        } elseif (Test-Stepped $body $i) {
            $why = "stepped"
        }
        if ($null -ne $why -and $null -eq $bad) { $bad = "$why at line $($b.L)" }
    }
    if ($null -ne $script:countedSafe) {
        if ($null -ne $bad) { $r.Why = "the counted string '$var' is $bad in $($Ctx.Name), so the name it holds when it is read cannot be known" }
        elseif ($inits -gt 1) { $r.Why = "the counted string '$var' is set $inits times in $($Ctx.Name), so which name it holds when it is read cannot be known; give each name a counted string of its own" }
    }
    if ($inits -eq 0 -and $null -eq $r.Why) { $r.Why = "the counted string '$var' is set nowhere the check can see in $($Ctx.Name)" }
    return $r
}

# The system's functions that take a registry value name, and the argument
# (from 0) that holds it: str for a string pointer, ustr for a counted
# string. RtlQueryRegistryValues takes its names in the Name field of its
# table, read where the table is filled in.
$primitiveReaders = @{
    "ZwQueryValueKey" = @("1:ustr"); "NtQueryValueKey" = @("1:ustr"); "NdisReadConfiguration" = @("3:ustr")
    "RegQueryValueExA" = @("1:str"); "RegQueryValueExW" = @("1:str"); "RegQueryValueEx" = @("1:str")
    "RegGetValueA" = @("2:str"); "RegGetValueW" = @("2:str"); "RegGetValue" = @("2:str")
    "SHGetValueA" = @("2:str"); "SHGetValueW" = @("2:str"); "SHGetValue" = @("2:str")
    "_RegQueryValueEx" = @("1:str"); "VMM_RegQueryValueEx" = @("1:str")
    # RDCUPFW.VXD's name for that VMM service, a call sequence its #pragma aux
    # spells (src\vxd\pfw\rdcu_pfw.c), so with no body the check could follow.
    "PfwRegQueryValueEx" = @("1:str")
    "CM_Read_Registry_Value" = @("2:str"); "_CM_Read_Registry_Value" = @("2:str")
}
# The same for the functions that write a value: the evidence an exemption
# rests on (scripts\settings\README.md), that the driver writes the value
# itself.
$primitiveWriters = @{
    "ZwSetValueKey" = @("1:ustr"); "NtSetValueKey" = @("1:ustr"); "NdisWriteConfiguration" = @("2:ustr")
    "RegSetValueExA" = @("1:str"); "RegSetValueExW" = @("1:str"); "RegSetValueEx" = @("1:str")
    "_RegSetValueEx" = @("1:str"); "VMM_RegSetValueEx" = @("1:str")
    "PfwRegSetValueEx" = @("1:str")
    "RtlWriteRegistryValue" = @("2:str"); "CM_Write_Registry_Value" = @("2:str"); "_CM_Write_Registry_Value" = @("2:str")
}
$countedPassive = @("ZwDeleteValueKey", "NtDeleteValueKey")
$registryTableTypes = @("RTL_QUERY_REGISTRY_TABLE", "PRTL_QUERY_REGISTRY_TABLE", "_RTL_QUERY_REGISTRY_TABLE")

function Get-CUnits {
    # A file's readers' contexts: each function definition, and each macro
    # (a call inside a macro body runs wherever the macro is used). Each
    # context: Name, Params, Body, File, and the file's registry tables.
    param([object[]]$Code, [object[]]$Directives, [string]$File)
    $units = @()
    $regTables = New-CMap
    $inBody = New-Object bool[] ($Code.Count + 1)
    for ($i = 0; $i -lt $Code.Count - 1; $i++) {
        if ($Code[$i].K -eq "id" -and $registryTableTypes -ccontains $Code[$i].T) {
            $k = $i + 1
            while ($k -lt $Code.Count -and $Code[$k].T -eq "*") { $k++ }
            if ($k -lt $Code.Count -and $Code[$k].K -eq "id") { $regTables[$Code[$k].T] = $true }
        }
    }
    $depth = 0
    $i = 0
    while ($i -lt $Code.Count) {
        $t = $Code[$i]
        if ($t.A) { $i++; continue }
        if ($t.K -eq "op" -and $t.T -eq "{") { $depth++ } elseif ($t.K -eq "op" -and $t.T -eq "}") { $depth-- }
        if ($depth -eq 0 -and $t.K -eq "id" -and $i + 1 -lt $Code.Count -and $Code[$i + 1].T -eq "(" -and $cKeywords -cnotcontains $t.T) {
            $close = Find-Close $Code ($i + 1) -SkipAlt
            if ($close -lt 0) { break }
            $j = $close + 1
            while ($j -lt $Code.Count -and $Code[$j].A) { $j++ }
            if ($j -lt $Code.Count -and $Code[$j].T -eq "{") {
                $end = Find-Close $Code $j -SkipAlt
                if ($end -lt 0) { $end = $Code.Count - 1 }
                $units += @{ Name = $t.T; Params = (Get-ParamNames $Code ($i + 1) $close); Decl = (Get-Slice $Code ($i + 1) $close); Body = (Get-Slice $Code $j $end); File = $File; Line = $t.L; RegTables = $regTables; IsFile = $false }
                for ($k = $j; $k -le $end; $k++) { $inBody[$k] = $true }
                $i = $end + 1
                continue
            }
            $i = $close + 1
            continue
        }
        $i++
    }
    # The code outside every function is a context too: a table filled in
    # by an initializer there names its values there, and a reader's address
    # can be taken there. It holds declarations, not calls.
    $outside = New-Object System.Collections.Generic.List[object]
    for ($k = 0; $k -lt $Code.Count; $k++) { if (-not $inBody[$k]) { $outside.Add($Code[$k]) } }
    $units += @{ Name = "(file scope of $File)"; Params = @(); Body = $outside.ToArray(); File = $File; Line = 1; RegTables = $regTables; IsFile = $true }
    foreach ($d in $Directives) {
        if ($null -eq $d.Name) { continue }
        $units += @{ Name = $d.Name; Params = $(if ($null -eq $d.Params) { @() } else { $d.Params }); Body = $d.Body; File = $File; Line = $d.Line; RegTables = $regTables; IsFile = $false }
    }
    return ,$units
}

function Get-CallSites {
    # Every call in a context's body: Name, Args, Line. A call through a
    # structure member (p->Read(...)) is no call by name and is not listed.
    # A site's closing parenthesis and arguments are found when a reader
    # needs them (Get-SiteArgs), not for every call of the tree; a call whose
    # parenthesis does not close is no site there.
    param($Unit)
    $sites = New-Object System.Collections.Generic.List[object]
    if ($Unit.IsFile) { return ,$sites.ToArray() }
    $b = $Unit.Body
    for ($i = 0; $i -lt $b.Count - 1; $i++) {
        if ($b[$i].K -ne "id" -or $b[$i + 1].T -ne "(" -or $cKeywords -ccontains $b[$i].T) { continue }
        if ($i -gt 0 -and ($b[$i - 1].T -eq "." -or $b[$i - 1].T -eq "->")) { continue }
        $sites.Add(@{ Name = $b[$i].T; Open = $i + 1; Args = $null; Dead = $false; Line = $b[$i].L; Unit = $Unit; Q = $b[$i].Q })
    }
    return ,$sites.ToArray()
}

function Get-SiteArgs {
    # Makes a call site's Args: the token runs between the top-level commas
    # of its parentheses; Dead is set when they do not close.
    param($Site)
    if ($null -ne $Site.Args -or $Site.Dead) { return }
    $b = $Site.Unit.Body
    $close = Find-Close $b $Site.Open
    if ($close -lt 0) { $Site.Dead = $true; return }
    $Site.Args = Split-TopLevel $b ($Site.Open + 1) ($close - 1)
}

function Get-TableNameSites {
    # The value names a context puts in an RTL query table: an assignment
    # to the Name field of a table variable (t[0].Name = ..., p->Name = ...),
    # and the third member, or the .Name member, of each entry of a table's
    # initializer.
    param($Unit)
    $sites = @()
    $b = $Unit.Body
    for ($i = 0; $i -lt $b.Count; $i++) {
        if ($b[$i].K -ne "id" -or -not $Unit.RegTables.ContainsKey($b[$i].T)) { continue }
        $k = $i + 1
        if ($k -lt $b.Count -and $b[$k].T -eq "[") { $k = (Find-Close $b $k) + 1; if ($k -le 0) { continue } }
        if ($k + 3 -lt $b.Count -and ($b[$k].T -eq "." -or $b[$k].T -eq "->") -and $b[$k + 1].T -ceq "Name" -and $b[$k + 2].T -eq "=" -and $b[$k + 3].T -ne "=") {
            $end = $k + 3
            $depth = 0
            while ($end -lt $b.Count) {
                $x = $b[$end].T
                if ($x -eq "(" -or $x -eq "[") { $depth++ } elseif ($x -eq ")" -or $x -eq "]") { if ($depth -eq 0) { break }; $depth-- }
                elseif ($depth -eq 0 -and ($x -eq ";" -or $x -eq ",")) { break }
                $end++
            }
            $sites += @{ Expr = (Get-Slice $b ($k + 3) ($end - 1)); Line = $b[$i].L; Unit = $Unit; Q = $b[$i].Q }
        } elseif ($k + 1 -lt $b.Count -and $b[$k].T -eq "=" -and $b[$k + 1].T -eq "{") {
            $close = Find-Close $b ($k + 1)
            if ($close -lt 0) { continue }
            foreach ($entry in (Split-TopLevel $b ($k + 2) ($close - 1))) {
                $entry = @($entry)
                if ($entry.Count -lt 2 -or $entry[0].T -ne "{") { continue }
                $members = Split-TopLevel $entry 1 ($entry.Count - 2)
                $named = $false
                foreach ($mem in $members) {
                    $mem = @($mem)
                    if ($mem.Count -ge 3 -and $mem[0].T -eq "." ) {
                        $named = $true
                        if ($mem[1].T -ceq "Name" -and $mem[2].T -eq "=") { $sites += @{ Expr = (Get-Slice $mem 3 ($mem.Count - 1)); Line = $mem[0].L; Unit = $Unit; Q = $mem[0].Q } }
                    }
                }
                if (-not $named -and $members.Count -ge 3) { $sites += @{ Expr = @($members[2]); Line = $entry[0].L; Unit = $Unit; Q = $entry[0].Q } }
            }
        }
    }
    return ,$sites
}

function Get-TableStrings {
    # The strings of an initializer's elements when each is a literal or a
    # macro defined as one; else $null. An empty element (a trailing comma)
    # is none.
    param([object[]]$Init)
    $vals = @()
    foreach ($e in (Split-TopLevel $Init 0 ($Init.Count - 1))) {
        $e = @($e)
        if ($e.Count -eq 0) { continue }
        $v = Get-StringValues (Remove-Wrapping $e)
        if ($null -eq $v) { return $null }
        $vals += $v
    }
    return ,$vals
}

function Get-StructMembers {
    # The members of each structure a file defines, in order, by its tag and
    # by each name a typedef gives it: typedef struct _T { const char *Name;
    # ULONG V; } T; makes _T and T both stand for @("Name", "V"). A member's
    # name is the last identifier of its declarator past any array brackets,
    # or the one after the * in the first parentheses of a pointer to a
    # function. A name defined twice with different members stands for none.
    param([object[]]$Code)
    for ($i = 0; $i -lt $Code.Count - 1; $i++) {
        if ($Code[$i].T -cne "struct") { continue }
        $k = $i + 1
        $tag = $null
        if ($Code[$k].K -eq "id") { $tag = $Code[$k].T; $k++ }
        if ($k -ge $Code.Count -or $Code[$k].T -ne "{") { continue }
        $close = Find-Close $Code $k
        if ($close -lt 0) { continue }
        $members = @()
        $decl = New-Object System.Collections.Generic.List[object]
        $depth = 0
        for ($j = $k + 1; $j -lt $close; $j++) {
            $t = $Code[$j]
            if ($t.T -eq "{" -or $t.T -eq "(" -or $t.T -eq "[") { $depth++ } elseif ($t.T -eq "}" -or $t.T -eq ")" -or $t.T -eq "]") { $depth-- }
            if ($depth -eq 0 -and $t.T -eq ";") {
                $da = $decl.ToArray()
                foreach ($d in (Split-TopLevel $da 0 ($da.Count - 1))) {
                    $d = @($d)
                    $name = ""
                    for ($m = 0; $m -lt $d.Count - 2; $m++) {
                        if ($d[$m].T -eq "(" -and $d[$m + 1].T -eq "*" -and $d[$m + 2].K -eq "id") { $name = $d[$m + 2].T; break }
                    }
                    if ($name -eq "") {
                        $dd = 0
                        for ($m = $d.Count - 1; $m -ge 0; $m--) {
                            if ($d[$m].T -eq "]") { $dd++ } elseif ($d[$m].T -eq "[") { $dd-- }
                            elseif ($dd -eq 0 -and $d[$m].K -eq "id") { $name = $d[$m].T; break }
                        }
                    }
                    $members += $name
                }
                $decl = New-Object System.Collections.Generic.List[object]
                continue
            }
            $decl.Add($t)
        }
        $names = @()
        if ($null -ne $tag) { $names += $tag }
        if ($i -gt 0 -and $Code[$i - 1].T -ceq "typedef") {
            for ($j = $close + 1; $j -lt $Code.Count -and $Code[$j].T -ne ";"; $j++) {
                if ($Code[$j].K -eq "id" -and $j + 1 -lt $Code.Count -and ($Code[$j + 1].T -eq "," -or $Code[$j + 1].T -eq ";")) { $names += $Code[$j].T }
            }
        }
        foreach ($n in $names) {
            if ($script:structs.ContainsKey($n) -and $null -ne $script:structs[$n] -and ((@($script:structs[$n]) -join ",") -cne ($members -join ","))) { $script:structs[$n] = $null; continue }
            $script:structs[$n] = $members
        }
    }
}

function Get-StructTable {
    # A table of structures, name[] = { { a, b, ... }, ... }, each element
    # braced and its members given in order, or as .Member = value: for
    # every member of the element's structure (the type named just before
    # the table's name, as T name[] or struct T name[]), the strings the
    # elements give it, as the table "name.Member". A member that every
    # element gives a literal, a macro defined as one, NULL or 0 is such a
    # table; one an element gives anything else is marked as not one, with
    # why. Returns whether the initializer could be read this way.
    param([object[]]$Code, [int]$At, [object[]]$Init, [string]$File)
    $t = $Code[$At]
    if ($At -lt 1 -or $Code[$At - 1].K -ne "id" -or -not $script:structs.ContainsKey($Code[$At - 1].T)) { return $false }
    $members = $script:structs[$Code[$At - 1].T]
    if ($null -eq $members -or @($members).Count -eq 0) { return $false }
    $members = [string[]]@($members)
    $vals = @{}
    $bad = @{}
    foreach ($m in $members) { $vals[$m] = @() }
    foreach ($entry in (Split-TopLevel $Init 0 ($Init.Count - 1))) {
        $entry = @($entry)
        if ($entry.Count -eq 0) { continue }
        if ($entry[0].T -ne "{" -or (Find-Close $entry 0) -ne $entry.Count - 1) { return $false }
        $pos = 0
        foreach ($mem in (Split-TopLevel $entry 1 ($entry.Count - 2))) {
            $mem = @($mem)
            if ($mem.Count -eq 0) { continue }
            $name = $null
            if ($mem.Count -ge 3 -and $mem[0].T -eq "." -and $mem[1].K -eq "id" -and $mem[2].T -eq "=") {
                $name = $mem[1].T
                $mem = @(Get-Slice $mem 3 ($mem.Count - 1))
                $pos = [Array]::IndexOf($members, $name) + 1
            } elseif ($pos -lt $members.Count) {
                $name = $members[$pos]
                $pos++
            }
            if ($null -eq $name -or -not $vals.ContainsKey($name)) { return $false }
            $x = @(Remove-Wrapping $mem)
            if ($x.Count -eq 1 -and ($x[0].T -ceq "NULL" -or $x[0].T -eq "0")) { continue }
            $v = Get-StringValues $x
            if ($null -eq $v) { $bad[$name] = "the member $name of an element of '$($t.T)' holds something other than literals (line $($x[0].L))"; continue }
            $vals[$name] += $v
        }
    }
    foreach ($m in $members) {
        $key = "$($t.T).$m"
        if ($bad.ContainsKey($m)) { if (-not $script:notTables.ContainsKey($key)) { $script:notTables[$key] = $bad[$m] }; continue }
        if (@($vals[$m]).Count -eq 0) { continue }
        if ($script:tables.ContainsKey($key)) { $script:tables[$key] += $vals[$m] } else { $script:tables[$key] = @($vals[$m]) }
    }
    # A table declared static at file scope is seen in its own file alone,
    # so a name spelt the same in another file is not it.
    $static = $false
    for ($k = $At - 2; $k -ge 0 -and $k -ge $At - 4; $k--) { if ($Code[$k].T -ceq "static") { $static = $true } }
    $script:structTables[$t.T] = $(if ($static) { $File } else { "" })
    # const in the declaration, before the element type: no element, and so
    # no member, can be changed through the table or a pointer into it.
    $isConst = $false
    for ($k = $At - 2; $k -ge 0; $k--) {
        $x = $Code[$k].T
        if ($x -eq ";" -or $x -eq "}" -or $x -eq "{") { break }
        if ($x -ceq "const") { $isConst = $true }
    }
    $type = $Code[$At - 1].T
    if ($script:structTableType.ContainsKey($t.T) -and $script:structTableType[$t.T] -cne $type) { $script:structTableType[$t.T] = "" } else { $script:structTableType[$t.T] = $type }
    if ($isConst -and -not ($script:constTables.ContainsKey($t.T) -and -not $script:constTables[$t.T])) { $script:constTables[$t.T] = $true } else { $script:constTables[$t.T] = $false }
    return $true
}

function Get-LiteralTables {
    # Arrays initialized with literals alone, at file level or in a
    # function, by name: an element of one is a name the check can read. A
    # name that is also an array of anything else is no such table, since the
    # check does not tell scopes apart. An array of structures whose members
    # are given as literals is read member by member (Get-StructTable): a
    # member of an element, name[i].Member, is then a name the check can
    # read, while nothing changes that member (Test-TableUses).
    param([object[]]$Code, [string]$File)
    for ($i = 0; $i -lt $Code.Count; $i++) {
        $t = $Code[$i]
        if ($t.K -ne "id" -or $i + 1 -ge $Code.Count -or $Code[$i + 1].T -ne "[") { continue }
        $c = Find-Close $Code ($i + 1)
        if ($c -lt 0 -or $c + 2 -ge $Code.Count -or $Code[$c + 1].T -ne "=" -or $Code[$c + 2].T -ne "{") { continue }
        $end = Find-Close $Code ($c + 2)
        if ($end -lt 0) { continue }
        $init = Get-Slice $Code ($c + 3) ($end - 1)
        $vals = Get-TableStrings $init
        if ($null -eq $vals) {
            # A table filled by a list macro: read as the preprocessor
            # expands it, every element of it, or not at all.
            $x = Expand-CMacros $init
            if ($null -ne $x) { $vals = Get-TableStrings $x }
        }
        $ok = $null -ne $vals
        if (-not $ok) { [void](Get-StructTable $Code $i $init $File) }
        if (-not $ok) { if (-not $script:notTables.ContainsKey($t.T)) { $script:notTables[$t.T] = "an array of that name holds something other than literals (line $($t.L)), and the check does not tell scopes apart" } }
        elseif ($vals.Count -gt 0) {
            if ($script:tables.ContainsKey($t.T)) { $script:tables[$t.T] += $vals } else { $script:tables[$t.T] = $vals }
        }
    }
}

$countMacros = @("RTL_NUMBER_OF", "RTL_NUMBER_OF_V1", "RTL_NUMBER_OF_V2", "ARRAYSIZE", "ARRAY_SIZE", "_countof")

function Test-TableUses {
    # A table of literals stands for its names only while nothing changes
    # it: an element assigned or stepped, an element's address or the
    # table's taken, or the table named whole (and so handed on) anywhere but
    # in sizeof or a count makes its names ones the check cannot know at the
    # read. Read in every file, macros included, since a table's name is seen
    # from wherever it is declared.
    # A table of structures read member by member is held the same way, by
    # the members whose names it stands for: such a member of an element
    # assigned, stepped or its address taken, or an element or the table
    # used whole but in sizeof or a count, makes those names unknown; the
    # other members may change freely (ntos.c's Config[k].Value, written by
    # the read itself).
    param([object[]]$Tok, [string]$File)
    for ($i = 0; $i -lt $Tok.Count; $i++) {
        $t = $Tok[$i]
        if ($t.K -eq "id" -and $script:structTables.ContainsKey($t.T) -and ($script:structTables[$t.T] -eq "" -or $script:structTables[$t.T] -eq $File) -and -not ($i -gt 0 -and ($Tok[$i - 1].T -eq "." -or $Tok[$i - 1].T -eq "->"))) {
            $nameKeys = @($script:tables.Keys | Where-Object { $_.StartsWith("$($t.T).", [StringComparison]::Ordinal) })
            $end = Get-ChainEnd $Tok $i
            $member = $null
            if ($i + 1 -lt $Tok.Count -and $Tok[$i + 1].T -eq "[") {
                $c = Find-Close $Tok ($i + 1)
                if ($c -gt 0 -and $c + 2 -lt $Tok.Count -and $Tok[$c + 1].T -eq "." -and $Tok[$c + 2].K -eq "id") { $member = $Tok[$c + 2].T }
            }
            $prev = if ($i -gt 0) { $Tok[$i - 1].T } else { "" }
            if ($prev -eq "&" -and $i -ge 2 -and $Tok[$i - 2].T -eq "&" -and $Tok[$i - 1].G) { $prev = "&&" }
            $why = $null
            $hit = @()
            if ($null -ne $member) {
                if ($nameKeys -ccontains "$($t.T).$member") {
                    $hit = @("$($t.T).$member")
                    if ($prev -eq "&" -and -not $script:constTables[$t.T]) { $why = "the address of its member $member is taken" }
                    elseif (Test-Stepped $Tok $i) { $why = "its member $member is stepped" }
                    elseif (Test-Assignment $Tok $end) { $why = "its member $member is assigned to" }
                }
            } else {
                $hit = $nameKeys
                $own = ($end -gt $i + 1 -and $end + 1 -lt $Tok.Count -and $Tok[$end].T -eq "=" -and $Tok[$end + 1].T -eq "{")
                $next = if ($end -lt $Tok.Count) { $Tok[$end].T } else { "" }
                $counted = ($prev -eq "sizeof") -or ($prev -eq "(" -and $next -eq ")" -and $i -ge 2 -and ($Tok[$i - 2].T -ceq "sizeof" -or $countMacros -ccontains $Tok[$i - 2].T))
                # A const table handed on whole, or an element's address
                # taken, still cannot be changed through what is handed on.
                if (-not $own -and -not $counted -and -not $script:constTables[$t.T]) { $why = "an element of it, or the table, is used whole, so it can be handed on and changed" }
            }
            if ($null -ne $why) { foreach ($k in $hit) { if (-not $script:notTables.ContainsKey($k)) { $script:notTables[$k] = "$why at $File line $($t.L)" } } }
            continue
        }
        if ($t.K -ne "id" -or -not $script:tables.ContainsKey($t.T) -or $script:notTables.ContainsKey($t.T)) { continue }
        if ($i -gt 0 -and ($Tok[$i - 1].T -eq "." -or $Tok[$i - 1].T -eq "->")) { continue }
        $end = Get-ChainEnd $Tok $i
        # Its own initializer, name[...] = { ... }.
        if ($end -gt $i + 1 -and $end + 1 -lt $Tok.Count -and $Tok[$end].T -eq "=" -and $Tok[$end + 1].T -eq "{") { continue }
        $prev = if ($i -gt 0) { $Tok[$i - 1].T } else { "" }
        if ($prev -eq "&" -and $i -ge 2 -and $Tok[$i - 2].T -eq "&" -and $Tok[$i - 1].G) { $prev = "&&" }
        $why = $null
        if ($prev -eq "&") { $why = "its address, or an element's, is taken" }
        elseif (Test-Stepped $Tok $i) { $why = "an element is stepped" }
        elseif (Test-Assignment $Tok $end) { $why = "it is assigned to" }
        elseif ($end -eq $i + 1) {
            $next = if ($end -lt $Tok.Count) { $Tok[$end].T } else { "" }
            $counted = ($prev -eq "sizeof") -or ($prev -eq "(" -and $next -eq ")" -and $i -ge 2 -and ($Tok[$i - 2].T -ceq "sizeof" -or $countMacros -ccontains $Tok[$i - 2].T))
            if (-not $counted) { $why = "it is named whole, not indexed, so it can be handed on and changed" }
        }
        if ($null -ne $why) { $script:notTables[$t.T] = "$why at $File line $($t.L)" }
    }
}

function Split-CDirectives {
    # The code tokens, and each directive: a #define's Name, Params (null for
    # an object-like macro) and Body; other directives with no Name.
    param([object[]]$Tok)
    $codeList = New-Object System.Collections.Generic.List[object]
    $groups = [ordered]@{}
    # Keyed by text: an OrderedDictionary's integer indexer is a position.
    foreach ($t in $Tok) {
        if ($t.D -eq 0) { $codeList.Add($t); continue }
        $k = "d$($t.D)"
        if (-not $groups.Contains($k)) { $groups[$k] = New-Object System.Collections.Generic.List[object] }
        $groups[$k].Add($t)
    }
    $dirs = @()
    foreach ($k in $groups.Keys) {
        $d = $groups[$k].ToArray()
        if ($d.Count -ge 3 -and $d[1].T -ceq "define" -and $d[2].K -eq "id") {
            $params = $null
            $bodyFrom = 3
            if ($d.Count -gt 3 -and $d[3].T -eq "(" -and $d[3].G) {
                $c = Find-Close $d 3
                if ($c -lt 0) { $c = $d.Count - 1 }
                $params = @(Get-ParamNames $d 3 $c)
                $bodyFrom = $c + 1
            }
            $dirs += @{ Name = $d[2].T; Params = $params; Body = (Get-Slice $d $bodyFrom ($d.Count - 1)); Line = $d[0].L }
        } else {
            $dirs += @{ Name = $null; Params = $null; Body = @(); Line = $d[0].L }
        }
    }
    return @{ Code = $codeList.ToArray(); Directives = $dirs }
}

function Invoke-NameFlow {
    # The value names that reach a registry function of $Primitives: at each
    # call to one, or to a function or macro of the driver's own that passes
    # its parameter on to one, followed to every caller (and with -Tables at
    # each Name of an RTL query table). Returns @{ Names (@{ Name; File;
    # Line; Qemu }); Errors; Readers (each function and macro that takes a
    # value name, with the arguments that hold it) }. Qemu is set on a name
    # every way of which to a registry function passes through code compiled
    # in the qemu flavour alone (Test-QemuCondition): the call that names it
    # is in such code, or every way on from the reader it is handed to is.
    param([object[]]$Units, [object[]]$Sites, [hashtable]$Primitives, [switch]$Tables)
    $readers = New-CMap
    foreach ($k in $Primitives.Keys) { $readers[$k] = @($Primitives[$k]) }
    $errors = New-Object System.Collections.Generic.List[string]
    # Each name or parameter found at a call or a table's Name, with where
    # it was found: Callee and Spec the reader it is handed to ($null for a
    # table's Name, read by RtlQueryRegistryValues itself), Q the site's.
    $edges = New-Object System.Collections.Generic.List[object]
    $addReader = {
        param($Unit, [string]$Spec)
        if ($Unit.IsFile) { $errors.Add("$($Unit.File) line $($Unit.Line): a value name passed on at file scope"); return $false }
        if (-not $readers.ContainsKey($Unit.Name)) { $readers[$Unit.Name] = @() }
        if ($readers[$Unit.Name] -ccontains $Spec) { return $false }
        $readers[$Unit.Name] += $Spec
        return $true
    }
    $take = {
        param($Res, $Unit, [int]$Line, [string]$What, [bool]$SiteQ, $Callee, $CalleeSpec)
        $edges.Add(@{ Res = $Res; Unit = $Unit; Line = $Line; Q = $SiteQ; Callee = $Callee; Spec = $CalleeSpec })
        if ($null -ne $Res.Why) { $errors.Add("$($Unit.File) line ${Line} (in $($Unit.Name)): the value name $What is not one the check can read: $($Res.Why).") }
        $grew = $false
        foreach ($p in $Res.Params) { if (& $addReader $Unit $p) { $grew = $true } }
        return $grew
    }
    if ($Tables) {
        foreach ($u in $Units) {
            foreach ($s in (Get-TableNameSites $u)) { [void](& $take (Resolve-ValueName $s.Expr $u) $u $s.Line "in an RTL query table" ([bool]$s.Q) $null $null) }
        }
    }
    $done = @{}
    $grew = $true
    # The sites' names, to ask of the readers without taking each site; made
    # once for a list of sites, which every flow over it shares.
    if (-not [object]::ReferenceEquals($script:siteNamesOf, $Sites)) {
        $script:siteNames = New-Object string[] $Sites.Count
        for ($n = 0; $n -lt $Sites.Count; $n++) { $script:siteNames[$n] = $Sites[$n].Name }
        $script:siteNamesOf = $Sites
    }
    $siteNames = $script:siteNames
    while ($grew) {
        $grew = $false
        for ($n = 0; $n -lt $Sites.Count; $n++) {
            if (-not $readers.ContainsKey($siteNames[$n])) { continue }
            $s = $Sites[$n]
            Get-SiteArgs $s
            if ($s.Dead) { continue }
            foreach ($spec in @($readers[$s.Name])) {
                $key = "$n|$spec"
                if ($done.ContainsKey($key)) { continue }
                $done[$key] = $true
                $idx = [int]($spec.Split(":")[0])
                $kind = $spec.Split(":")[1]
                if ($idx -ge $s.Args.Count) { $errors.Add("$($s.Unit.File) line $($s.Line): $($s.Name) is called with $($s.Args.Count) arguments, so its value name, argument $($idx + 1), cannot be read."); continue }
                $res = if ($kind -eq "ustr") { Resolve-CountedName $s.Args[$idx] $s.Unit } else { Resolve-ValueName $s.Args[$idx] $s.Unit }
                if (& $take $res $s.Unit $s.Line "passed to $($s.Name)" ([bool]$s.Q) $s.Name $spec) { $grew = $true }
            }
        }
    }
    # The readers' arguments some way from which reaches a registry
    # function outside qemu-only code, "name|spec": the registry functions'
    # own, and a reader's parameter handed on there from code outside it.
    $always = New-CMap
    foreach ($k in $Primitives.Keys) { foreach ($sp in $Primitives[$k]) { $always["$k|$sp"] = $true } }
    $outside = {
        param($E)
        if ($E.Q) { return $false }
        return ($null -eq $E.Callee -or $always.ContainsKey("$($E.Callee)|$($E.Spec)"))
    }
    $more = $true
    while ($more) {
        $more = $false
        foreach ($e in $edges) {
            if (-not (& $outside $e)) { continue }
            foreach ($p in $e.Res.Params) { $k = "$($e.Unit.Name)|$p"; if (-not $always.ContainsKey($k)) { $always[$k] = $true; $more = $true } }
        }
    }
    $names = New-Object System.Collections.Generic.List[object]
    foreach ($e in $edges) {
        $q = -not (& $outside $e)
        foreach ($n in $e.Res.Names) { $names.Add(@{ Name = $n; File = $e.Unit.File; Line = $e.Line; Qemu = $q }) }
    }
    return @{ Names = $names.ToArray(); Errors = $errors.ToArray(); Readers = $readers; Always = $always }
}

# The functions that take a key's path, or another named object's, and the
# argument that holds it: how a literal is known to be a key's name, not a
# value's (the key names of Read-CSources).
$keyPathTakers = @{
    "RtlQueryRegistryValues" = @("1:str"); "RtlCheckRegistryKey" = @("1:str"); "RtlCreateRegistryKey" = @("1:str")
    "RtlWriteRegistryValue" = @("1:str"); "RtlDeleteRegistryValue" = @("1:str"); "InitializeObjectAttributes" = @("1:ustr")
    "RegOpenKeyExA" = @("1:str"); "RegOpenKeyExW" = @("1:str"); "RegOpenKeyEx" = @("1:str")
    "RegCreateKeyExA" = @("1:str"); "RegCreateKeyExW" = @("1:str"); "RegCreateKeyEx" = @("1:str")
    "RegOpenKeyA" = @("1:str"); "RegOpenKeyW" = @("1:str"); "RegOpenKey" = @("1:str")
    "RegCreateKeyA" = @("1:str"); "RegCreateKeyW" = @("1:str"); "RegCreateKey" = @("1:str")
    "_RegOpenKey" = @("1:str"); "_RegCreateKey" = @("1:str"); "VMM_RegOpenKey" = @("1:str"); "VMM_RegCreateKey" = @("1:str")
}

function Get-WholeArgument {
    # When $B[$From..$To-1], with any casts and parentheses around it, is
    # one whole argument of a call by name: @{ Name; Index }; else $null.
    param([object[]]$B, [int]$From, [int]$To)
    while ($true) {
        if ($From -ge 3 -and $B[$From - 1].T -eq ")") {
            # A cast, ( TYPE ) or ( TYPE * ), just before.
            $k = $From - 2
            $cast = $true
            while ($k -ge 0 -and $B[$k].T -ne "(") { if (-not ($B[$k].K -eq "id" -or $B[$k].T -eq "*")) { $cast = $false; break }; $k-- }
            if ($cast -and $k -ge 1 -and $k -lt $From - 2 -and -not ($B[$k - 1].K -eq "id" -or $B[$k - 1].T -eq ")" -or $B[$k - 1].T -eq "]")) { $From = $k; continue }
        }
        if ($From -ge 2 -and $To -lt $B.Count -and $B[$From - 1].T -eq "(" -and $B[$To].T -eq ")" -and -not ($B[$From - 2].K -eq "id" -or $B[$From - 2].T -eq ")" -or $B[$From - 2].T -eq "]")) { $From--; $To++; continue }
        break
    }
    $c = Get-EnclosingCall $B $From $To
    if ($null -eq $c) { return $null }
    return @{ Name = $c.Name; Index = $c.Index }
}

function Get-RunUses {
    # For each macro whose whole body is one literal run of $Runs, and that
    # has one definition: every place its name is used, in code and in
    # macro bodies (@{ B; I }). A macro used nowhere has an empty list.
    param($Runs, [object[]]$Parsed)
    $uses = New-CMap
    foreach ($r in $Runs) {
        if ($null -eq $r.Macro) { continue }
        $body = Remove-Wrapping $r.Macro.Body
        if ($body.Count -ne $r.Lit.End - $r.Lit.Start + 1 -or $body.Count -eq 0 -or -not [object]::ReferenceEquals($body[0], $r.B[$r.Lit.Start])) { continue }
        if (@($script:macros[$r.Macro.Name]).Count -ne 1) { continue }
        $uses[$r.Macro.Name] = New-Object System.Collections.Generic.List[object]
    }
    if ($uses.Count -eq 0) { return $uses }
    foreach ($p in $Parsed) {
        $lists = New-Object System.Collections.Generic.List[object]
        $lists.Add($p.Code)
        foreach ($d in $p.Directives) { if ($null -ne $d.Name) { $lists.Add(@($d.Body)) } }
        foreach ($B in $lists) {
            for ($i = 0; $i -lt $B.Count; $i++) {
                if ($B[$i].K -eq "id" -and $uses.ContainsKey($B[$i].T)) { $uses[$B[$i].T].Add(@{ B = $B; I = $i }) }
            }
        }
    }
    return $uses
}

function Test-RunUses {
    # Whether every use of a literal run passes $Accept (B, From, To): the
    # run itself where it is in code; where it is a macro's whole body, each
    # use of that macro's name, and there is one at least. A run that is part
    # of a macro's body, or of a macro defined more than once, does not.
    param($Run, $Uses, [scriptblock]$Accept)
    if ($null -eq $Run.Macro) { return [bool](& $Accept $Run.B $Run.Lit.Start ($Run.Lit.End + 1)) }
    if (-not $Uses.ContainsKey($Run.Macro.Name)) { return $false }
    $list = $Uses[$Run.Macro.Name]
    if ($list.Count -eq 0) { return $false }
    foreach ($u in $list) { if (-not (& $Accept $u.B $u.I ($u.I + 1))) { return $false } }
    return $true
}

function Read-CSources {
    # Reads every C file of $Sources (@{ Rel; Text }) and returns @{ Reads;
    # Writes; Errors; FlowReads; Spellings; MarkerDefined }: Reads and
    # Writes lists of @{ Name; File; Line }, Errors a list of strings;
    # FlowReads the names the name flow finds at a registry read, each with
    # Qemu (Invoke-NameFlow); Spellings each literal run spelling a test-build
    # name, with Qemu (held to the qemu flavour, Test-RunUses); MarkerDefined
    # whether a #define of the qemu flavour's macro is read anywhere. The
    # macros and tables of every file are known to every other, since a
    # header's macro is used where it is included. $MacroSources (@{ Rel;
    # Text }) are read for their #define lines alone: rdc-usb-core's headers,
    # whose macros src\wdm's names may be spelt with, while their code and
    # literals are the core's and not this driver's reads.
    param([object[]]$Sources, [object[]]$MacroSources = @())
    $script:macros = New-CMap
    $script:macroCache = New-CMap
    $script:tables = New-CMap
    $script:notTables = New-CMap
    $script:structs = New-CMap
    $script:structTables = New-CMap
    $script:structTableType = New-CMap
    $script:constTables = New-CMap
    $script:allCode = @()
    $script:codeIndex = $null
    $script:returnFns = New-CMap
    $script:countedSafe = $null
    foreach ($s in $MacroSources) {
        foreach ($d in (Split-CDirectives (Get-CTokens $s.Text)).Directives) {
            if ($null -eq $d.Name) { continue }
            if (-not $script:macros.ContainsKey($d.Name)) { $script:macros[$d.Name] = @() }
            $script:macros[$d.Name] += $d
        }
    }
    $parsed = @()
    foreach ($s in $Sources) {
        $p = Split-CDirectives (Get-CTokens $s.Text)
        foreach ($d in $p.Directives) {
            if ($null -eq $d.Name) { continue }
            if (-not $script:macros.ContainsKey($d.Name)) { $script:macros[$d.Name] = @() }
            $script:macros[$d.Name] += $d
        }
        $parsed += @{ Rel = $s.Rel; Code = $p.Code; Directives = $p.Directives }
    }
    foreach ($p in $parsed) { $script:allCode += ,$p.Code }
    $script:codeIndex = $null
    foreach ($p in $parsed) { Get-StructMembers $p.Code }
    foreach ($p in $parsed) { Get-LiteralTables $p.Code $p.Rel }
    foreach ($p in $parsed) {
        Test-TableUses $p.Code $p.Rel
        foreach ($d in $p.Directives) { if ($null -ne $d.Name) { Test-TableUses $d.Body $p.Rel } }
    }

    $units = @()
    foreach ($p in $parsed) { $units += Get-CUnits $p.Code $p.Directives $p.Rel }
    # A function whose whole body is { return EXPR; }, defined once and no
    # macro's name: a call of it stands for EXPR, read in the function.
    $defs = New-CMap
    foreach ($u in $units) { if (-not $u.IsFile) { $defs[$u.Name] = 1 + $(if ($defs.ContainsKey($u.Name)) { $defs[$u.Name] } else { 0 }) } }
    foreach ($u in $units) {
        if ($u.IsFile -or -not $u.ContainsKey("Decl")) { continue }    # a macro's has none
        $b = @($u.Body)
        $one = $b.Count -ge 5 -and $b[0].T -eq "{" -and $b[1].T -ceq "return" -and $b[$b.Count - 2].T -eq ";" -and $b[$b.Count - 1].T -eq "}"
        for ($k = 2; $one -and $k -lt $b.Count - 2; $k++) { if ($b[$k].T -eq ";" -or $b[$k].T -eq "{" -or $b[$k].A) { $one = $false } }
        if (-not $one) { continue }
        $script:returnFns[$u.Name] = $(if ($defs[$u.Name] -eq 1 -and -not $script:macros.ContainsKey($u.Name)) { $u } else { $null })
    }
    $siteList = New-Object System.Collections.Generic.List[object]
    foreach ($u in $units) { $g = Get-CallSites $u; if ($g.Count -gt 0) { $siteList.AddRange([object[]]$g) } }
    $sites = $siteList.ToArray()

    # Twice: first to learn every function that takes a value name, with
    # every call let through; then with a counted string's address held to
    # those calls, which use the name it holds without changing it. The key
    # paths are followed the same way, to know a key's name (below).
    $r1 = Invoke-NameFlow $units $sites $primitiveReaders -Tables
    $w1 = Invoke-NameFlow $units $sites $primitiveWriters
    $k1 = Invoke-NameFlow $units $sites $keyPathTakers
    $safe = New-CMap
    foreach ($k in $r1.Readers.Keys) { $safe[$k] = $true }
    foreach ($k in $w1.Readers.Keys) { $safe[$k] = $true }
    foreach ($k in $countedPassive) { $safe[$k] = $true }
    $script:countedSafe = $safe
    $rf = Invoke-NameFlow $units $sites $primitiveReaders -Tables
    $wf = Invoke-NameFlow $units $sites $primitiveWriters
    $keySafe = New-CMap
    foreach ($k in $safe.Keys) { $keySafe[$k] = $true }
    foreach ($k in $k1.Readers.Keys) { $keySafe[$k] = $true }
    $script:countedSafe = $keySafe
    $kf = Invoke-NameFlow $units $sites $keyPathTakers
    $script:countedSafe = $null
    $readers = $rf.Readers
    $writes = @($wf.Names | Where-Object { (Get-NameClass $_.Name) -eq "name" })

    # Every literal run, with where it is: in code, or in a macro's body.
    $runs = New-Object System.Collections.Generic.List[object]
    foreach ($p in $parsed) {
        foreach ($lit in (Get-LiteralStrings $p.Code)) { $runs.Add(@{ Lit = $lit; B = $p.Code; Macro = $null; File = $p.Rel }) }
        foreach ($d in $p.Directives) {
            if ($null -eq $d.Name) { continue }
            foreach ($lit in (Get-LiteralStrings $d.Body)) { $runs.Add(@{ Lit = $lit; B = $d.Body; Macro = $d; File = $p.Rel }) }
        }
    }
    $uses = Get-RunUses $runs $parsed
    # A run every use of which hands it whole to a function that takes a
    # key's path at that argument, and never a value's name, is a key's
    # name: Services\RdcUsb's own, or a key the driver makes. It is not a
    # value read, so neither read nor refused as one. A value name that
    # reaches a registry value function is never one.
    $valueTakers = New-CMap
    foreach ($m in @($rf.Readers, $wf.Readers)) { foreach ($k in $m.Keys) { if (-not $valueTakers.ContainsKey($k)) { $valueTakers[$k] = @() }; $valueTakers[$k] += @($m[$k]) } }
    $flowNames = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($n in @($rf.Names) + @($wf.Names)) { [void]$flowNames.Add($n.Name) }
    $keyUse = {
        param($B, [int]$From, [int]$To)
        $c = Get-WholeArgument $B $From $To
        if ($null -eq $c -or -not $kf.Readers.ContainsKey($c.Name) -or -not ($kf.Readers[$c.Name] -ccontains "$($c.Index):str")) { return $false }
        if ($valueTakers.ContainsKey($c.Name) -and @(@($valueTakers[$c.Name]) | Where-Object { $_.Split(":")[0] -eq [string]$c.Index }).Count -gt 0) { return $false }
        return $true
    }
    # A spelling of a test-build value is held to the qemu flavour when it
    # is in code compiled there alone, or is handed whole to a reader of the
    # driver's own every way on from which, at that argument, passes through
    # such code (Invoke-NameFlow's Always holds the others).
    $qemuUse = {
        param($B, [int]$From, [int]$To)
        if ($B[$From].Q) { return $true }
        $c = Get-WholeArgument $B $From $To
        if ($null -eq $c -or -not $rf.Readers.ContainsKey($c.Name)) { return $false }
        $specs = @(@($rf.Readers[$c.Name]) | Where-Object { $_.Split(":")[0] -eq [string]$c.Index })
        return ($specs.Count -gt 0 -and @($specs | Where-Object { $rf.Always.ContainsKey("$($c.Name)|$_") }).Count -eq 0)
    }

    $reads = New-Object System.Collections.Generic.List[object]
    $errors = New-Object System.Collections.Generic.List[string]
    $spellings = New-Object System.Collections.Generic.List[object]
    $note = {
        param([string]$Value, [string]$File, [int]$Line)
        switch (Get-NameClass $Value) {
            "name" { $reads.Add(@{ Name = $Value; File = $File; Line = $Line }) }
            "case" { $errors.Add("${File} line ${Line}: `"$Value`" differs from the prefix $prefix only in case. Spell a setting name $prefix...; a name the registry matches without case is still one name.") }
            "bare" { $errors.Add("${File} line ${Line}: the bare prefix `"$Value`" as a literal. A setting name built at run time cannot be checked; write each name out whole.") }
            "fragment" { $errors.Add("${File} line ${Line}: `"$Value`", a fragment of the prefix $prefix. A setting name split across macros or built at run time cannot be checked; write each name out whole.") }
        }
    }
    foreach ($r in $runs) {
        $classes = @($r.Lit.Values | ForEach-Object { Get-NameClass $_ })
        if (@($classes | Where-Object { $_ -ne "none" }).Count -eq 0) { continue }
        $asValue = @($r.Lit.Values | Where-Object { $flowNames.Contains($_) }).Count -gt 0
        if (-not $asValue -and (Test-RunUses $r $uses $keyUse)) { continue }
        foreach ($v in $r.Lit.Values) {
            & $note $v $r.File $r.Lit.Line
            if ((Get-NameClass $v) -eq "name" -and $v -imatch $qemuName) {
                $spellings.Add(@{ Name = $v; File = $r.File; Line = $r.Lit.Line; Qemu = (Test-RunUses $r $uses $qemuUse) })
            }
        }
    }
    foreach ($n in $rf.Names) { & $note $n.Name $n.File $n.Line }
    # A name without the prefix read by the same read as a setting (one
    # call or one table: the names found at one file and line) is a setting
    # named outside the rule (AGENTS.md: RdcUsb and the rest), which would
    # be read, written by nothing here and documented nowhere. A read that
    # names no setting at all is left alone: the values of Windows' own a
    # driver reads (the WDM driver's setup state, SystemStartOptions) are
    # not settings of this project.
    $bySite = @{}
    foreach ($n in $rf.Names) {
        $k = "$($n.File)|$($n.Line)"
        if (-not $bySite.ContainsKey($k)) { $bySite[$k] = @() }
        $bySite[$k] += $n
    }
    foreach ($k in $bySite.Keys) {
        $site = @($bySite[$k])
        if (@($site | Where-Object { (Get-NameClass $_.Name) -eq "name" }).Count -eq 0) { continue }
        foreach ($n in @($site | Where-Object { (Get-NameClass $_.Name) -eq "none" } | Sort-Object { $_.Name } -Unique)) {
            $errors.Add("$($n.File) line $($n.Line): the registry value `"$($n.Name)`" is read under a name without the prefix $prefix, by the same read as settings named with it. A setting is named $prefix and the rest (AGENTS.md).")
        }
    }
    foreach ($e in $rf.Errors) { $errors.Add($e) }

    # A reader named other than in a call (its address taken, or passed on)
    # would be called where the check cannot see the name it is given.
    foreach ($u in $units) {
        $b = $u.Body
        for ($i = 0; $i -lt $b.Count; $i++) {
            if ($b[$i].K -ne "id" -or -not $readers.ContainsKey($b[$i].T)) { continue }
            if ($i + 1 -lt $b.Count -and $b[$i + 1].T -eq "(") { continue }
            if ($i -gt 0 -and ($b[$i - 1].T -eq "." -or $b[$i - 1].T -eq "->")) { continue }
            if ($i + 1 -lt $b.Count -and $b[$i + 1].T -eq "##") { continue }
            $in = if ($u.IsFile) { "" } else { " (in $($u.Name))" }
            $errors.Add("$($u.File) line $($b[$i].L)${in}: $($b[$i].T), which takes a registry value name, is named other than in a call, so the names it is given cannot be followed.")
        }
    }
    # A token paste in a macro makes a name no token spells. Where the pasted
    # name can be a reader's (its fixed parts spell one, a macro parameter
    # standing for anything), the call it makes cannot be followed, so it is
    # refused: a reader's name is spelt out whole. A paste that can make no
    # reader's name (xHCI98's L ## s and assert_##name) is let through.
    $readerNames = @($readers.Keys)
    foreach ($p in $parsed) {
        foreach ($d in $p.Directives) {
            if ($null -eq $d.Name) { continue }
            $b = @($d.Body)
            $params = if ($null -eq $d.Params) { @() } else { @($d.Params) }
            for ($j = 0; $j -lt $b.Count; $j++) {
                if (-not ($j + 2 -lt $b.Count -and $b[$j + 1].T -eq "##")) { continue }
                $parts = @()
                $k = $j
                while ($true) {
                    $parts += $b[$k]
                    if ($k + 2 -lt $b.Count -and $b[$k + 1].T -eq "##") { $k += 2 } else { break }
                }
                $pattern = '^' + ((@($parts | ForEach-Object {
                    if ($_.K -eq "id" -and -not ($params -ccontains $_.T -or $_.T -ceq "__VA_ARGS__")) { [regex]::Escape($_.T) }
                    elseif ($_.K -eq "num") { [regex]::Escape($_.T) }
                    else { '.*' }
                })) -join '') + '$'
                $hit = @($readerNames | Where-Object { [regex]::IsMatch($_, $pattern) })
                if ($hit.Count -gt 0) {
                    $pasted = (@($parts | ForEach-Object { $_.T }) -join " ## ")
                    $errors.Add("$($p.Rel) line $($parts[0].L): the token paste '$pasted' in the macro $($d.Name) can make the name $($hit[0]), which takes a registry value name, and a call reached through a paste cannot be followed. Spell the call out.")
                }
                $j = $k
            }
        }
    }
    return @{ Reads = $reads.ToArray(); Writes = $writes; Errors = $errors.ToArray(); FlowReads = @($rf.Names | Where-Object { (Get-NameClass $_.Name) -eq "name" }); Spellings = $spellings.ToArray(); MarkerDefined = (@($qemuMarkers | Where-Object { $script:macros.ContainsKey($_) }).Count -gt 0) }
}

# ---- assembler source ---------------------------------------------------------------

$asmRegistryServices = '(?i)(?<![A-Za-z0-9_])(_?RegQueryValueEx|_?RegQueryValue|_?RegEnumValue|_?CM_Read_Registry_Value|Get_Profile_[A-Za-z_]+)(?![A-Za-z0-9_])'

function Read-AsmSource {
    # Data strings (db, dw and the like), their parts joined as the assembler
    # joins them, numeric bytes included, split at a zero byte; and any
    # registry read service named, which is refused because the name it is
    # handed is a register's value the check cannot follow.
    param([string]$Text, [string]$File)
    $reads = @(); $errors = @()
    $lines = $Text -split "\r?\n"
    for ($j = 0; $j -lt $lines.Count; $j++) {
        $l = $lines[$j]
        $q = [char]0; $cut = $l.Length
        for ($k = 0; $k -lt $l.Length; $k++) {
            $ch = $l[$k]
            if ($q -ne [char]0) { if ($ch -eq $q) { $q = [char]0 } }
            elseif ($ch -eq '"' -or $ch -eq "'" -or $ch -eq '`') { $q = $ch }
            elseif ($ch -eq ';') { $cut = $k; break }
        }
        $l = $l.Substring(0, $cut)
        if ($l -match $asmRegistryServices) { $errors += "${File} line $($j + 1): $($Matches[1]) reads a registry value or setting whose name the check cannot follow in assembler. Read settings in C, where the check reads the name." }
        if ($l -notmatch '(?i)(?<![A-Za-z0-9_])d[bwd](?![A-Za-z0-9_])(.*)$') { continue }
        $sb = New-Object System.Text.StringBuilder
        $pieces = @()
        foreach ($m in [regex]::Matches($Matches[1], "`"([^`"]*)`"|'([^']*)'|``([^``]*)``|(0x[0-9A-Fa-f]+|[0-9][0-9A-Fa-f]*[hH]|[0-9]+)")) {
            if ($m.Groups[1].Success -or $m.Groups[2].Success -or $m.Groups[3].Success) {
                $s = if ($m.Groups[1].Success) { $m.Groups[1].Value } elseif ($m.Groups[2].Success) { $m.Groups[2].Value } else { $m.Groups[3].Value }
                [void]$sb.Append($s)
            } else {
                $n = $m.Groups[4].Value
                $v = if ($n -match '^0x') { [Convert]::ToInt64($n.Substring(2), 16) } elseif ($n -match '[hH]$') { [Convert]::ToInt64($n.Substring(0, $n.Length - 1), 16) } else { [long]$n }
                if ($v -eq 0) { $pieces += $sb.ToString(); [void]$sb.Clear() } elseif ($v -lt 0x80) { [void]$sb.Append([char]$v) }
            }
        }
        $pieces += $sb.ToString()
        foreach ($p in $pieces) {
            $cls = Get-NameClass $p
            if ($cls -eq "name") { $reads += @{ Name = $p; File = $File; Line = $j + 1 } }
            elseif ($cls -ne "none") { $errors += "${File} line $($j + 1): `"$p`" is a setting name in a form the check refuses ($cls). Write each name out whole, with the prefix $prefix." }
        }
    }
    return @{ Reads = $reads; Errors = $errors }
}

# ---- installation files: the names written -----------------------------------

function Split-InfFields {
    # Commas inside a quoted field do not split it.
    param([string]$Line)
    $fields = @()
    $cur = New-Object System.Text.StringBuilder
    $q = $false
    foreach ($ch in $Line.ToCharArray()) {
        if ($ch -eq '"') { $q = -not $q; [void]$cur.Append($ch) }
        elseif ($ch -eq ',' -and -not $q) { $fields += $cur.ToString().Trim(); [void]$cur.Clear() }
        else { [void]$cur.Append($ch) }
    }
    $fields += $cur.ToString().Trim()
    return ,$fields
}

function Remove-InfComment {
    # Adapted from xHCI98's scripts\inf-gate\check-inf.ps1: a ';' inside a
    # quoted string does not start a comment.
    param([string]$Line)
    $inQuote = $false
    for ($i = 0; $i -lt $Line.Length; $i++) {
        $c = $Line[$i]
        if ($c -eq '"') { $inQuote = -not $inQuote }
        elseif ($c -eq ';' -and -not $inQuote) { return $Line.Substring(0, $i) }
    }
    return $Line
}

function Get-InfWrites {
    # Returns @{ Paths; Errors }. Each path describes installation on one
    # target: Target (9x, x86 or amd64), Label, Names (the
    # value names its AddReg rows write under a key the driver reads its
    # settings from), MonitorNames (writes to the print monitor's key on 9x)
    # and Elsewhere (writes outside the driver's keys, for diagnostics).
    # Errors describe unreadable flags or an unrecognized Signature.
    param([string]$Text, [switch]$MsbvSettings, [switch]$NtNetSettings, [switch]$Nt31NetSettings)
    $sections = @{}
    $display = @{}
    $current = $null
    $pending = ""
    foreach ($raw in ($Text -split "\r?\n")) {
        $line = (Remove-InfComment $raw).Trim()
        # A trailing backslash continues the line, as setup reads it.
        if ($line.EndsWith("\")) { $pending += $line.Substring(0, $line.Length - 1); continue }
        $line = ($pending + $line).Trim()
        $pending = ""
        if ($line -eq "") { continue }
        if ($line -match '^\[(.+)\]$') {
            $current = $Matches[1].Trim().ToLowerInvariant()
            if (-not $sections.ContainsKey($current)) { $sections[$current] = @(); $display[$current] = $Matches[1].Trim() }
            continue
        }
        if ($null -ne $current) { $sections[$current] += $line }
    }

    if ($NtNetSettings -or $Nt31NetSettings) {
        # The two OEMSETUP scripts pass a named DWORD value list to
        # UTILITY.INF with the adapter's Parameters key in InstallOption.
        $constantSection = if ($Nt31NetSettings) { "constants" } else { "fileconstants" }
        $listName = if ($Nt31NetSettings) { "CardParameterValues" } else { "WaitValueList" }
        $constants = @($sections[$constantSection])
        $install = @($sections["installoption"])
        $names = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
        $callPattern = '^Shell\s+\$\(UtilityInf\),\s*AddValueList,\s*\$\(CardParameters\),\s*\$\(' + $listName + '\)$'
        $calls = @($install | Where-Object { $_ -match $callPattern })

        # NT 3.1 continues its list with ",+" between rows.
        $joined = ($constants -join [char]10) -replace ',\+\n', ','
        $lists = @($joined -split '\n' | Where-Object { $_ -match "^$listName\s*=" })
        if ($calls.Count -eq 1 -and $lists.Count -eq 1 -and
            $install -match ('^read-syms\s+' + $constantSection + '$') -and
            $constants -match '^UtilityInf\s*=\s*"UTILITY\.INF"$' -and
            $constants -match '^NoTitle\s*=\s*0$' -and
            $lists[0] -match ('^' + $listName + '\s*=\s*\{\s*\{(.*)\}\s*\}$')) {
            foreach ($row in ($Matches[1] -split '\}\s*,\s*\{')) {
                if ($row -match '^\s*([A-Za-z0-9_]+)\s*,\s*\$\(NoTitle\)\s*,\s*\$\(!REG_VT_DWORD\)\s*,\s*\$\(([A-Za-z0-9_]+)\)\s*$') {
                    $name = $Matches[1]
                    $valuePattern = '^' + $Matches[2] + '\s*=\s*'
                    $values = @($constants | Where-Object { $_ -match $valuePattern })
                    if ($values.Count -eq 1 -and $values[0] -match ($valuePattern + '\d+$')) {
                        [void]$names.Add($name)
                    }
                }
            }
        }
        return @{ Paths = @(@{ Target = "x86"; Os = $null; Label = "[InstallOption] on x86"; Names = $names; MonitorNames = @(); Elsewhere = @{} }); Errors = @() }
    }

    $strings = @{}
    if ($sections.ContainsKey("strings")) {
        foreach ($l in $sections["strings"]) {
            if ($l -match '^([^=]+?)\s*=\s*(.*)$') { $strings[$Matches[1].Trim().ToLowerInvariant()] = $Matches[2].Trim().Trim('"') }
        }
    }
    $expand = {
        param([string]$s)
        return [regex]::Replace($s, '%([^%]*)%', {
            param($m)
            $k = $m.Groups[1].Value.ToLowerInvariant()
            if ($k -eq "") { return "%" }
            if ($strings.ContainsKey($k)) { return $strings[$k] }
            return $m.Value
        })
    }
    $field = { param([string]$s) return (& $expand $s).Trim().Trim('"').Trim() }
    # Fields split before they are expanded, since a string may hold a comma.
    $fieldsOf = {
        param([string]$s)
        $out = @()
        foreach ($x in (Split-InfFields $s)) { $out += (& $field $x) }
        return ,$out
    }
    # Directive values in a section: "Directive = a, b" gives the fields.
    $directive = {
        param([string]$Sec, [string]$Name)
        $out = @()
        if (-not $sections.ContainsKey($Sec)) { return ,$out }
        foreach ($l in $sections[$Sec]) {
            if ($l -match ('^(?i)' + [regex]::Escape($Name) + '\s*=\s*(.*)$')) { $out += ,(& $fieldsOf $Matches[1]) }
        }
        return ,$out
    }
    $show = { param([string]$Sec) if ($display.ContainsKey($Sec)) { return $display[$Sec] } return $Sec }

    $errors = @()
    $sig = ""
    if ($sections.ContainsKey("version")) {
        foreach ($l in $sections["version"]) { if ($l -match '^(?i)signature\s*=\s*(.*)$') { $sig = (& $field $Matches[1]).ToLowerInvariant() } }
    }
    # $Chicago$ (and $Windows 95$) is read by Windows 9x and by NT alike;
    # $Windows NT$ by NT alone.
    $is9x = @('$chicago$', '$windows 95$') -contains $sig
    $isNT = $is9x -or $sig -eq '$windows nt$'
    if ($MsbvSettings -and (-not $is9x -or -not $sections.ContainsKey("msbv.settings"))) {
        return @{ Paths = @(); Errors = @('expected a 9x Signature and [Msbv.Settings]') }
    }
    # Any other (an NT 3.x or 4.0 oemsetup.inf has none) installs nothing
    # through the sections read here, so it writes nothing.
    if (-not $isNT) { return @{ Paths = @(); Errors = @() } }

    # The install section Setup takes for a name on a target: Windows 9x
    # reads no decoration; NT takes .NTx86 (or .NTamd64), then .NT, then the
    # undecorated name, the first that exists.
    $pick = {
        param([string]$Name, [string]$Target)
        $n = $Name.ToLowerInvariant()
        $cands = switch ($Target) { "9x" { @($n) } "x86" { @("$n.ntx86", "$n.nt", $n) } default { @("$n.ntamd64", "$n.nt", $n) } }
        foreach ($c in $cands) { if ($sections.ContainsKey($c)) { return $c } }
        return $null
    }
    $starts = New-Object System.Collections.Generic.List[object]
    $addModels = {
        param([string]$Target, [string]$Models, $Os = $null)
        if (-not $sections.ContainsKey($Models)) { return }
        # A models section that names no device installs nothing: the
        # Windows that take it have no way of installing from this INF
        # (rdcuehci.inf's empty NTx86.6.0 section keeps 32-bit Vista and
        # later from matching; design record 0015, section 6.2).
        if (@($sections[$Models]).Count -eq 0) { return }
        $installs = @()
        foreach ($ml in $sections[$Models]) {
            if ($ml -match '^[^=]*=\s*(.*)$') {
                $mf = & $fieldsOf $Matches[1]
                if ($mf.Count -gt 0 -and $mf[0] -ne "") { $s = & $pick $mf[0] $Target; if ($null -ne $s) { $installs += $s } }
            }
        }
        $on = if ($null -eq $Os) { $Target } else { "$Target, $Os" }
        $starts.Add(@{ Target = $Target; Os = $Os; Label = "[$(& $show $Models)] on $on"; Installs = $installs; Kind = "device" })
    }
    # The models section each Windows reads, per manufacturer entry.
    # Windows 9x reads the undecorated one. Windows 2000 reads no decoration
    # (Windows 2000 DDK, "INF Manufacturer Section"), so on x86 it takes the
    # undecorated one. XP and later take the decoration for NT or NTx86 of
    # the highest OS version not above their own (one with no version for
    # any), or the undecorated one where none matches. NT amd64 (XP x64, NT
    # 5.2, and later) takes the matching NTamd64 decoration the same way, and
    # never the undecorated section. Each OS version at which the choice can
    # change is a way of its own, its Os: Windows 2000, NT 5.1 (5.2 on
    # amd64), and each later version a decoration names.
    # The BOOT converter writes these values itself. Read the named section
    # as a 9x settings path even though Setup never processes this INF.
    if ($MsbvSettings) {
        $starts.Add(@{ Target = "9x"; Label = "[Msbv.Settings] on 9x"; Installs = @("msbv.settings"); Kind = "msbv" })
    } elseif ($sections.ContainsKey("manufacturer")) {
        foreach ($l in $sections["manufacturer"]) {
            $value = if ($l -match '^[^=]*=\s*(.*)$') { $Matches[1] } else { $l }
            $f = & $fieldsOf $value
            if ($f.Count -eq 0 -or $f[0] -eq "") { continue }
            $base = $f[0].ToLowerInvariant()
            if ($is9x) { & $addModels "9x" $base }
            $decor = @{ "x86" = @(); "amd64" = @() }
            for ($k = 1; $k -lt $f.Count; $k++) {
                $d = $f[$k].ToLowerInvariant()
                $arch = $null
                if ($d -match '^nt(x86)?(\.[0-9.]+)?$') { $arch = "x86" }
                elseif ($d -match '^ntamd64(\.[0-9.]+)?$') { $arch = "amd64" }
                if ($null -eq $arch) { continue }
                $ver = 0
                if ($d -match '^nt(?:x86|amd64)?\.([0-9]+)(?:\.([0-9]+))?') { $ver = [int]$Matches[1] * 100; if ($Matches.Count -gt 2 -and $Matches[2]) { $ver += [int]$Matches[2] } }
                $decor[$arch] += @{ Name = "$base.$d"; Ver = $ver }
            }
            & $addModels "x86" $base "Windows 2000"
            foreach ($arch in @("x86", "amd64")) {
                $floor = if ($arch -eq "x86") { 501 } else { 502 }
                $vers = @(@($floor) + @($decor[$arch] | ForEach-Object { $_.Ver } | Where-Object { $_ -gt $floor }) | Sort-Object -Unique)
                foreach ($v in $vers) {
                    $best = @($decor[$arch] | Where-Object { $_.Ver -le $v } | Sort-Object { $_.Ver } -Descending)
                    $os = "NT {0}.{1} and later" -f [Math]::Floor($v / 100), ($v % 100)
                    if ($best.Count -gt 0) { & $addModels $arch $best[0].Name $os }
                    elseif ($arch -eq "x86") { & $addModels "x86" $base $os }
                }
            }
        }
    }
    # An INF that installs no device installs through [DefaultInstall], in
    # its form for each target.
    if ($starts.Count -eq 0) {
        $forms = @{ "9x" = @("defaultinstall"); "x86" = @("defaultinstall.ntx86", "defaultinstall.nt", "defaultinstall"); "amd64" = @("defaultinstall.ntamd64") }
        foreach ($tg in @("9x", "x86", "amd64")) {
            if ($tg -eq "9x" -and -not $is9x) { continue }
            foreach ($c in $forms[$tg]) {
                if ($sections.ContainsKey($c)) { $starts.Add(@{ Target = $tg; Label = "[$(& $show $c)] on $tg"; Installs = @($c); Kind = "default" }); break }
            }
        }
    }

    # The keys a driver reads its settings from (scripts\README.md, "The
    # settings check"): what HKR is depends on the section that names the
    # AddReg.
    $keyOf = {
        param([string]$RootKey, [string]$Sub, [string]$Ctx)
        $r = $RootKey.ToUpperInvariant()
        $s = $Sub.Trim().Trim('\')
        if ($r -eq "HKR" -and $s -eq "") {
            if ($Ctx -eq "device" -or $Ctx -eq "coinst") { return "driver" }
            if ($Ctx -eq "hw") { return "hardware" }
        }
        if ($r -eq "HKR" -and $Ctx -eq "service" -and $s -ieq "Parameters") { return "service" }
        if ($r -eq "HKLM" -and $s -ieq $machineKey) { return "machine" }
        if ($Ctx -eq "msbv" -and $r -eq "HKLM" -and $s -ieq 'System\CurrentControlSet\Services\VxD\RDCUMSBV') { return "vxd" }
        return $null
    }

    $paths = @()
    $flagErrors = @{}
    foreach ($st in $starts) {
        $queue = New-Object System.Collections.Generic.Queue[object]
        foreach ($s in $st.Installs) {
            $queue.Enqueue(@($s, $st.Kind))
            $queue.Enqueue(@("$s.hw", "hw"))
            $queue.Enqueue(@("$s.coinstallers", "coinst"))
            $queue.Enqueue(@("$s.services", "services"))
            $queue.Enqueue(@("$s.interfaces", "interfaces"))
        }
        $seen = @{}
        $regs = @()
        while ($queue.Count -gt 0) {
            $item = $queue.Dequeue()
            $sec = $item[0].ToLowerInvariant(); $ctx = $item[1]
            if ($seen.ContainsKey("$sec|$ctx") -or -not $sections.ContainsKey($sec)) { continue }
            $seen["$sec|$ctx"] = $true
            foreach ($f in (& $directive $sec "Needs")) { foreach ($n in $f) { if ($n -ne "") { $queue.Enqueue(@($n, $ctx)) } } }
            if ($ctx -eq "services") {
                foreach ($f in (& $directive $sec "AddService")) {
                    if ($f.Count -gt 2 -and $f[2] -ne "") { $queue.Enqueue(@($f[2], "service")) }
                    if ($f.Count -gt 3 -and $f[3] -ne "") { $queue.Enqueue(@($f[3], "eventlog")) }
                }
            } elseif ($ctx -eq "interfaces") {
                foreach ($f in (& $directive $sec "AddInterface")) { if ($f.Count -gt 2 -and $f[2] -ne "") { $queue.Enqueue(@($f[2], "interface")) } }
            } else {
                foreach ($f in (& $directive $sec "AddReg")) { foreach ($n in $f) { if ($n -ne "") { $regs += ,@($n.ToLowerInvariant(), $ctx) } } }
            }
        }
        $names = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
        $monitorNames = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
        $elsewhere = @{}
        foreach ($rg in $regs) {
            $sec = $rg[0]; $ctx = $rg[1]
            if (-not $sections.ContainsKey($sec)) { continue }
            foreach ($l in $sections[$sec]) {
                $f = & $fieldsOf $l
                if ($f.Count -lt 3) { continue }
                $flagText = if ($f.Count -ge 4) { $f[3] } else { "" }
                if ($flagText -eq "") { $flags = 0 }
                elseif ($flagText -match '^0[xX]([0-9A-Fa-f]{1,8})$') { $flags = [Convert]::ToInt64($Matches[1], 16) }
                elseif ($flagText -match '^[0-9]+$') { $flags = [long]$flagText }
                else { $flagErrors["[$(& $show $sec)] row '$l': flags '$flagText' are not a number the check can read"] = $true; continue }
                # Delete (FLG_ADDREG_DELVAL, 0x4) and key-only (FLG_ADDREG_KEYONLY,
                # 0x10; FLG_ADDREG_KEYONLY_COMMON, 0x2000) rows write no value; an
                # overwrite-only row (0x20) creates none that is not there.
                if (($flags -band 0x2034) -ne 0) { continue }
                if ($f[2] -eq "") { continue }
                $key = & $keyOf $f[0] $f[1] $ctx
                if ($null -ne $key) { [void]$names.Add($f[2]) }
                elseif (-not $elsewhere.ContainsKey($f[2].ToLowerInvariant())) { $elsewhere[$f[2].ToLowerInvariant()] = "$($f[0])\$($f[1]) from [$(& $show $sec)]" }
                # The spooler loads this Windows 95 monitor in user mode.
                # Count its settings separately from the kernel driver's.
                if ($st.Target -eq "9x" -and $f[0] -ieq "HKLM" -and $f[1].Trim('\') -ieq $printerMonitorKey) {
                    [void]$monitorNames.Add($f[2])
                }
            }
        }
        $paths += @{ Target = $st.Target; Os = $(if ($st.ContainsKey("Os")) { $st.Os } else { $null }); Label = $st.Label; Names = $names; MonitorNames = $monitorNames; Elsewhere = $elsewhere }
    }
    $errors += @($flagErrors.Keys | Sort-Object)
    return @{ Paths = $paths; Errors = $errors }
}

function Get-RegWrites {
    # The value names a .reg file writes under the key for every controller,
    # or under the Parameters key of a service of $Services (the driver's
    # own services, Get-FolderServices: where an NT driver's parameters
    # live), and those it writes elsewhere (with the key, for the message).
    # Another service's key does not count.
    param([string]$Text, [string[]]$Services = @())
    $names = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $elsewhere = @{}
    $key = ""
    $deleted = $false
    foreach ($raw in ($Text -split "\r?\n")) {
        $line = $raw.Trim()
        if ($line -match '^\[(-?)(.+)\]$') { $deleted = $Matches[1] -eq "-"; $key = $Matches[2].Trim(); continue }
        if ($deleted) { continue }
        if ($line -match '^"((?:[^"\\]|\\.)*)"\s*=\s*(.*)$') {
            if ($Matches[2].Trim() -eq "-") { continue }
            $name = [regex]::Replace($Matches[1], '\\(.)', '$1')
            $own = @($Services | Where-Object { $key -ieq "HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\$_\Parameters" }).Count -gt 0
            if ($key -ieq "HKEY_LOCAL_MACHINE\$machineKey" -or $own) { [void]$names.Add($name) }
            elseif (-not $elsewhere.ContainsKey($name.ToLowerInvariant())) { $elsewhere[$name.ToLowerInvariant()] = $key }
        }
    }
    return @{ Names = $names; Elsewhere = $elsewhere }
}

# ---- the exemption list -------------------------------------------------------------

$exemptKeys = @("driver", "hardware", "service", "machine")
$allTargets = @("9x", "x86", "amd64")
$nt5Targets = @("x86-nt5", "amd64-nt5")

function Read-Exemptions {
    # Format: scripts\settings\README.md. A malformed row is an error, not a
    # skipped line, as in the import lists: a row misread is an exemption
    # nobody granted.
    param([string[]]$Lines, [string]$File)
    $rows = @()
    $errors = @()
    $byKey = @{}
    $n = 0
    foreach ($raw in $Lines) {
        $n++
        $line = $raw.Trim()
        if ($line -eq "" -or $line.StartsWith("#")) { continue }
        $kind = ($line -split '\s*\|\s*', 2)[0]
        $at = "${File} line ${n}"
        if ($kind -ceq "self-written") {
            $f = @($line -split '\s*\|\s*', 7)
            if ($f.Count -ne 7) { $errors += "${at}: a self-written row is 'self-written | folder | value | key | source file | docs page | reason'"; continue }
            $row = @{ Kind = $kind; Folder = $f[1]; Name = $f[2]; Key = $f[3]; Source = $f[4]; Docs = $f[5]; Reason = $f[6]; Targets = $null; Line = $n }
            if ($exemptKeys -cnotcontains $row.Key) { $errors += "${at}: the key '$($row.Key)' is none of $($exemptKeys -join ', ')"; continue }
            if ($row.Source -cnotmatch '^[A-Za-z0-9_./-]+\.[ch]$' -or -not $row.Source.StartsWith($row.Folder + "/", [StringComparison]::OrdinalIgnoreCase)) { $errors += "${at}: the source file '$($row.Source)' is not a .c or .h file under $($row.Folder)/"; continue }
        } elseif ($kind -ceq "targets") {
            $f = @($line -split '\s*\|\s*', 6)
            if ($f.Count -ne 6) { $errors += "${at}: a targets row is 'targets | folder | value | targets | docs page | reason'"; continue }
            $t = @($f[3] -split '\s*,\s*')
            # A target with -nt5 narrows NT to its 5.x versions (2000, XP,
            # XP x64): the ways of NT 6.0 and later need not write it.
            $base = @($t | ForEach-Object { $_ -creplace '-nt5$', '' })
            $nt5 = @($t | Where-Object { $_ -cmatch '-nt5$' } | ForEach-Object { $_ -creplace '-nt5$', '' })
            $row = @{ Kind = $kind; Folder = $f[1]; Name = $f[2]; Key = $null; Source = $null; Docs = $f[4]; Reason = $f[5]; Targets = $base; Nt5Only = $nt5; Line = $n }
            $badT = @($t | Where-Object { $allTargets -cnotcontains $_ -and $nt5Targets -cnotcontains $_ })
            if ($badT.Count -gt 0 -or $t.Count -eq 0 -or @($base | Sort-Object -Unique).Count -ne $base.Count) { $errors += "${at}: targets are a comma-separated list of $(($allTargets + $nt5Targets) -join ', '), each target once"; continue }
        } elseif ($kind -ceq "test-build") {
            $f = @($line -split '\s*\|\s*', 5)
            if ($f.Count -ne 5) { $errors += "${at}: a test-build row is 'test-build | folder | value | docs page | reason'"; continue }
            $scope = $f[1] -csplit ':', 2
            $buildSubdir = if ($scope.Count -eq 2) { $scope[1] } else { $null }
            if ($null -ne $buildSubdir -and $buildSubdir -cnotmatch '^[A-Za-z0-9_-]+$') { $errors += "$($at): the test-build scope must name one build subfolder"; continue }
            $row = @{ Kind = $kind; Folder = $scope[0]; BuildSubdir = $buildSubdir; Name = $f[2]; Key = $null; Source = $null; Docs = $f[3]; Reason = $f[4]; Targets = $null; Line = $n }
            # Only the test build's own names: the area part of the name says
            # the value is the test build's (AGENTS.md), and nothing else may
            # be exempted this way.
            if ($row.Name -cnotmatch $qemuName) { $errors += "${at}: '$($row.Name)' is not a test-build value; a test-build row names $qemuPrefix and the rest, or RdcUsb, an area part and Qemu and the rest"; continue }
        } elseif ($kind -ceq "host-answered") {
            $f = @($line -split '\s*\|\s*', 6)
            if ($f.Count -ne 6) { $errors += "${at}: a host-answered row is 'host-answered | folder | value | source file | docs page | reason'"; continue }
            $row = @{ Kind = $kind; Folder = $f[1]; Name = $f[2]; Key = $null; Source = $f[3]; Docs = $f[4]; Reason = $f[5]; Targets = $null; Line = $n }
            if ($row.Source -cnotmatch '^[A-Za-z0-9_./-]+\.c$' -or -not $row.Source.StartsWith($row.Folder + "/", [StringComparison]::OrdinalIgnoreCase)) { $errors += "${at}: the source file '$($row.Source)' is not a .c file under $($row.Folder)/"; continue }
        } elseif ($kind -ceq "program-written") {
            $f = @($line -split '\s*\|\s*', 6)
            if ($f.Count -ne 6) { $errors += "${at}: a program-written row is 'program-written | folder | value | program source file | docs page | reason'"; continue }
            $row = @{ Kind = $kind; Folder = $f[1]; Name = $f[2]; Key = $null; Source = $f[3]; Docs = $f[4]; Reason = $f[5]; Targets = $null; Line = $n }
            if ($row.Source -cnotmatch '^src/[A-Za-z0-9_./-]+\.[ch]$') { $errors += "${at}: the program source file '$($row.Source)' is not a .c or .h file under src/"; continue }
        } elseif ($kind -ceq "other-driver") {
            $f = @($line -split '\s*\|\s*', 6)
            if ($f.Count -ne 6) { $errors += "${at}: an other-driver row is 'other-driver | folder | value | other driver's folder | docs page | reason'"; continue }
            $row = @{ Kind = $kind; Folder = $f[1]; Name = $f[2]; Key = $null; Source = $f[3]; Docs = $f[4]; Reason = $f[5]; Targets = $null; Line = $n }
            if ($row.Source -cnotmatch '^src(/[A-Za-z0-9_.-]+)+$' -or $row.Source -ieq $row.Folder) { $errors += "${at}: the other driver's folder '$($row.Source)' is not another folder under src/, written with forward slashes"; continue }
        } else {
            $errors += "${at}: a row starts 'self-written', 'targets', 'test-build', 'host-answered', 'program-written' or 'other-driver'"
            continue
        }
        if ($row.Folder -cnotmatch '^src(/[A-Za-z0-9_.-]+)+$') { $errors += "${at}: the folder '$($row.Folder)' is not a folder under src/, written with forward slashes"; continue }
        if ((Get-NameClass $row.Name) -ne "name") { $errors += "${at}: '$($row.Name)' is not a setting name ($prefix and the rest)"; continue }
        $row.TestDoc = ($kind -ceq "self-written" -and $row.Folder -ceq "src/wdm/net/ndisn" -and
                        $row.Name -cmatch "^$ntInitRecords$" -and
                        $row.Docs -cmatch '^docs/testing/[A-Za-z0-9_-]+\.(md|txt)$')
        if (-not $row.TestDoc -and $row.Docs -cnotmatch '^docs/using/[A-Za-z0-9_./-]+\.(md|txt)$') { $errors += "${at}: the docs page '$($row.Docs)' is not a .md or .txt file under docs/using/"; continue }
        if ($row.Reason -eq "") { $errors += "${at}: every row gives its reason"; continue }
        $k = "$($row.Folder.ToLowerInvariant())|$($row.Name.ToLowerInvariant())"
        if ($byKey.ContainsKey($k)) { $errors += "${at}: $($row.Name) in $($row.Folder) is listed twice (line $($byKey[$k].Line))"; continue }
        $row.Matched = $false
        $byKey[$k] = $row
        $rows += $row
    }
    return @{ Rows = $rows; ByKey = $byKey; Errors = $errors }
}

# ---- the two allowances of the user-mode programs ---------------------------------
#
# scripts\README.md, "The settings check": the names of parts not yet arrived
# (maintainers: "Merge with a listed, counted allowance") and the sites whose
# value names are data (maintainers: "A stated rule for data names"). Neither
# excuses a driver folder's read.

$notArrivedRel = "scripts/settings/not-arrived.allow"
$dataNamesRel = "scripts/settings/data-names.allow"
$naParts = @("connection manager", "port filter", "networking", "UAS", "mark service", "class package", "install record")
$dnKinds = @("device id", "device object name", "INF or file name", "SilentClasses entry", "take record", "install record", "BIOS value name", "Windows value name")

function Read-NotArrived {
    # name | part | reason. A name without the prefix is one of the mark
    # service's, to be renamed when it arrives; no other part may list one.
    param([string[]]$Lines, [string]$File)
    $rows = @()
    $errors = @()
    $byName = @{}
    $n = 0
    foreach ($raw in $Lines) {
        $n++
        $line = $raw.Trim()
        if ($line -eq "" -or $line.StartsWith("#")) { continue }
        $at = "${File} line ${n}"
        $f = @($line -split '\s*\|\s*', 3)
        if ($f.Count -ne 3 -or $f[2] -eq "") { $errors += "${at}: a row is 'name | part | reason'"; continue }
        $row = @{ Name = $f[0]; Part = $f[1]; Reason = $f[2]; Line = $n; Matched = $false }
        if ($row.Name -cnotmatch '^[A-Za-z][A-Za-z0-9_]*$') { $errors += "${at}: '$($row.Name)' is not a value name"; continue }
        if ($naParts -cnotcontains $row.Part) { $errors += "${at}: the part '$($row.Part)' is none of $($naParts -join ', ')"; continue }
        $class = Get-NameClass $row.Name
        if ($class -ne "name" -and ($row.Part -cne "mark service" -or $class -ne "none")) { $errors += "${at}: '$($row.Name)' is not a setting name ($prefix and the rest); only the mark service's two names awaiting their rename are listed without it"; continue }
        if ($byName.ContainsKey($row.Name)) { $errors += "${at}: $($row.Name) is listed twice (line $($byName[$row.Name].Line))"; continue }
        $byName[$row.Name] = $row
        $rows += $row
    }
    return @{ Rows = $rows; ByName = $byName; Errors = $errors }
}

function Read-DataNames {
    # file | function | kind | why: one row for each site, so a function
    # with two sites has two rows.
    param([string[]]$Lines, [string]$File)
    $rows = @()
    $errors = @()
    $byKey = @{}
    $n = 0
    foreach ($raw in $Lines) {
        $n++
        $line = $raw.Trim()
        if ($line -eq "" -or $line.StartsWith("#")) { continue }
        $at = "${File} line ${n}"
        $f = @($line -split '\s*\|\s*', 4)
        if ($f.Count -ne 4 -or $f[3] -eq "") { $errors += "${at}: a row is 'file | function | kind | why it is not a setting'"; continue }
        $row = @{ File = $f[0]; Function = $f[1]; Kind = $f[2]; Why = $f[3]; Line = $n; Matched = $false }
        if ($row.File -cnotmatch '^src(/[A-Za-z0-9_.-]+)+\.[ch]$') { $errors += "${at}: '$($row.File)' is not a .c or .h file under src/, written with forward slashes"; continue }
        if ($row.Function -cnotmatch '^[A-Za-z_][A-Za-z0-9_]*$') { $errors += "${at}: '$($row.Function)' is not a function's name"; continue }
        if ($dnKinds -cnotcontains $row.Kind) { $errors += "${at}: the kind '$($row.Kind)' is none of $($dnKinds -join ', ')"; continue }
        $k = "$($row.File.ToLowerInvariant())|$($row.Function)"
        if (-not $byKey.ContainsKey($k)) { $byKey[$k] = @() }
        $byKey[$k] += $row
        $rows += $row
    }
    return @{ Rows = $rows; ByKey = $byKey; Errors = $errors }
}

# ---- self-test, in memory, every run -------------------------------------------

function Assert-SelfTest {
    param([string]$What, [bool]$Condition)
    if (-not $Condition) {
        Write-Err "settings check self-test failed: $What"
        Write-Host "The reader is broken, so a clean result would prove nothing."
        exit 1
    }
}

function Test-C {
    param([string]$Text)
    return Read-CSources @(@{ Rel = "t.c"; Text = $Text })
}
function Get-TestNames { param($R) return (@($R.Reads | ForEach-Object { $_.Name } | Sort-Object -Unique -CaseSensitive) -join ",") }
function Test-Refused { param($R, [string]$Pattern) return @($R.Errors | Where-Object { $_ -match $Pattern }).Count -ge 1 }

$t = Test-C ("#define V1 L`"RdcUsbAlpha`"`n/* `"RdcUsbInComment`" */`n// L`"RdcUsbLine`"`nchar *s = `"/*`"; x(`"RdcUsbBeta`");")
Assert-SelfTest "a wide and a narrow literal are read, and comments are not" ((Get-TestNames $t) -ceq "RdcUsbAlpha,RdcUsbBeta")
Assert-SelfTest "the line of a literal after a comment is counted" (@($t.Reads | Where-Object { $_.Name -ceq "RdcUsbBeta" -and $_.Line -eq 4 }).Count -eq 1)
Assert-SelfTest "a bare prefix is refused" (@((Test-C "x(L`"RdcUsb`");").Errors | Where-Object { $_ -match "bare prefix" }).Count -eq 1)
$t = Test-C "a(L`"Rdc`" L`"UsbJoined`"); b(L`"RdcUsbKnown`" L`"Missing`"); c(L`"Rdc\x55sbEscaped`");"
Assert-SelfTest "adjacent literals are joined and escapes decoded" ((Get-TestNames $t) -ceq "RdcUsbEscaped,RdcUsbJoined,RdcUsbKnownMissing")
Assert-SelfTest "a name a case apart from the prefix is refused" (@((Test-C "x(L`"rdcusbMissing`");").Errors | Where-Object { $_ -match "only in case" }).Count -eq 1)
$t = Test-C "#define P L`"Rdc`"`nx(P L`"UsbMacro`");"
Assert-SelfTest "a macro holding a fragment is refused, and the joined name read" ((Get-TestNames $t) -ceq "RdcUsbMacro" -and @($t.Errors | Where-Object { $_ -match "fragment" }).Count -eq 1)
$t = Test-C ("#define V L`"RdcUsbX`"`nstatic NTSTATUS q(PCWSTR name) { RTL_QUERY_REGISTRY_TABLE t[2]; t[0].Name = (PWSTR)name; RtlQueryRegistryValues(0, 0, t, 0, 0); }`n" +
    "static NTSTATUS r(int a, PCWSTR n) { return q(n); }`nvoid s(void) { r(1, V); r(2, c ? L`"RdcUsbY`" : L`"RdcUsbZ`"); }")
Assert-SelfTest "a wrapper's callers are followed to their literals" ((Get-TestNames $t) -ceq "RdcUsbX,RdcUsbY,RdcUsbZ" -and $t.Errors.Count -eq 0 -and @($t.Reads | Where-Object { $_.Name -ceq "RdcUsbX" }).Count -eq 2)
$t = Test-C "static void q(PCWSTR name) { RTL_QUERY_REGISTRY_TABLE t[2]; t[0].Name = name; }`nvoid s(void) { WCHAR b[9]; q(b); }"
Assert-SelfTest "a value name that is not a literal is refused" (@($t.Errors | Where-Object { $_ -match "passed to q" }).Count -eq 1)
$t = Test-C "static const PCWSTR names[] = { L`"RdcUsbA`", L`"RdcUsbB`" };`nvoid s(HANDLE k, int i) { UNICODE_STRING u; RtlInitUnicodeString(&u, names[i]); ZwQueryValueKey(k, &u, 0, 0, 0, 0); }"
Assert-SelfTest "a table of literals and a counted string are read" ($t.Errors.Count -eq 0)
$t = Test-C "void s(HANDLE k, PUNICODE_STRING p) { UNICODE_STRING u; u = *p; ZwQueryValueKey(k, &u, 0, 0, 0, 0); }"
Assert-SelfTest "a counted string from elsewhere is refused" (Test-Refused $t "is assigned")
$t = Test-C "void s(HANDLE k, PWSTR b) { UNICODE_STRING u; RtlInitUnicodeString(&u, L`"RdcUsbK`"); u.Buffer = b; ZwQueryValueKey(k, &u, 0, 0, 0, 0); }"
Assert-SelfTest "a counted string changed after it is set from a literal is refused" (Test-Refused $t "changed through a member")
$t = Test-C "void s(HANDLE k) { UNICODE_STRING u; RtlInitUnicodeString(&u, L`"RdcUsbK`"); RtlAppendUnicodeToString(&u, L`"X`"); ZwQueryValueKey(k, &u, 0, 0, 0, 0); }"
Assert-SelfTest "a counted string handed by address to another call is refused" (Test-Refused $t "handed by address to RtlAppendUnicodeToString")
$t = Test-C "void s(HANDLE k, int c) { UNICODE_STRING u; RtlInitUnicodeString(&u, L`"RdcUsbK`"); if (c) RtlInitUnicodeString(&u, L`"RdcUsbL`"); ZwQueryValueKey(k, &u, 0, 0, 0, 0); }"
Assert-SelfTest "a counted string set twice is refused" (Test-Refused $t "is set 2 times")
$t = Test-C "static PCWSTR names[] = { L`"RdcUsbA`" };`nvoid s(HANDLE k, PCWSTR b) { names[0] = b; _RegQueryValueEx(k, names[0], 0, 0, 0, 0); }"
Assert-SelfTest "a table of literals that is changed is refused" (Test-Refused $t "it is assigned to at t.c line 2")
$t = Test-C "static void q(PCWSTR name) { _RegQueryValueEx(0, name, 0, 0, 0, 0); }`nvoid (*f)(PCWSTR) = q;"
Assert-SelfTest "a reader taken by address is refused" (@($t.Errors | Where-Object { $_ -match "named other than in a call" }).Count -eq 1)
$t = Test-C "#define READ(n) _RegQueryValueEx(0, n, 0, 0, 0, 0)`nvoid s(void) { char *p = 0; READ(L`"RdcUsbM`"); READ(p); }"
Assert-SelfTest "a macro that passes its parameter on is a reader" ((Get-TestNames $t) -ceq "RdcUsbM" -and @($t.Errors | Where-Object { $_ -match "passed to READ" }).Count -eq 1)
$t = Test-C "#define QUERY RegQueryValue##ExW`nvoid s(HKEY k, PCWSTR b) { QUERY(k, b, 0, 0, 0, 0); }"
Assert-SelfTest "a token paste that makes a reader's name is refused" (Test-Refused $t "token paste 'RegQueryValue ## ExW'")
$t = Test-C "#define W(s) L ## s`n#define A(n) typedef char a_##n[1]`nA(x);"
Assert-SelfTest "a token paste that can make no reader's name is let through" ($t.Errors.Count -eq 0)
$t = Test-C "void s(HKEY k) { WCHAR b[8]; RegQueryValue\`r`nExW(k, b, 0, 0, 0, 0); }`nx(L`"RdcUsb\`r`nSpliced`");`ny(L`"RdcUsbLine`");"
Assert-SelfTest "a backslash-newline is spliced before tokens are formed, and lines still counted" ((Test-Refused $t "passed to RegQueryValueExW") -and (Get-TestNames $t) -ceq "RdcUsbLine,RdcUsbSpliced" -and @($t.Reads | Where-Object { $_.Name -ceq "RdcUsbLine" -and $_.Line -eq 5 }).Count -eq 1)
$t = Test-C "#if 0`nx(L`"RdcUsbOff`");`n#endif"
Assert-SelfTest "a name in an #if 0 branch is read" ((Get-TestNames $t) -ceq "RdcUsbOff")
$t = Test-C "#define S(x) #x`nvoid s(HKEY k) { RegQueryValueExW(k, S(RdcUsbStr), 0, 0, 0, 0); }"
Assert-SelfTest "a name made by stringizing is refused" (Test-Refused $t "passed to RegQueryValueExW")
$t = Test-C "void s(HKEY k, int i) { WCHAR b[32]; swprintf(b, L`"RdcUsbN%d`", i); RegQueryValueExW(k, b, 0, 0, 0, 0); }"
Assert-SelfTest "a name built with swprintf is refused" (Test-Refused $t "passed to RegQueryValueExW")
$t = Test-C "void s(HANDLE k) { UNICODE_STRING u; ULONG v; RtlInitUnicodeString(&u, L`"RdcUsbW`"); ZwSetValueKey(k, &u, 0, 4, &v, 4); ZwQueryValueKey(k, &u, 0, 0, 0, 0); }"
Assert-SelfTest "a value the driver writes and reads back is a write and a read" ((Get-TestNames $t) -ceq "RdcUsbW" -and $t.Errors.Count -eq 0 -and @($t.Writes | Where-Object { $_.Name -ceq "RdcUsbW" }).Count -eq 1)
$t = Test-C "static ULONG Param(PCWSTR n) { return _RegQueryValueEx(0, n, 0, 0, 0, 0); }`nvoid s(void) { ULONG param[4]; param[0] = Param(L`"RdcUsbP`"); }"
Assert-SelfTest "C names are matched with their case: a variable param is not the reader Param" ($t.Errors.Count -eq 0 -and (Get-TestNames $t) -ceq "RdcUsbP")
$t = Test-C "static const PCWSTR names[] = { L`"RdcUsbA`" };`nvoid s(HKEY k, PCWSTR *NAMES) { WCHAR b[4]; RegQueryValueExW(k, NAMES[0], 0, 0, 0, 0); }"
Assert-SelfTest "an array a case apart from a table of literals does not stand for it" (Test-Refused $t "NAMES \[ 0 \]' is not a literal")
$keyQuery = "static ULONG q(ULONG r, PWSTR path, PCWSTR name) { RTL_QUERY_REGISTRY_TABLE t[2]; t[0].Name = (PWSTR)name; return RtlQueryRegistryValues(r, path, t, 0, 0); }`n"
$t = Test-C ("#define K L`"RdcUsb`"`n" + $keyQuery + "void s(void) { q(1, (PWSTR)K, L`"RdcUsbV`"); q(2, K, L`"RdcUsbW`"); }")
Assert-SelfTest "a literal every use of which is a key's path is a key's name, not a read" ($t.Errors.Count -eq 0 -and (Get-TestNames $t) -ceq "RdcUsbV,RdcUsbW")
$t = Test-C ("#define K L`"RdcUsb`"`n" + $keyQuery + "void s(void) { q(1, (PWSTR)K, K); }")
Assert-SelfTest "a key's name that is also queried as a value is refused" (Test-Refused $t "the bare prefix")
$t = Test-C ("#define K L`"RdcUsbKeyed`"`n" + $keyQuery + "void s(PWSTR b) { q(1, K, L`"RdcUsbV`"); wcscpy(b, K); }")
Assert-SelfTest "a key's name used anywhere else is read as a value" ((Get-TestNames $t) -ceq "RdcUsbKeyed,RdcUsbV")
$t = Test-C ("static NTSTATUS c(HANDLE p, PCWSTR n, PHANDLE k) { OBJECT_ATTRIBUTES oa; UNICODE_STRING s; RtlInitUnicodeString(&s, n); InitializeObjectAttributes(&oa, &s, 0, p, NULL); return ZwCreateKey(k, 0, &oa, 0, NULL, 0, NULL); }`n" +
    "void s(HANDLE p) { HANDLE k; c(p, L`"RdcUsbSession`", &k); }")
Assert-SelfTest "a key the driver creates through a counted string is a key's name" ($t.Errors.Count -eq 0 -and (Get-TestNames $t) -ceq "")
$t = Test-C "#define LIST(X) X(`"RdcUsbA`") X(`"RdcUsbB`")`n#define W(s) L ## s,`nstatic const PCWSTR n[] = { LIST(W) };`nvoid r(HKEY k, int i) { RegQueryValueExW(k, n[i], 0, 0, 0, 0); }"
Assert-SelfTest "a table filled by a list macro is read whole, every element a read" ($t.Errors.Count -eq 0 -and (Get-TestNames $t) -ceq "RdcUsbA,RdcUsbB")
$t = Test-C "#define LIST(X) X(RdcUsbA) X(RdcUsbB)`n#define W(s) L#s,`nstatic const PCWSTR n[] = { LIST(W) };`nvoid r(HKEY k, int i) { RegQueryValueExW(k, n[i], 0, 0, 0, 0); }"
Assert-SelfTest "a table a list macro fills by stringizing is refused" (Test-Refused $t "n \[ i \]' is not a literal")
$structTable = "typedef struct _E { const char *Name; const WCHAR *WName; ULONG Value; BOOLEAN Present; } E;`nstatic E Cfg[] = { { `"RdcUsbA`", L`"RdcUsbA`", 0, FALSE }, { `"B`", L`"RdcUsbB`", 0, FALSE }, { NULL, NULL, 0, FALSE } };`n"
$structRead = "void r(HKEY k, int i) { RegQueryValueExW(k, Cfg[i].WName, 0, 0, (LPBYTE)&Cfg[i].Value, 0); Cfg[i].Present = TRUE; }"
$t = Test-C ($structTable + $structRead)
Assert-SelfTest "a member of a table of structures is read, its other members changed freely" ($t.Errors.Count -eq 0 -and (Get-TestNames $t) -ceq "RdcUsbA,RdcUsbB" -and @($t.Reads | Where-Object { $_.Name -ceq "RdcUsbB" }).Count -ge 1)
$t = Test-C ($structTable + $structRead + "`nvoid w(PCWSTR b) { Cfg[0].WName = b; }")
Assert-SelfTest "a table of structures whose name member is assigned is refused" (Test-Refused $t "its member WName is assigned to at t.c line 4")
$t = Test-C ($structTable + $structRead + "`nvoid w(E *p) { E *q = Cfg; }")
Assert-SelfTest "a table of structures named whole is refused" (Test-Refused $t "used whole")
$t = Test-C ("typedef struct _E { const WCHAR *WName; } E;`nstatic E Cfg[] = { { L`"RdcUsbA`" }, { Other } };`nvoid r(HKEY k, int i) { RegQueryValueExW(k, Cfg[i].WName, 0, 0, 0, 0); }")
Assert-SelfTest "a name member one element gives as other than a literal is refused" (Test-Refused $t "the member WName of an element of 'Cfg' holds something other than literals")
$constTable = "typedef struct _R { const char *Name; int V; } R;`nstatic const R Rows[] = { { `"RdcUsbA`", 0 }, { `"RdcUsbB`", 1 } };`n"
$t = Test-C ($constTable + "static const R *at(int i) { return &Rows[i]; }`nvoid r(HKEY k, int i) { RegQueryValueExA(k, Rows[i].Name, 0, 0, 0, 0); }")
Assert-SelfTest "a const table of structures handed on whole is still read" ($t.Errors.Count -eq 0 -and (Get-TestNames $t) -ceq "RdcUsbA,RdcUsbB")
$t = Test-C ($constTable + "static void q(HKEY k, const R *p) { RegQueryValueExA(k, p->Name, 0, 0, 0, 0); }`nvoid r(HKEY k, int i) { q(k, &Rows[i]); }")
Assert-SelfTest "a pointer into the const tables of its type is read as their member" ($t.Errors.Count -eq 0 -and (Get-TestNames $t) -ceq "RdcUsbA,RdcUsbB")
$t = Test-C ($constTable + "static void q(HKEY k, const R *p) { RegQueryValueExA(k, p->Name, 0, 0, 0, 0); }`nvoid r(HKEY k) { R mine; mine.Name = `"RdcUsbC`"; q(k, &mine); }")
Assert-SelfTest "a pointer whose type has an object outside the tables is refused" (Test-Refused $t "is an object of R that is not a table")
$t = Test-C ("typedef struct _R { const char *Name; int V; } R;`nstatic R Rows[] = { { `"RdcUsbA`", 0 } };`nstatic void q(HKEY k, const R *p) { RegQueryValueExA(k, p->Name, 0, 0, 0, 0); }`nvoid r(HKEY k) { q(k, &Rows[0]); }")
Assert-SelfTest "a pointer into a table that is not const is refused" (Test-Refused $t "is not const")
$t = Test-C ("typedef struct _R { const char *Name; int V; } R;`nstatic const R Rows[] = { { `"RdcUsbA`", 0 }, { Other, 1 } };`nstatic void q(HKEY k, const R *p) { RegQueryValueExA(k, p->Name, 0, 0, 0, 0); }`nvoid r(HKEY k) { q(k, &Rows[0]); }")
Assert-SelfTest "a pointer into a table read in part is refused" (Test-Refused $t "cannot read whole")
$t = Test-C ($constTable + "static void q(HKEY k, const R *p) { RegQueryValueExA(k, p->Name, 0, 0, 0, 0); }`nvoid r(HKEY k, void *x) { q(k, (const R *)x); }")
Assert-SelfTest "a pointer a cast can make is refused" (Test-Refused $t "a cast to a pointer to R")
$t = Test-C ($constTable + "static void q(HKEY k, const R *p) { RegQueryValueExA(k, p->Name, 0, 0, 0, 0); }`nvoid r(HKEY k) { R *m = malloc(sizeof(R)); q(k, m); }")
Assert-SelfTest "a pointer whose type is allocated is refused" (Test-Refused $t "sizeof\(R\) is taken")
$t = Test-C "static int names;`nvoid r(HKEY k, int i) { static const char *const names[] = { `"RdcUsbA`", `"RdcUsbB`", NULL }; RegQueryValueExA(k, names[i], 0, 0, 0, 0); }`nvoid s(void) { names = 1; }"
Assert-SelfTest "a function's own static array of literals is read, whatever the name is elsewhere" ($t.Errors.Count -eq 0 -and (Get-TestNames $t) -ceq "RdcUsbA,RdcUsbB")
$t = Test-C "void r(HKEY k, int i, const char *x) { static const char *names[] = { `"RdcUsbA`", NULL }; names[0] = x; RegQueryValueExA(k, names[i], 0, 0, 0, 0); }"
Assert-SelfTest "a function's own array assigned to is refused" (Test-Refused $t "is assigned to in r")
$t = Test-C "void r(HKEY k, int i, const char *x) { static const char *const names[] = { `"RdcUsbA`", x }; RegQueryValueExA(k, names[i], 0, 0, 0, 0); }"
Assert-SelfTest "a function's own array read in part is refused" (Test-Refused $t "can be read in part only")
$t = Test-C "void r(HKEY k, int i, const char *x) { const char *names[2]; names[0] = x; RegQueryValueExA(k, names[i], 0, 0, 0, 0); }"
Assert-SelfTest "a function's own array that is not a table of literals stays unreadable" (Test-Refused $t "not one the check can read")
$t = Test-C ($structTable.Replace("{ `"B`", L`"RdcUsbB`"", "{ `"B`", L`"DebugPort`"") + $structRead)
Assert-SelfTest "a name without the prefix read by the same read as settings is refused" ((Test-Refused $t "registry value `"DebugPort`" is read under a name without the prefix") -and @($t.Errors).Count -eq 1 -and (Get-TestNames $t) -ceq "RdcUsbA")
$t = Test-C "void r(HKEY k) { RegQueryValueExW(k, L`"SystemStartOptions`", 0, 0, 0, 0);`n RegQueryValueExW(k, L`"RdcUsbDebugPort`", 0, 0, 0, 0); }"
Assert-SelfTest "a read that names no setting, a value of Windows' own, is left alone" ($t.Errors.Count -eq 0 -and (Get-TestNames $t) -ceq "RdcUsbDebugPort")
$t = Test-C ("static void w(HKEY k, PCWSTR n) {`n#if defined(XHCI_FLAVOUR_QEMU)`nRegQueryValueExW(k, n, 0, 0, 0, 0);`n#endif`n}`n" +
    "void a(HKEY k) {`n#ifdef XHCI_FLAVOUR_QEMU`nRegQueryValueExW(k, L`"RdcUsbQemuA`", 0, 0, 0, 0);`n#else`nRegQueryValueExW(k, L`"RdcUsbQemuB`", 0, 0, 0, 0);`n#endif`n}`n" +
    "#if defined(XHCI_FLAVOUR_QEMU) || defined(X)`nvoid c(HKEY k) { RegQueryValueExW(k, L`"RdcUsbQemuC`", 0, 0, 0, 0); }`n#endif`n" +
    "#if defined(_M_IX86) && (defined XHCI_FLAVOUR_QEMU)`nvoid d(HKEY k) { RegQueryValueExW(k, L`"RdcUsbQemuD`", 0, 0, 0, 0); }`n#endif`n" +
    "void e(HKEY k) { w(k, L`"RdcUsbQemuE`"); RegQueryValueExW(k, L`"RdcUsbQemuF`", 0, 0, 0, 0); }")
$q = (@($t.FlowReads | ForEach-Object { "$($_.Name)=$($_.Qemu)" } | Sort-Object) -join ",")
Assert-SelfTest "a read is held to the qemu flavour only inside its #if, through a wrapper too ($q)" ($q -ceq "RdcUsbQemuA=True,RdcUsbQemuB=False,RdcUsbQemuC=False,RdcUsbQemuD=True,RdcUsbQemuE=True,RdcUsbQemuF=False")
$t = Test-C "void a(HKEY k) {`n#if defined(RDCU_EHCI_FLAVOUR_QEMU)`nRegQueryValueExW(k, L`"RdcUsbQemuEhciA`", 0, 0, 0, 0);`n#else`nRegQueryValueExW(k, L`"RdcUsbQemuEhciB`", 0, 0, 0, 0);`n#endif`n}"
$q = (@($t.FlowReads | ForEach-Object { "$($_.Name)=$($_.Qemu)" } | Sort-Object) -join ",")
Assert-SelfTest "EHCI's flavour guards only its first branch ($q)" ($q -ceq "RdcUsbQemuEhciA=True,RdcUsbQemuEhciB=False")

$a = Read-AsmSource "db `"RdcUsbAsm`",0 ; `"RdcUsbNot`"`r`ndb `"Rdc`", 55h, `"sbJoined`", 0`r`n VMMCall _RegQueryValueEx" "t.asm"
Assert-SelfTest "assembler data strings are read and a registry service is refused" ((@($a.Reads | ForEach-Object { $_.Name }) -join ",") -ceq "RdcUsbAsm,RdcUsbJoined" -and @($a.Errors).Count -eq 1)

$w = Get-InfWrites ("[Version]`r`nSignature=`"`$Chicago`$`"`r`n[Manufacturer]`r`n%M%=Models,NTx86,NTamd64`r`n[Models]`r`n%D%=Install,PCI\X`r`n[Models.NTx86]`r`n%D%=Install,PCI\X`r`n[Models.NTamd64]`r`n%D%=Install,PCI\X`r`n" +
    "[Install]`r`nAddReg=Nine.Reg`r`n[Install.NTx86]`r`nAddReg=A.Reg, %BSec%`r`n[Install.NTx86.HW]`r`nAddReg=H.Reg`r`n[Install.NTx86.CoInstallers]`r`nAddReg=C.Reg`r`n[C.Reg]`r`nHKR,,RdcUsbCo,0x00010001,1`r`n[Install.NTx86.Services]`r`nAddService=s,2,Svc`r`n[Svc]`r`nAddReg=S.Reg`r`n[Install.NTamd64]`r`nAddReg=Amd.Reg`r`n" +
    "[A.Reg]`r`nHKR,,RdcUsbOne,0x00010001,1 ; c`r`nHKR,Sub\RdcUsbKey,,0x00000010`r`nHKR,,RdcUsbDel,0x00000004`r`nHKR,RdcUsbSub,%N%,,`"a,b`"`r`nHKR,,%N%,,`"a,b`"`r`nHKR,Parameters,RdcUsbDevParam,0x00010001,1`r`nHKCU,Software\Other,RdcUsbUser,0x00010001,1`r`n" +
    "HKLM,`"SYSTEM\CurrentControlSet\Services\RdcUsb`",RdcUsbMachine,0x00010001,\`r`n 1`r`nHKLM,`"$printerMonitorKey`",RdcUsbX86Monitor,0x00010003,0`r`n" +
    "[B.Reg]`r`nHKR,,RdcUsbKeyOnly,0x00000010`r`n[H.Reg]`r`nHKR,,RdcUsbHw,0x00010001,1`r`n[S.Reg]`r`nHKR,Parameters,RdcUsbSvc,0x00010001,1`r`n" +
    "[Nine.Reg]`r`nHKR,,RdcUsbNine,0x00010001,1`r`nHKLM,`"$printerMonitorKey`",RdcUsbMonitor,0x00000003,00,00,00,00`r`nHKCU,`"$printerMonitorKey`",RdcUsbOtherMonitor,0x00010003,0`r`nHKLM,`"Software\Other`",RdcUsbOtherKey,0x00010001,1`r`n" +
    "[Amd.Reg]`r`nHKR,,RdcUsbAmd,0x00010001,1`r`nHKLM,`"$printerMonitorKey`",RdcUsbNtMonitor,0x00010003,0`r`n[Unused]`r`nAddReg=Unused.Reg`r`n[Unused.Reg]`r`nHKR,,RdcUsbUnused,0x00010001,1`r`n[ClassInstall32]`r`nAddReg=Class.Reg`r`n[Class.Reg]`r`nHKR,,RdcUsbClass,0x00010001,1`r`n" +
    "[Strings]`r`nN=`"RdcUsbTwo`"`r`nBSec=`"B.Reg`"")
$pathText = (@($w.Paths | ForEach-Object { "$($_.Label)=" + (@($_.Names | Sort-Object) -join "+") }) -join " / ")
Assert-SelfTest "an INF's ways of installing are read per target, by key, value name and flags ($pathText)" `
    ($pathText -ceq "[Models] on 9x=RdcUsbNine / [Models] on x86, Windows 2000=RdcUsbCo+RdcUsbHw+RdcUsbMachine+RdcUsbOne+RdcUsbSvc+RdcUsbTwo / [Models.NTx86] on x86, NT 5.1 and later=RdcUsbCo+RdcUsbHw+RdcUsbMachine+RdcUsbOne+RdcUsbSvc+RdcUsbTwo / [Models.NTamd64] on amd64, NT 5.2 and later=RdcUsbAmd" -and @($w.Errors).Count -eq 0)
Assert-SelfTest "only the exact HKLM print monitor key on 9x supplies monitor settings" `
    ((@($w.Paths | ForEach-Object { $_.MonitorNames }) -join ",") -ceq "RdcUsbMonitor")
$w = Get-InfWrites ("[Version]`r`nSignature=`"`$Windows NT`$`"`r`n[Manufacturer]`r`n%M%=Models,NTamd64`r`n[Models]`r`n%D%=Install,PCI\X`r`n[Models.NTamd64]`r`n%D%=Install,PCI\X`r`n[Install]`r`nAddReg=A.Reg`r`n[A.Reg]`r`nHKR,,RdcUsbOne,0x00010001,1")
Assert-SelfTest "an undecorated install section is read on amd64 only where no decorated one exists, and a NT INF is not read on 9x" `
    ((@($w.Paths | ForEach-Object { "$($_.Target):" + (@($_.Names) -join "+") }) -join ",") -ceq "x86:RdcUsbOne,x86:RdcUsbOne,amd64:RdcUsbOne")
$w = Get-InfWrites ("[Version]`r`nSignature=`"`$Windows NT`$`"`r`n[Manufacturer]`r`n%M%=Models,NTx86.5.1,NTx86.6.0`r`n[Models]`r`n%D%=Old,PCI\X`r`n[Models.NTx86.5.1]`r`n%D%=Xp,PCI\X`r`n[Models.NTx86.6.0]`r`n%D%=Six,PCI\X`r`n" +
    "[Old.NTx86]`r`nAddReg=A.Reg`r`n[Xp.NTx86]`r`nAddReg=B.Reg`r`n[Six.NTx86]`r`nAddReg=B.Reg`r`n[A.Reg]`r`nHKR,,RdcUsbOld,0x00010001,1`r`n[B.Reg]`r`nHKR,,RdcUsbNew,0x00010001,1")
$osText = (@($w.Paths | ForEach-Object { "$($_.Os)=" + (@($_.Names) -join "+") }) -join ",")
Assert-SelfTest "on x86, Windows 2000 takes the undecorated models section and XP and later the decorated one of their version ($osText)" `
    ($osText -ceq "Windows 2000=RdcUsbOld,NT 5.1 and later=RdcUsbNew,NT 6.0 and later=RdcUsbNew")
$w = Get-InfWrites ("[Version]`r`nSignature=`"`$Chicago`$`"`r`n[Manufacturer]`r`n%M%=Models,NTx86.5.1,NTx86.6.0`r`n[Models]`r`n%D%=Old,PCI\X`r`n[Models.NTx86.5.1]`r`n%D%=Old,PCI\X`r`n[Models.NTx86.6.0]`r`n" +
    "[Old]`r`nAddReg=A.Reg`r`n[Old.NTx86]`r`nAddReg=A.Reg`r`n[A.Reg]`r`nHKR,,RdcUsbOld,0x00010001,1")
$osText = (@($w.Paths | ForEach-Object { "$($_.Target) $($_.Os)=" + (@($_.Names) -join "+") }) -join ",")
Assert-SelfTest "an empty models section is no way of installing: the Windows that take it are not held to the values ($osText)" `
    ($osText -ceq "9x =RdcUsbOld,x86 Windows 2000=RdcUsbOld,x86 NT 5.1 and later=RdcUsbOld")
$nt31NetInf = @'
[Constants]
UtilityInf = "UTILITY.INF"
NoTitle = 0
WaitSecondsValue = 30
OtherValue = 0
CardParameterValues = {{RdcUsbWait,$(NoTitle),$(!REG_VT_DWORD),$(WaitSecondsValue)},+
                       {RdcUsbOther,$(NoTitle),$(!REG_VT_DWORD),$(OtherValue)}}
[InstallOption]
read-syms Constants
Shell $(UtilityInf), AddValueList, $(CardParameters), $(CardParameterValues)
'@
$w = Get-InfWrites $nt31NetInf -Nt31NetSettings
Assert-SelfTest "NT 3.1 OEMSETUP reads continued Parameters DWORD rows" `
    ((@($w.Paths[0].Names | Sort-Object) -join ",") -ceq "RdcUsbOther,RdcUsbWait")
$w = Get-InfWrites ($nt31NetInf.Replace('$(CardParameters)', '$(CardEntry)')) -Nt31NetSettings
Assert-SelfTest "NT 3.1 OEMSETUP values outside Parameters do not supply settings" `
    ($w.Paths[0].Names.Count -eq 0)
$msbvInf = "[Version]`r`nSignature=`"`$Chicago`$`"`r`n[Msbv.Settings]`r`nAddReg=Msbv.Reg`r`n[Msbv.Reg]`r`n" +
    "HKLM,System\CurrentControlSet\Services\VxD\RDCUMSBV,StaticVxD,0,RDCUMSBV.VXD`r`n" +
    "HKLM,System\CurrentControlSet\Services\VxD\RDCUMSBV,Start,1,00`r`n" +
    "HKLM,System\CurrentControlSet\Services\VxD\Other,Other,1,00"
$w = Get-InfWrites $msbvInf -MsbvSettings
$pathText = (@($w.Paths | ForEach-Object { "$($_.Target)=" + (@($_.Names | Sort-Object) -join "+") }) -join ",")
Assert-SelfTest "the BOOT INF supplies settings only from the RDCUMSBV key on 9x" `
    ($pathText -ceq "9x=Start+StaticVxD" -and @($w.Errors).Count -eq 0 -and $w.Paths[0].Elsewhere.ContainsKey("other"))
Assert-SelfTest "the named BOOT settings section is not a Setup entry point" `
    (@((Get-InfWrites $msbvInf).Paths).Count -eq 0)
$r = Get-RegWrites "REGEDIT4`r`n[HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\RdcUsb]`r`n`"RdcUsbV`"=dword:00000001`r`n`"RdcUsbGone`"=-`r`n[HKEY_LOCAL_MACHINE\X]`r`n`"RdcUsbOther`"=dword:1`r`n[-HKEY_LOCAL_MACHINE\Y]`r`n`"RdcUsbUnder`"=dword:1"
Assert-SelfTest "a .reg file's values are read by key, and deletions are not writes" ((@($r.Names) -join ",") -ceq "RdcUsbV" -and $r.Elsewhere.ContainsKey("rdcusbother"))
$svcReg = "REGEDIT4`r`n[HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\rdcutest\Parameters]`r`n`"RdcUsbOwn`"=dword:1`r`n[HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\rdcuother\Parameters]`r`n`"RdcUsbTheirs`"=dword:1`r`n[HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\rdcutest]`r`n`"RdcUsbKeyItself`"=dword:1"
$r = Get-RegWrites $svcReg @("rdcutest")
Assert-SelfTest "a .reg value under the folder's own service's Parameters key is written, another service's or the service key itself is not" ((@($r.Names) -join ",") -ceq "RdcUsbOwn" -and $r.Elsewhere.ContainsKey("rdcusbtheirs") -and $r.Elsewhere.ContainsKey("rdcusbkeyitself"))
$r = Get-RegWrites $svcReg @()
Assert-SelfTest "a service's Parameters key is no driver's when the folder builds no such service" (@($r.Names).Count -eq 0)
$e = Read-Exemptions @("# c", "self-written | src/wdm | RdcUsbA | driver | src/wdm/a.c | docs/using/s.md | the driver records it", "targets | src/wdm | RdcUsbB | 9x | docs/using/s.md | 9x only, a | b",
                       "test-build | src/wdm | RdcUsbQemuC | docs/using/s.md | the test build's alone", "host-answered | src/wdm/ehci | RdcUsbD | src/wdm/ehci/a.c | docs/using/s.md | the machine's") "t"
Assert-SelfTest "the exemption list reader reads well-formed rows" ($e.Errors.Count -eq 0 -and $e.Rows.Count -eq 4 -and $e.Rows[1].Reason -ceq "9x only, a | b" -and $e.Rows[2].Kind -ceq "test-build" -and $e.Rows[3].Kind -ceq "host-answered" -and $e.Rows[3].Source -ceq "src/wdm/ehci/a.c")
foreach ($bad in @("self-written | src/wdm | RdcUsbA | driver | src/wdm/a.c | docs/using/s.md", "self-written | src/wdm | RdcUsbA | registry | src/wdm/a.c | docs/using/s.md | r",
                   "targets | src/wdm | RdcUsbA | x64 | docs/using/s.md | r", "targets | src\wdm | RdcUsbA | 9x | docs/using/s.md | r", "self-written | src/wdm | RdcUsbA | driver | src/tree/a.c | docs/using/s.md | r",
                   "targets | src/wdm | XhciA | 9x | docs/using/s.md | r", "skip | src/wdm | RdcUsbA | 9x | docs/using/s.md | r",
                   "test-build | src/wdm | RdcUsbA | docs/using/s.md | r", "test-build | src/wdm | RdcUsbQemu | docs/using/s.md | r", "test-build | src/wdm | rdcusbqemuA | docs/using/s.md | r",
                   "test-build | src/wdm | RdcUsbQemuA | docs/using/s.md", "host-answered | src/wdm/ehci | RdcUsbA | src/wdm/ehci/a.c | docs/using/s.md",
                   "host-answered | src/wdm/ehci | RdcUsbA | src/wdm/a.c | docs/using/s.md | r", "host-answered | src/wdm/ehci | RdcUsbA | src/wdm/ehci/a.h | docs/using/s.md | r",
                   "targets | src/wdm | RdcUsbA | x86,x86-nt5 | docs/using/s.md | r", "targets | src/wdm | RdcUsbA | 9x-nt5 | docs/using/s.md | r", "targets | src/wdm | RdcUsbA | x86-nt6 | docs/using/s.md | r",
                   "program-written | src/wdm | RdcUsbA | src/tree/a.c | docs/using/s.md", "program-written | src/wdm | RdcUsbA | tree/a.c | docs/using/s.md | r", "program-written | src/wdm | RdcUsbA | src/tree/a.txt | docs/using/s.md | r",
                   "other-driver | src/wdm/cm | RdcUsbA | src/wdm | docs/using/s.md", "other-driver | src/wdm/cm | RdcUsbA | src/wdm/cm | docs/using/s.md | r", "other-driver | src/wdm/cm | RdcUsbA | src\wdm | docs/using/s.md | r")) {
    Assert-SelfTest "the exemption list reader refuses '$bad'" ((Read-Exemptions @($bad) "t").Errors.Count -eq 1)
}
$ntTestDoc = "self-written | src/wdm/net/ndisn | RdcUsbQemuLastInitStatus | service | src/wdm/net/ndisn/rdcu_nt_main.c | docs/testing/startup.md | startup record"
$e = Read-Exemptions @($ntTestDoc) "t"
Assert-SelfTest "a native NT startup output can name its test documentation" ($e.Errors.Count -eq 0 -and $e.Rows[0].TestDoc)
foreach ($bad in @($ntTestDoc.Replace("RdcUsbQemuLastInitStatus", "RdcUsbNetWaitSeconds"),
                   $ntTestDoc.Replace("docs/testing/startup.md", "docs/testing/../startup.md"))) {
    Assert-SelfTest "the test documentation exception refuses '$bad'" ((Read-Exemptions @($bad) "t").Errors.Count -eq 1)
}
$e = Read-Exemptions @("test-build | src/wdm/cm | RdcUsbCmQemuA | docs/using/s.md | the test build's alone") "t"
Assert-SelfTest "the exemption list reader reads a test-build name with an area part" ($e.Errors.Count -eq 0 -and $e.Rows.Count -eq 1)
foreach ($bad in @("test-build | src/wdm/cm | RdcUsbCmQemu | docs/using/s.md | r", "test-build | src/wdm/cm | RdcUsbXhciQemuA | docs/using/s.md | r", "test-build | src/wdm/cm | RdcUsbCmqemuA | docs/using/s.md | r")) {
    Assert-SelfTest "the exemption list reader refuses '$bad'" ((Read-Exemptions @($bad) "t").Errors.Count -eq 1)
}
$e = Read-Exemptions @("targets | src/wdm/cm | RdcUsbA | x86-nt5,amd64-nt5 | docs/using/s.md | 2000 and XP only", "targets | src/wdm/cm | RdcUsbB | 9x,x86-nt5 | docs/using/s.md | r",
                       "program-written | src/wdm/cm | RdcUsbC | src/tree/a.c | docs/using/s.md | the Tree asks", "other-driver | src/wdm/cm | RdcUsbD | src/wdm | docs/using/s.md | the bus driver's") "t"
Assert-SelfTest "the exemption list reader reads targets narrowed to NT 5.x, and the program-written and other-driver rows" ($e.Errors.Count -eq 0 -and $e.Rows.Count -eq 4 -and
    (@($e.Rows[0].Targets) -join ",") -ceq "x86,amd64" -and (@($e.Rows[0].Nt5Only) -join ",") -ceq "x86,amd64" -and (@($e.Rows[1].Targets) -join ",") -ceq "9x,x86" -and (@($e.Rows[1].Nt5Only) -join ",") -ceq "x86" -and
    $e.Rows[2].Kind -ceq "program-written" -and $e.Rows[2].Source -ceq "src/tree/a.c" -and $e.Rows[3].Kind -ceq "other-driver" -and $e.Rows[3].Source -ceq "src/wdm")
$e = Read-NotArrived @("# c", "RdcUsbCmA | connection manager | the connection manager, not arrived", "LogBytes | mark service | renamed, a | b") "t"
Assert-SelfTest "the not-arrived list reader reads well-formed rows" ($e.Errors.Count -eq 0 -and $e.Rows.Count -eq 2 -and $e.Rows[1].Reason -ceq "renamed, a | b" -and $e.ByName.ContainsKey("LogBytes"))
foreach ($bad in @("RdcUsbA | connection manager", "RdcUsbA | the stack | r", "LogBytes | UAS | r", "rdcusbA | mark service | r", "Rdc | mark service | r", "Rdc Usb | UAS | r", "RdcUsbA | uas | r")) {
    Assert-SelfTest "the not-arrived list reader refuses '$bad'" ((Read-NotArrived @($bad) "t").Errors.Count -eq 1)
}
Assert-SelfTest "the not-arrived list reader refuses a name listed twice" ((Read-NotArrived @("RdcUsbA | UAS | r", "RdcUsbA | networking | r") "t").Errors.Count -eq 1)
$e = Read-DataNames @("# c", "src/tree/a.c | f | device id | a device's id, a | b", "src/tree/a.c | f | INF or file name | an INF's name") "t"
Assert-SelfTest "the data-name list reader reads well-formed rows, two for a function with two sites" ($e.Errors.Count -eq 0 -and $e.Rows.Count -eq 2 -and $e.ByKey["src/tree/a.c|f"].Count -eq 2 -and $e.Rows[0].Why -ceq "a device's id, a | b")
foreach ($bad in @("src/tree/a.c | f | device id", "src\tree\a.c | f | device id | w", "src/tree/a.txt | f | device id | w", "src/tree/a.c | f() | device id | w", "src/tree/a.c | f | a setting | w", "tree/a.c | f | device id | w")) {
    Assert-SelfTest "the data-name list reader refuses '$bad'" ((Read-DataNames @($bad) "t").Errors.Count -eq 1)
}
$t = Test-C ("#define NA `"RdcUsbFnA`"`nconst char *nm(int d) { return d == 1 ? NA : `"RdcUsbFnB`"; }`n" +
    "void s(HKEY k, int d) { RegQueryValueExA(k, nm(d), 0, 0, 0, 0); }")
Assert-SelfTest "a call of a function whose whole body returns names is read as those names" ((Get-TestNames $t) -ceq "RdcUsbFnA,RdcUsbFnB" -and $t.Errors.Count -eq 0)
$t = Test-C ("typedef struct _TD { const char *Key; int T; } TD;`nstatic const TD tab[2] = { { `"RdcUsbTabA`", 1 }, { `"RdcUsbTabB`", 2 } };`n" +
    "const char *nm(int i) { return i >= 0 && i < 2 ? tab[i].Key : NULL; }`nvoid s(HKEY k, int i) { RegQueryValueExA(k, nm(i), 0, 0, 0, 0); }")
Assert-SelfTest "a function returning a member of a table of structures is read as the table's names" ((Get-TestNames $t) -ceq "RdcUsbTabA,RdcUsbTabB" -and $t.Errors.Count -eq 0)
$t = Test-C "const char *nm(const char *p) { return p; }`nvoid s(HKEY k, char *b) { RegQueryValueExA(k, nm(b), 0, 0, 0, 0); }"
Assert-SelfTest "a function answering with its own parameter is refused" (Test-Refused $t "answers with a parameter of its own")
$t = Test-C "const char *nm(int d) { if (d) return `"RdcUsbFnA`"; return `"RdcUsbFnB`"; }`nvoid s(HKEY k, int d) { RegQueryValueExA(k, nm(d), 0, 0, 0, 0); }"
Assert-SelfTest "a function with more in its body than one return is refused" (Test-Refused $t "'nm \( d \)' is not a literal")
$t = Test-C "#define nm(d) `"RdcUsbFnC`"`nconst char *nm(int d) { return `"RdcUsbFnA`"; }`nvoid s(HKEY k, int d) { RegQueryValueExA(k, nm(d), 0, 0, 0, 0); }"
Assert-SelfTest "a function whose name is also a macro's is refused" (Test-Refused $t "defined more than once, or is also a macro")
$t = Test-C "const char *nm(int d) { return `"RdcUsbFnA`" + d; }`nvoid s(HKEY k, int d) { RegQueryValueExA(k, nm(d), 0, 0, 0, 0); }"
Assert-SelfTest "a function whose answer is no name the check can read is refused" (Test-Refused $t "whose answer the check cannot read")
$t = Test-C ("#define A0 A1`n#define A1 A2`n#define A2 A3`n#define A3 A4`n#define A4 A5`n#define A5 A6`n#define A6 A7`n#define A7 A8`n#define A8 A9`n#define A9 L`"RdcUsbBase`"`nvoid f(void) { x(A0); x(A1); x(A0 L`"Tail`"); }")
Assert-SelfTest "a macro too deep to read at its first use is read at its next, once the names it reaches are read" ((Get-TestNames $t) -ceq "RdcUsbBase,RdcUsbBaseTail")

# ---- the check --------------------------------------------------------------------

function Test-FlavourSources {
    # $null when the folder's sources file names the qemu flavour's macro
    # in the qemu flavour's branch alone (!IF "$(BUILD_ALT_DIR)" ==
    # "chk_qemu"), and does so; else why not.
    # A driver folder whose images build in subfolders of their own, each
    # with its sources (src/wdm/net: ndis5 and ndis6; design record 0032,
    # section 3.2), has each of those read; every one must hold.
    param([string]$Root, [string]$Folder)
    $qemuMarker = if ($Folder -ieq "src/wdm/ehci") { "RDCU_EHCI_FLAVOUR_QEMU" } else { "XHCI_FLAVOUR_QEMU" }
    $path = Join-Path $Root "$Folder/sources"
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        $subs = @(Get-ChildItem -LiteralPath (Join-Path $Root $Folder) -Directory -ErrorAction SilentlyContinue |
            Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName "sources") -PathType Leaf } | Sort-Object Name)
        if ($subs.Count -eq 0) { return "$Folder/sources, which says which flavour defines $qemuMarker, does not exist." }
        foreach ($s in $subs) {
            $why = Test-FlavourSources $Root "$Folder/$($s.Name)"
            if ($null -ne $why) { return $why }
        }
        return $null
    }
    $qemuBranch = '^\s*"\$\(BUILD_ALT_DIR\)"\s*==\s*"chk_qemu"\s*$'
    $stack = New-Object System.Collections.Generic.List[bool]
    $seen = 0
    $n = 0
    foreach ($raw in [System.IO.File]::ReadAllLines($path)) {
        $n++
        $l = $raw.Trim()
        if ($l.StartsWith("#")) { continue }
        if ($l -match '^!\s*IF\b(.*)$') { $stack.Add([bool]($Matches[1] -match $qemuBranch)); continue }
        if ($l -match '^!\s*ELSE\s*IF\b(.*)$') { if ($stack.Count -gt 0) { $stack[$stack.Count - 1] = [bool]($Matches[1] -match $qemuBranch) }; continue }
        if ($l -match '^!\s*ELSE\b') { if ($stack.Count -gt 0) { $stack[$stack.Count - 1] = $false }; continue }
        if ($l -match '^!\s*ENDIF\b') { if ($stack.Count -gt 0) { $stack.RemoveAt($stack.Count - 1) }; continue }
        if ($l -match "(?:(?<=[-/]D)|(?<![A-Za-z0-9_]))$qemuMarker(?![A-Za-z0-9_])") {
            if (-not $stack.Contains($true)) { return "$Folder/sources line $n names $qemuMarker outside the qemu flavour's branch (!IF `"`$(BUILD_ALT_DIR)`" == `"chk_qemu`")." }
            $seen++
        }
    }
    if ($seen -eq 0) { return "$Folder/sources does not define $qemuMarker in the qemu flavour's branch." }
    return $null
}

function Get-SettingBound([string]$Text) {
    if ($Text -match '^0x([0-9a-f]+)u?l?$') { return [Convert]::ToInt64($Matches[1], 16) }
    if ($Text -match '^(0|[1-9][0-9]*)u?l?$') { return [long]$Matches[1] }
    throw "Cannot read setting bound '$Text'."
}

function Compare-SetupRanges([string]$Source, [string]$Doc) {
    # Only tables with Minimum and Maximum columns describe numeric bounds.
    $bounds = @{}
    $inRangeTable = $false
    foreach ($line in ($Doc -split '\r?\n')) {
        if ($line -notmatch '^\|' -or $line -match '^\| Value \|') {
            $inRangeTable = $line -match '^\| Value \| What it sets \| Minimum \| Maximum \|'
        }
        if ($inRangeTable -and $line -match '^\| \x60(RdcUsb\w+)\x60 \| [^|]*\| \x60(\d+|0x[0-9a-f]+)\x60 \| \x60(\d+|0x[0-9a-f]+)\x60 \|') {
            $name, $min, $max = $Matches[1], $Matches[2], $Matches[3]
            $bounds[$name] = @((Get-SettingBound $min), (Get-SettingBound $max))
        }
    }

    $table = [regex]::Match($Source, '(?ms)^const INST_VALUE instValues\[\] = \{.*?^\};')
    if (-not $table.Success) { return 'src/installer/rdcu_inst_core.c: cannot read the instValues table.' }
    $tokens = Get-CTokens $table.Value
    $open = 0
    while ($tokens[$open].T -ne '{') { $open++ }
    $close = Find-Close $tokens $open
    foreach ($row in (Split-TopLevel $tokens ($open + 1) ($close - 1))) {
        if ($row.Count -lt 3 -or $row[0].T -ne '{' -or $row[1].K -ne 'str') { continue }
        $name = $row[1].V
        if (-not $bounds.ContainsKey($name)) { continue }
        # INST_VALUE starts with Name through Choice, then optional Lo and Hi.
        # A zero Hi uses the extrema of Settable, the list mask.
        $fields = Split-TopLevel $row 1 ($row.Count - 2)
        $lo = 0
        $hi = 0
        if ($fields.Count -gt 10) {
            $lo = Get-SettingBound ($fields[9].T -join '')
            $hi = Get-SettingBound ($fields[10].T -join '')
        }
        if ($hi -eq 0) {
            $mask = Get-SettingBound ($fields[4].T -join '')
            $choices = @(0..31 | Where-Object { $mask -band (1L -shl $_) })
            if ($choices.Count -eq 0) {
                "src/installer/rdcu_inst_core.c: $name has no choices for its documented range."
                continue
            }
            $lo = $choices[0]
            $hi = $choices[-1]
        }
        $min, $max = $bounds[$name]
        if ($lo -ne $min -or $hi -ne $max) {
            "src/installer/rdcu_inst_core.c: $name has range $lo..$hi, docs/using/settings.md has $min..$max."
        }
    }
}

$files = Get-SourceFiles $Root
$failures = New-Object System.Collections.Generic.List[string]
$docText = New-Object System.Text.StringBuilder
$docFiles = @{}
$cSources = @()
$reads = @()
$writes = @()
# Each driver folder: its INFs' ways of installing, and its .reg files' writes.
$drivers = @{}

function Get-DriverEntry {
    param([string]$Dir)
    if (-not $drivers.ContainsKey($Dir)) {
        $drivers[$Dir] = @{ Paths = @(); RegNames = (New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)); RegElsewhere = @{}; Infs = @() }
    }
    return $drivers[$Dir]
}

# The services a driver folder installs its own driver as: the image a
# sources file there builds (TARGETNAME), whose base name is the service's
# (src\wdm\ehci's rdcuehci). A .reg file of the folder writes that service's
# Parameters key for the folder, and no other service's.
$folderServices = @{}
foreach ($rel in $files) {
    if ([System.IO.Path]::GetFileName($rel) -ine "sources" -or -not $rel.ToLowerInvariant().StartsWith("src/")) { continue }
    $dir = [System.IO.Path]::GetDirectoryName($rel).Replace("\", "/").ToLowerInvariant()
    foreach ($l in [System.IO.File]::ReadAllLines((Join-Path $Root $rel))) {
        if ($l -match '^\s*TARGETNAME\s*=\s*([A-Za-z0-9_]+)\s*$') {
            if (-not $folderServices.ContainsKey($dir)) { $folderServices[$dir] = @() }
            $folderServices[$dir] += $Matches[1]
        }
    }
}

foreach ($rel in $files) {
    $lower = $rel.ToLowerInvariant()
    $ext = [System.IO.Path]::GetExtension($lower)
    $full = Join-Path $Root $rel
    if ($lower.StartsWith("src/")) {
        if (@(".c", ".h") -contains $ext) {
            $cSources += @{ Rel = $rel; Text = [System.IO.File]::ReadAllText($full) }
        } elseif (@(".asm", ".inc", ".nasm") -contains $ext) {
            $a = Read-AsmSource ([System.IO.File]::ReadAllText($full)) $rel
            $reads += $a.Reads
            foreach ($e in $a.Errors) { $failures.Add($e) }
        } elseif ($ext -eq ".inf" -or $ext -eq ".reg") {
            $dir = [System.IO.Path]::GetDirectoryName($rel).Replace("\", "/").ToLowerInvariant()
            $d = Get-DriverEntry $dir
            if ($ext -eq ".inf") {
                $w = Get-InfWrites ([System.IO.File]::ReadAllText($full)) `
                    -MsbvSettings:($lower -eq "src/vxd/msbv/rdcumsbv.inf") `
                    -NtNetSettings:($lower -eq "src/wdm/net/ndisn/oemsetup.inf") `
                    -Nt31NetSettings:($lower -eq "src/wdm/net/ndisn/oemsetup31.inf")
                foreach ($p in $w.Paths) { $p.Inf = $rel; $d.Paths += $p }
                $d.Infs += $rel
                foreach ($e in $w.Errors) { $failures.Add("${rel}: $e") }
            } else {
                $svc = if ($folderServices.ContainsKey($dir)) { @($folderServices[$dir]) } else { @() }
                $g = Get-RegWrites ([System.IO.File]::ReadAllText($full)) $svc
                foreach ($n in $g.Names) { [void]$d.RegNames.Add($n) }
                foreach ($k in $g.Elsewhere.Keys) { if (-not $d.RegElsewhere.ContainsKey($k)) { $d.RegElsewhere[$k] = "$($g.Elsewhere[$k]) in $rel" } }
            }
        }
    }
    if ($lower.StartsWith("docs/using/") -and @(".md", ".txt") -contains $ext) {
        $text = [System.IO.File]::ReadAllText($full)
        $docFiles[$lower] = $text
        [void]$docText.Append($text).Append("`n")
    }
}
$setupPath = 'src/installer/rdcu_inst_core.c'
$settingsPath = 'docs/using/settings.md'
if ($files -contains $setupPath -and $docFiles.ContainsKey($settingsPath)) {
    $setup = [System.IO.File]::ReadAllText((Join-Path $Root $setupPath))
    foreach ($e in (Compare-SetupRanges $setup $docFiles[$settingsPath])) { $failures.Add($e) }
}

# rdc-usb-core's headers, for their macros: a folder with a core.commit
# builds against the core's files at that commit, src/wdm against its
# src/xhci (scripts\build-wdm.ps1), and a name its source spells through one of the
# core's macros is read as it expands. They are read from that commit, so
# that the check reads what the pin names; when they cannot be read the
# check fails rather than read the folder without them.
$coreHeaders = @()
# The core's folder each driver folder builds against, from the root of
# -CoreDir's checkout: src/xhci, but where this names another: src/wdm/ehci builds against the core's
# src/ (scripts\build-ehci.ps1), whose headers are in src/include. Each core.commit's headers are read from its own folder, so
# that two pins at different commits do not read one folder twice, which
# would define its macros twice.
$coreFolderOf = @{ "src/wdm/ehci" = "src/include" }
foreach ($rel in @($files | Where-Object { $_ -match '^src/.+/core\.commit$' })) {
    $commit = @([System.IO.File]::ReadAllLines((Join-Path $Root $rel)) | Where-Object { $_ -match '^[0-9a-f]{40}$' })
    if ($commit.Count -ne 1) { $failures.Add("${rel}: holds no single 40-digit commit, so the core's headers it builds against cannot be read."); continue }
    $why = $null
    $readDir = $CoreDir
    if (-not (Test-Path -LiteralPath $CoreDir -PathType Container)) { $why = "there is no $CoreDir (the sibling checkout of rdc-usb-core, -CoreDir)" }
    else {
        # A git that fails writes to stderr, which Stop would make an error
        # here; its exit code is what is read.
        $ErrorActionPreference = "Continue"
        $folder = [System.IO.Path]::GetDirectoryName($rel).Replace("\", "/")
        $coreFolder = if ($coreFolderOf.ContainsKey($folder)) { $coreFolderOf[$folder] } else { "src/xhci" }
        $top = (& git -C $CoreDir rev-parse --show-toplevel 2>$null)
        if ($LASTEXITCODE -ne 0 -or -not $top) { $why = "$CoreDir is not in a git work tree" }
        else { $readDir = Join-Path "$top".Trim() $coreFolder }
        $names = @()
        if ($null -eq $why) {
            if (-not (Test-Path -LiteralPath $readDir -PathType Container)) { $why = "there is no $readDir, the core's folder $folder builds against" }
            else {
                $names = @(& git -C $readDir ls-tree --name-only "$($commit[0])" -- . 2>$null)
                if ($LASTEXITCODE -ne 0 -or $names.Count -eq 0) { $why = "$readDir holds no commit $($commit[0]) with files in it" }
            }
        }
        if ($null -eq $why) {
            foreach ($n in @($names | Where-Object { $_ -match '\.h$' })) {
                $text = @(& git -C $readDir show "$($commit[0]):./$n" 2>$null)
                if ($LASTEXITCODE -ne 0) { $why = "$n cannot be read at $($commit[0])"; break }
                $coreHeaders += @{ Rel = "rdc-usb-core $($commit[0].Substring(0, 12)) $n"; Text = ($text -join "`n") }
            }
        }
        $ErrorActionPreference = "Stop"
    }
    if ($null -ne $why) { $failures.Add("${rel}: the check reads rdc-usb-core's headers at the commit this names, for the macros the folder's names may be spelt with, and $why.") }
}
$flowReads = @()
$spellings = @()
$markerDefined = $false
$cErrors = @()
if ($cSources.Count -gt 0) {
    $c = Read-CSources $cSources $coreHeaders
    $reads += $c.Reads
    $writes += $c.Writes
    $flowReads = $c.FlowReads
    $spellings = $c.Spellings
    $markerDefined = $c.MarkerDefined
    # Held to the two allowances below, once the programs are known.
    $cErrors = @($c.Errors)
}

$ex = @{ Rows = @(); ByKey = @{}; Errors = @() }
$exFull = Join-Path $Root $exemptionRel
if (Test-Path -LiteralPath $exFull -PathType Leaf) { $ex = Read-Exemptions ([System.IO.File]::ReadAllLines($exFull)) $exemptionRel }
foreach ($e in $ex.Errors) { $failures.Add($e) }
# A driver the installer installs and that has no installation file of its
# own (RDCUPFW.VXD, src/vxd/pfw; design record 0017, section 6): a
# self-written or program-written row names its folder, which is then the
# driver's. A value read there that no row names still fails below, written
# by no installation file of its driver.
foreach ($row in $ex.Rows) {
    if (($row.Kind -eq "self-written" -or $row.Kind -eq "program-written") -and -not $drivers.ContainsKey($row.Folder.ToLowerInvariant())) {
        [void](Get-DriverEntry $row.Folder.ToLowerInvariant())
    }
}

function Get-DriverDir {
    # The driver a source file belongs to: the nearest folder at or above it,
    # within src\, that holds an installation file.
    param([string]$Rel)
    $dir = [System.IO.Path]::GetDirectoryName($Rel).Replace("\", "/").ToLowerInvariant()
    while ($dir -ne "" -and ($dir -eq "src" -or $dir.StartsWith("src/"))) {
        if ($drivers.ContainsKey($dir)) { return $dir }
        $dir = [System.IO.Path]::GetDirectoryName($dir).Replace("\", "/")
    }
    return $null
}

function Test-Documented {
    param([string]$Text, [string]$Name)
    return [regex]::IsMatch($Text, '(?<![A-Za-z0-9_])' + [regex]::Escape($Name) + '(?![A-Za-z0-9_])')
}

# The user-mode programs (scripts\settings\programs.list): folders and files
# under src\ whose source is a program's, not a driver's. A program has no
# installation file of its own; it reads and writes the drivers' settings. A
# name it spells passes when a driver's installation file in the tree writes
# it, when a driver writes it itself (a self-written row of the exemption
# list), or when the program itself writes a value a driver in the tree
# reads, or when its driver has a test-build exemption; and it is documented. Paths only: no name is listed
# here; the names of parts not yet arrived and the sites whose value names
# are data have their own lists (below).
$programRel = "scripts/settings/programs.list"
$programs = @()
$programFull = Join-Path $Root $programRel
if (Test-Path -LiteralPath $programFull -PathType Leaf) {
    $pn = 0
    foreach ($raw in [System.IO.File]::ReadAllLines($programFull)) {
        $pn++
        $line = $raw.Trim()
        if ($line -eq "" -or $line.StartsWith("#")) { continue }
        $f = $line -split "\|", 2
        $p = $f[0].Trim().Replace("\", "/").ToLowerInvariant().TrimEnd("/")
        if ($f.Count -lt 2 -or $f[1].Trim() -eq "" -or -not $p.StartsWith("src/") -or $p -match "[\s*?]") {
            $failures.Add("${programRel} line ${pn}: expected 'src/<folder or file> | why it is a program's'")
            continue
        }
        if (-not (Test-Path -LiteralPath (Join-Path $Root $p))) { $failures.Add("${programRel} line ${pn}: $p is not in the tree") }
        $programs += $p
    }
}

function Test-ProgramFile {
    param([string]$Rel)
    return $null -ne (Get-ProgramOf $Rel)
}

# The row of programs.list a file is under, or $null: which program it is.
function Get-ProgramOf {
    param([string]$Rel)
    $l = $Rel.Replace("\", "/").ToLowerInvariant()
    foreach ($p in $programs) { if ($l -eq $p -or $l.StartsWith("$p/")) { return $p } }
    return $null
}

# The two allowances (Read-NotArrived, Read-DataNames). A list that is not
# there lists nothing.
$na = @{ Rows = @(); ByName = @{}; Errors = @() }
$naFull = Join-Path $Root $notArrivedRel
if (Test-Path -LiteralPath $naFull -PathType Leaf) { $na = Read-NotArrived ([System.IO.File]::ReadAllLines($naFull)) $notArrivedRel }
foreach ($e in $na.Errors) { $failures.Add($e) }
$dn = @{ Rows = @(); ByKey = @{}; Errors = @() }
$dnFull = Join-Path $Root $dataNamesRel
if (Test-Path -LiteralPath $dnFull -PathType Leaf) { $dn = Read-DataNames ([System.IO.File]::ReadAllLines($dnFull)) $dataNamesRel }
foreach ($e in $dn.Errors) { $failures.Add($e) }

function Get-NotArrivedRow {
    # The not-arrived row that excuses a finding on Name at File: in a
    # program's source, or in src\include outside every driver; never in a
    # driver folder. $null when none does.
    param([string]$Name, [string]$File)
    if (-not $na.ByName.ContainsKey($Name)) { return $null }
    $l = $File.Replace("\", "/").ToLowerInvariant()
    if (-not (Test-ProgramFile $l) -and -not ($l.StartsWith("src/include/") -and $null -eq (Get-DriverDir $l))) { return $null }
    $row = $na.ByName[$Name]
    # The install record's own names: the one file that spells them.
    if ($row.Part -eq "install record" -and $l -ne "src/installer/rdcu_inst_core.c") { return $null }
    $row.Matched = $true
    return $row
}

# The findings of the C reader: a program's name without the prefix whose
# name the not-arrived list holds is let through; a site whose value name the
# check cannot read, in a program's function the data-name list names with
# one row for each such site, is let through; every other finding stands.
$dnSites = @{}
foreach ($e in $cErrors) {
    if ($e -cmatch '^(?<f>\S+) line \d+: the registry value "(?<n>[^"]+)" is read under a name without the prefix ') {
        # Windows' shared usbstor cap keeps its Windows name. The Tree
        # and installers carry it through the same helpers as RDC values.
        if ($Matches.n -ceq "MaximumTransferLength" -and (Test-ProgramFile $Matches.f)) { continue }
        if ($null -ne (Get-NotArrivedRow $Matches.n $Matches.f)) { continue }
    } elseif ($e -cmatch '^(?<f>\S+) line (?<l>\d+) \(in (?<fn>[A-Za-z_][A-Za-z0-9_]*)\): (?:the value name .* is not one the check can read|[A-Za-z_][A-Za-z0-9_]*, which takes a registry value name, is named other than in a call)') {
        $k = "$($Matches.f.ToLowerInvariant())|$($Matches.fn)"
        if (-not $dnSites.ContainsKey($k)) { $dnSites[$k] = @{ File = $Matches.f; Function = $Matches.fn; Errors = @() } }
        if ($dnSites[$k].Errors -cnotcontains $e) { $dnSites[$k].Errors += $e }
        continue
    }
    $failures.Add($e)
}
foreach ($k in $dnSites.Keys) {
    $s = $dnSites[$k]
    $rows = @(if ($dn.ByKey.ContainsKey($k)) { $dn.ByKey[$k] })
    foreach ($row in $rows) { $row.Matched = $true }
    # No row, or a driver's site (its rows refused below): the findings stand.
    if ($rows.Count -eq 0 -or -not (Test-ProgramFile $s.File)) { foreach ($e in $s.Errors) { $failures.Add($e) }; continue }
    if ($rows.Count -ne $s.Errors.Count) {
        foreach ($e in $s.Errors) { $failures.Add($e) }
        $failures.Add("${dataNamesRel}: $($s.File), $($s.Function): $($rows.Count) row(s) (line $(@($rows | ForEach-Object { $_.Line }) -join ', ')) for $($s.Errors.Count) site(s) whose value name the check cannot read; a site is listed by a row of its own.")
    }
}
foreach ($row in $dn.Rows) {
    $at = "$dataNamesRel line $($row.Line)"
    if (-not (Test-ProgramFile $row.File)) {
        $failures.Add("${at}: $($row.File) is no user-mode program's source ($programRel). A driver's value names are read by the check, never listed.")
    } elseif (-not $row.Matched) {
        $failures.Add("${at}: $($row.File) has no function $($row.Function) with a value name the check cannot read. A row that matches no site is stale; remove it.")
    }
}

# What the drivers of the tree write and read, for the programs' names.
$anyDriverWrites = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
foreach ($d in $drivers.Values) {
    foreach ($n in $d.RegNames) { [void]$anyDriverWrites.Add($n) }
    foreach ($p in $d.Paths) {
        foreach ($n in $p.Names) { [void]$anyDriverWrites.Add($n) }
        foreach ($n in $p.MonitorNames) { [void]$anyDriverWrites.Add($n) }
    }
}
# A value a driver writes itself (a self-written row of the exemption list,
# held to the write below): a program reading it reads what the driver
# wrote, as the Tree reads the port switchover's record.
$selfWritten = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
$testInputs = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
foreach ($row in $ex.Rows) {
    if ($row.Kind -eq "self-written") { [void]$selfWritten.Add($row.Name) }
    if ($row.Kind -eq "test-build") { [void]$testInputs.Add($row.Name) }
}
$driverReads = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
foreach ($r in $reads) {
    if (-not (Test-ProgramFile $r.File) -and $null -ne (Get-DriverDir $r.File)) { [void]$driverReads.Add($r.Name) }
}

$docs = $docText.ToString()
$checked = @{}
foreach ($r in $reads) {
    if (Test-ProgramFile $r.File) {
        $key = if ($na.ByName.ContainsKey($r.Name) -and $na.ByName[$r.Name].Part -eq "install record") { "program|$($r.Name)|$($r.File)" } else { "program|$($r.Name)" }
        if ($checked.ContainsKey($key)) { continue }
        $checked[$key] = $true
        $at = "$($r.File) line $($r.Line)"
        $naRow = Get-NotArrivedRow $r.Name $r.File
        if ($null -ne $naRow) {
            # A part not yet arrived: let through while no driver of the
            # tree installs it; once one does, the row has done its work.
            if (-not $anyDriverWrites.Contains($r.Name)) { continue }
            $failures.Add("$notArrivedRel line $($naRow.Line): $($r.Name), named at $at, is written by a driver's installation file in the tree: its part has arrived, so the row is stale; remove it, and the name is then held to the rule of every setting.")
        }
        $progWrites =@($writes | Where-Object { $_.Name -ieq $r.Name -and (Test-ProgramFile $_.File) }).Count -gt 0
        # A value one program writes for another to read (design record 0017,
        # section 3.9, Q13; roadmap question 706): the installer writes the
        # mark service's two values and the service reads them. Two programs
        # of different rows of programs.list, one writing it and the other
        # reading it; no driver need take part.
        $writers = @($writes | Where-Object { $_.Name -ieq $r.Name } | ForEach-Object { Get-ProgramOf $_.File } | Where-Object { $null -ne $_ } | Sort-Object -Unique)
        $readers = @($flowReads | Where-Object { $_.Name -ieq $r.Name } | ForEach-Object { Get-ProgramOf $_.File } | Where-Object { $null -ne $_ } | Sort-Object -Unique)
        $between = $false
        foreach ($w in $writers) { foreach ($q in $readers) { if ($w -ne $q) { $between = $true } } }
        # A diagnostic reader can report test inputs the driver exemption
        # already proves, even though no release INF writes them.
        if (-not $anyDriverWrites.Contains($r.Name) -and -not $selfWritten.Contains($r.Name) -and -not $testInputs.Contains($r.Name) -and -not ($progWrites -and $driverReads.Contains($r.Name)) -and -not $between) {
            $why = if ($progWrites) { "it writes it, but neither a driver in the tree nor another program reads it" } else { "and no program writes it" }
            $failures.Add("$($r.Name), named at $at by a user-mode program ($programRel), is written by no driver's installation file in the tree, $why.")
        }
        if (-not (Test-Documented $docs $r.Name)) {
            $failures.Add("$($r.Name), named at $at by a user-mode program, is not documented in docs\using\.")
        }
        continue
    }
    $driver = Get-DriverDir $r.File
    $key = "$driver|$($r.Name)"
    if ($checked.ContainsKey($key)) { continue }
    $checked[$key] = $true
    $at = "$($r.File) line $($r.Line)"
    $row = $null
    if ($null -ne $driver) {
        $k = "$driver|$($r.Name.ToLowerInvariant())"
        if ($ex.ByKey.ContainsKey($k)) { $row = $ex.ByKey[$k]; $row.Matched = $true }
    }
    if ($null -eq $driver -and $null -ne (Get-NotArrivedRow $r.Name $r.File)) {
        # A header in src\include of a part not yet arrived, outside every
        # driver: let through, as a program's name is.
        continue
    }
    if ($null -eq $driver) {
        $failures.Add("$($r.Name), read at $at, belongs to no driver: no folder from its own up to src\ holds an installation file (.inf or .reg) to write it.")
    } elseif ($null -ne $row -and ($row.Kind -eq "self-written" -or $row.Kind -eq "test-build" -or $row.Kind -eq "host-answered" -or $row.Kind -eq "program-written" -or $row.Kind -eq "other-driver")) {
        # Exempt from being written by the installation; the row itself is
        # held to its evidence below.
    } else {
        $d = $drivers[$driver]
        $lk = $r.Name.ToLowerInvariant()
        $hint = ""
        foreach ($p in $d.Paths) { if ($hint -eq "" -and $p.Elsewhere.ContainsKey($lk)) { $hint = " It is written under $($p.Elsewhere[$lk]) in $($p.Inf), which is not a key the driver reads its settings from." } }
        if ($hint -eq "" -and $d.RegElsewhere.ContainsKey($lk)) { $hint = " It is written under $($d.RegElsewhere[$lk]), which is not a key the driver reads its settings from." }
        if (-not $d.RegNames.Contains($r.Name)) {
            $required = if ($null -ne $row) { $row.Targets } else { $allTargets }
            $considered = @($d.Paths | Where-Object { $required -contains $_.Target })
            $writing = @($d.Paths | Where-Object { $_.Names.Contains($r.Name) })
            if ($writing.Count -eq 0) {
                $failures.Add("$($r.Name), read at $at, is written by no installation file of its driver ($driver\, an INF AddReg row an install reaches, under a key the driver reads its settings from, or a .reg value under HKLM\$machineKey or its own service's Parameters key).$hint")
            } elseif ($considered.Count -eq 0) {
                $failures.Add("$($r.Name), read at ${at}: $exemptionRel line $($row.Line) names targets ($($row.Targets -join ', ')) that no INF of $driver\ installs on.")
            } else {
                # Each target on its own; on one target, the ways the
                # driver's INFs install there together, since a folder may
                # hold an INF for each device its binary serves.
                # On x86 and amd64, each Windows version at which the models
                # section taken can change on its own (Get-InfWrites, Os).
                $nt5Only = if ($null -ne $row -and $row.ContainsKey("Nt5Only")) { @($row.Nt5Only) } else { @() }
                foreach ($tg in $allTargets) {
                    $onTarget = @($considered | Where-Object { $_.Target -eq $tg })
                    $oses = @($onTarget | ForEach-Object { $_.Os } | Where-Object { $null -ne $_ } | Sort-Object -Unique)
                    if ($oses.Count -eq 0) { $oses = @("") }
                    foreach ($os in $oses) {
                        # A target narrowed to NT 5.x (-nt5): the ways of NT
                        # 6.0 and later are not held to it.
                        if ($nt5Only -contains $tg -and $os -cmatch '^NT (\d+)\.' -and [int]$Matches[1] -ge 6) { continue }
                        $on = @($onTarget | Where-Object { $null -eq $_.Os -or $os -eq "" -or $_.Os -eq $os })
                        if ($on.Count -eq 0) { continue }
                        if (@($on | Where-Object { $_.Names.Contains($r.Name) }).Count -gt 0) { continue }
                        $where = if ($os -eq "") { $tg } else { "$tg ($os)" }
                        $ways = (@($on | ForEach-Object { "$($_.Inf) $($_.Label)" }) -join ", ")
                        $failures.Add("$($r.Name), read at $at, is not written on ${where}: no way its driver's INFs install there ($ways) reaches an AddReg row that writes it under a key the driver reads its settings from. Write it there, or, if it is read on some targets only, say so in $exemptionRel.$hint")
                    }
                }
            }
        }
    }
    if (($null -eq $row -or -not $row.TestDoc) -and -not (Test-Documented $docs $r.Name)) {
        $failures.Add("$($r.Name), read at $at, is not documented in docs\using\.")
    }
}

# Each exemption is held to its evidence: a read it stands for, its page,
# and for a value the driver writes itself, the write.
foreach ($row in $ex.Rows) {
    $at = "$exemptionRel line $($row.Line)"
    if (-not $row.Matched) {
        $failures.Add("${at}: $($row.Name) is read nowhere in $($row.Folder)\. A row that matches no read is stale; remove it.")
        continue
    }
    $page = $row.Docs.ToLowerInvariant()
    if ($row.TestDoc -and -not $docFiles.ContainsKey($page)) {
        $full = Join-Path $Root $row.Docs
        if (Test-Path -LiteralPath $full -PathType Leaf) {
            $docFiles[$page] = [System.IO.File]::ReadAllText($full)
        }
    }
    if (-not $docFiles.ContainsKey($page)) { $failures.Add("${at}: its docs page $($row.Docs) does not exist.") }
    elseif (-not (Test-Documented $docFiles[$page] $row.Name)) { $failures.Add("${at}: its docs page $($row.Docs) does not document $($row.Name).") }
    if ($row.Kind -eq "test-build") {
        # Read in the test build alone: every read the name flow finds is in
        # code the qemu flavour alone compiles, or reached only through such
        # code; every spelling of the name is in such code or handed whole to
        # a reader the flow follows; and the macro that makes the flavour is
        # defined by the folder's sources for that flavour alone.
        $folder = $row.Folder.ToLowerInvariant()
        $mine = @($flowReads | Where-Object { $_.Name -ieq $row.Name -and (Get-DriverDir $_.File) -eq $folder })
        if ($mine.Count -eq 0) { $failures.Add("${at}: $($row.Name) reaches no registry read the check follows, so that it is read in the test build alone cannot be shown.") }
        foreach ($m in @($mine | Where-Object { -not $_.Qemu })) { $failures.Add("${at}: $($row.Name) is read at $($m.File) line $($m.Line) by a way that does not pass through code compiled in the qemu flavour alone (a QEMU flavour conditional), so the release build can read it too.") }
        foreach ($s in @($spellings | Where-Object { $_.Name -ieq $row.Name -and -not $_.Qemu -and (Get-DriverDir $_.File) -eq $folder })) { $failures.Add("${at}: $($row.Name) is spelt at $($s.File) line $($s.Line) outside code compiled in the qemu flavour alone, and is not handed whole to a reader the check follows, so it could be read where the check cannot see.") }
        $buildFolder = $row.Folder
        if ($null -ne $row.BuildSubdir) {
            $buildFolder = "$folder/$($row.BuildSubdir)"
            foreach ($r in @($reads | Where-Object { $_.Name -ieq $row.Name -and (Get-DriverDir $_.File) -eq $folder })) {
                if (-not $r.File.StartsWith("$buildFolder/", [StringComparison]::OrdinalIgnoreCase)) {
                    $failures.Add("$($at): $($row.Name) is used at $($r.File) line $($r.Line), outside $buildFolder.")
                }
            }
        }
        $flavour = Test-FlavourSources $Root $buildFolder
        if ($null -ne $flavour) { $failures.Add("${at}: $flavour") }
        if ($markerDefined) { $failures.Add("${at}: a C source or header defines a QEMU flavour macro, so code under it is not the qemu flavour's alone.") }
    }
    if ($row.Kind -eq "host-answered") {
        # Answered by the host from the machine, never read from the
        # registry: no registry read the name flow follows is handed the
        # name anywhere in the folder, and every spelling of it there is in
        # the one source file the row names.
        $folder = $row.Folder.ToLowerInvariant()
        foreach ($m in @($flowReads | Where-Object { $_.Name -ieq $row.Name -and (Get-DriverDir $_.File) -eq $folder })) { $failures.Add("${at}: $($row.Name) is handed to a registry read at $($m.File) line $($m.Line), so it is a setting the driver reads; its installation file writes it.") }
        foreach ($s in @($reads | Where-Object { $_.Name -ieq $row.Name -and (Get-DriverDir $_.File) -eq $folder -and $_.File -ine $row.Source })) { $failures.Add("${at}: $($row.Name) is spelt at $($s.File) line $($s.Line), outside $($row.Source), the one file the row lets answer it.") }
    }
    if ($row.Kind -eq "self-written") {
        $src = @($writes | Where-Object { $_.File -ieq $row.Source -and $_.Name -ieq $row.Name })
        if ($row.Name -cmatch "^$ntInitRecords$") {
            foreach ($m in @($src | Where-Object { -not $_.Qemu })) {
                $failures.Add("${at}: $($row.Name) is written outside the QEMU flavour at $($m.File) line $($m.Line).")
            }
        }
        if ($src.Count -eq 0) {
            $failures.Add("${at}: $($row.Source) does not write $($row.Name): no call there hands that name to a registry write function (ZwSetValueKey and the others), directly or through a function of the driver's own. A value the driver does not write itself is written by its installation file.")
        }
    }
    if ($row.Kind -eq "program-written") {
        # Written by a user-mode program the driver answers (an ask the
        # installer or the Tree makes): the source file is a program's, and
        # it writes the value.
        if (-not (Test-ProgramFile $row.Source)) {
            $failures.Add("${at}: $($row.Source) is not a user-mode program's source ($programRel).")
        } elseif (@($writes | Where-Object { $_.File -ieq $row.Source -and $_.Name -ieq $row.Name }).Count -eq 0) {
            $failures.Add("${at}: $($row.Source) does not write $($row.Name): no call there hands that name to a registry write function (RegSetValueEx and the others). A value no program writes is written by the driver's installation file.")
        }
    }
    if ($row.Kind -eq "other-driver") {
        # Another driver's setting, read here too: that driver's
        # installation file writes it.
        $other = $row.Source.ToLowerInvariant()
        $od = if ($drivers.ContainsKey($other)) { $drivers[$other] } else { $null }
        if ($null -eq $od) {
            $failures.Add("${at}: $($row.Source) is no driver's folder: it holds no installation file the check reads.")
        } elseif (-not $od.RegNames.Contains($row.Name) -and @($od.Paths | Where-Object { $_.Names.Contains($row.Name) }).Count -eq 0) {
            $failures.Add("${at}: no installation file of $($row.Source)\ writes $($row.Name), so it is not that driver's setting.")
        }
    }
}

# A not-arrived row no program's read (or src\include's) matched is stale.
foreach ($row in $na.Rows) {
    if (-not $row.Matched) {
        $failures.Add("$notArrivedRel line $($row.Line): $($row.Name) is read nowhere in the user-mode programs' source ($programRel) or in src\include outside every driver. A row that matches no read is stale; remove it.")
    }
}

if ($failures.Count -gt 0) {
    Write-Err "settings check:"
    foreach ($f in ($failures | Select-Object -Unique)) { Write-Host "  $f" }
    exit 1
}
$names = @($reads | ForEach-Object { $_.Name } | Where-Object { -not $na.ByName.ContainsKey($_) } | Sort-Object -Unique -CaseSensitive)
Write-Host ("settings: {0} names of parts not arrived, listed in {1}; {2} sites whose value names are data, listed in {3}" -f $na.Rows.Count, $notArrivedRel, $dn.Rows.Count, $dataNamesRel)
if ($names.Count -eq 0) {
    Write-Ok "settings check: no setting is read in src\, nothing to check"
} else {
    Write-Ok ("settings check: {0} settings, each written by its driver's installation file or listed as written by the driver itself, and documented" -f $names.Count)
}
exit 0
