' RELEV.VBS - runs the program named first, with the arguments after it,
' elevated through the shell's "runas" verb, which raises the consent
' prompt the host answers (run_rdcu.py --elevate vbs). For Windows 10 x86,
' where PowerShell's Start-Process -Verb RunAs takes minutes to start under
' TCG (tests/guests/rdcu-nt/README.md).
Option Explicit
Dim a, args, i
Set a = WScript.Arguments
If a.Count < 1 Then WScript.Quit 2
args = ""
For i = 1 To a.Count - 1
    args = args & " " & a(i)
Next
CreateObject("Shell.Application").ShellExecute a(0), Trim(args), "", "runas", 1
WScript.Quit 0
