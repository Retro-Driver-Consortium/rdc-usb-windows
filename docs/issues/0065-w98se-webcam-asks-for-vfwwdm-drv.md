# 0065 - Windows 98 SE and ME, the webcam driver asks for vfwwdm.drv and the Windows CD does not satisfy it

**State:** Fixed in 0.1.2.0 (INF change). Reported on real Windows 98 SE with 0.1.1.0.

## Seen

On Windows 98 SE, installing the RDC webcam driver (`rdcuvdu.inf`, 0.1.1.0) makes the Add New Hardware wizard ask for `vfwwdm.drv`. Pointing the wizard at the CD's `WIN98` folder does not find it.

## Cause

`rdcuvdu.inf` includes Windows' `ks.inf` and `kscaptur.inf`, so the wizard also copies the capture files `kscaptur.inf` lists. On 98 SE and ME the Windows file lists are split over three INFs, and `kscaptur.inf` itself names all three (`LayoutFile=layout.inf,layout1.inf,layout2.inf`). Read on the 98 SE CD (4.10.2222) and the ME CD (4.90.3000):

| File | Listed in |
|---|---|
| `vfwwdm.drv` | `layout2.inf` only (98 SE: `vfwwdm.drv=16,,15664`; ME: `vfwwdm.drv=6,,15936`) |
| `kstvtune.ax`, `ksxbar.ax`, `kswdmcap.ax` | `layout1.inf` only |
| `vfwwdm32.dll`, `stream.sys`, the files `ks.inf` copies | `layout.inf` |

`rdcuvdu.inf` 0.1.1.0 declared only `LayoutFile=layout.inf`. Windows therefore could not place `vfwwdm.drv` (and the three `.ax` files) on its own CD, and the wizard fell back to the driver's own disk, which does not hold them.

## Fix

0.1.2.0: `rdcuvdu.inf` declares `LayoutFile=layout.inf,layout1.inf,layout2.inf`. Setup's copy of the INF on 98 SE and ME sets the source disk path in `[SourceDisksNames]` to the shared `USBDRV\98-ME` folder under the install folder and preserves the Windows layout declaration (design record 0002, sections 9.9 and 9.11). If the wizard asks for the staged RDC webcam driver files, point it at that shared folder. Emulator readings on 98 SE and ME with the Windows CD attached are in [the test record](../testing/webcam-layout-98-me.md): on 98 SE the 0.1.1.0 INF asked for `kstvtune.ax`, `ksxbar.ax`, `kswdmcap.ax` and `vfwwdm.drv` and no CD folder satisfied it; on ME (whose base already holds `vfwwdm.drv`) it asked for the three `.ax` files; the 0.1.2.0 INF asked for none of them on either system. The same INF is used on Windows 2000 and XP, where one reading each with the new INF showed no Windows-file prompt.

The other function-driver INFs that include a Windows INF were checked: `ks.inf` copies only files listed in `layout.inf`; `wdmaudio.inf`'s registration sections copy nothing; `rdcuptpm.inf` and `rdcuflpm.inf` already name all three layout files. No other INF needed the change.

## Workaround for 0.1.1.0

Take the files off the Windows CD and point the wizard at the folder that holds them. From a command prompt, with the CD in drive D:

```
MD C:\TEMP
EXTRACT /L C:\TEMP D:\WIN98\DRIVER16.CAB vfwwdm.drv
EXTRACT /L C:\TEMP D:\WIN98\DRIVER11.CAB kstvtune.ax ksxbar.ax kswdmcap.ax
```

Then, when the wizard asks for `vfwwdm.drv` (or one of the three `.ax` files), type `C:\TEMP` in **Copy files from** and click **OK**. On Windows ME use the CD's `WIN9X` folder with `DRIVER6.CAB` for `vfwwdm.drv` and `DRIVER5.CAB` for the three `.ax` files. These are the cabinets the disk numbers in `layout1.inf` and `layout2.inf` name (disk 16 and disk 11 on 98 SE; disk 6 and disk 5 on ME).

(maintainers)
