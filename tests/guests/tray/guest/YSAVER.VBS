' YSAVER.VBS - the screen saver turned off for the user logged on, from the
' next logon: the tray leg's readings of the screen come more than ten
' minutes after the logon, and XP's screen saver hid the taskbar there.
Dim sh
Set sh = CreateObject("WScript.Shell")
sh.RegWrite "HKCU\Control Panel\Desktop\ScreenSaveActive", "0", "REG_SZ"
