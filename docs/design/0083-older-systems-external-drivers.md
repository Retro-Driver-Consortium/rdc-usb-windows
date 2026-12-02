# 0083 - Selected external USB drivers on the older systems

Superseded for 0.1.2.0 and later (maintainers): the release carries no external drivers. See [design record 0137](0137-single-release-download.md).

**Status: Agreed under the standing instruction.** Tasks 19.1 and 19.7, parity rows 57 and 58.

## 1. Scope and decision

The console routes offer a driver only when its exact audited image is carried,
and leave it unticked. The user names a USB device model by VID and PID; NT binds every instance
of that exact model because its hosted key has no instance selector. Windows 95
also needs its existing instance path. No class-wide binding, filter installation,
manufacturer image alteration or extra distribution is introduced. The window
continues to direct these systems to the console. Existing controller, class,
settings and uninstall rules remain in force.

Candidates are libusb-win32 0.1.13.1 as rebuilt by usb-wdm-free (a direct application interface), FTDI's Windows 2000 bus image on NT. The Windows 98 FTDI stack is
attempted separately on Windows 95; its INF selects ftserial.sys and the
ftsenum filter and VCOMM VxDs, not a standalone ftdibus.sys binding. Only the
FT232 device 0403:6001 is offered for FTDI. A bus image's direct application
interface is attempted; its serial upper driver is not implied. A single FTDI
image cannot establish that every maker's driver works.

The external pin is 18838de2e83b8f166c2e2b81d14a9bb0a074dd47 of
rdc-usb-external-drivers. It contains no libusb image. libusb remains absent from
ordinary external downloads; a separately supplied image needs its own provenance
and the audited hash before it can be offered. No package pin is changed here.

## 2. Installation

libusb uses a small hosted INF with the selected hardware id alone. FTDI uses
its original FTDIBUS.INF parsed into NTI_DRV, with every Kept mark cleared
except the selected hardware id; its selected section retains the original
AddReg settings and Function flag. Its NT plan
uses the existing INF reader and Services\WDMHOST\Drivers writer, with Function
1, ImagePath and HardwareIds, and its record-before-write and hash rules. On
Windows 95 the INF uses *WDMKIT and NTMPDriver, goes in INF\OTHER, and is given
to the existing device installation helper for the selected instance. The image
is copied to SYSTEM32\DRIVERS. Hashes precede writes in the install record.
A failed copy cannot bind a device. Existing foreign destination images and
hosted keys are left alone. An optional choice with a conflicting destination
or binding, an unavailable image or an invalid id is skipped with a message;
the remaining install continues. Cancellation still stops the run. Digest
comparisons accept either hex letter case, including the installer's uppercase
SHA-256 output. NT external entries use the ordinary KEY, FILE and
INF records, so the existing uninstall removes recorded keys and only unchanged
recorded files. Windows 95 records the selected USB instance in CTL and the image
and generated INF in SUM before their writes. Its uninstall removes that instance
only while its loader is *WDMKIT and its image is the recorded libusb image;
without a record no external instance or image is removed. Other authors' files
are never inferred to be ours from their names. Cancellation, /list and /yes select no new driver.
External choices are asked before the final plan confirmation.

## 3. Import evidence and limits

Check each exact image's PE import directory against
`docs/gap-analysis/winwdm-names.csv`, then rdc-winwdm's actual tables:
`src/kernel/vxd_loader.c` and the stage2Exports tables it names on Windows 95;
`src/host/hexport.c`, its fallback tables and `src/host/hksusb.c` on NT.
USBD decorated aliases are answered by this project's
`src/wdm/usbd/rdcu_usbd.def` on Windows 95 and WhUsbdExports on NT.
The host source examined is commit f3269c950a77fcc1620de22edd78f3a48485eea2.

The Windows 2000 FTDI image imports ntoskrnl.exe!PsGetVersion. The Windows 95
backend has no entry for it; the NT backend has WhKernelFallback2's entry in
`src/host/hkernel2.c`. That image is excluded on Windows 95. The Windows 98
stack is a separate attempt, not a patched replacement or an offered bus image. Serial VCOMM VxDs,
WMI-dependent serial upper drivers, audio frameworks and KMDF are not installed
by this route. Other images need their own import and upper-side evidence.

## 4. Validation

Host cases cover candidate target selection, exact hashes, explicit device ids,
INF syntax and selected-id isolation, malformed input, absent images, and /list
and unattended choices. The host route suites compile the named production
functions verbatim with fixture files, registry values and helper results:
NT external_plan, external_install, write_driver and run_uninstall; Windows 95
external_available, external_pick, external_install and inst_w95_uninstall.
They cover record-before-write, failed staging without binding, optional
conflicts without refusal, and uninstall from the saved record, including
changed external images. The original pinned FTDIBUS.INF can be supplied by
RDCU_EXT_FTDI_INF, outside the tracked tree; its hash is checked before the
route parses it, narrows its ids and writes its hosted registry values.
Build the console with its original NT-compatible kit.
Queued single emulator attempts on NT 4.0 and Windows 95 OSR2 use qemu-xhci and
usb-serial. Attempt a libusb open and FTDI's device function, retain the loader
log and report failures at their observed layer. An import match, a successful
DriverEntry or an INF accepted alone is never reported as functional parity.
The test record holds observations and exact input hashes; record 0077 and the
older-systems user page name the resulting limits per system.

