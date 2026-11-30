 ' WCLI.VBS point level|machine expected exit medium - cli readbacks.
' Expected may name an earlier point for an exact unchanged comparison.
Dim sh, fso, a, o, f, cmd, path, name, line, prefix, values, v, good, want, code, rc
Set sh = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
Set a = WScript.Arguments
Set o = fso.CreateTextFile("C:\E0\CR.TXT", True)
name = "RdcUsbLogVerbosity"
path = "C:\E0\WR.TXT"
If a(1) = "level" Then
    If fso.FileExists(path) Then fso.DeleteFile path
    rc = sh.Run("cscript //nologo " & a(4) & ":\WVAL.VBS " & a(0), 0, True)
Else
    name = "RdcUsbLogDebugView"
    path = "C:\E0\CV.TXT"
    If fso.FileExists(path) Then fso.DeleteFile path
    cmd = "command.com /c "
    If fso.FileExists(sh.ExpandEnvironmentStrings("%SystemRoot%") & "\system32\cmd.exe") Then cmd = "cmd.exe /c "
    rc = sh.Run(cmd & "cscript //nologo " & a(4) & ":\CVAL.VBS " & a(0) & " " & name & " >" & path, 0, True)
End If
prefix = "E0 VALUE " & a(0) & " " & name & " "
values = ""
good = rc = 0
If fso.FileExists(path) Then
    Set f = fso.OpenTextFile(path, 1)
    Do Until f.AtEndOfStream
        line = f.ReadLine
        o.WriteLine line
        If Left(line, Len(prefix)) = prefix Then
            v = Mid(line, Len(prefix) + 1)
            values = values & v & vbCrLf
            If v = "unread" Then good = False
        End If
    Loop
    f.Close
End If
want = a(2)
If Left(want, 4) = "cli-" Then
    want = ""
    If fso.FileExists("C:\E0\" & a(2) & ".VAL") Then
        Set f = fso.OpenTextFile("C:\E0\" & a(2) & ".VAL", 1)
        want = f.ReadAll
        f.Close
    End If
    good = good And Len(want) > 0 And values = want
Else
    For Each v In Split(values, vbCrLf)
        If v <> "" Then
            If want = "default" Then
                good = good And (v = "0" Or v = "absent")
            Else
                good = good And v = want
            End If
        End If
    Next
End If
Say a(0) & "-value", good And Len(values) > 0, name & " expected " & a(2)
Set f = fso.CreateTextFile("C:\E0\" & a(0) & ".VAL", True)
f.Write values
f.Close
code = "missing"
If fso.FileExists("C:\E0\CX.TXT") Then
    Set f = fso.OpenTextFile("C:\E0\CX.TXT", 1)
    line = Trim(f.ReadAll)
    f.Close
    prefix = "E0 EXIT " & a(0) & " "
    If Left(line, Len(prefix)) = prefix Then code = Mid(line, Len(prefix) + 1)
    fso.DeleteFile "C:\E0\CX.TXT"
End If
Say a(0) & "-exit", code = a(3), "exit " & code & "; expected " & a(3)
' The pixels settle whether a rights request appeared; the marker records
' what the host did and the resulting code without inventing that reading.
On Error Resume Next
v = sh.RegRead("HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\CurrentVersion")
If Err.Number = 0 Then
    If Left(v, 2) = "6." Then
        o.WriteLine "E0 NOTE " & a(0) & " elevated poller; host answered Tree boxes with Enter; exit " & code
        o.WriteLine "E0 NOTE " & a(0) & " read retained screens for any administrator-rights request and record its text and outcome"
    End If
End If
On Error GoTo 0
o.Close

Sub Say(n, ok, detail)
    Dim status
    status = "FAIL"
    If ok Then status = "PASS"
    o.WriteLine "E0 CHECK " & n & " " & status & " " & detail
End Sub
