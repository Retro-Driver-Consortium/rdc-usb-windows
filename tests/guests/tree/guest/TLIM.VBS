' TLIM.VBS step - a limited interactive restart from an elevated poller.
' Task Scheduler XML: InteractiveToken and LeastPrivilege, no password.
' https://learn.microsoft.com/windows/win32/taskschd/task-scheduler-schema
Option Explicit
Dim sh, fs, net, f, name, user, ctl, xml, code, i, rc
Set sh = CreateObject("WScript.Shell")
Set fs = CreateObject("Scripting.FileSystemObject")
Set net = CreateObject("WScript.Network")
name = WScript.Arguments(0)
user = net.UserDomain & "\" & net.UserName
Set f = fs.OpenTextFile("C:\E0\CTL.TXT", 1)
ctl = Trim(f.ReadLine)
f.Close
For Each i In Array("C:\E0\LIM.TXT", "C:\E0\LIMTOK.TXT", "C:\E0\X.TXT")
    If fs.FileExists(i) Then fs.DeleteFile i
Next
' A user ACE lets the medium token write the rig's results even when the
' elevated setup created the directory with only Administrators writable.
rc = sh.Run("cmd /c icacls C:\E0 /grant """ & user & ":(OI)(CI)M"" >C:\E0\LIMTASK.TXT 2>&1", 0, True)
code = "acl-failed"
If rc <> 0 Then Finish
Set f = fs.CreateTextFile("C:\E0\LIM.CMD", True)
f.WriteLine "@echo off"
f.WriteLine "whoami /groups >C:\E0\LIMTOK.TXT 2>&1"
f.WriteLine "findstr /c:""S-1-16-8192"" C:\E0\LIMTOK.TXT >NUL"
f.WriteLine "if errorlevel 1 goto badtoken"
f.WriteLine """C:\RDCUSB\RDCUTR32.EXE"" /restart ""id=" & ctl & """"
' A separate batch line expands ERRORLEVEL after the Tree has exited.
f.WriteLine "echo %ERRORLEVEL% >C:\E0\LIM.TXT"
f.WriteLine "goto :eof"
f.WriteLine ":badtoken"
f.WriteLine "echo token-not-medium >C:\E0\LIM.TXT"
f.Close
xml = "<Task version=""1.2"" xmlns=""http://schemas.microsoft.com/windows/2004/02/mit/task"">" & _
    "<Principals><Principal id=""User""><UserId>" & Esc(user) & "</UserId>" & _
    "<LogonType>InteractiveToken</LogonType><RunLevel>LeastPrivilege</RunLevel>" & _
    "</Principal></Principals><Settings><ExecutionTimeLimit>PT20M</ExecutionTimeLimit>" & _
    "</Settings><Actions Context=""User""><Exec><Command>cmd.exe</Command>" & _
    "<Arguments>/c C:\E0\LIM.CMD</Arguments></Exec></Actions></Task>"
Set f = fs.CreateTextFile("C:\E0\LIM.XML", True)
f.Write xml
f.Close
code = "create-failed"
rc = Task("/create /tn TRLIM /xml C:\E0\LIM.XML /f")
If rc <> 0 Then Finish
' The host handles this secure desktop only after answering the Tree's
' own Restart as administrator... question, whose screens it also keeps.
Serial "E0 WANT uac " & name
Serial "E0 WANT tree " & name & " confirm"
Set f = fs.CreateTextFile("C:\E0\TKEEP.ON", True)
f.Close
sh.Run "wscript //nologo C:\E0\TRUN.VBS /keep", 0, False
code = "run-failed"
rc = Task("/run /tn TRLIM")
If rc = 0 Then
    code = "timeout"
    For i = 1 To 240
        WScript.Sleep 5000
        If fs.FileExists("C:\E0\LIM.TXT") Then
            Set f = fs.OpenTextFile("C:\E0\LIM.TXT", 1)
            If Not f.AtEndOfStream Then code = Trim(f.ReadLine)
            f.Close
            Exit For
        End If
    Next
End If
If code = "timeout" Then rc = Task("/end /tn TRLIM")
rc = Task("/delete /tn TRLIM /f")
If rc <> 0 Then code = "delete-failed"
If fs.FileExists("C:\E0\TKEEP.ON") Then fs.DeleteFile "C:\E0\TKEEP.ON"
Finish

Function Esc(t)
    Esc = Replace(Replace(Replace(t, "&", "&amp;"), "<", "&lt;"), ">", "&gt;")
End Function
Function Task(args)
    Task = sh.Run("cmd /c schtasks " & args & " >>C:\E0\LIMTASK.TXT 2>&1", 0, True)
End Function
Sub Serial(t)
    Dim port
    Set port = fs.OpenTextFile("COM1", 2)
    port.WriteLine t
    port.Close
End Sub
Sub Finish
    Dim result
    Set result = fs.CreateTextFile("C:\E0\X.TXT", True)
    result.WriteLine "E0 EXIT " & name & " " & code
    result.Close
    WScript.Quit 0
End Sub
