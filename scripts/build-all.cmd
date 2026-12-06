@echo off
rem build-all.cmd - the one command for the whole build: every check and
rem each folder's build, stopping at the first failure (scripts\build.ps1
rem says what runs, in what order).
rem
rem Usage:  scripts\build-all.cmd [-SkipSelfTests] [-CoreDir <core-checkout>] [-BootInputs <boot-inputs>] [-ReleaseScope full|98-up|noboot]
rem
rem The exit code is build.ps1's: 0 when every step passed, else the failed
rem step's.

setlocal
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
exit /b %errorlevel%
