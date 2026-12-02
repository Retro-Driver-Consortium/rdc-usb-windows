@echo off
rem build_probe.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <output folder>
setlocal
if "%~3"=="" exit /b 2
set "VC=%~f1"
set "WDK=%~f2"
set "OUT=%~f3"
if not exist "%OUT%\" (
    md "%OUT%"
    if errorlevel 1 exit /b 2
)
setlocal
set "PATH=%VC%\VC98\BIN;%VC%\Common\MSDev98\Bin;%PATH%"
set "INCLUDE=%VC%\VC98\INCLUDE"
set "LIB=%VC%\VC98\LIB"
cl /nologo /W3 /WX /O1 /MT /Fo"%OUT%\upg86.obj" /Fe"%OUT%\upg86.exe" "%~dp0guest\probe.c" setupapi.lib advapi32.lib kernel32.lib user32.lib gdi32.lib
if errorlevel 1 exit /b 1
endlocal
set "PATH=%WDK%\bin\x86\amd64;%WDK%\bin\x86;%PATH%"
set "INCLUDE=%WDK%\inc\api;%WDK%\inc\crt"
set "LIB=%WDK%\lib\win7\amd64;%WDK%\lib\Crt\amd64"
cl /nologo /W3 /WX /O1 /MT /D_CRT_SECURE_NO_WARNINGS /Fo"%OUT%\upg64.obj" /Fe"%OUT%\upg64.exe" "%~dp0guest\probe.c" setupapi.lib advapi32.lib kernel32.lib user32.lib gdi32.lib shell32.lib
exit /b %ERRORLEVEL%