## 5. Exact inputs

The source repositories are
`https://github.com/Retro-Driver-Consortium/rdc-usb-external-drivers` at
18838de2e83b8f166c2e2b81d14a9bb0a074dd47 and
`https://github.com/yeokm1/usb-wdm-free` at
8f8ad83c33aa0f3f916b4b37bfa3caf1bdbee30b. No binary from either repository
is tracked here. The libusb image is that repository's rebuilt 0.1.13.1 image,
not a claim that it is upstream's original 0.1.12.2 image. It is used unchanged.

| Repository file | SHA-256 | Use |
|---|---|---|
| usb-wdm-free: free/generic/libusb0/w98se-me/LIBUSB0.SYS | 59a797c84f844be59aebfe7c4a1273a912b9ca43ba63e35db2972541fbdcb854 | Exact optional image on all five systems |
| external: serial/ftdi/w2k/i386/ftdibus.sys | 648d93bcbec0ce98d4f7e899f276a72f107a87c4215e07399961511da3c39fde | FTDI 2.6.0.0, NT only |
| external: serial/ftdi/w2k/ftdibus.inf | 28c5d483663f238eeb286d53d9a61e1618bfa914ac3128e774623bd09bb04600 | Original INF, selected-id plan only |
| external: serial/ftdi/w98se-me/ftserial.sys | 34fb8339a3a460c8ed80903de77c3b4c894a46e4fe293bc3269325c6c5c32451 | FTDI 1.9.6.1, Windows 95 attempt only |

`docs/testing/older-external-imports.csv` is the named import list extracted
from those images' PE import directories: 35 libusb entries, 86 entries of
ftserial.sys and 86 entries of the NT ftdibus.sys image. The module column
preserves what each descriptor names, including descriptors differing only in
case. Obtain an image from the named repository and commit, check its hash,
then read its IMAGE_IMPORT_DESCRIPTOR array and each named thunk; the CSV
contains facts about the images, not copied executable content.

For NT ftdibus.sys the CSV of the gap analysis needs the actual host tables
for IoAllocateWorkItem, IoFreeWorkItem, IoQueueWorkItem,
MmMapLockedPagesSpecifyCache and MmGetSystemRoutineAddress (hkernel.c), and
PsGetVersion (hkernel2.c). The three USBD names are in hksusb.c. On Windows 95
PsGetVersion remains unanswered. For the Windows 98 serial image, RtlUnwind
is in vxd_sehx.c and its USBD names are in this project's USBD export table.
Imports being answered establishes loader feasibility only; the VCOMM child
port and the application route are separate requirements.

## 6. The NT application limit

The single NT 4.0 emulator reading loaded and started the unchanged FTDI bus
image and enumerated its serial-port child. Its supplied D2XX client DLL could
not load: the displayed loader error names SETUPAPI.dll!CM_Get_Device_ID_ExA,
which that system's own SETUPAPI does not export. The probe was stopped by
that entry-point error before FT_Open; no data reached the USB serial sink.
This is a user-mode dependency limit, not an unresolved import of ftdibus.sys.
The bus image alone does not carry a working vendor application or a COM port.
An application with a compatible direct interface, or a user-mode stand-in,
is needed by a normal client; the test probe supplies only a bounded write.

The DLL is external: serial/ftdi/w2k/i386/ftd2xx.dll at the same external pin,
SHA-256 381117c743766e3a696609bb29ca075772aa603cff196e16c3854c06ee1ab254.
Its 123 named imports are the ftdi-client rows of the import CSV;
CM_Get_Device_ID_ExA is one of its SETUPAPI.dll entries. No DLL is added to a
release package or installed by the older route. The other named imports are recorded
without claiming each has been executed on every older system.

A separate NT 4.0 emulator reading used the observed WDMIF2 vendor link
without that DLL. The own probe's overlapped WriteFile returned four bytes,
application exit 0, and the USB serial sink received RDCU. This establishes
that exact driver's write function through a compatible direct client; it
supplies no general DLL substitute or COM-port upper driver.

The Windows 95 attempt prebound the original INF's hosted loader and filter
values. ftserial.sys resolved all 86 imports, and DriverEntry and AddDevice
returned success. Start then reached URB function 0000000B and the host logged
an unhandled access fault with bugcheck 0000001E, C0000005. The application was
not reached. This is a runtime host failure, not an unanswered image import.
The Windows 98 vendor stack remains outside the Windows 95 installer offer.
The exact observations and probe identities are in the test record.
