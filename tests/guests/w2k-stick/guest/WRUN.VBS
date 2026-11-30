' WRUN.VBS - starts the poller (C:\WSTK\WPOLL.CMD) with no window, so that
' no poller window takes the focus from the dialogs the host answers.
CreateObject("WScript.Shell").Run "cmd.exe /c C:\WSTK\WPOLL.CMD", 0, False
