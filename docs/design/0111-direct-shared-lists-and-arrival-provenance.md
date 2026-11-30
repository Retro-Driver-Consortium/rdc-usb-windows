# 0111 - Direct shared lists and arrival provenance

**Status: Agreed** by the maintainer's cleanup decision.

## Original cleanup

Gather the existing additions, then retire the fragment workflow in record
0059. Checks and updates use the shared files
directly. The NT-line arrival comparison is retired. The legal provenance
record retains the original source identities, arrival hashes and adaptation
records. Destination checks still verify the live arrival manifests.

Windows stages xHCI and public headers from the core's current source layout
and takes CM and USB4 sources from their current locations. The recorded
build pins and independent package inputs stay as they are.

## Verification

Compare the gathered files with the dry run. Run the list and arrival
checksum checks, first-arrival and installer guard checks, and their fixtures. Run the pinned host build where the kits and inputs are
available. Check the tracked paths for references to retired inputs.

## Own-lineage snapshot decision

Agreed (maintainers: "Only our own lineage"; maintainers: "Snapshot + hashes everywhere").
WINUSB 1.4, including its NT line, WINUSB 1.2, WINusb and xHCI98 arrivals
are identified by snapshot and file hashes. No public upstream commit is
pinned for those arrivals. The source table keeps the raw snapshot SHA-256
and Git blob ID and the Windows first-arrival evidence. The build checks
the Windows first-arrival hashes with this repository's Git objects and
the live manifests with the files in the working tree. The upstream
comparisons are retired and their adaptation maps remain as evidence. The
build checks the installer guard against the expected guard-name inventory.
The commit citations and comparison commands in earlier numbered records
describe those readings. Current file provenance is in
[the source table](../provenance/source-files.tsv) and
[the legal record](../legal-provenance.md).

Third-party source pins, checks and build inputs follow dev. The current
msi4nt header keeps its published commit, Git blob ID and hashes.

Verify the first-arrival and live checks without a source mirror, then run
the list, text, build-script and pinned build checks.

## msi4nt release identity check

The offline evidence check holds the live msi4nt source row, the WDM TSV
and JSON arrival records, and the legal exceptions row to one release
commit constant. This checks agreement within the Windows repository.
Upstream release identity requires a separate check. The historical rows
keep their recorded identities.
The check rejects publication labels on the known unpublished msi4nt
commits in repository prose. Fixtures change each live pin independently
and exercise publication labels, including a heading above a source pin.
