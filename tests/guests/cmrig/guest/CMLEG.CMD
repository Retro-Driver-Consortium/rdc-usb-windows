@echo off
rem CMLEG.CMD step tag - one step of a connection manager leg on Windows 2000 to 7 (tests/guests/cmrig/README.md).
rem   inst      rdcucm.inf on the controller, rdcucmf.inf on its switch ports
rem   tree TAG  the device tree and the controller, on COM1 between CM TREE-BEGIN and CM TREE-END lines naming TAG
rem   off       power off
rem Every line the host reads begins with "CM ". The medium is the folder this file is in.
set CMD=%~dp0
rem COM1 set as the E0 poller sets it: on the 10 x86 q35 base an echo to COM1 stood still without it
mode COM1: BAUD=115200 PARITY=N DATA=8 STOP=1 >NUL 2>&1
if not exist C:\CM\NUL md C:\CM
if "%1"=="inst" goto inst
if "%1"=="instasm" goto instasm
if "%1"=="tree" goto tree
if "%1"=="off" goto off
if "%1"=="instnvme" goto nvme
echo CM ERROR unknown step %1 >COM1
goto end
:inst
echo CM INST BEGIN >COM1
if not exist %CMD%CM\rdcutest.cer goto inst2
rem 64-bit legs: the package's test certificate trusted, the log's values under Services\RdcUsb
certutil -addstore -f Root %CMD%CM\rdcutest.cer >C:\CM\C1.TXT 2>&1
certutil -addstore -f TrustedPublisher %CMD%CM\rdcutest.cer >>C:\CM\C1.TXT 2>&1
echo CM INST cert errorlevel %errorlevel% >COM1
set /p VB=<%CMD%CM\VERB.TXT
reg add HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb /v RdcUsbCmLogDebugView /t REG_DWORD /d 1 /f >NUL
reg add HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb /v RdcUsbCmLogVerbosity /t REG_DWORD /d %VB% /f >NUL
echo CM INST logvalues errorlevel %errorlevel% >COM1
:inst2
%CMD%RDCUDEV.EXE havedisk %CMD%CM\rdcucm.inf PCI\VEN_8086^&DEV_15BF >C:\CM\I1.TXT 2>&1
set NE=%errorlevel%
type C:\CM\I1.TXT>COM1
if "%NE%"=="0" goto nhidone
if "%NE%"=="3" goto nhidone
rem Vista to 10: Have Disk's DIF_INSTALLDEVICE failed 0xE0000204 on the NHI in the shakes (L7 to L11);
rem the update by hardware id, as the ports take it, is tried then and its errorlevel is the one judged.
echo CM INST nhi-havedisk errorlevel %NE% >COM1
%CMD%RDCUDEV.EXE update %CMD%CM\rdcucm.inf PCI\VEN_8086^&DEV_15BF >C:\CM\I1.TXT 2>&1
set NE=%errorlevel%
type C:\CM\I1.TXT>COM1
:nhidone
echo CM INST nhi errorlevel %NE% >COM1
%CMD%RDCUDEV.EXE update %CMD%CM\rdcucmf.inf PCI\VEN_8086^&DEV_15C0 >C:\CM\I2.TXT 2>&1
echo CM INST ports errorlevel %errorlevel% >COM1
type C:\CM\I2.TXT>COM1
echo CM INST END >COM1
goto end
:instasm
rem instasm - the same install on the ASM4242 host (usb4-emu host-model=asm4242): rdcucm.inf on the
rem NHI (1B21:2425), rdcucmf.inf on its tunnel ports (1B21:2423). The markers are the inst ones.
echo CM INST BEGIN >COM1
%CMD%RDCUDEV.EXE havedisk %CMD%CM\rdcucm.inf PCI\VEN_1B21^&DEV_2425 >C:\CM\I1.TXT 2>&1
set NE=%errorlevel%
type C:\CM\I1.TXT>COM1
if "%NE%"=="0" goto asmnhidone
if "%NE%"=="3" goto asmnhidone
echo CM INST nhi-havedisk errorlevel %NE% >COM1
%CMD%RDCUDEV.EXE update %CMD%CM\rdcucm.inf PCI\VEN_1B21^&DEV_2425 >C:\CM\I1.TXT 2>&1
set NE=%errorlevel%
type C:\CM\I1.TXT>COM1
:asmnhidone
echo CM INST nhi errorlevel %NE% >COM1
%CMD%RDCUDEV.EXE update %CMD%CM\rdcucmf.inf PCI\VEN_1B21^&DEV_2423 >C:\CM\I2.TXT 2>&1
echo CM INST ports errorlevel %errorlevel% >COM1
type C:\CM\I2.TXT>COM1
echo CM INST END >COM1
goto end
:tree
echo CM TREE-BEGIN %2 >COM1
%CMD%RDCUDEV.EXE tree >C:\CM\T.TXT 2>&1
echo CM TREE %2 errorlevel %errorlevel% >COM1
type C:\CM\T.TXT>COM1
echo CM TREE-END %2 >COM1
echo CM SHOW-BEGIN %2 >COM1
%CMD%RDCUDEV.EXE show PCI\VEN_8086^&DEV_15BF >C:\CM\S.TXT 2>&1
type C:\CM\S.TXT>COM1
echo CM SHOW-END %2 >COM1
rem The NVMe's own location is required to bind its interrupt records to the tree.
echo CM NVME-SHOW-BEGIN %2 >COM1
%CMD%RDCUDEV.EXE show PCI\VEN_1B36^&DEV_0010 >C:\CM\NS.TXT 2>&1
echo CM NVME-SHOW %2 errorlevel %errorlevel% >COM1
type C:\CM\NS.TXT>COM1
echo CM NVME-SHOW-END %2 >COM1
goto end
:nvme
rem instnvme nvment|inbox: NVMENT on the tunnelled NVMe where the system has no driver of its own, then the
rem volume holding the enclosure disk's TESTDATA.BIN looked for (2 minutes), the file copied on it and compared.
echo CM NVME BEGIN %2 >COM1
if not "%2"=="nvment" goto nvwait
if not exist %CMD%NVMENT\nvment.inf echo CM NVME DRIVER missing >COM1
%CMD%RDCUDEV.EXE update %CMD%NVMENT\nvment.inf PCI\CC_010802 >C:\CM\N1.TXT 2>&1
echo CM NVME DRIVER errorlevel %errorlevel% >COM1
type C:\CM\N1.TXT>COM1
:nvwait
set NV=
set NN=
:nvloop
for %%d in (C D E F G H I J K L M N O P) do if exist %%d:\TESTDATA.BIN set NV=%%d
if not "%NV%"=="" goto nvgot
if "%NN%"=="xxxxxxxxxxxxxxxxxxxxxxxx" goto nvnone
ping -n 6 127.0.0.1 >NUL
set NN=%NN%x
goto nvloop
:nvnone
echo CM NVME NONE no volume with TESTDATA.BIN >COM1
goto nvend
:nvgot
echo CM NVME DRIVE %NV% >COM1
copy /y %NV%:\TESTDATA.BIN %NV%:\NVMWRITE.BIN >C:\CM\NC.TXT 2>&1
fc /b %NV%:\TESTDATA.BIN %NV%:\NVMWRITE.BIN >C:\CM\NF.TXT 2>&1
find /i "no differences" C:\CM\NF.TXT >NUL
if errorlevel 1 goto nvbad
echo CM NVME WRITE ok %NV% >COM1
goto nvend
:nvbad
echo CM NVME WRITE fail %NV% >COM1
type C:\CM\NC.TXT>COM1
:nvend
echo CM NVME END >COM1
goto end
:off
%CMD%RDCUDEV.EXE off
:end
