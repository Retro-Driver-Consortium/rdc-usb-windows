# 0204. Retry the Windows 98 SE load rig's Run shortcut

Status: agreed for the directed rig correction.

If the Windows 98 SE stress setup waits for Run and still sees a
captured bare desktop, try Windows+R once more. Match the desktop
again at the send boundary. Use the existing desktop fingerprint and
the RC8 desktop with Recycle Bin selected. Exclude the clock as in the
existing desktop fingerprint. Keep the active Run caption check
before typing, at each character, and before Enter.

Keep driver diagnostics in the timestamped load tail when available.
For a measured boot with no driver records in the tail window, retain
framed E9 helper records around the first detach or observed popup.
The complete timed E9 log and QEMU trace remain available.

Host checks replay the archived setup console, desktop reached after
the missed shortcut, and a successful Run capture. Check that another
miss or a window taking focus withholds the command. Check tail
retention with and without driver diagnostics.
