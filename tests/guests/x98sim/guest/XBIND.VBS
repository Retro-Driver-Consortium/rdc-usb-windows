Option Explicit
' Check the QEMU PCI devnode and its immediate RDC root hub on Windows 98 SE.
Const pci = "PCI\VEN_1B36&DEV_000D"
Const hub = "USB\RDCUXHCI_ROOT_HUB\"
Const enumKey = "HKLM\Enum\"
Const classKey = "HKLM\System\CurrentControlSet\Services\Class\"
Const dnStarted = &H8
Const dnHasProblem = &H400

Dim fs, sh, tree, out, node, stack(63), depth, id, parent
Dim driver, inf, section, matches, ready
Set fs = CreateObject("Scripting.FileSystemObject")
Set sh = CreateObject("WScript.Shell")
Set tree = fs.OpenTextFile(WScript.Arguments(0), 1)
Set out = fs.CreateTextFile(WScript.Arguments(1), True)
matches = 0
ready = False
Do Until tree.AtEndOfStream
    node = Split(tree.ReadLine, "|")
    If UBound(node) >= 4 Then
        depth = CInt(Trim(node(0)))
        If depth >= 0 And depth <= UBound(stack) Then
            id = UCase(Trim(node(3)))
            stack(depth) = ""
            If Started(Trim(node(1)), Trim(node(2))) Then stack(depth) = id
            If Left(id, Len(pci)) = pci Then
                matches = matches + 1
                driver = RegValue(enumKey & id & "\Driver")
                inf = ""
                section = ""
                If driver <> "" Then
                    inf = RegValue(classKey & driver & "\InfPath")
                    section = RegValue(classKey & driver & "\InfSection")
                End If
                out.WriteLine id
                out.WriteLine "Driver=" & driver & " InfPath=" & inf & " InfSection=" & section
                out.WriteLine "HardwareID=" & RegValue(enumKey & id & "\HardwareID")
                out.WriteLine "LocationInformation=" & RegValue(enumKey & id & "\LocationInformation")
                If driver <> "" Then
                    driver = RegValue(classKey & driver & "\NTMPDriver")
                    out.WriteLine "NTMPDriver=" & driver
                    If LCase(Trim(driver)) <> "rdcuxhci.sys" Or inf = "" Then stack(depth) = ""
                Else
                    stack(depth) = ""
                End If
            End If
            If Left(stack(depth), Len(hub)) = hub And depth > 0 Then
                parent = stack(depth - 1)
                If Left(parent, Len(pci)) = pci Then
                    out.WriteLine "Root hub=" & id & " Parent=" & parent
                    ready = True
                End If
            End If
        End If
    End If
Loop
If matches = 1 And ready Then out.WriteLine "RDC xHCI binding verified"
out.Close
tree.Close

Function Started(status, problem)
    Started = False
    If Left(status, 7) <> "status=" Or problem <> "problem=0" Then Exit Function
    Dim flags
    flags = CLng("&H" & Mid(status, 8))
    Started = (flags And dnStarted) <> 0 And (flags And dnHasProblem) = 0
End Function

Function RegValue(path)
    Dim value
    On Error Resume Next
    value = sh.RegRead(path)
    If Err.Number <> 0 Then value = ""
    On Error GoTo 0
    If IsArray(value) Then value = Join(value, ",")
    RegValue = value
End Function
