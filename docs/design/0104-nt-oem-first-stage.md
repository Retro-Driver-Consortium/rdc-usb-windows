# 0104 - First NT OEM INF stage on a fresh transaction

**Status: Agreed under the maintainers' decision.**

**Basis:** Task 11.30 and design record 0012, section 11.5. The XP and
Windows 7 emulator readings for task 11.30-R stopped before SetupAPI when
UAS had no Staged subkey. The registry open reported absence to the caller
as an unreadable key.

The shared NT OEM stage accepts ERROR_FILE_NOT_FOUND from opening the
Staged subkey or querying its value as absence. Other registry errors and
invalid records stop the stage. Log the registry operation, phase and
status when the record cannot be read or saved. Log the outer dispatch as
a stage attempt. The original pending write, flush and readback precede
SetupCopyOEMInf. The OEM ownership, store readback and interrupted-copy
resolution rules remain as in the existing transaction.

The shared stage serves UAS, the Windows 2000 manufacturer modem and
qualifying External rows. NT Basic and class rows would use it if enabled
for publication, but currently copy only. Realtek publishes through
DevicePath on 98/ME. Storage uses its own front-end route and webcam uses
the class reader, which already accepts a missing key. Other registry
probes keep their existing interpretation of a missing key.

Exercise the real staging routes with a missing key, denied open, invalid
value and interrupted pending record. Check the pending write before
SetupAPI, the recorded OEM name and reuse on retry. Build the installer
and validate the release package. A later emulator reading must show the
new OEM INF, installed image and started fixture on XP and Windows 7.
