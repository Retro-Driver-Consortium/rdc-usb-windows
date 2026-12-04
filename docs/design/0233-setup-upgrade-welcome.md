# 0233. Welcome, Cancel and the xHCI98 upgrade plan

The requested correction to the Setup window follows the upgrade's
first-stage wiring in record 0056. The strings below are the wording for
this work.

## Welcome and Cancel

While the Welcome read is pending, the sheet ignores Return before
dialog processing. With the hook installed, Cancel and the close box
still ask the sheet to close after the read finishes.
A thread-local message hook covers the interval through delivery of the
read's completion message, including when the worker has already stopped.
If the hook cannot be installed, Setup logs the error and disables
Cancel during that interval. The Welcome page vetoes Next and Cancel
requests during the fallback, and restores Cancel on completion.

When the user cancels before Install, Setup ends the run through its
usual exit path and returns the guard before showing the acknowledgement.
In Uninstall it says "Uninstall was cancelled. No changes were made."
For an eligible upgrade it says "The xHCI98 upgrade was cancelled. No
changes were made." Ordinary Setup says "Setup was cancelled. No changes
were made." If the end of the run reports changes, the acknowledgement
uses that result. Boot conversion and Setup driver disk creation skip the
acknowledgement, whether started from the command line or selected in the
wizard. The existing exit-code rules, cancellation during installation,
and unattended execution stand.

## Plan

A device whose instance ID is in the eligible upgrade's controller list
reads "Upgrade from xHCI98" in the Welcome table and the console plan.
If ordinary INF matching did not classify the controller, the console
plan names the INF stage 1 will use. The Welcome table shows only the
"Upgrade from xHCI98" action for that controller.
The ordinary run flags and the actions of other controllers stand. The
upgrade page ends with "Next shows your choices, then the summary. Install
then upgrades xHCI98 and asks you to restart Windows." The Summary opens
with "Install upgrades xHCI98 and asks you to restart Windows" (the Summary
adds the period). Both messages appear even with no ordinary device
install in the plan. When ordinary driver work is also planned, the
headings add the ordinary driver wording. When settings will be written,
they add "Save the changed settings". The Summary uses the choices on its
own page and adds "Make the other changes listed below" when it lists
other work. Stage 1 starts when the user clicks Install.

## Stage 1 on Windows 98 SE and ME

The forward xHCI device install may skip SetupX file copying when Setup
can read a byte from both Windows files, usbd.sys in SYSTEM32\DRIVERS and
usbui.dll in the system directory, and the SHA-256 of rdcuxhci.sys at its
final path matches the package image. Empty Windows files and an
unreadable or mismatched final image require normal INF copying.
The UAS and connection manager device installs can skip copying when
their respective package images are in place. Their 9x install
sections list only rdcuas.sys and rdcucm.sys, respectively. The
placement uses Setup's 9x ownership handling and leaves pending
replacements to the normal INF path. A failed precondition is logged
and that job uses the INF's copy directives. Setup scopes the flag to
each job, logs a failed no-copy job and stops stage 1 on that failure.
In a 98 SE or ME upgrade journal, an intended device install can leave
the binding empty. The rollback treats this as an intermediate state and
tries the recorded driver. The journal still rejects a third binding on
an intended entry and verifies the driver it restores before removing the
package. Setup reports restoration after the rollback confirms it. If
restoration cannot be confirmed and no rollback restart is pending, the
progress and final messages say that the controller may be without a
driver and direct the user to Device Manager, Update Driver, to install
xHCI98 or this package.

## Readings

The host fixtures cover the sheet's read completion and cancellation
with an eligible 98 SE upgrade, its plan and locked xHCI choice, and the
ordinary window without xHCI98. The decision fixture also reads the
unattended choices with and without /upgrade. A Windows 98 SE reading
can check the modal sheet, keyboard and close box with the real
common controls and the installed xHCI98 3.6.0.0 driver.

Host cases exercise the unclassified upgrade row in both outputs, the
hook fallback before and after the worker posts completion, mixed
upgrade plans with driver and settings work, early Cancel in Uninstall
and boot mode, and the per-job copy decision. Cases include empty or
unreadable Windows files, a final image whose hash cannot be read, and a
failed helper job. Journal cases check a cleared binding, an unrelated
binding and a restore that fails read-back. A Windows 98 SE reading can
identify which helper invocation opens each disk prompt and check the
rollback with SetupX after an install error.
