# 0278 - USB Tree settings audit

**Status: Agreed** under the maintainers' blanket decision, an independent
review agreeing.

Expose the controller command timeout, CM networking, reachable adapter
settings and NT boot controls through the existing Settings and /set
paths. Give CM's interrupt input an explicit machine-wide row. Use
driver-specific keys and keep installer and boot transaction markers
read-only in reports. On NT 3.1 through 4.0, Settings and /set create Services\RdcUsb
for the machine-wide xHCI and CM inputs, even without a hosted device.
An ordinary EHCI setting uses a confirmed hosted controller driver key
when present and otherwise uses the numeric machine fallback. Logging
uses the machine key first. Show both stored sources in the saved reports.
Do not infer a hosted child key from ambiguous key forms. Check missing
keys, driver-key precedence and conflicting shared names on a fake registry.

Show UAS hardware overrides separately from the existing machine request
size control. Use the hosted storage driver key only for bindings Tree can
identify and whose keys it can resolve. Keep the existing writing and
read-back rules.

Add a shared report section for stored test inputs and service markers.
Report the registry readings with their keys so test inputs can be
diagnosed without assuming the running driver is a test build. Include
the logging block in the settings snapshot.

Check row eligibility, ranges, defaults, registry types and override
selection in the Tree host suites. Compile the Windows adapter with
the installed local tools where available. Guest verification is separate.

Resolve machine-wide write routes before applying a batch and refuse
different values for the same registry value. A machine interrupt change
takes a Windows restart. Elevated adapter changes carry the instance
IDs and driver keys displayed in Settings. Windows 95 offers native
client mode or off for CM networking. Both report writers emit registry
readings in bounded records independent of the Settings buffer.
Check the write and report routes against a fake registry and read the
last entry of a full controller fixture.

The Class drivers tab uses the Settings row model and pins the displayed
instance and driver key for elevation. Named saved-report lines carry
the registry path and the effective registry reading for each recognized
binding. Audio test records are diagnostic, including the saved level of
pair zero and the P01 through PFF names, and the capture map C suffixes.
The production audio binding's level callbacks do not access the registry.

## Mark service bridge requirement

Read RdcUsbCmBridgeReq from HKLM\System\CurrentControlSet\Services\RdcUsb
first, as the connection manager does and where Tree writes the machine
override. Use the NHI driver key only when the machine value is absent.
A zero-length REG_NONE counts as absent. An unusable machine value holds
the default of 1, including when the query buffer is too small. Accept
four-byte DWORD and binary values in the range 0 through 2, as the
connection manager does. Other mark service settings keep their routes.

Check the service reader with a fake registry for the old and current
machine paths, the driver-key fallback, invalid types and sizes, and
the accepted values.

The registry read audit in src/ found no other reader using the wrong
key for its intended writer. Services\USB\SilentClasses is the shared
Windows class list, and Setup uses Services\USB for legacy xHCI98
migration. The xHCI driver's RdcUsbUasPerf driver-key override applies to
controller counters. The hosted storage class counters use the same name
in the machine key.

## Registry destinations and saved reports

Preflight resolves the key and value for each write, including the
hardware-versus-software choice for class inputs. An elevated request
carries that destination and, for a device, its displayed instance and
driver key. Revalidate the request before any writes. Conflict checks,
writes and typed read-back use the same resolved destinations. Size the
request section for the full batch of pins and keep the reply bounded
independently.

Report the machine and controller EHCI values with their registry types
and separately show what the reader would select. An unresolved live
controller or incomplete view blocks an ordinary legacy NT EHCI edit
instead of sending it to the machine fallback. Shared command names
also use the known binding when its key is unresolved. A complete
view without a bound EHCI controller permits a fallback edit. Logging
uses the machine-wide key first. Ordinary per-controller edits are
unavailable on legacy NT until host replay preserves them. Stream the Settings section
in both saved reports.

Expose the Windows usbstor transfer cap for a confirmed VID/PID on a
drive bound to rdcuas on Windows 98, ME or Windows 2000 and later. Its
DWORD is shared by that VID/PID on the machine, including other Windows
storage drivers. Accept 65535 through 2097120 bytes in the editor.
Reports interpret values through the UAS reader maximum of 2097152. The UAS reader rounds to the nearest 4096 bytes and consumes it
only with bus transfer policy. Default removes the override. Advise
replugging affected drives. Printer reset policy is read at job
deletion. UAC3's install default on the hosted families is zero and its
reader fallback is one.

