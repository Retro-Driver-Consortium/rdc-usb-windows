 ' WVAL.VBS point - read the xHCI controller's driver key, using regedit's
' export so Windows 98 SE and ME need no WMI. Export remains on the guest.
Dim sh, fso, o, f, root, nt, path, t, line, section, driver, drivers, k, v, rc
Set sh = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
Set o = fso.CreateTextFile("C:\E0\WR.TXT", True)
nt = False
On Error Resume Next
t = sh.RegRead("HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\CurrentVersion")
nt = Err.Number = 0
On Error GoTo 0
root = "HKEY_LOCAL_MACHINE\Enum\PCI"
If nt Then root = "HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Enum\PCI"
path = "C:\E0\WENUM.REG"
If fso.FileExists(path) Then fso.DeleteFile path
rc = sh.Run("regedit /e " & path & " """ & root & """", 0, True)
Set drivers = CreateObject("Scripting.Dictionary")
If fso.FileExists(path) Then
    Set f = fso.OpenTextFile(path, 1)
    t = f.Read(2)
    f.Close
    k = 0
    If Asc(Left(t, 1)) = 255 Then k = -1
    Set f = fso.OpenTextFile(path, 1, False, k)
    section = ""
    Do Until f.AtEndOfStream
        line = Trim(f.ReadLine)
        If Left(line, 1) = "[" Then section = UCase(line)
        If InStr(section, "VEN_1B36&DEV_000D") > 0 And Left(line, 9) = """Driver""=" Then
            driver = Mid(line, 11, Len(line) - 11)
            driver = Replace(driver, "\\", "\")
            If Not drivers.Exists(driver) Then drivers.Add driver, True
        End If
    Loop
    f.Close
End If
For Each driver In drivers.Keys
    k = "HKLM\System\CurrentControlSet\Control\Class\" & driver & "\RdcUsbLogVerbosity"
    If Not nt Then k = "HKLM\System\CurrentControlSet\Services\Class\" & driver & "\RdcUsbLogVerbosity"
    v = "absent"
    On Error Resume Next
    v = sh.RegRead(k)
    If Err.Number <> 0 Then v = "absent"
    On Error GoTo 0
    o.WriteLine "E0 NOTE controller driver key " & driver
    o.WriteLine "E0 VALUE " & WScript.Arguments(0) & " RdcUsbLogVerbosity " & v
Next
If drivers.Count = 0 Then o.WriteLine "E0 VALUE " & WScript.Arguments(0) & " RdcUsbLogVerbosity unread"
o.Close
