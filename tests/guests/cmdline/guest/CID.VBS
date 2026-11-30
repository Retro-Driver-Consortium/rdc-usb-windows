' CID.VBS list idfile keep - the stick's instance id as RDCUTR32 /devices
' listed it: the first "id=" line of the list file naming QEMU's
' usb-storage (VID_46F4&PID_0001), written without "id=" as the first line
' of idfile, which TRUN.VBS puts in place of @STK, and of keep, copied to
' the out disk. Says on its output, for COM1, which id it took.
Dim fso, f, l, id, i
Set fso = CreateObject("Scripting.FileSystemObject")
id = ""
If fso.FileExists(WScript.Arguments(0)) Then
    Set f = fso.OpenTextFile(WScript.Arguments(0), 1)
    Do Until f.AtEndOfStream
        l = Trim(f.ReadLine)
        If id = "" And Left(l, 3) = "id=" And InStr(1, l, "VID_46F4&PID_0001", 1) > 0 Then id = Mid(l, 4)
    Loop
    f.Close
End If
For i = 1 To 2
    Set f = fso.CreateTextFile(WScript.Arguments(i), True)
    If id <> "" Then f.WriteLine id
    f.Close
Next
If id = "" Then
    WScript.Echo "E0 NOTE devices-id none"
Else
    WScript.Echo "E0 NOTE devices-id " & id
End If
