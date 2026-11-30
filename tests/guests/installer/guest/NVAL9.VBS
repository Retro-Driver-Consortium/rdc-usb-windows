' NVAL9.VBS file - Windows 98 SE and ME: named registry values read for the install run
' RegRead of named values only, written as "name"="value" lines (a value not there is left out; the
' backslashes doubled, as REGEDIT writes them). Usage: cscript //nologo
' NVAL9.VBS outfile key name [name ...]. Whole branches are never exported: the
' CurrentVersion key holds the product key, which no file of a reading may carry.
Dim sh, fso, f, i, v, ok
Set sh = CreateObject("WScript.Shell")
Set fso = CreateObject("Scripting.FileSystemObject")
Set f = fso.CreateTextFile(WScript.Arguments(0), True)
For i = 2 To WScript.Arguments.Count - 1
    ok = True
    On Error Resume Next
    v = sh.RegRead("HKLM\" & WScript.Arguments(1) & "\" & WScript.Arguments(i))
    If Err.Number <> 0 Then ok = False
    On Error GoTo 0
    If ok Then
        v = Replace(Replace(v, "\", "\\"), """", "\""")
        f.WriteLine """" & WScript.Arguments(i) & """=""" & v & """"
    End If
Next
f.Close
