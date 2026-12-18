' SDRUN.VBS - the single-CPU stress suite, guest side.
' Run as: cscript //nologo SDRUN.VBS <medium drive letter>
' Reads SDCFG.TXT on the medium: line 1 leg (xhci|ehci), line 2 steps (1,2,...), line 3 hot-plug cycles,
' line 4 guest, line 5 (optional) binding: candidate, or inbox for Windows' own controller driver.
' Optional removal mode (safe-remove-uas or sample-dirty-uas), then load duration in seconds.
' E0HELP relays the append-only C:\E0\SDM.TXT journal. The host answers "ASK" lines (plug, unplug, keys) through QEMU and judges the result.
Option Explicit
Dim fso, sh, medium, leg, stepList, cycles, tree, e0data, guest, shellExe, family, binding, inboxId
Dim FIRST_LIMIT, NEXT_LIMIT, xpStaleLetter, cleanUasLoad, sampleDirtyUas
Dim selfTesting, testClock, loadSeconds, captureUas, surpriseUas, captureDriverLog, stallDevice

Set fso = CreateObject("Scripting.FileSystemObject")
Set sh = CreateObject("WScript.Shell")

Function Clock()
    If selfTesting Then
        Clock = testClock - 86400 * Int(testClock / 86400)
    Else
        Clock = Timer
    End If
End Function

Sub Nap(ms)
    If selfTesting Then
        testClock = testClock + ms / 1000
        Exit Sub
    End If
    On Error Resume Next
    WScript.Sleep ms
    If Err.Number <> 0 Then
        Err.Clear
        If sh.Run(medium & "E0HASH.EXE sleep " & CStr(ms), 0, True) <> 0 Or Err.Number <> 0 Then
            WScript.Quit 2
        End If
    End If
    On Error GoTo 0
End Sub

Function Elapsed(t0)
    Elapsed = Clock() - t0
    If Elapsed < 0 Then Elapsed = Elapsed + 86400
End Function

Sub Journal(text)
    Dim f, tries
    tries = 0
    On Error Resume Next
    Do
        Err.Clear
        Set f = fso.OpenTextFile("C:\E0\SDM.TXT", 8, True)
        If Err.Number = 0 Then
            f.WriteLine text
            If Err.Number <> 0 Then
                f.Close
                WScript.Quit 2
            End If
            f.Close
            If Err.Number <> 0 Then WScript.Quit 2
            Exit Sub
        End If
        tries = tries + 1
        Nap 25
    Loop While tries < 200
    WScript.Quit 2
End Sub

Sub Say(text)
    Journal "E0 SD " & text
    WScript.Echo text
End Sub

Sub ReadBootReceipts
    Dim script, path, output
    script = medium & "SDBOOT.CMD"
    If Not fso.FileExists(script) Then Exit Sub
    path = "C:\E0\SDBOOT.OUT"
    sh.Run shellExe & " /c " & script & " >" & path & " 2>&1", 0, True
    If fso.FileExists(path) Then
        Set output = fso.OpenTextFile(path, 1, False)
        Do Until output.AtEndOfStream
            Journal output.ReadLine
        Loop
        output.Close
    End If
End Sub

Sub ReadHubs
    Dim path, output
    path = "C:\E0\HUBS.TXT"
    DelQuiet path
    sh.Run shellExe & " /c cscript //nologo " & medium & "HUBREAD.VBS " & _
           Left(medium, 1) & " " & guest & " >" & path, 0, True
    If fso.FileExists(path) Then
        Journal "E0 LOG-BEGIN hubs"
        Set output = fso.OpenTextFile(path, 1, False)
        Do Until output.AtEndOfStream
            Journal output.ReadLine
        Loop
        output.Close
        Journal ""
        Journal "E0 LOG-END hubs"
    Else
        Journal "E0 LOG-MISSING hubs " & path
    End If
End Sub

Function StepOn(n)
    StepOn = (InStr(1, "," & stepList & ",", "," & n & ",", 1) > 0)
End Function

