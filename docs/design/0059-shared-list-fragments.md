# 0059 - The shared lists' fragments

**Superseded.** The maintainers decided that branches edit the shared files directly. The rules below describe the earlier workflow.

**Former status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. It decides no roadmap question: the maintainers' instruction to split the shared lists is its whole remit, and the choices below are the form that instruction takes.

**Roadmap:** none; a change of how work is done, for every lane. The maintainers asked for it in these words: "Split shared lists".

## 1. The problem

Nearly every branch adds to the same few files: the roadmap's questions and their notes, a README's status lines, the arrival manifests (`src/*/ARRIVAL.tsv`), the permitted differences (`scripts/arrival-*/permitted-differences.json`) and the installer's drafts (`scripts/arrival-installer/drafts.json`). Two branches that each add a line at the end of one list conflict in git, so a batch of branches is merged by hand, and no branch merges on its own.

## 2. What changes, and what stays

- **Changes.** A lane writes what it adds to a shared list in a fragment of its own: `fragments/<lane>/<the shared file's path>`, `<lane>` its branch's name without `wt/`. A lane adds to and changes only its own fragments, and the batch gathers and deletes them, so two lanes never write the same file and a merge of their branches never conflicts on a list. `scripts/gather-fragments.py` folds the fragments into their shared files in a fixed order (section 4): the batch runs it as a step, commits the result and the fragments' deletion. Every check that reads a shared list reads it with its fragments gathered (section 5), so a lane's branch passes its checks without touching the shared file.
- **Stays.** The shared files keep their form, their place and their readers; after a gather each is the file it would have been had the lanes edited it in turn. An edit of a line already in a shared list (a task line ticked, a question's text changed, a status line reworded) is still an edit of the shared file, as before: fragments add, they do not rewrite, except a manifest's row, which a fragment may replace whole (section 3). The places in `src/installer/rdcu_inst_eng.c` where a lane hooks its step into the installer's engine are code, not a list: a lane edits that file as before, and a conflict there is resolved as before.

## 3. The forms

The form is set by the shared file's extension; each is append-only and keyed so that a fragment never needs another lane's file to read.

- **`.md`, the roadmap and the READMEs.** Blocks, each opened by a directive line: `<!-- question N -->` (a new Open question, placed by number in "## Open questions"), `<!-- note to question N -->` (lines at the end of question N's entry), `<!-- note to task N.M -->` (lines after task N.M's line and its indented lines), `<!-- end of section TITLE -->` (lines at the end of a section) and `<!-- end of list in section TITLE -->` (a new item after the last of that section's first list, as a README's status line). A question number already in the roadmap or in another fragment is refused; so is a note to a question or task the file does not have once.
- **`.tsv`, an arrival manifest.** A manifest with the shared header. A row for a file the shared manifest lists replaces that row (how a lane's changed file gets its new SHA-256); any other row is added after the shared rows. A file two fragments list is refused, and so is a row the shared manifest holds unchanged.
- **`.json`, the permitted differences and the drafts.** An object whose keys are lists of the shared object; their items are added after the shared items. An item already in the list is refused. The shared file must be in the form the arrival scripts write (indent 2, CRLF); every such file in the tree is.

Every fragment is ASCII with CRLF line endings, as every tracked file, and `check-text.ps1` holds it to that like any other.

## 4. The order

Lanes in the ordinal order of their folders' names; in a lane, blocks or rows as written; questions by number wherever they come from. The same fragments always give the same bytes, whatever order the branches were merged in.

## 5. The checks

- `scripts/check-lists.ps1` runs `gather-fragments.py check` when `fragments/` holds a lane's folder: every fragment of every list is gathered in memory, and a refused one fails the check, and so the build. It then reads the roadmap with its fragments gathered; `-Fix` writes the shared file alone.
- `scripts/check-arrival-sha.ps1` and `scripts/refresh-arrival-sha.ps1` read each manifest with its fragments (`arrival-sha.psm1`, `Read-GatheredManifest`, the `.tsv` rule above). The refresh writes a stale row a fragment holds in that fragment, and a stale shared row, on a lane's branch, as a row of that lane's fragment; on any other branch (dev's, a batch's) or with `-Shared`, in the shared manifest as before.
- The arrival scripts (`arrival-wdm`, `arrival-nt`, `arrival-installer`, `check`) read their manifests, permitted differences and drafts through `gather-fragments.py`'s readers. Their writing commands (`make`, `regions --merge`) still write the shared file; `gather-fragments.py split --lane <lane> <file>` then moves what they added into the lane's fragment and puts the shared file back.

## 6. How it is tested

`tests/test-gather-fragments.py` (run by `tests/test-checks.ps1`): the order (questions by number across lanes, notes and rows by lane, the same bytes twice); the refusals (a question number twice, in two fragments or against the roadmap; a bad fragment of each form; a row two lanes give; a layout fault); the commands (`gather` writes and deletes, `check` after it finds nothing, nothing written when one fragment is refused, `split`); and this tree's own lists, each split into two lanes' fragments and gathered again to the file's bytes. `tests/test-checks.ps1` adds the checks' cases: the lists check passing with a lane's question, failing on a number two lanes take and stopping the build, the batch step; the arrival manifest check reading a fragment's row, naming a stale one in its fragment, the refresh writing a lane's row in its fragment and leaving the shared manifest unchanged, two lanes on one file and a header unlike the manifest's refused, and the check after the gather.
