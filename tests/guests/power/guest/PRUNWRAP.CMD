@echo off
rem Run the image and open its data files from the UAS volume.
setlocal EnableExtensions
pushd "%~1\"
if errorlevel 1 (
    >C:\E0\PRUN.TMP echo 18
    move /y C:\E0\PRUN.TMP C:\E0\PRUN.EXIT >NUL
    exit /b 18
)
PRUN.EXE
set "PRUNRC=%ERRORLEVEL%"
>C:\E0\PRUN.TMP echo %PRUNRC%
move /y C:\E0\PRUN.TMP C:\E0\PRUN.EXIT >NUL
popd
exit /b %PRUNRC%
