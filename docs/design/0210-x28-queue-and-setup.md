# 0210 - X28 queue output and setup checks

Status: Directed rig work for G4 item rbfix3.

Use a leg subdirectory for every queue job, including jobs with one leg.
The private XP disk stays at the job root. Each case continues to require
a new directory, and dry runs only print the plan.

Keep the NHI's restart-required result visible to the setup control flow.
If either NHI install method requests a restart, stop setup before scoring
the current boot. Retry a failed Have Disk install with Update. Keep the
port and miniport result handling and the subsequent readiness checks.

Check the Thunderbolt adapter's static settings before indexing its saved
IPv4 values. Treat missing or unsuitable values as a failed verification.
Keep the existing adapter, address, and COM1 result markers.

Use host selftests for single and combined queue plans, NHI return-code
handling, and the VBScript checks. The existing XDomain cases, scoring,
and emulator controls continue as in records 0159, 0163, and 0164.
