# Single-run uninstall on Windows 2000 and XP: readings

Roadmap task 11.48; design record 0002, section 9.13. This record says what was run and what was observed. Emulator readings are called that.

## Final build (commit bda6767dd)

The last readings were made on the installer programs built from commit bda6767dd (the intended-journal cleanup, owner liveness and first-change checkpoint, and the second-pass fixes); later commits change documents only. Candidate zip `cand-uninst1run.zip`, SHA-256 `f1b55738a6996a74a50d596e8a1bb20862b02df198787ed3dcdcad34aa033712`.

| Program | SHA-256 |
|---|---|
| SETUP.EXE | 9a4c23c44a2ac6d605fa9f559b042968c0c7ab4ef73ba83cf5f23c028e270c1d |
| tools/rdcuinst/RDCUFIN.EXE | 24ae5cbf237ae94f5c1174b987b91089b0570c0582aad729c59671937d69d230 |
| tools/rdcuinst/RDCUINST.EXE | fe5f60b88552e6c8b9a36c9c1f611f7f92e3e69c74dde25462af4c2cc42e6156 |
| tools/rdcuinst/RDCUSCR.EXE | 8f510729b33e005e194e05515e03bd8234e5c6fa115db2bd05f80e983120889e |
| tools/rdcuinst/RDCUWIZ.EXE | a89a86b8080145ead13f3d9f0981fae8cfe6f4b392afd0ab021dbe094ae9131f |

