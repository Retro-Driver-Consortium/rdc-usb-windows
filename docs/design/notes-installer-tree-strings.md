# Notes: installer, USB Tree and boot converter wording register

External drivers removed in 0.1.2.0 (maintainers). See [design record 0137](0137-single-release-download.md).

The maintainers' approval of the inventoried wording is recorded in `roadmap.md`, question 30. This register also preserves earlier mechanical proposals. The retired installer arrival tool first generated the inventory from the files of `src/installer` and `src/tree` as they arrived from the xHCI98 3.6.0.0 snapshot. Update this register directly. The [source table](../provenance/source-files.tsv) identifies the arrived files.

The arrival applied the decided names only (`src/installer/README.md`, "Names"): the settings of design record 0001, section 6.2, the files, service, ids and device names of section 6.1, the key for every controller at once, the names Device Manager shows and the INF's `Mfg` and disk name (section 6.3), `CompanyName` and `LegalCopyright` in the version resources, the version 0.1.0.0; and the names of the programs, their files, keys, folders and objects (maintainers: "Accept as proposed", put to them as XHCITR -> RDCUTREE, XHCIWIZ -> RDCUWIZ, XHCIINST -> RDCUINST, XHCIDI -> RDCUDI; Software\xhci98 -> Software\RdcUsb; C:\XHCI98 -> C:\RDCUSB; with the statement that the full list of names in this file follows the same pattern), through the map rows of kind `name` in `scripts/arrival-installer/renames-additions.json`. That decision covered names. The later wording approval is recorded in roadmap question 30.

## The strings

Each string, or run of adjacent C literals read as one, that names xHCI98 or one of its programs, with line numbers in the current sources. The proposed text is made mechanically: `xHCI98` becomes `RDC USB`, the driver's service `xhci98` becomes `rdcuxhci`, and each program takes the name proposed for it below; it is a starting point for the wording, not a wording. `\n` and the other escapes are the C source's. 345 rows.

