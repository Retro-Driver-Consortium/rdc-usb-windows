@echo off
rem TLEG9.BAT - the guest side of a Thunderbolt and USB4 reading of the
rem installer on Windows 98 SE and ME (tests/guests/installer/README.md,
rem tb_9x.py; design record 0002, section 9.4). Put on the medium as
rem E0LEG.BAT and run by tests/guests/guest/E0POLL.BAT at every Windows
rem start, %1 the medium's drive letter. One phase per start, chosen by
rem the marker files in C:\E0; each phase ends by switching the machine
rem off and the host starts it again cold. The guest only reports, on
rem COM1; tb_eval.py judges it.
rem
rem Where the medium holds TBPKG.TXT the reading is the package check
rem (phase 1 alone): RDCUSCR.EXE /list /thunderbolt from the medium's
rem package; a copy without 98-me\cm\RDCUPFW.VXD run with /yes
rem /thunderbolt, which is to stop before any change; a copy without
rem 98-me\cm\ read by /list /thunderbolt (98 SE and ME run no mark
rem service, so nothing refuses it: design record 0002, section 9.4,
rem question 1280); what is there after; END.
rem
rem Otherwise the install (T9ST.BAT reads the state):
rem   phase 1  the system before; with TBNET.TXT, /list /thunderbolt
rem            without and with /tbnet; RDCUSCR.EXE /yes /thunderbolt
rem            (and /tbnet); the state
rem   phase 2  the state after a cold start; the same install again (the
rem            update) and the state; the uninstall and the state
rem   phase 3  what the uninstall left, after a cold start; END
set XC=%1
set XP=%XC%:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE
set XS=/thunderbolt
if exist %XC%:\TBNET.TXT set XS=/thunderbolt /tbnet
if exist C:\E0\P9.ON goto again
if exist C:\E0\P3.ON goto ph3
if exist C:\E0\P2.ON goto ph2
if exist %XC%:\TBPKG.TXT goto pkg

echo x>C:\E0\P2.ON
echo E0 PHASE 1 tb-install>COM1
ver>C:\E0\VER.TXT
call %XC%:\E0SEND.BAT ver C:\E0\VER.TXT
call %XC%:\E0NAP.BAT xxxxxx
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-before C:\E0\TREE.TXT
call %XC%:\T9ST.BAT before
call %XC%:\T9RUN.BAT %XP% list-whole /list /thunderbolt
if not exist %XC%:\TBNET.TXT goto ph1a
call %XC%:\T9RUN.BAT %XP% list-e2-plain /list /thunderbolt
call %XC%:\T9RUN.BAT %XP% list-e2-tbnet /list /thunderbolt /tbnet
:ph1a
rem The base has no usbd.sys or usbui.dll (98 SE), so the unattended install needs Windows' setup files:
rem the CD (E:) given as the source, since its registered D:\WIN98 is the package medium here.
if not exist E:\WIN98\SETUP.EXE goto ph1b
if not exist C:\E0\NUL md C:\E0
echo REGEDIT4>C:\E0\SRC.REG
echo.>>C:\E0\SRC.REG
echo [HKEY_LOCAL_MACHINE\Software\Microsoft\Windows\CurrentVersion\Setup]>>C:\E0\SRC.REG
echo "SourcePath"="E:\\WIN98\\">>C:\E0\SRC.REG
regedit /s C:\E0\SRC.REG
:ph1b
call %XC%:\T9RUN.BAT %XP% install /yes /notray %XS%
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\T9ST.BAT install
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-install C:\E0\TREE.TXT
goto off

:ph2
echo x>C:\E0\P3.ON
echo E0 PHASE 2 tb-update-uninstall>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\T9ST.BAT boot
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-boot C:\E0\TREE.TXT
call %XC%:\T9RUN.BAT %XP% update /yes /notray %XS%
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\T9ST.BAT update
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-update C:\E0\TREE.TXT
call %XC%:\T9RUN.BAT %XP% uninstall /uninstall /yes
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\T9ST.BAT uninstalled
goto off

:ph3
echo x>C:\E0\P9.ON
echo E0 PHASE 3 tb-afterrestart>COM1
call %XC%:\E0NAP.BAT xxxxxx
call %XC%:\T9ST.BAT afterrestart
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-afterrestart C:\E0\TREE.TXT
echo E0 END>COM1
goto off

:pkg
echo x>C:\E0\P9.ON
echo E0 PHASE 1 tb-pkg>COM1
ver>C:\E0\VER.TXT
call %XC%:\E0SEND.BAT ver C:\E0\VER.TXT
call %XC%:\E0NAP.BAT xxxxxx
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-before C:\E0\TREE.TXT
call %XC%:\T9RUN.BAT %XP% list-whole /list /thunderbolt
if exist C:\TBV\NUL deltree /y C:\TBV>NUL
md C:\TBV
md C:\TBV\NOPFW
xcopy %XC%:\PKG C:\TBV\NOPFW /s /e /q>NUL
call %XC%:\E0EXIT.BAT copy-nopfw
if exist C:\TBV\NOPFW\98-ME\CM\RDCUPFW.VXD del C:\TBV\NOPFW\98-ME\CM\RDCUPFW.VXD
md C:\TBV\NOCM
xcopy %XC%:\PKG C:\TBV\NOCM /s /e /q>NUL
call %XC%:\E0EXIT.BAT copy-nocm
if exist C:\TBV\NOCM\98-ME\CM\NUL deltree /y C:\TBV\NOCM\98-ME\CM>NUL
call %XC%:\T9RUN.BAT C:\TBV\NOPFW\TOOLS\RDCUINST\RDCUSCR.EXE pkg-nopfw /yes /notray /thunderbolt
call %XC%:\T9RUN.BAT C:\TBV\NOCM\TOOLS\RDCUINST\RDCUSCR.EXE list-nocm /list /thunderbolt
call %XC%:\T9ST.BAT after
%XC%:\E0CM.EXE tree>C:\E0\TREE.TXT
call %XC%:\E0SEND.BAT tree-after C:\E0\TREE.TXT
echo E0 END>COM1
goto off

:again
echo E0 END already>COM1
:off
echo E0 POWEROFF>COM1
rundll32.exe shell32.dll,SHExitWindowsEx 5