Function FindDrive(idfile)
    Dim i, d
    FindDrive = ""
    For i = 68 To 90
        d = Chr(i)
        If fso.FileExists(d & ":\" & idfile) Then
            FindDrive = d
            Exit Function
        End If
    Next
End Function

Function ReadyLetter(row, dev)
    Dim letter, prefix
    ReadyLetter = ""
    prefix = "READY " & dev & " pnp="
    If Left(row, Len(prefix)) <> prefix Then Exit Function
    If Len(row) < Len(prefix) + 8 Then Exit Function
    If Mid(row, Len(row) - 7, 7) <> " drive=" Then Exit Function
    letter = Right(row, 1)
    If letter >= "D" And letter <= "Z" Then ReadyLetter = letter
End Function

Sub StorageRig(detail)
    Say "RIG STORAGE " & detail
    WScript.Quit 2
End Sub

Function XpProbe(mode, dev, arg, ByVal limit)
    Dim proc, rc, row, valid, prefix, miss, t0, launchError
    If limit > 120 Then limit = 120
    t0 = Clock()
    ' Launch the EXE directly so the watchdog can terminate the helper itself.
    On Error Resume Next
    Set proc = sh.Exec("""" & medium & "SDREADY.EXE"" " & mode & " " & dev & " " & arg & " " & limit)
    launchError = Err.Number
    On Error GoTo 0
    If launchError <> 0 Then StorageRig dev & " " & mode & " launch error=" & launchError
    Do While proc.Status = 0
        If Elapsed(t0) >= limit + 5 Then
            On Error Resume Next
            proc.Terminate
            On Error GoTo 0
            StorageRig dev & " " & mode & " guest watchdog expired"
        End If
        Nap 250
    Loop
    rc = proc.ExitCode
    row = ""
    If Not proc.StdOut.AtEndOfStream Then row = proc.StdOut.ReadLine
    XpProbe = ""
    If mode = "ready" Then
        miss = "stable"
    Else
        miss = "unmap"
    End If
    If rc = 0 Then
        If mode = "ready" Then
            XpProbe = ReadyLetter(row, dev)
            valid = (XpProbe <> "")
        Else
            prefix = "UNMAPPED " & dev & " drive=" & arg & " elapsed="
            valid = (Left(row, Len(prefix)) = prefix)
            If valid Then XpProbe = arg
        End If
        If valid Then
            Say row
            Exit Function
        End If
    ElseIf rc = 1 Then
        prefix = "STORAGE MISS " & dev & " " & miss & " pnp="
        If Left(row, Len(prefix)) = prefix Then
            Say row
            Exit Function
        End If
    ElseIf rc = 2 Then
        prefix = "RIG STORAGE " & dev & " "
        If Left(row, Len(prefix)) = prefix Then StorageRig Mid(row, 13)
    End If
    StorageRig dev & " " & mode & " helper exit=" & rc & " or invalid receipt"
End Function

Function WaitUp(dev, idfile, limit)
    Dim t0, l
    If guest = "xp" Then
        WaitUp = XpProbe("ready", dev, idfile, limit)
        Exit Function
    End If
    t0 = Clock()
    WaitUp = ""
    Do
        l = FindDrive(idfile)
        If l <> "" Then
            WaitUp = l
            Exit Function
        End If
        If Elapsed(t0) > limit Then Exit Function
        Nap 3000
    Loop
End Function

Function WaitMarkerGone(path, limit)
    Dim t0
    t0 = Clock()
    WaitMarkerGone = False
    Do
        If Not fso.FileExists(path) Then
            WaitMarkerGone = True
            Exit Function
        End If
        If Elapsed(t0) >= limit Then Exit Function
        Nap 3000
    Loop
End Function

Function WaitDetached(dev, letter, idfile, limit)
    If guest = "xp" Then
        WaitDetached = (XpProbe("gone", dev, letter, limit) <> "")
        If Not WaitDetached Then xpStaleLetter = True
    Else
        WaitDetached = WaitMarkerGone(letter & ":\" & idfile, limit)
    End If
End Function

Function SameFile(a, b)
    Dim ts, txt
    SameFile = False
    txt = ""
    DelQuiet "C:\E0\FC.TXT"
    sh.Run shellExe & " /c fc /b " & a & " " & b & " >C:\E0\FC.TXT", 0, True
    If fso.FileExists("C:\E0\FC.TXT") Then
        Set ts = fso.OpenTextFile("C:\E0\FC.TXT", 1, False)
        If Not ts.AtEndOfStream Then txt = ts.ReadAll
        ts.Close
    End If
    SameFile = (InStr(1, txt, "no differences", 1) > 0)
End Function

Sub DelQuiet(p)
    On Error Resume Next
    If fso.FileExists(p) Then fso.DeleteFile p, True
    On Error GoTo 0
End Sub

' Copy SD3.BIN to the drive and back, FROMSTK.BIN off it; compare each with the medium's copy.
' Returns "" when all is well, else the reason.
Function CopyCompare(letter)
    Dim t0, secs, tries
    CopyCompare = ""
    t0 = Clock()
    On Error Resume Next
    DelQuiet letter & ":\SD3.BIN"
    DelQuiet "C:\E0\FROMSTK.BIN"
    DelQuiet "C:\E0\BACK.BIN"
    tries = 0
    Do
        Err.Clear
        fso.CopyFile e0data & "SD3.BIN", letter & ":\SD3.BIN", True
        If Err.Number = 0 Then Exit Do
        tries = tries + 1
        Say "COPYRETRY " & tries & " " & Err.Description
        If tries >= 3 Then
            CopyCompare = "copy to the drive failed 3 times (10 s apart): " & Err.Description
            Exit Function
        End If
        Nap 10000
    Loop
    If tries > 0 Then Say "COPYAFTERRETRIES " & tries
    secs = CInt(Elapsed(t0))
    Say "COPYTO " & letter & " " & secs & "s"
    If Not SameFile(e0data & "SD3.BIN", letter & ":\SD3.BIN") Then
        CopyCompare = "compare of SD3.BIN on the drive differs"
        Exit Function
    End If
    Err.Clear
    fso.CopyFile letter & ":\SD3.BIN", "C:\E0\BACK.BIN", True
    If Err.Number <> 0 Then
        CopyCompare = "copy back from the drive failed: " & Err.Description
        Exit Function
    End If
    If Not SameFile(e0data & "SD3.BIN", "C:\E0\BACK.BIN") Then
        CopyCompare = "SD3.BIN copied back differs"
        Exit Function
    End If
    Err.Clear
    fso.CopyFile letter & ":\FROMSTK.BIN", "C:\E0\FROMSTK.BIN", True
    If Err.Number <> 0 Then
        CopyCompare = "copy of FROMSTK.BIN off the drive failed: " & Err.Description
        Exit Function
    End If
    If Not SameFile(e0data & "FROMSTK.BIN", "C:\E0\FROMSTK.BIN") Then
        CopyCompare = "FROMSTK.BIN off the drive differs"
        Exit Function
    End If
    DelQuiet "C:\E0\FROMSTK.BIN"
    DelQuiet "C:\E0\BACK.BIN"
    Say "COPYOK " & letter & " " & CInt(Elapsed(t0)) & "s"
End Function

' ---- the registry reads that give the Tree its instance ids -------------------

Function ReadValue(key)
    On Error Resume Next
    ReadValue = sh.RegRead(key)
    If Err.Number <> 0 Then ReadValue = ""
    On Error GoTo 0
End Function

Function EnumRoot()
    If guest = "xp" Then
        EnumRoot = "HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Enum\"
    Else
        EnumRoot = "HKEY_LOCAL_MACHINE\Enum\"
    End If
End Function

Sub ExportKey(bus)
    Dim mode
    mode = "/e"
    If guest = "xp" Then mode = "/a"
    DelQuiet "C:\E0\SDENUM.REG"
    sh.Run sh.ExpandEnvironmentStrings("%windir%") & "\regedit.exe " & mode & _
           " C:\E0\SDENUM.REG " & EnumRoot() & bus, 0, True
End Sub

Function InstanceId(bus, serial, service)
    Dim ts, line, rel, pre, key, matched, driver
    InstanceId = ""
    ExportKey bus
    If Not fso.FileExists("C:\E0\SDENUM.REG") Then Exit Function
    pre = EnumRoot()
    Set ts = fso.OpenTextFile("C:\E0\SDENUM.REG", 1, False)
    Do Until ts.AtEndOfStream
        line = ts.ReadLine
        If Left(line, 1) = "[" And Right(line, 1) = "]" Then
            key = Mid(line, 2, Len(line) - 2)
            If StrComp(Left(key, Len(pre)), pre, vbTextCompare) = 0 Then
                rel = Mid(key, Len(pre) + 1)
                If UBound(Split(rel, "\")) = 2 Then
                    matched = (serial = "" Or StrComp(Right(rel, Len(serial) + 1), "\" & serial, vbTextCompare) = 0)
                    If matched Then
                        If guest = "xp" And service <> "" Then
                            matched = StrComp(ReadValue(key & "\Service"), service, vbTextCompare) = 0
                        ElseIf guest <> "xp" And service <> "" Then
                            driver = ReadValue(key & "\Driver")
                            If driver = "" Then
                                matched = False
                            Else
                                driver = "HKLM\System\CurrentControlSet\Services\Class\" & driver & "\"
                                matched = InStr(1, ReadValue(driver & "InfPath"), service, vbTextCompare) > 0
                                If Not matched Then
                                    matched = KnownDriver(ReadValue(driver & "DriverDesc"), service)
                                End If
                            End If
                        End If
                        If matched Then
                            InstanceId = rel
                            Exit Do
                        End If
                    End If
                End If
            End If
        End If
    Loop
    ts.Close
End Function

Function KnownDriver(description, service)
    Dim label
    label = "USB 3 Controller"
    If service = "rdcuehci" Then label = "Enhanced Host Controller"
    If service = "rdcuas" Then label = "USB Attached SCSI Storage"
    KnownDriver = (InStr(1, description, label, vbTextCompare) > 0 And _
                   InStr(1, description, "(RDC)", vbTextCompare) > 0)
End Function

Function CandidateDriver(name, source)
    Dim win, installed
    win = fso.GetSpecialFolder(0).Path
    installed = win & "\SYSTEM32\DRIVERS\" & name & ".SYS"
    CandidateDriver = SameFile(medium & "PKG\" & source & "\" & name & ".SYS", installed)
End Function

Function ReadCfg()
    Dim ts
    Set ts = fso.OpenTextFile(medium & "SDCFG.TXT", 1, False)
    leg = Trim(ts.ReadLine)
    stepList = Trim(ts.ReadLine)
    cycles = CInt(Trim(ts.ReadLine))
    guest = Trim(ts.ReadLine)
    binding = "candidate"
    If Not ts.AtEndOfStream Then binding = Trim(ts.ReadLine)
    loadSeconds = 1800
    Do Until ts.AtEndOfStream
        Dim optionLine
        optionLine = Trim(ts.ReadLine)
        Select Case optionLine
            Case "safe-remove-uas": cleanUasLoad = True
            Case "sample-dirty-uas": sampleDirtyUas = True
            Case "capture-uas": captureUas = True
            Case "surprise-uas": surpriseUas = True
            Case "stall-uas": stallDevice = "UAS"
            Case "stall-bot": stallDevice = "BOTSTALL"
            Case "capture-driver-log": captureDriverLog = True
            Case Else: loadSeconds = CLng(optionLine)
        End Select
    Loop
    shellExe = "command.com"
    family = "98-ME"
    If guest = "xp" Then
        shellExe = "cmd.exe"
        family = "NT-X86"
    End If
    ts.Close
    ReadCfg = True
End Function

' ---- the steps -----------------------------------------------------------------

Function PlugCycle(dev, idfile, limit)
    ' one plug and unplug of a stick; returns "" or the reason
    Dim letter, t0, ok
    PlugCycle = ""
    Say "ASK PLUG " & dev
    t0 = Clock()
    letter = WaitUp(dev, idfile, limit)
    If letter = "" Then
        PlugCycle = dev & " did not show a drive in " & limit & " s"
        Exit Function
    End If
    Say "UP " & dev & " " & letter & " " & CInt(Elapsed(t0)) & "s"
    Nap 4000
    Say "ASK UNPLUG " & dev
    t0 = Clock()
    ok = WaitDetached(dev, letter, idfile, 150)
    If Not ok Then
        PlugCycle = dev & " drive " & letter & ": still there 150 s after the unplug"
        Exit Function
    End If
    Say "GONE " & dev & " " & CInt(Elapsed(t0)) & "s"
End Function

Sub Step1()
    Dim i, devs, ids, k, why, lim
    devs = Array("S1", "S2", "S3")
    ids = Array("SD1.ID", "SD2.ID", "SD3.ID")
    Say "STEP 1 BEGIN hotplug"
    why = ""
    For i = 1 To cycles
        k = (i - 1) Mod 3
        If i <= 3 Then lim = FIRST_LIMIT Else lim = NEXT_LIMIT
        Say "CYCLE " & i & " " & devs(k)
        why = PlugCycle(devs(k), ids(k), lim)
        If why <> "" Then
            why = "cycle " & i & ": " & why
            Exit For
        End If
    Next
    If why = "" Then
        Say "RESULT 1 PASS " & cycles & " plug/unplug cycles (S1 behind the SS or first hub half, S2 behind the second, S3 on a root port)"
    Else
        Say "RESULT 1 FAIL " & why
    End If
    Say "STEP 1 END"
End Sub

Sub Step2()
    Dim letter, why, t0, secs
    Say "STEP 2 BEGIN bot-copy"
    Say "ASK PLUG S1"
    t0 = Clock()
    letter = WaitUp("S1", "SD1.ID", FIRST_LIMIT)
    If letter = "" Then
        Say "RESULT 2 FAIL S1 did not show a drive in " & FIRST_LIMIT & " s"
    Else
        secs = 0
        If guest = "xp" Then secs = CInt(Elapsed(t0))
        Say "UP S1 " & letter & " " & secs & "s"
        why = CopyCompare(letter)
        If why = "" Then
            Say "COMPARE BOT 3145728 2097152 OK"
            Say "RESULT 2 PASS 3 MB to and from the BOT stick on " & letter & ": compared"
        Else
            Say "RESULT 2 FAIL " & why
        End If
    End If
    Say "STEP 2 END"
End Sub

Function UasBound()
    Dim id, pdr
    id = InstanceId("USB", "SDUAS", "rdcuas")
    UasBound = (id <> "" And CandidateDriver("RDCUAS", family))
    If UasBound And guest <> "xp" Then
        pdr = fso.GetSpecialFolder(0).Path & "\SYSTEM\IOSUBSYS\RDCUASIO.PDR"
        UasBound = SameFile(medium & "PKG\98-ME\RDCUASIO.PDR", pdr)
        If UasBound Then Say "UAS BRIDGE MATCH rdcuasio.pdr"
    End If
    If UasBound Then Say "UAS BOUND rdcuas " & id
End Function

Sub CaptureUasCounters()
    Dim path, output, line, rc
    If Not captureUas Then Exit Sub
    path = "C:\E0\UASPERF.TXT"
    DelQuiet path
    rc = sh.Run("""" & tree & """ /report " & path, 0, True)
    Say "UAS REPORT EXIT " & rc
    If rc <> 0 Or Not fso.FileExists(path) Then Exit Sub
    Set output = fso.OpenTextFile(path, 1, False)
    Do Until output.AtEndOfStream
        line = output.ReadLine
        If InStr(line, "Own-client map pump:") > 0 Or InStr(line, "MapDoneDpc runs") > 0 Then
            Say "UAS REPORT " & Trim(line)
        End If
    Loop
    output.Close
End Sub

Sub StartDriverLog()
    If Not captureDriverLog Then Exit Sub
    DelQuiet "C:\E0\UASDBG.LOG"
    fso.CopyFile medium & "DBGVIEW.EXE", "C:\E0\DBGVIEW.EXE", True
    sh.Run "regedit /s " & medium & "LDV.REG", 0, True
    sh.Run "C:\E0\DBGVIEW.EXE /l C:\E0\UASDBG.LOG", 7, False
    Nap 15000
End Sub

Sub ReadDriverLog()
    Dim stream, line, path
    If Not captureDriverLog Then Exit Sub
    path = "C:\E0\UASDBG.LOG"
    If SendWindowKey("DebugView", "%{F4}", "UAS DRIVER LOG CLOSE ERROR") Then
        Nap 2000
    End If
    If Not fso.FileExists(path) Then
        Say "UAS DRIVER LOG MISSING"
        Exit Sub
    End If
    Set stream = fso.OpenTextFile(path, 1, False)
    Do Until stream.AtEndOfStream
        line = stream.ReadLine
        If stallDevice <> "" And InStr(1, line, "rdcu", vbTextCompare) > 0 Then
            Say "UAS DRIVER LOG " & line
        ElseIf InStr(1, line, "transfer policy", vbTextCompare) Or _
               InStr(1, line, "streams extension query", vbTextCompare) Then
            Say "UAS DRIVER LOG " & line
        End If
    Loop
    stream.Close
End Sub

Function SendWindowKey(title, key, errorTag)
    Dim active, action, number, description
    SendWindowKey = False
    active = False
    action = "AppActivate"
    On Error Resume Next
    Err.Clear
    active = sh.AppActivate(title)
    If Err.Number = 0 And active Then
        action = "SendKeys"
        sh.SendKeys key
    End If
    number = Err.Number
    description = Err.Description
    Err.Clear
    On Error GoTo 0
    If number <> 0 Then
        Say errorTag & " " & action & " " & title & " " & number & " " & description
    ElseIf Not active Then
        Say errorTag & " AppActivate " & title & " returned False"
    Else
        SendWindowKey = True
    End If
End Function

Function BotStallBinding()
    Dim id, driver, image, pdr
    id = InstanceId("USB", "SDBOTSTALL", "")
    image = ""
    If id <> "" Then
        driver = ReadValue(EnumRoot() & id & "\Driver")
        If driver <> "" Then
            image = LCase(ReadValue("HKLM\System\CurrentControlSet\Services\Class\" & driver & "\NTMPDriver"))
        End If
    End If
    If image = "" Then
        Say "BOT DRIVER unknown " & id
        BotStallBinding = "RIG STALL BOT fixture binding unreadable"
        If id = "" Then BotStallBinding = "RIG STALL BOT fixture did not enumerate"
        Exit Function
    End If
    Say "BOT DRIVER " & image & " " & id
    BotStallBinding = "RESULT 3 FAIL BOT bound to " & image
    If image <> "rdcumsc.sys" Then Exit Function
    BotStallBinding = "RESULT 3 FAIL BOT candidate rdcumsc.sys differs from package"
    If Not CandidateDriver("RDCUMSC", family) Then Exit Function
    pdr = fso.GetSpecialFolder(0).Path & "\SYSTEM\IOSUBSYS\RDCUMSIO.PDR"
    BotStallBinding = "RESULT 3 FAIL BOT candidate rdcumsio.pdr differs from package"
    If Not SameFile(medium & "PKG\98-ME\RDCUMSIO.PDR", pdr) Then Exit Function
    Say "BOT BRIDGE MATCH rdcumsio.pdr"
    Say "BOT BOUND rdcumsc " & id
    BotStallBinding = ""
End Function

Sub Step3()
    Dim letter, why, t0, secs, dev, file, check, transport, bound
    dev = "UAS"
    file = "SDU.ID"
    transport = "UAS"
    If stallDevice = "BOTSTALL" Then
        dev = stallDevice
        transport = "BOT"
    End If
    If stallDevice <> "" Then file = "SDSTALL.ID"
    check = LCase(transport) & "-copy"
    Say "STEP 3 BEGIN " & check
    StartDriverLog
    Say "ASK PLUG " & dev
    t0 = Clock()
    letter = WaitUp(dev, file, FIRST_LIMIT)
    If dev = "BOTSTALL" Then
        why = BotStallBinding()
        bound = (why = "")
    ElseIf letter <> "" Then
        bound = UasBound()
    End If
    If dev = "BOTSTALL" And Not bound Then
        Say why
    ElseIf letter = "" Then
        Say "RESULT 3 FAIL the " & transport & " disk did not mount"
    ElseIf Not bound Then
        Say "RESULT 3 FAIL the mounted disk has no candidate rdcuas binding"
    Else
        secs = 0
        If guest = "xp" Then secs = CInt(Elapsed(t0))
        Say "UP " & dev & " " & letter & " " & secs & "s"
        why = CopyCompare(letter)
        If why = "" Then
            Say "COMPARE " & transport & " 3145728 2097152 OK"
            CaptureUasCounters
            If stallDevice <> "" Then
                If StallReading(3, dev, letter, file) Then CaptureUasCounters
            ElseIf surpriseUas Then
                If ForceUasRemoval(3, letter, file) Then CaptureUasCounters
            Else
                Say "RESULT 3 PASS 3 MB to and from the UAS disk compared"
            End If
        Else
            Say "RESULT 3 FAIL " & why
        End If
    End If
    ReadDriverLog
    Say "STEP 3 END"
End Sub

' The host answers the pending dialog after identifying it on screen.
Function RunWithKeys(tag, verb, id)
    Dim cmd, rc, style, output, answer, line, i
    cmd = """" & tree & """ " & verb & " ""id=" & id & """"
    style = 1
    If guest = "98se" Or verb = "/restart" Then
        cmd = """" & medium & "TREELEG.EXE"" dialog " & cmd
        style = 0
    End If
    If guest = "98se" And verb = "/eject" Then
        output = "C:\E0\EJECT.OUT"
        DelQuiet output
        If fso.FileExists(output) Then output = ""
    End If
    Say "ASK KEYS " & tag
    On Error Resume Next
    rc = sh.Run(cmd, style, True)
    If Err.Number <> 0 Then rc = 90
    On Error GoTo 0
    Say "KEYS DONE " & tag
    If output <> "" And rc <> 0 Then
        If fso.FileExists(output) Then
            On Error Resume Next
            Set answer = fso.OpenTextFile(output, 1, False)
            If Err.Number = 0 Then
                For i = 1 To 32
                    If answer.AtEndOfStream Or Err.Number <> 0 Then Exit For
                    line = answer.ReadLine
                    If Err.Number <> 0 Then Exit For
                    Say "EJECT TEXT " & tag & " " & line
                Next
                answer.Close
            End If
            On Error GoTo 0
        End If
    End If
    RunWithKeys = rc
End Function

Function TreeRigExit(rc)
    ' Tree's documented exit codes are below 89. The helper and launcher
    ' can return higher codes when the Tree command could not be read.
    TreeRigExit = (rc >= 89)
End Function

Sub Step4()
    Dim letter, id, rc, gone, why, ejectFailed
    Say "STEP 4 BEGIN safe-remove"
    letter = FindDrive("SD1.ID")
    If letter = "" Then
        Say "RESULT 4 FAIL S1 is not mounted: nothing to remove (step 2 failed?)"
        Say "STEP 4 END"
        Exit Sub
    End If
    id = InstanceId("USB", "SDS1", "")
    Say "ID " & id
    If id = "" Then
        Say "RESULT 4 RIG no Enum\USB key for serial SDS1: the instance id for /eject is unknown"
        Say "STEP 4 END"
        Exit Sub
    End If
    rc = RunWithKeys("4", "/eject", id)
    Say "EJECT RC " & rc
    If TreeRigExit(rc) Then
        Say "RESULT 4 RIG launcher did not return a Tree exit code: " & rc
        Say "STEP 4 END"
        Exit Sub
    End If
    gone = WaitMarkerGone(letter & ":\SD1.ID", 60)
    why = ""
    If rc = 0 And gone Then
        Say "EJECT GONE " & letter
    ElseIf rc = 0 Then
        why = "/eject exit 0 but drive " & letter & ": still there"
    Else
        why = "RDCUTR32 /eject exit " & rc & " (1 refused, 2 failed, 4 Windows refused)"
    End If
    ' Keep an established eject failure even if the following detach hits a rig error.
    ejectFailed = (why <> "")
    If ejectFailed Then
        Say "RESULT 4 FAIL " & why
        Say "STEP 4 END"
    End If
    Say "ASK UNPLUG S1"
    If guest = "xp" Then
        gone = WaitDetached("S1", letter, "SD1.ID", 60)
        If Not gone And why = "" Then why = "S1 drive " & letter & ": still there after the unplug"
    End If
    Nap 8000
    If ejectFailed Then Exit Sub
    If why = "" Then
        Say "RESULT 4 PASS Safely Remove (RDCUTR32 /eject) of S1 on " & letter & ": exit 0, drive gone"
    Else
        Say "RESULT 4 FAIL " & why
    End If
    Say "STEP 4 END"
End Sub

Sub TreeSub(mode, tag)
    Dim f, t0, up
    Say "TREE " & mode & " BEGIN"
    Nap 7000
    DelQuiet "C:\E0\DN_" & tag
    Set f = fso.CreateTextFile("C:\E0\RQ_" & tag, True)
    f.Close
    t0 = Clock()
    up = False
    Do
        If fso.FileExists("C:\E0\DN_" & tag) Then
            up = True
            Exit Do
        End If
        If Elapsed(t0) > 900 Then Exit Do
        Nap 2000
    Loop
    DelQuiet "C:\E0\DN_" & tag
    If up Then
        Say "TREE " & mode & " DONE"
    Else
        Say "TREE " & mode & " NOTDONE in 900 s"
    End If
End Sub

Sub Step5()
    Say "STEP 5 BEGIN tree"
    TreeSub "capture", "CAPT"
    TreeSub "quick", "QUICK"
    Nap 5000
    Say "STEP 5 END"
End Sub

Function RestartDisks(devs, ids, phase, ByRef letters)
    Dim i, missing, t0, request
    ReDim letters(UBound(devs))
    request = "ASK PLUG "
    If phase = "BEFORE" Then request = "ASK ENSURE "
    For i = 0 To UBound(devs)
        Say request & devs(i)
    Next
    If guest = "xp" Then
        missing = ""
        For i = 0 To UBound(devs)
            letters(i) = WaitUp(devs(i), ids(i), FIRST_LIMIT)
            If letters(i) = "" Then missing = missing & " " & devs(i)
        Next
    Else
        t0 = Clock()
        Do
            missing = ""
            For i = 0 To UBound(devs)
                letters(i) = FindDrive(ids(i))
                If letters(i) = "" Then missing = missing & " " & devs(i)
            Next
            If missing = "" Or Elapsed(t0) > 600 Then Exit Do
            Nap 3000
        Loop
    End If
    If missing = "" Then
        For i = 0 To UBound(devs)
            Say "RESTART " & phase & " " & devs(i) & " " & letters(i)
        Next
    End If
    RestartDisks = missing
End Function

Function RestartDetach(devs, ids, letters)
    Dim i, id, rc, t0, gone
    RestartDetach = False
    For i = 0 To UBound(devs)
        id = InstanceId("USB", "SD" & devs(i), "")
        If id = "" Then
            Say "RESULT 6 RIG missing USB instance ID for " & devs(i)
            Exit Function
        End If
        rc = RunWithKeys("6-eject-" & devs(i), "/eject", id)
        Say "EJECT RC " & devs(i) & " " & rc
        If TreeRigExit(rc) Then
            Say "RESULT 6 RIG eject launcher exit " & rc & " for " & devs(i)
            Exit Function
        End If
        If rc <> 0 Or Not WaitMarkerGone(letters(i) & ":\" & ids(i), 60) Then
            Say "RESULT 6 FAIL safe removal did not complete for " & devs(i) & " (exit " & rc & ")"
            Exit Function
        End If
        Say "ASK UNPLUG " & devs(i)
        If guest = "xp" Then
            gone = WaitDetached(devs(i), letters(i), ids(i), 60)
        Else
            t0 = Clock()
            Do
                gone = Not fso.DriveExists(letters(i) & ":")
                If gone Or Elapsed(t0) > 60 Then Exit Do
                Nap 2000
            Loop
        End If
        If Not gone Then
            Say "RESULT 6 FAIL stale letter " & letters(i) & " after safe removal of " & devs(i)
            Exit Function
        End If
        Say "RESTART DETACHED " & devs(i) & " " & letters(i)
    Next
    RestartDetach = True
End Function

Sub Step6()
    Dim id, rc, devs, ids, missing, letters, output, answer
    Say "STEP 6 BEGIN restart-controller"
    If leg = "xhci" Then
        devs = Array("S1", "S2", "S3", "UAS")
        ids = Array("SD1.ID", "SD2.ID", "SD3.ID", "SDU.ID")
        missing = RestartDisks(devs, ids, "BEFORE", letters)
        If missing <> "" Then
            Say "RESULT 6 FAIL disks did not mount before restart:" & missing
            Say "STEP 6 END"
            Exit Sub
        End If
        If Not RestartDetach(devs, ids, letters) Then
            Say "STEP 6 END"
            Exit Sub
        End If
    End If
    id = InstanceId("PCI", "", "rdcu" & leg)
    Say "ID " & id
    If id = "" Then
        Say "RESULT 6 RIG no PCI instance is bound to the candidate controller driver"
        Say "STEP 6 END"
        Exit Sub
    End If
    output = "C:\E0\RESTART.OUT"
    DelQuiet output
    rc = RunWithKeys("6", "/restart", id)
    Say "RESTART RC " & rc
    If fso.FileExists(output) Then
        Set answer = fso.OpenTextFile(output, 1, False)
        Do Until answer.AtEndOfStream
            Say "RESTART TEXT " & answer.ReadLine
        Loop
        answer.Close
    End If
    If TreeRigExit(rc) Then
        Say "RESULT 6 RIG launcher did not return a Tree exit code: " & rc
        Say "STEP 6 END"
        Exit Sub
    End If
    If leg = "ehci" Then
        If rc = 2 Then
            Say "RESULT 6 PASS EHCI restart command returned 2"
        Else
            Say "RESULT 6 FAIL EHCI restart command returned " & rc & "; expected 2"
        End If
        Say "STEP 6 END"
        Exit Sub
    End If
    If rc <> 0 Then
        Say "RESULT 6 FAIL RDCUTR32 /restart exit " & rc & " (1 refused, 2 failed, 3 Windows must restart, 4 a step remains)"
        Say "STEP 6 END"
        Exit Sub
    End If
    missing = RestartDisks(devs, ids, "AFTER", letters)
    If missing <> "" Then
        Say "RESULT 6 FAIL disks did not mount after restart:" & missing
    Else
        Say "RESULT 6 PASS Restart Controller exit 0; all four disks mounted again"
    End If
    Say "STEP 6 END"
End Sub


Sub TryCdm(letter)
    Dim path, rc
    path = "C:\E0\CDM"
    Say "CDM LAUNCH " & letter
    On Error Resume Next
    If Not fso.FolderExists(path) Then fso.CopyFolder medium & "CDM", path, True
    sh.CurrentDirectory = path
    Err.Clear
    rc = sh.Run(path & "\DiskMark9x.exe", 1, True)
    If Err.Number <> 0 Then rc = Err.Number
    On Error GoTo 0
    Say "CDM EXIT " & rc
End Sub

Function CleanUasEject(letter, file)
    Dim id, rc, t0
    CleanUasEject = False
    If Not fso.DriveExists(letter & ":") Or Not fso.FileExists(letter & ":\" & file) Then
        Say "EJECT FAIL UAS original volume is unavailable"
        Exit Function
    End If
    id = InstanceId("USB", "SDUAS", "rdcuas")
    If id = "" Then
        Say "EJECT FAIL UAS no candidate USB instance for SDUAS"
        Exit Function
    End If
    Say "EJECT BEGIN UAS " & letter & " " & id
    rc = RunWithKeys("8-eject-UAS", "/eject", id)
    Say "EJECT RC UAS " & rc
    If rc <> 0 Then Exit Function
    t0 = Clock()
    Do While fso.DriveExists(letter & ":")
        If Elapsed(t0) >= 60 Then
            Say "EJECT FAIL UAS drive " & letter & ": still present"
            Exit Function
        End If
        Nap 3000
    Loop
    Say "EJECT GONE UAS " & letter
    CleanUasEject = True
End Function

Sub RecordDirtyUas(phase)
    Dim probe, path, rc, output, value
    probe = medium & "SDDIRTY.EXE"
    If Not fso.FileExists(probe) Then
        Say "DIRTY UAS " & phase & " probe-missing"
        Exit Sub
    End If
    path = "C:\E0\SDDIRTY.TXT"
    value = "probe-error"
    On Error Resume Next
    rc = sh.Run(probe & " " & path, 0, True)
    If Err.Number = 0 And rc = 0 Then
        Set output = fso.OpenTextFile(path, 1, False)
        If Err.Number = 0 Then
            If Not output.AtEndOfStream Then value = output.ReadLine
            output.Close
        End If
    End If
    On Error GoTo 0
    Say "DIRTY UAS " & phase & " " & value
End Sub

Sub StorageLoad(stepNumber, dev, file, label)
    Dim letter, t0, secs, compared
    Say "STEP " & stepNumber & " BEGIN " & label
    If sampleDirtyUas And dev = "UAS" Then RecordDirtyUas "before"
    Say "ASK PLUG " & dev
    letter = WaitUp(dev, file, FIRST_LIMIT)
    If letter = "" Then
        Say "RESULT " & stepNumber & " FAIL load disk did not mount"
    Else
        compared = LoadAndCompare(stepNumber, dev, letter)
        If compared And dev = "UAS" Then CaptureUasCounters
        If compared And sampleDirtyUas And dev = "UAS" Then
            compared = ForceUasRemoval(stepNumber, letter, file)
        End If
    End If
    If cleanUasLoad And dev = "UAS" Then
        If Not compared Then
            Say "STEP " & stepNumber & " END"
            WScript.Quit 1
        End If
        If Not CleanUasEject(letter, file) Then StorageRig "UAS Safely Remove did not complete"
    End If
    If sampleDirtyUas And dev = "UAS" Then
        ' Leave the recovered volume mounted for the clean system shutdown.
        Say "STEP " & stepNumber & " END"
        If Not compared Then WScript.Quit 1
        Exit Sub
    End If
    Say "ASK UNPLUG " & dev
    If letter <> "" Then
        t0 = Clock()
        If WaitDetached(dev, letter, file, 150) Then
            secs = 0
            If guest = "xp" Then secs = CInt(Elapsed(t0))
            Say "GONE " & dev & " " & secs & "s"
        ElseIf guest = "xp" Then
            Say "RESULT " & stepNumber & " FAIL " & dev & " drive " & letter & ": still there 150 s after the unplug"
        End If
    End If
    Say "STEP " & stepNumber & " END"
End Sub

Sub ReadXpReceipts
    Dim path, file, row, exportError
    path = "C:\E0\XPRCPT.TXT"
    exportError = False
    If fso.FileExists(path) Then
        Set file = fso.OpenTextFile(path, 1, False)
        Do Until file.AtEndOfStream
            row = file.ReadLine
            If Left(row, 19) = "XPLOAD driver_hash " Then Say row
            If Left(row, 14) = "XPLOAD export " Then
                Say row
                exportError = True
            End If
        Loop
        file.Close
    End If
    If Not exportError Then Say "XPLOAD export incomplete"
End Sub

Sub WaitXpCapture
    Dim attempt
    ' Keep the stick attached while the detached helper exports its receipts.
    For attempt = 1 To 75
        If fso.FileExists("C:\E0\XPCAP.OK") Then
            Say "XPLOAD export sent"
            Exit Sub
        End If
        If fso.FileExists("C:\E0\XPCAP.ERR") Then
            ReadXpReceipts
            Exit Sub
        End If
        Nap 1000
    Next
    Say "XPLOAD export wait expired"
End Sub

Function LoadAndCompare(stepNumber, dev, letter)
    Dim rc, why, log, capture, t0, totalSeconds, passes
    LoadAndCompare = False
    If dev = "UAS" Then
        If Not UasBound() Then
            Say "RESULT " & stepNumber & " FAIL no candidate rdcuas binding"
            Exit Function
        End If
    End If
    Say "UP LOAD " & letter & " " & dev
    ' The native run also supplies the fallback if the host could not start CDM.
    ' No second GUI prompt is needed after DiskMark exits.
    If guest = "98se" Then TryCdm letter
    log = "C:\E0\LOAD" & stepNumber & ".LOG"
    capture = ""
    If guest = "xp" And dev = "LOADBOT" Then
        capture = " --xp-capture " & Left(medium, 2)
    End If
    totalSeconds = 0
    passes = 0
    Do
        DelQuiet log
        If capture <> "" Then
            DelQuiet "C:\E0\XPCAP.OK"
            DelQuiet "C:\E0\XPCAP.ERR"
            DelQuiet "C:\E0\XPRCPT.TXT"
        End If
        Say "LOAD PASS BEGIN " & (passes + 1)
        t0 = Clock()
        rc = sh.Run(medium & "UASLOAD.EXE " & letter & " 100 both " & log & capture, 7, True)
        totalSeconds = totalSeconds + Elapsed(t0)
        Say "LOADRC " & rc
        If capture <> "" And rc <= 1 Then WaitXpCapture
        If rc <> 0 Then
            Say "RESULT " & stepNumber & " FAIL load tool exit " & rc
            Exit Function
        End If
        passes = passes + 1
        Say "LOAD PASS END " & passes & " " & Int(totalSeconds)
    Loop Until totalSeconds >= loadSeconds
    why = CopyCompare(letter)
    If why = "" Then
        Say "COMPARE LOAD 3145728 2097152 OK"
        If Not sampleDirtyUas Or dev <> "UAS" Then Say "RESULT " & stepNumber & " PASS post-load copy compared"
        LoadAndCompare = True
    Else
        Say "RESULT " & stepNumber & " FAIL post-load copy: " & why
    End If
End Function

Function StallReceipt(path)
    Dim stream
    StallReceipt = ""
    If Not fso.FileExists(path) Then Exit Function
    Set stream = fso.OpenTextFile(path, 1, False)
    StallReceipt = Trim(Replace(Replace(stream.ReadAll, vbCr, ""), vbLf, ""))
    stream.Close
End Function

Function StallConsole(letter)
    Dim t0, reply, key, launchError
    StallConsole = False
    key = "C:\E0\STALL.KEY"
    DelQuiet key
    DelQuiet "C:\E0\STALL.KTM"
    On Error Resume Next
    sh.Run shellExe & " /c " & medium & "SDSTALL.BAT " & letter, 1, False
    launchError = Err.Number
    On Error GoTo 0
    If launchError <> 0 Then
        Say "RIG STALL console launch failed " & launchError
        Exit Function
    End If
    Say "ASK STALL CONSOLE"
    t0 = Clock()
    Do While Not fso.FileExists(key) And Elapsed(t0) < 35
        Nap 250
    Loop
    reply = StallReceipt(key)
    StallConsole = (reply = "x")
    If StallConsole Then
        Say "STALL CONSOLE KEY x"
    Else
        If reply = "" Then reply = "no receipt"
        Say "RIG STALL console proof failed (" & reply & ")"
    End If
End Function

Function StallProbe(route, letter, file, dev)
    Dim tag, path, t0, outcome, launchError, detached
    tag = UCase(Left(route, 1))
    path = "C:\E0\PROBE" & tag
    DelQuiet path & ".ID"
    DelQuiet path & ".TMP"
    DelQuiet path & ".DON"
    DelQuiet path & ".OUT"
    DelQuiet path & ".GON"
    DelQuiet path & ".UP"
    On Error Resume Next
    sh.Run shellExe & " /c " & medium & "SDPROBE.BAT " & letter & " " & file & " " & tag, 7, False
    launchError = Err.Number
    On Error GoTo 0
    t0 = Clock()
    detached = False
    If launchError <> 0 Then
        outcome = "failed launch=" & launchError
    Else
        If route = "replug" Then
            Do Until fso.FileExists(path & ".GON") Or fso.FileExists(path & ".DON") Or Elapsed(t0) >= 90
                Nap 500
            Loop
            detached = fso.FileExists(path & ".GON")
            If detached Then
                Say "STALL PROBE old marker gone"
                Say "ASK PLUG " & dev
                t0 = Clock()
            Else
                Say "STALL PROBE old marker not cleared"
            End If
        End If
        If route = "direct" Or detached Then
            Do Until fso.FileExists(path & ".DON") Or Elapsed(t0) >= 90
                Nap 500
            Loop
        End If
        If route = "replug" And detached Then
            If fso.FileExists(path & ".UP") Then
                Say "STALL PROBE marker returned"
            Else
                Say "STALL PROBE marker not found"
            End If
        End If
        outcome = "no answer"
        If fso.FileExists(path & ".DON") Then
            outcome = "failed"
            If route = "direct" Or (detached And fso.FileExists(path & ".UP")) Then
                If fso.FileExists(path & ".ID") Then
                    If SameFile(e0data & file, path & ".ID") Then outcome = "ok"
                End If
            End If
        End If
    End If
    Say "STALL PROBE " & route & " " & outcome & " " & CInt(Elapsed(t0)) & "s"
    StallProbe = (outcome = "ok")
End Function

' Only the batch touches the stalled volume. After a failed copy, the separate
' probe can get stuck too, so the worker polls only its local receipt.
Function StallReading(stepNumber, dev, letter, file)
    Dim done, t0, outcome, route, keyAt, started, early, released
    StallReading = False
    done = "C:\E0\STALL.DON"
    released = "C:\E0\STALL.REL"
    DelQuiet released
    DelQuiet "C:\E0\REL.TMP"
    DelQuiet done
    DelQuiet "C:\E0\STALL.TMP"
    DelQuiet "C:\E0\STALLRD.BIN"
    started = "C:\E0\STALL.RUN"
    DelQuiet started
    DelQuiet "C:\E0\START.TMP"
    If Not StallConsole(letter) Then Exit Function
    Say "STALL IDLE BEGIN"
    Nap 46000
    Say "STALL IDLE END"
    Say "ASK STALL " & dev
    t0 = Clock()
    Do Until fso.FileExists(started) Or Elapsed(t0) >= 180
        Nap 1000
    Loop
    If StallReceipt(started) <> "g" Then
        Say "ASK UNSTALL " & dev
        Say "RIG STALL throttle acknowledgement timed out"
        Exit Function
    End If
    t0 = Clock()
    Say "STALL LOAD BEGIN"
    Do While Not fso.FileExists(done) And Elapsed(t0) < 120
        Nap 1000
    Loop
    early = fso.FileExists(done)
    If early Then
        Say "STALL ENDED " & CInt(Elapsed(t0)) & "s"
    Else
        Say "STALL HELD " & CInt(Elapsed(t0)) & "s"
    End If
    Say "ASK STALL LOOK"
    Say "ASK UNSTALL " & dev
    t0 = Clock()
    keyAt = 30
    Do While Not fso.FileExists(done) And Elapsed(t0) < 400
        Nap 1000
        If Elapsed(t0) >= keyAt And Not fso.FileExists(done) Then
            Say "ASK STALL CHECK"
            keyAt = keyAt + 20
        End If
    Loop
    outcome = StallReceipt(done)
    If outcome <> "" Then
        Say "ASK STALL RELEASE"
        t0 = Clock()
        ' An early copy can ask while the host is still confirming QMP release.
        Do Until fso.FileExists(released) Or Elapsed(t0) >= 240
            Nap 1000
        Loop
        If StallReceipt(released) <> "u" Then
            Say "RIG STALL release acknowledgement timed out"
            Exit Function
        End If
        Say "STALL RELEASE KEY u"
    End If
    If outcome = "complete" Then
        If Not SameFile(e0data & "STALLRD.BIN", "C:\E0\STALLRD.BIN") Then outcome = "failed"
    End If
    If outcome = "" Then outcome = "timeout"
    Say "STALL OUTCOME " & outcome
    If outcome <> "complete" Then
        If Not StallProbe("direct", letter, file, dev) Then
            Say "ASK UNPLUG " & dev
            StallProbe "replug", letter, file, dev
        End If
        Say "RESULT " & stepNumber & " FAIL stalled copy " & outcome
        Exit Function
    End If
    Say "STALL RECOVERY BEGIN"
    route = StallRecovery(stepNumber, dev, letter, file)
    Say "STALL RECOVERY END"
    If route = "" Then Exit Function
    Say "STALL RECOVERED " & route
    Say "RESULT " & stepNumber & " PASS stall released and the disk compared (" & route & ")"
    StallReading = True
End Function

Function StallRecovery(stepNumber, dev, letter, file)
    Dim again, why, route
    StallRecovery = ""
    route = "direct"
    again = WaitUp(dev, file, 90)
    If again <> "" Then
        why = CopyCompare(again)
    Else
        why = "the volume did not answer after the stall"
    End If
    If why <> "" Then
        Say "STALL DIRECT " & why
        route = "replug"
        Say "ASK UNPLUG " & dev
        If Not WaitDetached(dev, letter, file, 150) Then
            Say "RESULT " & stepNumber & " FAIL the old volume stayed present after the stall"
            Exit Function
        End If
        Say "ASK PLUG " & dev
        again = WaitUp(dev, file, FIRST_LIMIT)
        If again = "" Then
            Say "RESULT " & stepNumber & " FAIL " & dev & " did not mount after the stall and replug"
            Exit Function
        End If
        If dev = "BOTSTALL" Then
            why = BotStallBinding()
            If why <> "" Then
                Say why
                Exit Function
            End If
        ElseIf Not UasBound() Then
            Say "RESULT " & stepNumber & " FAIL no candidate binding after the stall and replug"
            Exit Function
        End If
        why = CopyCompare(again)
        If why <> "" Then
            Say "RESULT " & stepNumber & " FAIL post-stall copy: " & why
            Exit Function
        End If
    End If
    Say "COMPARE STALL 3145728 2097152 OK"
    StallRecovery = route
End Function

Function ForceUasRemoval(stepNumber, letter, file)
    Dim done, receipt, path, t0, why, recovered
    ForceUasRemoval = False
    path = letter & ":\UASLD000.TMP"
    done = "C:\E0\PULL.DON"
    DelQuiet done
    Say "PULL BEGIN UAS"
    sh.Run shellExe & " /c " & medium & "SDPULL.BAT " & medium & " " & letter, 7, False
    t0 = Clock()
    Do While Not fso.FileExists(done) And Not fso.FileExists(path) And Elapsed(t0) < 60
        Nap 100
    Loop
    If fso.FileExists(done) Or Not fso.FileExists(path) Then
        Say "RESULT " & stepNumber & " FAIL forced load did not start"
        Exit Function
    End If
    RecordDirtyUas "detach"
    If fso.FileExists(done) Then
        Say "RESULT " & stepNumber & " FAIL load ended before forced detach"
        Exit Function
    End If
    Say "ASK UNPLUG UAS"
    If Not WaitDetached("UAS", letter, file, 150) Then
        Say "RESULT " & stepNumber & " FAIL forced detach left the old volume present"
        Exit Function
    End If
    Say "PULL GONE UAS"
    t0 = Clock()
    Do While Not fso.FileExists(done) And Elapsed(t0) < 150
        Nap 500
    Loop
    If Not fso.FileExists(done) Then
        Say "RESULT " & stepNumber & " FAIL I/O did not return after forced detach"
        Exit Function
    End If
    Set receipt = fso.OpenTextFile(done, 1, False)
    why = Trim(Replace(Replace(receipt.ReadAll, vbCr, ""), vbLf, ""))
    receipt.Close
    Say "PULL RECEIPT " & why
    If LCase(why) <> "interrupted" Then
        Say "RESULT " & stepNumber & " FAIL forced detach did not interrupt I/O"
        Exit Function
    End If
    Say "PULL INTERRUPTED UAS"
    Say "ASK PLUG UAS"
    recovered = WaitUp("UAS", file, FIRST_LIMIT)
    If recovered = "" Then
        Say "RESULT " & stepNumber & " FAIL UAS did not mount after replug"
        Exit Function
    End If
    If Not UasBound() Then
        Say "RESULT " & stepNumber & " FAIL no candidate rdcuas binding after replug"
        Exit Function
    End If
    why = CopyCompare(recovered)
    If why <> "" Then
        Say "RESULT " & stepNumber & " FAIL post-replug copy: " & why
        Exit Function
    End If
    ' The interrupted load left its file on the recovered volume; it fills the volume and raises Hard Disk is Full.
    DelQuiet recovered & ":\UASLD000.TMP"
    Say "COMPARE REPLUG 3145728 2097152 OK"
    Say "RESULT " & stepNumber & " PASS post-replug copy compared"
    ForceUasRemoval = True
End Function

' ---- main ------------------------------------------------------------------------

' WSH can report a VBScript runtime error with a zero process exit code.
' Require the child to reach the final receipt before returning success.
Sub CheckSelfTest()
    Dim child, output, errors
    Set child = sh.Exec("""" & WScript.FullName & """ //nologo """ & WScript.ScriptFullName & """ SELFTEST run")
    output = child.StdOut.ReadAll
    errors = child.StdErr.ReadAll
    Do While child.Status = 0
        WScript.Sleep 10
    Loop
    WScript.StdOut.Write output
    If errors <> "" Then WScript.StdErr.Write errors
    If child.ExitCode <> 0 Or Right(output, Len("SDRUN SELFTEST passed") + 2) <> "SDRUN SELFTEST passed" & vbCrLf Then
        WScript.Quit 1
    End If
    WScript.Quit 0
End Sub
If UCase(WScript.Arguments(0)) = "SELFTEST" Then
    Dim fixture, fixturePath
    If WScript.Arguments.Count = 1 Then CheckSelfTest
    selfTesting = True
    testClock = 0
    fixturePath = fso.GetParentFolderName(WScript.ScriptFullName) & "\..\fixtures\SDTEST.VBS"
    Set fixture = fso.OpenTextFile(fixturePath, 1, False)
    ExecuteGlobal fixture.ReadAll
    fixture.Close
    ExecuteGlobal "RunSelfTest"
    WScript.Quit 0
End If
medium = WScript.Arguments(0) & ":\"
ReadCfg
WScript.Echo "E0 LOG-BEGIN worker"
If guest = "xp" Then
    ReadBootReceipts
    Do Until fso.FileExists("C:\E0\TREEGO")
        Nap 3000
    Loop
    DelQuiet "C:\E0\TREEGO"
End If
ReadHubs
e0data = medium & "E0DATA\"
tree = medium & "PKG\TOOLS\RDCUTREE\RDCUTR32.EXE"
FIRST_LIMIT = 420
NEXT_LIMIT = 200

If binding = "inbox" Then
    ' The comparison leg keeps Windows' own driver bound to the controller.
    inboxId = InstanceId("PCI", "", "usb" & leg)
    If inboxId <> "" And InstanceId("PCI", "", "rdcu" & leg) = "" Then
        Say "CONTROLLER INBOX usb" & leg & " " & inboxId
    Else
        Say "CONTROLLER MISMATCH inbox usb" & leg
        WScript.Quit 1
    End If
ElseIf CandidateDriver("rdcu" & leg, family) Then
    Say "CONTROLLER MATCH rdcu" & leg
Else
    Say "CONTROLLER MISMATCH rdcu" & leg
    WScript.Quit 1
End If
Say "START leg " & leg & " steps " & stepList & " cycles " & cycles
Dim stepNumber
For stepNumber = 1 To 9
    If StepOn(stepNumber) Then
        Select Case stepNumber
            Case 1 Step1
            Case 2 Step2
            Case 3 Step3
            Case 4 Step4
            Case 5 Step5
            Case 6 Step6
            Case 8 StorageLoad 8, "UAS", "SDU.ID", "uas-load"
            Case 9 StorageLoad 9, "LOADBOT", "SDB.ID", "bot-load"
        End Select
        If xpStaleLetter Then WScript.Quit 1
    End If
Next
Say "ALLDONE"
WScript.Echo ""
WScript.Echo "E0 LOG-END worker"
