' E0NORST.VBS [seconds] - answers Windows 2000's "System Settings Change"
' question (restart now?) with No, waiting up to the given seconds for it.
' Taken from xHCI98's scripts/vm-matrix/leg/XHNORST.VBS.
Dim sh, i, t, seen
Set sh = CreateObject("WScript.Shell")
t = 60
If WScript.Arguments.Count > 0 Then t = CInt(WScript.Arguments(0))
seen = False
For i = 1 To t
    If sh.AppActivate("System Settings Change") Then
        seen = True
        WScript.Sleep 300
        If sh.AppActivate("System Settings Change") Then sh.SendKeys "n"
        WScript.Sleep 2000
        If Not sh.AppActivate("System Settings Change") Then
            WScript.Echo "E0NORST answered No after " & i & " s"
            WScript.Quit 0
        End If
    End If
    WScript.Sleep 1000
Next
If seen Then
    WScript.Echo "E0NORST the question stayed open for " & t & " s"
    WScript.Quit 2
End If
WScript.Echo "E0NORST no restart question in " & t & " s"
WScript.Quit 1
