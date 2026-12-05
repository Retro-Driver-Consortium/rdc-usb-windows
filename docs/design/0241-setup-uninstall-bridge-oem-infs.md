# 0241 - Setup removes Windows 9x storage bridge OEM INFs on uninstall

**State.** Agreed for [issue 0086](../issues/0086-98se-uninstall-leaves-uas-oem-inf.md).

Design record 0063 covers removal of the two storage bridges. The Windows
9x uninstall sweep in INF and INF\OTHER also identifies their OEM INF
copies by the RDC provider and an HKR PortDriver entry for RDCUASIO.PDR
or RDCUMSIO.PDR. The hash-limited sweep continues to match published
copies by hash. The fixed UAS OEM path continues to check for the owned
rdcuas service. Other callers keep the existing ownership checks.

The test_infours host suite checks both bridge entries, another provider
with the UAS entry, and the RDC provider with a different port driver.
Repeat guest-gate leg x98-98se-present to confirm the OEM INF is gone
after uninstall.
