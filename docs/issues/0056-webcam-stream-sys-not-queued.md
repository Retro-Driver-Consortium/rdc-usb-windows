# 0056 - The RDC webcam driver fails to start on Windows 98 SE

**State:** Open, not reproduced with the viewer rig's complete Windows KS
sources. Source completeness is the likely cause, and the two camera
devnodes in the earlier run remain a lead until the G16 fixture is read
again. The Windows 9x INF queues STREAM.SYS from Windows media.

In the earlier Windows 98 SE emulator reading with the G16 Brio YUY2
fixture, Setup retried source paths and the rig answered eight
"Skip File" prompts. The queue log (`sf-g16-98se-yuy2.log`, lines 61-83)
names no skipped files and records `G FIND name=rdcuvdu started=0 seconds=421`
and two camera devnodes. Incomplete KS sources are inferred from the
loose file list in the sweepfix lane's G16 scratch rig
(`rigs/g16/fx/leg.ps1`, lines 72-77), which omits the KS catalogs.

The two Windows 98 SE runs used the same `w98se-nonusb.qcow2` base,
EHCI controller and system. The rig, camera model (G16 Brio versus the
viewer's simulated UVC camera) and install sequence differed. The
viewer's 98 SE log shows one KS interface (line 99) and gives no devnode
count. The G16 Brio started with one camera devnode and two KS interfaces
on Windows 2000 (`sf-g16-2000-yuy2-r2.log`, lines 30-31).

The guest rig `tests/guests/video/run_view.py` in rdc-usb-function-drivers
made one QEMU emulator reading per system with a simulated UVC camera
attached through usbredir, `rdcuehci.sys` and `rdcuvdu.sys`. Both used
the rdc-usb-windows INF from commit `d8d7cc4f`, staged as
`rigs/pkg/rdcuvdu.inf` (SHA-256
`1a69b925acab87d55eda0eceac23517f35a1cd7cce692beb665206ed611e85ca`).

| System | Single emulator reading | Windows Setup CD cabinet | STREAM.SYS before camera plug |
|---|---|---|---|
| Windows 98 SE | `viewer-uvcsim-98se-r2.log` | `DRIVER20.CAB` | 39776 bytes, version `4.10.0.2222` |
| Windows ME | `viewer-uvcsim-me-r2.log` | `DRIVER7.CAB` | 42448 bytes, version `4.90.3000.0` |

The Windows Setup CD was present in both readings (`G MEDIA`, 98 SE
line 74 and ME line 67). The viewer rig supplied the loose KS files in
`C:\VIDPKG` and its `KS98` subfolder on 98 SE or `KSME` subfolder
on ME, from the `SETUP_MEDIA` lists in `run_view.py`. The 98 SE set
included both KS catalogs. The rig answered the copy prompts with
`C:\VIDPKG` (98 SE line 52 for `kstvtune.ax`, ME lines 43-44).
The camera bound, `rdcuvdu` started, its KS filter opened and the
VfW mapper was listed. A Video for Windows program read 30 frames on
each system.

The JPEG check failed in both readings because the viewer decoded the picture at the 16-colour display depth (`view=32x24x4`), a viewer-side limitation fixed by rendering into a 24-bit DIB. The Viewer section of rdc-usb-function-drivers design record 0075 (`docs/design/0075-camera-viewer.md`) describes the limit and fix and records the 24-bit result on Windows 2000.

Typical Windows 98 SE and ME Setup installs STREAM.SYS to
`System32\Drivers` through `subase.inf` (`[winbase]` queues `[wdm.files]`).
The file had the same size and version before and after camera Setup in
both readings. The copy path for a missing STREAM.SYS remains unread.

The driver imports Stream class functions from STREAM.SYS.
`ks.inf`'s `[KS.Registration]` and `kscaptur.inf`'s
`[KSCAPTUR.Registration]` on 98 SE omit it. The CD's `image.inf` queues
it in `[Intel.USBDCam.CopyDrivers]`, as does the Windows 98 DDK's
`BT829.INF` in `[BT829.CopyDrivers]`. `rdcuvdu.inf` queues the file from
Windows media and preserves an installed copy.
See [design record 0062, section 3](../design/0062-installer-stages-rdcuvdu.md#3-the-inf-question-1395).
