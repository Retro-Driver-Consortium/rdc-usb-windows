Dim fso, result, typed
Set fso = CreateObject("Scripting.FileSystemObject")
' E0CM recognizes this title with or without the prefix added by WScript.
typed = InputBox("Type the fixture key, then press Enter.", "Composite keyboard")
Set result = fso.CreateTextFile(WScript.Arguments(0), True)
If typed = "a" Then
    result.WriteLine "E0 CHECK composite-hid PASS"
Else
    result.WriteLine "E0 CHECK composite-hid FAIL"
End If
result.Close
