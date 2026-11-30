' HSET.VBS - the values one case of the helper's reading sets, and the
' USB Tree's report, on Windows 2000 to 7 (tests/guests/hlpr/README.md):
'   HSET.VBS set <mode> <fine> <inject>   writes RdcUsbInterruptMode and
'       RdcUsbPollFineTimer in the machine-wide key Services\RdcUsb, which
'       the driver reads before the controller's own key, and
'       RdcUsbQemuHlprInject in Services\rdcuhlpr\Parameters, the one key
'       the test build's helper reads it from; "-" deletes the value
'   HSET.VBS show                          the three values as they are now
'   HSET.VBS tree <exe> <file>             the Tree's /report into the file,
'       waited for; its exit code as "code=<n>"
' Every line it writes goes to standard output, for the leg to send on COM1.
' 2000 has no reg.exe, so the values are written here.
Option Explicit
Dim sh, a, k, i, n, v
Set sh = CreateObject("WScript.Shell")
Set a = WScript.Arguments
Const RU = "HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb\"
Const RH = "HKLM\SYSTEM\CurrentControlSet\Services\rdcuhlpr\Parameters\"
If a.Count = 0 Then WScript.Quit 1
Select Case LCase(a(0))
Case "set"
    If a.Count < 4 Then WScript.Quit 1
    Put RU, "RdcUsbInterruptMode", a(1)
    Put RU, "RdcUsbPollFineTimer", a(2)
    Put RH, "RdcUsbQemuHlprInject", a(3)
    Show
Case "show"
    Show
Case "tree"
    If a.Count < 3 Then WScript.Quit 1
    n = "no-start"
    On Error Resume Next
    n = sh.Run("""" & a(1) & """ /report """ & a(2) & """", 1, True)
    On Error GoTo 0
    WScript.Echo "code=" & n
End Select

Sub Put(key, name, value)
    If value = "-" Then
        On Error Resume Next
        sh.RegDelete key & name
        On Error GoTo 0
    Else
        sh.RegWrite key & name, CLng(value), "REG_DWORD"
    End If
End Sub

Sub Show
    WScript.Echo "RdcUsbInterruptMode=" & Value(RU & "RdcUsbInterruptMode")
    WScript.Echo "RdcUsbPollFineTimer=" & Value(RU & "RdcUsbPollFineTimer")
    WScript.Echo "RdcUsbQemuHlprInject=" & Value(RH & "RdcUsbQemuHlprInject")
End Sub

Function Value(path)
    Dim r
    r = "absent"
    On Error Resume Next
    r = sh.RegRead(path)
    On Error GoTo 0
    Value = r
End Function
