# 0286. The Tree's legacy NT routes follow the host's replay

Status: Agreed.

Roadmap task 12.12 and [record 0278](0278-tree-settings-audit.md). On
NT 3.1 to 4.0 the rdc-winwdm host copies each INF's AddReg values over
the hosted devices' keys (`Services\WDMHOST\Devices\<key>`) at every
host start: the NT installation route records no no-clobber flag. A
value the Tree writes in such a key under a name the INF also writes
is gone after the next start. Record 0278 already refuses ordinary
per-controller EHCI writes for this reason. Four other Tree routes did
not follow it, and one machine-wide row was missing.

## What changes

1. The connection manager's machine-wide interrupt input
   (`cm:RdcUsbInterruptMode`) is offered on NT 3.1 to 4.0 with or
   without a hosted Thunderbolt or USB4 host interface, and written to
   `HKLM\System\CurrentControlSet\Services\RdcUsb`, as record 0278
   says of the machine-wide xHCI and CM inputs. `RdcUsbCmNet` keeps
   its rule.
2. `/setlevel` and the Logging level window write the level of
   `rdcuxhci`, `rdcuehci` and `rdcucm` machine-wide in `Services\RdcUsb`
   on NT 3.1 to 4.0, whether or not that driver has a hosted device.
   Each driver reads its level there first. Before, only `rdcuehci`'s
   went there; the other two went to each device key when the machine
   value was absent. With no hosted device of a driver, the window shows
   the machine-wide value as the drivers read it, in the level line the
   window already uses for a device, and offers its levels; a level is
   written only for a driver whose choice was changed from the one the
   window showed when it was filled, not the registry read again,
   so a group left as it was never asks a second level of the value
   `rdcuxhci` and `rdcuehci` share (`tr_level_legacy_want`).
3. `RdcUsbIntelPortSwitchReady` is not offered on NT 3.1 to 4.0: the
   INF writes `0` in each controller's key there, and the host puts it
   back at every start.
4. An xHCI or CM row the installer's `/set` refuses on NT 3.1 to 4.0 is
   not offered there. The policy is the installer's: a row offered is one
   `inst_value_older_apply` takes, written machine-wide
   (`trs_legacy_machine`). Some refused rows are still queried by a
   driver there (`RdcUsbCmAsm4242Reads`, `RdcUsbAcpiTables`); the Tree
   follows the installer's policy for them, and a per-device value would
   not outlast a host start. The refused rows, among them
   `RdcUsbCmAsm4242Reads` and the message-signalled interrupt rows, were
   offered greyed or per device before.

## What stays

Windows 95, 98 SE, ME and 2000 and later keep their rules. The EHCI rows
keep record 0278's rule. The Settings window and `/set` keep one writer.
The messages keep their wording; the window's line for a driver with
no hosted device is the existing level line after "Now: " (the wording
register lists it).

## How it is tested

The host suite `test_trset` checks items 1, 3 and 4 on NT 3.1, 3.5,
3.51 and 4.0, with and without a hosted host interface and controller,
and the unchanged rules on 2000 and 98. `test_tr` checks item 2's
reading and choice for a driver with no hosted device: an absent value
shown and kept as the default, a value above 2 read as 2, another type
or an unread value checking no level, and a level written only when it
was changed. Item 2 and the window's writes
are read on an NT 4.0 guest by the old-systems Tree rig's settings leg
(`tests/guests/winwdm-usbd/run_oldtree.py --settings`), which reads the
machine key and every hosted device key apart from the Tree before and
after each step.

## Amendment: an open that asks for no access

On Windows NT 3.1 to 4.0 the Tree's first open of a hub asks for no
access ([issue 0123](../issues/0123-nt-xhci-hub-open-without-access.md)).
Such an open is given to the device object that carries the name, the
hub's PDO, and the requests on the handle go to the top of its stack.

**What changes.** On those systems alone `rdcuxhci.sys` completes CREATE,
CLOSE and CLEANUP on the PDO of its root hub and of an external hub with
success. The test is `RdcuCoexHubOpens` (`src/wdm/rdcu_coex.c`), over the
kernel fact the driver keeps from `DriverEntry`.

**What stays.** Every other request of such a PDO, every PDO of a device
that is no hub and every other system. The Tree keeps its second and
third try, for the drivers of earlier releases.

**How it is tested.** The host suite `test_coex` holds the test over
every request code. An NT 4.0 guest reads the opens with no access, with
read and with read and write access, with the driver before and after.
