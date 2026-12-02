' XUAS.VBS - stage and verify the XL.7 UAS fixture with the shipped RDCUDEV.
Option Explicit

Dim args, shell, fs, tool, source, staged, inf
Set args = WScript.Arguments
Set shell = CreateObject("WScript.Shell")
Set fs = CreateObject("Scripting.FileSystemObject")
source = args(1)
tool = args(2)
staged = shell.ExpandEnvironmentStrings("%SystemDrive%") & "\E0\XUAS"
inf = staged & "\rdcuas.inf"

If Not fs.FileExists(tool) Then Fail "RDCUDEV.EXE is unavailable"
If args(0) = "stage" Then
    If Not fs.FileExists(source) Then Fail "UAS INF missing: " & source
    If Not fs.FolderExists(staged) Then fs.CreateFolder staged
    fs.CopyFile fs.GetParentFolderName(source) & "\*", staged & "\", True
    If Not fs.FileExists(inf) Then Fail "could not copy " & inf
    Dim pathKey, paths
    pathKey = "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\DevicePath"
    paths = ReadValue(pathKey)
    If IsEmpty(paths) Then paths = "%SystemRoot%\inf"
    If InStr(1, ";" & paths & ";", ";" & staged & ";", vbTextCompare) = 0 Then
        shell.RegWrite pathKey, paths & ";" & staged, "REG_EXPAND_SZ"
    End If
    paths = ReadValue(pathKey)
    If InStr(1, ";" & paths & ";", ";" & staged & ";", vbTextCompare) = 0 Then
        Fail "the staged UAS directory was not found in DevicePath"
    End If
    WScript.Echo "Staged " & inf & "; DevicePath = " & paths
    WScript.Quit 0
End If

Dim probe, instance, hwids, compatible, status, rc, i
probe = Quote(tool) & " show " & Quote("USB\VID_46F4&PID_0003") & " end=-4.1"
If args(0) = "state" Then
    status = ShowDevice()
    If Len(Trim(status)) = 0 Then status = "No present USB UAS devnode at 4.1"
    WScript.Echo status
    WScript.Quit 0
End If
For i = 1 To 60
    status = ShowDevice()
    instance = Field(status, "^device (USB\\[^\r\n]+-4\.1)\r?$")
    If Len(instance) > 0 Then Exit For
    WScript.Sleep 2000
Next
If Len(instance) = 0 Then Fail "no present USB UAS devnode at 4.1 after 120 s"
WScript.Echo status
hwids = ReadValue("HKLM\SYSTEM\CurrentControlSet\Enum\" & instance & "\HardwareID")
compatible = ReadValue("HKLM\SYSTEM\CurrentControlSet\Enum\" & instance & "\CompatibleIDs")
If Not IsArray(hwids) Then Fail "no HardwareID list for " & instance
WScript.Echo "Hardware IDs: " & Join(hwids, "; ")
If Not IsArray(compatible) Then Fail "no CompatibleIDs list for " & instance
WScript.Echo "Compatible IDs: " & Join(compatible, "; ")
If InStr(1, ";" & Join(compatible, ";") & ";", ";USB\Class_08&SubClass_06&Prot_62;", vbTextCompare) = 0 Then
    Fail "the 4.1 devnode has no compatible ID matched by rdcuas.inf"
End If

' Give PnP time to bind the staged INF before requesting an explicit update.
For i = 1 To 15
    If Started(status) Then Exit For
    WScript.Sleep 2000
    status = ShowDevice()
Next
If Not Started(status) Then
    Dim update
    Set update = shell.Exec(Quote(tool) & " update " & Quote(inf) & " " & Quote(hwids(LBound(hwids))))
    For i = 1 To 120
        If update.Status <> 0 Then Exit For
        WScript.Sleep 1000
    Next
    If update.Status = 0 Then
        update.Terminate
        Fail "RDCUDEV update did not complete in 120 s"
    End If
    WScript.Echo update.StdOut.ReadAll
    rc = update.ExitCode
    If rc <> 0 Then WScript.Quit rc
    For i = 1 To 45
        status = ShowDevice()
        If Started(status) Then Exit For
        WScript.Sleep 2000
    Next
End If
WScript.Echo status
If Not Started(status) Then Fail "the 4.1 devnode did not start with rdcuas"
WScript.Quit 0

Function ShowDevice()
    Dim proc
    Set proc = shell.Exec(probe)
    ShowDevice = proc.StdOut.ReadAll
End Function

Function Started(output)
    Started = Len(Field(output, "^  status = ([0-9a-f]+), problem = 0 \(started\)\r?$")) > 0 _
        And Len(Field(output, "^  service = (rdcuas)\r?$")) > 0
End Function

Function Field(output, pattern)
    Dim re, matches
    Set re = New RegExp
    re.Pattern = pattern
    re.IgnoreCase = True
    re.MultiLine = True
    Set matches = re.Execute(output)
    Field = ""
    If matches.Count > 0 Then Field = matches(0).SubMatches(0)
End Function

Function ReadValue(path)
    On Error Resume Next
    ReadValue = shell.RegRead(path)
    On Error GoTo 0
End Function

Function Quote(value)
    Quote = Chr(34) & value & Chr(34)
End Function

Sub Fail(reason)
    WScript.Echo reason
    WScript.Quit 2
End Sub
