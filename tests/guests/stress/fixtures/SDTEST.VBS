' Host-only fixtures for SDRUN.VBS SELFTEST.
Dim testFiles, testRows, testRc, testReceipt, testCommand
Dim testHung, testLaunchError, testTreeRc, testLoadRc, testCompare, testAutoPlug
Dim testExport, testRegValue, testCopyError, testBefore, testAfter, testMissing, testStale
Dim testUasLetter, testPullReceipt
Dim testActive, testActivateError, testKeyError, testKey
Dim testConsoleKey, testStallCopy, testStallDirect, testStallReplug, testNoDiskAccess
Dim testBotImage, testComparePaths, testStallStart, testProbeClearAt, testProbeDelay

Class TestText
    Private lines, index, journalFile
    Sub Start(body, name)
        lines = Split(body, vbCrLf)
        index = 0
        journalFile = (name = "C:\E0\SDM.TXT")
    End Sub
    Property Get AtEndOfStream
        AtEndOfStream = (index > UBound(lines))
    End Property
    Function ReadLine()
        ReadLine = lines(index)
        index = index + 1
    End Function
    Function ReadAll()
        ReadAll = Join(lines, vbCrLf)
    End Function
    Sub WriteLine(row)
        If journalFile Then
            testRows = testRows & row & vbCrLf
            If testPullReceipt <> "" Then
                If row = "E0 SD ASK UNPLUG UAS" Then
                    testFiles.Remove "D:\SDU.ID"
                    testFiles("C:\E0\PULL.DON") = testPullReceipt
                End If
                If row = "E0 SD ASK PLUG UAS" Then testFiles("D:\SDU.ID") = "UAS"
            End If
            If row = "E0 SD ASK STALL CONSOLE" And testConsoleKey <> "" Then
                testFiles("C:\E0\STALL.KEY") = testConsoleKey & vbCrLf
            End If
            If row = "E0 SD ASK STALL UAS" Or row = "E0 SD ASK STALL BOTSTALL" Then
                testFiles("C:\E0\STALL.RUN") = testStallStart & vbCrLf
            End If
            If row = "E0 SD ASK STALL LOOK" And captureDriverLog Then
                If testFiles.Exists("C:\E0\UASDBG.LOG") Then
                    testFiles("C:\E0\UASDBG.LOG") = testFiles("C:\E0\UASDBG.LOG") & vbCrLf & _
                        "00000025" & vbTab & "19.63626766" & vbTab & "rdcumsis: unit 0: IOP answered 1e" & vbCrLf & _
                        "00000029 partial"
                End If
            End If
            If row = "E0 SD ASK PLUG BOTSTALL" And testProbeClearAt > 0 Then
                Check testClock >= testProbeClearAt, "plug requested only once old marker disappeared"
                If testStallReplug <> "no answer" Then
                    testFiles("C:\E0\PROBER.UP") = "found"
                    testFiles("C:\E0\PROBER.DON") = "done"
                End If
                If testStallReplug = "ok" Then testFiles("C:\E0\PROBER.ID") = "test media"
            End If
            If row = "E0 SD ASK UNSTALL UAS" And captureDriverLog And testFiles.Exists("C:\E0\UASDBG.LOG") Then
                testFiles("C:\E0\UASDBG.LOG") = testFiles("C:\E0\UASDBG.LOG") & vbCrLf & _
                    "00000030" & vbTab & "210.0" & vbTab & "rdcumsis: IOP 166 callback IOR/SRB 1e00" & vbCrLf
            End If
            If (row = "E0 SD ASK STALL CHECK" Or (row = "E0 SD ASK STALL UAS" And testStallCopy = "complete")) And testStallCopy <> "" Then
                testFiles("C:\E0\STALL.DON") = testStallCopy & vbCrLf
            End If
            If row = "E0 SD ASK STALL RELEASE" And testStallCopy <> "" Then
                testFiles("C:\E0\STALL.REL") = "u" & vbCrLf
            End If
            If testAutoPlug Then
                If row = "E0 SD ASK PLUG S1" Then testFiles("D:\SD1.ID") = "S1"
                If row = "E0 SD ASK UNPLUG S1" Then testFiles.Remove "D:\SD1.ID"
            End If
        End If
    End Sub
    Sub Close()
    End Sub
End Class

Class TestFolder
    Public Path
End Class

