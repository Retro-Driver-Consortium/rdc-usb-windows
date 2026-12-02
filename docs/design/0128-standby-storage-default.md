# 0128 - Keep xHCI storage across standby on Windows

Status. Implementation of D3 and D5 (maintainers) for 0.1.2.0.
Roadmap tasks [7.4 and 7.4-R](../roadmap.md#phase-7---power).
Question 2041 was taken under the overnight rule by the main session:
(b) keep the stored value and document how to set 2.

## What changes

A field report from an X230 describes one Windows 7 S3 wake with
xHCI98 3.6.0.0. The controller re-initialized, and Windows
removed both old storage devices and found them again. Selective
suspend was enabled. The UAS drive lacked a quiet declaration and the
Bulk-Only reader was refused as faulted. The report does not identify
the reader's fault flag.

D3 (maintainers) sets the Bulk-Only keep default to standby (2) on
Windows XP through 10, including both INF architectures. Windows 2000
keeps hibernation (1). Windows 98 SE and ME keep off (0). Use these
values in the INFs, Setup's default and its machine-wide seed, the USB
Tree's installed and absent defaults, and the driver's absent or
non-DWORD fallback. Setup and the Tree use the same default function.
Keep the 32-bit INF's Windows 2000 and XP model split.

Pin the xHCI build to rdc-usb-core
`a11ef73eff9c5a1d55b1849f645ed8ca3ab8f05d`, which carries record
0094. With an absent or non-DWORD value, `hcdReadValues` selects
the host policy and calls the pinned core's `XhciBotKeepDefault`.
Non-NT hosts select off, NT hosts below WDM 1.20 select hibernation,
and NT hosts at WDM 1.20 or later select standby.
The EHCI pin in `src/wdm/ehci/core.commit` stays at `f6254a6e`.
The host runner stages the xHCI policy source and headers for the
registry fallback fixture from the xHCI pin. Build and run the
fixture with the default sibling core checkout at a different commit.

rdc-usb-core record 0094 owns Bulk-Only identity and controller
replay, including a connect change at wake after a successful Restore
State. rdc-usb-function-drivers record 0078 owns UAS medium identity.
The integrated build needs both companion changes. The strong identity
check on fixed LUNs (core question 1600 and class question 1380) and its
use whenever Bulk-Only keep is active, including Windows 2000 hibernation
and an explicit Windows 98 SE or ME keep mask, were decided under the
standing instruction. See core record 0094 and function-drivers record
0078.

D5 (maintainers) says to document that selective suspend does not help
across standby. Eligible UAS and Bulk-Only drives, removable or fixed,
can keep their open files and drive letters across a standby that
re-initializes the controller when their serial identity, capacity and
LBA 0 match and their keep policy is enabled. A changed medium, a hub
and its subtree, or a selectively suspended or wake-armed device is
found again. The companion records define the full identity and
eligibility checks, including the serial source, RMB, medium presence,
the bounded LBA 0 CRC and the ASC 28h refusal. Enter the new Setup
question and caution in the shared draft strings register. Describe
the behavior and upgrade steps in the settings and 0.1.2.0 notes.

## What stays

The master keep setting, the selective-suspend default, the accepted
Bulk-Only mask and explicit 0 remain available. The INFs retain
NOCLOBBER. Setup seeds only on its existing path for an install or
update that finds no machine-wide or controller value. A stored value,
including 0 written by 0.1.1.0, stays in force. Upgrade instructions
show how to set 2 explicitly. The Windows 95 and older NT hosted INF
values and Setup paths keep their existing policy. Setup and the
Tree use 0 on Windows 95 and 1 on NT 3.1 through 4.0. Setup seeds
1 on those NT systems when a seed is needed.

## Checks and readings

- Exercise Setup's default and the USB Tree's installed and absent
  displays on Windows 98 SE, ME, 2000, XP through 10. Check explicit
  0 and that seeding preserves an existing machine-wide or controller
  value. Run the new cases against the old code first.
- Cover the Windows 95, NT 3.51 and NT 4.0 defaults in the Setup
  and Tree suite, including the eligibility and value for an NT 4.0 seed.
- Compile the driver's registry fallback with host fakes. Check non-NT,
  NT below WDM 1.20 and NT with WDM 1.20, and check that a stored
  value overrides the fallback with only the two supported bits.
- Check the AddReg paths of the 32-bit and 64-bit INFs for the policy
  value and NOCLOBBER. Run the host suites and the settings, roadmap,
  text and source DriverVer checks.
- With both companion implementations staged, read the default on a
  fresh XP-through-10 install and the preserved 0 on an upgrade from
  0.1.1.0. Verify the driver fallback with the value absent and the
  opt-out with 0. Use the standby rig of record 0127 through the guest
  queue for kept and fallback cases. Keep the Windows 2000 hibernation
  and Windows 98 SE/ME policy controls. Record any emulator readings
  in `docs/testing/`.

The [standby storage grid](../testing/power-standby-storage-grid.md)
records the Windows 7 and XP emulator readings and the 98 SE rig gap.

## xHCI98 cross-check

- Product keep. xHCI98: same gap. A removable UAS LUN with a medium blocks a quiet declaration, Bulk-Only keep defaults off except on Windows 2000 for hibernation, and a successful restore leaves the keep path disarmed (`src/uas/uas_iu.c:908-916`, `src/uas/uas_xport.c:3848-3852`, `src/xhci_bot.h:226-233`, `src/hcd_power.c:215-221`).
- Windows 7 and XP S3 in QEMU. xHCI98: same gap (never reached S3 on 7/XP; QXL plus one vCPU is new here) (`runs/run-36.md:1165`, `runs/run-36.md:3647`, `runs/run-42.md:333-336`, `runs/run-48.md:8635`).
- Activation and lost clicks. xHCI98: handled by a fixed `-rtc` date and PS/2 input. This rig keeps the existing guest clock and PS/2 input available during installation. It closes the foreground Optional update delivery popup to uncover the unsigned-driver publisher prompt on the existing base (`docs/contributing/build-and-test.md:10135-10137`, `scripts/vm-matrix/lib/legvm.ps1:91-127`, `scripts/vm-matrix/lib/leghost.ps1:251-289`).
- Duplicate disk signature. xHCI98: handled by `diskpart online` by hand. This rig sets a distinct MBR signature on the fixed UAS image (`runs/run-28.md:345-349`).
- Windows 98 SE stick with no drive letter. xHCI98: same cause class (missing NUSB USBSTOR yields Code 28) (`docs/using/release-notes.md:533-549`).
