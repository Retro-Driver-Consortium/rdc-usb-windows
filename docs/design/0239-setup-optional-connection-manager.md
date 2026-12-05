# 0239 - Setup leaves the connection manager unticked when no host is found

**State.** Requested correction for [issue 0083](../issues/0083-win7-setup-connection-manager-blocks-welcome.md).

## Selection

Apply the host detection rule from installer design record 26 section
5.3.9 to the USB-drivers-out default on Windows 98 SE through 7 as well.
An NHI or a known switch or tunnel port counts as a host. Without one
the window starts with the connection manager unticked and the console
does not select it on Enter, /yes or /list. Keep the existing installed
driver, Intel coexistence and explicit option rules, including /cmonly.
Keep the forced xHCI98 upgrade selection in record 0056, Q1300.

## Refusals

Keep the x64 boot-driver gate for a plan that includes the connection
manager. When the user can clear the selection, show the gate's refusal
on Components and allow Welcome to advance there. Forced upgrades keep
the refusal on Welcome. Put a blocking reason first in Welcome's
visible status area, even if Setup prints further diagnostics. Recheck the selected components before installing.

## Verification

Run the installer host tests for Windows 7 x64 without test-signing
mode, with and without an NHI, with the connection manager cleared
after refusal, and with a forced xHCI98 upgrade. Check that a blocked
Welcome page shows its reason. Run the complete host suites.

## Windows 7 with the Windows 8 USB stack and xHCI98

A present PCI controller bound to xhci98 belongs to the upgrade even
when its devnode reports Code 10. Keep the version and rollback material
checks. An xHCI98 USB-only upgrade without a host keeps the connection
manager out by default.

On Windows 7, classify USBXHCI with Microsoft as the provider and a
6.2.9200 driver version as Windows' own. Leave that binding in place
during the xHCI98 upgrade and exclude it from generic takeover. Keep
the Windows 8 through 10 replacement rules.

Setup reads complete, case-insensitive words from SystemStartOptions.
TESTSIGNING, DISABLE_INTEGRITY_CHECKS and NOINTEGRITYCHECKS satisfy the
x64 boot-option check unless Secure Boot is read as on. Windows 7 and
8 record DISABLE_INTEGRITY_CHECKS for the F8 startup choice and for
bcdedit nointegritychecks, which those systems ignore. The token alone
leaves the actual enforcement state uncertain. Setup leaves Windows
signing policy alone.

Show the USB signing note unless the package is test-signed and the
boot option qualifies. Keep the post-install Code 52/39 hint for an
unsigned or unreadable package. On Windows 7 x64, put the note first
on Welcome, before the plan, and print it in the console plan and log. Explain the startup choices if signature enforcement is on and
leave Next enabled. The cause of xHCI98 Code 10 in issue 0083 is unknown.

Maintainers: "Accept F8 for CM too, with warning". The connection
manager still requires a test-signed package. Its boot-driver gate
accepts the same options, subject to Secure Boot. The warning explains
that Windows can make the connection manager a boot driver again, for
example when a Thunderbolt device is hot-plugged on a new bridge. A
normal start with signature enforcement on then does not finish. Keep
test-signing mode on (bcdedit /set testsigning on) or select Disable
Driver Signature Enforcement at every start.

Maintainers: "Warning only". Keep accepting the two enforcement-off
tokens for the CM gate. Warn that on Windows 7 and 8 a permanent
bcdedit nointegritychecks or loadoptions DISABLE_INTEGRITY_CHECKS
setting leaves enforcement on. When relying on the startup choice,
select it at every boot (F8 on 7, Startup Settings on 8).

Welcome uses the read or plan output when there is no saved refusal
reason. If the first plan refuses only the optional CM boot-driver
gate, Welcome shows the plan's signing information and allows Next.

Use a host fixture with two Code 10 xhci98 bindings and a working
Microsoft USBXHCI 6.2.9200 binding. Check stack ownership, upgrade
detection, the connection manager default, and the visibility of the
note and refusal on Welcome and Components. Check TESTSIGNING, both
enforcement-off forms, the report's complete start-options string,
no qualifying option, and Secure Boot on.
