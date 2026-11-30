# The 98/ME frame-chain measure of rdcuxhci.sys: check-stack.py

The check of design record 0060, step W8, with self-test cases that must pass before anything is read. Host-only; not visible in a guest: no driver code changed, so no image differs in its behaviour, and a guest cannot show a script.

## What was added

One check under `scripts/`, run on its own, whose self-test cases prove it catches what it must:

- `check-stack.py` - the frame-chain measure of `rdcuxhci.sys` (design record 0060, section 9, question 1414). It reads the MSVC 6.0 `/FAs` (or `/FAc`) listings the build made and takes each function's frame from its prologue: 4 bytes for the return address its caller pushed, 4 for each non-volatile register it saves (`push ebp`, `ebx`, `esi` or `edi`), and its local frame, the largest single `sub esp, N` (or `add esp, -N`) in its body - one structure becomes one contiguous allocation, so that number is the one the per-local limit holds. It then builds the call graph from the direct calls (a call through a register or a pointer is a leaf, a jump is a tail call and not followed) and reports, for each entry `--roots` names, the longest chain of distinct functions and its total. A recursion cycle is reported and its members counted once, since no finite chain passes through a cycle more than once. The default roots are the record's three paths by their entry in the interim image: `HcdUrbIoRequest` (a URB's dispatch), `hcdXferDone` (a completion) and `HcdDevicePdoGone` (a PDO's removal); the cutover names its own entries with `--roots`. It holds each local frame to `--local-limit` (default 256, the record's per-local rule) and each chain to `--limit` (default 4096, the Windows 9x kernel stack's one 4 KB page; the record states no total, only the per-local rule, so the total is a parameter). Call arguments are not counted, so the total is a lower bound of the live stack; the same convention runs before and after the cutover, so the two totals compare. Exit 1 while a local or a chain is over its limit, or a root is not found, so the cutover's before and after listings are compared. A `--dir` that is not there or holds no listing, a `--files` that names no listing or a file that is not there, and a listing set that holds no function fail too (exit 1), so a wrong path or a build that made no listing cannot read as a measurement that found nothing; running with no listing asked for is the self-test alone, as the usage says, and measures nothing.

## Not measured here

The step's measurement - the deepest chain on each path from the build's listings, before the cutover, then on the cutover's image - is not run here: a lane builds no image, so there are no listings to read. The script is held by its self-test cases on listings made by hand, which prove the parser and the chain arithmetic; the before and after listings are the cutover's (design record 0060, section 12: W8's first and second listing).

## What was run

| Check | Result |
|---|---|
| `python -I scripts/check-stack.py --self-test` | ok (the input cases too: a missing folder, an empty folder, a missing file, an empty `--files` and a listing with no function each exit 1) |
| `python -I scripts/check-stack.py --dir <a listing made by hand> --roots Dispatch,Removal` (the four functions of the self-test as a file) | Dispatch 76 bytes, Removal 312 bytes, local frame over 256 bytes (exit 1) |
| the same with `--limit 100` | chain over 100 bytes: Removal (312) (exit 1) |
| the same with `--local-limit 500` | no finding (exit 0) |
| `python -I scripts/check-stack.py --dir <a folder that is not there>` | exit 1: the listing folder is not there |
| `python -I scripts/check-stack.py --dir <an empty folder>` | exit 1: no listing under it |
| `python -I scripts/check-stack.py --files <a file that is not there>` | exit 1: the listing is not there |
| `python -I scripts/check-stack.py` (no listing asked for) | self-test ok, nothing measured (exit 0) |
| `python -I scripts/check-irql.py --self-test` | ok (the step W1 check, rerun) |
| `python -I scripts/check-state.py --self-test` | ok (the step W1 check, rerun) |
| `python -I scripts/check-surface.py --self-test` | ok (the step W1 check, rerun) |

Not run: the whole build and the arrival checks (left to the batch), the PowerShell forms of the checks (the Python forms ran), and any guest (host-only, nothing to read on a guest).
