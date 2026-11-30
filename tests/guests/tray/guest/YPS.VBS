' YPS.VBS point file - how many processes named RDCUTR32.EXE run, from
' WMI's Win32_Process (Windows 2000 and later), written to file as
' "E0 VALUE point tree <count>", or "E0 VALUE point tree unknown" where
' WMI cannot be asked (98 SE and ME as installed here). Reads the process
' list alone.
Dim fso, f, w, ps, n
Set fso = CreateObject("Scripting.FileSystemObject")
Set f = fso.CreateTextFile(WScript.Arguments(1), True)
n = "unknown"
On Error Resume Next
Set w = GetObject("winmgmts:\\.\root\cimv2")
If Err.Number = 0 Then
    Set ps = w.ExecQuery("SELECT Name FROM Win32_Process WHERE Name = 'RDCUTR32.EXE'")
    If Err.Number = 0 Then n = ps.Count
End If
On Error GoTo 0
f.WriteLine "E0 VALUE " & WScript.Arguments(0) & " tree " & n
f.Close
