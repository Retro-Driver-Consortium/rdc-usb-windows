' MSER.VBS - Windows 2000 to 10: the serial ports Windows lists in
' HKLM\HARDWARE\DEVICEMAP\SERIALCOMM, one a line: "VCP <port> <device>" for
' a device named \Device\VCPn (the FTDI driver's), else "OTHER <port>
' <device>". Read through WMI's StdRegProv, which can list a key's values
' (WScript.Shell cannot). The ftdi leg of tests/guests/matrix.
Option Explicit
Const HKLM = &H80000002
Dim reg, names, types, i, v, k
On Error Resume Next
Set reg = GetObject("winmgmts:{impersonationLevel=impersonate}!\\.\root\default:StdRegProv")
If Err.Number <> 0 Then
    WScript.Echo "NOWMI " & Err.Number
    WScript.Quit 2
End If
reg.EnumValues HKLM, "HARDWARE\DEVICEMAP\SERIALCOMM", names, types
If IsNull(names) Or IsEmpty(names) Then
    WScript.Echo "NONE"
    WScript.Quit 0
End If
For i = 0 To UBound(names)
    reg.GetStringValue HKLM, "HARDWARE\DEVICEMAP\SERIALCOMM", names(i), v
    k = "OTHER"
    If InStr(1, names(i), "\VCP", 1) > 0 Then k = "VCP"
    WScript.Echo k & " " & v & " " & names(i)
Next
WScript.Quit 0
