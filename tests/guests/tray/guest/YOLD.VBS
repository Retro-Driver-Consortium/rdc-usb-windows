' YOLD.VBS - the Run value an earlier build of this project wrote under
' xHCI98's name (design record 0002, section 6.2), set before the install:
' "xHCI98 USB Tree" = "C:\RDCUSB\RDCUTR32.EXE" /tray, this install's own
' Tree in the form inst_tray_run_data writes. The install is to remove it.
' Writes that one value alone.
Dim sh
Set sh = CreateObject("WScript.Shell")
sh.RegWrite "HKLM\Software\Microsoft\Windows\CurrentVersion\Run\xHCI98 USB Tree", _
    """C:\RDCUSB\RDCUTR32.EXE"" /tray", "REG_SZ"