Class TestFS
    Function FileExists(path)
        If testNoDiskAccess And Left(path, 2) = "D:" Then Check False, "worker touched stalled drive"
        If path = "C:\E0\PROBER.GON" And testProbeClearAt > 0 And testClock >= testProbeClearAt Then
            testFiles(path) = "gone"
        End If
        FileExists = testFiles.Exists(path)
    End Function
    Function DriveExists(drive)
        DriveExists = testFiles.Exists(drive & "\SD1.ID") Or drive = testUasLetter
    End Function
    Function FolderExists(path)
        FolderExists = testFiles.Exists(path)
    End Function
    Function GetSpecialFolder(index)
        Set GetSpecialFolder = New TestFolder
        GetSpecialFolder.Path = "C:\WINDOWS"
    End Function
    Function OpenTextFile(path, access, OptionalCreate)
        Set OpenTextFile = New TestText
        If path = "C:\E0\UASDBG.LOG" And Not testFiles.Exists(path) Then Err.Raise 53
        If testFiles.Exists(path) Then
            OpenTextFile.Start testFiles(path), path
        Else
            OpenTextFile.Start "", path
        End If
    End Function
    Function CreateTextFile(path, overwrite)
        testFiles(path) = ""
        Set CreateTextFile = New TestText
    End Function
    Sub DeleteFile(path, force)
        testFiles.Remove path
    End Sub
    Sub CopyFile(source, path, overwrite)
        If testCopyError Then Err.Raise 70
        testFiles(path) = testFiles(source)
    End Sub
    Sub CopyFolder(source, path, overwrite)
        testFiles(path) = ""
    End Sub
End Class

Class TestProcess
    Public ExitCode, StdOut
    Property Get Status
        If testHung Then Status = 0 Else Status = 1
    End Property
    Sub Terminate()
        WScript.Echo "SELFTEST terminated helper"
    End Sub
End Class

Class TestShell
    Public CurrentDirectory
    Function AppActivate(title)
        If title <> "DebugView" Then Err.Raise 5
        If testActivateError Then Err.Raise 438, "TestShell", "AppActivate unavailable"
        AppActivate = testActive
    End Function
    Sub SendKeys(key)
        testKey = key
        If testKeyError Then Err.Raise 70, "TestShell", "SendKeys denied"
    End Sub
    Function Exec(cmd)
        Dim row, code, dev, words
        If testLaunchError Then Err.Raise 70
        testCommand = cmd
        words = Split(cmd, " ")
        dev = words(2)
        code = testRc
        row = testReceipt
        If testBefore Or testAfter Then
            code = 0
            If words(1) = "gone" And dev = testStale Then
                code = 1
                row = "STORAGE MISS " & dev & " unmap pnp=0 stable=120000 error=0"
            ElseIf words(1) = "gone" Then
                row = "UNMAPPED " & dev & " drive=" & words(3) & " elapsed=10"
            ElseIf testAfter And dev = testMissing Then
                code = 1
                row = "STORAGE MISS " & dev & " stable pnp=0 stable=120000 error=258"
            Else
                row = "READY " & dev & " pnp=0 stable=2000 drive=D"
            End If
        End If
        Set Exec = New TestProcess
        Exec.ExitCode = code
        Set Exec.StdOut = New TestText
        Exec.StdOut.Start row, ""
    End Function
    Function Run(cmd, style, wait)
        Run = 0
        If InStr(cmd, " fc /b ") Then
            testComparePaths = testComparePaths & cmd & vbCrLf
            testFiles("C:\E0\FC.TXT") = testCompare
        ElseIf InStr(cmd, "regedit.exe") Then
            If testExport <> "" Then testFiles("C:\E0\SDENUM.REG") = testExport
        ElseIf InStr(cmd, " /eject ") Then
            If testTreeRc = 1 Then testFiles("C:\E0\EJECT.OUT") = "eject refusal receipt"
            If testFiles.Exists("D:\SD1.ID") Then testFiles.Remove "D:\SD1.ID"
            If testUasLetter <> "" And InStr(cmd, "\SDUAS") And testTreeRc = 0 Then
                testFiles.Remove "D:\SDU.ID"
                If testStale <> "UAS" Then testUasLetter = ""
            End If
            Run = testTreeRc
        ElseIf InStr(cmd, " /restart ") Then
            testAfter = True
            testFiles("C:\E0\RESTART.OUT") = "restart receipt"
            Run = testTreeRc
        ElseIf InStr(cmd, "SDSTALL.BAT") Then
            If testLaunchError Then Err.Raise 70
            Check style = 1 And Not wait And Right(cmd, 2) = " D", "visible asynchronous stall console"
        ElseIf InStr(cmd, "SDPROBE.BAT") Then
            Dim probeTag, probeMode
            probeTag = Right(cmd, 1)
            Check style = 7 And Not wait, "minimised asynchronous stall probe"
            If probeTag = "D" Then
                Check InStr(cmd, "SDPROBE.BAT D ") > 0, "direct probe starts on old letter"
                probeMode = testStallDirect
            Else
                Check probeTag = "R" And InStr(cmd, "SDPROBE.BAT D ") > 0, "replug sees old letter first"
                If testProbeDelay >= 0 Then testProbeClearAt = testClock + testProbeDelay
                probeMode = "no answer"
            End If
            If probeMode <> "no answer" Then testFiles("C:\E0\PROBE" & probeTag & ".DON") = "done"
            If probeMode = "ok" Then testFiles("C:\E0\PROBE" & probeTag & ".ID") = "test media"
        ElseIf InStr(cmd, "SDPULL.BAT") Then
            testFiles("D:\UASLD000.TMP") = "load started"
        ElseIf InStr(cmd, "UASLOAD.EXE") Then
            testClock = testClock + 700
            Run = testLoadRc
            testFiles("C:\E0\LOAD9.LOG") = "UASLOAD END buf errors=0"
            testFiles("C:\E0\XPCAP.OK") = ""
        ElseIf InStr(cmd, "HUBREAD.VBS") Then
            testFiles("C:\E0\HUBS.TXT") = "hub receipt"
        End If
    End Function
    Function RegRead(key)
        If Right(key, 11) = "\NTMPDriver" Then
            RegRead = testBotImage
            Exit Function
        End If
        If testRegValue = "" Then Err.Raise 2
        RegRead = testRegValue
    End Function
    Function ExpandEnvironmentStrings(value)
        ExpandEnvironmentStrings = "C:\WINDOWS"
    End Function
