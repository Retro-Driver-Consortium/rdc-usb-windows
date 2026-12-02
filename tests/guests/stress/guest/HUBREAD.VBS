' Reads the USB registry on the hub boot.
Option Explicit
Dim fso, sh, medium, guest, family, osKey, enumKey, exportSwitch, cmd
Dim report, allEnum, usbEnum, input, output, line, key, usbKey, prefix, field
Dim rc, inUsb, sawEnum, sawUsb
If WScript.Arguments.Count = 1 Then
    If UCase(WScript.Arguments(0)) = "SELFTEST" Then WScript.Quit 0
End If
Set fso = CreateObject("Scripting.FileSystemObject")
Set sh = CreateObject("WScript.Shell")
medium = WScript.Arguments(0) & ":\"
guest = WScript.Arguments(1)
report = "C:\E0\HUBTREE.TXT"
allEnum = "C:\E0\ENUMALL.REG"
usbEnum = "C:\E0\HUBENUM.REG"

If guest = "98se" Then
    family = "98-ME"
    enumKey = "HKEY_LOCAL_MACHINE\Enum"
    exportSwitch = "/e"
    WScript.Echo "os" & vbTab & sh.RegRead("HKLM\Software\Microsoft\Windows\CurrentVersion\VersionNumber")
Else
    family = "NT-X86"
    enumKey = "HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Enum"
    exportSwitch = "/a"
    osKey = "HKLM\Software\Microsoft\Windows NT\CurrentVersion\"
    WScript.Echo "os" & vbTab & sh.RegRead(osKey & "CurrentVersion")
    WScript.Echo "service-pack" & vbTab & ReadValue(osKey & "CSDVersion")
End If
' Export the parent so a missing USB key is distinguishable from a failed export.
If fso.FileExists(allEnum) Then fso.DeleteFile allEnum
If fso.FileExists(usbEnum) Then fso.DeleteFile usbEnum
rc = sh.Run(sh.ExpandEnvironmentStrings("%windir%") & "\regedit.exe " & _
    exportSwitch & " " & allEnum & " " & enumKey, 0, True)
WScript.Echo "registry-export-exit" & vbTab & rc
If fso.FileExists(allEnum) Then
    usbKey = enumKey & "\USB"
    prefix = usbKey & "\"
    Set input = fso.OpenTextFile(allEnum, 1)
    Set output = fso.CreateTextFile(usbEnum, True)
    output.WriteLine "REGEDIT4"
    output.WriteBlankLines 1
    inUsb = False
    sawEnum = False
    sawUsb = False
    Do Until input.AtEndOfStream
        line = input.ReadLine
        If Left(line, 1) = "[" And Right(line, 1) = "]" Then
            key = Mid(line, 2, Len(line) - 2)
            If StrComp(key, enumKey, vbTextCompare) = 0 Then sawEnum = True
            inUsb = (StrComp(key, usbKey, vbTextCompare) = 0 Or _
                StrComp(Left(key, Len(prefix)), prefix, vbTextCompare) = 0)
            If inUsb Then sawUsb = True
            If inUsb And Len(key) > Len(prefix) Then
                If UBound(Split(Mid(key, Len(prefix) + 1), "\")) = 1 Then
                    WScript.Echo "devnode" & vbTab & key
                    For Each field In Array("HardwareID", "CompatibleIDs", "CompatibleID", "DeviceDesc", _
                        "LocationInformation", "Location", "Parent", "ParentIdPrefix", "Driver", "Class", "ClassGUID")
                        WScript.Echo field & vbTab & ReadValue(key & "\" & field)
                    Next
                End If
            End If
        End If
        If inUsb Then output.WriteLine line
    Loop
    input.Close
    output.Close
    If sawEnum Then
        If sawUsb Then
            WScript.Echo "registry-usb-key" & vbTab & "present"
        Else
            WScript.Echo "registry-usb-key" & vbTab & "absent"
        End If
    End If
End If
WScript.Echo "complete"

Function ReadValue(path)
    Dim value, part, rendered
    On Error Resume Next
    value = sh.RegRead(path)
    If Err.Number <> 0 Then
        ReadValue = "<absent>"
    ElseIf IsArray(value) Then
        rendered = ""
        For Each part In value
            If Len(rendered) > 0 Then rendered = rendered & " | "
            rendered = rendered & CStr(part)
        Next
        ReadValue = rendered
    Else
        ReadValue = Replace(CStr(value), Chr(0), " | ")
    End If
    On Error GoTo 0
End Function
