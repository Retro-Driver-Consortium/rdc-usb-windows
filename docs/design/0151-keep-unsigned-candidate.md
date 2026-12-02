# 0151. Keep the unsigned guest candidate

Status: agreed in the release-preparation request.

With -KeepCandidate, the cut runner saves the internal unsigned 98-up
ZIP in <Out>/candidate/ as soon as the child cut returns. It saves a
SHA-256 sidecar, the ZIP's SHA256.TXT inventory and CANDIDATE.txt with
the Windows commit, dependency heads and pins, ZIP digest and byte
count, and shipped-build seconds. If the child did not record that
timing, record the child cut elapsed seconds and identify that source.

The guest gate accepts the retained ZIP as --unsigned-payload. The
option works with -DryRun and leaves the cut's results and source
cleanup in effect. The default discards temporary sources as before.
There is no candidate directory when the internal ZIP is absent.

A fixture child writes the internal ZIP and fails a later check before
making a final download. Check the retained bytes and metadata, the
reported failure and source cleanup, and that the default keeps no
candidate.