The HID INF seeds the defaults at the supported registration and
per-device locations. Tree reports candidates for the poll setting and
does not edit it until the first registration can be identified. The
stand-in reads the first registering minidriver's DriverEntry key once.
The USB core polling interval is a separate setting. Give the mouse
interval the same binding and key precedence as touch hold. Zero uses
the descriptor interval and stored values above 32 are held at 32.

Use the matching NetworkCards product and service entries to locate
existing legacy NT adapter Parameters keys. Pin the card identity,
service and destination for elevation. Write DWORDs, with an editor
maximum of 3600 on NT 3.1 and 60 on NT 3.50 through 4.0. Use those
maxima in the range label. Refuse a write to every adapter if the scan
cannot establish the full list. Other Settings edits do not depend on
that scan. Show the stored value and effective startup wait. NT 3.1
accepts up to 3600 in its configuration reader before the MAC startup
cap of 60. Both NT families use 10 at startup for an absent value or zero.
Keep the controller performance row scoped to xHCI and identify the
machine-wide input required by the hosted class counters.
Check the input boundaries, effective readings, adapter pinning, HID
key precedence, binary port-switch input and ambiguous PCI keys.

## Requests to other repositories

- rdc-usb-function-drivers, the HID INF shipped as the pinned
  `src/wdm/class/rdcuhdu.inf` copy. Seed `RdcUsbHidMouseInterval` as a DWORD
  of zero only when absent, preserving existing overrides. Take the
  change here with a new function-driver package pin.

- rdc-winwdm, `src/host/hpnp.c` (WhApplyAddReg) and `src/qa/hostctl.c`
  (AddReg import). Preserve
  per-instance overrides when replaying EHCI driver defaults. Carry the
  no-clobber intent from import through replay, seed missing values, and
  verify that an existing override remains effective after a host restart.
  A model AddReg template can cover multiple controllers.
- rdc-winwdm, `src/host/hmain.c` (query dispatch), `src/host/hbus.c`
  (live node lookup), `src/host/hpnp.c` (driver key) and a public
  protocol definition alongside `src/include/wkhostinv.h`. Expose a versioned read-only query that returns the
  exact `WH_NODE.KeyPath` used by `DevicePropertyDriverKeyName` for a live
  node. Bind replies to the current node number, device and instance IDs,
  and function service, under the host's node synchronization. Include
  PCI roots and USB children and report a stale or missing node explicitly.
  The text tree can show a PCI object number even when the key is derived
  from location, and child keys can be unique or parent-hashed. A host
  can expose inventory while still using numeric root keys. For a
  numeric instance, require a live inventory match, an existing
  location key and a confirmed absent numeric key. A stale location
  key alongside an existing numeric key leaves the root unresolved.
- rdc-usb-function-drivers, `src/basic/standin/hidclass/rdcuhcwd.c`.
  Record the DriverEntry path passed to HcSetup by the registration
  that initializes the stand-in and the poll interval it applies. Expose
  both in a versioned read-only status record tied to the currently
  loaded stand-in. Initialization can precede a registration failure,
  so later successful registrations do not identify the selected path. Tree needs the
  chosen key to edit the value for the next registration and the
  effective interval to distinguish stored settings from runtime state.

## Remaining coverage limits

Task 12.12 remains open. Ordinary legacy NT EHCI controller writes wait
for replay preservation. Root records with an explicit PCI location,
or with a live matching controller inventory record and unambiguous
registry keys, can be reported.
A numeric display instance without that evidence waits for the exact-key
query. Hosted NT child class and UAS paths also wait for that query.
HID polling waits for the first-registration status above.

Setup, the boot converter and Tree also read names provided by
enumeration, transaction records, Windows device metadata and callers.
Installer journals and rollback images contain state used for recovery,
including opaque saved registry data. The USBD helper can read any
name supplied by a client from a caller-supplied key. There is no
finite set of setting names for either route. Source-unavailable
optional drivers cannot be inventoried from the package metadata.
The IOS side handoffs and mark hold acknowledgements are also
reported as runtime records.

The host readings are recorded in
[USB Tree settings registry readings](../testing/tree-settings-audit.md).
