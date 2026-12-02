# The webcam INF's layout files on Windows 98 SE and ME: emulator readings

Issue 0065. Whether the Add New Hardware wizard finds the Windows capture files (`vfwwdm.drv`, `kstvtune.ax`, `ksxbar.ax`, `kswdmcap.ax`) on the Windows CD when it installs `rdcuvdu.inf`, with the 0.1.1.0 INF (`LayoutFile=layout.inf`) and with the 0.1.2.0 INF (`LayoutFile=layout.inf,layout1.inf,layout2.inf`, commit `6b9d267b`).

## What was run

One emulator reading per system and INF, each on a fresh overlay of the system's base, with the Windows CD attached and no loose Windows capture files anywhere (the rig's CD-only staging): Windows 98 SE 4.10.2222 with its CD (`WIN98`, the guest saw `DRIVER20.CAB`), Windows ME 4.90.3000 with its CD (`WIN9X`, `DRIVER7.CAB`). The controller was `rdcuehci.sys` staged first; the camera was a simulated USB Video Class camera (YUY2 only) attached through usbredir; `rdcuvdu.sys` was the 0.1.1.0 file in all four readings. The two packages differ only in `rdcuvdu.inf`: SHA-256 `b8dbd4415db36d7b0db78e7dd59bc2a1ac14b6ecb302ea923925d9ae935d9ffd` (0.1.1.0 as released) and `4368716e343b4579a3a57441396e0fcac1fd0174f97597d7ed99470ddfab342f` (the 0.1.2.0 INF, with the rig's own `DriverVer` stamp, date and version 0.1.1.0). The rig answered each copy prompt with the package folder first (`C:\VIDPKG`, as a user falling back to the driver's disk), then each drive letter D: to M: with the CD's folder, then Windows' cabinet cache, then pressed Skip File. Each prompt was kept as a screenshot with its text read by OCR.

## Windows 98 SE

| INF | Result |
|---|---|
| 0.1.1.0 | Prompts for `kstvtune.ax` (13 tries), `ksxbar.ax` (13), `kswdmcap.ax` (13) and `vfwwdm.drv`, each exhausting every folder, including the CD's `WIN98` on every drive letter; four Skip File answers. `vfwwdm.drv` was absent from `C:\WINDOWS\SYSTEM` before and after. The camera still started (`rdcuvdu`, after 1339 s of waiting on the prompts). |
| 0.1.2.0 | One prompt only, for `rdcuvdu.sys`, the package's own disk (an Insert Disk box, then the copy box the package folder answered). No prompt for any Windows file. `vfwwdm.drv` absent before the install and present in `C:\WINDOWS\SYSTEM` after. The camera started after 73 s. |

The prompt text 0.1.1.0 showed for `vfwwdm.drv`: "The file 'vfwwdm.drv' on Retro Driver Consortium USB Video Class camera driver cannot be found. Setup could not find a file on the specified path. If the path appears below, make sure it is correct. Click OK to try copying again." with **Copy files from** `C:\VIDPKG` and the buttons OK, Cancel, Skip File, Details and Browse. The first prompt of the run was the same text for `kstvtune.ax`, with "Insert Retro Driver Consortium USB Video Class camera driver in the selected drive and click OK" in place of the second sentence.

## Windows ME

The ME base already holds `vfwwdm.drv`, so it cannot show that file. With 0.1.1.0 the wizard asked for `kstvtune.ax` ("The file 'kstvtune.ax' was not found. Windows needs the disk labeled 'Retro Driver Consortium USB Video Class camera driver' to continue.") and kept asking through the CD folder on each drive (`D:\WIN9X` to `M:\WIN9X`) until Skip File; the reading ended on the next prompt (`kswdmcap.ax`) with the camera not started. With 0.1.2.0 the only prompt was for `rdcuvdu.sys`, the camera started after 36 s and `vfwwdm.drv` was present. The reading's own check reported one failure, a first prompt whose text OCR could not read (a ScanDisk screen the watcher took for a copy prompt); every other check passed.

## Windows 2000 and XP

These systems share `rdcuvdu.inf`'s `[Version]` section, so they also read the three-name `LayoutFile`. One emulator reading each with the 0.1.2.0 INF and the same simulated camera and `rdcuehci.sys`, through the viewer path (no Windows CD; no copy prompt appeared to be answered): Windows XP RTM x86 and Windows 2000 SP3 (RDC controller mode; the SP3 logon DLL failure, msgina.dll, hit the setup, setup-2 and b2 boots, each got a warm restart and then a cold start, and the camera install was read on the last boot, b2-start2). On both, the Found New Hardware wizard ran for the camera and no Windows-file copy prompt appeared (the pages the rig kept: on XP the welcome and completing pages; on 2000 the welcome, driver search, search results and install pages, the Digital Signature Not Found box and the logon DLL failure box; none was a copy prompt). `rdcuvdu` started after 61 s on XP and 65 s on 2000, and the viewer's test read 30 frames with BMP and JPG pictures on both. The 2000 leg's own check reported one failure, a guest reset when it shut down (`guest-reset`) after every other check passed. The 0.1.1.0 INF was not read on 2000 (the control leg is not part of this record); on XP its control leg stopped at the first boot, before the camera, so it shows nothing.

## What was not read

- Real hardware (the report came from real Windows 98 SE) with 0.1.2.0.
- Windows 98 first edition.

(maintainers)
