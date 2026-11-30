# 0050 - Windows 7 Setup stops at the first device settle

**State:** reported on Windows 7 SP1 x64. The diagnostics and explicit
consent change is merged (task 11.40). Single emulator readings passed
on XP SP3 and Windows 98 SE (task 11.40-R). A replay of the Windows 7 report with
the change remains unread. See the [test record](../testing/installer-first-settle.md).

## Seen

On Windows 7 SP1 x64 with Intel 400 Series LP xHCI
(PCI\VEN_8086&DEV_02ED), xHCI98 3.6.0.0 Setup listed every package device
as "Keep (same version)" and zero devices planned. All three logged runs
stopped at the first settle after about 60 seconds, with "The devices
kept changing, or could not be read, for a minute" and exit 4. The machine
had a driverless fingerprint sensor and USB2.0-CRW card reader.

## Diagnosis

The arrived settle reached its limit without a whole, unchanged tree
reading for three seconds. A node appearing or disappearing, a change in
its started or problem state, or a read racing its removal can prevent
that quiet window. A static Code 28 node does not change the signature.
The two logs cover all three attempts and identify neither a failed
read nor a moving device. The stopped runs do not establish the cause.

[Design record 0002, section 8.16](../design/0002-installer-and-tree-adaptation.md#816-the-first-plug-and-play-settle)
specifies diagnostics and explicit consent at the first settle.