End Class

Sub Check(ok, name)
    If Not ok Then
        WScript.Echo "SELFTEST failed: " & name
        WScript.Quit 1
    End If
End Sub

Sub CheckRow(row)
    Check InStr(testRows, "E0 SD " & row & vbCrLf) > 0, row
End Sub

Sub ResetFixture(system)
    Set testFiles = CreateObject("Scripting.Dictionary")
    Set fso = New TestFS
    Set sh = New TestShell
    guest = system
    testClock = 0
    testRows = ""
    testReceipt = ""
    testCompare = "FC: no differences encountered"
    testRegValue = ""
    testExport = ""
    testRc = 0
    testTreeRc = 0
    testLoadRc = 0
    testHung = False
    testLaunchError = False
    testCopyError = False
    testAutoPlug = False
    testBefore = False
    testAfter = False
    testMissing = ""
    testStale = ""
    testUasLetter = ""
    testPullReceipt = ""
    stallDevice = ""
    captureDriverLog = False
    testConsoleKey = ""
    testStallStart = "g"
    testProbeDelay = -1
    testProbeClearAt = 0
    testStallCopy = ""
    testStallDirect = "no answer"
    testStallReplug = "no answer"
    testNoDiskAccess = False
    testBotImage = ""
    testComparePaths = ""
    xpStaleLetter = False
    medium = "A:\"
    tree = "A:\RDCUTR32.EXE"
    e0data = "A:\E0DATA\"
    testFiles("A:\SDCFG.TXT") = "xhci" & vbCrLf & "1,2,3,4,5,6,8,9" & vbCrLf & "1" & vbCrLf & system
    testFiles(e0data & "SD3.BIN") = "copy fixture"
    testFiles(e0data & "FROMSTK.BIN") = "copy fixture"
    testFiles("D:\FROMSTK.BIN") = "copy fixture"
    FIRST_LIMIT = 420
    NEXT_LIMIT = 200
End Sub

