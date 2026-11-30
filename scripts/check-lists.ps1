# check-lists.ps1 - the roadmap's ticked list and task numbers, numbered
# documents and the status lint.
#
# The roadmap is two files: docs/roadmap.md, release 1 (with its Superseded
# section), and docs/roadmap-release-2.md, the tasks of release 2 and later.
# Both are read here; the task numbers (item 1) are held across the two.
#
# The check and lint cover four things:
#
# 1. The ticked list. The roadmap marks a finished task "- [x] N.M" (in either
#    file). Every sentence in docs/roadmap.md and AGENTS.md of the form "Tasks a, b and c are
#    ticked" (a list of two or more, or "No task is ticked yet") must name
#    exactly those tasks, in numeric order, joined "a, b and c". A sentence
#    whose "are ticked" is followed by more words ("... are ticked on recorded
#    emulator readings") speaks of a part of them and is left alone. -Check (the
#    default) reports a stale sentence with what it should read and exits 1;
#    -Fix rewrites it in place and keeps the CRLF line ends. No "begun" list is
#    written (it cannot be derived), but a sentence "Tasks ... are begun" or
#    "Begun tasks include ..." that names a ticked task is reported by -Check.
# 2. The task numbers. Every task line "- [ ] N.M" or "- [x] N.M" is in the two
#    files once, with no other file's or line's number twice; each phase's
#    numbers run from N.1 to its last without a gap (a task missing); and a
#    reading task "- [ ] N.M-R" follows its task N.M (or another reading task
#    of it) directly, in the same file. -Check reports each fault and exits 1.
# 3. Numbered documents. Within each of docs/issues and docs/design, each
#    four-digit Markdown filename prefix is used only once.
# 4. The status lint (-Lint). A line that calls a question open ("Adopted for
#    the work, open to the maintainers", "Stays the maintainers'", "proposed,
#    not decided") is reported when it is in the same line as, or in the entry
#    of, an Open question that the roadmap marks decided (a line of its entry
#    holds "Decided" or "Answered"); and a "(proposed; roadmap question N)" in
#    any Markdown file is reported when question N is so marked. Text inside
#    double quotes is skipped. Warnings only, exit 0, unless -Strict, which
#    exits 1 when there is one.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-lists.ps1
#       [-Root <tree>] [-Check | -Fix | -Lint [-Strict] | -SelfTest]
#
# The self-test cases run on every invocation, before anything is read; if one
# gives the wrong answer nothing is checked and the exit is 1. -SelfTest runs
# them alone.

[CmdletBinding()]
param(
    [string]$Root = "",
    [switch]$Check,
    [switch]$Fix,
    [switch]$Lint,
    [switch]$Strict,
    [switch]$SelfTest
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
if ($Root -eq "") { $Root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "..")).Path }

$Roadmap = "docs/roadmap.md"
$Roadmap2 = "docs/roadmap-release-2.md"
$SummaryFiles = @($Roadmap, "AGENTS.md")
$Num = '\d+(?:\.\d+)+'
$List = "$Num(?:, $Num)*(?: and $Num)?"
# "are ticked" must end the sentence: a list qualified ("... are ticked on recorded
# readings", on the same line or the next) speaks of a part of the ticked tasks.
$Item = "(?:$Num to $Num|$Num)"
$Items = "$Item(?:, $Item)*(?: and $Item)?"
$TickedRe = New-Object System.Text.RegularExpressions.Regex(("(?<![A-Za-z])(Tasks|tasks) ($Items) are ticked(?=[.;:!?)]|\s*\z)|(?<![A-Za-z])No task is ticked yet").Replace(' ', '\s+'))
$BegunRe = New-Object System.Text.RegularExpressions.Regex("(?<![A-Za-z])(?:[Tt]asks ($Items) are begun|Begun tasks include ($Items))")
$TaskLineRe = New-Object System.Text.RegularExpressions.Regex("(?m)^- \[[ xX]\] (\d+)\.(\d+)(-R)?(?=\s)")
$DoneRe = New-Object System.Text.RegularExpressions.Regex("(?m)^- \[[xX]\] ($Num)(?![\d.])")
$Phrases = @("Adopted for the work, open to the maintainers", "Stays the maintainers'", "proposed, not decided")
$ReferenceRe = New-Object System.Text.RegularExpressions.Regex('\(proposed; roadmap question (\d+)\)')
$MarkRe = New-Object System.Text.RegularExpressions.Regex("Decided|Answered")

