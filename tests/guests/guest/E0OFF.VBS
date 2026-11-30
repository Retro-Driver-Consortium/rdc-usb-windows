' E0OFF.VBS - shuts Windows 2000 down, forced, powered off where the
' machine can (Win32Shutdown 12): 2000 has no shutdown.exe.
' Taken from xHCI98's scripts/vm-matrix/leg/XHOFF.VBS.
Dim os
For Each os In GetObject("winmgmts:{impersonationLevel=impersonate,(Shutdown)}!\\.\root\cimv2").ExecQuery("select * from Win32_OperatingSystem where Primary=true")
    os.Win32Shutdown 12
Next
