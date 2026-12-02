' Runs inside the disposable guest. Each snapshot is a tab-separated receipt.
Option Explicit
Dim fso, sh, medium, mode, cfg, guest, exe, switches, win, install, family, infNames, files
Dim key, arch, version, build, devicePath, slots, oem, matches, installCopies, winCopies
Dim row, parts, targets, idx, rel, src, dest, item, leaf, candidate, folder, path
Dim sourceMatches, expectFiles, infFolder
Set fso = CreateObject("Scripting.FileSystemObject")
Set sh = CreateObject("WScript.Shell")
mode = WScript.Arguments(0)
medium = WScript.Arguments(1) & ":\"
Set cfg = fso.OpenTextFile(medium & "USB.CFG")
guest = cfg.ReadLine
family = cfg.ReadLine
exe = cfg.ReadLine
switches = cfg.ReadLine
cfg.Close
win = fso.GetSpecialFolder(0).Path
install = "C:\USBTEST"

If mode = "install" Then
    path = medium & "PKG\TOOLS\RDCUINST\" & exe
    WScript.Quit sh.Run("""" & path & """ " & switches, 0, True)
End If

Set infNames = CreateObject("Scripting.Dictionary")
infNames.CompareMode = 1
Set files = fso.OpenTextFile(medium & "OFFERS.TXT")
Do Until files.AtEndOfStream
    row = Split(files.ReadLine, vbTab)
    infNames.Add row(0), Array(row(1), row(2))
Loop
files.Close

If mode = "setupapi" Then
    If guest = "xp" Then
        path = win & "\setupapi.log"
    Else
        path = win & "\inf\setupapi.dev.log"
    End If
    DumpSetupApi path
    WScript.Quit 0
End If

key = "HKLM\Software\Microsoft\Windows\CurrentVersion\"
If guest = "98se" Then
    arch = "x86"
    version = sh.RegRead(key & "VersionNumber")
    build = ""
Else
    key = "HKLM\Software\Microsoft\Windows NT\CurrentVersion\"
    arch = sh.ExpandEnvironmentStrings("%PROCESSOR_ARCHITEW6432%")
    If Left(arch, 1) = "%" Then arch = sh.ExpandEnvironmentStrings("%PROCESSOR_ARCHITECTURE%")
    version = sh.RegRead(key & "CurrentVersion")
    build = sh.RegRead(key & "CurrentBuildNumber")
End If
Emit "os", Array(guest, arch, version, build)
key = "HKLM\Software\Microsoft\Windows\CurrentVersion\"
devicePath = RegOptional(key & "DevicePath")
Emit "devicepath", Array(devicePath)
slots = Split(sh.ExpandEnvironmentStrings(devicePath), ";")
Emit "installdir", Array(RegOptional("HKLM\Software\RdcUsb\InstallDir"))
Emit "fresh-target", Array(Not fso.FolderExists(install))

Set installCopies = CreateObject("Scripting.Dictionary")
installCopies.CompareMode = 1
If fso.FolderExists(install) Then ScanCopies fso.GetFolder(install), installCopies
Set oem = New RegExp
oem.Pattern = "^oem[0-9]+\.inf$"
oem.IgnoreCase = True
Set winCopies = CreateObject("Scripting.Dictionary")
winCopies.CompareMode = 1
Set infFolder = fso.GetFolder(win & "\inf")
For Each item In infFolder.Files
    winCopies.Add item.Name, item.Path
Next

For Each item In infNames.Keys
    row = infNames(item)
    parts = Split(row(0), "|")
    targets = Split(row(1), "|")
    rel = parts(0)
    leaf = fso.GetFileName(rel)
    src = medium & "PKG\" & rel
    dest = install & "\" & targets(0)
    folder = fso.GetParentFolderName(dest)
    matches = ""
    sourceMatches = ""
    expectFiles = True
    For idx = 0 To UBound(parts)
        If Not SameFile(medium & "PKG\" & parts(idx), install & "\" & targets(idx)) Then expectFiles = False
    Next
    If guest <> "98se" And fso.FileExists(src) Then
        For Each candidate In winCopies.Keys
            If oem.Test(candidate) Then
                If SameFile(src, winCopies(candidate)) Then
                    matches = matches & candidate & ";"
                ElseIf SameInf(src, winCopies(candidate)) Then
                    matches = matches & candidate & ";"
                End If
            End If
        Next
    End If
    For idx = 0 To UBound(parts)
        candidate = fso.GetFileName(parts(idx))
        ' The Basic storage row may install its own rdcumsc.sys.
        ' The test readme is generic. Count it only in the test target.
        If (item = "rdcurtsm" And candidate = "rdcumsc.sys") Or candidate = "README.TXT" Then
            path = install & "\" & targets(idx)
            If fso.FileExists(path) Then sourceMatches = sourceMatches & path & ";"
        ElseIf installCopies.Exists(candidate) Then
            sourceMatches = sourceMatches & installCopies(candidate) & ";"
        End If
    Next
    Emit "offer", Array(item, expectFiles, InDevicePath(folder), _
        sourceMatches, winCopies.Exists(leaf), matches, src, dest)
Next
If guest <> "98se" Then
    For Each candidate In winCopies.Keys
        If oem.Test(candidate) Then Emit "oem", Array(candidate)
    Next
End If
Emit "complete", Array(mode)

Sub Emit(tag, fields)
    WScript.Echo tag & vbTab & Join(fields, vbTab)
End Sub

Function RegOptional(name)
    On Error Resume Next
    RegOptional = sh.RegRead(name)
    If Err.Number <> 0 Then RegOptional = ""
    On Error GoTo 0
End Function

Sub ScanCopies(dir, copies)
    Dim file, subdir
    For Each file In dir.Files
        If copies.Exists(file.Name) Then
            copies(file.Name) = copies(file.Name) & ";" & file.Path
        Else
            copies.Add file.Name, file.Path
        End If
    Next
    For Each subdir In dir.SubFolders
        ScanCopies subdir, copies
    Next
End Sub

Function InDevicePath(expected)
    Dim entry
    InDevicePath = False
    For Each entry In slots
        entry = Replace(Trim(entry), """", "")
        If Right(entry, 1) = "\" Then entry = Left(entry, Len(entry) - 1)
        If StrComp(entry, expected, vbTextCompare) = 0 Then InDevicePath = True
    Next
End Function

Function SameFile(a, b)
    Dim cmd, rc
    SameFile = False
    If Not fso.FileExists(a) Or Not fso.FileExists(b) Then Exit Function
    If fso.GetFile(a).Size <> fso.GetFile(b).Size Then Exit Function
    cmd = sh.ExpandEnvironmentStrings("%COMSPEC%") & " /c fc /b " & a & " " & b & " >nul"
    rc = sh.Run(cmd, 0, True)
    SameFile = (rc = 0)
End Function

Function ReadInf(file)
    Dim stream, format
    format = 0
    Set stream = fso.OpenTextFile(file, 1, False, 0)
    If Not stream.AtEndOfStream Then
        If Asc(stream.Read(1)) = 255 Then format = -1
    End If
    stream.Close
    Set stream = fso.OpenTextFile(file, 1, False, format)
    ReadInf = Replace(Replace(stream.ReadAll, vbCr, ""), ChrW(-257), "")
    stream.Close
End Function

Function SameInf(a, b)
    SameInf = (StrComp(ReadInf(a), ReadInf(b), vbBinaryCompare) = 0)
End Function

Sub DumpSetupApi(file)
    Dim stream, line, text, names, id, lineNo, more, hit, format
    If Not fso.FileExists(file) Then
        Emit "missing", Array(file)
        Emit "lines", Array(0)
        Exit Sub
    End If
    format = 0
    Set stream = fso.OpenTextFile(file, 1, False, 0)
    If Not stream.AtEndOfStream Then
        If Asc(stream.Read(1)) = 255 Then format = -1
    End If
    stream.Close
    Set stream = fso.OpenTextFile(file, 1, False, format)
    names = infNames.Keys
    lineNo = 0
    more = 0
    Do Until stream.AtEndOfStream
        line = stream.ReadLine
        lineNo = lineNo + 1
        text = LCase(line)
        hit = False
        For Each id In names
            If InStr(text, id & ".inf") > 0 Then hit = True
        Next
        If hit Then more = 18
        If more > 0 Then
            Emit CStr(lineNo), Array(line)
            more = more - 1
        End If
    Loop
    stream.Close
    Emit "lines", Array(lineNo)
End Sub
