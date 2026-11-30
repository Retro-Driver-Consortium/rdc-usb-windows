' M9AUDIO.VBS work ks phase - report what Windows still owes
' before the test audio fixture is ready.
Option Explicit
Const AudioPrefix = "USB\VID_46F4&PID_0002&MI_00\"
Dim fso, tree, output, fields, id, audio, sysaudio, pending, work
Set fso = CreateObject("Scripting.FileSystemObject")
work = WScript.Arguments(0)
Set tree = fso.OpenTextFile(fso.BuildPath(work, "AUDTREE.TXT"))
audio = False
sysaudio = False
Do Until tree.AtEndOfStream
    fields = Split(tree.ReadLine, " | ")
    If UBound(fields) = 4 Then
        id = UCase(fields(3))
        If Left(id, Len(AudioPrefix)) = AudioPrefix Then
            audio = Started(fields)
        ElseIf id = "SW\{A7C7A5B0-5AF3-11D1-9CED-00A024BF0407}\{9B365890-165F-11D0-A195-0020AFD156E4}" Then
            sysaudio = Started(fields)
        End If
    End If
Loop
tree.Close
pending = ""
If Not fso.FileExists(WScript.Arguments(1)) Then pending = pending & " KS.SYS absent;"
If Not audio Then pending = pending & " USB audio not started;"
If Not sysaudio Then pending = pending & " SysAudio not started;"
If Len(pending) = 0 Then
    Set output = fso.CreateTextFile(fso.BuildPath(work, "AUDREADY.ON"), True)
Else
    Set output = fso.CreateTextFile(fso.BuildPath(work, "AUDSTAT.TXT"), True)
    output.WriteLine "E0 NOTE audio-setup " & WScript.Arguments(2) & " pending" & Left(pending, Len(pending) - 1)
End If
output.Close

Function Started(fields)
    Started = False
    If fields(2) = "problem=0" And Len(fields(1)) = 15 Then
        ' DN_STARTED is bit 3, in the last digit of the hexadecimal status.
        Started = InStr("89ABCDEF", UCase(Right(fields(1), 1))) > 0
    End If
End Function
