# 0152. Opt-in guest rig library

Status: agreed under the maintainers' blanket decision. Guest status: no guest reading yet.

Guest lanes can import the host-only Python library in
`tests/guests/rigcore`. Existing entry points and the guest helper retain
their current behavior. The library manifest pins E0HELP.EXE to
`6997cc438f4a3b484c64a92d85576e2eb092344ba2adfc0d8d6da7a53bce873f`,
built from the shared helper source in design 0153. The judge accepts
the previous helper's setup receipt as OLD. Callers provide guest I/O
and evidence locations.

Readiness requires a running monitor and a fresh serial receipt or a
recognized screen. The 9x wizard uses a table of observed page text and
known actions, including ME's automatic/manual and Have Disk routes. A page
comes from the active window, and each action requires
a fresh foreground check. Unexpected dialogs produce screen, text and
caption evidence and the caller can stop for a RIG verdict. A forced
power-off has a distinct status. Volume probes
exclude A: and B: before any per-drive call and use only letters present
in the guest bitmap. Removable drives require independently established
media readiness. A caller probing external media can start at D:.

The install gate requires exit zero and a positive change count. It
retains the exit code and change count and reports RIG for a failed gate. Reader-thread receipt and guest tick gaps
retain measured stall episodes, including recovered ones. Confirmed guest
shutdown uses the monitor's guest-shutdown event and a clean process exit.
The versioned result records the package and measured driver hashes,
verdict, stall episodes and evidence.

Host selftests use synthetic streams, window observations and archived
screen templates. The screen index records unavailable templates.
Guest readings are follow-up work.

## Snapshot starts

[Design 0154](0154-verify-guest-rig-decisions.md) updates the cache key,
verification defaults and published-base budget contract below.

Lanes select snapshot starts explicitly with `full_path=False`. Fresh
install, upgrade and other install-verdict legs use the default full path.
The caller supplies its existing boot, install gate, first-boot wizard
and shutdown path. A build is admitted after readiness, wizard
completion, an accepted install gate, a guest-shutdown event and exit
zero. The cache creates the writable build disk before invoking that path.

The key is the SHA-256 of canonical JSON saved in `key.json`. It contains
the OS image format, full OS and package SHA-256, driver hashes,
installer arguments and options, the current E0HELP pin and guest
helper payload hash, library and wizard versions, guest hardware and
emulator build identity, answer
and INF hashes, and install-time choices. Use guest-relative arguments
and a product-key slot
identifier. Keep actual keys, credentials and host details out of these
inputs. A cached qcow2 backs directly onto a read-only, standalone OS
image. A writable leg backs directly onto the cached qcow2, for two
backing links from leg to OS. Real builds check both base layers with
qemu-img info and check the cached qcow2 with qemu-img check.

The cache publishes an entire checked entry under an exclusive file lock.
The manifest records full hashes of the qcow2 and key. Before use, the
cache verifies the key, image size, header hash and read-only attribute.
It rehashes the image when its modification time changes, when the
verification interval expires, or on request. A mismatch quarantines
that generation. Each leg retains its original backing path until its
overlay is removed. Pruning removes unused stale entries and then the
least recently used entries to fit the budget. The defaults are 60 GiB
total and 8 GiB per base. The cache reserves one base allowance before
building and rejects an oversized build before publication.

The cache budgets the published qcow2 file lengths. A builder can grow
its temporary image before the post-build size check. The root's cache
lock covers a build through shutdown. Cache hits and maintenance wait
for that lock as well. The
default root is `E:/rdc-usb-vm/rigcore` locally and
`C:/remote-usage/vm/rigcore` on the remote deployment, recognized by
its VM directory. Use `SnapshotCache(root, os_image=...)` to select a
root and its OS backing for a leg. Call `ensure_base(inputs, builder,
full_path=False)` for a workload leg. Pass the returned base to
`make_leg_overlay(base, leg_dir)` with a directory below `root/legs`.
Remove the leg disk after the run so its backing can be pruned. From
the guest scripts directory,
`python -m rigcore.snapbase` accepts `list`, `prune`, `verify`, and
`key <json>`. Pass `--root` before the command to select a cache.

Host selftests use synthetic backing files, install receipts and a
stubbed image command. A guest reading remains due.
