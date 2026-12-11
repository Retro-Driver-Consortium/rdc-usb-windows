' E0LIST.VBS - every Plug and Play device Windows lists (WMI's
' Win32_PnPEntity), one per line: its problem code as Device Manager shows
' it (ConfigManagerErrorCode, 0 = working, 22 = disabled), its service, its
' name and its instance id. "E0LIST.VBS os": the system as it reports
' itself (Win32_OperatingSystem). Windows 2000 to 7.
Dim svc, e, s
If WScript.Arguments.Count > 0 Then
    If WScript.Arguments(0) = "signing" Then
        Dim policy
        policy = CreateObject("WScript.Shell").RegRead("HKLM\SOFTWARE\Microsoft\Driver Signing\Policy")
        For Each e In policy
            s = s & Right("0" & Hex(e), 2)
        Next
        WScript.Echo "Policy REG_BINARY " & s
        WScript.Quit 0
    End If
End If
Set svc = GetObject("winmgmts:{impersonationLevel=impersonate}!\\.\root\cimv2")
If WScript.Arguments.Count > 0 Then
    For Each e In svc.ExecQuery("select * from Win32_OperatingSystem")
        WScript.Echo "Caption=" & e.Caption
        WScript.Echo "Version=" & e.Version
        WScript.Echo "BuildNumber=" & e.BuildNumber
        WScript.Echo "CSDVersion=" & e.CSDVersion
        WScript.Echo "OSLanguage=" & e.OSLanguage
        WScript.Echo "OSProductSuite=" & e.OSProductSuite
    Next
    WScript.Quit 0
End If
For Each e In svc.ExecQuery("select * from Win32_PnPEntity")
    s = "code=" & e.ConfigManagerErrorCode & " | service=" & e.Service & " | " & e.Name & " | " & e.DeviceID
    WScript.Echo s
Next
