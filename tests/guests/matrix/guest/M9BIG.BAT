@echo off
rem M9BIG.BAT medium stick - Windows 98 SE and ME: the cut copy's copy,
rem started minimised by MLEG.BAT: the medium's BIG.BIN to the stick four
rem times, under four names, so that the copy is still running when the
rem host unplugs the stick; what COPY printed goes to C:\E0\BIG.TXT, and
rem C:\E0\BIG.ON is made when it has ended. It writes nothing to COM1,
rem which the poller's box holds.
copy %1:\E0DATA\BIG.BIN %2:\BIG1.BIN >C:\E0\BIG.TXT
copy %1:\E0DATA\BIG.BIN %2:\BIG2.BIN >>C:\E0\BIG.TXT
copy %1:\E0DATA\BIG.BIN %2:\BIG3.BIN >>C:\E0\BIG.TXT
copy %1:\E0DATA\BIG.BIN %2:\BIG4.BIN >>C:\E0\BIG.TXT
echo copies ended>C:\E0\BIG.ON
cls