Sub CheckProbeAbort(which, receipt)
    Dim host, child, row
    Set host = CreateObject("WScript.Shell")
    Set child = host.Exec("""" & WScript.FullName & """ //nologo """ & WScript.ScriptFullName & """ SELFTEST " & which)
    row = child.StdOut.ReadAll
    Do While child.Status = 0
        WScript.Sleep 10
    Loop
    Check child.ExitCode = 2 And InStr(row, receipt) > 0, "probe abort: " & which & " " & row
    If which = "hung" Then Check InStr(row, "SELFTEST terminated helper") > 0, "watchdog terminates"
End Sub

Sub RunSelfTest()
    Dim letters, devs, ids, t0, system, mode, path, scratch, pullText
    If WScript.Arguments(1) <> "run" Then
        ResetFixture "xp"
        mode = WScript.Arguments(1)
        Select Case mode
            Case "pnp"
                testRc = 2
                testReceipt = "RIG STORAGE S1 pnp pnp=120000 stable=0 error=258"
            Case "hung" testHung = True
            Case "launch" testLaunchError = True
            Case "invalid" testReceipt = "READY S1 pnp="
            Case Else WScript.Quit 1
        End Select
        Step2
        WScript.Quit 1
    End If

    ' Exercise both marker paths with a real temporary file and a short virtual limit.
    Set scratch = fso.GetSpecialFolder(2)
    path = fso.BuildPath(scratch.Path, fso.GetTempName)
    t0 = Clock()
    Check WaitMarkerGone(path, 1) And Elapsed(t0) = 0, "missing marker returns immediately"
    fso.CreateTextFile(path, False).Close
    Check Not WaitMarkerGone(path, 1) And Elapsed(t0) >= 1, "present marker reaches limit"
    DelQuiet path

    Check Not TreeRigExit(88) And TreeRigExit(89) And TreeRigExit(90), "Tree rig exit boundary"
    Check ReadyLetter("READY LOADBOT pnp=500 stable=2031 drive=D", "LOADBOT") = "D", "ready drive"
    Check ReadyLetter("READY UAS pnp=500 stable=2031 drive=D", "LOADBOT") = "", "wrong device"
    Check ReadyLetter("READY LOADBOT pnp=500 stable=2031 drive=3", "LOADBOT") = "", "invalid drive"
    Check ReadyLetter("READY S1 pnp=", "S1") = "", "short receipt"
    Check KnownDriver("USB 3 Controller (RDC)", "rdcuxhci"), "xHCI description"
    Check KnownDriver("Enhanced Host Controller (RDC)", "rdcuehci"), "EHCI description"
    Check KnownDriver("USB Attached SCSI Storage (RDC)", "rdcuas"), "UAS description"
    Check Not KnownDriver("USB 3 Controller", "rdcuxhci"), "description needs provider suffix"

    For Each system In Array("98se", "xp")
        ResetFixture system
        Check ReadCfg() And StepOn(6) And Not StepOn(7), "read " & system & " config"
        If system = "xp" Then
            Check shellExe = "cmd.exe" And family = "NT-X86", "XP config"
        Else
            Check shellExe = "command.com" And family = "98-ME", "98 SE config"
        End If
        testClock = 1
        Check Elapsed(86399) = 2, "midnight rollover"
        Check FindDrive("SD1.ID") = "", "drive missing"
        testFiles("D:\SD1.ID") = "S1"
        Check FindDrive("SD1.ID") = "D", "drive found"
        Check CandidateDriver("rdcuxhci", family), "candidate match"
        testCompare = "files differ"
        Check Not CandidateDriver("rdcuxhci", family), "candidate mismatch"
        testCompare = "FC: no differences encountered"
        Check CopyCompare("D") = "", "copy success"
        testCopyError = True
        Check InStr(CopyCompare("D"), "copy to the drive failed 3 times") = 1, "copy retries"
        testCopyError = False
        Check ReadValue("missing") = "", "absent registry value"
        Check InstanceId("USB", "SDS1", "") = "", "missing enum export"
        testExport = "[" & EnumRoot() & "USB\VID_0000\SDS1]" & "]"
        ' A malformed key must not match the fixture serial.
        Check InstanceId("USB", "SDS1", "") = "", "unmatched key"
        testExport = "[" & EnumRoot() & "USB\VID_0000\SDS1]"
        Check InstanceId("USB", "SDS1", "") = "USB\VID_0000\SDS1", "matching serial"
        testExport = "[" & EnumRoot() & "USB\VID_0000\SDUAS]"
        Check Not UasBound(), "missing UAS binding"
        testRegValue = "rdcuas"
        Check UasBound(), "candidate UAS binding"
        testExport = "[" & EnumRoot() & "USB\VID_0000\SDS1]"
        If system = "xp" Then testReceipt = "UNMAPPED S1 drive=D elapsed=10"
        Step4
        CheckRow "RESULT 4 PASS Safely Remove (RDCUTR32 /eject) of S1 on D: exit 0, drive gone"
        ReadHubs
        Check InStr(testRows, "hub receipt") > 0, "hub receipt exported"
        testFiles("C:\E0\XPRCPT.TXT") = "XPLOAD export error=1"
        ReadXpReceipts
        CheckRow "XPLOAD export error=1"
        WaitXpCapture
        CheckRow "XPLOAD export wait expired"
        Step5
        CheckRow "TREE quick NOTDONE in 900 s"
    Next

    ResetFixture "98se"
    Check WaitUp("S1", "SD1.ID", 1) = "", "98 SE mount timeout"
    Check WaitDetached("S1", "D", "SD1.ID", 1), "98 SE unplug"
    testFiles("D:\SD1.ID") = "S1"
    Check Not WaitDetached("S1", "D", "SD1.ID", 1), "98 SE marker stays"
    Call DelQuiet("D:\SD1.ID")
    testAutoPlug = True
    Step1
    CheckRow "GONE S1 0s"
    testAutoPlug = False
    StorageLoad 9, "LOADBOT", "SDB.ID", "bot-load"
    CheckRow "RESULT 9 FAIL load disk did not mount"
    testFiles("D:\SDB.ID") = "LOADBOT"
    TryCdm "D"
    CheckRow "CDM EXIT 0"

    ResetFixture "xp"
    testReceipt = "READY S1 pnp=5 stable=2010 drive=D"
    Check WaitUp("S1", "SD1.ID", 17) = "D", "XP ready"
    Check Right(testCommand, 3) = " 17", "caller limit"
    Check WaitUp("S1", "SD1.ID", 420) = "D", "XP capped ready"
    Check Right(testCommand, 4) = " 120", "120 second cap"
    testRc = 1
    testReceipt = "STORAGE MISS S1 stable pnp=0 stable=120000 error=258"
    Step2
    CheckRow "RESULT 2 FAIL S1 did not show a drive in 420 s"
    testReceipt = "STORAGE MISS UAS stable pnp=0 stable=120000 error=258"
    Step3
    CheckRow "RESULT 3 FAIL the UAS disk did not mount"
    testReceipt = "STORAGE MISS S1 unmap pnp=0 stable=120000 error=0"
    Check Not WaitDetached("S1", "D", "SD1.ID", 150) And xpStaleLetter, "XP stale mapping"

    ResetFixture "xp"
    testBefore = True
    testStale = "S1"
    Step1
    CheckRow "RESULT 1 FAIL cycle 1: S1 drive D: still there 150 s after the unplug"
    Check xpStaleLetter, "stop further plug cycles"

    devs = Array("S1")
    ids = Array("SD1.ID")
    ResetFixture "98se"
    testFiles("D:\SD1.ID") = "S1"
    testExport = "[" & EnumRoot() & "USB\VID_0000\SDS1]"
    Check RestartDisks(devs, ids, "BEFORE", letters) = "", "98 SE before restart"
    Check RestartDetach(devs, ids, letters), "98 SE restart detach"
    Check RestartDisks(devs, ids, "AFTER", letters) = " S1", "98 SE restart missing disk"
    testTreeRc = 1
    testFiles("C:\E0\EJECT.OUT") = "stale refusal"
    Check Not RestartDetach(devs, ids, letters), "98 SE restart eject refusal"
    CheckRow "EJECT TEXT 6-eject-S1 eject refusal receipt"
    CheckRow "RESULT 6 FAIL safe removal did not complete for S1 (exit 1)"
    Check InStr(testRows, "stale refusal") = 0, "ignore stale Tree output"

    ResetFixture "98se"
    testRegValue = "rdcuas.inf"
    testExport = "[" & EnumRoot() & "USB\VID_0000\SDUAS]"
    testFiles("D:\SDU.ID") = "UAS"
    testUasLetter = "D:"
    testTreeRc = 1
    Check Not CleanUasEject("D", "SDU.ID"), "load control refuses Tree veto"
    CheckRow "EJECT RC UAS 1"
    testTreeRc = 0
    testStale = "UAS"
    Check Not CleanUasEject("D", "SDU.ID"), "marker loss alone is insufficient"
    CheckRow "EJECT FAIL UAS drive D: still present"
    testFiles("D:\SDU.ID") = "UAS"
    testStale = ""
    Check CleanUasEject("D", "SDU.ID"), "load control proves drive unmap"
    CheckRow "EJECT GONE UAS D"

    ResetFixture "xp"
    testBefore = True
    testExport = "[" & EnumRoot() & "USB\VID_0000\SDS1]"
    Check RestartDisks(devs, ids, "BEFORE", letters) = "", "XP before restart"
    Check RestartDetach(devs, ids, letters), "XP restart detach"
    testBefore = False
    testRc = 1
    testReceipt = "STORAGE MISS S1 unmap pnp=0 stable=60000 error=0"
    Check Not RestartDetach(devs, ids, letters), "XP restart stale letter"
    CheckRow "RESULT 6 FAIL stale letter D after safe removal of S1"
    testAfter = True
    testMissing = "S1"
    Check RestartDisks(devs, ids, "AFTER", letters) = " S1" And letters(0) = "", "XP restart missing disk"

    ResetFixture "xp"
    leg = "xhci"
    testBefore = True
    testMissing = "UAS"
    testRegValue = "rdcuxhci"
    testExport = "[" & EnumRoot() & "PCI\VEN_0000\A]" & vbCrLf & _
                 "[" & EnumRoot() & "USB\VID_0000\SDS1]" & vbCrLf & _
                 "[" & EnumRoot() & "USB\VID_0000\SDS2]" & vbCrLf & _
                 "[" & EnumRoot() & "USB\VID_0000\SDS3]" & vbCrLf & _
                 "[" & EnumRoot() & "USB\VID_0000\SDUAS]"
    Step6
    CheckRow "RESULT 6 FAIL disks did not mount after restart: UAS"
    testAfter = False
    testMissing = ""
    Step6
    CheckRow "RESULT 6 PASS Restart Controller exit 0; all four disks mounted again"

    ResetFixture "xp"
    loadSeconds = 1800
    testLoadRc = 1
    LoadAndCompare 9, "LOADBOT", "D"
    CheckRow "RESULT 9 FAIL load tool exit 1"
    CheckRow "XPLOAD export sent"
    testLoadRc = 0
    testRows = ""
    testClock = 85700
    LoadAndCompare 9, "LOADBOT", "D"
    CheckRow "LOAD PASS END 1 700"
    CheckRow "LOAD PASS END 2 1400"
    CheckRow "LOAD PASS END 3 2100"
    Check InStr(testRows, "LOAD PASS BEGIN 4") = 0, "load stops after sufficient guest time"
    CheckRow "RESULT 9 PASS post-load copy compared"
    testBefore = True
    testStale = "LOADBOT"
    StorageLoad 9, "LOADBOT", "SDB.ID", "bot-load"
    CheckRow "RESULT 9 FAIL LOADBOT drive D: still there 150 s after the unplug"

    For Each pullText In Array("interrupted", "  InTeRrUpTeD  ", "completed")
        ResetFixture "98se"
        Check ReadCfg(), "forced removal config"
        testRegValue = "rdcuas.inf"
        testExport = "[" & EnumRoot() & "USB\VID_0000\SDUAS]"
        testFiles("D:\SDU.ID") = "UAS"
        testPullReceipt = pullText & vbCrLf
        Check ForceUasRemoval(9, "D", "SDU.ID") = (pullText <> "completed"), "forced removal receipt " & pullText
    Next

    ResetFixture "98se"
    Check ReadCfg(), "stall console config"
    testConsoleKey = "timeout"
    Check Not StallReading(3, "UAS", "D", "SDU.ID"), "console timeout aborts"
    CheckRow "RIG STALL console proof failed (timeout)"
    Check InStr(testRows, "IDLE BEGIN") = 0 And Not testFiles.Exists("C:\E0\STALL.RUN"), "withhold workload"

    ResetFixture "98se"
    Check ReadCfg(), "throttle acknowledgement config"
    testConsoleKey = "x"
    testStallStart = "timeout"
    Check Not StallReading(3, "UAS", "D", "SDU.ID"), "CHOICE timeout aborts"
    CheckRow "RIG STALL throttle acknowledgement timed out"
    CheckRow "ASK UNSTALL UAS"
    Check InStr(testRows, "STALL LOAD BEGIN") = 0 And InStr(testRows, "STALL OUTCOME") = 0, "no workload after timeout"

    ResetFixture "98se"
    Check ReadCfg(), "stall launch failure config"
    testLaunchError = True
    Check Not StallReading(3, "UAS", "D", "SDU.ID"), "console launch error aborts"
    CheckRow "RIG STALL console launch failed 70"
    Check InStr(testRows, "IDLE BEGIN") = 0, "no workload after launch error"

    ResetFixture "98se"
    Check ReadCfg(), "stall direct probe config"
    testConsoleKey = "x"
    testStallCopy = "failed"
    testStallDirect = "ok"
    captureDriverLog = True
    stallDevice = "UAS"
    testFiles("C:\E0\UASDBG.LOG") = "00000011" & vbTab & "13.63626766" & vbTab & "rdcumsis: unit 0: IOP answered 1e"
    testNoDiskAccess = True
    Check Not StallReading(3, "UAS", "D", "SDU.ID"), "direct recovery does not pass a failed read"
    CheckRow "STALL CONSOLE KEY x"
    CheckRow "STALL IDLE BEGIN"
    CheckRow "STALL IDLE END"
    CheckRow "ASK STALL LOOK"
    CheckRow "ASK UNSTALL UAS"
    CheckRow "STALL OUTCOME failed"
    CheckRow "STALL PROBE direct ok 0s"
    CheckRow "RESULT 3 FAIL stalled copy failed"
    Check InStr(testRows, "ASK UNPLUG") = 0, "direct recovery leaves disk attached"
    CheckRow "STALL RELEASE KEY u"
    Check testClock = 196, "probe starts after the release key"
    ReadDriverLog
    CheckRow "UAS DRIVER LOG 00000030" & vbTab & "210.0" & vbTab & "rdcumsis: IOP 166 callback IOR/SRB 1e00"
    CheckRow "UAS DRIVER LOG 00000011" & vbTab & "13.63626766" & vbTab & "rdcumsis: unit 0: IOP answered 1e"
    CheckRow "UAS DRIVER LOG 00000025" & vbTab & "19.63626766" & vbTab & "rdcumsis: unit 0: IOP answered 1e"

    ResetFixture "98se"
    testFiles("A:\SDCFG.TXT") = testFiles("A:\SDCFG.TXT") & vbCrLf & "candidate" & vbCrLf & "stall-bot"
    Check ReadCfg() And stallDevice = "BOTSTALL", "BOT config"
    testConsoleKey = "x"
    testStallReplug = "ok"
    testProbeDelay = 24
    testNoDiskAccess = True
    Check Not StallReading(3, "BOTSTALL", "D", "SDB.ID"), "replug recovery does not pass a timed-out read"
    CheckRow "ASK STALL BOTSTALL"
    CheckRow "STALL OUTCOME timeout"
    CheckRow "STALL PROBE direct no answer 90s"
    CheckRow "ASK UNPLUG BOTSTALL"
    CheckRow "STALL PROBE old marker gone"
    CheckRow "ASK PLUG BOTSTALL"
    CheckRow "STALL PROBE marker returned"
    CheckRow "STALL PROBE replug ok 0s"
    Check InStr(testRows, "STALL PROBE old marker gone") < InStr(testRows, "ASK PLUG BOTSTALL"), "stale marker clears before plug"
    CheckRow "RESULT 3 FAIL stalled copy timeout"
    Check testClock = 680, "400 s release wait and bounded direct probe before delayed replug"
    Check InStr(testRows, "STALL PROBE direct") < InStr(testRows, "ASK UNPLUG"), "probe precedes unplug"

    ResetFixture "98se"
    Check ReadCfg(), "stale probe config"
    testStallReplug = "ok"
    testProbeDelay = -1
    Check Not StallProbe("replug", "D", "SDSTALL.ID", "BOTSTALL"), "stale letter does not pass the replug probe"
    CheckRow "STALL PROBE old marker not cleared"
    Check InStr(testRows, "ASK PLUG") = 0 And testClock = 90, "bounded wait withholds plug"

    ResetFixture "98se"
    Check ReadCfg(), "stall direct compare config"
    testConsoleKey = "x"
    testStallCopy = "complete"
    testFiles("D:\SDU.ID") = "UAS"
    Check StallReading(3, "UAS", "D", "SDU.ID"), "successful read compares directly"
    CheckRow "COMPARE STALL 3145728 2097152 OK"
    CheckRow "STALL RECOVERY BEGIN"
    CheckRow "STALL RELEASE KEY u"
    Check InStr(testRows, "STALL RELEASE KEY u") < InStr(testRows, "STALL RECOVERY BEGIN"), "release precedes recovery"
    Check testClock = 46, "early copy resumes as soon as the host acknowledges"
    CheckRow "STALL RECOVERY END"
    Check InStr(testRows, "STALL RECOVERY BEGIN") < InStr(testRows, "COMPARE STALL"), "recovery begins before compare"
    Check InStr(testRows, "COMPARE STALL") < InStr(testRows, "STALL RECOVERY END"), "recovery ends after compare"
    CheckRow "STALL RECOVERED direct"
    Check InStr(testRows, "STALL PROBE") = 0 And InStr(testRows, "ASK UNPLUG") = 0, "success uses direct compare"

    ResetFixture "98se"
    Check ReadCfg(), "BOT binding config"
    Check BotStallBinding() = "RIG STALL BOT fixture did not enumerate", "missing fixture is a rig error"
    testRegValue = "USB\0003"
    testExport = "[" & EnumRoot() & "USB\VID_0000\SDBOTSTALL]"
    Check BotStallBinding() = "RIG STALL BOT fixture binding unreadable", "unknown driver is a rig error"
    testBotImage = "USBSTOR.SYS"
    Check BotStallBinding() = "RESULT 3 FAIL BOT bound to usbstor.sys", "different binding fails"
    CheckRow "BOT DRIVER usbstor.sys USB\VID_0000\SDBOTSTALL"
    testBotImage = "RDCUMSC.SYS"
    testCompare = "files differ"
    Check BotStallBinding() = "RESULT 3 FAIL BOT candidate rdcumsc.sys differs from package", "candidate SYS must match"
    testCompare = "FC: no differences encountered"
    Check BotStallBinding() = "", "candidate BOT binding"
    CheckRow "BOT BOUND rdcumsc USB\VID_0000\SDBOTSTALL"
    CheckRow "BOT BRIDGE MATCH rdcumsio.pdr"
    Check InStr(testComparePaths, "PKG\98-ME\RDCUMSC.SYS C:\WINDOWS\SYSTEM32\DRIVERS\RDCUMSC.SYS") > 0, "SYS bytes"
    Check InStr(testComparePaths, "PKG\98-ME\RDCUMSIO.PDR C:\WINDOWS\SYSTEM\IOSUBSYS\RDCUMSIO.PDR") > 0, "PDR bytes"

    ResetFixture "98se"
    testKey = ""
    testActive = False
    testActivateError = True
    testKeyError = False
    Check Not SendWindowKey("DebugView", "%{F4}", "LOG CLOSE ERROR"), "unsupported activation"
    CheckRow "LOG CLOSE ERROR AppActivate DebugView 438 AppActivate unavailable"
    testActivateError = False
    Check Not SendWindowKey("DebugView", "%{F4}", "LOG CLOSE ERROR"), "window not activated"
    CheckRow "LOG CLOSE ERROR AppActivate DebugView returned False"
    Check testKey = "", "failed activation leaves keyboard alone"
    testActive = True
    testKeyError = True
    Check Not SendWindowKey("DebugView", "%{F4}", "LOG CLOSE ERROR"), "send failure"
    CheckRow "LOG CLOSE ERROR SendKeys DebugView 70 SendKeys denied"
    testKeyError = False
    Check SendWindowKey("DebugView", "%{F4}", "LOG CLOSE ERROR"), "close DebugView"
    Check testKey = "%{F4}", "DebugView close key"

    ResetFixture "98se"
    captureDriverLog = True
    stallDevice = "BOTSTALL"
    testActive = False
    testFiles("C:\E0\UASDBG.LOG") = "rdcuxhci: reset" & vbCrLf & "RDCUMSC: reset" & vbCrLf & _
                                    "rdcumsis: unit 0: IOS timeout" & vbCrLf & "unrelated debug"
    ReadDriverLog
    CheckRow "UAS DRIVER LOG rdcuxhci: reset"
    CheckRow "UAS DRIVER LOG RDCUMSC: reset"
    CheckRow "UAS DRIVER LOG rdcumsis: unit 0: IOS timeout"
    Check InStr(testRows, "unrelated debug") = 0, "driver log filter"

    CheckProbeAbort "pnp", "RIG STORAGE S1 pnp pnp=120000 stable=0 error=258"
    CheckProbeAbort "hung", "RIG STORAGE S1 ready guest watchdog expired"
    CheckProbeAbort "launch", "RIG STORAGE S1 ready launch error="
    CheckProbeAbort "invalid", "RIG STORAGE S1 ready helper exit=0 or invalid receipt"
    WScript.Echo "SDRUN SELFTEST passed"
End Sub