| Where | Shown in | Source text | Proposed text |
|---|---|---|---|
| `src/installer/INSTALL.BAT:54` | INSTALL.BAT's messages | `if not exist TOOLS\RDCUINST\RDCUINST.EXE goto nodir` | `if not exist TOOLS\RDCUINST\RDCUINST.EXE goto nodir` |
| `src/installer/INSTALL.BAT:64` | INSTALL.BAT's messages | `if not exist TOOLS\RDCUINST\RDCUWIZ.EXE goto nodir` | `if not exist TOOLS\RDCUINST\RDCUWIZ.EXE goto nodir` |
| `src/installer/INSTALL.BAT:68` | INSTALL.BAT's messages | `start /w TOOLS\RDCUINST\RDCUWIZ.EXE %1 %2 %3 %4 %5 %6 %7 %8 %9` | `start /w TOOLS\RDCUINST\RDCUWIZ.EXE %1 %2 %3 %4 %5 %6 %7 %8 %9` |
| `src/installer/INSTALL.BAT:73` | INSTALL.BAT's messages | `TOOLS\RDCUINST\RDCUINST.EXE /dir %XDIR% %2 %3 %4 %5 %6 %7 %8 %9` | `TOOLS\RDCUINST\RDCUINST.EXE /dir %XDIR% %2 %3 %4 %5 %6 %7 %8 %9` |
| `src/installer/INSTALL.BAT:80` | INSTALL.BAT's messages | `TOOLS\RDCUINST\RDCUINST.EXE /toomany` | `TOOLS\RDCUINST\RDCUINST.EXE /toomany` |
| `src/installer/INSTALL.BAT:92` | INSTALL.BAT's messages | `set "XEXE=RDCUINST.EXE"` | `set "XEXE=RDCUINST.EXE"` |
| `src/installer/INSTALL.BAT:93` | INSTALL.BAT's messages | `set "XWIZ=RDCUWIZ.EXE"` | `set "XWIZ=RDCUWIZ.EXE"` |
| `src/installer/INSTALL.BAT:95` | INSTALL.BAT's messages | `if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XEXE=RDCUIN64.EXE"` | `if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XEXE=RDCUIN64.EXE"` |
| `src/installer/INSTALL.BAT:96` | INSTALL.BAT's messages | `if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XWIZ=RDCUWZ64.EXE"` | `if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XWIZ=RDCUWZ64.EXE"` |
| `src/installer/INSTALL.BAT:98` | INSTALL.BAT's messages | `if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "XEXE=RDCUIN64.EXE"` | `if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "XEXE=RDCUIN64.EXE"` |
| `src/installer/INSTALL.BAT:99` | INSTALL.BAT's messages | `if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "XWIZ=RDCUWZ64.EXE"` | `if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "XWIZ=RDCUWZ64.EXE"` |
| `src/installer/INSTALL.BAT:103` | INSTALL.BAT's messages | `if not exist "%~dp0tools\rdcuinst\%XWIZ%" (` | `if not exist "%~dp0tools\rdcuinst\%XWIZ%" (` |
| `src/installer/INSTALL.BAT:104` | INSTALL.BAT's messages | `echo %~dp0tools\rdcuinst\%XWIZ% is missing. Unzip the whole package and` | `echo %~dp0tools\rdcuinst\%XWIZ% is missing. Unzip the whole package and` |
| `src/installer/INSTALL.BAT:109` | INSTALL.BAT's messages | `"%~dp0tools\rdcuinst\%XWIZ%" %*` | `"%~dp0tools\rdcuinst\%XWIZ%" %*` |
| `src/installer/INSTALL.BAT:113` | INSTALL.BAT's messages | `if not exist "%~dp0tools\rdcuinst\%XEXE%" (` | `if not exist "%~dp0tools\rdcuinst\%XEXE%" (` |
| `src/installer/INSTALL.BAT:114` | INSTALL.BAT's messages | `echo %~dp0tools\rdcuinst\%XEXE% is missing. Unzip the whole package and` | `echo %~dp0tools\rdcuinst\%XEXE% is missing. Unzip the whole package and` |
| `src/installer/INSTALL.BAT:119` | INSTALL.BAT's messages | `"%~dp0tools\rdcuinst\%XEXE%" /dir %XDIR% %*` | `"%~dp0tools\rdcuinst\%XEXE%" /dir %XDIR% %*` |
| `src/installer/README.TXT:1` | the readme the package carries | `RDCUWIZ and RDCUINST - install, update or uninstall the RDC USB drivers` | `RDCUWIZ and RDCUINST - install, update or uninstall the RDC USB drivers` |
| `src/installer/README.TXT:26` | the readme the package carries | `folder (C:\RDCUSB unless you choose another), adds that folder to the` | `folder (C:\RDCUSB unless you choose another), adds that folder to the` |
| `src/installer/README.TXT:29` | the readme the package carries | `RDCUDI.EXE. A device the helper cannot install gets its Device Manager` | `RDCUDI.EXE. A device the helper cannot install gets its Device Manager` |
| `src/installer/README.TXT:34` | the readme the package carries | `Windows 95 installation, including use of RDCUDI.EXE on Windows 95, is` | `Windows 95 installation, including use of RDCUDI.EXE on Windows 95, is` |
| `src/installer/README.TXT:44` | the readme the package carries | `device installer with the helper RDCUDI.EXE. A controller another driver` | `device installer with the helper RDCUDI.EXE. A controller another driver` |
| `src/installer/README.TXT:180` | the readme the package carries | `RDCUWIZ.EXE    the window: Windows 98 SE, ME, 2000, XP, 32-bit Vista` | `RDCUWIZ.EXE    the window: Windows 98 SE, ME, 2000, XP, 32-bit Vista` |
| `src/installer/README.TXT:181` | the readme the package carries | `to 10 (on 64-bit Windows it starts RDCUWZ64.EXE itself)` | `to 10 (on 64-bit Windows it starts RDCUWZ64.EXE itself)` |
| `src/installer/README.TXT:182` | the readme the package carries | `RDCUWZ64.EXE   the window: Windows XP x64, and Vista x64 to 10 x64` | `RDCUWZ64.EXE   the window: Windows XP x64, and Vista x64 to 10 x64` |
| `src/installer/README.TXT:183` | the readme the package carries | `RDCUINST.EXE   the console tool, for scripts: 32-bit Windows` | `RDCUINST.EXE   the console tool, for scripts: 32-bit Windows` |
| `src/installer/README.TXT:184` | the readme the package carries | `RDCUIN64.EXE   the console tool: 64-bit Windows` | `RDCUIN64.EXE   the console tool: 64-bit Windows` |
| `src/installer/README.TXT:186` | the readme the package carries | `RDCUDI.EXE     Windows 95, 98 SE and ME only: the helper that installs a` | `RDCUDI.EXE     Windows 95, 98 SE and ME only: the helper that installs a` |
| `src/installer/README.TXT:188` | the readme the package carries | `RDCUDI.EXE     Windows 98 SE and ME only: the helper that installs a` | `RDCUDI.EXE     Windows 98 SE and ME only: the helper that installs a` |
| `src/installer/README.TXT:201` | the readme the package carries | `Unzip the WHOLE package first: Setup runs only from its own tools\rdcuinst` | `Unzip the WHOLE package first: Setup runs only from its own tools\rdcuinst` |
| `src/installer/README.TXT:227` | the readme the package carries | `uninstalled xHCI98 left (where any was found), and` | `uninstalled RDC USB left (where any was found), and` |
| `src/installer/README.TXT:280` | the readme the package carries | `release has up to three downloads: xhci98-<version>.zip, -free.zip, which` | `release has up to three downloads: rdcuxhci-<version>.zip, -free.zip, which` |
| `src/installer/README.TXT:354` | the readme the package carries | `package), /leftovers (the box that removes what an uninstalled xHCI98 left,` | `package), /leftovers (the box that removes what an uninstalled RDC USB left,` |
| `src/installer/README.TXT:367` | the readme the package carries | `xHCI98 is installed it upgrades it only with /upgrade; without the switch` | `RDC USB is installed it upgrades it only with /upgrade; without the switch` |
| `src/installer/README.TXT:387` | the readme the package carries | `RDCUINST.EXE /dir 98-me       the console tool run directly names its` | `RDCUINST.EXE /dir 98-me       the console tool run directly names its` |
| `src/installer/README.TXT:390` | the readme the package carries | `RDCUIN64.EXE; another Windows' folder is` | `RDCUIN64.EXE; another Windows' folder is` |
| `src/installer/README.TXT:464` | the readme the package carries | `command: it stops with exit code 1. Run TOOLS\RDCUINST\RDCUINST.EXE` | `command: it stops with exit code 1. Run TOOLS\RDCUINST\RDCUINST.EXE` |
| `src/installer/README.TXT:472` | the readme the package carries | `TOOLS\RDCUINST\RDCUSCR.EXE runs the install, update or uninstall as INSTALL` | `TOOLS\RDCUINST\RDCUSCR.EXE runs the install, update or uninstall as INSTALL` |
| `src/installer/README.TXT:477` | the readme the package carries | `(RDCUTR32 /devices) and stops one (RDCUTR32 /eject "id=<instance id>").` | `(RDCUTR32 /devices) and stops one (RDCUTR32 /eject "id=<instance id>").` |
| `src/installer/README.TXT:478` | the readme the package carries | `Where xHCI98 is installed, give /upgrade to replace it; without the switch` | `Where RDC USB is installed, give /upgrade to replace it; without the switch` |
| `src/installer/README.TXT:607` | the readme the package carries | `(HKLM\System\CurrentControlSet\Services\RdcUsb), which every controller's` | `(HKLM\System\CurrentControlSet\Services\RdcUsb), which every controller's` |
| `src/installer/README.TXT:660` | the readme the package carries | `Setup asks where to install the RDC USB tools: RDC USB Tree (RDCUTR32.EXE,` | `Setup asks where to install the RDC USB tools: RDC USB Tree (RDCUTR32.EXE,` |
| `src/installer/README.TXT:661` | the readme the package carries | `or RDCUTR64.EXE on 64-bit Windows), which starts at login, Setup itself,` | `or RDCUTR64.EXE on 64-bit Windows), which starts at login, Setup itself,` |
| `src/installer/README.TXT:666` | the readme the package carries | `removes only what Setup put there. The default is C:\RDCUSB on the drive` | `removes only what Setup put there. The default is C:\RDCUSB on the drive` |
| `src/installer/README.TXT:673` | the readme the package carries | `it is missing, and records it in the registry (HKLM\Software\RdcUsb,` | `it is missing, and records it in the registry (HKLM\Software\RdcUsb,` |
| `src/installer/README.TXT:676` | the readme the package carries | `An earlier test build put the tools in C:\WINDOWS\XHCI98 (your Windows` | `An earlier test build put the tools in C:\WINDOWS\RDCUSB (your Windows` |
| `src/installer/README.TXT:683` | the readme the package carries | `C:\WINDOWS\XHCI98, because Windows remembers that place.` | `C:\WINDOWS\RDCUSB, because Windows remembers that place.` |
| `src/installer/README.TXT:764` | the readme the package carries | `5  xHCI98 is installed, or Setup could not read whether it is: the run` | `5  RDC USB is installed, or Setup could not read whether it is: the run` |
| `src/installer/README.TXT:775` | the readme the package carries | `Every run except /list adds to RDCUINST.LOG at the root of the system` | `Every run except /list adds to RDCUINST.LOG at the root of the system` |
| `src/installer/README.TXT:776` | the readme the package carries | `drive (C:\RDCUINST.LOG on most machines). On 98 SE and ME, if that file` | `drive (C:\RDCUINST.LOG on most machines). On 98 SE and ME, if that file` |
| `src/installer/README.TXT:777` | the readme the package carries | `cannot be written, the log goes to RDCUINST.LOG in the temp folder` | `cannot be written, the log goes to RDCUINST.LOG in the temp folder` |
| `src/installer/rdcu_inst_core.c:7508` | the installer | `RdcUsb-test.cer` | `RdcUsb-test.cer` |
| `src/installer/rdcu_inst_core.c:7508` | the installer | `RdcUsb-test.cer` | `RdcUsb-test.cer` |
| `src/installer/rdcu_inst_core.c:7574` | the installer | `RDCUTR64.EXE` | `RDCUTR64.EXE` |
| `src/installer/rdcu_inst_core.c:7574` | the installer | `RDCUTR32.EXE` | `RDCUTR32.EXE` |
| `src/installer/rdcu_inst_core.c:8348` | the installer | `  On Windows 98 SE and ME: a full path with short names (8 characters plus\n  a 3-character extension) and no spaces, such as C:\\RDCUSB.\n` | `  On Windows 98 SE and ME: a full path with short names (8 characters plus\n  a 3-character extension) and no spaces, such as C:\\RDCUSB.\n` |
| `src/installer/rdcu_inst_core.c:8486` | the installer | `a drive's root cannot be used; choose a folder such as C:\\RDCUSB` | `a drive's root cannot be used; choose a folder such as C:\\RDCUSB` |
| `src/installer/rdcu_inst_core.c:8504` | the installer | `enter a full path such as C:\\RDCUSB` | `enter a full path such as C:\\RDCUSB` |
| `src/installer/rdcu_inst_core.c:8526` | the installer | `\\RDCUSB` | `\\RDCUSB` |
| `src/installer/rdcu_inst_core.c:8716` | the installer | `RDCUDI-JOB 1\r\nJOB ` | `RDCUDI-JOB 1\r\nJOB ` |
| `src/installer/rdcu_inst_core.c:8874` | the installer | `RDCUDI` | `RDCUDI` |
| `src/installer/rdcu_inst_core.c:9028` | the installer | `RDCUWZ64.EXE` | `RDCUWZ64.EXE` |
| `src/installer/rdcu_inst_core.c:9028` | the installer | `RDCUIN64.EXE` | `RDCUIN64.EXE` |
| `src/installer/rdcu_inst_core.c:9030` | the installer | `RDCUWIZ.EXE` | `RDCUWIZ.EXE` |
| `src/installer/rdcu_inst_core.c:9030` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_inst_core.c:11625` | the installer | `XHCI98 SET RECORD 1 ` | `RDCUSB SET RECORD 1 ` |
| `src/installer/rdcu_inst_core.c:11769` | the installer | ` folder next to Setup does not match this release (see the log), so it is not offered. Get them from xhci98-` | ` folder next to Setup does not match this release (see the log), so it is not offered. Get them from rdcuxhci-` |
| `src/installer/rdcu_inst_core.c:11779` | the installer | `xhci98-` | `rdcuxhci-` |
| `src/installer/rdcu_inst_core.c:12360` | the installer | `xHCI98 settings you had changed (not carried over; set them again in RDC USB Tree if you need them):` | `RDC USB settings you had changed (not carried over; set them again in RDC USB Tree if you need them):` |
| `src/installer/rdcu_inst_core.c:12470` | the installer | `xHCI98 ` | `RDC USB ` |
| `src/installer/rdcu_inst_eng.c:175` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_inst_eng.c:176` | the installer | `RDCUIN64.EXE` | `RDCUIN64.EXE` |
| `src/installer/rdcu_inst_eng.c:1798` | the installer | `xHCI98 USB Tree` | `RDC USB Tree` |
| `src/installer/rdcu_inst_eng.c:4817` | the installer | `\\tools\\rdcuinst\\` | `\\tools\\rdcuinst\\` |
| `src/installer/rdcu_inst_eng.c:4822` | the installer | `Setup must run from the package's tools\\rdcuinst\\ folder. Unzip the WHOLE package (every folder) and run INSTALL.BAT from its top level.` | `Setup must run from the package's tools\\rdcuinst\\ folder. Unzip the WHOLE package (every folder) and run INSTALL.BAT from its top level.` |
| `src/installer/rdcu_inst_eng.c:6366` | the installer | `\\RDCUSB` | `\\RDCUSB` |
| `src/installer/rdcu_inst_eng.c:6810` | the installer | `RDCUTR32.EXE` | `RDCUTR32.EXE` |
| `src/installer/rdcu_inst_eng.c:6810` | the installer | `RDCUTR64.EXE` | `RDCUTR64.EXE` |
| `src/installer/rdcu_inst_eng.c:6830` | the installer | `The start at login under the earlier name \"xHCI98 USB Tree\" starts %s,\nnot this install's USB Tree: left as it is.\n` | `The start at login under the earlier name \"RDC USB Tree\" starts %s,\nnot this install's USB Tree: left as it is.\n` |
| `src/installer/rdcu_inst_eng.c:6834` | the installer | `(/list) The start at login under the earlier name \"xHCI98 USB Tree\" would be removed.\n` | `(/list) The start at login under the earlier name \"RDC USB Tree\" would be removed.\n` |
| `src/installer/rdcu_inst_eng.c:6838` | the installer | `The start at login under the earlier name \"xHCI98 USB Tree\" was removed.\n` | `The start at login under the earlier name \"RDC USB Tree\" was removed.\n` |
| `src/installer/rdcu_inst_eng.c:6842` | the installer | `The start at login under the earlier name \"xHCI98 USB Tree\" could not be read or removed.\n` | `The start at login under the earlier name \"RDC USB Tree\" could not be read or removed.\n` |
| `src/installer/rdcu_inst_eng.c:7248` | the installer | `tools\\rdcutree` | `tools\\rdcutree` |
| `src/installer/rdcu_inst_eng.c:7253` | the installer | `tools\\rdcuinst` | `tools\\rdcuinst` |
| `src/installer/rdcu_inst_eng.c:7580` | the installer | `RDCUINST.NEW` | `RDCUINST.NEW` |
| `src/installer/rdcu_inst_eng.c:7584` | the installer | `RDCUINST.LST` | `RDCUINST.LST` |
| `src/installer/rdcu_inst_eng.c:7816` | the installer | `tools\\rdcutree` | `tools\\rdcutree` |
| `src/installer/rdcu_inst_eng.c:7820` | the installer | `This package has no tools\\rdcutree\\%s: RDC USB Tree is not installed.\n` | `This package has no tools\\rdcutree\\%s: RDC USB Tree is not installed.\n` |
| `src/installer/rdcu_inst_eng.c:8197` | the installer | `RDCUINST.LST` | `RDCUINST.LST` |
| `src/installer/rdcu_inst_eng.c:8727` | the installer | `RDCUINST.LST` | `RDCUINST.LST` |
| `src/installer/rdcu_inst_eng.c:8811` | the installer | `RDCUINST.LST` | `RDCUINST.LST` |
| `src/installer/rdcu_inst_eng.c:12678` | the installer | `usbui: missing, but no controller is on xhci98: left\n` | `usbui: missing, but no controller is on rdcuxhci: left\n` |
| `src/installer/rdcu_inst_eng.c:13869` | the installer | `Copying the package to %%windir%%\\RDCUSB` | `Copying the package to %%windir%%\\RDCUSB` |
| `src/installer/rdcu_inst_eng.c:18346` | the installer | `RDCUMARK.EXE` | `RDCUMARK.EXE` |
| `src/installer/rdcu_inst_eng.c:19133` | the installer | `tools\\rdcumark` | `tools\\rdcumark` |
| `src/installer/rdcu_inst_eng.c:19136` | the installer | `This package has no tools\\rdcumark\\%s: the safe-removal mark service is\nnot installed, and a Thunderbolt device's mark is lost when its drivers are\nrebuilt.\n` | `This package has no tools\\rdcumark\\%s: the safe-removal mark service is\nnot installed, and a Thunderbolt device's mark is lost when its drivers are\nrebuilt.\n` |
| `src/installer/rdcu_inst_eng.c:19267` | the installer | `The service %s did not reach the running state within 30 seconds\n(its log: system32\\LogFiles\\RdcUsb\\RDCUMARK.LOG).\n` | `The service %s did not reach the running state within 30 seconds\n(its log: system32\\LogFiles\\RdcUsb\\RDCUMARK.LOG).\n` |
| `src/installer/rdcu_inst_eng.c:22070` | the installer | `\nTo eject: INSTALL /console /eject 1   (or RDCUINST /eject 1)\n` | `\nTo eject: INSTALL /console /eject 1   (or RDCUINST /eject 1)\n` |
| `src/installer/rdcu_inst_eng.c:22098` | the installer | `Another RDCUINST /devices or /eject, or an eject in RDC USB Tree, is\nrunning; try again when it has finished.\n` | `Another RDCUINST /devices or /eject, or an eject in RDC USB Tree, is\nrunning; try again when it has finished.\n` |
| `src/installer/rdcu_inst_eng.c:22961` | the installer | `  PCIe devices plugged into its ports are connected automatically and can\n  read and write to memory on this machine, so only plug in devices you\n  trust (setting RdcUsbCmApprove; see tools\\rdcuinst\\readme.txt).\n` | `  PCIe devices plugged into its ports are connected automatically and can\n  read and write to memory on this machine, so only plug in devices you\n  trust (setting RdcUsbCmApprove; see tools\\rdcuinst\\readme.txt).\n` |
| `src/installer/rdcu_inst_eng.c:22992` | the installer | `  The upgrade from xHCI98 puts it in place of xHCI98's: installed without\n  asking.\n` | `  The upgrade from RDC USB puts it in place of RDC USB's: installed without\n  asking.\n` |
| `src/installer/rdcu_inst_eng.c:32328` | the installer | `C:\\RDCUSB` | `C:\\RDCUSB` |
| `src/installer/rdcu_inst_eng.c:32429` | the installer | `C:\\RDCUSB` | `C:\\RDCUSB` |
| `src/installer/rdcu_inst_eng.c:32910` | the installer | `  /set Name=Value  change one driver setting (repeatable)\n  /to path      install the RDC USB tools in that folder without asking\n                (default C:\\RDCUSB, or the earlier install's folder)\n  /force        reinstall this release, or install over a newer one\n  /allowunsteady  unattended: continue after an unsteady first device settle\n  /thunderbolt  install Thunderbolt / USB4 support without asking\n  /cmonly       install only the Thunderbolt / USB4 connection manager,\n                without the USB drivers (98 SE and ME: with a warning)\n  /usb          Windows 8, 8.1 and 10: also install the USB drivers\n  /rdcupfw      98 SE to 32-bit 10, with /thunderbolt or /cmonly: install\n                RDCUPFW (finds controllers and devices above 4 GB) without\n                asking\n  /nordcupfw    do not install RDCUPFW\n` | `  /set Name=Value  change one driver setting (repeatable)\n  /to path      install the RDC USB tools in that folder without asking\n                (default C:\\RDCUSB, or the earlier install's folder)\n  /force        reinstall this release, or install over a newer one\n  /allowunsteady  unattended: continue after an unsteady first device settle\n  /thunderbolt  install Thunderbolt / USB4 support without asking\n  /cmonly       install only the Thunderbolt / USB4 connection manager,\n                without the USB drivers (98 SE and ME: with a warning)\n  /usb          Windows 8, 8.1 and 10: also install the USB drivers\n  /rdcupfw      98 SE to 32-bit 10, with /thunderbolt or /cmonly: install\n                RDCUPFW (finds controllers and devices above 4 GB) without\n                asking\n  /nordcupfw    do not install RDCUPFW\n` |
| `src/installer/rdcu_inst_eng.c:32927` | the installer | `  /tbnet        with /thunderbolt or /cmonly: turn Thunderbolt networking\n                on without asking\n  /notbnet      turn Thunderbolt networking off\n  /basic, /nobasic  select or clear eligible Basic function drivers\n  /class, /noclass  select or clear eligible Class drivers, including UAS\n  /mfr, /nomfr  select or clear function Manufacturer drivers\n  /ext, /noext  select or clear eligible optional external packages\n  /drv:<id>, /nodrv:<id>  select or clear one driver or package\n  /uas, /nouas  select or clear the shared UAS choice\n  /storage, /nostorage  select or clear the storage choice where offered;\n                       ignored when complete NUSB storage is kept\n                Choices apply in order; the last applicable choice wins.\n                /defaults keeps explicit driver choices.\n  /wdmfree and /wdmnonfree are retired; use the choices above.\n  /takeover     replace another manufacturer's USB 3 controller driver\n  /notray       do not start RDC USB Tree at login (and stop it starting)\n  /faster       turn the \"can run faster\" notification on (/nofaster: off)\n  /restage      Vista to 10: replace the driver files Windows has stored for\n                this package\n  /leftovers    remove what an uninstalled xHCI98 left, without asking\n                (never what Windows or NUSB uses)\n  /upgrade      upgrade an installed xHCI98 in place (the unattended mode\n                and the script installer need it)\n  /uninstall    remove the drivers (asks you to type REMOVE)\n  /nopause      do not wait for Enter at the end\n  /log path     write the log file there (default RDCUINST.LOG on the\n                system drive; on 98 SE and ME the temp folder if that fails)\n  /dir folder   with %s run directly: the package folder (98-me on\n                98 SE and ME, nt-x86 on 32-bit 2000 to 10, nt-x64 on x64\n                Windows; without /dir, this Windows' folder)\n  /devices      list connected Thunderbolt / USB4 devices\n  /eject [N]    safely remove one of them (/eject id=<instance id> for\n                scripts)\n\nINSTALL.BAT without /console opens the Setup window.\nExit codes: 0 done, no change needed; 1 cancelled or could not continue,\nnothing changed; 2 failed part-way (see the log); 3 done, restart needed;\n4 done, steps left for you; 5 xHCI98 is installed, nothing changed.\n` | `  /tbnet        with /thunderbolt or /cmonly: turn Thunderbolt networking\n                on without asking\n  /notbnet      turn Thunderbolt networking off\n  /basic, /nobasic  select or clear eligible Basic function drivers\n  /class, /noclass  select or clear eligible Class drivers, including UAS\n  /mfr, /nomfr  select or clear function Manufacturer drivers\n  /ext, /noext  select or clear eligible optional external packages\n  /drv:<id>, /nodrv:<id>  select or clear one driver or package\n  /uas, /nouas  select or clear the shared UAS choice\n  /storage, /nostorage  select or clear the storage choice where offered;\n                       ignored when complete NUSB storage is kept\n                Choices apply in order; the last applicable choice wins.\n                /defaults keeps explicit driver choices.\n  /wdmfree and /wdmnonfree are retired; use the choices above.\n  /takeover     replace another manufacturer's USB 3 controller driver\n  /notray       do not start RDC USB Tree at login (and stop it starting)\n  /faster       turn the \"can run faster\" notification on (/nofaster: off)\n  /restage      Vista to 10: replace the driver files Windows has stored for\n                this package\n  /leftovers    remove what an uninstalled RDC USB left, without asking\n                (never what Windows or NUSB uses)\n  /upgrade      upgrade an installed RDC USB in place (the unattended mode\n                and the script installer need it)\n  /uninstall    remove the drivers (asks you to type REMOVE)\n  /nopause      do not wait for Enter at the end\n  /log path     write the log file there (default RDCUINST.LOG on the\n                system drive; on 98 SE and ME the temp folder if that fails)\n  /dir folder   with %s run directly: the package folder (98-me on\n                98 SE and ME, nt-x86 on 32-bit 2000 to 10, nt-x64 on x64\n                Windows; without /dir, this Windows' folder)\n  /devices      list connected Thunderbolt / USB4 devices\n  /eject [N]    safely remove one of them (/eject id=<instance id> for\n                scripts)\n\nINSTALL.BAT without /console opens the Setup window.\nExit codes: 0 done, no change needed; 1 cancelled or could not continue,\nnothing changed; 2 failed part-way (see the log); 3 done, restart needed;\n4 done, steps left for you; 5 RDC USB is installed, nothing changed.\n` |
| `src/installer/rdcu_inst_eng.c:33073` | the installer | `C:\\Program Files\\xHCI98` | `C:\\Program Files\\RDC USB` |
| `src/installer/rdcu_inst_eng.c:33109` | the installer | `C:\\RDCUSB` | `C:\\RDCUSB` |
| `src/installer/rdcu_inst_eng.c:33332` | the installer | `C:\\WINDOWS\\TEMP\\RDCUINST.LOG` | `C:\\WINDOWS\\TEMP\\RDCUINST.LOG` |
| `src/installer/rdcu_inst_eng.c:33335` | the installer | `C:\\RDCUINST.LOG` | `C:\\RDCUINST.LOG` |
| `src/installer/rdcu_inst_eng.c:33338` | the installer | `C:\\RDCUINST.LOG` | `C:\\RDCUINST.LOG` |
| `src/installer/rdcu_inst_eng.c:33342` | the installer | `C:\\RDCUINST.LOG` | `C:\\RDCUINST.LOG` |
| `src/installer/rdcu_inst_eng.c:33354` | the installer | `C:\\RDCUINST.LOG` | `C:\\RDCUINST.LOG` |
| `src/installer/rdcu_inst_eng.c:34736` | the installer | `Cannot continue: the package is incomplete: tools\\rdcuinst\\%s is missing;\nunzip the whole package.\n` | `Cannot continue: the package is incomplete: tools\\rdcuinst\\%s is missing;\nunzip the whole package.\n` |
| `src/installer/rdcu_inst_eng.c:40275` | the installer | `Cannot continue: %s: the upgrade from xHCI98 puts the USB drivers on its\ncontrollers.\n` | `Cannot continue: %s: the upgrade from RDC USB puts the USB drivers on its\ncontrollers.\n` |
| `src/installer/rdcu_inst_eng.c:40329` | the installer | `The USB drivers are in this run: the upgrade from xHCI98 puts them on\nits controllers.\n\n` | `The USB drivers are in this run: the upgrade from RDC USB puts them on\nits controllers.\n\n` |
| `src/installer/rdcu_inst_eng.c:41876` | the installer | `upgrade: xHCI98's filter named by %s\n` | `upgrade: RDC USB's filter named by %s\n` |
| `src/installer/rdcu_inst_eng.c:42082` | the installer | `upgrade: check: a service of xHCI98's is running, or not read` | `upgrade: check: a service of RDC USB's is running, or not read` |
| `src/installer/rdcu_inst_eng.c:42089` | the installer | `upgrade: check: a filter list names one of xHCI98's filters, or was not read` | `upgrade: check: a filter list names one of RDC USB's filters, or was not read` |
| `src/installer/rdcu_inst_eng.c:42452` | the installer | `upgrade: removals: xHCI98's other drivers' record not read` | `upgrade: removals: RDC USB's other drivers' record not read` |
| `src/installer/rdcu_inst_eng.c:42464` | the installer | `upgrade: removals: xHCI98's other drivers' sets ended` | `upgrade: removals: RDC USB's other drivers' sets ended` |
| `src/installer/rdcu_inst_eng.c:42465` | the installer | `upgrade: removals: xHCI98's other drivers' sets: some left` | `upgrade: removals: RDC USB's other drivers' sets: some left` |
| `src/installer/rdcu_inst_eng.c:42497` | the installer | `upgrade: removals: a device entry of xHCI98's is left; the removals after it wait` | `upgrade: removals: a device entry of RDC USB's is left; the removals after it wait` |
| `src/installer/rdcu_inst_eng.c:42550` | the installer | `%lu device entries, %lu settings, %lu other drivers' sets and %lu other items of xHCI98's (see the log)` | `%lu device entries, %lu settings, %lu other drivers' sets and %lu other items of RDC USB's (see the log)` |
| `src/installer/rdcu_inst_eng.c:42683` | the installer | `upgrade rollback: a controller did not read back on xHCI98` | `upgrade rollback: a controller did not read back on RDC USB` |
| `src/installer/rdcu_inst_eng.c:43071` | the installer | `An upgrade from xHCI98 is under way (%s): /list changes nothing.\n` | `An upgrade from RDC USB is under way (%s): /list changes nothing.\n` |
| `src/installer/rdcu_inst_eng.c:43074` | the installer | `The journal of an upgrade from xHCI98 could not be read.\n` | `The journal of an upgrade from RDC USB could not be read.\n` |
| `src/installer/rdcu_inst_eng.c:43082` | the installer | `The last upgrade from xHCI98: %s\n` | `The last upgrade from RDC USB: %s\n` |
| `src/installer/rdcu_inst_eng.c:43099` | the installer | `An earlier upgrade from xHCI98 was taken up first (%s).\n\n` | `An earlier upgrade from RDC USB was taken up first (%s).\n\n` |
| `src/installer/rdcu_inst_eng.c:43104` | the installer | `An upgrade from xHCI98 stopped after three attempts (%s); see the log.\n` | `An upgrade from RDC USB stopped after three attempts (%s); see the log.\n` |
| `src/installer/rdcu_inst_eng.c:43123` | the installer | `An earlier upgrade from xHCI98 was put back; this package is removed at the\nnext start of Windows. Restart Windows; nothing else was changed.\n` | `An earlier upgrade from RDC USB was put back; this package is removed at the\nnext start of Windows. Restart Windows; nothing else was changed.\n` |
| `src/installer/rdcu_inst_eng.c:43127` | the installer | `Restart Windows to go on with the upgrade from xHCI98; nothing else was\nchanged.\n` | `Restart Windows to go on with the upgrade from RDC USB; nothing else was\nchanged.\n` |
| `src/installer/rdcu_inst_eng.c:43130` | the installer | `The upgrade from xHCI98 has steps left (%s); see the log. Nothing else was\nchanged.\n` | `The upgrade from RDC USB has steps left (%s); see the log. Nothing else was\nchanged.\n` |
| `src/installer/rdcu_inst_eng.c:43205` | the installer | `Setup could not read the devices xHCI98 serves.\nNothing was changed.\n` | `Setup could not read the devices RDC USB serves.\nNothing was changed.\n` |
| `src/installer/rdcu_inst_eng.c:43470` | the installer | `upgrade: settings: no setting of xHCI98's differs from its INF's default\n` | `upgrade: settings: no setting of RDC USB's differs from its INF's default\n` |
| `src/installer/rdcu_inst_eng.c:43512` | the installer | `Upgrading from xHCI98` | `Upgrading from RDC USB` |
| `src/installer/rdcu_inst_eng.c:43515` | the installer | `The devices beneath a controller xHCI98 serves could not be read: the upgrade\nis not begun.\n` | `The devices beneath a controller RDC USB serves could not be read: the upgrade\nis not begun.\n` |
| `src/installer/rdcu_inst_eng.c:43525` | the installer | `The upgrade's journal could not be begun: nothing of xHCI98's was changed.\n` | `The upgrade's journal could not be begun: nothing of RDC USB's was changed.\n` |
| `src/installer/rdcu_inst_eng.c:43564` | the installer | `xHCI98's settings could not be kept (see the log).\n` | `RDC USB's settings could not be kept (see the log).\n` |
| `src/installer/rdcu_inst_eng.c:43574` | the installer | `The upgrade stopped before changing anything of xHCI98's: its changed settings\ncould not all be read and written to the log (see the log).\n` | `The upgrade stopped before changing anything of RDC USB's: its changed settings\ncould not all be read and written to the log (see the log).\n` |
| `src/installer/rdcu_inst_eng.c:43590` | the installer | `The upgrade stopped: xHCI98's mark service did not stop.\n` | `The upgrade stopped: RDC USB's mark service did not stop.\n` |
| `src/installer/rdcu_inst_eng.c:43639` | the installer | `xHCI98 kept from starting; its controllers moved` | `RDC USB kept from starting; its controllers moved` |
| `src/installer/rdcu_inst_eng.c:43663` | the installer | `\nRESTART Windows to finish the upgrade from xHCI98.\n` | `\nRESTART Windows to finish the upgrade from RDC USB.\n` |
| `src/installer/rdcu_inst_eng.c:43666` | the installer | `\nThe upgrade from xHCI98 did not complete: xHCI98 is put back.\n` | `\nThe upgrade from RDC USB did not complete: RDC USB is put back.\n` |
| `src/installer/rdcu_inst_eng.c:43672` | the installer | `Restart Windows: this package is removed at the next start, after xHCI98 is\nread back again.\n` | `Restart Windows: this package is removed at the next start, after RDC USB is\nread back again.\n` |
| `src/installer/rdcu_inst_eng.c:43853` | the installer | `What an earlier xHCI98 may have left on this computer could not be read\n(see the log).\n` | `What an earlier RDC USB may have left on this computer could not be read\n(see the log).\n` |
| `src/installer/rdcu_inst_eng.c:43856` | the installer | `An earlier xHCI98 left %lu item(s) on this computer (listed in the log).\n` | `An earlier RDC USB left %lu item(s) on this computer (listed in the log).\n` |
| `src/installer/rdcu_inst_eng.c:43883` | the installer | `Remove what the earlier xHCI98 left (listed in the log)?` | `Remove what the earlier RDC USB left (listed in the log)?` |
| `src/installer/rdcu_inst_eng.c:43937` | the installer | `What the earlier xHCI98 left is too long a list to be read whole: nothing of it\nwas removed (see the log).\n\n` | `What the earlier RDC USB left is too long a list to be read whole: nothing of it\nwas removed (see the log).\n\n` |
| `src/installer/rdcu_inst_eng.c:43943` | the installer | `Removing what the earlier xHCI98 left...\n` | `Removing what the earlier RDC USB left...\n` |
| `src/installer/rdcu_inst_eng.c:44893` | the installer | `The safe-removal mark service rdcumark could not be started again (error %lu):\nit starts with Windows. Restart Windows.\n` | `The safe-removal mark service rdcumark could not be started again (error %lu):\nit starts with Windows. Restart Windows.\n` |
| `src/installer/rdcu_inst_eng.c:45637` | the installer | `tools\\rdcutree` | `tools\\rdcutree` |
| `src/installer/rdcu_setup.c:97` | the installer | `RDCUWZ64.EXE` | `RDCUWZ64.EXE` |
| `src/installer/rdcu_setup.c:97` | the installer | `RDCUWIZ.EXE` | `RDCUWIZ.EXE` |
| `src/installer/rdcu_setup.c:105` | the installer | `\\tools\\rdcuinst\\` | `\\tools\\rdcuinst\\` |
| `src/installer/rdcu_setup.c:117` | the installer | `\\tools\\rdcuinst\\` | `\\tools\\rdcuinst\\` |
| `src/installer/rdcu_setup.c:322` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:330` | the installer | `\\tools\\rdcuinst\\` | `\\tools\\rdcuinst\\` |
| `src/installer/rdcu_setup.c:340` | the installer | `tools\\rdcuinst\\` | `tools\\rdcuinst\\` |
| `src/installer/rdcu_setup.c:480` | the installer | `C:\\PKG\\X 1\\tools\\rdcuinst\\RDCUWIZ.EXE` | `C:\\PKG\\X 1\\tools\\rdcuinst\\RDCUWIZ.EXE` |
| `src/installer/rdcu_setup.c:484` | the installer | `D:\\tools\\rdcuinst\\RDCUWZ64.EXE` | `D:\\tools\\rdcuinst\\RDCUWZ64.EXE` |
| `src/installer/rdcu_setup.c:489` | the installer | `\\\\srv\\share\\pkg\\tools\\rdcuinst\\RDCUWIZ.EXE` | `\\\\srv\\share\\pkg\\tools\\rdcuinst\\RDCUWIZ.EXE` |
| `src/installer/rdcu_setup.c:516` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:530` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:531` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:532` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:538` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:539` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:541` | the installer | `D:\\tools\\rdcuinst\\RDCUSCR.EXE` | `D:\\tools\\rdcuinst\\RDCUSCR.EXE` |
| `src/installer/rdcu_setup.c:543` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:544` | the installer | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:546` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:548` | the installer | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" /uninstall` | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" /uninstall` |
| `src/installer/rdcu_setup.c:550` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:552` | the installer | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\"` | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\"` |
| `src/installer/rdcu_setup.c:554` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` |
| `src/installer/rdcu_setup.c:556` | the installer | `\"C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE\" /uninstall` | `\"C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE\" /uninstall` |
| `src/installer/rdcu_setup.c:558` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` |
| `src/installer/rdcu_setup.c:560` | the installer | `\"C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE\"` | `\"C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE\"` |
| `src/installer/rdcu_setup.c:562` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:564` | the installer | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" \"/to /unattended\"` | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" \"/to /unattended\"` |
| `src/installer/rdcu_setup.c:566` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:568` | the installer | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" /to /unattended` | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" /to /unattended` |
| `src/installer/rdcu_setup.c:570` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` |
| `src/installer/rdcu_setup.c:572` | the installer | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" /to C:\\usb-unattended` | `\"C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE\" /to C:\\usb-unattended` |
| `src/installer/rdcu_setup.c:574` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` |
| `src/installer/rdcu_setup.c:576` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` |
| `src/installer/rdcu_setup.c:580` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE` |
| `src/installer/rdcu_setup.c:582` | the installer | `\"C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE\" /uninstall /list` | `\"C:\\PKG\\tools\\rdcuinst\\RDCUSCR.EXE\" /uninstall /list` |
| `src/installer/rdcu_setup.c:584` | the installer | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` | `C:\\PKG\\tools\\rdcuinst\\RDCUINST.EXE` |
| `src/installer/rdcu_setup.manifest:16` | the manifest (Windows shows the description nowhere a user reads it) | `<assemblyIdentity version="@RDCU_WINDOWS_VERSION@" processorArchitecture="*" name="RdcUsb.setup" type="win32"/>` | `<assemblyIdentity version="@RDCU_WINDOWS_VERSION@" processorArchitecture="*" name="RdcUsb.setup" type="win32"/>` |
| `src/installer/rdcu_setup.rc:11` | the installer | `../tree/rdcutree.ico` | `../tree/rdcutree.ico` |
| `src/installer/rdcuinst.c:289` | the installer | `rdcuinst: ` | `rdcuinst: ` |
| `src/installer/rdcuinst.rc:6` | the installer | `rdcuinst.manifest` | `rdcuinst.manifest` |
| `src/installer/rdcuwiz.c:811` | the installer | `Readme.txt was not found. It should be in the package's tools\\rdcuinst\\ folder.` | `Readme.txt was not found. It should be in the package's tools\\rdcuinst\\ folder.` |
| `src/installer/rdcuwiz.c:5128` | the installer | `xHCI98 is installed` | `RDC USB is installed` |
| `src/installer/rdcuwiz.c:5750` | the installer | `%s\\RDCUSB-STEPS.TXT` | `%s\\RDCUSB-STEPS.TXT` |
| `src/installer/rdcuwiz.c:5752` | the installer | `RDCUSB-STEPS.TXT` | `RDCUSB-STEPS.TXT` |
| `src/installer/rdcuwiz.c:6331` | the installer | `Upgrade from xHCI98` | `Upgrade from RDC USB` |
| `src/installer/rdcuwiz.c:6585` | the installer | `C:\\Documents and Settings\\WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW\\Local Settings\\WWWWWWWWWWWWWWWWWWWWWWWW\\Temp\\RDCUINST.LOG` | `C:\\Documents and Settings\\WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW\\Local Settings\\WWWWWWWWWWWWWWWWWWWWWWWW\\Temp\\RDCUINST.LOG` |
| `src/installer/rdcuwiz.c:6590` | the installer | `\\RDCUINST.LOG` | `\\RDCUINST.LOG` |
| `src/installer/rdcuwiz.c:6592` | the installer | `C:\\RDCUINST.LOG` | `C:\\RDCUINST.LOG` |
| `src/installer/rdcuwiz.c:6594` | the installer | `Log file: C:\\RDCUINST.LOG` | `Log file: C:\\RDCUINST.LOG` |
| `src/installer/rdcuwiz.c:6600` | the installer | `The log: C:\\RDCUINST.LOG` | `The log: C:\\RDCUINST.LOG` |
| `src/installer/rdcuwiz.c:7686` | the installer | `C:\\RDCUSB\\%s` | `C:\\RDCUSB\\%s` |
| `src/installer/rdcuwiz.c:7713` | the installer | `C:\\DRIVERS\\USB3\\XHCI98\\TOOLS` | `C:\\DRIVERS\\USB3\\RDCUSB\\TOOLS` |
| `src/installer/rdcuwiz.c:8527` | the installer | `rdcuwiz: %s\n` | `rdcuwiz: %s\n` |
| `src/installer/rdcuwiz.c:8547` | the installer | `rdcuwiz: %s\n` | `rdcuwiz: %s\n` |
| `src/installer/rdcuwiz.manifest:11` | the manifest (Windows shows the description nowhere a user reads it) | `<assemblyIdentity version="@RDCU_WINDOWS_VERSION@" processorArchitecture="*" name="RdcUsb.rdcuwiz" type="win32"/>` | `<assemblyIdentity version="@RDCU_WINDOWS_VERSION@" processorArchitecture="*" name="RdcUsb.rdcuwiz" type="win32"/>` |
| `src/installer/rdcuwiz.rc:15` | the installer | `../tree/rdcutree.ico` | `../tree/rdcutree.ico` |
| `src/installer/rdcuwiz.rc:17` | the installer | `rdcuwiz.manifest` | `rdcuwiz.manifest` |
| `src/installer/rdcuwiz.rc:35` | the installer | `rdcuwiz\0` | `rdcuwiz\0` |
| `src/installer/rdcuwiz.rc:37` | the installer | `RDCUWIZ.EXE\0` | `RDCUWIZ.EXE\0` |
| `src/installer/rdcuwiz.rc:113` | the installer | `Remove what an earlier xHCI98 left on this computer` | `Remove what an earlier RDC USB left on this computer` |
| `src/installer/rdcuwiz.rc:292` | the installer | `Upgrade from xHCI98` | `Upgrade from RDC USB` |
| `src/installer/di/rdcu_di_core.c:612` | XHCIDI.EXE, the 98 SE and ME device install helper | `RDCUDI-JOB` | `RDCUDI-JOB` |
| `src/installer/di/rdcu_di_core.c:1096` | XHCIDI.EXE, the 98 SE and ME device install helper | `RDCUDI` | `RDCUDI` |
| `src/installer/di/rdcudi.c:46` | XHCIDI.EXE, the 98 SE and ME device install helper | `RDCUDI ` | `RDCUDI ` |
| `src/installer/di/makefile:16` | XHCIDI.EXE, the 98 SE and ME device install helper | `OBJS = rdcudi.obj rdcu_di_sys.obj rdcu_di_core.obj` | `OBJS = rdcudi.obj rdcu_di_sys.obj rdcu_di_core.obj` |
| `src/installer/di/makefile:20` | XHCIDI.EXE, the 98 SE and ME device install helper | `rdcudi.exe : $(OBJS) obj\setupx.lib` | `rdcudi.exe : $(OBJS) obj\setupx.lib` |
| `src/installer/di/makefile:21` | XHCIDI.EXE, the 98 SE and ME device install helper | `wlink system windows option quiet option map=rdcudi.map option stack=16k name $^@ file { $(OBJS) } library obj\setupx.lib` | `wlink system windows option quiet option map=rdcudi.map option stack=16k name $^@ file { $(OBJS) } library obj\setupx.lib` |
| `src/installer/di/makefile:26` | XHCIDI.EXE, the 98 SE and ME device install helper | `rdcudi.obj : rdcudi.c rdcu_di_sys.h rdcu_di_core.h ../../include/rdcu_version.h obj\inc\setupx.h obj\inc\windows.h` | `rdcudi.obj : rdcudi.c rdcu_di_sys.h rdcu_di_core.h ../../include/rdcu_version.h obj\inc\setupx.h obj\inc\windows.h` |
| `src/installer/di/makefile:31` | XHCIDI.EXE, the 98 SE and ME device install helper | `-rm -f *.obj *.err rdcudi.exe rdcudi.map` | `-rm -f *.obj *.err rdcudi.exe rdcudi.map` |
| `src/installer/rdcusil.vbs:48` | the installer | `Const XHCI_DESC_OLD = "xHCI98 USB 3.x eXtensible Host Controller"` | `Const XHCI_DESC_OLD = "RDC USB 3.x eXtensible Host Controller"` |
| `src/installer/rdcusil.vbs:52` | the installer | `Const MACHINE_KEY = "HKLM\System\CurrentControlSet\Services\RdcUsb\"` | `Const MACHINE_KEY = "HKLM\System\CurrentControlSet\Services\RdcUsb\"` |
| `src/tree/README.TXT:1` | the readme the package carries | `RDCUTR32 - RDC USB Tree` | `RDCUTR32 - RDC USB Tree` |
| `src/tree/README.TXT:22` | the readme the package carries | `RDCUTR32.EXE     Windows 98 SE, ME, 2000, XP and 32-bit Vista to 10` | `RDCUTR32.EXE     Windows 98 SE, ME, 2000, XP and 32-bit Vista to 10` |
| `src/tree/README.TXT:23` | the readme the package carries | `RDCUTR64.EXE   Windows XP x64 and 64-bit Vista to 10` | `RDCUTR64.EXE   Windows XP x64 and 64-bit Vista to 10` |
| `src/tree/README.TXT:26` | the readme the package carries | `(C:\RDCUSB unless you choose another, or INSTALL /to path) and starts it` | `(C:\RDCUSB unless you choose another, or INSTALL /to path) and starts it` |
| `src/tree/README.TXT:28` | the readme the package carries | `from anywhere else: it does not care where it is. RDCUTR32.EXE started on` | `from anywhere else: it does not care where it is. RDCUTR32.EXE started on` |
| `src/tree/README.TXT:29` | the readme the package carries | `64-bit Windows starts RDCUTR64.EXE from its own folder in its place.` | `64-bit Windows starts RDCUTR64.EXE from its own folder in its place.` |
| `src/tree/README.TXT:32` | the readme the package carries | `(Run) and from Setup's records (Software\RdcUsb) may be wrong, it does not` | `(Run) and from Setup's records (Software\RdcUsb) may be wrong, it does not` |
| `src/tree/README.TXT:34` | the readme the package carries | `(below) run in RDCUTR32.EXE itself.` | `(below) run in RDCUTR32.EXE itself.` |
| `src/tree/README.TXT:221` | the readme the package carries | `restart Windows. RDCUTR32 /restart "id=<instance id>" does the same from` | `restart Windows. RDCUTR32 /restart "id=<instance id>" does the same from` |
| `src/tree/README.TXT:269` | the readme the package carries | `replaces RDCUSNAP and its SNAPON.BAT, SNAPGET.BAT and SNAPOFF.BAT, which` | `replaces RDCUSNAP and its SNAPON.BAT, SNAPGET.BAT and SNAPOFF.BAT, which` |
| `src/tree/README.TXT:279` | the readme the package carries | `File > Save Snapshot... and RDCUTR32 /snapshot write the snapshot's own` | `File > Save Snapshot... and RDCUTR32 /snapshot write the snapshot's own` |
| `src/tree/README.TXT:295` | the readme the package carries | `RDCUTR32 /snapshot /c N takes controller N alone, as NAME.DEV, NAME.TXT,` | `RDCUTR32 /snapshot /c N takes controller N alone, as NAME.DEV, NAME.TXT,` |
| `src/tree/README.TXT:354` | the readme the package carries | `value first from HKLM\System\CurrentControlSet\Services\RdcUsb, the` | `value first from HKLM\System\CurrentControlSet\Services\RdcUsb, the` |
| `src/tree/README.TXT:372` | the readme the package carries | `The levels are also in Save Report and RDCUTR32 /report.` | `The levels are also in Save Report and RDCUTR32 /report.` |
| `src/tree/README.TXT:422` | the readme the package carries | `key, HKLM\System\CurrentControlSet\Services\RdcUsb, where a value is set` | `key, HKLM\System\CurrentControlSet\Services\RdcUsb, where a value is set` |
| `src/tree/README.TXT:456` | the readme the package carries | `0 on every such controller (or RDCUTR32 /set RdcUsbIntelPortSwitchReady=0) as` | `0 on every such controller (or RDCUTR32 /set RdcUsbIntelPortSwitchReady=0) as` |
| `src/tree/README.TXT:475` | the readme the package carries | `The settings are also in Save Report and RDCUTR32 /report, and File > Save` | `The settings are also in Save Report and RDCUTR32 /report, and File > Save` |
| `src/tree/README.TXT:476` | the readme the package carries | `Snapshot... writes them beside the snapshot as RDCUSET.TXT.` | `Snapshot... writes them beside the snapshot as RDCUSET.TXT.` |
| `src/tree/README.TXT:483` | the readme the package carries | `Save Snapshot), the settings (RDCUSET.TXT) and a short README.TXT in a` | `Save Snapshot), the settings (RDCUSET.TXT) and a short README.TXT in a` |
| `src/tree/README.TXT:486` | the readme the package carries | `C:\RDCUSB\Reports\YYYY-MM-DD_HHMMSS` | `C:\RDCUSB\Reports\YYYY-MM-DD_HHMMSS` |
| `src/tree/README.TXT:597` | the readme the package carries | `File > Save Firmware Tables... and RDCUTR32 /acpi <folder> write this` | `File > Save Firmware Tables... and RDCUTR32 /acpi <folder> write this` |
| `src/tree/README.TXT:625` | the readme the package carries | `RDCUTR32                       the window and the icon` | `RDCUTR32                       the window and the icon` |
| `src/tree/README.TXT:626` | the readme the package carries | `RDCUTR32 /tray                 the icon alone (as started at logon)` | `RDCUTR32 /tray                 the icon alone (as started at logon)` |
| `src/tree/README.TXT:627` | the readme the package carries | `RDCUTR32 /devices              lists the devices Safely Remove takes,` | `RDCUTR32 /devices              lists the devices Safely Remove takes,` |
| `src/tree/README.TXT:631` | the readme the package carries | `RDCUTR32 /report <file>        writes the report, the drivers' logs, PCI` | `RDCUTR32 /report <file>        writes the report, the drivers' logs, PCI` |
| `src/tree/README.TXT:634` | the readme the package carries | `RDCUTR32 /eject id=<id>        stops the USB device or Thunderbolt/USB4` | `RDCUTR32 /eject id=<id>        stops the USB device or Thunderbolt/USB4` |
| `src/tree/README.TXT:639` | the readme the package carries | `RDCUTR32 /restart id=<id>      restarts the RDC USB controller with` | `RDCUTR32 /restart id=<id>      restarts the RDC USB controller with` |
| `src/tree/README.TXT:642` | the readme the package carries | `RDCUTR32 /acpi <folder>        writes this computer's firmware (ACPI)` | `RDCUTR32 /acpi <folder>        writes this computer's firmware (ACPI)` |
| `src/tree/README.TXT:644` | the readme the package carries | `RDCUTR32 /setlevel rdcuxhci=<n> rdcucm=<n>` | `RDCUTR32 /setlevel rdcuxhci=<n> rdcucm=<n>` |
| `src/tree/README.TXT:648` | the readme the package carries | `RDCUTR32 /set Name=Value [Name=Value ...] [/on <id>] [/yes]` | `RDCUTR32 /set Name=Value [Name=Value ...] [/on <id>] [/yes]` |
| `src/tree/README.TXT:660` | the readme the package carries | `RDCUTR32 /set /show            lists the settings and exits` | `RDCUTR32 /set /show            lists the settings and exits` |
| `src/tree/README.TXT:661` | the readme the package carries | `RDCUTR32 /snapshot [NAME] [/c N] [/nosysinfo]` | `RDCUTR32 /snapshot [NAME] [/c N] [/nosysinfo]` |
| `src/tree/README.TXT:667` | the readme the package carries | `RDCUTR32 /dump [/c N] [/o NAME] [/nosysinfo]` | `RDCUTR32 /dump [/c N] [/o NAME] [/nosysinfo]` |
| `src/tree/README.TXT:669` | the readme the package carries | `.PSC; NAME is RDCUTR32 without /o),` | `.PSC; NAME is RDCUTR32 without /o),` |
| `src/tree/README.TXT:671` | the readme the package carries | `RDCUTR32 /probe                checks the route to the driver and` | `RDCUTR32 /probe                checks the route to the driver and` |
| `src/tree/README.TXT:673` | the readme the package carries | `RDCUTR32 /snapshot /?          the snapshot's long help` | `RDCUTR32 /snapshot /?          the snapshot's long help` |
| `src/tree/README.TXT:682` | the readme the package carries | `could not start or was stopped after two minutes, 3 to 8 as RDCUTR32` | `could not start or was stopped after two minutes, 3 to 8 as RDCUTR32` |
| `src/tree/rdcu_tr_cms.c:484` | the USB Tree's window and reports | `rdcucm.sys state snapshot - RDCUTR32 /snapshot\n` | `rdcucm.sys state snapshot - RDCUTR32 /snapshot\n` |
| `src/tree/rdcu_tr_cms.c:497` | the USB Tree's window and reports | `  image       version %lu, which this RDCUTR32 does not read; send the .CB%c\n` | `  image       version %lu, which this RDCUTR32 does not read; send the .CB%c\n` |
| `src/tree/rdcu_tr_cmsw.c:336` | the USB Tree's window and reports | `  The raw image is not saved: under /nosysinfo an image this RDCUTR32 cannot\n  screen is not written.\n` | `  The raw image is not saved: under /nosysinfo an image this RDCUTR32 cannot\n  screen is not written.\n` |
| `src/tree/rdcu_tr_core.c:2388` | the USB Tree's window and reports | `/set takes Name=Value arguments (RDCUTR32 /set /show lists the names).` | `/set takes Name=Value arguments (RDCUTR32 /set /show lists the names).` |
| `src/tree/rdcu_tr_core.c:2420` | the USB Tree's window and reports | `Unknown switch %s. Use: RDCUTR32 [/tray] [/devices] [/eject id=<instance id>] [/restart id=<instance id>] [/setlevel rdcuxhci=<0-2> rdcuehci=<0-2> rdcucm=<0-2>] [/set Name=Value ... [/on <instance id>] [/yes]] [/set /show] [/report <file>] [/acpi <folder>], or RDCUTR32 /snapshot, /dump or /probe (RDCUTR32 /snapshot /? for their help).` | `Unknown switch %s. Use: RDCUTR32 [/tray] [/devices] [/eject id=<instance id>] [/restart id=<instance id>] [/setlevel rdcuxhci=<0-2> rdcuehci=<0-2> rdcucm=<0-2>] [/set Name=Value ... [/on <instance id>] [/yes]] [/set /show] [/report <file>] [/acpi <folder>], or RDCUTR32 /snapshot, /dump or /probe (RDCUTR32 /snapshot /? for their help).` |
| `src/tree/rdcu_tr_core.c:2496` | the USB Tree's window and reports | `\nTo stop one: RDCUTR32 /eject \"id=<instance id>\", with the id as listed.\n` | `\nTo stop one: RDCUTR32 /eject \"id=<instance id>\", with the id as listed.\n` |
| `src/tree/rdcu_tr_core.c:5104` | the USB Tree's window and reports | `  Machine-wide (Services\\RdcUsb, wins when set): ` | `  Machine-wide (Services\\RdcUsb, wins when set): ` |
| `src/tree/rdcu_tr_core.c:5838` | the USB Tree's window and reports | `RDCUTR32 /snapshot: ` | `RDCUTR32 /snapshot: ` |
| `src/tree/rdcu_tr_net.c:153` | the USB Tree's window and reports | `xHCI98` | `RDC USB` |
| `src/tree/rdcu_tr_snap.c:821` | the USB Tree's window and reports | `schema mismatch: the driver's is %lu, this tool's %lu; use the RDCUTR32 from the driver's own release` | `schema mismatch: the driver's is %lu, this tool's %lu; use the RDCUTR32 from the driver's own release` |
| `src/tree/rdcu_tr_snap.c:2355` | the USB Tree's window and reports | `\n  captured on - this machine, read by RDCUTR32 at the time of the dump (not\n  in the .BIN):\n` | `\n  captured on - this machine, read by RDCUTR32 at the time of the dump (not\n  in the .BIN):\n` |
| `src/tree/rdcu_tr_snap.c:2608` | the USB Tree's window and reports | `  tool               RDCUTR32 %s, built %s\n` | `  tool               RDCUTR32 %s, built %s\n` |
| `src/tree/rdcu_tr_snap.c:9094` | the USB Tree's window and reports | `1. an rdcuxhci whose channel is switched off - the default on every machine. Fix: RDCUTR32 /setlevel rdcuxhci=2, then RESTART, reproduce, and dump.` | `1. an rdcuxhci whose channel is switched off - the default on every machine. Fix: RDCUTR32 /setlevel rdcuxhci=2, then RESTART, reproduce, and dump.` |
| `src/tree/rdcu_tr_snap.c:11743` | the USB Tree's window and reports | `RdcUsbMode4Refusal holds %lu bytes this RDCUTR32 cannot read (another build's record?)` | `RdcUsbMode4Refusal holds %lu bytes this RDCUTR32 cannot read (another build's record?)` |
| `src/tree/rdcu_tr_snap.c:12874` | the USB Tree's window and reports | `\n  installed files - size, file version and SHA-256, computed by RDCUTR32:\n` | `\n  installed files - size, file version and SHA-256, computed by RDCUTR32:\n` |
| `src/tree/rdcu_tr_snap.c:13081` | the USB Tree's window and reports | `RDCUTR32 /snapshot: -cmonly takes a NAME. Nothing was written.\n` | `RDCUTR32 /snapshot: -cmonly takes a NAME. Nothing was written.\n` |
| `src/tree/rdcu_tr_snap.c:13086` | the USB Tree's window and reports | `RDCUTR32 %s, built %s` | `RDCUTR32 %s, built %s` |
| `src/tree/rdcu_tr_snap.c:13149` | the USB Tree's window and reports | `RDCUTR32 /snapshot: %s already exists in this directory, so the name %s is taken. Nothing was written, and nothing was overwritten. Give another name, or none for one made from the clock.` | `RDCUTR32 /snapshot: %s already exists in this directory, so the name %s is taken. Nothing was written, and nothing was overwritten. Give another name, or none for one made from the clock.` |
| `src/tree/rdcu_tr_snap.c:13158` | the USB Tree's window and reports | `RDCUTR32 /snapshot: %04u-%02u-%02u %02u:%02u, files named %s (the name given), in the current directory\n` | `RDCUTR32 /snapshot: %04u-%02u-%02u %02u:%02u, files named %s (the name given), in the current directory\n` |
| `src/tree/rdcu_tr_snap.c:13169` | the USB Tree's window and reports | `RDCUTR32 /snapshot: the clock reads %04u-%02u-%02u %02u:%02u, which is not a date and time this tool can name a file after. Set the clock and run it again. Nothing was written.\n` | `RDCUTR32 /snapshot: the clock reads %04u-%02u-%02u %02u:%02u, which is not a date and time this tool can name a file after. Set the clock and run it again. Nothing was written.\n` |
| `src/tree/rdcu_tr_snap.c:13180` | the USB Tree's window and reports | `RDCUTR32 /snapshot: all 26 names for this minute are taken in this directory\n(A to Z after the time). Wait a minute and run it again. Nothing was written,\nand nothing was overwritten.\n` | `RDCUTR32 /snapshot: all 26 names for this minute are taken in this directory\n(A to Z after the time). Wait a minute and run it again. Nothing was written,\nand nothing was overwritten.\n` |
| `src/tree/rdcu_tr_snap.c:13190` | the USB Tree's window and reports | `RDCUTR32 /snapshot: %04u-%02u-%02u %02u:%02u, files named %s, in the\ncurrent directory\n` | `RDCUTR32 /snapshot: %04u-%02u-%02u %02u:%02u, files named %s, in the\ncurrent directory\n` |
| `src/tree/rdcu_tr_snap.c:13237` | the USB Tree's window and reports | `rdcuxhci device report - RDCUTR32 /snapshot\n` | `rdcuxhci device report - RDCUTR32 /snapshot\n` |
| `src/tree/rdcu_tr_snap.c:13238` | the USB Tree's window and reports | `  tool               RDCUTR32 %s, built %s\n` | `  tool               RDCUTR32 %s, built %s\n` |
| `src/tree/rdcu_tr_snap.c:13322` | the USB Tree's window and reports | `RDCUTR32 %s, built %s` | `RDCUTR32 %s, built %s` |
| `src/tree/rdcu_tr_snap.c:13445` | the USB Tree's window and reports | `Run RDCUTR32 /snapshot again with another name, or none.` | `Run RDCUTR32 /snapshot again with another name, or none.` |
| `src/tree/rdcu_tr_snap.c:13447` | the USB Tree's window and reports | `Run RDCUTR32 /snapshot again: it takes the next letter.` | `Run RDCUTR32 /snapshot again: it takes the next letter.` |
| `src/tree/rdcu_tr_snap.c:13453` | the USB Tree's window and reports | `Run RDCUTR32 /snapshot again with another name, or none.` | `Run RDCUTR32 /snapshot again with another name, or none.` |
| `src/tree/rdcu_tr_snap.c:13455` | the USB Tree's window and reports | `Run RDCUTR32 /snapshot again: it takes the next letter.` | `Run RDCUTR32 /snapshot again: it takes the next letter.` |
| `src/tree/rdcu_tr_snap.c:13657` | the USB Tree's window and reports | `RDCUTR32 %s   built %s\n` | `RDCUTR32 %s   built %s\n` |
| `src/tree/rdcu_tr_snap.c:13659` | the USB Tree's window and reports | `read rdcuxhci.sys's own state off a running machine, for the maintainer.\n  RDCUTR32 /snapshot [NAME] [/c N]  .DEV + dump; NAME 8.3, else from clock\n  RDCUTR32 /dump [/c N] [/o BASE]   dump: BASE.TXT, .BIN, .PSC\n  RDCUTR32 /probe                   check the ROUTE only, dump nothing\n  RDCUTR32 /snapshot /?             the long version\n\n  /c N        controller index, opens \\\\.\\RDCUXHCN (98, ME: HCDN)\n  /o BASE     output basename (default RDCUTR32)\n  /nosysinfo  with a dump: skip reading the OS, BIOS, CPU and RAM\n\nThe log needs rdcuxhci's logging level at 2 or more (2 is the default): the\nRDC USB Tree's View > Logging level, or RDCUTR32 /setlevel rdcuxhci=2, then\nrestart.  For a bug report, File > Save Report is usually enough.\n` | `read rdcuxhci.sys's own state off a running machine, for the maintainer.\n  RDCUTR32 /snapshot [NAME] [/c N]  .DEV + dump; NAME 8.3, else from clock\n  RDCUTR32 /dump [/c N] [/o BASE]   dump: BASE.TXT, .BIN, .PSC\n  RDCUTR32 /probe                   check the ROUTE only, dump nothing\n  RDCUTR32 /snapshot /?             the long version\n\n  /c N        controller index, opens \\\\.\\RDCUXHCN (98, ME: HCDN)\n  /o BASE     output basename (default RDCUTR32)\n  /nosysinfo  with a dump: skip reading the OS, BIOS, CPU and RAM\n\nThe log needs rdcuxhci's logging level at 2 or more (2 is the default): the\nRDC USB Tree's View > Logging level, or RDCUTR32 /setlevel rdcuxhci=2, then\nrestart.  For a bug report, File > Save Report is usually enough.\n` |
| `src/tree/rdcu_tr_snap.c:13680` | the USB Tree's window and reports | `RDCUTR32 %s   built %s\n` | `RDCUTR32 %s   built %s\n` |
| `src/tree/rdcu_tr_snap.c:13682` | the USB Tree's window and reports | `read rdcuxhci.sys's log, PORTSC, slots and root port enumeration off a running\nmachine, through the door's USBUSER PassThru request.\n\n  /snapshot     the field report.  Writes BASE.DEV first - the xHCI\n                controllers' and this driver's devnodes with their Device\n                Manager status, problem code and allocated resources, and\n                the size, version and SHA-256 of rdcuxhci.sys, rdcuas.sys,\n                rdcuhlpr.sys, usbd.sys and usbui.dll -\n                then takes the dump into BASE.TXT, .BIN and .PSC.  BASE.DEV\n                is written even when the controller cannot be opened, and\n                says why there is no dump.  BASE is made from the local\n                clock, in the CURRENT directory: mDDhhmmS - the month as\n                1-9, A, B or C, the day, the hour (24h), the minute, and S\n                the first letter A-Z no file of the set already has.\n                /snapshot NAME, or /snapshot /o NAME, gives the base\n                instead: 1 to 8 letters, digits, '_' or '-' (not first), no\n                path, drive or extension, not a DOS device name (exit 2\n                otherwise), refused (exit 6) if any file of its set - .DEV\n                .TXT .BIN .PSC or a .TMP of one - exists already.  Takes\n                /c and /nosysinfo.  Exit 0 both complete, 3 the .TXT is not\n                complete, 4 no dump (the .DEV says why), 5 the .DEV is not\n                complete, 6 no free name, 7 the clock is not a valid date,\n                8 a file of the set appeared after the name was chosen.\n                /snapshot never replaces or deletes a file it did not make.\n  /dump         a dump alone: BASE.BIN (the raw extension image), BASE.PSC\n                (the raw PORTSC array) and BASE.TXT, replacing an earlier\n                set of that BASE; prints the resolved path.\n  /c N          controller index, default 0: opens \\\\.\\RDCUXHCN, else\n                \\\\.\\HCDN (a driver before 3.3.0.0); on 98 SE and ME\n                \\\\.\\HCDN, where Windows' own USB stack may hold HCD0\n                and leave rdcuxhci at 1 or 2.\n  /o BASENAME   output basename.  Default RDCUTR32, in the current\n                directory (beside /snapshot an 8.3 name only).\n  /probe        four controls on the route, for when nothing came back.\n  /nosysinfo    with a dump: do not read the system details the header\n                names (Windows version, BIOS, CPU, memory).\n\nThe levels: 0 off - the driver does not answer; 1, the default, the\ncounters, THE LOG and the PORTSC table in the .TXT; 2 + internal\naddresses.  Set them in the RDC USB Tree (View > Logging level) or with\nRDCUTR32 /setlevel rdcuxhci=<0-2>, then restart.  The .BIN is the raw\nextension image, saved at level 2 only; level 1 includes decoded state.\nThe snapshot's own lines name the driver's internal rung, 0 to 4: 3 is\nlevel 1 and 4 is level 2.\n` | `read rdcuxhci.sys's log, PORTSC, slots and root port enumeration off a running\nmachine, through the door's USBUSER PassThru request.\n\n  /snapshot     the field report.  Writes BASE.DEV first - the xHCI\n                controllers' and this driver's devnodes with their Device\n                Manager status, problem code and allocated resources, and\n                the size, version and SHA-256 of rdcuxhci.sys, rdcuas.sys,\n                rdcuhlpr.sys, usbd.sys and usbui.dll -\n                then takes the dump into BASE.TXT, .BIN and .PSC.  BASE.DEV\n                is written even when the controller cannot be opened, and\n                says why there is no dump.  BASE is made from the local\n                clock, in the CURRENT directory: mDDhhmmS - the month as\n                1-9, A, B or C, the day, the hour (24h), the minute, and S\n                the first letter A-Z no file of the set already has.\n                /snapshot NAME, or /snapshot /o NAME, gives the base\n                instead: 1 to 8 letters, digits, '_' or '-' (not first), no\n                path, drive or extension, not a DOS device name (exit 2\n                otherwise), refused (exit 6) if any file of its set - .DEV\n                .TXT .BIN .PSC or a .TMP of one - exists already.  Takes\n                /c and /nosysinfo.  Exit 0 both complete, 3 the .TXT is not\n                complete, 4 no dump (the .DEV says why), 5 the .DEV is not\n                complete, 6 no free name, 7 the clock is not a valid date,\n                8 a file of the set appeared after the name was chosen.\n                /snapshot never replaces or deletes a file it did not make.\n  /dump         a dump alone: BASE.BIN (the raw extension image), BASE.PSC\n                (the raw PORTSC array) and BASE.TXT, replacing an earlier\n                set of that BASE; prints the resolved path.\n  /c N          controller index, default 0: opens \\\\.\\RDCUXHCN, else\n                \\\\.\\HCDN (a driver before 3.3.0.0); on 98 SE and ME\n                \\\\.\\HCDN, where Windows' own USB stack may hold HCD0\n                and leave rdcuxhci at 1 or 2.\n  /o BASENAME   output basename.  Default RDCUTR32, in the current\n                directory (beside /snapshot an 8.3 name only).\n  /probe        four controls on the route, for when nothing came back.\n  /nosysinfo    with a dump: do not read the system details the header\n                names (Windows version, BIOS, CPU, memory).\n\nThe levels: 0 off - the driver does not answer; 1, the default, the\ncounters, THE LOG and the PORTSC table in the .TXT; 2 + internal\naddresses.  Set them in the RDC USB Tree (View > Logging level) or with\nRDCUTR32 /setlevel rdcuxhci=<0-2>, then restart.  The .BIN is the raw\nextension image, saved at level 2 only; level 1 includes decoded state.\nThe snapshot's own lines name the driver's internal rung, 0 to 4: 3 is\nlevel 1 and 4 is level 2.\n` |
| `src/tree/rdcu_tr_snap.c:13976` | the USB Tree's window and reports | `RDCUTR32 %s snapshot self-test\n` | `RDCUTR32 %s snapshot self-test\n` |
| `src/tree/rdcu_tr_snap.c:13977` | the USB Tree's window and reports | `This file was written by RDCUTR32 -selftest-report through the same writers the dump report uses, so that the incomplete-report branch can be driven on a host with no controller: RDCUSNAP_FAULT=write fails the writes, RDCUSNAP_FAULT=close fails the close.` | `This file was written by RDCUTR32 -selftest-report through the same writers the dump report uses, so that the incomplete-report branch can be driven on a host with no controller: RDCUSNAP_FAULT=write fails the writes, RDCUSNAP_FAULT=close fails the close.` |
| `src/tree/rdcu_tr_snap.c:14017` | the USB Tree's window and reports | `RDCUTR32` | `RDCUTR32` |
| `src/tree/rdcu_tr_snap.c:14050` | the USB Tree's window and reports | `%s is not taken here. Set rdcuxhci's logging level in the RDC USB Tree\n(View > Logging level), or run RDCUTR32 /setlevel rdcuxhci=<0-4>, then restart.\nNothing was changed.\n` | `%s is not taken here. Set rdcuxhci's logging level in the RDC USB Tree\n(View > Logging level), or run RDCUTR32 /setlevel rdcuxhci=<0-4>, then restart.\nNothing was changed.\n` |
| `src/tree/rdcu_tr_snap.c:14259` | the USB Tree's window and reports | `Nothing was written. RDCUTR32 /snapshot takes such a name, or none:\nRDCUTR32 /snapshot or RDCUTR32 /snapshot MYPC.\n` | `Nothing was written. RDCUTR32 /snapshot takes such a name, or none:\nRDCUTR32 /snapshot or RDCUTR32 /snapshot MYPC.\n` |
| `src/tree/rdcu_tr_snap.c:14363` | the USB Tree's window and reports | `RDCUTR32: opening %s\n` | `RDCUTR32: opening %s\n` |
| `src/tree/rdcu_tr_snap.c:14377` | the USB Tree's window and reports | `RDCUTR32: opening %s\n` | `RDCUTR32: opening %s\n` |
| `src/tree/rdcu_tr_snap.c:14773` | the USB Tree's window and reports | `  tool       RDCUTR32 %s, built %s\n` | `  tool       RDCUTR32 %s, built %s\n` |
| `src/tree/rdcutree.c:1027` | the USB Tree's window and reports | `%s: %s set to %d - %s, machine-wide (Services\\RdcUsb), for every %s.\n` | `%s: %s set to %d - %s, machine-wide (Services\\RdcUsb), for every %s.\n` |
| `src/tree/rdcutree.c:1614` | the USB Tree's window and reports | `rdcumark` | `rdcumark` |
| `src/tree/rdcutree.c:3774` | the USB Tree's window and reports | `  Mark service:        %s (rdcumark)\n` | `  Mark service:        %s (rdcumark)\n` |
| `src/tree/rdcutree.c:4652` | the USB Tree's window and reports | `  The driver's answer is not one this tool reads: use the RDCUTR32\n  of the same package.\n` | `  The driver's answer is not one this tool reads: use the RDCUTR32\n  of the same package.\n` |
| `src/tree/rdcutree.c:4752` | the USB Tree's window and reports | `  The driver's answer is not one this tool reads: use the RDCUTR32\n  of the same package.\n` | `  The driver's answer is not one this tool reads: use the RDCUTR32\n  of the same package.\n` |
| `src/tree/rdcutree.c:7333` | the USB Tree's window and reports | `RDCUINST.EXE` | `RDCUINST.EXE` |
| `src/tree/rdcutree.c:7333` | the USB Tree's window and reports | `RDCUIN64.EXE` | `RDCUIN64.EXE` |
| `src/tree/rdcutree.c:7334` | the USB Tree's window and reports | `RDCUWIZ.EXE` | `RDCUWIZ.EXE` |
| `src/tree/rdcutree.c:7334` | the USB Tree's window and reports | `RDCUWZ64.EXE` | `RDCUWZ64.EXE` |
| `src/tree/rdcutree.c:7945` | the USB Tree's window and reports | `%s machine-wide (Services\\RdcUsb)` | `%s machine-wide (Services\\RdcUsb)` |
| `src/tree/rdcutree.c:8068` | the USB Tree's window and reports | `%s is set machine-wide (Services\\RdcUsb), which every controller uses: to give one controller its own value, delete the machine-wide value first. Nothing was changed.` | `%s is set machine-wide (Services\\RdcUsb), which every controller uses: to give one controller its own value, delete the machine-wide value first. Nothing was changed.` |
| `src/tree/rdcutree.c:9678` | the USB Tree's window and reports | `\n... (cut: RDCUTR32 /set /show lists every value now)` | `\n... (cut: RDCUTR32 /set /show lists every value now)` |
| `src/tree/rdcutree.c:9713` | the USB Tree's window and reports | `\n\nThe settings: RDCUSET.TXT.` | `\n\nThe settings: RDCUSET.TXT.` |
| `src/tree/rdcutree.c:12918` | the USB Tree's window and reports | `rdcutr32-report.txt` | `rdcutr32-report.txt` |
| `src/tree/rdcutree.c:16210` | the USB Tree's window and reports | `%s\\RDCUSET.TXT` | `%s\\RDCUSET.TXT` |
| `src/tree/rdcutree.c:16260` | the USB Tree's window and reports | `RDCUSET.TXT` | `RDCUSET.TXT` |
| `src/tree/rdcutree.c:17003` | the USB Tree's window and reports | `RDCUTR32` | `RDCUTR32` |
| `src/tree/rdcutree.c:17675` | the USB Tree's window and reports | `Snapshot (the device report and the dumps RDCUTR32 /snapshot writes)\r\n\r\n` | `Snapshot (the device report and the dumps RDCUTR32 /snapshot writes)\r\n\r\n` |
| `src/tree/rdcutree.c:17688` | the USB Tree's window and reports | `/snapshot RDCUTR32 /c %d /nokeys` | `/snapshot RDCUTR32 /c %d /nokeys` |
| `src/tree/rdcutree.c:17716` | the USB Tree's window and reports | `%s\\RDCUTR32.DEV` | `%s\\RDCUTR32.DEV` |
| `src/tree/rdcutree.c:17726` | the USB Tree's window and reports | `%s\\RDCUTR32.TXT` | `%s\\RDCUTR32.TXT` |
| `src/tree/rdcutree.c:17741` | the USB Tree's window and reports | `RDCUTR32` | `RDCUTR32` |
| `src/tree/rdcutree.c:17744` | the USB Tree's window and reports | `RDCUTR32` | `RDCUTR32` |
| `src/tree/rdcutree.c:17746` | the USB Tree's window and reports | `%s\\RDCUTR32%s` | `%s\\RDCUTR32%s` |
| `src/tree/rdcutree.c:17748` | the USB Tree's window and reports | `%s\\RDCUTR32%s.TMP` | `%s\\RDCUTR32%s.TMP` |
| `src/tree/rdcutree.c:18777` | the USB Tree's window and reports | `RDCUSB-NONE` | `RDCUSB-NONE` |
| `src/tree/rdcutree.c:18905` | the USB Tree's window and reports | `RDCUTR64.EXE` | `RDCUTR64.EXE` |
| `src/tree/rdcutree.c:18915` | the USB Tree's window and reports | `This is the RDC USB Tree for 32-bit Windows, and RDCUTR64.EXE is not beside it. On 64-bit Windows it runs with limits: it reads the 32-bit view of HKLM\\Software, so what it shows from the start at login (Run) and from Setup's records (Software\\RdcUsb) may be wrong, it does not show the devices' resources, and Eject may fail. For the full tool, put RDCUTR64.EXE from the package's tools\\rdcutree folder beside it.` | `This is the RDC USB Tree for 32-bit Windows, and RDCUTR64.EXE is not beside it. On 64-bit Windows it runs with limits: it reads the 32-bit view of HKLM\\Software, so what it shows from the start at login (Run) and from Setup's records (Software\\RdcUsb) may be wrong, it does not show the devices' resources, and Eject may fail. For the full tool, put RDCUTR64.EXE from the package's tools\\rdcutree folder beside it.` |
| `src/tree/rdcutree.c:18968` | the USB Tree's window and reports | `RDCUTR64.EXE, the RDC USB Tree for 64-bit Windows, did not start.` | `RDCUTR64.EXE, the RDC USB Tree for 64-bit Windows, did not start.` |
| `src/tree/rdcutree.manifest:10` | the manifest (Windows shows the description nowhere a user reads it) | `<assemblyIdentity version="@RDCU_WINDOWS_VERSION@" processorArchitecture="*" name="RdcUsb.rdcutree" type="win32"/>` | `<assemblyIdentity version="@RDCU_WINDOWS_VERSION@" processorArchitecture="*" name="RdcUsb.rdcutree" type="win32"/>` |
| `src/tree/rdcutree.rc:13` | the USB Tree's window and reports | `rdcutree.ico` | `rdcutree.ico` |
| `src/tree/rdcutree.rc:14` | the USB Tree's window and reports | `rdcutree-f.ico` | `rdcutree-f.ico` |
| `src/tree/rdcutree.rc:21` | the USB Tree's window and reports | `rdcutree.manifest` | `rdcutree.manifest` |
| `src/tree/rdcutree.rc:39` | the USB Tree's window and reports | `rdcutree\0` | `rdcutree\0` |
| `src/tree/rdcutree.rc:41` | the USB Tree's window and reports | `RDCUTR32.EXE\0` | `RDCUTR32.EXE\0` |
| `src/wdm/rdcu_mark_core.c:938` | the installer | `not an xHCI98 controller` | `not an RDC USB controller` |
| `src/wdm/rdcu_mark_core.c:1852` | the installer | `a root hub or hub (USB\\, service xhci98): never` | `a root hub or hub (USB\\, service rdcuxhci): never` |
| `src/wdm/rdcu_mark_core.c:1861` | the installer | `another section with service xhci98: never` | `another section with service rdcuxhci: never` |
| `src/wdm/mark/rdcumark.c:310` | the installer | `\\RdcUsb` | `\\RdcUsb` |
| `src/wdm/mark/rdcumark.c:4146` | the installer | `started: rdcumark %s, Windows %lu.%lu build %lu, Restart %lu` | `started: rdcumark %s, Windows %lu.%lu build %lu, Restart %lu` |
| `src/wdm/mark/rdcumark.c:4267` | the installer | `RDCUMARK %s - the Thunderbolt safe-removal mark service (RDC)\n` | `RDCUMARK %s - the Thunderbolt safe-removal mark service (RDC)\n` |
| `src/wdm/mark/rdcumark.c:4284` | the installer | `RDCUMARK %s self-test\n` | `RDCUMARK %s self-test\n` |
| `src/wdm/mark/rdcumark.rc:6` | the installer | `rdcumark.manifest` | `rdcumark.manifest` |

## Names still without a name

The names that come from xHCI98 and were left as xHCI98's by the pattern above, with why: xHCI98's own files this project neither ships nor touches (`xhcimsi.sys`, XHCIPERF), names that are no output (a structure, a function), the virtual high-speed hub's settings, which get no name, and the source files, which are renamed by a step of their own; and a folder name inside a sentence. 11 names.

| Name | Proposed | What it is | Where (first three) | Count |
|---|---|---|---|---|
| `IsXhciDesc` |  | to be named | `src/installer/rdcusil.vbs:144`, `src/installer/rdcusil.vbs:150`, `src/installer/rdcusil.vbs:152` | 5 |
| `noxhci` |  | to be named | `src/installer/README.TXT:337`, `src/installer/rdcu_inst_core.c:4560`, `src/installer/rdcu_inst_core.c:4920` | 7 |
| `nt31-xhci` |  | to be named | `src/installer/rdcu_inst_core.c:4316`, `src/installer/rdcu_inst_eng.c:32905` | 2 |
| `nt35-xhci` |  | to be named | `src/installer/rdcu_inst_core.c:4316`, `src/installer/rdcu_inst_eng.c:32905` | 2 |
| `nt351-xhci` |  | to be named | `src/installer/rdcu_inst_core.c:4316`, `src/installer/rdcu_inst_eng.c:32905` | 2 |
| `nt4-xhci` |  | to be named | `src/installer/rdcu_inst_core.c:4316`, `src/installer/rdcu_inst_eng.c:32905` | 2 |
| `Xhci` |  | to be named | `src/installer/rdcu_inst_core.c:12377` | 1 |
| `XHCIHC_COUNTERS` |  | to be named | `src/tree/rdcu_tr_snap.c:4378` | 1 |
| `XHCIPERF.EXE` |  | to be named | `src/installer/rdcu_inst_eng.c:33546` | 1 |
| `XHCIPERF.TXT` |  | to be named | `src/installer/rdcu_inst_eng.c:33546` | 1 |
| `xhciReset` |  | to be named | `src/tree/rdcu_tr_snap.c:4210` | 1 |

## Sentences written by the change sets

The sentences design record 0002's change sets wrote in place of what they removed, and those of this project's own files (the guard and the boot converter's refusal messages), listed by hand in `scripts/arrival-installer/drafts.json`. Task 8.13 supersedes the former test-set report line. Hard marks entries originally put to the maintainers first. 708 rows.

Approved as it stands (roadmap question 30): the 497 register rows at commit aa04bf0bafa4b93c021324cbf421e2ec9a015f54, including the gathered fragments. The information line in set 2037 was approved in questions 30 and 2037. The twelve sentences of set 0250 (printer monitor removal on Windows 95, 98 and Me) were approved as drafted by the maintainers. The two sentences of set 0072 (the UAS INFs in the 98-ME folder of the extracted download, in the Setup steps and the installer readme) were approved as drafted by the maintainers.

| Set | Where | Hard | Text |
|---|---|---|---|
| 2 | `src/installer/rdcu_inst_x98.c inst_x98_message` |  | `xHCI98 is installed on this computer (found: %s). Uninstall xHCI98 first from Add/Remove Programs, restart Windows, then run this Setup again. Nothing has been changed.` |
| 2 | `src/installer/rdcu_inst_x98.c inst_x98_message` |  | `Setup could not check whether xHCI98 is installed: %s could not be read. Nothing has been changed.` |
| 2 | `src/installer/rdcu_inst_x98.c inst_x98_log_line` |  | `xhci98: installed (%s); stopped before any change / xhci98: not read (%s); stopped before any change / xhci98: not installed; its leftovers above are left as they are` |
| 2 | `src/installer/rdcu_inst_x98.c leftover` |  | `Left by an earlier xHCI98 (not changed): %s` |
| 2 | `src/installer/rdcu_inst_eng.c inst_eng_usage` |  | `4 done, steps left for you; 5 xHCI98 is installed, nothing changed.` |
| 3 | `src/installer/README.TXT Exit codes` |  | `5  xHCI98 is installed, or Setup could not read whether it is: uninstall xHCI98 first; nothing was changed` |
| 3 | `src/installer/rdcu_inst_eng.c input_warning` |  | `BEFORE YOU CONTINUE: USB keyboards and mice on this controller stop working for a moment while it restarts. Have a keyboard/mouse that uses alternative connections like PS/2.` |
| 5 | `src/installer/rdcu_inst_core.c inst_page_text INST_PT_STOR` | hard | `USB storage on Win 98 SE (found, not changed)` |
| 5 | `src/installer/rdcu_inst_core.c inst_page_text INST_PT_STOR_T` | hard | `Reported only: this package has no storage driver yet.` |
| 5 | `src/installer/rdcu_inst_core.c inst_stor_found_text` | hard | `NUSB's USB storage files were not found. This package has no USB storage driver yet, so USB disks need one from elsewhere on Windows 98 SE.` |
| 5 | `src/installer/rdcu_inst_core.c inst_stor_found_text` | hard | `NUSB's USB storage files are installed: %s. Left as they are.` |
| 5 | `src/installer/rdcu_inst_core.c inst_stor_found_text` | hard | `Found: %s. Only some of NUSB 3.3's seven storage files; left as they are (see the log).` |
| 5 | `src/installer/rdcu_inst_core.c inst_stor_short_text` | hard | `USBSTOR.INF found without USBNTMAP.INF: see the Summary. / NUSB's storage files found: left as they are. / Some of NUSB's storage files found: left as they are. / NUSB's entry found, its storage files not: see the log. / No USB storage driver found; this package has none yet.` |
| 5 | `src/installer/rdcu_inst_eng.c stor_print_plan` | hard | `USB storage on Windows 98 SE (found, not changed):` |
| 5 | `src/installer/rdcu_inst_eng.c inst_eng_stor_summary` | hard | `USB storage on Windows 98 SE: %s` |
| 5 | `src/installer/rdcu_inst_eng.c stor_question` |  | `/nostorage: nothing of storage is changed in any case.` |
| 5 | `src/installer/rdcu_inst_eng.c eng_read_body` |  | `Cannot continue: /storage: this package has no USB storage driver yet. NUSB's storage, where it is installed, is left as it is.` |
| 5 | `src/installer/rdcu_inst_eng.c stor_advice_out` |  | `On Windows 98 SE every USB disk, UAS included, needs a USB storage driver. This package has none yet; NUSB's mass-storage part, where installed, serves them.` |
| 5 | `src/installer/rdcu_inst_eng.c print_uas_fix` |  | `Code 2: USBNTMAP.SYS, one of the USB storage drivers, is missing. Install NUSB's mass-storage part; the disk starts after Windows restarts.` |
| 5 | `src/installer/rdcu_inst_eng.c inst_eng_usage` |  | `/storage      refused: this package has no USB storage driver yet / /nostorage    accepted; nothing of storage is changed in any case` |
| 5 | `src/installer/rdcu_inst_help.c Components` |  | `USB storage on Win 98 SE: what was found of NUSB's storage files, reported and left as it is; this package has no storage driver yet.` |
| 5 | `src/installer/README.TXT the storage row` | hard | `USB storage on Win 98 SE (found, not changed). Windows 98 SE has no USB mass-storage driver of its own: every USB disk, Bulk-Only or UAS under rdcuas.sys, needs one, such as NUSB's mass-storage part. This package has no USB storage driver yet and carries none of NUSB's files. The row only reports what it finds ... nothing of them is installed, changed or removed, by an install or by the uninstall.` |
| 5 | `src/installer/README.TXT INSTALL /console /storage` |  | `refused: this package has no USB storage driver yet; /nostorage is accepted and changes nothing` |
| 6 | `src/installer/rdcu_inst_help.c Thunderbolt and USB4` | hard | `NVMe drives behind Thunderbolt or USB4 need an NVMe driver; this package carries none.` |
| 6 | `src/installer/README.TXT the Thunderbolt and USB4 page` | hard | `NVMe drives behind Thunderbolt or USB4 need an NVMe driver; this package carries none.` |
| 6 | `src/installer/rdcu_inst_ej9x.c inst_ej_rejected` |  | `The drive cannot be asked to stop cleanly (its driver cannot be asked, or it was connected before Windows started), so it is not ejected from here. Shut down Windows before you unplug it.` |
| 6 | `src/installer/rdcu_inst_core.c instValues RdcUsbCmNoIrqStart` |  | `start a tunnelled NVMe drive that has no usable interrupt, for its driver to poll` |
| 6 | `src/tree/rdcu_tr_diag.c tr_ni_why, tr_ni_kind` |  | `not its driver / an NVMe controller` |
| 2 | `src/installer/rdcu_inst_x98.c check_records` |  | `xhci98: not evidence: USB Tree at login, this project's Tree under xHCI98's name` |
| 2 | `src/installer/rdcu_inst_eng.c tray_old_run_clear` |  | `The start at login under the earlier name "xHCI98 USB Tree" was removed. / (/list) The start at login under the earlier name "xHCI98 USB Tree" would be removed. / The start at login under the earlier name "xHCI98 USB Tree" could not be read or removed. / The start at login under the earlier name "xHCI98 USB Tree" starts %s, not this install's USB Tree: left as it is.` |
| 0017 | `src/installer/rdcu_inst_core.c instValues RdcUsbCmRingInterrupt (the Tree's Settings window shows the same)` |  | `2 (2000 and later) does the same by a message. / yes, by message` |
| 23 | `src/installer/rdcu_inst_cls.c inst_cls_line` |  | `%s: copied, not installed` |
| 23 | `src/installer/rdcu_inst_cls.c inst_cls_line` |  | `%s: copied, not installed (%.64s has a driver)` |
| 23 | `src/installer/rdcu_inst_cls.c inst_cls_line` |  | `%s: left out, no USB storage driver for it here` |
| 23 | `src/installer/rdcu_inst_eng.c cls_print_plan` |  | `Class drivers (the install folder's CLASS folder):` |
| 23 | `src/installer/rdcu_inst_eng.c cls_put` |  | `%s cannot be used as a folder: %s is not copied.` |
| 23 | `src/installer/rdcu_inst_eng.c cls_put` |  | `%s is a link: %s is not copied.` |
| 23 | `src/installer/rdcu_inst_eng.c cls_move` |  | `%s is kept: it was not moved.` |
| 23 | `src/installer/rdcu_inst_eng.c cls_remove_in` |  | `%s is not the folder Setup made: it is left as it is.` |
| 23 | `src/installer/rdcu_inst_eng.c cls_remove_in` |  | `Setup cannot tell whether %s is there: it is kept for the next run.` |
| 23 | `src/installer/rdcu_inst_cls.c inst_cls_line` |  | `%s: copied, staged and installed (no driver here serves it)` |
| 23 | `src/installer/rdcu_inst_eng.c cls_stage` |  | `Staged %s as %s. / Installed %s on the devices of %s%s. / %s was not installed on the devices of %s (error 0x%08lX). / %s could not be staged (error 0x%08lX). / %s is not staged: its copy is not in place. / %s is not staged: %s. (this run's copy is not in place / a routine of setupapi.dll or newdev.dll is missing) / The new staged %s (%s) is left: Windows did not uninstall it (error 0x%08lX). / %s is not installed on its devices: the earlier staged %s is kept. / %s was staged as %s, a name Setup does not record: it is not uninstalled by Setup, and nothing is installed from it. / The new staged %s (%s) is left: Setup has no record of it. / HKLM\%s\%s could not be read: %s is not staged.` |
| 23 | `src/installer/rdcu_inst_eng.c cls_unstage` |  | `Uninstalled the staged %s (%s). / The staged %s (%s) is left: Windows did not uninstall it (error 0x%08lX); a device may be installed from it. / Removed the staged %s (%s) from the driver store. / The staged %s (%s) is left: its files could not be deleted (error %lu). / The staged %s (%s) is left: %s (a device is installed from it / it is not this package's INF / the devices' drivers could not be read whole). / The staged %s (%s) would be uninstalled.` |
| 23 | `src/installer/rdcu_inst_eng.c cls_staged_set, cls_unstage_all` |  | `HKLM\%s\%s could not be written (error %ld). / HKLM\%s\%s could not be deleted (error %ld). / HKLM\%s\%s is not a staged copy's name: it is deleted. / HKLM\%s could not be opened (error %ld): its staged copies are left for the next uninstall. / HKLM\%s holds more than %d records: the rest are left for the next uninstall. / A value of HKLM\%s could not be read (error %ld): it is left.` |
| 0051 | `src/installer/rdcuwiz.rc IDD_COMPONENTS` |  | `Remove what an earlier xHCI98 left on this computer` |
| 0051 | `src/installer/rdcu_inst_eng.c left_plan_out` |  | `An earlier xHCI98 left %lu item(s) on this computer (listed in the log).` |
| 0051 | `src/installer/rdcu_inst_eng.c left_plan_out` |  | `(/list) The removal is listed at the end.` |
| 0051 | `src/installer/rdcu_inst_eng.c left_plan_out` |  | `Setup removes them first, never what Windows or NUSB uses.` |
| 0051 | `src/installer/rdcu_inst_eng.c left_plan_out` |  | `They are left as they are (/leftovers removes them).` |
| 0051 | `src/installer/rdcu_inst_eng.c left_plan_out` |  | `They are left as they are.` |
| 0051 | `src/installer/rdcu_inst_eng.c left_ask` |  | `Remove what the earlier xHCI98 left (listed in the log)? Y: remove them; nothing Windows or NUSB uses is touched. N: leave them as they are.` |
| 0051 | `src/installer/rdcu_inst_eng.c left_remove` |  | `Removing what the earlier xHCI98 left...` |
| 0051 | `src/installer/rdcu_inst_eng.c left_remove` |  | `%lu removed, %lu at the next start, %lu kept, %lu not removed (see the log).` |
| 0051 | `src/installer/rdcu_inst_eng.c inst_eng_usage` |  | `/leftovers    remove what an uninstalled xHCI98 left, without asking (never what Windows or NUSB uses)` |
| 0051 | `src/installer/rdcu_inst_core.c inst_parse_args` |  | `/leftovers belongs to an install` |
| 0051 | `src/installer/README.TXT The window` |  | `/leftovers (the box that removes what an uninstalled xHCI98 left, ticked; never what Windows or NUSB uses; unattended, the one way they are removed)` |
| 0051 | `src/installer/rdcu_inst_eng.c left_remove` |  | `What the earlier xHCI98 left is too long a list to be read whole: nothing of it was removed (see the log).` |
| 0051 | `src/installer/rdcu_inst_eng.c left_plan_out` |  | `What an earlier xHCI98 may have left on this computer could not be read (see the log).` |
| 0054 | `src/installer/rdcu_inst_wwdm.c inst_wwdm_text` |  | `This Windows needs rdc-winwdm, installed first, and it was not found: %s. Install rdc-winwdm first (from the releases of github.com/Retro-Driver-Consortium/rdc-winwdm; SETUP.EXE in its %s folder), restart Windows, then run this Setup again. Nothing has been changed.` |
| 0054 | `src/installer/rdcu_inst_wwdm.c inst_wwdm_text` |  | `%s is not in the registry / its service WDMHOST is disabled / %s names no file / %s is not there` |
| 0054 | `src/installer/rdcu_inst_wwdm.c inst_wwdm_text` |  | `Setup could not check whether rdc-winwdm is installed: %s could not be read. Nothing has been changed.` |
| 0054 | `src/installer/rdcu_inst_wwdm.c inst_wwdm_text` |  | `Setup could not check whether rdc-winwdm is installed: %s names its file in a form Setup does not read. Nothing has been changed.` |
| 0054 | `src/installer/rdcu_inst_wwdm.c inst_wwdm_text` |  | `rdc-winwdm is installed (found: %s), but this package does not install its drivers on this Windows yet. Nothing has been changed.` |
| 0054 | `src/installer/rdcu_inst_wwdm.c inst_wwdm_log_line` |  | `winwdm: %s (%s; %s); stopped before any change` |
| 0002 | `src/installer/rdcu_inst_parts.c inst_part_refusal` |  | `The Thunderbolt / USB4 driver's PCI-port filter is missing; unzip this release's package again: %s` |
| 0002 | `src/installer/rdcu_inst_parts.c inst_part_refusal` |  | `The Thunderbolt / USB4 driver's safe-removal mark service is missing; unzip this release's package again: %s` |
| 0002 | `src/installer/rdcu_inst_parts.c inst_part_refusal` |  | `This package has no Thunderbolt / USB4 driver (rdcucm.sys), but holds a file of its support; unzip this release's package again: %s` |
| 0056 | `src/installer/rdcu_inst_upg.c inst_upg_stop_text` |  | `Setup could not read whether xHCI98 is installed, or whether a restart is owed for it (see the log). Nothing was changed.` |
| 0056 | `src/installer/rdcu_inst_upg.c inst_upg_stop_text` |  | `The xHCI98 installed is a release this Setup does not know (it knows 3.6.0.0 and earlier), or the version of one of its files could not be read. Uninstall xHCI98 with its own uninstall, then run Setup again. Nothing was changed.` |
| 0056 | `src/installer/rdcu_inst_upg.c inst_upg_stop_text` |  | `Windows has a restart owed for xHCI98. Restart Windows, then run Setup again. Nothing was changed.` |
| 0056 | `src/installer/rdcu_inst_upg.c inst_upg_stop_text` |  | `This package does not replace every part of the xHCI98 installed yet: %s. Uninstall xHCI98 with its own uninstall first, then run Setup again. Nothing was changed. (the parts: its UAS disk driver, its Thunderbolt / USB4 connection manager, its PCI-port filter, its mark service, its USB4 networking, its USB driver, its USB helper, its tools; or a part of it)` |
| 0056 | `src/installer/rdcu_inst_upg.c inst_upg_stop_text` |  | `xHCI98 is installed. The unattended mode and the script installer upgrade it only with /upgrade. Nothing was changed.` |
| 0056 | `src/installer/rdcu_inst_upg.c inst_upg_stop_text` |  | `xHCI98 cannot be upgraded here: what Setup needs to put it back, if the upgrade fails, is missing or could not be read (see the log). Nothing was changed.` |
| 0056 | `src/installer/rdcu_inst_upg.c inst_upg_stop_text` |  | `An earlier upgrade from xHCI98 was put back. The unattended mode and the script installer try again only with /force. Nothing was changed.` |
| 0056 | `src/installer/rdcu_inst_upg.c inst_upg_plan_text` |  | `xHCI98 %s is installed (%s). Setup upgrades it in place: this package's drivers are put on the USB controllers xHCI98 serves, and xHCI98 is kept from starting; its files are kept until the restart. After the restart Setup checks the controllers and removes xHCI98; if the check fails, it puts xHCI98 back and removes this package. USB keyboards and mice on those controllers stop for a moment while each controller changes driver. Stor98 and NUSB's files are kept. Windows must be restarted to finish.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `An upgrade from xHCI98 is under way (%s): /list changes nothing.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `The journal of an upgrade from xHCI98 could not be read.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `The last upgrade from xHCI98: %s` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `An earlier upgrade from xHCI98 was taken up first (%s).` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `An upgrade from xHCI98 stopped after three attempts (%s); see the log.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `Try it once more at the next start? Y yes, N no (anything else also answers no). Enter for [N]:` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `It will be tried again at the next start of Windows.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `Restart Windows to go on with the upgrade from xHCI98; nothing else was changed.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `The upgrade from xHCI98 has steps left (%s); see the log. Nothing else was changed.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_decide` |  | `Setup could not read the devices xHCI98 serves. Nothing was changed.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_stage1` |  | `Upgrading from xHCI98` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_stage1` |  | `The devices beneath a controller xHCI98 serves could not be read: the upgrade is not begun.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_stage1` |  | `The upgrade's journal could not be begun: nothing of xHCI98's was changed.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_stage1` |  | `A controller's settings could not be kept.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_stage1` |  | `xHCI98's settings could not be kept (see the log).` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_stage1` |  | `The upgrade stopped: %s` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_stage1` |  | `The upgrade stopped: xHCI98's mark service did not stop.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_stage1` |  | `The upgrade stopped: the devices' filter lists could not be read whole (see the log).` |
| 0056 | `src/installer/rdcu_inst_eng.c tb_question` |  | `The upgrade from xHCI98 puts it in place of xHCI98's: installed without asking.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_stage1` |  | `xHCI98 kept from starting; its controllers moved` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_end` |  | `RESTART Windows to finish the upgrade from xHCI98.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_end` |  | `The upgrade from xHCI98 did not complete: xHCI98 is put back.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_dev_apply` |  | `Moving %s to %s ... ` |
| 0056 | `src/installer/rdcu_inst_eng.c stk_read` |  | `The USB drivers are in this run: the upgrade from xHCI98 puts them on its controllers.` |
| 0056 | `src/installer/rdcu_inst_eng.c usage` |  | `/upgrade      upgrade an installed xHCI98 in place (the unattended mode and the script installer need it)` |
| 0056 | `src/installer/rdcu_inst_upgw.c inst_upgw_restore_point` |  | `RDC USB upgrade from xHCI98` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_end` |  | `Restart Windows: this package is removed at the next start, after xHCI98 is read back again.` |
| 0056 | `src/installer/rdcu_inst_eng.c upg_take_up` |  | `An earlier upgrade from xHCI98 was put back; this package is removed at the next start of Windows. Restart Windows; nothing else was changed.` |
| 0002 | `src/installer/rdcu_inst_eng.c tray_old_exe_remove` |  | `%s is in use: it will be deleted at the restart.` |
| 0002 | `src/installer/rdcu_inst_eng.c tray_old_exe_remove` |  | `%s could not be deleted (error %lu); delete it after a restart.` |
| 0002 | `src/installer/rdcu_inst_eng.c tray_keys_remove` |  | `RDC USB Tree's settings for this user (HKCU\%s) removed.` |
| 0002 | `src/installer/rdcu_inst_eng.c tray_keys_remove` |  | `RDC USB Tree's settings for this user (HKCU\%s) could not be removed (error %lu); delete the key with regedit.` |
| 0002 | `src/installer/rdcu_inst_eng.c tray_remove` |  | `RDC USB Tree may still be running, so its settings for this user are kept. Run INSTALL /uninstall again after a restart to remove them.` |
| 0057 | `src/installer/rdcu_inst_ntw.c window_note` |  | `On this Windows Setup installs from the command line: run tools\rdcuinst\RDCUINST.EXE from the package in a command prompt. Nothing has been changed.` |
| 0057 | `src/installer/rdcu_inst_ntw.c plan_make` |  | `HKLM\%s has a Start value other than 4, so Windows' own loader could start %s beside rdc-winwdm's host. Remove that service (or set its Start to 4) first. Nothing has been changed.` |
| 0057 | `src/installer/rdcu_inst_ntw.c plan_say` |  | `The boxes (no controller can be listed on this Windows): / ticked: installed / unticked: left out / not installed (no box of its controller types is ticked)` |
| 0057 | `src/installer/rdcu_inst_ntw.c plan_say` |  | `%s: copied to %s; hosted by rdc-winwdm as %s, %d hardware id(s) (%s)` |
| 0057 | `src/installer/rdcu_inst_ntw.c plan_say` |  | `usbd.sys: copied to %s (this Windows has none) / this package's earlier copy replaced / this package's copy is in place; left as it is / the system has one (%s); left as it is` |
| 0057 | `src/installer/rdcu_inst_ntw.c end_code` |  | `rdc-winwdm's host is stopped and starts on demand: it loads the drivers when it next starts (HOSTCTL start, or the first program that uses WDMWAVE.DLL).` |
| 0057 | `src/installer/rdcu_inst_ntw.c run_uninstall` |  | `No install record in %s: the drivers' keys are taken by name, their files where their version resource is this project's.` |
| 0057 | `src/installer/rdcu_inst_ntw.c run_uninstall` |  | `%s: not removed, it is not this project's or has changed since the install` |
| 0057 | `src/installer/rdcu_inst_ntw.c inst_ntw_run` |  | `Cannot continue: %s is not taken on this Windows. Nothing has been changed.` |
| 0056 | `src/installer/rdcu_inst_core.c inst_upg_setting_head` |  | `xHCI98 settings you had changed (not carried over; set them again in RDC USB Tree if you need them):` |
| 0056 | `src/installer/rdcuwiz.c run_wizard` |  | `Upgrade from xHCI98` |
| 0056 | `src/installer/rdcuwiz.c upg_fill` |  | `xHCI98 is installed` |
| 0063 | `src/installer/rdcu_inst_eng.c pdr_print_plan (the plan's heading over each bridge's line, design record 0063, section 7)` |  | `Storage bridges:` |
| 0063 | `src/installer/rdcu_inst_cls.c instPdr (the bridges' names in the install's and the uninstall's messages, %s there)` |  | `storage bridge / UAS bridge` |
| 0063 | `src/installer/rdcu_inst_eng.c pdr_install_row, pdr_remove_row` |  | `The %s's files an earlier run left part way could not be put back: run Setup again, which puts them back first. / The %s's files an earlier run left part way were put back as it found them. / The %s's %s could not be installed, so %s was not copied. / The %s's %s could not be copied, so %s was not kept. / The %s's files could not be staged: %s or the marker beside it could not be read, made, sealed or taken away. / The %s's earlier files were put back. / The %s's earlier files could not all be put back: run Setup again, which puts them back first. / The %s's files could not be removed: no Windows folder. / The %s's %s could not be removed, so nothing after it was: restart Windows, then run the uninstall again.` |
| 0065 | `src/tree/rdcutree.c WinMain` |  | `The RDC USB Tree's window needs Windows NT 3.51 or later. /report <file> writes the report on this computer.` |
| 0065 | `src/tree/rdcutree.c report_key_block` |  | `Driver key: not read on this version of Windows.` |
| 0062 | `src/installer/rdcu_inst_eng.c vid_print_plan (the plan's heading)` |  | `Webcam driver:` |
| 0062 | `src/installer/rdcu_inst_vid.c inst_vid_line and inst_vid_plan_line (the plan's and the Summary's line)` |  | `rdcuvdu.inf: installed (no usbvideo.inf) / rdcuvdu.inf: not installed (usbvideo.inf has a driver) / rdcuvdu.inf: removed (usbvideo.inf now has a driver) / rdcuvdu.inf: not installed (usbvideo.inf could not be read) / rdcuvdu.inf: not installed (the package has one of its two files)` |
| 0062 | `src/installer/rdcu_inst_eng.c vid_nodes_remove, vid_stage, vid_uninstall_nodes` |  | `Removing %s ... (/list) / not removed (error 0x%08lX). / removed at the restart. / removed. / The cameras installed from %s cannot be listed: a routine of setupapi.dll is missing. / The device list could not be opened (error 0x%08lX): the cameras installed from %s are kept. / The device list could not be read to its end (error 0x%08lX). / Not every device's driver could be read: the cameras installed from %s may not all be found. / HKLM\%s\%s could not be read: %s is left as it is. / The staged %s (%s) is kept, with the cameras installed from it: this Windows has no SetupUninstallOEMInf. / The staged %s (%s) is kept for the next run: a camera installed from it was not removed. / The staged %s (%s) is kept for the next uninstall: a camera installed from it was not removed. / Windows was not asked to look at the devices again: unplug each camera and plug it in again, or restart Windows.` |
| 28 | `src/installer/rdcu_inst_eng.c stk_read` |  | `stack: EHCI box acts beside Windows' own companions (%s, %s).` |
| 0072 | `src/installer/rdcu_inst_core.c inst_page_text INST_PT_STOR` |  | `USB storage on Win 98 SE` |
| 0072 | `src/installer/rdcu_inst_core.c inst_page_text INST_PT_STOR_T` |  | `Ticked: the RDC storage driver is installed where none serves the disks; unticked, NUSB's storage keeps serving them.` |
| 0072 | `src/installer/rdcu_inst_eng.c stor_print_plan` |  | `USB storage on Windows 98 SE:` |
| 0072 | `src/installer/rdcu_inst_eng.c stor_advice_out` |  | `The RDC storage driver was not installed, so USB disks need one from elsewhere.` |
| 0072 | `src/installer/rdcu_inst_nusb.c inst_nusb_short` |  | `No USB storage driver found; the RDC one is not installed.` |
| 0072 | `src/installer/rdcu_inst_nusb.c inst_nusb_note` |  | `No USB storage driver was found. The RDC storage driver is not installed.` |
| 0071 | `src/installer/rdcu_inst_w95w.c package_read` |  | `Cannot continue: the package has some but not all of %s\%s, %s\%s, %s\%s and %s\%s, or one could not be read. Unzip the whole package.` |
| 0071 | `src/installer/rdcu_inst_w95w.c inst_w95_plan_out` |  | `The storage set %s and %s: put in %s\INF\OTHER; %s in %s\SYSTEM32\DRIVERS; %s in %s\SYSTEM\IOSUBSYS` |
| 0071 | `src/installer/rdcu_inst_w95w.c inst_w95_run` |  | `%s: put in %s\SYSTEM\IOSUBSYS` |
| 0071 | `src/installer/rdcu_inst_w95w.c inst_w95_run` |  | `%s could not be put in %s\SYSTEM\IOSUBSYS (error %lu).` |
| 0071 | `src/installer/rdcu_inst_w95w.c inst_w95_uninstall` |  | `the drivers' images (rdcuxhci.sys, rdcuehci.sys, rdcuhdu.sys, hidclass.sys, rdcuser.sys and rdcumsc.sys) in %s\SYSTEM32\DRIVERS, and the storage port driver file (rdcumsio.pdr) in %s\SYSTEM\IOSUBSYS%s` |
| 0071 | `src/installer/rdcu_inst_w95w.c record_full` |  | `Cannot continue: the install's record cannot hold every file of this update beside the older copies still installed. Nothing has been changed; uninstall this package first, then run Setup again.` |
| 0071 | `src/installer/rdcu_inst_w95w.c remove_older_infs` |  | `%s: removed (an older copy of this package's INF)` |
| 0071 | `src/installer/rdcu_inst_w95w.c remove_older_infs` |  | `%s: an older copy of this package's INF could not be removed (error %lu): delete it after the restart.` |
| 0002 | `src/installer/rdcu_inst_cls.c inst_mfr_line (question 1827)` |  | `%s: in the package, not copied` |
| 0002 | `src/installer/rdcuwiz.c class_fill (question 1827)` |  | `Manufacturers' drivers (not copied):` |
| 0002 | `src/installer/rdcuwiz.c class_fill (question 1827)` |  | `Manufacturers' drivers: this package carries none for this system.` |
| 0002 | `src/installer/rdcu_inst_help.c Class drivers (question 1827)` |  | `Drivers made for one manufacturer's devices that the package carries for this Windows are named on this page; none of them is copied or installed.` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c 98 SE and ME resident image` |  | `The package copy or %s could not be read: %s is kept.` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c owned NT UAS uninstall` |  | `rdcuas is kept; recovery remains.` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c owned NT UAS uninstall` |  | `rdcuas: %s. (removal waits for restart / removed)` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c function driver uninstall preview` |  | `%s: %s. (would be removed / kept; recovery remains)` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c function driver uninstall outcome` |  | `%s: %s. (removed / kept; recovery remains)` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c owned NT UAS uninstall` |  | `The service rdcuas is marked for deletion at restart.` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c owned NT UAS uninstall` |  | `%s is scheduled for deletion at restart.` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c NT UAS untick` |  | `rdcuas: a present device still uses the driver.` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c NT UAS preview` |  | `rdcuas: reuse current selection` |
| wi1130-fix2 | `src/installer/rdcu_inst_eng.c NT UAS preview` |  | `rdcuas: remove if no device still needs it` |
| 2032,2035 | `src/bootconv/README.TXT release scope` |  | `USB Setup media and installed-system conversion for Windows NT 3.1 to` |
| 2032,2035 | `src/bootconv/README.TXT release scope` |  | `4.0 are planned for a later release. USB boot conversion for Windows` |
| 2032,2035 | `src/bootconv/README.TXT release scope` |  | `98 SE and ME is planned for release 2.` |
| 2032 | `src/installer/README.TXT Windows 95 release scope` |  | `Windows 95 installation, including use of RDCUDI.EXE on Windows 95, is` |
| 2032 | `src/installer/README.TXT Windows 95 release scope` |  | `planned for a later release.` |
| 0109 | `src/installer/rdcu_inst_trkey.h INST_TREE_KEY_PREVIEW` |  | `(/list) (HKCU\%s) would be removed.` |
| 11.37 | `src/bootconv/rdcubio.c serviceTemplate` |  | `Windows has not installed its USB mass-storage service. Connect a USB mass-storage device to a controller Windows already supports. Let Windows install its USB storage driver and use matching Windows media if prompted` |
| 11.37 | `src/bootconv/rdcubio.c retentionMarkers` |  | `missing kernel resolver import` |
| 11.37 | `src/bootconv/rdcubio.c nativeOem` |  | `expected RDCUXHCI` |
| 11.37 | `src/bootconv/rdcubio.c nativeOem` |  | `duplicate OEM section` |
| 11.37 | `src/bootconv/rdcubio.c nativeOem` |  | `unexpected OEM row` |
| 11.37 | `src/bootconv/rdcubio.c sameInstalledDriver` |  | `no native amd64 helper` |
| 11.37 | `src/bootconv/rdcubio.c registryDwordProof` |  | `expected DWORD 1` |
| 11.37 | `src/bootconv/rdcubio.c nativeDependencies` |  | `expected a native amd64 driver; PE machine, magic and subsystem in hex bytes` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `invalid amd64 recipe` |
| 0062 | `docs/using/install.md Windows 98 SE and ME, step 4` |  | `If Windows shows **Insert Disk** while installing a USB controller or the RDC webcam driver, follow [When Windows asks for its installation files](#windows-installation-files).` |
| 0062 | `docs/using/install.md When Windows asks for its installation files, Windows 98 SE and ME` |  | ``When Windows installs the RDC webcam driver from `rdcuvdu.inf`, it uses Windows' `layout.inf`, `layout1.inf` and `layout2.inf` to find `stream.sys` and the capture files (`vfwwdm.drv`, `kstvtune.ax`, `ksxbar.ax`, `kswdmcap.ax`). Windows keeps any installed copy of `stream.sys`.`` |
| 0062 | `docs/using/install.md When Windows asks for its installation files, Windows 98 SE and ME` |  | `If the webcam install skips a needed file, run the camera's hardware wizard again with the Windows source available.` |
| 0109 | `src/installer/rdcu_inst_eng.c tray_keys_remove` |  | `(/list) RDC USB Tree's settings for this user:` |
| 0109 | `src/installer/rdcu_inst_eng.c tray_keys_remove` |  | `(/list) (HKCU\%s) would be kept. Setup could not verify that this key can be removed.` |
| 0109 | `src/installer/rdcu_inst_eng.c dir_remove` |  | `%s can be deleted after the restart if it is empty.` |
| 0109 | `src/installer/rdcu_inst_core.c inst_parse_args` |  | `/uninstall does not take /defaults, /set, /restage or /force` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Include /w9x with this operation.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `/w9x is accepted by BOOT\W9X\SETUP.EXE.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Run BOOT\CONVERT\X64\RDCUBOOT.EXE /restore on this system.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Recovery directory: %s\RDCUBAK` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Cannot take Setup's shared run lock. No changes.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Using BOOT.RST.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Using the registry mirror.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Restore requires a safe system directory and administrator rights.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `The recovery copies differ. Use /restore.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Cannot verify an alternate boot path for recovery.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Boot operation refused. Reason %u, item %u.` |
| 11.37 | `src/bootconv/rdcuboot.c confirm` |  | `Keep the whole RDCUBAK directory on separate recovery media before moving the disk.` |
| 11.37 | `src/bootconv/rdcuboot.c confirm` |  | `Apply this restore plan? [y/N] ` |
| 11.37 | `src/bootconv/rdcuboot.c planText` |  | `Restart required after conversion.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Conversion applied. Restart required.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Changes were rolled back. No restart required.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Recovery incomplete. Keep the recovery directory.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Restore complete.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `No changes.` |
| 11.37 | `src/bootconv/rdcuboot.c confirm` |  | `Windows may stop before logon if the USB boot path fails. Keep a separate way to start Windows and the restore files.` |
| 11.37 | `src/bootconv/rdcuboot.c confirm` |  | `Apply this boot-from-USB plan? [y/N] ` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Boot plan changed or could not be reserved. Use /list.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Check the recovery record with /restore /list, then use /restore from an alternate boot path.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Use /list to inspect the conversion and /restore to undo the saved plan.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Start Windows from the saved non-USB path before using /restore.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Cannot verify the installed boot dependencies and USBSTOR retention.` |
| 11.37 | `src/bootconv/rdcuboot.c launch` |  | `Cannot verify the worker against the BOOT source inventory.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Invalid boot conversion switches. Use /help.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `USB boot conversion` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `  /convert [/yes] [/controller:<BDF>] [/source:<absolute path>]` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `  /restore [/yes]` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `  /list [/convert or /restore]` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `  Include /w9x with an operation.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Cannot resolve the BOOT package. Supply /source.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Cannot identify a supported Windows family and native width.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `If RDCUBAK contains only empty folders, move it aside before retrying. Keep any recovery files.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Keep the closed recovery directory for its original Windows volume. Move it aside before retrying.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `Check available space for the recovery directory. Keep existing recovery files.` |
| 11.37 | `src/bootconv/rdcuboot.c run` |  | `Previous recovery directory: %s` |
| 11.37 | `src/bootconv/rdcuboot.c launch` |  | `If this system was already converted, use /restore to undo the saved plan.` |
| 9.8 | `src/installer/rdcuwiz.c boot_details` |  | `Windows NT 3.1 (EHCI)` |
| 9.8 | `src/installer/rdcuwiz.c boot_details` |  | `Windows NT 3.5 (EHCI)` |
| 9.8 | `src/installer/rdcuwiz.c boot_details` |  | `Windows NT 3.51 (EHCI)` |
| 9.8 | `src/installer/rdcuwiz.c boot_details` |  | `Windows NT 4.0 (EHCI)` |
| 9.8 | `src/installer/rdcuwiz.c boot_details` |  | `Windows NT 3.1 (xHCI)` |
| 9.8 | `src/installer/rdcuwiz.c boot_details` |  | `Windows NT 3.5 (xHCI)` |
| 9.8 | `src/installer/rdcuwiz.c boot_details` |  | `Windows NT 3.51 (xHCI)` |
| 9.8 | `src/installer/rdcuwiz.c boot_details` |  | `Windows NT 4.0 (xHCI)` |
| 11.39 | `src/bootconv/README.TXT` |  | `In the installer, choose Create a Setup driver disk on Components, or on the Boot from USB page after ticking Show advanced settings. Select the target system. For older NT, the system name includes the controller (EHCI or xHCI). In unattended mode, use /boot:disk with the options shown in INSTALL.BAT. You can also use the ready images above or assemble local media with the repository scripts below.` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Boot from USB` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Show advanced settings` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Make this system bootable from a USB disk` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Create a Setup driver disk` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Controller (optional PCI bus:device.function)` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Target Windows` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Medium` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Destination path` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Windows CD's I386 folder` |
| 11.38 | `src/installer/rdcuwiz.rc` |  | `Optional for full Windows 2000, XP or Server 2003 x86 media.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `The boot choice and its target were cleared when the choices were hidden.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `Choose one operation, or continue with ordinary Setup.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `1.44 MB floppy` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `Empty folder on a stick` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `Full x86 media require Windows 2000, XP or Server 2003 x86.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `Enter the PCI controller as bb:dd.f or dddd:bb:dd.f, or leave it blank.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `Ordinary Setup cannot continue. See the Welcome page for details.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `The converter opens the full plan and asks for your consent.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `The boot operation completed.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `The boot operation ended.` |
| 11.38 | `src/installer/rdcu_inst_core.c` |  | `Invalid or repeated boot switch: ` |
| 11.38 | `src/installer/rdcu_inst_core.c` |  | `Conflicting boot operation or inputs.` |
| 11.38 | `src/installer/rdcu_inst_core.c` |  | `A Setup driver disk requires /bootsys, /bootmedia and /bootdst.` |
| 11.38 | `src/installer/rdcu_inst_eng.c` |  | `An unattended boot operation requires /yes.` |
| 11.38 | `src/installer/rdcu_inst_eng.c` |  | `Windows may stop before logon if the USB boot path fails. Keep a separate way to start Windows and the restore files.` |
| 11.38 | `src/installer/rdcu_inst_eng.c` |  | `Keep the whole RDCUBAK directory on separate recovery media before restarting.` |
| 11.38 | `src/installer/rdcu_inst_eng.c` |  | `Keep the whole RDCUBAK directory. Use /restore from an alternate boot path.` |
| 11.38 | `src/installer/rdcu_inst_eng.c` |  | `A USB boot conversion owns files or settings used by this Windows. Use /restore from an alternate boot path before changing this installation.` |
| 11.38 | `src/installer/rdcu_inst_eng.c` |  | `/boot:convert [/bootctl:<BDF>] [/list or /yes]` |
| 11.38 | `src/installer/rdcu_inst_eng.c` |  | `/boot:disk /bootsys:<system> /bootmedia:floppy\|folder /bootdst:<path> [/bootcd:<matching I386 path>] [/list or /yes]` |
| 11.38 | `src/installer/rdcu_inst_eng.c` |  | `/boot:none selects ordinary Setup. Boot jobs run separately.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Cannot start the boot converter.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Cannot verify a boot converter for this Windows.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Choose an existing, empty folder on a removable stick with enough space.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `TXTSETUP.OEM must be at the root of the medium Setup reads. This copy may require a physical or virtual floppy for Setup.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Copy these Setup files? [y/N]` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `The destination changed before copying.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Setup files copied and read back successfully.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Copy failed. Some output may remain on the stick.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Copy failed. Verified output from this run was removed.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Writing the image overwrites the entire floppy.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Overwrite this floppy? [y/N]` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `The floppy was written and read back successfully.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Cannot verify or lock an unchanged 1.44 MB floppy.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Floppy write failed. The disk may be incomplete.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Cannot verify the selected Setup files, catalog or image.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Cannot assemble full x86 media. Check the OEM resource, matching CD files, catalog routines and floppy capacity.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `This ready disk supplies the controller only.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `For Setup onto USB, add the matching NT CD's DISK.SYS as RDCUDISK.SYS to a local copy.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Catalog membership checked. Signature trust and Setup acceptance are separate.` |
| 11.38 | `src/installer/rdcu_inst_help.c` |  | `Boot from USB: both choices start clear. When there is no room, the next page shows them under Show advanced settings.` |
| 11.38 | `src/installer/rdcu_inst_help.c` |  | `On this page, unticking Show advanced settings clears the operation and its target. Back and Next keep a visible choice.` |
| 11.38 | `src/installer/rdcu_inst_help.c` |  | `For recovery, start from that alternate path and use /restore.` |
| 11.38 | `src/installer/rdcu_inst_help.c` |  | `For a Setup driver disk, choose a target Windows, medium and destination.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `Restart required.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `Create a Setup driver disk for %s at %s. Setup will verify the files and destination before asking you to continue.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `Continue with ordinary Setup for Windows NT 4.0.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `Wait for the boot operation to finish.` |
| 11.38 | `src/installer/rdcuwiz.c` |  | `The converter opens the full plan and asks for your consent. Windows may stop before logon if the USB boot path fails. Keep a separate way to start Windows and the restore files.` |
| 11.38 | `src/installer/rdcu_inst_core.c` |  | `Enter a drive-absolute Destination and CD folder.` |
| 11.38 | `src/installer/rdcu_inst_eng.c` |  | `    Systems: nt31, nt35, nt351, nt4 (EHCI)\n             nt31-xhci, nt35-xhci, nt351-xhci, nt4-xhci (xHCI)\n             w2k, xp, w2003, xpx64, w2003x64\n` |
| 11.38 | `src/installer/rdcu_inst_una.c` |  | `/dir is for the console installer.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Copy Setup files to %s (volume %08lX, %s).` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `%s is a 1.44 MB floppy (media change count %lu).` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Floppy writing requires Windows NT. Choose a folder on a stick.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Full x86 media require the Windows catalog, Setup and version APIs.` |
| 11.38 | `src/installer/rdcu_inst_btm.c` |  | `Create a Setup driver disk for ` |
| 11.38 | `src/installer/rdcu_inst_help.c` |  | `/boot:convert [/bootctl:<BDF>], or /boot:disk with /bootsys, /bootmedia and /bootdst. The BDF is bb:dd.f or dddd:bb:dd.f. Choose folder media on Windows 98 SE or ME. /bootcd names the matching I386 folder on a host with the catalog, Setup and version APIs.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `The package has no verified Windows Own RDCUMSBV.VXD build.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `The installed RDCUMSBV.VXD is unreadable, missing or differs from the package.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `SYSTEM.INI or the RDCUMSBV static registry load is unreadable, foreign or duplicated.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup could not establish a coherent NUSB state.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup could not verify the selected PCI USB controller and its installed RDC binding.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup needs an explicit, complete RDC-owned companion group.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup could not verify the current RDC binding and recovery INF for every selected function.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup could not verify the installed RDC USB storage drivers and their device bindings.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `The installed USB storage drivers do not support starting Windows from USB.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `The installed USB storage drivers do not support handing the USB boot disk back to the firmware.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `SYSTEM.INI exceeds the 4096-byte restore record limit.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup could not finish reading the installed INFs for the NUSB check.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup could not read a device binding needed for USB boot.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup could not verify the package record for the installed USB storage drivers.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup could not verify that Windows can take over the selected USB controller and return it to the firmware.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup found more than one RDC USB storage unit and could not identify the boot disk.` |
| 11.37 | `src/bootconv/rdcuboot.c execute (Windows 9x refusal table)` |  | `Setup could not verify that the USB boot disk is connected to the selected controller and has no extra storage drivers.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `The Windows volume could not be matched to a single identified disk.` |
| 11.37 | `src/bootconv/rdcuboot.c execute` |  | `The USB controller could not be identified.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `The WDMHOST controller inventory could not be opened.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `WDMHOST did not return a complete supported controller inventory.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `The WDMHOST inventory did not identify a single matching PCI USB controller.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `The selected PCI USB controller could not be verified as running an RDC driver.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `The Windows disk did not provide a usable USB SCSI address.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `The Windows disk could not be linked to a dedicated RDC storage port on the selected controller.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `The WDMHOST controller inventory was not requested because the Windows disk was not identified as USB.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `The installed WDMHOST does not provide the controller inventory.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `WDMHOST did not return a complete controller tree.` |
| 11.37 | `src/bootconv/rdcuboot.c execute on NT 3.1 through NT 4.0` |  | `The Windows disk was linked to a dedicated RDC storage port, but the USB-system upgrade guard prevents conversion.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `A CriticalDeviceDatabase entry conflicts with the boot recipe.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `An installed xHCI or helper service, driver file, or USB class filter conflicts with the package.` |
| 11.37 | `src/bootconv/rdcubio.c observeNative` |  | `Cannot read an installed boot service, binding, filter, or driver file.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `Cannot read the installed USBSTOR.INF.` |
| 11.37 | `src/bootconv/rdcubio.c nativeDependencies` |  | `Cannot read the installed boot dependency.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `Cannot verify USBSTOR retention support in the packaged drivers.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `Cannot verify the packaged TXTSETUP.OEM boot recipe.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `Cannot verify the packaged xHCI INF or controller IDs.` |
| 11.37 | `src/bootconv/rdcubio.c nativeDependencies` |  | `Current and Default USBSTOR service templates differ.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `The Services or CriticalDeviceDatabase key is missing in a selected control set.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `The installed USBSTOR.INF does not match the boot recipe for this architecture.` |
| 11.37 | `src/bootconv/rdcubio.c nativeDependencies` |  | `The installed boot dependency has an invalid image or the wrong architecture.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `The installed xHCI binding conflicts with the package.` |
| 11.37 | `src/bootconv/rdcubio.c nativeDependencies` |  | `USBSTOR DependOnGroup must be absent.` |
| 11.37 | `src/bootconv/rdcubio.c nativeDependencies` |  | `USBSTOR service settings in the Current control set are invalid.` |
| 11.37 | `src/bootconv/rdcubio.c nativeDependencies` |  | `USBSTOR service settings in the Default control set are invalid.` |
| 11.37 | `src/bootconv/rdcubio.c readNative` |  | `USBSTOR service settings in the selected control sets are invalid or differ.` |
| 11.37 | `src/bootconv/README.TXT Preparing an installed Windows` |  | `Installed-system conversion is available for Windows 2000, XP and Server 2003 x86, and for XP x64 and Server 2003 x64, with an eligible xHCI controller. On x64 the launcher hands off to the native worker. It checks the installed amd64 boot drivers, the USBSTOR INF and service settings in Current and Default, and the package's xHCI boot recipe and USBSTOR retention support. NT 3.1, 3.5, 3.51 and 4.0, and 98 SE and ME are refused before a conversion plan or changes.` |
| 11.37 | `src/bootconv/README.TXT Preparing an installed Windows` |  | `The converter sets rdcuxhci and USBSTOR to boot start on both architectures. On x86 it also sets rdcuhlpr to boot start. It uses the installed Windows hub and storage files and leaves the start settings of external Windows hub services alone.` |
| 11.37 | `src/bootconv/README.TXT Recovery` |  | `These steps apply to conversions that created a restore record on Windows 2000, XP or Server 2003 x86, or XP x64 or Server 2003 x64. Start the same Windows by a path that does not need the USB drivers. Use BOOT\CONVERT\RDCUBOOT.EXE on x86 or BOOT\CONVERT\X64\RDCUBOOT.EXE on x64. Run /restore /list to see the reverse plan, then /restore to confirm it. Restore uses the saved BOOT.RST and file backups, with a registry copy of the undo record. Keep the executable and the whole RDCUBAK directory. The conversion source files are unnecessary for restore.` |
| 11.37 | `docs/using/boot-usb.md Prepare the installed system` |  | `The converter can prepare an installed Windows 2000, XP or Server 2003 x86 system, or an XP x64 or Server 2003 x64 system, with an eligible xHCI controller.` |
| 11.37 | `docs/using/boot-usb.md Prepare the installed system` |  | `\| Installed Windows \| Conversion availability \| \|---\|---\| \| 2000, XP and Server 2003 x86 \| Direct converter, subject to its preflight checks \| \| XP x64 and Server 2003 x64 \| Native amd64 worker, started directly or through the launcher \| \| NT 3.1, 3.5, 3.51 and 4.0 \| Conversion and preview are refused \| \| 98 SE and ME \| Conversion and preview are refused \|` |
| 11.37 | `docs/using/boot-usb.md Prepare the installed system` |  | `On x64 the worker checks the installed amd64 boot dependencies, the USBSTOR INF and the effective USBSTOR settings in both selected control sets. It also checks the xHCI package's boot recipe and USBSTOR retention support. Windows 95, Windows 98 first edition, Windows 3.x, Itanium, other NT architectures and Vista through Windows 10 have no conversion route in this package.` |
| 11.37 | `docs/using/boot-usb.md Prepare the installed system` |  | `Native conversion requires xHCI and the installed Windows hub and storage files. It sets the xHCI and USBSTOR services to boot start on both architectures. On x86 it also sets the helper to boot start. It leaves external Windows hub service startup settings alone. See [boot registry settings](settings-ntboot.md#native-2000-xp-and-server-2003).` |
| 11.37 | `docs/using/boot-usb.md Recover or undo` |  | `These steps apply to conversions that created a restore record on Windows 2000, XP or Server 2003 x86, or XP x64 or Server 2003 x64.` |
| 11.37 | `docs/using/boot-usb.md Recover or undo` |  | ``2. Use `BOOT\CONVERT\RDCUBOOT.EXE` on x86 or `BOOT\CONVERT\X64\RDCUBOOT.EXE` on x64. Run `/restore /list` to see the reverse plan and `/restore` to confirm it. Keep the executable with the restore record and backups. Restore reads these records without the conversion source files, family manifest or download sums. Resume an interrupted conversion or restore with `/restore`.`` |
| 11.37 | `docs/using/settings-ntboot.md Native 2000, XP and Server 2003` |  | `On XP x64 and Server 2003 x64, the native worker uses the xHCI and USBSTOR services. It checks the installed amd64 boot dependencies and USBSTOR INF. The effective USBSTOR template must agree in the Current and Default control sets. When USBSTOR is installed, the converter preserves its load-order group. A missing service uses the checked INF template. An RDC helper service or driver file causes refusal.` |
| 11.37 | `docs/using/install-unattended.md Direct converter` |  | ``Use the [installed-system conversion steps](boot-usb.md#prepare-the-installed-system) on Windows 2000, XP or Server 2003 x86, or on XP x64 or Server 2003 x64. Use these command forms with `BOOT\CONVERT\RDCUBOOT.EXE` on x86. On x64, the launcher starts the native worker for preview and conversion. Use `BOOT\CONVERT\X64\RDCUBOOT.EXE` directly with the same switches for any operation, including restore. Preview and conversion are refused on NT 3.1 to 4.0, 98 SE and ME.`` |
| 28 | `src/installer/rdcu_inst_core.c INST_CW_CMALONE` |  | `Windows 98 SE and ME have no USB 3 driver of their own. USB devices on xHCI controllers (including a dock's) need a USB 3 driver. Setup will install the Thunderbolt / USB4 connection manager. Other component choices still apply. RDC USB drivers already installed are kept.` |
| 28 | `src/installer/rdcu_inst_core.c INST_CW_TOOLS9X` |  | `Windows 98 SE and ME have no USB 3 driver of their own. USB devices on xHCI controllers (including a dock's) need a USB 3 driver. Setup will install the RDC USB tools. Other component choices still apply. RDC USB drivers already installed are kept.` |
| 28 | `src/installer/rdcu_inst_core.c INST_PT_DRIVERS_OFF` |  | `Setup adds the Thunderbolt / USB4 connection manager. Installed RDC USB drivers stay.` |
| 28 | `src/installer/rdcu_inst_core.c INST_PT_DRIVERS_TOOLS` |  | `Setup adds the RDC USB tools. Installed RDC USB drivers stay.` |
| 28 | `src/installer/rdcu_inst_help.c INST_HELP_COMP` |  | `RDC USB 3 driver: runs the USB 3 controllers listed on the Welcome page. Untick it to skip the USB 3 driver. Other component choices still apply.` |
| 28 | `src/installer/rdcu_inst_help.c INST_HELP_COMP` |  | `RDC USB 2.0 driver: runs eligible USB 2.0 (EHCI) controllers on Windows 98 SE, ME, 2000 before SP4 and 32-bit XP before SP1. It starts ticked where offered. It stays ticked if the RDC driver already runs a controller. The UHCI and OHCI companions stay on their drivers.` |
| 28 | `src/installer/README.TXT` |  | `/ehci (selects the USB 2.0 driver where Setup offers it; refused elsewhere except to keep the RDC driver during a handback to Windows' own driver),` |
| 28 | `src/installer/README.TXT` |  | `To skip the USB 3 driver and UAS, untick the USB 3 driver on the Components page. The USB 2.0 and Thunderbolt / USB4 choices still apply. To install the connection manager alone, leave USB 2.0 unticked where the box can be changed, or run INSTALL /console /cmonly. To install just the tools, leave USB 2.0 and Thunderbolt / USB4 unticked too. On Windows 98 SE and ME Setup warns when USB 3 is unticked: those systems have no USB 3 driver of their own.` |
| 28 | `src/installer/README.TXT` |  | `If the files are on the hard disk, use the folder Windows was installed from. Common locations are C:\WINDOWS\OPTIONS\CABS on Windows 98 SE and C:\WINDOWS\OPTIONS\INSTALL on ME.` |
| 28 | `src/installer/README.TXT` |  | `On Windows 98 SE, ME, 2000 before SP4 and 32-bit XP before SP1, Setup offers the RDC USB 2.0 driver on eligible controllers and starts with its box ticked. An existing Windows or third-party EHCI stack stays in place.` |
| 28 | `src/installer/README.TXT` |  | `A connection-manager-only run keeps installed RDC USB controller drivers. To go from the whole package to the connection manager alone, uninstall (Add/Remove Programs, or INSTALL /console /uninstall) and install again with the USB 3 and USB 2.0 driver boxes unticked where offered, or run INSTALL /console /cmonly. To add the controller drivers, run Setup again with their boxes ticked where offered. Add/Remove Programs lists one entry either way, named for what is installed.` |
| 31 | `src/installer/rdcu_inst_eng.c run_install_9x` |  | `%s could not be recorded` |
| 31 | `src/installer/rdcu_inst_eng.c EHCI without DevicePath work on 98 SE and ME` |  | `Install the drivers now` |
| 0015 | `src/installer/rdcu_inst_eng.c` |  | `Windows did not copy usbd.sys for %s. Have the Windows installation source available.` |
| 0015 | `src/installer/README.TXT` |  | `On Windows 2000 and XP, have the Windows installation source available if usbd.sys is missing. During EHCI installation, Windows can prompt for its installation media and wait for a response, even in an unattended run.` |
| 32 | `src/installer/rdcu_inst_eng.c inst_eng_usage` |  | `/audio        select USB audio and MIDI on Windows 95 or NT 3.1 to 4.0` |
| 32 | `src/installer/rdcu_inst_eng.c inst_eng_begin` |  | `/audio and /noaudio require Windows 95 or NT 3.1 to 4.0.` |
| 32 | `src/installer/rdcu_inst_w95w.c inst_w95_plan_out` |  | `USB audio and MIDI use rdc-winwdm's Windows 95 WinMM driver. See the kit's hosted WinMM instructions for availability.` |
| 32 | `src/installer/rdcu_inst_w95w.c inst_w95_plan_out` |  | `[%c] Class: USB audio and MIDI (/audio or /noaudio)` |
| 32 | `src/installer/rdcu_inst_w95w.c inst_w95_read` |  | `The USB audio and MIDI set is incomplete or unreadable. /audio: this package has no hosted USB audio and MIDI set.` |
| 32 | `src/installer/rdcu_inst_w95w.c audio_ask` |  | `Install USB audio and MIDI? / install it / leave it out` |
| 32 | `src/installer/rdcu_inst_w95w.c audio_record` |  | `%s: the USB audio and MIDI source or destination is unreadable, changed, or unowned.` |
| 32 | `src/installer/rdcu_inst_w95w.c inst_w95_run` |  | `The USB audio and MIDI files could not be recorded. Nothing has been changed.` |
| 32 | `src/installer/rdcu_inst_w95w.c audio_install` |  | `%s could not be installed. Run Setup again.` |
| 32 | `src/installer/rdcu_inst_w95w.c inst_w95_uninstall` |  | `the recorded USB audio and MIDI files, where their bytes match` |
| 32 | `src/installer/rdcu_inst_w95.c inst_w95_switches` |  | `Cannot continue: on Windows 95 Setup takes only /uninstall, /list, /yes, /thunderbolt, /defaults, /force, /nopause, /log, /set, /rdcupfw, /nordcupfw and the controller switches /uhci, /ohci, /ehci and /xhci (and their /no forms), and /audio and /noaudio.` |
| 32 | `src/installer/rdcu_inst_core.c inst_parse_args` |  | `/audio and /noaudio belong to an install` |
| 32 | `src/installer/rdcu_inst_core.c inst_parse_args` |  | `/audio and /noaudio contradict each other` |
| 32 | `src/installer/rdcu_inst_eng.c inst_eng_usage` |  | `/noaudio      leave USB audio and MIDI out of this install` |
| 32 | `src/installer/rdcu_inst_ntw.c audio_plan` |  | `The USB audio and MIDI set is incomplete or unreadable.` |
| 32 | `src/installer/rdcu_inst_ntw.c audio_plan` |  | `/audio: this package has no hosted USB audio and MIDI set.` |
| 32 | `src/installer/rdcu_inst_ntw.c plan_make` |  | `Install USB audio and MIDI? / install both drivers / leave them out` |
| 32 | `src/installer/rdcu_inst_ntw.c audio_owned` |  | `%s: existing hosted key, image or INF is unowned, changed or unreadable. Nothing has been changed.` |
| 32 | `src/installer/rdcu_inst_ntw.c plan_say` |  | `[%c] Class: USB audio and MIDI (/audio or /noaudio)` |
| 32 | `src/installer/rdcu_inst_ntw.c plan_say` |  | `In the rdc-winwdm kit's HOST folder, run HOSTCTL wave install and HOSTCTL midi install for WinMM programs.` |
| 32 | `src/installer/rdcu_inst_ntw.c run_uninstall` |  | `No readable install record in %s. Setup looks for other hosted drivers' keys by name and checks their files. Hosted USB audio and MIDI keys and files are left in place.` |
| 32 | `src/installer/rdcu_inst_ntw.c run_uninstall` |  | `no entries found for removal` |
| 32 | `src/installer/rdcu_inst_ntw.c run_uninstall` |  | `%s: kept with the hosted audio and MIDI keys` |
| 32 | `src/installer/rdcu_inst_w95w.c inst_w95_plan_out` |  | `%s and %s: put in %s\SYSTEM32\DRIVERS / %s and %s: put in %s\INF\OTHER` |
| 32 | `src/installer/rdcu_inst_w95w.c audio_install` |  | `%s: installed` |
| 32 | `src/installer/rdcu_inst_w95w.c inst_w95_uninstall` |  | `%s\%s, the record of this package's install on Windows 95, %s; Setup looks for other installed drivers by name. USB audio and MIDI files are left in place.` |
| fdcode | `src/installer/rdcu_inst_core.c driver_choice refusal` |  | `invalid driver choice: ` |
| fdcode | `src/installer/rdcu_inst_cls.c inst_fn_validate` |  | `%s: unknown, test-only or not for this system` |
| fdcode | `src/installer/rdcu_inst_ext.c inst_ext_validate` |  | `external set is absent or invalid` |
| fdcode | `src/installer/rdcu_inst_ext.c inst_ext_validate` |  | `%s: unknown or ineligible external package` |
| fdcode | `src/installer/rdcu_inst_ext.c inst_ext_validate` |  | `ambiguous external package id` |
| fdcode | `src/installer/rdcu_inst_core.c inst_other_label` |  | `External drivers` |
| fdcode | `src/installer/rdcu_inst_core.c inst_other_sentence` |  | `Selected packages copied to <install folder>\EXTDRV.` |
| fdcode | `src/installer/rdcu_inst_eng.c fn_read` |  | `driver choice requires the USB drivers in this run` |
| fdcode | `src/installer/rdcu_inst_eng.c inst_eng_cls_line` |  | `%s: not selected` |
| fdcode | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `not selected` |
| fdcode | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `copied only: Windows' own driver serves this` |
| fdcode | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `copied only: service could not be read` |
| 0126 | `src/installer/rdcu_inst_eng.c fn_unread_text` (the storage row, an unknown storage installation) |  | `copied only: unknown USB storage files found / left out: unknown USB storage files found` |
| fdcode | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `selected for installation` |
| fdcode | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `copied only: NUSB's storage serves this` |
| fdcode | `src/installer/rdcu_inst_eng.c fn_install_row` |  | `%s: completed.` |
| fdcode | `src/installer/rdcu_inst_eng.c fn_install_row` |  | `%s: removed.` |
| fdcode | `src/installer/rdcu_inst_eng.c fn_install_row` |  | `%s: failed.` |
| fdcode | `src/installer/rdcu_inst_eng.c fn_install_row` |  | `%s: failed; recovery remains.` |
| fdcode | `src/installer/rdcu_inst_eng.c ext_policy` |  | `unsigned: not for this system` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `Basic` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `Class` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `Manufacturer` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `external` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `Select or clear every eligible package.` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `BUTTON` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `%s: %s%s%s` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `No eligible drivers in this group.` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `Function drivers` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: the page is created` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: Class has a tri-state group control` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: UAS seeds a partial Class group` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: a partial group selects eligible children` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: a full group clears its children` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `rdcuas` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: UAS row updates the Components choice` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: an individual UAS override survives xHCI changes` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: Components UAS change updates its row` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: focus details use the final driver outcome` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: rebuilding after Back retains state and scrolling` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: arrows can reach the group's children` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: End scrolls the list` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: Home scrolls to the first row` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: external group selects its eligible packages` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: incompatible package cannot be selected` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: external group shows partial selection` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `choices: external selection survives Back and Next` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `the class drivers` |
| fdcode | `src/installer/rdcuwiz.c section 9.7 choices` |  | `the external drivers` |
| fdcode | `src/installer/rdcuwiz.rc section 9.7 choices` |  | `MS Sans Serif` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `select it` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `clear it` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `  Type Y or N, or Enter: ` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `External drivers:
` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `Select eligible packages; Windows ranks their drivers.` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `The external set is absent or invalid; no packages can be selected.` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `%s: %s; %s%s%s` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `  /basic, /nobasic  select or clear eligible Basic function drivers
  /class, /noclass  select or clear eligible Class drivers, including UAS
  /mfr, /nomfr  select or clear function Manufacturer drivers
  /ext, /noext  select or clear eligible optional external packages
  /drv:<id>, /nodrv:<id>  select or clear one driver or package
  /uas, /nouas  select or clear the shared UAS choice
  /storage, /nostorage  select or clear the storage choice
                Choices apply in order; the last applicable choice wins.
                /defaults keeps explicit driver choices.
  /wdmfree and /wdmnonfree are retired; use the choices above.
  /takeover     replace another manufacturer's USB 3 controller driver
` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `%s: omitted, not carried for this system
` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `USB floppy (rdcuflp9)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `USB floppy (rdcuflpm)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `USB printer (rdcuprnm)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `PTP camera (rdcuptpm)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `USB floppy (rdcuflpn)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `CDC serial (rdcucdc)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `RNDIS networking (rdcurnds)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `USB storage (rdcumsc)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `UAS disk driver (rdcuas)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `CDC modem (rdcucdcm)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `HIDCLASS stand-in (hidclass)` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `not carried in this package` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `serial/fixture%d` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `Synthetic serial package` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `not for this system` |
| fdcode | `src/installer/rdcu_inst_eng.c section 9.7 choices` |  | `  No eligible drivers in this group.
` |
| fdcode | `src/installer/rdcu_inst_core.c section 9.7 choices` |  | `wdmfree` |
| fdcode | `src/installer/rdcu_inst_core.c section 9.7 choices` |  | `wdmnonfree` |
| fdcode | `src/installer/rdcu_inst_core.c section 9.7 choices` |  | `nonfree` |
| fdcode | `src/installer/rdcu_inst_core.c section 9.7 choices` |  | `freestage` |
| fdcode | `src/installer/rdcu_inst_core.c section 9.7 choices` |  | `nonfreestage` |
| fdcode | `src/installer/rdcu_inst_core.c section 9.7 choices` |  | `Old driver-set switches are retired; use /basic, /class, /mfr, /ext or /drv:<id>.` |
| fdcode | `src/installer/rdcu_inst_core.c section 9.7 choices` |  | `Function drivers: select Basic, Class, Manufacturer and Test drivers. Focus a box for its details.` |
| fdcode | `README.md, Function drivers` |  | `Setup offers individual drivers in the Basic, Class, Manufacturer and applicable Test groups and shows what it will do with each before installation.` |
| fdcode | `src/installer/rdcu_inst_core.c section 9.7 choices` |  | `External drivers: select eligible packages from this download. Focus a box for its details.` |
| fdcode | `src/installer/rdcu_inst_help.c section 9.7 choices` |  | `Its box and the Function drivers UAS row share one retained choice. Initially it follows the USB 3 / xHCI box.

` |
| fdcode | `src/installer/rdcu_inst_help.c section 9.7 choices` |  | `Basic, Class and Manufacturer: each box is one carried driver for this Windows. A group box selects or clears its eligible children; a mixed mark means only some are selected. Drivers for other systems are omitted.

Drivers selected by this installer on an earlier install start selected on an update. On a first install, Basic starts selected where Setup can tell that Windows or NUSB does not serve the function. Other Class and Manufacturer drivers start clear. UAS follows the Components USB 3 / xHCI choice until explicitly changed. Its row and the Components UAS box are one choice; an individual change is kept when you go Back and Next. UAS is excluded on Windows 8 to 10.

Focus a driver for its outcome and reason. A selected driver may be copied only where Windows or NUSB already serves it, service could not be read, or its required reading is missing.

Tab enters the list; arrows move between open boxes, Space changes a box, and Page Up, Page Down, Home and End scroll. Back and Next keep your choices. Nothing changes before Install.` |
| fdcode | `src/installer/rdcu_inst_help.c section 9.7 choices` |  | `Select packages from this download's EXTDRV folder. The group box selects or clears eligible packages; a mixed mark means only some are selected. Packages start clear on a first install. On an update, packages selected by this installer earlier start selected. The notice in EXTDRV names each driver's owner.

Focus a package for its INFs, destination and any reason it cannot be selected. Packages for other systems are omitted. A missing or invalid inventory permits no offers. Catalog trust is checked on 64-bit Vista and later; no certificate or boot setting is changed.

A package selects its applicable dependency chain. Windows ranks drivers; selecting a package does not promise to replace a device's current driver.

Tab, arrows, Space and the scrolling keys work as on Function drivers. Back and Next retain choices. The console and unattended paths accept /basic, /class, /mfr, /ext and their clearing forms, plus /drv:<id> and /nodrv:<id>. For an external package, use <kind>/<chip> as its id. /uas and /nouas share the Components UAS choice. Choices apply in order; the last applicable choice wins. The old /wdmfree and /wdmnonfree switches are refused.` |
| fdcode | `src/installer/INSTALL.BAT command help` |  | `Driver choices: /basic /nobasic /class /noclass /mfr /nomfr /ext /noext. /drv:<id> selects one driver or package; /nodrv:<id> clears it. /uas /nouas share the Components UAS box; /storage /nostorage select storage. Choices apply in order, last applicable wins; /defaults keeps them. /wdmfree and /wdmnonfree are retired and refused; use these choices. COMMAND.COM: use at most eight words, /console included; colon ids stay in one word. A ninth word is refused with exit 1 to prevent truncation.` |
| fdcode | `src/installer section 9.7 choices` |  | `  (none)        install or update the drivers, after the choices
` |
| fdcode | `src/installer section 9.7 choices` |  | `  /defaults     ask no choice or setting questions; keep settings
` |
| fdcode | `src/installer section 9.7 choices` |  | `choices: the list scrolls beyond the first screen` |
| fdcode | `src/installer/rdcu_inst_eng.c other_unstage` |  | `  %s belongs to another installer; %s's folder is kept.
` |
| fdcode | `src/installer/rdcu_inst_eng.c fn_keep_legacy_storage` |  | `%s: legacy storage file kept; its ownership could not be proved.
` |
| 30 | `scripts/check-external-stage.py PACKAGES audio/us122` |  | `TASCAM US-122 USB audio and MIDI interface` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/ax88172` |  | `ASIX AX88172 USB Ethernet adapter` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/ax88172a` |  | `ASIX AX88172A USB Ethernet adapter` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/ax88178` |  | `ASIX AX88178 USB Gigabit Ethernet adapter` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/ax88179` |  | `ASIX AX88179 and AX88178A USB Gigabit Ethernet adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/ax88772` |  | `ASIX AX88772 and AX88772A USB Ethernet adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/ax88772b` |  | `ASIX AX88772B and AX88772C USB Ethernet adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/dm96xx` |  | `Davicom DM96xx USB Ethernet adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/mcs7830` |  | `MosChip MCS7830, MCS7832 and MCS7730 USB Ethernet adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/rtl8150` |  | `Realtek RTL8150 USB Ethernet adapter` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/rtl8157` |  | `Realtek RTL8157 and RTL8159 USB Ethernet adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES ethernet/rtl815x` |  | `Realtek RTL8152, RTL8153, RTL8155 and RTL8156 USB Ethernet adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES hid/x360c` |  | `Xbox 360 wired controllers` |
| 30 | `scripts/check-external-stage.py PACKAGES hid/x360wc` |  | `Xbox 360 Wireless Gaming Receiver` |
| 30 | `scripts/check-external-stage.py PACKAGES serial/ch341` |  | `WCH CH340 and CH341 USB serial adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES serial/ft2232d` |  | `FTDI FT2232D dual-port USB serial adapter` |
| 30 | `scripts/check-external-stage.py PACKAGES serial/ftdi` |  | `FTDI USB serial adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES smartcard/usbccid` |  | `USB CCID smart card readers` |
| 30 | `scripts/check-external-stage.py PACKAGES wifi/ae2500` |  | `Linksys AE1200 and AE2500 USB Wi-Fi adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES wifi/ar9170` |  | `Atheros AR9170 USB Wi-Fi adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES wifi/ar9271` |  | `Atheros AR9271 USB Wi-Fi adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES wifi/rtl8187` |  | `Realtek RTL8187L USB Wi-Fi adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES wifi/rtl8187b` |  | `Realtek RTL8187B USB Wi-Fi adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES wifi/rtl8192cu` |  | `Realtek RTL8192CU family USB Wi-Fi adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES wifi/rtl8192su` |  | `Realtek RTL8192SU family USB Wi-Fi adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES wifi/rtwlanu` |  | `Realtek RTWLANU USB Wi-Fi adapters` |
| 30 | `scripts/check-external-stage.py PACKAGES wifi/rtwlanu17` |  | `Realtek RTWLANU USB Wi-Fi adapters with Windows 7 drivers` |
| fdcode | `src/installer/rdcu_inst_eng.c fnStorageWithdraw` |  | `The earlier storage driver is selected for removal because this package carries no replacement.` |
| fdcode | `src/installer/rdcu_inst_eng.c inst_eng_ext_line` |  | `selection retained` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `Function drivers` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `Basic` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `Class` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `Manufacturer` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `Windows' own driver serves this` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `NUSB's storage serves this` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `not carried` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `unsigned: not for this system` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `/basic, /nobasic: select or clear the Basic drivers; a driver Windows already serves is copied only when selected.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `/class, /noclass: select or clear the Class drivers, including UAS where supported.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `/mfr, /nomfr: select or clear the Manufacturer drivers.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `/ext, /noext: select or clear the eligible external packages.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `/drv:<id>, /nodrv:<id>: select or clear one driver; use its INF base name without .inf, or kind/chip for an external package.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `/uas, /nouas: select or clear the UAS driver and its Components box.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `%s: left out; the system already serves this function.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `%s: copied to the install folder only; the system already serves this function.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `%s: not selected; nothing copied.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `%s: could not determine whether the system serves this function; selection permits an install-folder copy only.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `%s: not for this system; nothing changed.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `%s: this driver is for testing only and has no selection switch; nothing changed.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `The external set is absent or invalid; nothing changed.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `%s: failed; its incomplete changes were undone. Continuing with the other drivers.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `%s: could not be fully removed; the retained files and staging are named in the log.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `Test-signing mode is confirmed. Windows may still refuse this unsigned package.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (proposed page, plan and help)` |  | `The old driver-set switches are not used for this package. Use /basic, /class, /mfr, /ext or /drv:<id>.` |
| 2020 | `README.md, src/installer/README.TXT and docs/using/{install,older-systems,release-notes,thunderbolt-usb4}.md` |  | `On Windows 98 SE and ME, NVMENT ships its speed layer as NVMENTVS.VXD and installs it through its own nvment9x.inf.` |
| 2020 | `docs/using/uninstall.md` |  | `NVMENT manages its own speed layer.` |
| 2020 | `docs/using/thunderbolt-usb4.md` |  | `Use the NVMENT package from rdc-nvmewin (branch rdc/changes) that includes the layer.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `Realtek USB card reader (rdcurtsm)` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `USB webcam (rdcuvdu)` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `%s: copied only: service could not be read` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `%s: copied only: no passing reading for this system` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `CD/DVD: left out, not carried in this family` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `HID: left out, not carried in this family` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `left out: not for this system` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `left out: not carried in this package` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `left out: USB drivers are not selected` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `left out: a driver already serves this` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `left out: service could not be read` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `staged for Windows to bind` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `copied, staged and bound` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `%s: left out: USB drivers are not selected` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `%s: left out: not carried in this package` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `%s: an interrupted update could not be recovered.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `%s: kept: recovery remains` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `%s: kept` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (function driver choices and plan)` |  | `%s: removed` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (recovery before planning)` |  | `Cannot continue: the safe-removal mark service could not be paused or stopped. Restart Windows and run Setup again.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (recovery before planning)` |  | `Cancelled.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (recovery before planning)` |  | `The devices could not be read again.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (recovery before planning)` |  | `Windows changed the devices while Setup waited, so the plan shown is out of date. Run Setup again to see the new plan.` |
| 30 | `docs/design/0002-installer-and-tree-adaptation.md section 9.7 (recovery before planning)` |  | `Delete that file (or restart Windows), then run Setup again.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `More than %d devices: the list is incomplete.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `%d device entries could not be read.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `%s cannot be read.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `%s\%s cannot be read.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `No answer: cancelled.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `Windows changed the devices while Setup waited, so the plan shown is out of date. Run INSTALL.BAT again to see the new plan.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `%s: outdated image: replaced, loaded at next start.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `rdcuas.sys: refused: its version could not be read and its ownership could not be verified, even with /force.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `rdcuas: kept: its image could not be replaced.` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `%s: kept: its image could not be replaced` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `retire: %s and its image kept for retry; a file could not be read` |
| 30 | `docs/design/0072-storage-and-uas-carried.md (UAS and recovery)` |  | `%s: copy, stage and bind if its image can be replaced or queued` |
| wi1130-fix | `src/installer/rdcu_inst_eng.c NT UAS stage failure (design record 0104)` |  | `%s could not be staged.` |
| 83 | `src/installer/rdcu_inst_ntw.c external choice` |  | `External driver skipped: invalid choice; continuing the install.` |
| 83 | `src/installer/rdcu_inst_ntw.c external choice` |  | `External driver skipped: selected image unavailable; continuing the install.` |
| 83 | `src/installer/rdcu_inst_ntw.c external choice` |  | `External driver skipped: invalid or unsupported hardware id; continuing the install.` |
| 83 | `src/installer/rdcu_inst_ntw.c external choice` |  | `External driver skipped: key or destination unavailable; left alone. Continuing the install.` |
| 83 | `src/installer/rdcu_inst_w95w.c external choice` |  | `External driver skipped: invalid or unavailable choice; continuing the install.` |
| 83 | `src/installer/rdcu_inst_w95w.c external choice` |  | `External driver skipped: invalid USB instance; continuing the install.` |
| 83 | `src/installer/rdcu_inst_w95w.c external choice` |  | `External driver skipped: instance absent, unreadable or already bound; left alone. Continuing the install.` |
| 83 | `src/installer/rdcu_inst_w95w.c external choice` |  | `External driver skipped: destination image unavailable; left alone. Continuing the install.` |
| 83 | `src/installer/rdcu_inst_w95w.c external choice` |  | `External driver skipped: destination INF unavailable; left alone. Continuing the install.` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Advanced` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Driver logging` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Off` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Standard` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Detailed (includes kernel addresses)` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Restart the controller or Windows to apply a new level.` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Bandwidth information is unavailable.` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Power` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Hub power information is unavailable.` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.rc` |  | `Devices and their requested current` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `The driver's logging level is unavailable.` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Could not save the logging level.` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Restart the controller or Windows to apply the new level.` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Port %s  %04X:%04X  %u%%` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Bandwidth information is incomplete.` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `No open periodic pipes.` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Periodic USB bandwidth (estimated)` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Port %u: status unavailable` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Port %u: empty` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Port %u: connection failed` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Port %u: connected, current unavailable` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `Port %u: connected, %u mA requested` |
| Windows 95 USB property pages | `src/wdm/pages/rdcupg.c` |  | `%s-powered hub, %u port(s)` |
| 0082 | `src/installer/rdcu_inst_w95w.c` |  | `The printer set is incomplete or unreadable.` |
| 0082 | `src/installer/rdcu_inst_ntw.c` |  | `The printer set is incomplete or unreadable. Nothing has been changed.` |
| 0082 | `src/installer/rdcu_inst_w95w.c` |  | `The printer monitor is unowned or unreadable: nothing is changed.` |
| 0082 | `src/installer/rdcu_inst_w95w.c` |  | `rdcuprmn.dll: put in %s\SYSTEM and register USB Printer Port (RDC)` |
| 0082 | `src/installer/rdcu_inst_w95w.c` |  | `The printer monitor could not be installed whole.` |
| 0082 | `src/installer/rdcu_inst_w95w.c` |  | `The printer monitor registration is unowned or unreadable: left.` |
| 0250 | `src/installer/rdcu_inst_eng.c prnmon_prepare_9x` |  | `(/list) USB Printer Port (RDC) would be unregistered.` |
| 0250 | `src/installer/rdcu_inst_eng.c prnmon_prepare_9x` |  | `USB Printer Port (RDC) or %s cannot be read.` |
| 0250 | `src/installer/rdcu_inst_eng.c prnmon_prepare_9x` |  | `USB Printer Port (RDC) has subkeys: it and %s are kept.` |
| 0250 | `src/installer/rdcu_inst_eng.c prnmon_prepare_9x` |  | `USB Printer Port (RDC) or %s is not this package's: left.` |
| 0250 | `src/installer/rdcu_inst_eng.c prnmon_remove_9x` |  | `USB Printer Port (RDC) and %s are kept for the next uninstall.` |
| 0250 | `src/installer/rdcu_inst_eng.c prnmon_remove_9x` |  | `USB Printer Port (RDC) could not be unregistered (error %ld).` |
| 0250 | `src/installer/rdcu_inst_eng.c prnmon_remove_9x` |  | `Unregistered USB Printer Port (RDC).` |
| 0250 | `src/installer/rdcu_inst_eng.c run_uninstall_9x_locked` |  | `the printer monitor could not be checked.` |
| 0250 | `src/installer/rdcu_inst_w95w.c inst_w95_uninstall` |  | `USB Printer Port (RDC) has subkeys: it and rdcuprmn.dll are kept.` |
| 0250 | `src/installer/rdcu_inst_w95w.c inst_w95_uninstall` |  | `USB Printer Port (RDC) or rdcuprmn.dll is not this package's: left.` |
| 0250 | `src/installer/rdcu_inst_w95w.c inst_w95_uninstall` |  | `USB Printer Port (RDC) or rdcuprmn.dll cannot be read: nothing is changed.` |
| 0250 | `src/installer/rdcu_inst_w95w.c inst_w95_uninstall` |  | `The install's record %s\%s could not be taken up: nothing further is changed.` |
| 0110 | `src/installer/rdcu_inst_core.c inst_parse_args (98-up boot and converter-only switches)` |  | `USB boot will be available in release 2. Unsupported switch:` |
| 0110 | `src/installer/rdcu_inst_eng.c inst_eng_usage; src/installer/rdcu_inst_help.c; src/installer/INSTALL.BAT` |  | `USB boot will be available in release 2.` |
| release-1-scope | `src/installer/rdcu_release.h rdcu_release_refusal` |  | `Windows 98 First Edition (4.10.1998) is planned for release 2.` |
| release-1-scope | `src/installer/rdcu_inst_eng.c` |  | `/audio and /noaudio are unavailable in release 1.` |
| 2037 | `src/installer/rdcu_inst_nusb.c nusbKept` |  | `NUSB's USB storage found and kept` |
| 0107 | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `rdcuas: selected` |
| 0107 | `src/installer/rdcu_inst_eng.c fn_uas_remove_9x_locked` |  | `rdcuas: kept: the installed image could not be verified.` |
| 0107 | `src/installer/rdcu_inst_eng.c fn_uas_remove_9x_locked` |  | `The queued replacement of %s could not be withdrawn.` |
| 0107 | `src/installer/rdcu_inst_eng.c fn_install_row` |  | `Run Setup again to finish removing rdcuas.` |
| 0107 | `src/installer/rdcu_inst_eng.c file_remove_9x, pdr_remove_path` |  | `%s is still in use: restart Windows, then run Setup again to delete it.` |
| 0107 | `src/installer/rdcu_inst_eng.c pdr_remove_row` |  | `The %s's %s could not be removed, so nothing after it was: restart Windows, then run Setup again.` |
| 0115 | `src/installer/rdcu_release.h` |  | `This system is supported from release 2` |
| 0002 | `src/installer/rdcu_inst_eng.c run_uninstall_nt` |  | `A copy of the other USB drivers, or a staged INF of them, could not be removed.` |
| 0002 | `src/installer/rdcu_inst_eng.c other_unstage` |  | `The staged %s (%s) is left: Windows did not uninstall it (error %lu); a device may be installed from it.` |
| 0107 | `src/installer/rdcu_inst_eng.c placed9x_forget` |  | `The placement record for %s could not be deleted (error %ld).` |
| 0107 | `src/installer/rdcu_inst_eng.c file_remove_9x` |  | `%s could not be verified during withdrawal. Run Setup again.` |
| 0107 | `src/installer/rdcu_inst_eng.c file_remove_9x` |  | `%s will be deleted at the next start. Restart Windows.` |
| 0107 | `src/installer/rdcu_inst_eng.c file_remove_9x` |  | `%s could not be deleted or queued for deletion. Restart Windows, then run Setup again.` |
| 0107 | `src/installer/rdcu_inst_eng.c run_uninstall_9x_locked` |  | `a driver file or placement record could not be removed.` |
| 0107 | `src/installer/rdcu_inst_eng.c fn_initial` |  | `rdcuas: the selection record could not be verified.` |
| 0107 | `src/installer/rdcu_inst_eng.c infs_9x` |  | `Retained published INF %s (SHA-256 %s).` |
| 0107 | `src/installer/rdcu_inst_eng.c fn_install_row` |  | `rdcuas: owned selection withdrawn.` |
| 0107 | `src/installer/rdcu_inst_eng.c sys_9x_conflict` |  | `WININIT.INI could not be read in full to check %s. Restart Windows first.` |
| 0107 | `src/installer/rdcu_inst_eng.c sys_9x_uas_wait` |  | `Setup queued %s for deletion. UAS is in this run's plan. Leave UAS out or restart Windows first.` |
| 0107 | `src/installer/rdcu_inst_eng.c fn_initial` |  | `rdcuas: an interrupted update is pending.` |
| 0107 | `src/installer/rdcu_inst_eng.c sys_9x_conflict` |  | `More than one WININIT.INI line names %s or its staging file. Restart Windows first.` |
| 0107 | `src/installer/rdcu_inst_eng.c sys_9x_conflict (untick and placement)` |  | `A WININIT.INI deletion is already queued for %s by another entry. Restart Windows first.` |
| 0115 | `src/installer/rdcu_inst_os.h rdcu_inst_os_refusal` |  | `Turn off compatibility mode for Setup and run it again.` |
| 11.45 | `src/installer/rdcuwiz.c othlist_choice_rows` |  | `Select all` |
| 11.45 | `src/installer/rdcu_inst_core.c inst_parse_args` |  | `/allclass belongs to an install` |
| 11.45 | `src/installer/rdcu_inst_eng.c inst_eng_usage` |  | `/allclass     select all eligible USBDRV driver offers` |
| 11.45 | `src/installer/rdcu_inst_eng.c inst_eng_usage` |  | `/allclass takes precedence for the offers it covers. Other choices apply in order; the last applicable wins.` |
| 11.45 | `src/installer/rdcu_inst_help.c Function drivers` |  | `Select all marks eligible Class and Manufacturer offers from USBDRV. Clear it to restore your individual choices.` |
| 11.45 | `src/installer/rdcu_inst_help.c Function drivers` |  | `Offered drivers start clear, except that UAS follows the Components USB 3 / xHCI choice until explicitly changed.` |
| 11.45 | `src/installer/rdcu_inst_help.c External drivers` |  | `/allclass takes precedence for the USBDRV offers it covers. Other choices apply in order; the last applicable choice wins.` |
| 11.45 | `src/installer/INSTALL.BAT` |  | `/allclass selects all eligible USBDRV driver offers.` |
| 11.45 | `src/installer/INSTALL.BAT` |  | `/allclass takes precedence for the offers it covers.` |
| 11.45 | `src/installer/README.TXT` |  | `/allclass (select all eligible offered function drivers from USBDRV)` |
| 11.45 | `docs/using/install.md` |  | `Tick it to select every eligible Class and Manufacturer offer, including UAS where available. Clear it to restore your previous choices.` |
| 11.45 | `docs/using/install-unattended.md` |  | `Pass /allclass to select the eligible Class and Manufacturer offers from USBDRV\<kind>\<family>\.` |
| 8.13 | `src/installer/rdcuwiz.c othlist_choice_rows` |  | `Test` |
| 8.13 | `src/installer/rdcu_inst_eng.c inst_eng_fn_label` |  | `USB Audio 1.0 test (rdcuuac1)` |
| 8.13 | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `copied for testing; the hardware wizard can find it` |
| 8.13 | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `copied for the hardware wizard` |
| 8.13 | `src/installer/rdcu_inst_eng.c offer_devicepath_one` |  | `DevicePath limit: point the wizard at %s.` |
| 8.13 | `src/installer/rdcu_inst_eng.c offer_devicepath_one` |  | `DevicePath limit: find %s under %s.` |
| 8.13 | `src/installer/rdcu_inst_help.c Function drivers` |  | `Basic, Class, Manufacturer and Test: each box is one carried driver for this Windows.` |
| 8.13 | `src/installer/rdcu_inst_help.c Function drivers` |  | `Select all marks eligible Class and Manufacturer offers from USBDRV.` |
| 8.13 | `src/installer/README.TXT` |  | `Function drivers and External drivers (draft wording).` |
| 11.45 | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `copied; browse to its folder in the hardware wizard` |
| 11.45 | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `copied for testing; browse to its folder in the hardware wizard` |
| 11.45 | `src/installer/rdcu_inst_eng.c inst_eng_fn_line` |  | `selected; browse to its folder if the hardware wizard asks` |
| 11.45 | `src/installer/rdcu_inst_eng.c wwdm_gate` |  | `/allclass requires Windows 98 SE through Windows 10.` |
| 11.45 | `docs/using/install-unattended.md` |  | `A new unattended or script install selects UAS where offered when the USB 3 (xHCI) drivers are selected. Use /nouas to leave it out or /uas to select it explicitly. Other offers require an individual or group switch.` |
| 0002 9.9 | `src/installer/rdcu_inst_eng.c flat_inf_copy` |  | `%s: 9x media path could not be set; copying INF as is.` |
| 0002 9.9 | `src/installer/rdcu_inst_eng.c copy_one` |  | `%s could not be prepared.` |
| 0002 9.9 | `src/installer/rdcu_inst_eng.c steps_9x` |  | `The folder to use for a manual driver search:  %s` |
| 0002 9.9 | `src/installer/README.TXT`, `docs/using/install.md` |  | `The wizard copies staged RDC files from the install folder.` |
| 11.45 | `src/installer/rdcu_inst_eng.c inst_eng_fn_label` |  | `USB Audio (rdcuaud)` |
| 11.45 | `src/installer/rdcu_inst_eng.c inst_eng_usage` |  | `/drv:rdcuaud  select USB audio when offered` |
| 11.45 | `src/installer/rdcu_inst_help.c INST_HELP_CLASS` |  | `USB Audio starts clear on a first install. Select it individually, with the Class box, or with Select all when offered. For a script, use /drv:rdcuaud or /allclass.` |
| 11.45 | `src/installer/README.TXT` |  | `USB Audio in 0.1.1.0 starts clear on a first install. Select Audio in Class or use Select all when offered. Scripts can use /drv:rdcuaud or /allclass. For Have Disk, browse to rdcuaud.inf in the matching USBDRV\audio\98-me, USBDRV\audio\nt-x86 or USBDRV\audio\nt-x64 folder. Keep rdcuaud.cat with the x64 set.` |
| 0128 | `src/installer/rdcu_inst_core.c instValues` |  | `keep a USB Bulk-Only drive's drive letter and open files when the controller starts afresh after standby or hibernation` |
| 0128 | `src/installer/rdcu_inst_core.c instValues` |  | `The drive is found again if its serial identity, capacity or first block changed or could not be verified.` |
| 0146 | `src/installer/rdcu_inst_eng.c steps_9x` |  | `If a UAS disk plugged in later opens Windows' New Hardware wizard,\nclick Next until Finish to install it, no disk needed.` |
| 0146 | `src/installer/rdcu_inst_eng.c pdr_install` |  | `The UAS INF could not be prepared for devices plugged in later` |
| 0146 | `src/installer/rdcu_inst_eng.c recover_staged_inf_9x` |  | `Staged INF recovery is incomplete: %s` |
| 0146 | `src/installer/rdcu_inst_eng.c finish_uas_inf_9x` |  | `The RDC staged UAS INF could not be committed` |
| 0146 | `src/installer/rdcu_inst_eng.c helper_job` |  | `Windows' device installer is updating the driver index` |
| 0146 | `src/installer/rdcu_inst_eng.c stage_uas_inf_9x` |  | `Kept the newer RDC staged UAS INF: %s` |
| 0146 | `src/installer/rdcu_inst_eng.c finish_uas_inf_9x` |  | `The driver index could not be rebuilt after UAS INF rollback` |
| 0146 | `src/installer/rdcu_inst_eng.c stale_usb_repair_skipped` |  | `Skipped the disconnected USB binding repair` |
| 0146 | `src/installer/rdcu_inst_eng.c stale_usb_clear` |  | `the xHCI98 upgrade handles this binding` |
| 0146 | `src/installer/rdcu_inst_eng.c stale_usb_clear` |  | `the RDC UAS INF search is not ready` |
| 0146 | `src/installer/rdcu_inst_eng.c run_uninstall_9x_locked` |  | `a staged INF journal could not be recovered.` |
| 0191 | `src/installer/rdcu_inst_eng.c enum9x_drop_stale` |  | `%s removed (stale entry)` |

## UAS Windows Map draft wording

For the per-parent UAS plan in [design record 0142](0142-uas-windows-map-mode-selection.md):

| Set | Where | Hard | Text |
|---|---|---|---|
| 0142 | Setup per-parent UAS plan (Fixed disk with an optical sibling) |  | `Windows Map requires fixed disks only. This UAS device also has an optical drive.` |
| 0142 | Setup per-parent UAS plan (Fixed disk with a removable sibling) |  | `Windows Map requires fixed disks only. This UAS device also has removable storage.` |
| 0142 | Setup per-parent UAS plan (Existing Windows Map parent with unsupported siblings) |  | `Windows Map is active. Only the fixed disks are available.` |
| 0142 | `src/installer/rdcu_inst_eng.c helper_job_section` |  | `the requested INF section was not confirmed` |
| 0142 | `src/installer/rdcu_inst_nusb.c inst_nusb_uas_plan` |  | `Windows Map is configured. It serves fixed disks only.` |
| 0142 | `src/installer/rdcu_inst_nusb.c inst_nusb_uas_plan` |  | `Windows Map requires a verified Windows mapper stack.` |
| 0142 | `src/installer/rdcu_inst_nusb.c inst_nusb_uas_plan` |  | `Setup could not verify that all UAS units are fixed disks.` |
| 0142 | `src/installer/rdcu_inst_nusb.c inst_nusb_uas_plan` |  | `Windows Map switching is unavailable in this installer.` |
| 0142 | `src/installer/rdcu_inst_eng.c uas_map_print_parent` |  | `UAS %s` |
| 0142 | `src/installer/rdcu_inst_eng.c uas_map_print_parent` |  | `Published Windows Map disk entries read: %u.` |
| 0233 | `src/installer/rdcuwiz.c wizard_result` |  | `The xHCI98 upgrade was cancelled. No changes were made.` |
| 0233 | `src/installer/rdcuwiz.c wizard_result` |  | `Setup was cancelled. No changes were made.` |
| 0233 | `src/installer/rdcuwiz.c wizard_result` |  | `Uninstall was cancelled. No changes were made.` |
| 0233 | `src/installer/rdcu_inst_eng.c row_text` |  | `Upgrade from xHCI98` |
| 0233 | `src/installer/rdcu_inst_eng.c upgradeConfirm` |  | `Next shows your choices, then the summary. Install then upgrades xHCI98 and asks you to restart Windows.` |
| 0233 | `src/installer/rdcu_inst_eng.c upgradeSummary` |  | `Install upgrades xHCI98 and asks you to restart Windows` |
| 0233 | `src/installer/rdcu_inst_eng.c upgrade_work_text` |  | `Save the changed settings` |
| 0233 | `src/installer/rdcu_inst_eng.c upgrade_work_text` |  | `Make the other changes listed below` |

## Setup x64 signing wording

The wording in [design record 0239](0239-setup-optional-connection-manager.md)
is draft. The USB signing note begins "If signature enforcement is on" and
names test-signing mode where applicable and the startup choice to disable
enforcement. The connection manager refusal names the signed package and
boot requirements. The Secure Boot notes and the post-install signing
diagnostic follow the same rules. The matching README, installation guide
and release-notes wording is also draft.


## HCD performance wording

Draft wording from [design record 0247](0247-hcd-performance-counters.md):
the Tree's HCD performance section describes the bulk piece interval from
submission to the HCD completion callback, including the device's time to
answer. It reports bounce and core staging activity and says "not in this
driver" when the snapshot predates those counters or lacks their marker.
For a disabled snapshot it says "HCD performance counters are off
(RdcUsbUasPerf absent or 0)." The matching settings and registry report
wording is draft.

Draft additions from [design record 0264](0264-bulk-urb-timing.md) are
"Bulk URB timing" in the Tree and "Bulk timing" in the registry report.
The headings use "Command candidate", "Status candidate", "Data OUT"
and "Data IN". A command candidate is streamless OUT up to 64 bytes, and
a status candidate is IN up to 288 bytes. "Core submit to callback" names
the interval across the controller boundary. "Transfer events per ISR DPC"
uses only runs with an ISR tag. The registry stamp line shows tenths of a
microsecond when calibrated and keeps the raw TSC count. It says that
CPUID serializes before RDTSC and can cause a VM exit.

## UAS request size wording

Draft wording from [design record 0249](0249-uas-request-size-in-settings.md):
the RDC USB Settings row `RdcUsbUasMaxRequestKB`, its header "Advanced:
every UAS drive", its meaning "the largest disk request, in KiB, that the
UAS driver takes from Windows in one piece; the controller, the drive and
its pipes can make it smaller", its note "any other value is read as 64. A
drive's own value, where one is set, wins over this one. Takes effect when
the drive is plugged in again or Windows restarts.", the choice text "the
default" for 64, and the matching paragraphs of the installation guide,
the settings page and the USB Tree page.

## One report wording

The maintainers approved the wording from [design record 0262](0262-diagnostics-collection.md), sections 7 and 8 (set 0262-report in `scripts/arrival-installer/drafts.json`). The Tree's report is one file. Its head reads "RDC USB Tree <version> - report" and either "Made by: File > Save Report" or "Made by: /report". Its device tree part is headed "The device tree" and starts with the count of USB and Thunderbolt/USB4 devices. Its last line is "End of the report.", or that line followed by "Incomplete:" and the parts "head", "USB host controllers", "Setup log", "device tree" and "end". The result messages of the report say "report" where those of the earlier Collect Diagnostics said "diagnostics". The quick save's `README.TXT` describes `REPORT.TXT` as "the report: the USB host controllers, Setup's log, the device tree and the snapshot's text". The approval includes the matching paragraphs of the USB Tree page, the command-line page, the troubleshooting page and the Tree's readme.

## Controller start log

rdcuehci.sys, rejected OHCI or EHCI register window (approved as drafted by the maintainers):

`%02x:%02x.%u: its registers at %08x do not answer as %s registers (%08x); not written, not started: the range may be system memory\n`

## Serial port driver

Approved wording for native 9x and hosted Windows 95 (record 0280):

"rdcusrpd.vxd from another installation is present; the serial driver was not updated"

## Legacy NT routes wording

Draft wording from [design record 0286](0286-tree-legacy-nt-routes.md): the Logging level window's line for a driver with no hosted device on NT 3.1 to 4.0, "Now: " before the existing level line ("<n> - <level> (machine-wide)", "<n> - read as 2 (machine-wide)", "<n> - <level> (no value set)", "<value> machine-wide is not a REG_DWORD", <value> RdcUsbLogVerbosity or RdcUsbCmLogVerbosity, "not read"), the USB Tree page's section "Which key each route writes on NT 3.1 to 4.0" with its table, and the matching sentences of the settings, USB 2.0 settings, Thunderbolt and USB4 and command-line pages.
