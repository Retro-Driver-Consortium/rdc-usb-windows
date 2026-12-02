' XISO.VBS wave leg - stop an active XP audio stream after the host arms.
Option Explicit
Dim player, shell, i
Set player = CreateObject("WMPlayer.OCX")
player.settings.volume = 100
player.URL = WScript.Arguments(0)
player.controls.play
For i = 1 To 40
    If player.playState = 3 Then Exit For
    WScript.Sleep 250
Next
If player.playState <> 3 Then WScript.Quit 2
WScript.Sleep 3000
Set shell = CreateObject("WScript.Shell")
If shell.Run("cmd /d /c echo E0 WANT xsim arm " & WScript.Arguments(1) & ">COM1", 0, True) <> 0 Then WScript.Quit 4
WScript.Sleep 5000
If player.playState <> 3 Then WScript.Quit 3
' Ending this process while its stream plays has the audio driver abort the pipe with TDs still queued
' (a graceful stop lets the ring run dry, so a Stop Endpoint then finds it empty: r10 trace, 12 refusals).
Dim svc, proc, killed
killed = False
On Error Resume Next
Set svc = GetObject("winmgmts:\\.\root\cimv2")
If Err.Number = 0 Then
    For Each proc In svc.ExecQuery("select * from Win32_Process where name='cscript.exe'")
        If InStr(1, proc.CommandLine, "XISO", 1) > 0 Then
            proc.Terminate 0
            killed = True
        End If
    Next
End If
On Error GoTo 0
WScript.Sleep 3000
' Still here: the process was not ended, so this reading would be a graceful stop. A fixture error, not a reading.
WScript.Quit 5
