' SFWATCH.VBS - start the measured batch and relay the first settle's
' terminal log line while Setup still runs. Only this process uses COM1
' until the launcher returns.
Option Explicit
Dim files, shell, command, phase, lines, i, line, outcome, finished
Set files = CreateObject("Scripting.FileSystemObject")
Set shell = CreateObject("WScript.Shell")
command = shell.ExpandEnvironmentStrings("%COMSPEC%") & " /c "
shell.Run command & WScript.Arguments(0) & " " & WScript.Arguments(1), 0, False
phase = ""
Do
    ' Read the exit marker before scanning the log. When the batch has
    ' finished, the log scan must see its last lines before we return.
    finished = ReadFile("C:\E0\TEST.RC") <> ""
    If phase = "" Then
        lines = Split(ReadFile("C:\E0\TEST.LOG"), vbLf)
        For i = 0 To UBound(lines) - 1
            line = lines(i)
            outcome = ""
            If InStr(line, "[settle unsteady after ") > 0 Then outcome = "unsteady"
            If InStr(line, "[settled after ") > 0 Then outcome = "settled"
            If outcome <> "" And InStr(line, "]") > 0 Then
                phase = outcome
                WScript.Echo "E0 FIRST " & phase
                Exit For
            End If
        Next
    End If
    If finished Then Exit Do
    WScript.Sleep 200
Loop

Function ReadFile(path)
    Dim stream
    ReadFile = ""
    On Error Resume Next
    Set stream = files.OpenTextFile(path, 1)
    If Err.Number <> 0 Then Exit Function
    ReadFile = stream.ReadAll
    stream.Close
End Function
