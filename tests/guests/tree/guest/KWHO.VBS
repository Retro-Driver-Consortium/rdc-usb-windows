' KWHO.VBS stage [out-drive] - interactive user or completed OUT export.
Option Explicit
Dim stage, net, user, domain, fs, src, dst, size, trace
stage = WScript.Arguments(0)
Set fs = CreateObject("Scripting.FileSystemObject")
If WScript.Arguments.Count = 1 Then
    Set net = CreateObject("WScript.Network")
    ' A 9x session can have no user or no domain.
    On Error Resume Next
    user = net.UserName
    domain = net.UserDomain
    On Error GoTo 0
    If Len(user) = 0 Then user = "(unavailable)"
    If Len(domain) <> 0 Then user = domain & "\" & user
    trace = "E0 USER " & stage & " " & user
Else
    src = "C:\E0\EXP.REG"
    dst = WScript.Arguments(1) & ":\" & stage & ".REG"
    If fs.FileExists(dst) Then fs.DeleteFile dst
    If Not fs.FileExists(src) Then WScript.Quit 1
    size = fs.GetFile(src).Size
    If size = 0 Then WScript.Quit 1
    fs.CopyFile src, dst, False
    If fs.GetFile(dst).Size <> size Then WScript.Quit 1
    trace = "E0 EXPORT " & stage & " " & size
End If

Dim f
Set f = fs.CreateTextFile("C:\E0\KWHO.TXT", False)
f.WriteLine trace
f.Close
