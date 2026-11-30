' RRUN.VBS - starts the poller (C:\RDCU\RPOLL.CMD) with no window: a
' poller window takes the focus from the dialogs the host answers. Taken
' from tests/guests/guest/E0RUN.VBS.
CreateObject("WScript.Shell").Run "cmd.exe /c C:\RDCU\RPOLL.CMD", 0, False
