# 0105 - Approved package manifests for task 11.30 guest readings

The restaging instruction admits builds from wt/wi1130-stage and
wt/wi1130-fix. The local staging wrappers supply the expected SHA-256 of
the approved package manifest as part of the calling configuration. The
rig reads and hashes the same manifest bytes before using its branch,
full commit and file list. It still checks the complete list and hashes
of the staged files. The fixed release is the approved package for these
wrappers. Guest fixture and verdict rules continue to apply.

The round 7 restaging instruction also admits wt/wi1130-stage2,
which carries the fixed dev build for 98se-update. Its wrapper pins
both the release and update manifests.

Host tests cover the approved branch names, rejection of another branch,
an older manifest with internally matching files and a changed staged
file. The eight wrapper preflights verify the staged inputs without
starting guests.
