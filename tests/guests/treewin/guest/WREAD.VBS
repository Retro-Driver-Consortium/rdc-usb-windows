 ' WREAD.VBS - file and device evidence; no window inspection.
Dim sbase, fso, sh, o, a, mode, name, d, f, found, i, path, rc, t, b, cmd, ids, x, previous, current
Set fso = CreateObject("Scripting.FileSystemObject")
Set sh = CreateObject("WScript.Shell")
Set a = WScript.Arguments
Set o = fso.CreateTextFile("C:\E0\WR.TXT", True)
mode = a(0)
If mode = "present" Then
    found = Stick()
    Say a(1) & "-present", found <> "", "drive " & found
    Set f = fso.CreateTextFile("C:\E0\WPRES.TXT", True)
    f.WriteLine found
    f.Close
ElseIf mode = "gone" Then
    found = ""
    If fso.FileExists("C:\E0\WPRES.TXT") Then
        Set f = fso.OpenTextFile("C:\E0\WPRES.TXT", 1)
        If Not f.AtEndOfStream Then found = f.ReadLine
        f.Close
    End If
    For i = 0 To 12
        If Stick() = "" Then Exit For
        If i < 12 Then WScript.Sleep 5000
    Next
    Say a(1), found <> "" And Stick() = "", "no TESTDATA.BIN drive within 60 s; before " & found
ElseIf mode = "devices" Then
    For Each name In Array("kbd", "mouse")
        path = "C:\E0\W" & name & ".TXT"
        t = "USB\VID_0627&PID_0001"
        cmd = "command.com /c " & a(2) & ":\E0CM.EXE find " & t & " >" & path
        If fso.FileExists(sh.ExpandEnvironmentStrings("%SystemRoot%") & "\system32\cmd.exe") Then
            cmd = "cmd.exe /c " & a(2) & ":\E0CM.EXE find """ & t & """ >" & path
        End If
        rc = sh.Run(cmd, 0, True)
        Set ids = CreateObject("Scripting.Dictionary")
        If fso.FileExists(path) Then
            Set f = fso.OpenTextFile(path, 1)
            Do Until f.AtEndOfStream
                x = UCase(Trim(f.ReadLine))
                If Left(x, Len(t)) = t Then
                    If Not ids.Exists(x) Then ids.Add x, True
                End If
            Loop
            f.Close
        End If
        ' QEMU's keyboard and mouse share VID/PID; two distinct instances
        ' in this topology are needed, rather than inventing a mouse PID.
        For Each x In ids.Keys
            o.WriteLine "E0 NOTE " & a(1) & " " & x
        Next
        b = ids.Count = 2
        t = CStr(ids.Count) & " distinct QEMU HID USB instances"
        Say a(1) & "-" & name, rc = 0 And b, t
    Next
ElseIf mode = "files" Then
    path = a(1) & ":\"
    FileCheck "report", path & "REPORT.TXT"
    ' The window's snapshot: <base>.DEV, .TXT and .PSC share one base name (the .DEV names it).
    sbase = ""
    For Each f In fso.GetFolder(path).Files
        If UCase(fso.GetExtensionName(f.Name)) = "DEV" And f.Size > 0 Then sbase = UCase(fso.GetBaseName(f.Name))
    Next
    For Each name In Array("DEV", "TXT", "PSC")
        found = False
        For Each f In fso.GetFolder(path).Files
            If sbase <> "" And UCase(fso.GetExtensionName(f.Name)) = name And UCase(fso.GetBaseName(f.Name)) = sbase And f.Size > 0 Then found = True
        Next
        Say "snapshot-" & LCase(Left(name, 1)), found, "nonempty ." & name & " of the window's snapshot (" & sbase & ") on out disk"
    Next
    FileCheck "tables", path & "TABLES.TXT"
    found = False
    For Each f In fso.GetFolder(path).Files
        If UCase(fso.GetExtensionName(f.Name)) = "DAT" And f.Size > 0 Then found = True
    Next
    Say "firmware-dat", found, "nonempty firmware table on out disk"
    For Each f In fso.GetFolder(path).Files
        o.WriteLine "E0 FILE " & f.Name & " " & f.Size
    Next
ElseIf mode = "quick" Then
    previous = ""
    If fso.FileExists("C:\E0\WQS.TXT") Then
        Set f = fso.OpenTextFile("C:\E0\WQS.TXT", 1)
        If Not f.AtEndOfStream Then previous = f.ReadLine
        f.Close
    End If
    current = ""
    If fso.FileExists("C:\E0\QS.TXT") Then
        Set f = fso.OpenTextFile("C:\E0\QS.TXT", 1)
        If Not f.AtEndOfStream Then current = f.ReadLine
        f.Close
    End If
    Say a(1) & "-fresh", Len(current) > 7 And current <> previous, current
    Set f = fso.CreateTextFile("C:\E0\WQS.TXT", True)
    f.WriteLine current
    f.Close
    FileCheck a(1) & "-report", a(2) & ":\QREPORT.TXT"
    If fso.FileExists("C:\E0\QS.TXT") Then
        Set f = fso.OpenTextFile("C:\E0\QS.TXT", 1)
        o.Write f.ReadAll
        f.Close
    End If
    ' Ensure the later menu save must produce a fresh report.
    If fso.FileExists(a(2) & ":\QREPORT.TXT") Then
        fso.CopyFile a(2) & ":\QREPORT.TXT", a(2) & ":\" & Left(a(1), 8) & ".TXT", True
        fso.DeleteFile a(2) & ":\QREPORT.TXT"
    End If
End If
o.Close

Function Stick()
    Dim x
    Stick = ""
    For Each x In Array("D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N")
        If fso.FileExists(x & ":\TESTDATA.BIN") Then Stick = x
    Next
End Function

Sub Say(n, good, detail)
    Dim status
    status = "FAIL"
    If good Then status = "PASS"
    o.WriteLine "E0 CHECK " & n & " " & status & " " & Replace(Replace(detail, vbCr, " "), vbLf, " ")
End Sub

Sub FileCheck(n, p)
    Dim size
    size = 0
    If fso.FileExists(p) Then size = fso.GetFile(p).Size
    Say n, size > 0, p & " " & size & " bytes"
End Sub
