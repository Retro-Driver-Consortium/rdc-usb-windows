@echo off
rem KBDCHK.BAT - a console of its own (the job runs minimized), which the
rem key the host types reaches only while it is in front: CHOICE returns on it.
echo RD KBDWAIT >COM1
echo RD WANT key x >COM1
choice /c:x /n >NUL
if errorlevel 1 goto kbdok
echo RD CHECK kbd FAIL CHOICE returned no key >COM1
goto kbdend
:kbdok
echo RD CHECK kbd PASS a key typed to the guest reached the console >COM1
:kbdend