function Get-Key {
    param([string]$Task)
    $p = $Task.Split(".")
    return ($p | ForEach-Object { "{0:D9}" -f [int]$_ }) -join "."
}

function Get-Ticked {
    # The tasks the roadmap ticks, in numeric order, once each.
    param([string]$Text)
    $seen = @{}
    foreach ($m in $DoneRe.Matches($Text)) { $seen[$m.Groups[1].Value] = $true }
    return @($seen.Keys | Sort-Object { Get-Key $_ })
}

function Join-Tasks {
    param([string[]]$Tasks)
    if ($Tasks.Count -lt 2) { return ($Tasks -join "") }
    return (($Tasks[0..($Tasks.Count - 2)]) -join ", ") + " and " + $Tasks[$Tasks.Count - 1]
}

function Update-Sentences {
    # @{ Text; Faults } : every ticked-list sentence made to name $Tasks; each
    # fault is @{ Line; Found; Wanted }.
    param([string]$Text, [string[]]$Tasks)
    $wanted = Join-Tasks $Tasks
    $faults = New-Object System.Collections.Generic.List[object]
    $ev = {
        param($m)
        $line = ($Text.Substring(0, $m.Index).Split("`n")).Count
        if ($m.Groups[2].Success -and $m.Groups[2].Value -eq $wanted) { return $m.Value }
        $lead = if ($m.Groups[1].Success) { $m.Groups[1].Value } else { "Tasks" }
        $said = "$lead $wanted are ticked"
        $faults.Add(@{ Line = $line; Found = $m.Value; Wanted = $said })
        return $said
    }.GetNewClosure()
    $new = $TickedRe.Replace($Text, [System.Text.RegularExpressions.MatchEvaluator]$ev)
    return @{ Text = $new; Faults = $faults.ToArray() }
}

function Get-NumberFaults {
    # Sorted fault lines for the task numbers of the roadmap's two files
    # ($Text1 docs/roadmap.md, $Text2 docs/roadmap-release-2.md).
    param([string]$Text1, [string]$Text2)
    $out = New-Object System.Collections.Generic.List[string]
    $files = @(@{ Name = $Roadmap; Text = $Text1 }, @{ Name = $Roadmap2; Text = $Text2 })
    $where = @{}
    foreach ($f in $files) {
        $prev = $null
        $prevEnd = 0
        $all = $f.Text.Split("`n")
        foreach ($m in $TaskLineRe.Matches($f.Text)) {
            $line = ($f.Text.Substring(0, $m.Index).Split("`n")).Count
            $key = "$($m.Groups[1].Value).$($m.Groups[2].Value)"
            $isR = $m.Groups[3].Success
            $id = if ($isR) { "$key-R" } else { $key }
            $at = "$($f.Name):$line"
            if ($where.ContainsKey($id)) {
                $out.Add("task $id is listed twice, at $($where[$id]) and at $at")
            } else {
                $where[$id] = $at
            }
            if ($isR) {
                # Directly after: nothing between the task's (or the earlier reading task's) own lines and this one.
                $near = ($null -ne $prev -and $prev.Key -eq $key)
                if ($near) {
                    for ($k = $prevEnd; $k -lt ($line - 1); $k++) {
                        $b = $all[$k].TrimEnd("`r")
                        if ($b.Trim().Length -eq 0 -or ($b[0] -ne " " -and $b[0] -ne "`t")) { $near = $false; break }
                    }
                }
                if (-not $near) {
                    $out.Add("reading task $id at $at does not follow task $key directly in its file")
                }
            } else {
                $prev = @{ Key = $key }
            }
            $prevEnd = $line
        }
    }
    $max = @{}
    foreach ($id in $where.Keys) {
        if ($id.EndsWith("-R")) {
            $base = $id.Substring(0, $id.Length - 2)
            if (-not $where.ContainsKey($base)) { $out.Add("reading task $id at $($where[$id]) has no task $base") }
            continue
        }
        $p = $id.Split(".")
        $ph = [int]$p[0]
        $n = [int]$p[1]
        if (-not $max.ContainsKey($ph) -or $max[$ph] -lt $n) { $max[$ph] = $n }
    }
    foreach ($ph in $max.Keys) {
        for ($n = 1; $n -le $max[$ph]; $n++) {
            if (-not $where.ContainsKey("$ph.$n")) { $out.Add("task $ph.$n is missing (phase $ph runs to $ph.$($max[$ph]))") }
        }
    }
    return @($out | Sort-Object -Unique)
}

