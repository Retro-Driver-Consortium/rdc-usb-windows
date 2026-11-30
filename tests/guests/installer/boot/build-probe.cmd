@echo off
rem Build the native state reader for the Windows 2000, XP and Server 2003 guests.
setlocal
if "%~2"=="" (
    echo Usage: build-probe.cmd kit-folder output-folder [x86^|amd64]
    exit /b 1
)
set "KIT=%~f1"
set "OUT=%~f2"
set "BOOTCONV=%~dp0..\..\..\..\src\bootconv"
if /i "%~3"=="amd64" (
    set "COMPILER=%KIT%\bin\x86\amd64\cl.exe"
    set "PATH=%KIT%\bin\x86\amd64;%KIT%\bin\x86;%PATH%"
    set "INCLUDE=%KIT%\inc\api;%KIT%\inc\crt"
    set "LIB=%KIT%\lib\wnet\amd64;%KIT%\lib\crt\amd64"
    set "TARGET=/MACHINE:X64 /SUBSYSTEM:CONSOLE,5.02"
    set "FLAGS=/GS-"
) else (
    if not "%~3"=="" if /i not "%~3"=="x86" exit /b 1
    set "COMPILER=%KIT%\VC98\BIN\cl.exe"
    set "PATH=%KIT%\VC98\BIN;%KIT%\Common\MSDev98\Bin;%PATH%"
    set "INCLUDE=%KIT%\VC98\INCLUDE"
    set "LIB=%KIT%\VC98\LIB"
    set "TARGET=/MACHINE:IX86 /SUBSYSTEM:CONSOLE,5.00"
    set "FLAGS="
)
if not exist "%COMPILER%" (
    echo Compiler missing: "%COMPILER%"
    exit /b 1
)
if not exist "%OUT%\" md "%OUT%"
pushd "%OUT%" || exit /b 1
"%COMPILER%" /nologo /W4 /O1 /Gy /MT %FLAGS% /I"%BOOTCONV%" /FeRDCUREAD.EXE "%~dp0rdcuread.c" "%BOOTCONV%\rdcubcp.c" advapi32.lib user32.lib /link /OPT:REF %TARGET%
set "RC=%ERRORLEVEL%"
popd
exit /b %RC%
