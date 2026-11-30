@echo off
rem NWAIT.CMD - started by NLEG.CMD in a window of its own: the installer's
rem window run unattended (%XWZ% /unattended), waited for with start /wait,
rem its exit code written to %XL%\W.EXIT and the marker %XL%\W.END made when
rem it has ended. XWZ and XL come from NLEG.CMD's environment. The
rem redirection comes first: "echo 3>file" would take 3 for a handle.
start "" /wait "%XWZ%" /unattended /notray /log %XL%\RUNW.LOG
>%XL%\W.EXIT echo %ERRORLEVEL%
echo x>%XL%\W.END
