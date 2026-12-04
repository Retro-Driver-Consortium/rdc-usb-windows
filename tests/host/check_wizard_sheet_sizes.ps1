# Check that installer property sheets keep the version 1 dwSize values.
param([string]$Root = (Join-Path $PSScriptRoot "../.."))

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0

function Get-PropertySheetSizeFaults {
    param([string]$Source)

    # Keep line breaks for diagnostics while masking comments and literals.
    $tokens = '(?s)/\*.*?\*/|//[^\r\n]*|"(?:[^"\\]|\\.)*"|''(?:[^''\\]|\\.)*'''
    $code = [regex]::Replace($Source, $tokens, {
        param($Token)
        $Token.Value -creplace '[^\r\n]', ' '
    })

    # Match a function signature and its balanced body, including nested blocks.
    $function = '(?m)^[ \t]*[\w* \t]+[ \t*]\w+\s*\([^;{}]*\)\s*' +
        '\{(?>[^{}]+|(?<brace>\{)|(?<-brace>\}))*(?(brace)(?!))\}'
    $declarator = '(?<variable>\**\s*\w+)\s*(?:\[[^;\]]*\]\s*)*'
    $declaration = '\b(?<alias>LP(?:C)?)?PROPSHEET(?<kind>HEADER|PAGE)[AW]?(?:_V\d+)?\s+' +
        $declarator + '(?:,\s*' + $declarator + ')*(?=[;=,)])'
    foreach ($scope in [regex]::Matches($code, $function)) {
        foreach ($decl in [regex]::Matches($scope.Value, $declaration)) {
            $expected = 'PROPSHEET' + $decl.Groups['kind'].Value + 'A_V1_SIZE'
            foreach ($var in $decl.Groups['variable'].Captures) {
                $name = $var.Value.TrimStart('*').Trim()
                $target = '(?:\b' + $name + '(?:\s*\[[^\]]+\])*|\(\s*\*\s*' + $name + '\s*\))'
                $assignment = $target +
                    '\s*(?:\.|->)\s*dwSize\s*(?<op><<=|>>=|[-+*/%&^|]?=)(?!=)\s*(?<value>[^;]*);'
                $start = $var.Index + $var.Length
                $writes = [regex]::Matches($scope.Value.Substring($start), $assignment)
                if ($writes.Count -eq 0 -and -not $decl.Groups['alias'].Success -and
                    -not $var.Value.StartsWith('*')) {
                    1 + [regex]::Matches($code.Substring(0, $scope.Index + $var.Index), '\n').Count
                }
                foreach ($write in $writes) {
                    if ($write.Groups['op'].Value -cne '=' -or $write.Groups['value'].Value.Trim() -cne $expected) {
                        $offset = $scope.Index + $start + $write.Index
                        1 + [regex]::Matches($code.Substring(0, $offset), '\n').Count
                    }
                }
            }
        }
    }
}

$fixture = @'
static void first(void)
{
    PROPSHEETHEADERA header;
    PROPSHEETPAGEA pages[2];
    header.dwSize = PROPSHEETHEADERA_V1_SIZE;
    if (i) {
        pages[i].dwSize = PROPSHEETPAGEA_V1_SIZE;
    }
    entry.dwSize = sizeof(entry);
}

static void second(void)
{
    PROPSHEETHEADER header, another;
    PROPSHEETPAGE pages[2];
    header.dwSize = PROPSHEETHEADERA_V1_SIZE;
    pages[i].dwSize = PROPSHEETPAGEA_V1_SIZE;
    another.dwSize = PROPSHEETHEADERA_V1_SIZE;
}
'@

if (@(Get-PropertySheetSizeFaults $fixture).Count -ne 0) {
    throw "Property sheet size check rejected the valid fixture"
}
$fields = @(
    @{ Field = 'header.dwSize'; Macro = 'PROPSHEETHEADERA_V1_SIZE'; Other = 'PROPSHEETPAGEA_V1_SIZE'; Expr = 'header'; Declared = '3'; Assigned = '5' },
    @{ Field = 'pages[i].dwSize'; Macro = 'PROPSHEETPAGEA_V1_SIZE'; Other = 'PROPSHEETHEADERA_V1_SIZE'; Expr = 'pages[i]'; Declared = '4'; Assigned = '7' }
)
foreach ($field in $fields) {
    $write = $field.Field + ' = ' + $field.Macro + ';'
    $index = $fixture.IndexOf($write, [StringComparison]::Ordinal)
    $before = $fixture.Substring(0, $index)
    $after = $fixture.Substring($index + $write.Length)
    foreach ($rhs in @("sizeof($($field.Expr))", '48', '0', $field.Other, "$($field.Macro) + 0")) {
        $altered = $before + $field.Field + " = $rhs;" + $after
        if ((@(Get-PropertySheetSizeFaults $altered) -join ',') -cne $field.Assigned) {
            throw "Property sheet size check missed $($field.Field) = $rhs in the altered fixture"
        }
    }
    if ((@(Get-PropertySheetSizeFaults ($before + $after)) -join ',') -cne $field.Declared) {
        throw "Property sheet size check missed the absent $($field.Field) assignment in the altered fixture"
    }
}

$another = $fixture.Replace('another.dwSize = PROPSHEETHEADERA_V1_SIZE;', '')
if ((@(Get-PropertySheetSizeFaults $another) -join ',') -cne '14') {
    throw "Property sheet size check missed the second declarator in the altered fixture"
}

$installer = Join-Path $Root "src\installer"
$files = @(Get-ChildItem -LiteralPath $installer -Recurse -File |
    Where-Object { $_.Extension -in '.c', '.h' })
if ($files.Count -eq 0) { throw "No installer C sources found in $installer" }

$faults = @(foreach ($file in $files) {
    foreach ($line in (Get-PropertySheetSizeFaults ([IO.File]::ReadAllText($file.FullName)))) {
        "$($file.FullName):$($line): use the version 1 size for the property sheet dwSize"
    }
})
if ($faults.Count -ne 0) { throw ($faults -join [Environment]::NewLine) }

Write-Host "OK: installer property sheet sizes and altered header/page fixtures"
