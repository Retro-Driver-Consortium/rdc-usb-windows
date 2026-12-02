Option Explicit
Dim sh, key, name, value
Set sh = CreateObject("WScript.Shell")
key = "HKLM\System\CurrentControlSet\Services\RdcUsb\"
For Each name In Array("RdcUsbXhciResumeReinit", "RdcUsbResumeKeep", "RdcUsbResumeKeepBot", "RdcUsbSelectiveSuspend")
    On Error Resume Next
    Err.Clear
    value = sh.RegRead(key & name)
    If Err.Number = 0 Then
        If VarType(value) = vbLong Then WScript.Echo name & " REG_DWORD 0x" & Hex(value)
    End If
    On Error GoTo 0
Next
