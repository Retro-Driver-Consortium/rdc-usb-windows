@echo off
rem MBIG.CMD medium stick - Windows 2000 to 7: the cut copy's copy, started
rem in a window of its own by MLEG.CMD: the medium's BIG.BIN to the stick
rem four times, under four names, so that the copy is still running when
rem the host unplugs the stick; what COPY printed and each exit code go to
rem C:\E0\BIG.TXT, and C:\E0\BIG.ON is made when it has ended. It writes
rem nothing to COM1.
if exist C:\E0\BIG.TXT del C:\E0\BIG.TXT
for %%n in (1 2 3 4) do call :one %1 %2 %%n
>C:\E0\BIG.ON echo copies ended
goto :eof
:one
copy /y %1:\E0DATA\BIG.BIN %2:\BIG%3.BIN >>C:\E0\BIG.TXT 2>&1
>>C:\E0\BIG.TXT echo copy %3 exit %ERRORLEVEL%
goto :eof
