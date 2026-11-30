' TQS.VBS drive - the files of the last quick save's folder under
' C:\RDCUSB\Reports copied to the root of the drive, REPORT.TXT and
' README.TXT as QREPORT.TXT and QREADME.TXT; a line for each in C:\E0\QS.TXT.
Dim fso, d, f, last, o, t
Set fso = CreateObject("Scripting.FileSystemObject")
Set o = fso.CreateTextFile("C:\E0\QS.TXT", True)
last = ""
If fso.FolderExists("C:\RDCUSB\Reports") Then
    For Each d In fso.GetFolder("C:\RDCUSB\Reports").SubFolders
        If d.Name > last Then last = d.Name
    Next
End If
o.WriteLine "folder " & last
If last <> "" Then
    For Each f In fso.GetFolder("C:\RDCUSB\Reports\" & last).Files
        t = UCase(f.Name)
        If t = "REPORT.TXT" Or t = "README.TXT" Then t = "Q" & t
        fso.CopyFile f.Path, WScript.Arguments(0) & ":\" & t, True
        o.WriteLine f.Name & " " & f.Size
    Next
End If
o.Close
