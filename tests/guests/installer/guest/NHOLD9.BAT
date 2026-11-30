@echo off
rem NHOLD9.BAT drive phase - Windows 98 SE and ME: the helper's marker
rem (design record 0002, section 9.3, item 5; tests/guests/installer/
rem README.md). A test machine only: it points Windows' SourcePath at a
rem folder holding a CAB file that holds nothing, so that Windows' own
rem files are looked for there and Windows asks for its CD while the
rem helper installs the controller, and it shortens the unattended bound
rem with the test knob RDCUTESTCAP. Each run's exit code, output and log,
rem and the marker go to COM1.
rem   phase 1  the script installer (held past the bound: exit 2, the
rem            marker left), then at once a second run (refused); the
rem            marker renamed RDCUDI.PN$ and a run against it (refused)
rem   phase 2  after a restart: a third run (the marker cleared)
rem COMMAND.COM has no subroutines: each run's lines are written out.
if not exist C:\RDC\NUL md C:\RDC
set RDCUTESTCAP=60
echo RD START nhold9 %2>COM1
if not "%2"=="1" goto second
if not exist C:\FAKECAB\NUL md C:\FAKECAB
echo x>C:\FAKECAB\EMPTY.CAB
echo REGEDIT4>C:\RDC\SRC.REG
echo.>>C:\RDC\SRC.REG
echo [HKEY_LOCAL_MACHINE\Software\Microsoft\Windows\CurrentVersion\Setup]>>C:\RDC\SRC.REG
echo "SourcePath"="C:\\FAKECAB\\">>C:\RDC\SRC.REG
regedit /s C:\RDC\SRC.REG
echo RD RUN run1>COM1
%1:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray /log C:\RDC\RUN1.LOG >C:\RDC\RUN1.TXT
set XE=0
if errorlevel 1 set XE=1
if errorlevel 2 set XE=2
if errorlevel 3 set XE=3
if errorlevel 4 set XE=4
if errorlevel 5 set XE=5
echo RD EXIT run1 %XE% >COM1
echo RD LOG-BEGIN out-run1>COM1
type C:\RDC\RUN1.TXT>COM1
echo RD LOG-END out-run1>COM1
echo RD LOG-BEGIN marker-1>COM1
type C:\WINDOWS\RDCUDI.PND>COM1
echo RD LOG-END marker-1>COM1
echo RD RUN run2>COM1
%1:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray /log C:\RDC\RUN2.LOG >C:\RDC\RUN2.TXT
set XE=0
if errorlevel 1 set XE=1
if errorlevel 2 set XE=2
if errorlevel 3 set XE=3
if errorlevel 4 set XE=4
if errorlevel 5 set XE=5
echo RD EXIT run2 %XE% >COM1
echo RD LOG-BEGIN out-run2>COM1
type C:\RDC\RUN2.TXT>COM1
echo RD LOG-END out-run2>COM1
echo RD LOG-BEGIN log-run1>COM1
type C:\RDC\RUN1.LOG>COM1
echo RD LOG-END log-run1>COM1
rem A crash between the deletion of RDCUDI.PND and the rename of
rem RDCUDI.PN$, as the marker is brought up to date, leaves RDCUDI.PN$
rem alone: made here by renaming the marker, then a run against it.
ren C:\WINDOWS\RDCUDI.PND RDCUDI.PN$
echo RD RUN run2b>COM1
%1:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray /log C:\RDC\RUN2B.LOG >C:\RDC\RUN2B.TXT
set XE=0
if errorlevel 1 set XE=1
if errorlevel 2 set XE=2
if errorlevel 3 set XE=3
if errorlevel 4 set XE=4
if errorlevel 5 set XE=5
echo RD EXIT run2b %XE% >COM1
echo RD LOG-BEGIN out-run2b>COM1
type C:\RDC\RUN2B.TXT>COM1
echo RD LOG-END out-run2b>COM1
echo RD LOG-BEGIN log-run2b>COM1
type C:\RDC\RUN2B.LOG>COM1
echo RD LOG-END log-run2b>COM1
goto done
:second
echo RD LOG-BEGIN marker-2>COM1
type C:\WINDOWS\RDCUDI.PND>COM1
type C:\WINDOWS\RDCUDI.PN$>COM1
echo RD LOG-END marker-2>COM1
echo RD RUN run3>COM1
%1:\PKG\TOOLS\RDCUINST\RDCUSCR.EXE /notray /log C:\RDC\RUN3.LOG >C:\RDC\RUN3.TXT
set XE=0
if errorlevel 1 set XE=1
if errorlevel 2 set XE=2
if errorlevel 3 set XE=3
if errorlevel 4 set XE=4
if errorlevel 5 set XE=5
echo RD EXIT run3 %XE% >COM1
echo RD LOG-BEGIN out-run3>COM1
type C:\RDC\RUN3.TXT>COM1
echo RD LOG-END out-run3>COM1
echo RD LOG-BEGIN log-run3>COM1
type C:\RDC\RUN3.LOG>COM1
echo RD LOG-END log-run3>COM1
:done
set XE=
set RDCUTESTCAP=
echo RD DONE nhold9 %2>COM1
