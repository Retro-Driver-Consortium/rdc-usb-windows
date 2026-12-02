# 0158 - Guest rig boot and evidence

Status: Agreed for the directed rig corrections.

The XP fresh-install reading keeps the installer and driver unchanged.
It records the first-session guard on its own boot and checks the mux,
the live stick and readback on a later boot. The update control keeps
its explicit zero and its existing boot sequence.

An X26.6 delayed-ABORT reading without a FastReset record needs a
witness of the qualifying interval before it can report a driver
failure. XL.7 preserves the failed update and its USB 4.1 binding
evidence. The injection, driver and package are unchanged.

The Windows 98 SE CM rig records the predicates and model evidence
used for the fault verdict. Ambiguous guest readings require evidence
from the affected boot before changing the fixture or judging the
driver. Product code and packages stay unchanged.

Offline regressions exercise boot ordering, missing and conflicting
fault evidence and update diagnostics. Run the guest rig selftests and
the repository text and list checks before archiving the rig.
