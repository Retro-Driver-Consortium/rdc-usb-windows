' M9VER.VBS file - Windows 98 SE and ME: the system's version and name,
' four named values of HKLM\Software\Microsoft\Windows\CurrentVersion read
' one by one (WScript.Shell's RegRead), written to the file as name=value.
' Nothing else of that key is read: it also holds the product key, which
' no file of a reading may carry.
Dim sh, fso, f, names, n, v
Set sh = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
Set f = fso.CreateTextFile(WScript.Arguments(0), True)
names = Array("ProductName", "Version", "VersionNumber", "SubVersionNumber")
For Each n In names
    v = "(not there)"
    On Error Resume Next
    v = sh.RegRead("HKLM\Software\Microsoft\Windows\CurrentVersion\" & n)
    On Error GoTo 0
    f.WriteLine n & "=" & v
Next
f.Close