function Test-Names {
    param([string]$Task, [string]$Listing)
    foreach ($part in ($Listing -split ", | and ")) {
        if ($part.Contains(" to ")) {
            $b = $part -split " to "
            if ((Get-Key $b[0]) -le (Get-Key $Task) -and (Get-Key $Task) -le (Get-Key $b[1])) { return $true }
        } elseif ($part -eq $Task) { return $true }
    }
    return $false
}

function Get-BegunFaults {
    # Each begun list that names ticked tasks, as @{ Line; Tasks }.
    param([string]$Text, [string[]]$Tasks)
    $out = @()
    foreach ($m in $BegunRe.Matches($Text)) {
        $listing = if ($m.Groups[1].Success) { $m.Groups[1].Value } else { $m.Groups[2].Value }
        $gone = @($Tasks | Where-Object { Test-Names $_ $listing })
        if ($gone.Count -gt 0) {
            $out += @{ Line = ($Text.Substring(0, $m.Index).Split("`n")).Count; Tasks = $gone }
        }
    }
    return $out
}

function Hide-Quoted {
    # The text with every span inside double quotes, line ends included, blanked;
    # the line ends and the columns are kept. A quote after a backslash is no delimiter,
    # inside a span or outside one.
    param([string]$Text)
    return [regex]::Replace($Text, '\\.|"(?:[^"\\]|\\.)*"', { param($m) if ($m.Value.StartsWith('"')) { [regex]::Replace($m.Value, '[^\r\n]', " ") } else { $m.Value } })
}

function Get-Entries {
    # @{ n = @(line numbers) }, and the lines of each, for the Open questions.
    param([string]$Text)
    $found = @{}
    $cur = $null
    $inside = $false
    $i = 0
    foreach ($raw in $Text.Split("`n")) {
        $i++
        $line = $raw.TrimEnd("`r")
        if ($line.StartsWith("## ")) {
            $inside = ($line -eq "## Open questions")
            $cur = $null
        } elseif ($inside) {
            if ($line -match '^(\d+)\. ') {
                $cur = [int]$Matches[1]
                if (-not $found.ContainsKey($cur)) { $found[$cur] = @{} }
            }
            if ($null -ne $cur) { $found[$cur][$i] = $line }
        }
    }
    return $found
}

