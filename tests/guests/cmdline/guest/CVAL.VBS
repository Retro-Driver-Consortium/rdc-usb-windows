' CVAL.VBS point name - one named value of the machine-wide key
' HKLM\System\CurrentControlSet\Services\RdcUsb, the key RDCUSCR /set
' writes, as "E0 VALUE point name value" ("absent" when it is not there)
' on its output, for COM1. Reads that value alone (tests/guests/README.md).
Dim sh, v
Set sh = CreateObject("WScript.Shell")
On Error Resume Next
v = sh.RegRead("HKLM\System\CurrentControlSet\Services\RdcUsb\" & WScript.Arguments(1))
If Err.Number <> 0 Then v = "absent"
On Error GoTo 0
WScript.Echo "E0 VALUE " & WScript.Arguments(0) & " " & WScript.Arguments(1) & " " & v
