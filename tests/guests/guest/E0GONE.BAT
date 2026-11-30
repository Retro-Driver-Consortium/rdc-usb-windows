@echo off
rem E0GONE.BAT check - whether a drive with TESTDATA.BIN is still there.
set XS=
for %%d in (D E F G H I J K L M N) do if exist %%d:\TESTDATA.BIN set XS=%%d
if "%XS%"=="" echo E0 NOTE %1 no drive with TESTDATA.BIN>COM1
if not "%XS%"=="" echo E0 NOTE %1 drive %XS%: still there>COM1
