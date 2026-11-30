# Function-driver pin 770293e6

Roadmap task 8.8 and Windows design record 0012, section 11.2. The
Windows package pin moves from `39f5a0cf1a979ec1a4601d70a5a31a2d3022bd1e`
to `770293e61ba837fea05b05f3a2577e65889e92a3`. The maintainers renamed
the standalone camera viewer from `rdcuview.exe` to `rdcucam.exe`.
Both Windows controller builds used rdc-usb-core
`622b111018dabfe81b90ab7063fbe5a3281bed01` for this reading. See the
[later controller pin move](core-pins-685c3924.md).

The FD changes add its published `releases/` payload tree, reorganize
its standalone package into `98-me`, `nt-x86`, `nt-x64` and `tools`,
and make its text check skip published release binaries. FD commit
`d59d40c9` removes candidate files, including `uvcsim.py`. The FD
viewer guest rig falls back to its separately staged `UVCSIM.PY`
when the candidate is absent. Windows builds class files from FD source and uses its own
package layout. No Windows script or test consumes that candidate
model or the FD standalone package. Those FD repository changes
leave the Windows package inputs unchanged apart from the viewer
rename and the storage receipt's pin and rebuilt image digest.

## Host reading at 770293e6

Separate Windows 98-up class builds at both pins used the same kits
and DriverVer stamp. Each completed with zero compiler or linker
warnings. Each emitted 16 LNK4044 diagnostics in binary inspection
for the ignored nologo option.

Each build staged 24 class inputs, excluding compiler intermediates,
maps and logs. The only path changes are `video/rdcucam.exe` and
`video/rdcucam.imports` replacing the viewer and list under their old
names. The import list is byte-identical. Both IOS PDRs and all other
non-receipt, non-binary inputs match byte for byte. The six SYS images
differ only in their PE link timestamps and checksums. Each
`RDCUMSBT.TXT` names its build's pin and matches the SHA-256 hashes
of all four of its staged files, with Bridge 0 and Handoff 0.

The FD viewer check verified the x86 GUI subsystem version 4.00,
79 exact imports and no MSVCRT. The Windows import check also passed.
Packaging reused the existing Windows controller and installer outputs
with the rebuilt class stage. Both the release and QEMU packages carry
`rdcucam.exe` alongside the webcam driver and INF in `98-me/video`
and `nt-x86/video`. Each base archive contains the staged viewer
bytes in both folders.

## Earlier release 1 pin

The earlier Windows package pin moved from
`29fca38fb4a78e300c8c264261b6dc3e94768d53` to `39f5a0cf`. See the
[previous pin reading](function-driver-pin-29fca38f.md). The FD diff
from `3a947653` to `39f5a0cf` changes only `README.md` and
`docs/using/release-notes.md`. The source, INF and build files are
identical.

### Package inputs

- The 98-me and nt-x86 camera sets gain the x86 `rdcuview.exe` next to
  `rdcuvdu.sys` and its INF. The viewer supplies live preview, BMP
  snapshots, BMP and JPEG picture review, and `/list`, `/test` and
  `/view`. FD record 0075 covers the viewer, including the JPEG DIB
  renderer. Its import list comes from the pinned FD checkout.
- The storage IOS bridge and UAS port driver use the shared version
  source. The UAS script now adds the FD include directory itself.
  The storage sources restore the direct scatter path for the resident
  boot driver (FD record 0049), which is later-release work. The
  `RDCUMSBV.VXD` DDB for the BOOT download also takes its major and minor
  bytes from the shared version, changing from 1.0 to 0.1 (FD record 0072).
- The class resource versions use the FD release version 0.1.0.0 (FD
  record 0072). `rdcumsc.inf` and the Realtek INF `rdcurtsm.inf` now
  carry a DriverVer field. The UAC1 test INF also stages at 0.1.0.0.
  The storage receipt continues to bind the pin and the four staged
  storage artifacts by SHA-256.
- The full-scope audio image publishes Topology before Wave and rolls
  back failed publication and link registration when PortCls supplies
  the unregister interfaces (FD record 0066). The UAC1 test image uses
  the same registration order.

### Controller inputs

The xHCI pin moves from `d8c327fc8ff03b784dd09b33924b0e78a22187e4`.
The newer core sizes the xHCI common buffer for the controller's
scratchpads, handles short PCI identity reads on hot-plug slots, and
reads full configuration descriptors with controller-owned DMA.

The EHCI pin moves from `e32eb6fbbdb99f6bb0187508e87807d492afb5c5`.
That revision already carries the EHCI PCI ownership and full
configuration descriptor changes. The core source used by the EHCI
image is identical at the two revisions.

### Host reading at 39f5a0cf

The Windows 98-up class rebuild at this pin completed with zero
compiler or linker warnings. Binary inspection emitted 16 LNK4044
diagnostics for the ignored nologo option. Compared with the staged
images at the preceding FD commit, both IOS PDRs match byte for byte.
The other seven images differ only in their PE link timestamps and,
for the six SYS files, their PE checksums. The staged storage receipt
identifies the new pin.

The following host readings were made at the preceding FD commit.

The four rdcuxhci images and the two rdcuehci images built with zero
compiler or linker warnings. The class builds ran in both package
scopes. The FD import check matched all 60 x86 storage imports, and
the viewer check matched its 79 exact imports. The release and QEMU
Windows import checks and the build-path check passed.

The Windows xHCI suspend bridge, work-item and descriptor-door
suites passed on x86 and amd64. The EHCI stage, isochronous, PCI
and device-layer suites passed, including the amd64 device-layer
leg. The arrival checks verified 300 rows and 397 Git objects.
The installer arrival guard found zero differences.

Both 98-up archives passed their SHA256.TXT and ZIP checks. Each
contains both copies of the 24,576-byte viewer and a receipt that
matches its four storage files. Compared with the previous-pin 98-up
checkpoint, each archive went from 80 to 82 paths. The two viewer
paths account for the additions. The UAC1 test INF's version moves
from 0.1.2.0 to 0.1.0.0, and the storage and Realtek INFs gain
DriverVer at 0.1.0.0.
