' TRUN.VBS name argument ... - the installed USB Tree run with the arguments
' and waited for, and its exit code put in C:\E0\X.TXT as "E0 EXIT name
' code" for the leg to send on COM1. In an argument, @CTL, @STK and @ISA
' stand for the first line of C:\E0\CTL.TXT, STK.TXT and ISA.TXT (a device
' instance id, whose ampersands no batch file then has to quote), and ~ for
' an equals sign, which COMMAND.COM takes for a separator.
' On Vista and 7 a box of the Tree, started from the windowless poller,
' can open without the focus or lose it to a notice of Windows' own, and
' the host cannot tell an active title bar there from an inactive one: a
' second copy of this script, run as "TRUN.VBS /keep", brings the window
' titled "RDC USB Tree" forward every 2 s (WScript.Shell's AppActivate, as
' tests/guests/matrix/guest/MTAB.VBS) while C:\E0\TKEEP.ON exists, for at
' most 30 minutes.
Dim sh, fso, f, i, a, cmd, code, n, k, nt6, flag
Set sh = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
flag = "C:\E0\TKEEP.ON"
If WScript.Arguments(0) = "/keep" Then
    For i = 1 To 900
        If Not fso.FileExists(flag) Then Exit For
        sh.AppActivate "RDC USB Tree"
        WScript.Sleep 2000
    Next
    WScript.Quit 0
End If
nt6 = False
On Error Resume Next
nt6 = (Left(sh.RegRead("HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\CurrentVersion"), 2) = "6.")
On Error GoTo 0
cmd = """C:\RDCUSB\RDCUTR32.EXE"""
For i = 1 To WScript.Arguments.Count - 1
    a = Replace(WScript.Arguments(i), "~", "=")
    For Each n In Array("CTL", "STK", "ISA")
        If InStr(a, "@" & n) > 0 Then
            k = "(none)"
            If fso.FileExists("C:\E0\" & n & ".TXT") Then
                Set f = fso.OpenTextFile("C:\E0\" & n & ".TXT", 1)
                If Not f.AtEndOfStream Then k = Trim(f.ReadLine)
                f.Close
            End If
            a = Replace(a, "@" & n, k)
        End If
    Next
    If Trim(a) <> "" Then cmd = cmd & " """ & a & """"
Next
code = "no-start"
On Error Resume Next
If nt6 Then
    ' The Tree's boxes brought forward while it runs: a copy of this
    ' script, started first, does it until the flag file is gone.
    Set f = fso.CreateTextFile(flag, True)
    f.Close
    sh.Run "wscript //nologo """ & WScript.ScriptFullName & """ /keep", 0, False
End If
code = sh.Run(cmd, 1, True)
If nt6 Then fso.DeleteFile flag
On Error GoTo 0
Set f = fso.CreateTextFile("C:\E0\X.TXT", True)
f.WriteLine "E0 EXIT " & WScript.Arguments(0) & " " & code
f.Close
