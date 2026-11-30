@echo off
rem NRUN9.BAT drive - Windows 98 SE and ME: the unattended run and the
rem Windows CD (design record 0002, section 9.3, item 5;
rem tests/guests/installer/README.md). Whether Windows' own usbd.sys and
rem usbui.dll are in place and what Windows' setup key says, then the
rem script installer and the window's unattended mode from the medium's
rem package, each its exit code, what it printed and its log on COM1
rem between RD LOG-BEGIN and RD LOG-END lines; RD DONE nrun9 at the end.
rem Typed into Start, Run by tests/guests/rdcu-9x's vm9x.py. COMMAND.COM
rem has no subroutines: the exit code's ladder is written twice.
if not exist C:\RDC\NUL md C:\RDC
echo RD START nrun9>COM1
if exist %windir%\SYSTEM32\DRIVERS\USBD.SYS echo RD FILE usbd.sys there>COM1
if not exist %windir%\SYSTEM32\DRIVERS\USBD.SYS echo RD FILE usbd.sys absent>COM1
if exist %windir%\SYSTEM\USBUI.DLL echo RD FILE usbui.dll there>COM1
if not exist %windir%\SYSTEM\USBUI.DLL echo RD FILE usbui.dll absent>COM1
start /w cscript //nologo %1:\NVAL9.VBS C:\RDC\SETUP.REG Software\Microsoft\Windows\CurrentVersion\Setup SourcePath
echo RD LOG-BEGIN setup-key>COM1
type C:\RDC\SETUP.REG>COM1
echo RD LOG-END setup-key>COM1
if exist C:\RDC\SCR.LOG del C:\RDC\SCR.LOG
echo RD RUN scr>COM1
%1:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray /log C:\RDC\SCR.LOG >C:\RDC\SCR.TXT
set XE=0
if errorlevel 1 set XE=1
if errorlevel 2 set XE=2
if errorlevel 3 set XE=3
if errorlevel 4 set XE=4
if errorlevel 5 set XE=5
if errorlevel 6 set XE=6+
echo RD EXIT scr %XE% >COM1
echo RD LOG-BEGIN out-scr>COM1
type C:\RDC\SCR.TXT>COM1
echo RD LOG-END out-scr>COM1
echo RD LOG-BEGIN log-scr>COM1
type C:\RDC\SCR.LOG>COM1
echo RD LOG-END log-scr>COM1
if exist C:\RDC\WIZ.LOG del C:\RDC\WIZ.LOG
echo RD RUN wiz>COM1
start /w %1:\PKG\TOOLS\RDCUINST\RDCUWIZ.EXE /unattended /notray /log C:\RDC\WIZ.LOG
set XE=0
if errorlevel 1 set XE=1
if errorlevel 2 set XE=2
if errorlevel 3 set XE=3
if errorlevel 4 set XE=4
if errorlevel 5 set XE=5
if errorlevel 6 set XE=6+
echo RD EXIT wiz %XE% >COM1
echo RD LOG-BEGIN log-wiz>COM1
type C:\RDC\WIZ.LOG>COM1
echo RD LOG-END log-wiz>COM1
set XE=
echo RD DONE nrun9>COM1
