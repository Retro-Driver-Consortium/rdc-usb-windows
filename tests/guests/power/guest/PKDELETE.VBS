Option Explicit
Dim sh, key, driver, name, driverPath
Set sh = CreateObject("WScript.Shell")
key = "HKLM\SYSTEM\CurrentControlSet\"
name = "RdcUsbResumeKeepBot"

' The machine-wide override wins, then the controller's driver key.
driverPath = key & "Enum\" & WScript.Arguments(0) & "\Driver"
On Error Resume Next
driver = sh.RegRead(driverPath)
If Err.Number <> 0 Then
    WScript.Echo "Could not read " & driverPath & ": " & Err.Description
    WScript.Quit 1
End If
On Error GoTo 0
DeleteValue key & "Services\RdcUsb\" & name
DeleteValue key & "Control\Class\" & driver & "\" & name

Sub DeleteValue(path)
    Dim value
    On Error Resume Next
    Err.Clear
    value = sh.RegRead(path)
    Select Case Err.Number
        Case 0
            sh.RegDelete path
            If Err.Number <> 0 Then
                WScript.Echo "Could not delete " & path & ": " & Err.Description
                WScript.Quit 1
            End If
        Case &H80070002, &H80070003
            ' The value or its key is already absent.
        Case Else
            WScript.Echo "Could not read " & path & ": " & Err.Description
            WScript.Quit 1
    End Select
    WScript.Echo "Absent: " & path
End Sub
