@echo off
rem program scratch medium name switches: E0EXIT and E0SEND's real formats.
if exist %2\RUN.TXT del %2\RUN.TXT
if exist %2\RUN.LOG del %2\RUN.LOG
%1 /nopause %5 %6 %7 /log %2\RUN.LOG >%2\RUN.TXT
call %3\E0EXIT.BAT %4
call %3\E0SEND.BAT out-%4 %2\RUN.TXT
call %3\E0SEND.BAT log-%4 %2\RUN.LOG
