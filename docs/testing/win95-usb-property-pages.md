# Windows 95 USB property pages

Design record 0095, and rows 9 and 12 of record 0077.

## Host readings

The Win16 page provider built. Its 26 imports matched the Windows 95
first-release and OSR2 export tables. The x86 installer also built and
its 107 imports matched its list. The eight older-system INF checks
passed. Two changed copies of the xHCI INF were refused: a hub with the
controller callback, and a controller registering the provider in its
NT section.

The rebuilt host suites gave 115 passing legs with 173092 checks.
The Windows 95 installer fixture gave 133 checks, including removal
of the unchanged DLL with ownership recorded and preservation of a
changed DLL, a DLL without recorded ownership, and a DLL after record
loss. One other leg, `test_platxhci`, gave 50 checks and one failure:
its xHCI timer predicate. The same assertion failed with the timer
suite's source inputs taken from the unmodified branch tip.

The bandwidth arithmetic suite gave 79 checks. The text, roadmap,
arrival and platform checks passed. Both staged host INFs passed the
DriverVer check. The settings check reports the same three faults on
the unchanged branch tip: two stale UAS exemption rows, and no reader
or installation-file writer for RdcUsbPrinterResetOnCancel.

## Initial Windows 95 OSR2 reading

Single emulator reading on Windows 95 OSR2 with rdc-winwdm, an xHCI PCI
function (1B36:000D), a four-port root hub and a high-speed external hub
(0409:55AB, single transaction translator). The controller was installed
by the hardware wizard from the older-systems xHCI INF. The wizard and a
follow-up start used overlays of the same installation. The controller,
root hub and external hub each reported START_DEVICE 00000000.

The controller's PCI instance had driver key USB\0000. Device Manager
showed its Advanced tab, initially Standard. Selecting Detailed and
confirming with OK changed RdcUsbLogVerbosity in that key from four
binary bytes 01,00,00,00 to 02,00,00,00, read back by separate registry
exports. The class keys USB\0001 and USB\0002 registered HubPage. Device
Manager showed Power on both. Both pages initially reported unavailable
hub power data. The hardware keys exported the expected hub SymbolicName
values; the display of live hub data is a separate reading.

The installed provider image of this reading has SHA-256
`23e615236c0d239ee68596b0f37ec72dda85bc491c54e4accef45158b6fbccb9`.

## Rebuilt provider on Windows 95 OSR2

The same emulator installation was started with the provider using
explicit flat pointers for its gateway calls. The controller and both
hubs reported START_DEVICE 00000000. Device Manager Power showed the
root hub as self-powered with four ports. Port 3 held the external hub
and showed 0 mA requested. The other three ports were empty. The
external hub was shown as self-powered with eight empty ports.
Advanced showed port 3, USB ID 0409:55AB, at an estimated 1 percent
periodic bandwidth. Changing Detailed back to Standard and confirming
with OK changed USB\0000 RdcUsbLogVerbosity from 02,00,00,00 to
01,00,00,00 in independent registry exports.

This provider image has SHA-256
`b1e90ec0c45225c02ec2fae5f16b96480596bb7bd886772cb2f88843043478dd`.
A further start of the same installation read the final layout. It showed
the full logging label on its second row and the same figures on
Advanced and both Power pages. Before and after exports again showed
the controller's logging level changing from 02,00,00,00 to 01,00,00,00.
The final provider image has SHA-256
`e0c2132634d90d3e4ee5a02d8496598cb5b11ef43475fb2a8b1ee5e30597f88f`.

The Windows 95 EHCI page path and a physical machine were not read.

## SuperSpeedPlus mapping and package preflight

The rebuilt Win16 provider passed its 26-import check against the
Windows 95 first-release and OSR2 exports. Its SHA-256 is
`55d3fc0d1fd8ec41d2d896ad3bd1c1dfc3ffb65a8d8e9bdc656f4d99358aebb6`.
The x86 installer built and all 107 imports matched its list. The
eight older-system INF checks and both staged host INFs' DriverVer
checks passed.

The host suites gave 115 passing legs with 173098 checks. The
bandwidth suite passed 85 checks, including the Win9x connection
speed encodings for both SuperSpeed and SuperSpeedPlus. The Windows
95 installer ownership suite passed 133 checks. A separate host
fixture outside the tree compiled copies of the Windows 95 route's
package read and hash functions against the route's helpers. It passed
eight checks, including a missing or unreadable provider, a complete
package, and a provider removed after preflight. No tracked suite covers
the new installer refusal. The Windows 95 external-driver suite stubs
both functions.
The same xHCI timer assertion as above failed. The settings check
scanned the provider and reported the same three baseline faults.

The OSR2 readings above used a high-speed hub. That speed retains its
mapping and percentage basis. The SuperSpeedPlus estimate was checked
in the host suite. There was no additional guest reading.
