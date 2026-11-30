# Installed-system boot converter on Windows 98 SE and ME

Task 11.37-R and design records 0002, section 9.8, and 0075.

## Earlier emulator readings

The diagnostic package with SETUP.EXE SHA-256
f4fab906199ddbf83303f9d795e672739953af9b00425e14989a518bc9f794ce
was read on disposable IDE overlays with an unbound xHCI controller
at 00:04.0. The serial captures used /convert /list and /convert /yes
with an explicit /controller:00:04.0.

- Windows 98 SE 4.10.2222, single reading: both commands returned 5
  with reason 3, the controller and IOS prerequisite messages and
  "No changes." The 1870-byte SYSTEM.INI was within the restore limit
  and the command floppy found no new boot artifacts.
- Windows Millennium 4.90.3000, two readings: both commands returned 5
  with "Cannot identify a supported Windows family and native width."
  The serial log did not contain the version API's return values.

## Stock refusal emulator readings

At source commit 6c6f6ac6, SETUP.EXE SHA-256
a35dadc4c93038305633200b322b332b56b896c632700f02215b6887a79ba7c5
was read on a disposable IDE overlay per system, with an unbound
xHCI controller at 00:04.0. On each overlay both /convert /list and
/convert /yes returned 5 with reason 3, item 0, the controller and
IOS prerequisite messages and "No changes." The command floppy
found no new boot artifacts.

- Windows 98 SE 4.10.2222, single reading: SYSTEM.INI was 1870 bytes.
- Windows Millennium 4.90.3000, single reading: SYSTEM.INI was 2025
  bytes and the converter reached preflight.

## Offline and host readings

The ME base winme-stock-base.qcow2, SHA-256
4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2,
was read without starting Windows. Convert the base to a private raw
copy with qemu-img convert -f qcow2 -O raw and extract
WINDOWS\SYSTEM\KERNEL32.DLL from the FAT partition. The DLL has SHA-256
8fa6c29b7977af9f1b6c350de0fcd40be6da8e8a5ddefe6ea61dde76eb9888ff
and product version 4.90.0.3000. Inspect the x86 export RVAs
233FDh (GetVersion), 21ACAh (GetVersionExA) and 26978h (GetSystemInfo).
The packed version has compatibility returns. The extended API
reports platform 1, major 4, build 045A0BB8h and minor 90 or 10,
depending on compatibility flags. The architecture field is 0 (Intel).

The test_boot9x host suite feeds both extended tuples through
RdcubWindowsInit and checks the W9X x86 route. It also checks the stock
ME inbox and a renamed NUSB INF, PCI and storage observation failures,
the package digest and the loss of Own proof on a later observation.
This is synthetic observer coverage.

The follow-up test_boot9x run passed 301 checks. It exercises the
98-style high word on an ME compatibility build, unreadable non-root
PCI entries, both binding and IOS messages in a single refusal, and
malformed LE name tables. Reinstating only the old build comparison
in a scratch copy failed the ME compatibility case. Reinstating only
the old LE check in another run failed the resident-DDB case.

The FD receipt preflight host run passed 383 checks in test_boot9x.
It covers duplicate and truncated descriptors, unsupported fields,
claim disagreement, malformed receipt lines, package and installed
digest mismatches, and both applied INF paths. It reads the zero-claim
refusal through the converter front end. A consistent all-one fixture
establishes both FD proof bits. The Windows handoff source proof stays
clear.

The follow-up host run passed 497 checks in test_boot9x. It changes
each binding value separately and checks a valid hub chain and two
storage units. A filter on either checked Enum key or a missing or
unrelated chain from the USB instance to the selected controller
produces the storage-route refusal after the storage files and
bindings pass. The suite also checks the same applied INF used twice,
the wrong PDR role, each installed image differing from the package
and a missing package digest row. The receipt refusal is checked
after a route passes.

The package used for this reading pinned FD commit fc06f70b. Its storage
images lacked boot descriptors and the package omitted RDCUMSBT.TXT.
The offline build at FD commit 09cf75a5 produced descriptors with
Bridge 0 and Handoff 0 and a receipt matching its four storage artifacts.
This reading used FD commit 770293e6. Its receipt and
descriptors are covered in the [pin reading](function-driver-pin-770293e6.md).

## Readings owed

Repeat the stock refusal on 98 SE and ME with the FD receipt check
unreached. Read the generated record 0075 INF and the SetupX binding
before and after cleanup. In the successful conversion reading on
each system, record the SetupX InfPath and InfSection for both FD
bindings and compare both applied INF copies byte for byte with
the stamped package INFs. Record whether SetupX uses a bare leaf
or an INF-relative path and where the applied copies are stored.
Successful conversion, USB starts, writes, shutdown and alternate-path
restore remain owed. The Windows controller and Own receipts remain
prerequisites for the source handoff proof.
