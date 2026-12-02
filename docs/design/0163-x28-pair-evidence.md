# 0163 - X28 pair evidence

Status: Directed rig corrections for G4 item rbfix.

Score rediscovery from the guest's decoded disconnect onward. Require
the expected fault trace, clean flush evidence and the guest clock for
exact timing. Require a measured unplugged control observation for
teardown and check that the new login follows teardown. Missing required
observations yield NOT READ (RIG).

Keep the existing pair topology, QMP controls and single-leg output
layout. Separate artifacts by leg in a combined run. A measured failure
sets the combined exit status even if another case could not be read.

Exercise these rules with synthetic captures, endpoint-specific QMP
mocks, and host-only queue-wrapper runs. Guest readings are separate.
