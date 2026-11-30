@echo off
rem Medium drive. Wait for the stick's volume before importing its filter.
set XN=
:look
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN goto plant
if "%XN%"=="xxxxxxxxxxxx" goto plant
choice /c:x /t:x,10 /n >NUL
set XN=%XN%x
goto look
:plant
rem Even with no volume, a previously planted filter may have persisted.
rem The classifier is the witness that the present device has the value.
start /w regedit /s %1\PLANT.REG
set XN=
