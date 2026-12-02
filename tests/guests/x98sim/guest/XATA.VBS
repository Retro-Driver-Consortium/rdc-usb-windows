' XATA.VBS - the x98sim leg g2610at: Windows' failure prediction queried
' through WMI. disk.sys answers it with SMART through the port driver, which
' rdcuas.sys plans into ATA PASS-THROUGH (16) for the drive. Prints what
' Windows returned; the evidence is the drive's and the class driver's.
On Error Resume Next
Dim svc, items, it, n, cls
Set svc = GetObject("winmgmts:{impersonationLevel=impersonate}!\\.\root\wmi")
If Err.Number <> 0 Then
    WScript.Echo "wmi unavailable " & Err.Number
    WScript.Quit 2
End If
For Each cls In Array("MSStorageDriver_FailurePredictStatus", "MSStorageDriver_FailurePredictData")
    Err.Clear
    n = 0
    Set items = svc.ExecQuery("SELECT * FROM " & cls)
    For Each it In items
        n = n + 1
    Next
    WScript.Echo cls & " instances " & n & " error " & Err.Number
Next
WScript.Quit 0
