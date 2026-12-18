Option Explicit
Dim fso, sh, media, prefix, family, disk, drive, start, elapsed, source, local, target, win, shell
Set fso = CreateObject("Scripting.FileSystemObject")
Set sh = CreateObject("WScript.Shell")
media = WScript.Arguments(0)
prefix = WScript.Arguments(1)
family = WScript.Arguments(3)
source = media & "\" & WScript.Arguments(2) & "\UAS64.BIN"
win = fso.GetSpecialFolder(0).Path
shell = "cmd.exe"
If family = "98-ME" Then shell = "command.com"
start = Timer
disk = ""
Do
    For Each drive In fso.Drives
        If drive.DriveType = 1 Or drive.DriveType = 2 Then
            If drive.IsReady Then
                If fso.FileExists(drive.DriveLetter & ":\UASGATE.ID") Then disk = drive.DriveLetter & ":"
            End If
        End If
    Next
    If disk <> "" Then Exit Do
    WScript.Sleep 2000
    elapsed = Timer - start
    If elapsed < 0 Then elapsed = elapsed + 86400
Loop While elapsed < 600
If disk = "" Then Fail "UAS fixture did not mount"
If Not SameFile(media & "\PKG\" & family & "\RDCUAS.SYS", win & "\SYSTEM32\DRIVERS\RDCUAS.SYS") Then
    Fail "candidate RDCUAS.SYS unconfirmed"
End If
If family = "98-ME" Then
    If Not SameFile(media & "\PKG\98-ME\RDCUASIO.PDR", win & "\SYSTEM\IOSUBSYS\RDCUASIO.PDR") Then
        Fail "candidate RDCUASIO.PDR unconfirmed"
    End If
End If
If fso.GetFile(source).Size <> 67108864 Then Fail "wrong source size"
local = win & "\UASBACK.BIN"
target = disk & "\UAS64.BIN"
On Error Resume Next
fso.CopyFile source, target, True
If Err.Number <> 0 Then Fail "copy to UAS failed"
fso.CopyFile target, local, True
If Err.Number <> 0 Then Fail "copy from UAS failed"
On Error GoTo 0
If Not SameFile(source, local) Then Fail "UAS readback differs"
fso.DeleteFile local, True
WScript.Echo prefix & " CHECK uas-copy PASS 67108864"

Sub Fail(reason)
    WScript.Echo prefix & " CHECK uas-copy FAIL " & reason
    WScript.Quit 1
End Sub

Function SameFile(first, second)
    Dim file, output
    SameFile = False
    If Not fso.FileExists(first) Or Not fso.FileExists(second) Then Exit Function
    output = win & "\UASFC.TXT"
    sh.Run shell & " /c fc /b " & first & " " & second & " >" & output, 0, True
    Set file = fso.OpenTextFile(output, 1)
    SameFile = InStr(1, file.ReadAll, "no differences", vbTextCompare) > 0
    file.Close
End Function
