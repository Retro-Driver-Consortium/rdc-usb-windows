# 0265 - Native upgrade guest package paths

**State.** Directed correction to the native upgrade gate.

Use each release archive's SHA256.TXT to identify the INF and image
independently for each native leg. Use the controller family directory
for UAS when listed there and accept the earlier USBDRV/uas location
when listed there. Keep the controller and basic BOT paths and the class
and architecture paths for the other function drivers. A partially
listed row still requires both files. The previous release determines
the baseline rows, and the candidate determines the paths for its own
binding and image checks.

On 98 SE, let previous Setup offer its listed serial, MIDI and gamepad
drivers so Windows can bind them. Keep the separate bind path for the
0.1.1.0 control, whose Setup has the image update error recorded in issue
0063. The signed round saw error 2 from the probe's Ports and HID binds
even after the media files were copied to the system disk. The installer
path still requires the same guest baseline evidence before the
candidate can run. Keep XP's previous manual bindings.

Exercise both archive layouts and mixed file placement in host tests.
Plan the four native legs with the 0.1.7.0 and 0.1.8.0 ZIPs and read
the previous files through their archive inventories. Guest evidence
is needed to establish bindings and an upgrade verdict.
