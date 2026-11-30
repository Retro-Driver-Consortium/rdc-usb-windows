' MTAB.VBS title keys - Windows 2000 to 7: the newest property sheet
' brought forward and the keys sent to it (SendKeys syntax). The sheet is
' found as the newest rundll32.exe process (WMI's Win32_Process, by its
' creation time) and brought forward by its process id with WScript.Shell's
' AppActivate; where WMI gives none, by the title, which AppActivate
' matches at its beginning or its end. MLEG.CMD walks a property sheet's
' tabs with it: keys the host sends reach a sheet started from the
' windowless poller only when the sheet has been brought forward, and with
' an earlier sheet still open a title alone named the wrong one. Prints
' what it found.
Dim sh, ok, wmi, p, pid, newest
Set sh = CreateObject("WScript.Shell")
pid = 0
newest = ""
On Error Resume Next
Set wmi = GetObject("winmgmts:\\.\root\cimv2")
For Each p In wmi.ExecQuery("SELECT ProcessId, CreationDate FROM Win32_Process WHERE Name = 'rundll32.exe'")
    If p.CreationDate > newest Then
        newest = p.CreationDate
        pid = p.ProcessId
    End If
Next
On Error GoTo 0
If pid <> 0 Then
    ok = sh.AppActivate(pid)
Else
    ok = sh.AppActivate(WScript.Arguments(0))
End If
WScript.Sleep 700
If ok And Len(WScript.Arguments(1)) > 0 Then sh.SendKeys WScript.Arguments(1)
WScript.Echo "MTAB pid " & pid & " " & ok