function Get-LintFindings {
    # Sorted "file:line: what" strings from the roadmap's text and the other
    # documents' @{ path = text }.
    param([string]$RoadmapText, [hashtable]$Others)
    $out = New-Object System.Collections.Generic.List[string]
    $RoadmapText = Hide-Quoted $RoadmapText
    $found = Get-Entries $RoadmapText
    $decided = @{}
    $inEntry = @{}
    foreach ($n in $found.Keys) {
        foreach ($i in $found[$n].Keys) {
            $inEntry[$i] = $n
            if ($MarkRe.IsMatch($found[$n][$i])) { $decided[$n] = $true }
        }
    }
    $i = 0
    foreach ($raw in $RoadmapText.Split("`n")) {
        $i++
        $line = $raw.TrimEnd("`r")
        foreach ($p in $Phrases) {
            if (-not $line.Contains($p)) { continue }
            if ($inEntry.ContainsKey($i) -and $decided.ContainsKey($inEntry[$i])) {
                $out.Add(("{0}|{1:D6}|{2}" -f $Roadmap, $i, "$p, in the entry of question $($inEntry[$i]), which is marked decided"))
            } elseif ($MarkRe.IsMatch($line)) {
                $out.Add(("{0}|{1:D6}|{2}" -f $Roadmap, $i, "$p, in a line marked decided"))
            }
        }
    }
    $docs = @{}
    foreach ($k in $Others.Keys) { $docs[$k] = Hide-Quoted $Others[$k] }
    $docs[$Roadmap] = $RoadmapText
    foreach ($rel in $docs.Keys) {
        $i = 0
        foreach ($raw in $docs[$rel].Split("`n")) {
            $i++
            foreach ($m in $ReferenceRe.Matches($raw.TrimEnd("`r"))) {
                if ($decided.ContainsKey([int]$m.Groups[1].Value)) {
                    $out.Add(("{0}|{1:D6}|{2}" -f $rel, $i, "$($m.Value), but question $($m.Groups[1].Value) is marked decided"))
                }
            }
        }
    }
    return @($out | Sort-Object -Unique | ForEach-Object { $p = $_.Split("|", 3); "{0}:{1}: {2}" -f $p[0], [int]$p[1], $p[2] })
}

# A check whose failure path has not run proves nothing by passing, so its
# cases run on every invocation; they cost milliseconds.
$script:cases = 0
function Assert-SelfTest {
    param([string]$What, [bool]$Condition)
    $script:cases++
    if (-not $Condition) {
        Write-Host "ERROR: lists check self-test failed: $What"
        Write-Host "The check is broken, so a clean run would prove nothing."
        exit 1
    }
}

