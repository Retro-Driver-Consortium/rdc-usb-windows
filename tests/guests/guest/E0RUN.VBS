' E0RUN.VBS - starts the poller (C:\E0\E0POLL.CMD) with no window, on
' Windows 2000 to 7: a poller window, even a minimised one, takes the
' focus from the dialogs the host answers and comes forward at Alt+Tab.
CreateObject("WScript.Shell").Run "cmd.exe /c C:\E0\E0POLL.CMD", 0, False
