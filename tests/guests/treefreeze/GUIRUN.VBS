' GUIRUN.VBS <medium letter> - lane treefreeze, Windows 98 SE.
' Started by SDRUN.VBS, which the stall120 rig2 helper E0HELP runs as its
' stress workload (E0STRESS.FLG). Every marker goes to the helper's single
' ordered journal C:\E0\SDM.TXT; GUIEJ.EXE appends to the same journal while
' this script waits for it, so there is one writer at a time.
Option Explicit
Dim fso, sh, medium, cfg, disk, target, model, serial, operation, hold, phase
Dim started, letter, marker, cmd, rc, logPath, tree
Dim disk2, row2, serial2, marker2, letter2, leg, run, ident, cliS2, cliS3
Set fso = CreateObject("Scripting.FileSystemObject")
Set sh = CreateObject("WScript.Shell")
medium = WScript.Arguments(0) & ":\"
logPath = "C:\E0\SDM.TXT"
Set cfg = fso.OpenTextFile(medium & "GUICFG.TXT", 1)
disk = cfg.ReadLine
target = cfg.ReadLine
model = cfg.ReadLine
serial = cfg.ReadLine
operation = cfg.ReadLine
hold = cfg.ReadLine
phase = cfg.ReadLine
' The job identity (leg, run id) and leg D's second disk ("-" when none).
leg = cfg.ReadLine
run = cfg.ReadLine
disk2 = cfg.ReadLine
row2 = cfg.ReadLine
serial2 = cfg.ReadLine
cfg.Close
If disk2 = "-" Then disk2 = ""
' Leg E (operation "cli"): lines 10-11 are the serials of S2 and S3.
If operation = "cli" Then
    cliS2 = disk2
    cliS3 = row2
    disk2 = ""
End If
ident = "leg=" & leg & " run=" & run & " transport=" & disk & " serial=" & serial
marker = UCase(disk) & ".TAG"
marker2 = UCase(disk2) & ".TAG"

Sub Say(text)
    Dim stream, tries
    On Error Resume Next
    For tries = 1 To 80
        Err.Clear
        Set stream = fso.OpenTextFile(logPath, 8, True)
        If Err.Number = 0 Then
            stream.WriteLine "E0 GUIEJ " & text
            stream.Close
            If Err.Number = 0 Then Exit Sub
        End If
        Pause 0.025
    Next
    WScript.Quit 10
End Sub

Function Elapsed(t0)
    Elapsed = Timer - t0
    If Elapsed < 0 Then Elapsed = Elapsed + 86400
End Function

Sub Pause(seconds)
    Dim t0
    t0 = Timer
    ' Shake3 uses CHOICE on the 98 SE host. Use Timer for sub-second waits.
    If seconds >= 1 Then
        sh.Run "command.com /c choice /c:x /t:x," & Int(seconds) & " /n >nul", 0, True
    End If
    Do While Elapsed(t0) < seconds
    Loop
End Sub

Function Mounted()
    Mounted = MountedTag(marker)
End Function

Function MountedTag(tag)
    Dim i
    MountedTag = ""
    For i = 68 To 90
        If fso.FileExists(Chr(i) & ":\" & tag) Then
            If MountedTag <> "" Then
                MountedTag = "ambiguous"
                Exit Function
            End If
            MountedTag = Chr(i)
        End If
    Next
End Function

' Leg C source phase (prepared, run later): xHCI98 3.6.0.0 console install,
' as lane x98upg's rig runs it (RIG-REPORT.txt "Commands and evidence").
If phase = "source-install" Then
    cmd = medium & "X98\INSTALL.BAT /console /yes /nopause /log C:\X98INST.LOG"
    Say "UPGRADE_SOURCE_START"
    rc = sh.Run(cmd, 1, True)
    Say "UPGRADE_SOURCE_EXIT " & rc
    WScript.Quit rc
End If

Say "ATTACH " & phase & " " & ident
started = Timer
Do
    letter = Mounted()
    If Len(letter) > 0 Or Elapsed(started) >= 550 Then Exit Do
    Pause 1
Loop
If Len(letter) <> 1 Then
    Say "NO_DRIVE " & letter
    WScript.Quit 11
End If
Pause 5.5
If Mounted() <> letter Then
    Say "NO_DRIVE after settle"
    WScript.Quit 11
End If
Say "MOUNTED " & letter & ":"
If Len(disk2) > 0 Then
    started = Timer
    Do
        letter2 = MountedTag(marker2)
        If Len(letter2) > 0 Or Elapsed(started) >= 300 Then Exit Do
        Pause 1
    Loop
    If Len(letter2) <> 1 Then
        Say "NO_DRIVE2 " & letter2
        WScript.Quit 11
    End If
    Say "MOUNTED2 " & letter2 & ":"
End If

' Leg C upgrade phase: the owner of the disk devnode before the upgrade
' (GUIEJ inventory: Enum walk plus CONFIGMG), then the candidate's wizard
' unattended, as lane x98upg runs it on 98 SE.
If phase = "upgrade" Then
    rc = sh.Run(medium & "GUIEJ.EXE inventory " & serial, 7, True)
    Say "UPGRADE_SOURCE_INVENTORY " & rc
    If rc <> 0 Then WScript.Quit rc
    cmd = medium & "PKG\TOOLS\RDCUINST\RDCUWIZ.EXE /unattended /upgrade"
    Say "UPGRADE_START"
    rc = sh.Run(cmd, 1, True)
    Say "UPGRADE_EXIT " & rc
    WScript.Quit rc
End If

' The installer records its tool folder (src/installer/rdcu_inst_core.h,
' INST_DIR_KEY Software\RdcUsb, value InstallDir); leg A installs with
' /to C:\USBTEST, the fallback.
tree = ""
On Error Resume Next
tree = sh.RegRead("HKLM\Software\RdcUsb\InstallDir")
On Error GoTo 0
If Len(tree) = 0 Then tree = "C:\USBTEST"
If Right(tree, 1) <> "\" Then tree = tree & "\"
tree = tree & "RDCUTR32.EXE"
If InStr(tree, " ") > 0 Or Not fso.FileExists(tree) Then
    Say "ERROR no usable Tree path: " & tree
    WScript.Quit 12
End If
Say "TREE_PATH " & tree
cmd = medium & "GUIEJ.EXE " & tree & " target=" & target & " " & letter & ": """ & _
    model & """ " & serial & " " & operation & " " & hold & " " & leg & " " & run & " " & disk
If Len(disk2) > 0 Then cmd = cmd & " " & row2 & " " & letter2 & ": " & serial2 & " " & disk2
If operation = "cli" Then
    cmd = medium & "GUIEJ.EXE " & tree & " cli " & leg & " " & run & " " & serial & " " & cliS2 & " " & _
        cliS3 & " " & letter & ":"
End If
Say "HELPER"
rc = sh.Run(cmd, 7, True)
If rc <> 0 Then Say "WORKER_EXIT " & rc
WScript.Quit rc