$cr = "`r`n"
$road = "# R${cr}${cr}- [x] 0.1 a${cr}- [ ] 0.2 b${cr}- [x] 0.10 c${cr}- [x] 0.9 d${cr}- [X] 2.1 e${cr}Text - [x] 5.5 no${cr}  - [x] 6.6 no${cr}"
$tasks = @(Get-Ticked $road)
Assert-SelfTest "ticked tasks in numeric order, once" (($tasks -join " ") -eq "0.1 0.9 0.10 2.1")
Assert-SelfTest "a task ticked mid-line or indented is not counted" (($tasks -notcontains "5.5") -and ($tasks -notcontains "6.6"))
Assert-SelfTest "the list joined" ((Join-Tasks $tasks) -eq "0.1, 0.9, 0.10 and 2.1")
Assert-SelfTest "two joined with and" ((Join-Tasks @("1.1", "2.2")) -eq "1.1 and 2.2")
$good = "A. Tasks 0.1, 0.9, 0.10 and 2.1 are ticked. B$cr"
$r = Update-Sentences $good $tasks
Assert-SelfTest "a right sentence is left" (($r.Text -eq $good) -and ($r.Faults.Count -eq 0))
$right = "Tasks 0.1, 0.9, 0.10 and 2.1 are ticked"
# each: the text, the sentence found, the text as it must be written
$altered = [ordered]@{
    "a task missing"                = @("Tasks 0.1, 0.9 and 0.10 are ticked.", "Tasks 0.1, 0.9 and 0.10 are ticked", "$right.")
    "a task too many"               = @("Tasks 0.1, 0.2, 0.9, 0.10 and 2.1 are ticked.", "Tasks 0.1, 0.2, 0.9, 0.10 and 2.1 are ticked", "$right.")
    "a wrong order"                 = @("Tasks 0.1, 0.10, 0.9 and 2.1 are ticked.", "Tasks 0.1, 0.10, 0.9 and 2.1 are ticked", "$right.")
    "a comma where and belongs"     = @("Tasks 0.1, 0.9, 0.10, 2.1 are ticked.", "Tasks 0.1, 0.9, 0.10, 2.1 are ticked", "$right.")
    "a lower-case sentence"         = @("x; tasks 0.1 and 0.9 are ticked.", "tasks 0.1 and 0.9 are ticked", "x; tasks 0.1, 0.9, 0.10 and 2.1 are ticked.")
    "a sentence before a semicolon" = @("Tasks 0.1 and 2.1 are ticked; more.", "Tasks 0.1 and 2.1 are ticked", "$right; more.")
    "a range in the list"           = @("Tasks 0.1 to 0.9, 0.10 and 2.1 are ticked.", "Tasks 0.1 to 0.9, 0.10 and 2.1 are ticked", "$right.")
    "a wrapped list"                = @("Tasks 0.1 and${cr}2.1 are ticked.", "Tasks 0.1 and${cr}2.1 are ticked", "$right.")
    "no task is ticked yet"         = @("No task is ticked yet; a task begun.", "No task is ticked yet", "$right; a task begun.")
}
foreach ($what in $altered.Keys) {
    $a = $altered[$what]
    $r = Update-Sentences $a[0] $tasks
    $again = Update-Sentences $r.Text $tasks
    Assert-SelfTest "$what is caught, with the sentence found and the one wanted, and fixed as written" (($r.Text -eq $a[2]) -and ($r.Faults.Count -eq 1) -and ($r.Faults[0].Line -eq 1) -and ($r.Faults[0].Found -eq $a[1]) -and $a[2].Contains($r.Faults[0].Wanted) -and ($again.Faults.Count -eq 0))
}
$r = Update-Sentences "a${cr}Tasks 0.1 and 2.1 are ticked.${cr}b${cr}" $tasks
Assert-SelfTest "the CRLF kept" ($r.Text -eq "a${cr}Tasks 0.1, 0.9, 0.10 and 2.1 are ticked.${cr}b${cr}")
Assert-SelfTest "the line reported" ($r.Faults[0].Line -eq 2)
$left = [ordered]@{
    "a qualifier on the next line" = "Tasks 0.1 and 2.1 are ticked${cr}on readings."
    "a qualifier after a tab" = "Tasks 0.1 and 2.1 are ticked`ton readings."
    "a qualified list"      = "Tasks 0.1 and 2.1 are ticked on readings."
    "a task ticked in prose" = "task 0.1 is ticked."
    "a list with a bracket" = "Tasks 0.1 and 2.1 are ticked (x)."
}
foreach ($what in $left.Keys) {
    $r = Update-Sentences $left[$what] $tasks
    Assert-SelfTest "$what is left" (($r.Text -eq $left[$what]) -and ($r.Faults.Count -eq 0))
}
$n1 = "- [x] 1.1 a${cr}- [ ] 1.1-R b${cr}- [ ] 1.2 c${cr}- [ ] 2.1 d${cr}"
$n2 = "- [ ] 1.3 e${cr}- [ ] 2.2 f${cr}- [ ] 2.2-R g${cr}"
Assert-SelfTest "task numbers across two files, readings after their tasks, are clean" (@(Get-NumberFaults $n1 $n2).Count -eq 0)
$got = @(Get-NumberFaults $n1 ($n2 + "- [ ] 1.2 again${cr}"))
Assert-SelfTest "a number in both files is a fault naming both places" (($got.Count -eq 1) -and ($got[0] -eq "task 1.2 is listed twice, at docs/roadmap.md:3 and at docs/roadmap-release-2.md:4"))
$got = @(Get-NumberFaults ($n1 + "- [ ] 2.1 twice${cr}") $n2)
Assert-SelfTest "a number twice in one file is a fault" (($got.Count -eq 1) -and ($got[0] -like "task 2.1 is listed twice, at docs/roadmap.md:4 and at docs/roadmap.md:5"))
$got = @(Get-NumberFaults "- [ ] 1.1 a${cr}- [ ] 1.3 c${cr}" "")
Assert-SelfTest "a number missing from a phase is a fault" (($got.Count -eq 1) -and ($got[0] -eq "task 1.2 is missing (phase 1 runs to 1.3)"))
$got = @(Get-NumberFaults "- [ ] 1.1 a${cr}- [ ] 1.2 b${cr}- [ ] 1.1-R c${cr}" "")
Assert-SelfTest "a reading task with a heading between it and its task is a fault" (@(Get-NumberFaults "- [ ] 1.1 a${cr}${cr}## Phase 2${cr}${cr}- [ ] 1.1-R c${cr}" "" | Where-Object { $_ -like "reading task 1.1-R at docs/roadmap.md:5 does not follow task 1.1 directly*" }).Count -eq 1)
Assert-SelfTest "a reading task with a whitespace-only line between it and its task is a fault" (@(Get-NumberFaults "- [ ] 1.1 a${cr}  ${cr}- [ ] 1.1-R c${cr}" "" | Where-Object { $_ -like "reading task 1.1-R at docs/roadmap.md:3 does not follow task 1.1 directly*" }).Count -eq 1)
Assert-SelfTest "a reading task after the task's indented lines is clean" (@(Get-NumberFaults "- [ ] 1.1 a${cr}  - more${cr}  and more${cr}- [ ] 1.1-R b${cr}  - its own${cr}- [ ] 1.2 c${cr}" "").Count -eq 0)
Assert-SelfTest "a reading task not after its task is a fault" (($got.Count -eq 1) -and ($got[0] -like "reading task 1.1-R at docs/roadmap.md:3 does not follow task 1.1 directly*"))
$got = @(Get-NumberFaults "- [ ] 1.1 a${cr}- [ ] 1.2-R c${cr}" "")
Assert-SelfTest "a reading task with no task is a fault" (@($got | Where-Object { $_ -like "reading task 1.2-R at docs/roadmap.md:2 has no task 1.2" }).Count -eq 1)
$got = @(Get-NumberFaults "- [x] 1.1 a${cr}" "- [ ] 1.1-R b${cr}")
Assert-SelfTest "a reading task in the other file than its task is a fault" (@($got | Where-Object { $_ -like "reading task 1.1-R*does not follow task 1.1 directly*" }).Count -eq 1)
Assert-SelfTest "an indented or mid-line task is no task line" (@(Get-NumberFaults "- [ ] 1.1 a${cr}  - [ ] 1.5 b${cr}x - [ ] 1.6 c${cr}" "").Count -eq 0)
$b = @(Get-BegunFaults "x Tasks 0.5 to 0.9 and 3.1 are begun." $tasks)
Assert-SelfTest "a begun list naming a ticked task" (($b.Count -eq 1) -and ($b[0].Line -eq 1) -and ($b[0].Tasks -join " ") -eq "0.9")
$b = @(Get-BegunFaults "Begun tasks include 2.1, 3.4 and 6.1," $tasks)
Assert-SelfTest "a begun list in the other form" (($b.Count -eq 1) -and ($b[0].Tasks -join " ") -eq "2.1")
$b = @(Get-BegunFaults "Begun tasks include 2.1 to 2.3." @("2.2"))
Assert-SelfTest "a begun list in the other form with a range" (($b.Count -eq 1) -and ($b[0].Line -eq 1) -and ($b[0].Tasks -join " ") -eq "2.2")
Assert-SelfTest "a begun list clear of them" (@(Get-BegunFaults "Tasks 0.2 to 0.8 and 3.1 are begun." $tasks).Count -eq 0)
$q = "## Open questions${cr}${cr}1. **One.** Answered: `"x`".${cr}" +
     "   - Adopted for the work, open to the maintainers: (a).${cr}" +
     "2. **Two.** Open.${cr}   - Adopted for the work, open to the maintainers: (b).${cr}" +
     "3. **Three.** Stays the maintainers' call; Decided: yes.${cr}" +
     "4. **Four.** Open; proposed, not decided.${cr}" +
     "5. **Five.** Open; `"Adopted for the work, open to the maintainers`" quoted; Answered in part.${cr}" +
     "6. **Six.** Open. (proposed; roadmap question 1)${cr}" +
     "## Next${cr}7. Decided; proposed, not decided.${cr}"
