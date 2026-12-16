# 0102 - Show the USB4 network device in USB Tree

**Status:** Proposed.

**Scope:** The USB Tree networking view from xHCI98 task 48.18 (xHCI98
3.6.0.0, commit 044021d0178de83f8c6b0818bc3aa1ecc10cc2f5), carried here
by the Tree arrival and the USB4 networking packages of record 0032.
It serves roadmap tasks 12.1 and 12.5.

The connection manager's read-only CM_QN_IOCTL already gives each NHI's
peer name and UUID where available, discovery and media state, the network
PDO's publication and open flags, and the service link. Show the network
device by its existing INF name and hardware ID in the service details.
If Windows has the PDO and no driver has opened the service, show that
the service is not open. In a link's details, show the adapter only for
the link carrying the network, using the service flag in that link entry.
Retain the
existing query version and the public snapshot's redaction of remote
names, UUIDs, and addresses.

Build the wire answer through the existing test builder and check the
Tree's parser and formatter with a bound active link, another peer, a
bound adapter with media down, an unbound PDO, and no PDO. Build the
32-bit and 64-bit Trees. A Windows 2000 pair run can call /report before
plug, after media up, and after unplug to capture private tree text.

Draft wording, with the details columns aligned by the formatter:

- Network device: not published
- Network device: Thunderbolt Networking (RDC)
- Hardware ID: RDCUCM\TBNET
- CM service: not open

The name and hardware ID are the NetDesc and model ID in rdcunet.inf,
rdcunet-amd64.inf and rdcunetw.inf.

## Amendment for rdc-winwdm 1.4

The maintainers dropped the Windows 95 and Windows NT 3.1 to 4.0 USB4
networking route before release. rdc-winwdm 1.4 has no NDIS host. The
hosted miniport INF and package parts described here are retired.
USB4 networking requires Windows 98 SE or later. The connection manager
still serves Windows 95 and Windows NT 3.1 to 4.0.

Setup removes the old miniport files on upgrade using the installed
file records and the existing ownership checks. The hosted connection
manager settings that enabled the miniport are retired. Verify that
the older Setup routes no longer offer networking, that an upgrade
removes the recorded files, and that the native routes still carry
and offer the miniport.
