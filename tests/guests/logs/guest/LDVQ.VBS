' LDVQ.VBS - DebugView closed as its window's Close closes it (Alt+F4 sent
' to the window whose title starts "DebugView on"), so that its log file is
' written to its end; says whether the window went.
Dim sh, i, seen
Set sh = CreateObject("WScript.Shell")
seen = False
For i = 1 To 20
    If sh.AppActivate("DebugView on") Then
        seen = True
        WScript.Sleep 500
        If sh.AppActivate("DebugView on") Then sh.SendKeys "%{F4}"
        WScript.Sleep 3000
        If Not sh.AppActivate("DebugView on") Then
            WScript.Echo "LDVQ DebugView closed after " & i & " tries"
            WScript.Quit 0
        End If
    End If
    WScript.Sleep 1000
Next
If seen Then
    WScript.Echo "LDVQ DebugView still open after 20 tries"
Else
    WScript.Echo "LDVQ no DebugView window"
End If