$got = @(Get-LintFindings $q @{})
Assert-SelfTest "a phrase in a decided entry" ($got -contains "docs/roadmap.md:4: Adopted for the work, open to the maintainers, in the entry of question 1, which is marked decided")
Assert-SelfTest "a phrase in an open entry is left" (-not ($got | Where-Object { $_ -match "^docs/roadmap.md:(6|8):" }))
Assert-SelfTest "a phrase beside Decided" (@($got | Where-Object { $_ -match "^docs/roadmap.md:7:" }).Count -ge 1)
Assert-SelfTest "a quoted phrase is skipped" (-not ($got | Where-Object { $_ -match "^docs/roadmap.md:9:" }))
Assert-SelfTest "a phrase beside Decided outside the questions" (@($got | Where-Object { $_ -match "^docs/roadmap.md:12:" }).Count -eq 1)
Assert-SelfTest "a reference to a decided question" (@($got | Where-Object { $_ -match "^docs/roadmap.md:10:" }).Count -eq 1)
$got = @(Get-LintFindings $q @{ "docs/d.md" = "(proposed; roadmap question 3)" })
Assert-SelfTest "a reference in another file" (@($got | Where-Object { $_ -match "^docs/d.md:1:" }).Count -eq 1)
$qq = "## Open questions${cr}${cr}1. **One.** Open; the maintainers' `"Decided`" is quoted.${cr}   - proposed, not decided; (proposed; roadmap question 1)${cr}"
Assert-SelfTest "a quoted Decided does not decide an entry" (@(Get-LintFindings $qq @{ "d.md" = "(proposed; roadmap question 1)" }).Count -eq 0)
$qm = "## Open questions${cr}${cr}1. **One.** Open; he said `"first${cr}Decided: yes${cr}last`" and stopped.${cr}   - proposed, not decided; (proposed; roadmap question 1)${cr}"
Assert-SelfTest "a quoted Decided over several lines does not decide an entry" (@(Get-LintFindings $qm @{ "d.md" = "(proposed; roadmap question 1)" }).Count -eq 0)
$qp = "## Open questions${cr}${cr}1. **One.** Answered; `"Stays the maintainers' call, see${cr}(proposed; roadmap question 1)`" quoted.${cr}"
Assert-SelfTest "a phrase and a reference quoted over several lines are skipped" (@(Get-LintFindings $qp @{ "d.md" = "`"x${cr}(proposed; roadmap question 1)`"" }).Count -eq 0)
$qe = "## Open questions${cr}${cr}1. **One.** Open; `"first \`"Decided\`" last`" said.${cr}   - proposed, not decided; (proposed; roadmap question 1)${cr}"
Assert-SelfTest "a quote escaped inside a quotation does not end it" (@(Get-LintFindings $qe @{ "d.md" = "(proposed; roadmap question 1)" }).Count -eq 0)
$qs = "## Open questions${cr}${cr}1. **One.** Open; \`"Decided\`" is no quotation, but `"Answered`" is.${cr}   - proposed, not decided.${cr}"
Assert-SelfTest "an escaped quote outside a quotation opens none" ((@(Get-LintFindings $qs @{}) -join "|").StartsWith("docs/roadmap.md:4:"))
$got = @(Get-LintFindings $q @{ "d.md" = "(proposed; roadmap question 2)" })
Assert-SelfTest "a reference to an open question is left" (-not ($got | Where-Object { $_ -match "^d.md:" }))

if ($SelfTest) {
    Write-Host "OK: lists check self-test: $($script:cases) cases"
    exit 0
}

function Read-Ascii {
    param([string]$Rel)
    $path = Join-Path $Root $Rel
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        Write-Host "ERROR: lists check: $Rel cannot be read"
        exit 1
    }
    return [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($path))
}

$road = Read-Ascii $Roadmap
$road2 = Read-Ascii $Roadmap2
if ($Lint) {
    $docs = @{}
    foreach ($rel in @(& git -C $Root ls-files "*.md")) {
        if ($rel -ne $Roadmap -and $rel -ne $Roadmap2 -and (Test-Path -LiteralPath (Join-Path $Root $rel) -PathType Leaf)) { $docs[$rel] = Read-Ascii $rel }
    }
    $docs[$Roadmap2] = $road2
    $found = @(Get-LintFindings $road $docs)
    foreach ($f in $found) { Write-Host "WARNING: $f" }
    $bad = $Strict -and $found.Count -gt 0
    Write-Host ("{0}: lists lint: {1} findings" -f $(if ($bad) { "ERROR" } else { "OK" }), $found.Count)
    if ($bad) { exit 1 }
    exit 0
}

$tasks = @(Get-Ticked ($road + "`n" + $road2))
if ($tasks.Count -lt 2) {
    Write-Host "ERROR: lists check: $($tasks.Count) ticked tasks in $Roadmap and $Roadmap2; the sentence needs two or more."
    exit 1
}
$bad = 0
if (-not $Fix) {
    foreach ($f in @(Get-NumberFaults $road $road2)) {
        Write-Host "ERROR: lists check: $f"
        $bad++
    }
    foreach ($dir in @("docs/issues", "docs/design")) {
        $path = Join-Path $Root $dir
        if (-not (Test-Path -LiteralPath $path -PathType Container)) { continue }
        $numbers = Get-ChildItem -LiteralPath $path -File -Filter "*.md" |
            Where-Object { $_.Name -match '^[0-9]{4}' } |
            Group-Object { $_.Name.Substring(0, 4) } |
            Where-Object { $_.Count -gt 1 }
        foreach ($number in $numbers) {
            $files = $number.Group | Sort-Object Name | ForEach-Object { "$dir/$($_.Name)" }
            Write-Host "ERROR: lists check: duplicate number $($number.Name) in $($files -join ', ')"
            $bad++
        }
    }
}
foreach ($rel in $SummaryFiles) {
    $text = if ($rel -ne $Roadmap) { Read-Ascii $rel } else { $road }
    $r = Update-Sentences $text $tasks
    if ($Fix) {
        if ($r.Text -ne $text) {
            [System.IO.File]::WriteAllBytes((Join-Path $Root $rel), [System.Text.Encoding]::ASCII.GetBytes($r.Text))
            Write-Host "fixed ${rel}: $($r.Faults.Count) sentences"
        }
        continue
    }
    foreach ($f in $r.Faults) {
        Write-Host "ERROR: ${rel}:$($f.Line): stale: `"$($f.Found)`" should read `"$($f.Wanted)`""
        $bad++
    }
    foreach ($f in @(Get-BegunFaults $text $tasks)) {
        Write-Host "ERROR: ${rel}:$($f.Line): a begun list names ticked tasks $($f.Tasks -join ', ')"
        $bad++
    }
}
if (-not $Fix -and $bad -eq 0) {
    $nt = @($TaskLineRe.Matches($road + "`n" + $road2) | Where-Object { -not $_.Groups[3].Success }).Count
    Write-Host "OK: lists check: $($tasks.Count) ticked tasks, every summary sentence agrees; $nt task numbers in $Roadmap and $Roadmap2, each once, none missing"
}
if ($bad -gt 0) { exit 1 }
exit 0
