# 0230 - Keep the upgrade and uninstall journal contexts separate

Setup on Windows 2000 and XP opens the upgrade journal, then opens the
uninstall journal to check for pending removal. Both initializations
set the same Win32 adapter pointer. Stage 1 still supplies the upgrade
journal as its I/O context, but the adapter follows the pointer to the
uninstall copy, which has no device callbacks. Registry-value steps can
pass before the first device read stops the upgrade.

Bind each Win32 adapter operation to its own journal context through
the shared registry, trigger, marker and logging helpers. Preserve the
journal layout, ownership checks, boot actions, service and file names,
and exit codes. Clear managed uninstall mode on every interactive
uninstall return so a failed attempt leaves no mode set for later work
in the same process.

In the MSVC 6 host suite, open an upgrade journal with device callbacks
before opening the uninstall journal, as Setup does. Exercise the
uninstall adapter entry points with controlled Win32 calls and check
the upgrade's device callbacks and log still reach that instance.
Run the installer build and finisher import check. A fresh Windows
2000 and XP upgrade reading can verify stage 1 through the next boot.
