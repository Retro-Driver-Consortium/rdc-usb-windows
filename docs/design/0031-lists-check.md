# 0031 - The lists check: ticked tasks, numbered documents and the status lint

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. The check, its self-tests and its build steps are built; nothing here runs on a guest. No question is raised.

**Roadmap:** none; a build check, as the platform check of record 0025 is.

## 1. What changes

`scripts/check-lists.ps1` is run by `scripts/build.ps1` twice, after the text check: once to check, once as a lint.

**The check** (`-Check`, the default; a failure stops the build). It reads the lines of `docs/roadmap.md` that begin `- [x] N.M` and holds every sentence of the form "Tasks a, b and c are ticked", or "No task is ticked yet", in `docs/roadmap.md` and `AGENTS.md` to exactly those tasks, in numeric order, joined "a, b and c". The sentence may be written with ranges ("0.2 to 0.5"); the check reads them and the rewrite writes the plain list. It reports each stale sentence with its file, line and the sentence it should be. `-Fix` rewrites the sentence in place and keeps the CRLF line ends. A sentence "Tasks ... are begun" or "Begun tasks include ..." that names a ticked task, a range "a to b" included, is reported too. Ticked-task sentences are read across line breaks.

**The lint** (`-Lint`; warnings only). It reports "Adopted for the work, open to the maintainers", "Stays the maintainers'" and "proposed, not decided" on a line that holds Decided or Answered, or in the entry of an Open question of which some line holds Decided or Answered; and "(proposed; roadmap question N)" in any tracked Markdown file when question N is so marked. Text inside double quotes is skipped, over several lines, and a quote after a backslash is no delimiter. The exit is 0 unless `-Strict` is given.

**Numbered documents.** The check holds four-digit Markdown filename prefixes to one file each within `docs/issues` and within `docs/design`. The two directories have independent numbering. Each duplicate is reported with the paths that share the number and stops the build. When two files in one directory share a number, the file that reached `dev` first keeps it. For 0055, the logon-stall issue reached `dev` at `b84957d7` before the webcam issue at `8639326f`, so the webcam issue moved to 0056. The same rule accounts for both renumberings in `75ad283b`: the NT UAS issue reached `dev` at `7ba2ac64` before the Brio issue at `0aa2a0f7`, so the Brio issue moved from 0054 to 0057, and the EHCI storage transport design reached `dev` at `57a1b75e` before the QEMU rig design at `89fcb01c`, so the QEMU rig design moved from 0079 to 0108. The scratch tests check collisions in both directories, including a prefix followed by an underscore, and allow the same number once in each directory.

## 2. What it does not check

- A list whose "are ticked" is not followed by one of `. ; : ! ? )` or the end of the text is a statement about part of the ticked tasks ("... are ticked on recorded emulator readings") and is left alone.
- It does not write or check a list of begun tasks beyond the report above; which tasks are begun cannot be derived.
- It does not check that a ticked task has its tests recorded; that is `AGENTS.md`, "How work is done".
- The lint reads the roadmap's own entries and the cross-file references by number; a phrase on a decided line of another document is not reported.

## 3. Why the lint only warns

Whether a phrase is stale is a judgement: an entry of several parts may be decided in one part while another is still open, and the lint reads the entry as a whole. A stop on it would make a true statement a build failure. The sentence of ticked tasks is derived from the ticked lines, so a mismatch is a fault, and it stops the build. `-Strict` is there for a maintainer who wants the lint to stop it.

## 4. How it is tested

The script runs 49 cases in memory on every invocation before it reads a file; one wrong answer stops it with exit 1. Each altered sentence (a task missing, one too many, a wrong order, a comma where "and" belongs, a lower-case sentence, a sentence before a semicolon, "No task is ticked yet") is held to its exact rewrite, and the qualified lists, the begun lists, the quotations and the references have cases of their own. `tests/test-checks.ps1` adds cases on scratch trees: a stale sentence in the roadmap or `AGENTS.md` stops the build before any folder is built, `-Fix` rewrites it with CRLF kept, a begun list naming a ticked task fails, duplicate numbered documents within either directory fail (including a prefix followed by an underscore), and the lint warns with exit 0 and fails under `-Strict`.
