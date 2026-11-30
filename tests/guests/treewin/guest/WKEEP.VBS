 ' WKEEP.VBS on|off - close Explorer windows and run the Tree focus keeper (TRUN.VBS /keep).
Dim sh, fso, f, v
Set sh = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
If WScript.Arguments(0) = "off" Then
    If fso.FileExists("C:\E0\TKEEP.ON") Then fso.DeleteFile "C:\E0\TKEEP.ON"
    WScript.Sleep 3000
Else
    ' Windows of the shell (Explorer, opened by a plugged drive) take the focus from the Tree:
    ' close them, then keep the Tree in front on every system.
    On Error Resume Next
    For Each v In CreateObject("Shell.Application").Windows
        v.Quit
    Next
    On Error GoTo 0
    If fso.FileExists("C:\E0\TKEEP.ON") Then fso.DeleteFile "C:\E0\TKEEP.ON"
    WScript.Sleep 3000
    Set f = fso.CreateTextFile("C:\E0\TKEEP.ON", True)
    f.Close
    sh.Run "wscript //nologo C:\E0\TRUN.VBS /keep", 0, False
End If
Set f = fso.CreateTextFile("C:\E0\WR.TXT", True)
f.WriteLine "E0 NOTE focus keeper " & WScript.Arguments(0)
f.Close
