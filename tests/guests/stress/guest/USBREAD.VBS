' Runs the candidate's console Setup and leaves its own install log.
Option Explicit
Dim fso, sh, medium, cfg, guest, family, switches
If WScript.Arguments.Count = 1 Then
    If UCase(WScript.Arguments(0)) = "SELFTEST" Then WScript.Quit 0
End If
Set fso = CreateObject("Scripting.FileSystemObject")
Set sh = CreateObject("WScript.Shell")
medium = WScript.Arguments(1) & ":\"
Set cfg = fso.OpenTextFile(medium & "USB.CFG")
guest = cfg.ReadLine
family = cfg.ReadLine
switches = cfg.ReadLine
cfg.Close
WScript.Quit sh.Run("""" & medium & "PKG\TOOLS\RDCUINST\RDCUINST.EXE"" " & switches, 0, True)
