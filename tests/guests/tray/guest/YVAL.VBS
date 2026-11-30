' YVAL.VBS point file - the two Run values of the machine-wide key
' HKLM\Software\Microsoft\Windows\CurrentVersion\Run that the install
' writes and clears: this project's "RDC USB Tree" and the earlier name
' "xHCI98 USB Tree" (design record 0002, section 6.2). Written to file as
' "E0 VALUE point run <data>" and "E0 VALUE point old <data>" ("absent"
' when the value is not there), for the leg to send on COM1. Reads those
' two values alone.
Dim sh, fso, f, v, k
Set sh = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
k = "HKLM\Software\Microsoft\Windows\CurrentVersion\Run\"
Set f = fso.CreateTextFile(WScript.Arguments(1), True)
On Error Resume Next
v = sh.RegRead(k & "RDC USB Tree")
If Err.Number <> 0 Then v = "absent"
Err.Clear
f.WriteLine "E0 VALUE " & WScript.Arguments(0) & " run " & v
v = sh.RegRead(k & "xHCI98 USB Tree")
If Err.Number <> 0 Then v = "absent"
Err.Clear
On Error GoTo 0
f.WriteLine "E0 VALUE " & WScript.Arguments(0) & " old " & v
f.Close
