Option Explicit
' Compare the native registry readback to the staged certificate.
Const HIVE = "[HKEY_LOCAL_MACHINE\"
Const STORES = "SOFTWARE\Microsoft\SystemCertificates\"
Const BLOB_LINE = """Blob""=hex:"
Dim source, store, key, expected, shell, blob, readError

If WScript.Arguments.Count < 2 Or WScript.Arguments.Count > 3 Then WScript.Quit 1
store = WScript.Arguments(1)
If store <> "Root" And store <> "TrustedPublisher" Then WScript.Quit 1
Set source = CreateObject("Scripting.FileSystemObject").OpenTextFile(WScript.Arguments(0))
expected = StagedBlob(source, HIVE & STORES & store & "\Certificates\", key)
source.Close
If Len(expected) = 0 Then
    WScript.Echo store & " certificate Blob missing or malformed in staged file."
    WScript.Quit 1
End If
If WScript.Arguments.Count = 3 Then
    If WScript.Arguments(2) <> "/parse" Then WScript.Quit 1
    WScript.Echo key
    WScript.Echo expected
    WScript.Quit 0
End If

Set shell = CreateObject("WScript.Shell")
On Error Resume Next
blob = shell.RegRead(key)
readError = Err.Number
On Error GoTo 0
If readError = 0 Then
    If BlobMatches(blob, expected) Then
        WScript.Echo store & " certificate Blob matches staged file."
        WScript.Quit 0
    End If
End If
WScript.Echo store & " certificate Blob missing, unreadable or different from staged file."
WScript.Quit 1

Function StagedBlob(source, prefix, ByRef key)
    Dim line, thumbprint, pattern, encoded
    Set pattern = New RegExp
    Do Until source.AtEndOfStream
        line = source.ReadLine
        If Left(line, Len(prefix)) = prefix Then
            thumbprint = Mid(line, Len(prefix) + 1)
            pattern.Pattern = "^[0-9A-F]{40}\]$"
            If Not pattern.Test(thumbprint) Then Exit Function
            key = "HKLM\" & Mid(line, Len(HIVE) + 1, Len(line) - Len(HIVE) - 1) & "\Blob"
            If source.AtEndOfStream Then Exit Function
            line = source.ReadLine
            If Left(line, Len(BLOB_LINE)) <> BLOB_LINE Then Exit Function
            line = Mid(line, Len(BLOB_LINE) + 1)
            Do While Right(line, 1) = "\"
                encoded = encoded & Left(line, Len(line) - 1)
                If source.AtEndOfStream Then Exit Function
                line = Trim(source.ReadLine)
            Loop
            encoded = encoded & line
            pattern.Pattern = "^([0-9A-Fa-f]{2},)*[0-9A-Fa-f]{2}$"
            If pattern.Test(encoded) Then StagedBlob = LCase(Replace(encoded, ",", ""))
            Exit Function
        End If
    Loop
End Function

Function BlobMatches(blob, expected)
    Dim lower, i, byteIndex
    BlobMatches = False
    If Not IsArray(blob) Then Exit Function
    lower = LBound(blob)
    If UBound(blob) - lower + 1 <> Len(expected) \ 2 Then Exit Function
    For i = lower To UBound(blob)
        byteIndex = 2 * (i - lower) + 1
        If blob(i) <> CInt("&H" & Mid(expected, byteIndex, 2)) Then Exit Function
    Next
    BlobMatches = True
End Function
