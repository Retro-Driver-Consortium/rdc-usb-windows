' MPLAY.VBS file seconds - Windows 2000 to 10: the audio leg's player
' (tests/guests/matrix/README.md, "The legs"). Plays the file once on the
' default output with Windows Media Player's control (WMPlayer.OCX) and
' waits for its end, at most seconds + 30 s; where the control cannot be
' made, with Sound Recorder (sndrec32 /play /close). Says which, and how
' it ended, on its output. Exit 0 played (or started), 2 no player.
Option Explicit
Dim f, secs, p, n, st, sh, r, played
On Error Resume Next
f = WScript.Arguments(0)
secs = CInt(WScript.Arguments(1))
Set p = CreateObject("WMPlayer.OCX")
If Err.Number = 0 Then
    p.settings.volume = 100
    p.URL = f
    p.controls.play
    n = 0
    played = 0
    st = p.playState
    ' playState: 1 stopped, 3 playing, 8 media ended, 10 ready. Ready also
    ' comes before the play has started, so it ends the wait only after
    ' playing has been seen.
    Do While n < (secs + 30) * 2
        WScript.Sleep 500
        n = n + 1
        st = p.playState
        If st = 3 Then played = played + 1
        If played > 0 And (st = 1 Or st = 8 Or st = 10) Then Exit Do
    Loop
    WScript.Echo "wmplayer playState " & st & " after " & (n / 2) & " s, playing seen for " & (played / 2) & " s, error " & Err.Number
    p.close
    WScript.Quit 0
End If
Err.Clear
Set sh = CreateObject("WScript.Shell")
r = sh.Run("sndrec32.exe /play /close """ & f & """", 0, True)
If Err.Number = 0 Then
    WScript.Echo "sndrec32 exit " & r
    WScript.Quit 0
End If
WScript.Echo "no player: error " & Err.Number & " " & Err.Description
WScript.Quit 2
