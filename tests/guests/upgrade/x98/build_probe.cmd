@echo off
rem build_probe.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <output folder>
setlocal
if "%~3"=="" exit /b 2
set "VC=%~f1"
set "WDK=%~f2"
set "OUT=%~f3"
if not exist "%VC%\VC98\BIN\CL.EXE" exit /b 2
if not exist "%WDK%\bin\x86\amd64\cl.exe" exit /b 2
if not exist "%OUT%" md "%OUT%"
setlocal
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /W4 /WX /O1 /MT /Fo"%OUT%\probe86.obj" /Fe"%OUT%\probe86.exe" "%~dp0probe.c" advapi32.lib kernel32.lib user32.lib
if errorlevel 1 exit /b 1
cl /nologo /W4 /WX /O1 /MT /DX98_WORKER /Fo"%OUT%\work86.obj" /Fe"%OUT%\work86.exe" "%~dp0probe.c" advapi32.lib kernel32.lib user32.lib
if errorlevel 1 exit /b 1
cl /nologo /W4 /WX /O1 /MT /Fo"%OUT%\xpsign.obj" /Fe"%OUT%\xpsign.exe" "%~dp0xpsign.c" kernel32.lib user32.lib
if errorlevel 1 exit /b 1
cl /nologo /W4 /WX /O1 /MT /Fo"%OUT%\x98hb.obj" /Fe"%OUT%\x98hb.exe" "%~dp0x98hb.c" user32.lib /link /subsystem:windows,4.0 /incremental:no
if errorlevel 1 exit /b 1
cl /nologo /W4 /WX /O1 /MT /Fo"%OUT%\x98tree.obj" /Fe"%OUT%\x98tree.exe" "%~dp0tree_eject.c" user32.lib kernel32.lib
if errorlevel 1 exit /b 1
cl /nologo /W4 /WX /O1 /MT /Fo"%OUT%\tree-test.obj" /Fe"%OUT%\tree-test.exe" "%~dp0test_tree_eject.c" user32.lib kernel32.lib
if errorlevel 1 exit /b 1
"%OUT%\tree-test.exe"
if errorlevel 1 exit /b 1
cl /nologo /W4 /WX /O1 /MT /Fo"%OUT%\bootstrap-test.obj" /Fe"%OUT%\bootstrap-test.exe" "%~dp0test_bootstrap.c" advapi32.lib kernel32.lib user32.lib
if errorlevel 1 exit /b 1
"%OUT%\bootstrap-test.exe"
if errorlevel 1 exit /b 1
"%OUT%\xpsign.exe" --selftest
if errorlevel 1 exit /b 1
"%OUT%\xpsign.exe" --selftest "%~dp0fixtures\xp-audio-present.txt"
if errorlevel 1 exit /b 1
"%OUT%\xpsign.exe" --selftest "%~dp0fixtures\xp-audio-late.txt"
if errorlevel 1 exit /b 1
"%OUT%\xpsign.exe" --selftest "%~dp0fixtures\xp-audio-other-pid.txt"
if not "%ERRORLEVEL%"=="1" exit /b 1
endlocal
set "PATH=%WDK%\bin\x86\amd64;%WDK%\bin\x86;%PATH%"
set "INCLUDE=%WDK%\inc\api;%WDK%\inc\crt"
set "LIB=%WDK%\lib\win7\amd64;%WDK%\lib\Crt\amd64"
cl /nologo /W4 /WX /O1 /MT /D_CRT_SECURE_NO_WARNINGS /Fo"%OUT%\probe64.obj" /Fe"%OUT%\probe64.exe" "%~dp0probe.c" advapi32.lib kernel32.lib user32.lib shell32.lib
if errorlevel 1 exit /b 1
cl /nologo /W4 /WX /O1 /MT /D_CRT_SECURE_NO_WARNINGS /DX98_WORKER /Fo"%OUT%\work64.obj" /Fe"%OUT%\work64.exe" "%~dp0probe.c" advapi32.lib kernel32.lib user32.lib shell32.lib
if errorlevel 1 exit /b 1
cl /nologo /W4 /WX /O1 /MT /D_CRT_SECURE_NO_WARNINGS /Fo"%OUT%\x98tree64.obj" /Fe"%OUT%\x98tree64.exe" "%~dp0tree_eject.c" user32.lib kernel32.lib
exit /b %ERRORLEVEL%
