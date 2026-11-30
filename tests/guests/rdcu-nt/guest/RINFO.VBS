' RINFO.VBS - small readings the batch files cannot make, on Windows 2000
' to 10:
'   RINFO.VBS os                  the system as it reports itself (WMI)
'   RINFO.VBS size <file>         the file's size in bytes, or -1
'   RINFO.VBS tail <file> <from>  the file from byte <from> to its end
'   RINFO.VBS ver <file>          the file's version resource, size and date
'   RINFO.VBS pnp                 WMI's device list: problem code, service,
'                                 name, instance id (as E0LIST.VBS)
Dim fso, a, f, t, svc, e
Set fso = CreateObject("Scripting.FileSystemObject")
Set a = WScript.Arguments
If a.Count = 0 Then WScript.Quit 1
Select Case LCase(a(0))
Case "os"
    Set svc = GetObject("winmgmts:{impersonationLevel=impersonate}!\\.\root\cimv2")
    For Each e In svc.ExecQuery("select * from Win32_OperatingSystem")
        WScript.Echo "Caption=" & e.Caption
        WScript.Echo "Version=" & e.Version
        WScript.Echo "BuildNumber=" & e.BuildNumber
        WScript.Echo "CSDVersion=" & e.CSDVersion
        WScript.Echo "OSLanguage=" & e.OSLanguage
    Next
    WScript.Echo "PROCESSOR_ARCHITECTURE=" & CreateObject("WScript.Shell").ExpandEnvironmentStrings("%PROCESSOR_ARCHITECTURE%")
Case "pnp"
    Set svc = GetObject("winmgmts:{impersonationLevel=impersonate}!\\.\root\cimv2")
    For Each e In svc.ExecQuery("select * from Win32_PnPEntity")
        WScript.Echo "code=" & e.ConfigManagerErrorCode & " | service=" & e.Service & " | " & e.Name & " | " & e.DeviceID
    Next
Case "size"
    If fso.FileExists(a(1)) Then
        WScript.Echo fso.GetFile(a(1)).Size
    Else
        WScript.Echo -1
    End If
Case "tail"
    If Not fso.FileExists(a(1)) Then WScript.Quit 2
    Set f = fso.OpenTextFile(a(1), 1)
    If CDbl(a(2)) > 0 Then f.Skip CLng(a(2))
    If Not f.AtEndOfStream Then WScript.Echo f.ReadAll
    f.Close
Case "ver"
    If fso.FileExists(a(1)) Then
        Set f = fso.GetFile(a(1))
        WScript.Echo a(1) & " version=" & fso.GetFileVersion(a(1)) & " size=" & f.Size & " modified=" & f.DateLastModified
    Else
        WScript.Echo a(1) & " absent"
    End If
End Select
