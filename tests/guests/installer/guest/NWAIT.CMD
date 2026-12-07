@echo off
rem NWAIT.CMD - started by NLEG.CMD in a window of its own: the installer's
rem window run unattended (%XWZ% /unattended) and waited for, its exit code
rem written to %XL%\W.EXIT and the marker %XL%\W.END made when it has ended.
rem XWZ and XL come from NLEG.CMD's environment. The program is run
rem directly: a batch file waits for it and takes its exit code, while on
rem Windows NT 4.0 start /wait leaves ERRORLEVEL as it was. The redirection
rem comes first: "echo 3>file" would take 3 for a handle.
"%XWZ%" /unattended /notray /log %XL%\RUNW.LOG
>%XL%\W.EXIT echo %ERRORLEVEL%
echo x>%XL%\W.END