Readings on this build (emulator, single; the first 98 SE run stalled at its Setup boot's power-off, a rig stall, and was run again):

| Leg | System | Verdict |
|---|---|---|
| 2000-single | 2000 SP4 | PASS (closed by the service, no residue) |
| 2000-single-cut | 2000 SP4 | PASS (cut while resuming, closed later) |
| xp-single | XP SP3 | PASS |
| 98se-late | 98 SE | PASS, uninstall unchanged (exit 3, no residue) |
| me-late | ME | PASS, uninstall unchanged (exit 3, no residue) |

The other variants (setup, no-logon, XP cut) were not rerun on this build; their readings below are on commit 486c3acc2, before the intended-journal change.

## Merged build (0.1.3.0 merged into the branch, commit 186bf81f4)

After merging 0.1.3.0 the installer programs were rebuilt and one smoke leg was read on them (emulator, single): xp-single on XP SP3 PASS (Setup exit 3, uninstall exit 3, no residue, closed at the first restart). Candidate zip `cand-uninst1run.zip` SHA-256 `b252800e4aa76913813daed81d3cbcecb075c8b08bbc6a49885bf0ee3282b583`.

| Program | SHA-256 |
|---|---|
| SETUP.EXE | 71164957c6d40df4eacbba4beecfa37bc284a3a25c9e8673470b34ffc7aced9d |
| tools/rdcuinst/RDCUFIN.EXE | ffcb6c205e734a59e2e6d3f1f806b5620e198cd2984ff7fafc10a66f8b05cdf8 |
| tools/rdcuinst/RDCUINST.EXE | 97957cb1cef99d1eb2775dea72208f2e6ef8bab52b376db621020b174297d634 |
| tools/rdcuinst/RDCUSCR.EXE | 49c488421654d1fe9a0eecc16ee2060bcaf7e2ba8d2f6a7d560ad7fdf5dc3891 |
| tools/rdcuinst/RDCUWIZ.EXE | 56f65020591c4d756df0a8021ab9cc6f73cfa9ba926e329644f04daa4e78d33e |

## Readings on commit 486c3acc2 (earlier build)


The installer programs of branch `wt/uninst1run` (`SETUP.EXE`, `RDCUINST.EXE`, `RDCUSCR.EXE`, `RDCUWIZ.EXE`, `RDCUFIN.EXE`, built with MSVC 6 from commit 486c3acc2; every later commit changes the guest rig only) replaced the same programs in the 0.1.2.0 package. The package was staged as `cand-uninst1run.zip`, SHA-256 `a84fe5132e5d5b84826922c99759e98283c0820a89968f1ed666c2bd918db197`.

| Program | SHA-256 |
|---|---|
| SETUP.EXE | 316bfb3da5e731ee4ef46e7fc20f1efec079eb06a99d9ee8944ce8d57d0b9228 |
| tools/rdcuinst/RDCUFIN.EXE | 572cf56303ff9f5ad9d3c7f960f1ad2e5b75f6c4be04728bf356c68de56ddb59 |
| tools/rdcuinst/RDCUINST.EXE | 855314da50f3e3bd029c556e93f00816f263083900bb1d598c21eb147c023527 |
| tools/rdcuinst/RDCUSCR.EXE | e4f355d9038d30188bb08d20720a6f03fdb16e2fba4574feee5ff011caba32a9 |
| tools/rdcuinst/RDCUWIZ.EXE | f6530d732c746159549d2bb956d8ffcca28b7cff2830063d2e34006d6444a5a8 |

Each leg is the xHCI98 upgrade reading (`tests/guests/upgrade/x98`), a QEMU guest with a UAS device and a Bulk-Only device live, then `RDCUWIZ.EXE /unattended /uninstall /yes` once. After that the leg makes no second uninstall run: it restarts and waits for the finishing service. The judge is `tests/guests/upgrade/single_run.py` plus the rig's own uninstall check (exit 3, restart, no residue in services, files, INFs, Enum or bindings, the PS/2 keyboard and the desktop back).

## Readings (all emulator readings, single)

| Leg | System | Verdict |
|---|---|---|
| 2000-single | 2000 SP4 | PASS: first run exit 3, finished by the service at the first restart, result "Removal complete.", residue none |
| 2000-single-cut | 2000 SP4 | PASS: power cut while the service was resuming (state `resuming:1`), a later start closed the journal |
| 2000-single-setup | 2000 SP4 | PASS: Setup before the restart refused (exit 1, "let the removal finish"), reinstall after the finish clean |
| 2000-single-nologon | 2000 SP4 | PASS: Shift held, no logon at all at the idle start, the journal closed when the next start logged on |
| xp-single | XP SP3 | PASS |
| xp-single-cut | XP SP3 | PASS |
| xp-single-setup | XP SP3 | PASS (the reinstall goes through the signing answerer) |
| xp-single-nologon | XP SP3 | NOT READ on the builds above: the base logged on by itself at the idle start. Read on the 0.1.3.0 package after the rig change of task 11.58 ([gate-rig-0140.md](gate-rig-0140.md)): PASS, no logon at the idle start (the leg adds a second account so XP's Welcome screen waits), the journal closed at the evidence start, no residue. The earlier text follows: Shift did not stop autologon on this base in three attempts. |
| 98se-late | 98 SE | PASS, uninstall unchanged (exit 3, no residue) |
| me-late | ME | PASS, uninstall unchanged (exit 3, no residue) |

On the UAS path the first run now continues past a proven UAS-only deferral, so one restart deletes the UAS service, its file and every other queued file together, and the finish after it queues nothing.

## What the guests found

- The uninstall journal's adapter re-pointed a shared pointer in `rdcu_inst_jrnw.c` that the upgrade journal reads through, so Setup's upgrade from xHCI98 stopped at "not read" on 2000 and XP (fixed, host regression cases `test_unjw_adapter`, run inside `test_unj`).
- On 2000 the finisher's own `Enum\Root\LEGACY_RDCUFIN\0000` stayed after the close (fixed: removed at the close, after the service is retired).
- The first judge was too strict about the combined `resuming:N` state (rig).

## Not read, and owed

- XP no-logon: read afterwards, see [gate-rig-0140.md](gate-rig-0140.md).
- No leg with no UAS in the package: with no UAS service nothing is deferred and the run is the unarmed path, which the host suites cover (`test_unj`, `test_ext_eng`).
- The tunnel-port hand-back and a deferred ranked device removal as separate guest legs: the rig has no fixture for them; the gates are covered on the host.
- Windows XP x64, Vista and later, and 98 SE and ME are not changed by this record.
- One decision to carry: a journal left `intended` by a cancelled run blocks Setup until `INSTALL.BAT /uninstall` is run (section 9.13, rule R).

## Host

Full host run, `tests/run-host-tests.ps1 -Msvc6 <MSVC 6> -ClassDir <function-drivers checkout>` with the WDK 7.1 variable set: 179 suites, exit 0, 0 cases skipped. The new suite is `test_unj` (fault injection before and after each write, replay from each point), which also runs the adapter regression cases of `unjw_adapter_cases.c`.
