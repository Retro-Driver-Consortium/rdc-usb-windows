@echo off
rem T9RUN.BAT program name [switches] - Windows 98 SE and ME (TLEG9.BAT;
rem %XC% is the medium's drive letter): the program run with /nopause,
rem the switches (up to seven) and its own log; its exit code said as
rem "E0 EXIT name code", what it printed and its log sent under out-name
rem and log-name.
rem XRC preserves the exit code for a caller that needs to branch on it.
if exist C:\E0\RUN.TXT del C:\E0\RUN.TXT
if exist C:\E0\RUN.LOG del C:\E0\RUN.LOG
echo E0 RUN %2 %3 %4 %5 %6 %7>COM1
%1 /nopause %3 %4 %5 %6 %7 %8 %9 /log C:\E0\RUN.LOG >C:\E0\RUN.TXT
call %XC%:\E0EXIT.BAT %2 save
call %XC%:\E0SEND.BAT out-%2 C:\E0\RUN.TXT
call %XC%:\E0SEND.BAT log-%2 C:\E0\RUN.LOG
