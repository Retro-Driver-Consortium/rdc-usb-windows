# tests/guests/names

A device's name from its product string, read in QEMU guests (`docs/roadmap.md`, task 3.6, its second case: a device no INF names). This project's package is installed by its own installer, as in the exit matrix, and QEMU's `usb-serial` is plugged into root port 1 of `qemu-xhci`. Its ids are FTDI's (`USB\VID_0403&PID_6001`); no INF of Windows 98 SE to 7 as installed on these images names them, and the package carries none, so the name the system shows for it is the one `rdcuxhci.sys` answers to `IRP_MN_QUERY_DEVICE_TEXT` (`src/wdm/rdcu_hcd_pdo.c`, `HcdDevicePdoPnp`): the device's product string. The first case, a device named by an INF of Windows' own, is read in the exit matrix (`tests/guests/matrix/`). Every run is an emulator reading. What was read with it is in [`docs/testing/device-names-product-string.md`](../../../docs/testing/device-names-product-string.md).

The rig is the exit matrix's (`tests/guests/matrix/README.md`, over reading E0's, `tests/guests/README.md`): `run_names.py` takes `run_matrix.py`'s run and puts this folder's legs on the medium. What it changes: the devices, `usb-serial` alone, its back end a null character device given on the command line and the device set `always-plugged` (in a first attempt on 2000 without it, whose folder was not kept, no device appeared under the root hub in the guest's tree); and the phases.

```
python tests\guests\installer\make_pkg.py --out <tree>\out --to <package>
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\names\run_names.py one --guest <profile> --base <image> --package <package> --e0cm <bin folder>\E0CM.EXE --work <work folder> --port <N> [--cdrom <iso>]
python tests\guests\names\run_names.py summary --work <work folder>
```

## The phases

1. `RDCUINST.EXE /yes`, as the matrix's.
2. The device tree; `usb-serial` plugged by the host, which writes QEMU's own account of it (`info usb`, its model description among it) to `host.log`; Windows' wizard for a new device walked to its end by the host as the matrix walks it, which leaves the device with no driver; after 120 s the device tree again (`E0CM.EXE tree`: each device's friendly name, else its description) and the device's registry key exported with `regedit /e` (`HKLM\SYSTEM\CurrentControlSet\Enum\USB\VID_0403&PID_6001` on 2000 to 7, `HKLM\Enum\USB\VID_0403&PID_6001` on 98 SE and ME). `E0 END`.

## Files

| File | What it does |
|---|---|
| `run_names.py` | `one`: one reading. `summary`: each reading's install exit code, the controller's name and problem, QEMU's model description, the device's entry in the tree and its `DeviceDesc` values, into `names.txt` and `names.json` in the work folder |
| `guest/NLEG.CMD` | The phases on 2000 to 7, put on the medium as `E0LEG.CMD` |
| `guest/NLEG.BAT` | The phases on 98 SE and ME, put on the medium as `E0LEG.BAT` |

A reading writes `<work>/<profile>/` as the matrix's does. The base images are only read. Nothing of it is tracked.
