# 0212 - X28 baseline driver starts

Status: Directed rig work for G4 item rb8.

For reconnect cases, record all near CM starts through the baseline
snapshot, with their guest millisecond timestamps. Record the near
property reply generations in trace order, with their destination UUIDs.
Include these observations in the one-line verdict detail and the
baseline object in evidence.json.

Compare successive generations for each destination UUID. A backward
step yields NOT READ (baseline) before the replug phase is armed. Keep
the clean traffic and login checks, the phase scoring rules and the QEMU
controls.

Use host selftests with the X28.3v2 capture excerpts and with interleaved
peers and repeated generations. Verify the live collector and offline
verdict using those fixtures.
