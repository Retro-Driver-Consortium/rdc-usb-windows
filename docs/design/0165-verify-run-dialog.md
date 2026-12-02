# 0165. Verify the guest Run dialog

Status: agreed for the directed rig correction.

The sleepkeep modal handoff lists Windows+R sites that authorized later
typing but sent the opening chord without a desktop check. Add an opt-in
rigcore opener for 98 SE, ME and XP. Authorize Windows+R on a known
desktop and wait for the active Run caption and Open field. Accept an
already verified Run window. Record 0150 covers the XP AutoComplete
list over the Open field. Each subsequent input needs a fresh check.

When Windows+R leaves the desktop in place, offer Ctrl+Esc followed by
the Start menu's Run accelerator. The 98 SE and ME route is documented
in xHCI98, scripts/vm-matrix/lib/legwin.ps1, Open-LegRunBox. Require a
fresh observation of the active Start menu and its Run accelerator
before sending R. Callers supply that check for their configured menu
and use their existing input transport and layout.

Keep the 98se-sl setup profile withheld. Three archived matrix setup
frames share a clock-excluded fingerprint that differs from the
sleepkeep desktop-98se fingerprint. Keep the existing desktop-98se
pixel mask and the other rigs' entry points. The template index records
the withheld profile and its evidence.

Host checks replay archived 98 SE and XP Run frames, including XP
AutoComplete and both XP setup errors. Exercise bounded wait, fallback,
focus loss, capture failure and withheld desktop handling. No guest
reading yet for this library path.
