' Read selected device values named by live Configuration Manager nodes and
' the installer paths. A completed report ends with "complete".
Option Explicit
Dim args, shell, fs, tree, line, fields, id, kind, medium, win, nt
Dim inf, file, src, expected, actual, staged, drivers, phase, ready, needed, nativeInf
Dim instances, setupOnly, xp, windowsMe, family, reportPoll

Set args = WScript.Arguments
Set shell = CreateObject("WScript.Shell")
Set fs = CreateObject("Scripting.FileSystemObject")
medium = args(0) & ":"
kind = args(2)
phase = ""
If args.Count > 3 Then phase = args(3)
' Emit registry rows from the same scan that determines native readiness.
reportPoll = phase = "native-report"
If reportPoll Then phase = "native"
family = "NT-X86"
If args.Count > 5 Then family = args(5)
setupOnly = phase = "setupapi"
If setupOnly Then Set instances = CreateObject("Scripting.Dictionary")
xp = False
windowsMe = False
If phase = "post" And args.Count > 4 Then
    xp = args(4) = "xp"
    windowsMe = args(4) = "me"
End If
If phase = "lifecycle" Then phase = ""
ready = 0
win = shell.ExpandEnvironmentStrings("%windir%")
nt = shell.ExpandEnvironmentStrings("%OS%") = "Windows_NT"
drivers = win & "\SYSTEM32\DRIVERS\"
nativeInf = ""
If kind = "own" Then nativeInf = TextOf(medium & "\FDOWN.INF")
Set tree = fs.OpenTextFile(args(1), 1)
Do Until tree.AtEndOfStream
    line = tree.ReadLine
    fields = Split(line, " | ")
    If UBound(fields) >= 4 Then
        id = LCase(fields(3))
        If Prefix(id, "usb\vid_46f4&pid_0003\") Or _
           Prefix(id, "usb\rdcuxhci_noxport&vid_46f4&pid_0003\") Or _
           Prefix(id, "usb\vid_46f4&pid_0002\") Or _
           Prefix(id, "usb\vid_46f4&pid_0001\") Or _
           (kind = "nusb-kept" And Prefix(id, "usbstor\disk")) Or _
           Prefix(id, "rdcuuas\iosdisk\") Or Prefix(id, "rdcums\gendisk\") Or _
           Prefix(id, "pci\ven_1b36&dev_000d") Then
            If setupOnly Then
                instances(id) = True
            Else
                ReadNode id, fields(1), fields(2)
            End If
        End If
    End If
Loop
tree.Close

If setupOnly Then
    ReadSetupApi args(4)
    WScript.Quit 0
End If

If phase <> "" Then
    needed = 3
    If phase = "native" Then needed = 2
    If Not nt And phase = "post" Then needed = 31
    If kind = "nusb-kept" And phase = "native" Then needed = 20
    If Not nt And windowsMe Then needed = 11
    If phase = "prime" Then needed = 32
    If reportPoll Then WScript.Echo "complete"
    If ready = needed Then WScript.Quit 0
    WScript.Quit 1
End If

Fact "uas-image", fs.FileExists(drivers & "rdcuas.sys")
Fact "uas-local", UasCopy(win & "\RDCUSB") Or UasCopy("C:\RDCUSB")
If Not nt Then
    Fact "uas-bridge-image", fs.FileExists(win & "\SYSTEM\IOSUBSYS\rdcuasio.pdr")
    Fact "bot-image", fs.FileExists(drivers & "rdcumsc.sys")
    Fact "bot-bridge-image", fs.FileExists(win & "\SYSTEM\IOSUBSYS\rdcumsio.pdr")
    If kind = "nusb-kept" Then
        Fact "bot-inf", fs.FileExists(win & "\INF\rdcumsc.inf")
        Fact "bot-bridge-inf", fs.FileExists(win & "\INF\rdcumsio.inf")
        Fact "nusb-bot-image", fs.FileExists(drivers & "usbstor.sys")
        Fact "nusb-bot-inf", fs.FileExists(win & "\INF\usbstor.inf")
    End If
End If

If nt Then
    inf = "rdcuas.inf"
    If kind = "own" Or kind = "none" Then inf = "rdcuflpn.inf"
    src = medium & "\PKG\" & family & "\" & inf
    expected = TextOf(src)
    If Len(expected) = 0 Then WScript.Quit 2
    staged = False
    For Each file In fs.GetFolder(win & "\INF").Files
        actual = LCase(file.Name)
        If Right(actual, 4) = ".inf" And Prefix(actual, "oem") Then
            If SameInf(actual, nativeInf) Then Fact "native-inf-" & actual, True
            If SameInf(actual, expected) Then staged = True
        ElseIf actual = inf Then
            If SameInf(actual, expected) Then staged = True
        End If
    Next
    Fact "target-inf-staged", staged
    If kind = "own" Or kind = "none" Then
        actual = TextOf("C:\RDCUSB\CLASS\" & inf)
        Fact "target-inf-copy", actual = expected
    End If
End If
WScript.Echo "complete"

Function HasUasFiles(path)
    HasUasFiles = fs.FileExists(path & "\rdcuas.inf") Or fs.FileExists(path & "\rdcuas.sys")
End Function

Function UasCopy(path)
    Dim folder
    UasCopy = HasUasFiles(path)
    If UasCopy Or Not fs.FolderExists(path) Then Exit Function
    ' The installer keeps the NT payload under a content tag.
    For Each folder In fs.GetFolder(path).SubFolders
        If HasUasFiles(folder.Path) Then
            UasCopy = True
            Exit Function
        End If
    Next
End Function

Function Prefix(value, start)
    Prefix = Left(value, Len(start)) = start
End Function

Function TextOf(path)
    Dim handle
    TextOf = ""
    If Not fs.FileExists(path) Then Exit Function
    Set handle = fs.OpenTextFile(path, 1)
    If Not handle.AtEndOfStream Then TextOf = handle.ReadAll
    handle.Close
End Function

Function SameInf(name, source)
    SameInf = False
    If Len(source) = 0 Then Exit Function
    SameInf = TextOf(win & "\INF\" & name) = source
End Function

Sub ReadSetupApi(path)
    Dim handle, entry, section, instance, sections, matches, boundary, format
    Set sections = CreateObject("Scripting.Dictionary")
    Set matches = CreateObject("Scripting.Dictionary")
    For Each instance In instances.Keys
        sections(instance) = ""
    Next
    WScript.Echo "SetupAPI source: " & path
    If fs.FileExists(path) Then
        format = 0
        If fs.GetFile(path).Size >= 2 Then
            Set handle = fs.OpenTextFile(path, 1, False, 0)
            If handle.Read(2) = Chr(255) & Chr(254) Then format = -1
            handle.Close
        End If
        Set handle = fs.OpenTextFile(path, 1, False, format)
        section = ""
        Do Until handle.AtEndOfStream
            entry = handle.ReadLine
            boundary = Prefix(entry, "[")
            If Prefix(entry, ">>>") Then boundary = Prefix(Trim(Mid(entry, 4)), "[")
            If boundary Then
                SaveSections sections, matches, section
                section = ""
                matches.RemoveAll
            End If
            section = section & entry & vbCrLf
            For Each instance In instances.Keys
                If InStr(1, entry, instance, vbTextCompare) > 0 Then matches(instance) = True
            Next
        Loop
        handle.Close
        SaveSections sections, matches, section
    Else
        WScript.Echo "SetupAPI log missing"
    End If
    For Each instance In instances.Keys
        WScript.Echo "Devnode: " & instance
        WScript.Echo "Hardware IDs: " & IdList(instance, "HardwareID")
        WScript.Echo "Compatible IDs: " & IdList(instance, "CompatibleIDs")
        If sections(instance) = "" Then
            WScript.Echo "No setup section names this devnode"
        Else
            WScript.StdOut.Write sections(instance)
        End If
    Next
End Sub

Sub SaveSections(sections, matches, section)
    Dim instance
    For Each instance In matches.Keys
        sections(instance) = sections(instance) & section & vbCrLf
    Next
End Sub

Function IdList(instance, name)
    Dim ids
    IdList = "-"
    On Error Resume Next
    ids = shell.RegRead("HKLM\SYSTEM\CurrentControlSet\Enum\" & instance & "\" & name)
    If IsArray(ids) Then IdList = Join(ids, "; ")
    If VarType(ids) = vbString Then IdList = ids
End Function

Function Value(path)
    Dim v
    On Error Resume Next
    v = shell.RegRead(path)
    Select Case Err.Number
        Case 0
        Case &H80070002, &H80070003
            v = "-"
        Case Else
            v = "?"
    End Select
    Value = LCase(CStr(v))
End Function

Sub Fact(name, yes)
    If yes Then
        WScript.Echo name & "=1"
    Else
        WScript.Echo name & "=0"
    End If
End Sub

Sub ReadNode(instance, status, problem)
    Dim path, driver, service, infpath, port
    If nt Then
        path = "HKLM\SYSTEM\CurrentControlSet\Enum\" & instance & "\"
        service = Value(path & "Service")
        driver = Value(path & "Driver")
        path = "HKLM\SYSTEM\CurrentControlSet\Control\Class\" & driver & "\"
        port = "-"
    Else
        path = "HKLM\Enum\" & instance & "\"
        driver = Value(path & "Driver")
        path = "HKLM\System\CurrentControlSet\Services\Class\" & driver & "\"
        service = Value(path & "NTMPDriver")
        port = Value(path & "PortDriver")
    End If
    infpath = Value(path & "InfPath")
    If nt Then
        If driver = "-" Then
            infpath = "-"
        ElseIf infpath = "-" Then
            infpath = "?"
        End If
    End If
    If kind = "own" And Prefix(instance, "usb\vid_46f4&pid_0002\") Then
        If infpath = "fdown.inf" Or (Prefix(infpath, "oem") And Right(infpath, 4) = ".inf") Then
            If SameInf(infpath, nativeInf) Then
                infpath = "fdown.inf"
            Else
                infpath = "?"
            End If
        End If
    End If
    If phase <> "" Then
        ready = ready Or FixtureReady(instance, status, problem, service, infpath, port)
        If Not reportPoll Then Exit Sub
    End If
    If nt And Right(infpath, 4) = ".inf" Then
        If (kind = "own" Or kind = "none") And Prefix(instance, "usb\vid_46f4&pid_0002\") Then
            If SameInf(infpath, TextOf(medium & "\PKG\" & family & "\RDCUFLPN.INF")) Then
                infpath = "rdcuflpn.inf"
            ElseIf infpath = "rdcuflpn.inf" Then
                infpath = "?rdcuflpn.inf"
            End If
        ElseIf kind = "uas" And Prefix(instance, "usb\vid_46f4&pid_0003\") Then
            If SameInf(infpath, TextOf(medium & "\PKG\" & family & "\RDCUAS.INF")) Then
                infpath = "rdcuas.inf"
            ElseIf infpath = "rdcuas.inf" Then
                infpath = "?rdcuas.inf"
            End If
        End If
    End If
    WScript.Echo "node | " & instance & " | " & status & " | " & problem & _
        " | " & service & " | " & infpath & " | " & port
End Sub

Function FixtureReady(instance, status, problem, service, infpath, port)
    Dim started, running, unbound
    FixtureReady = 0
    If Not Prefix(status, "status=") Then Exit Function
    running = (CLng("&H" & Mid(status, 8)) And 8) <> 0
    started = problem = "problem=0" And running
    ' XP also reports CM_PROB_NOT_CONFIGURED when its offline wizard is dismissed.
    unbound = Not running And service = "-" And infpath = "-" And _
        (problem = "problem=28" Or (xp And problem = "problem=1"))

    If Prefix(instance, "pci\ven_1b36&dev_000d") Then
        If phase = "post" And started Then
            If service = "rdcuxhci" Or service = "rdcuxhci.sys" Then FixtureReady = 1
        End If
    ElseIf instance = "usb\vid_46f4&pid_0002\fdufi01" Then
        If kind = "none" And unbound Then
            FixtureReady = 2
        End If
        If kind = "own" And started And service = "usbstor" And infpath = "fdown.inf" Then
            FixtureReady = 2
        End If
    ElseIf instance = "usb\vid_46f4&pid_0003\fduas01" Or _
           instance = "usb\rdcuxhci_noxport&vid_46f4&pid_0003\fduas01" Then
        If (kind = "uas" Or kind = "nusb-kept") And started Then
            If service = "rdcuas" Or service = "rdcuas.sys" Then FixtureReady = 2
        ElseIf kind = "nouas" Or kind = "excluded" Then
            If unbound Then FixtureReady = 2
            If kind = "excluded" And service = "uaspstor" And infpath = "uaspstor.inf" Then
                If started Or (Not running And problem = "problem=10") Then FixtureReady = 2
            End If
        End If
    ElseIf started Then
        If phase = "prime" And instance = "usb\vid_46f4&pid_0001\fdme01" And _
           service = "usbstor.sys" Then FixtureReady = 32
        If kind = "nusb-kept" Then
            If instance = "usb\vid_46f4&pid_0001\fdbot01" And _
               service = "usbstor.sys" And infpath = "usbstor.inf" Then FixtureReady = 4
            If Prefix(instance, "usbstor\disk") And Right(instance, 10) = "\fdbot01&0" And _
               infpath = "usbntmap.inf" And port = "usbmphlp.pdr" Then FixtureReady = 16
        Else
            If Prefix(instance, "usb\vid_46f4&pid_0001\") And service = "rdcumsc.sys" Then FixtureReady = 4
            If Prefix(instance, "rdcums\gendisk") And port = "rdcumsio.pdr" Then FixtureReady = 16
        End If
        If Prefix(instance, "rdcuuas\iosdisk") And port = "rdcuasio.pdr" Then FixtureReady = 8
    End If
End Function
