@echo off
rem IRUN9.BAT drive - Windows 98 SE and ME: RDCUINST.EXE /list from the
rem medium's package (tests/guests/installer/README.md), which reads the
rem system and prints its plan and changes nothing; what it printed and its
rem log sent to COM1 between RD LOG-BEGIN and RD LOG-END lines, then
rem RD DONE inst. Typed into Start, Run by tests/guests/detect's
rem detect_9x.py as a line of its own, which that driver does not retype.
if not exist C:\RDDET\NUL md C:\RDDET
if exist C:\RDDET\LIST.TXT del C:\RDDET\LIST.TXT
if exist C:\RDDET\INST.LOG del C:\RDDET\INST.LOG
echo RD START inst>COM1
%1:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /list /nopause /log C:\RDDET\INST.LOG >C:\RDDET\LIST.TXT
echo RD LOG-BEGIN inst-list>COM1
type C:\RDDET\LIST.TXT>COM1
echo RD LOG-END inst-list>COM1
echo RD LOG-BEGIN inst-log>COM1
type C:\RDDET\INST.LOG>COM1
echo RD LOG-END inst-log>COM1
echo RD DONE inst>COM1
