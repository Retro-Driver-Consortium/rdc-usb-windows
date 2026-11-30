# MSVC 6.0 and the NT 4.0 DDK: a minimal driver on Windows NT 3.1, 3.5, 3.51 and 4.0

The reading the maintainers asked for before WINUSB 1.4's code is built with MSVC 6.0 and the NT 4.0 DDK (maintainers: "MSVC 6.0 + NT 4.0 DDK"; `build-and-test.md`; `test-plan.md`, "The NT 3.1 to 4.0 compiler, read on NT 3.1 first"): does a kernel driver so built load and run on NT 3.1. All readings here are emulator readings, in QEMU; how many times each was read is stated with it. Nothing here was read on a real machine.

## Answer

**Yes, on conditions.** A driver built with MSVC 6.0 against the NT 4.0 DDK's headers and libraries loaded on NT 3.1 in QEMU, answered its IOCTL from a Win32 console program, and was unloaded by `net stop`, when:

1. **It is not linked with `-align:0x20`**, the alignment the NT 4.0 DDK's `makefile.def` gives a driver (`DRIVER_ALIGNMENT=0x20`, its line 1327). NT 3.1 refused both images linked so, with section and file alignment 0x20, whether marked 4.00 or 3.10: the service failed with Win32 error 193, `ERROR_BAD_EXE_FORMAT` ("is not a valid Windows NT application"). Images linked with `-align:0x200`, or with the linker's own alignment (section 0x1000, file 0x200), loaded. NT 3.5, NT 3.51 and NT 4.0 SP1 loaded all six, the 0x20 images included.
2. **The subsystem and OS version of a driver did not matter**: 4.00 and 3.10 loaded alike once the alignment was 0x200 or the linker's own. For the console program it did: NT 3.1 refused every program marked subsystem 4.00 ("is not a valid Windows NT application"), with file alignment 0x1000 or 0x200, and ran every one marked 3.10, with either. NT 3.5, 3.51 and 4.0 SP1 ran all four.
3. **It imports only what NT 3.1 exports.** The NT 4.0 DDK's `NTDDK.H` turns `IoCompleteRequest` into the fastcall `IofCompleteRequest` (its line 13516) and `IoCallDriver` into `IofCallDriver` (13488), neither of which NT 3.1's `NTOSKRNL.EXE` exports. The test driver undefines the macro and declares the stdcall `IoCompleteRequest`, which NT 3.1 exports and the DDK's `ntoskrnl.lib` still carries (`_IoCompleteRequest@8`). The same holds of `KeRaiseIrql`, `KeLowerIrql` and `KeAcquireSpinLock`, which the header turns into `Kf` names of `hal.dll` (9205, 9311, 9312) that NT 3.1 lacks (`docs/gap-analysis/calls.csv`); the test driver calls none of them.

## Toolchain

| Part | Version, as read | Identified by |
|---|---|---|
| Compiler | MSVC 6.0, "Microsoft (R) 32-bit C/C++ Optimizing Compiler Version 12.00.8804 for 80x86" | `MSVC600.zip`, `build-and-test.md` |
| Linker | "Microsoft (R) Incremental Linker Version 6.00.8447" | the same |
| Headers and libraries | NT 4.0 DDK 4.00.1381, `ddk\inc` and `ddk\lib\i386\free`, extracted with 7-Zip from `ddk/winnt40-ddk-4.00.1381.iso` (`build-and-test.md`); its installer was not run | `NTDDK.H` `b05518d5d2009dccebe4b5523cba342687c1e8f6d6cdd4f78fe4a42ed816b799`, `NTOSKRNL.LIB` `f70bd66cd5a2740349311b20a0e666947bd5994d7bb3b43dd29fd697d50b7125`, `HAL.LIB` `0e92f70f59d4a9df5cb269a1e606907e8e4b12b034bcbc76f66c30af80c25041`, `KERNEL32.LIB` `095f231e13cb3e6a6c4913d33ca8048506011034c89774b6ba0857466abba3cf`, `ADVAPI32.LIB` `2d7da3304b3f0b21fd5a3ddcec1aa91c7d64b270087793eb8e1dfd5be21e6ae5` |
| C headers the DDK leaves to the compiler, and `windows.h` | MSVC 6.0's `VC98\INCLUDE`, searched after the DDK's | |

The sources are in `tests/guests/nt/loadtest/` (test code, not a driver of this project), as read: `ldtest.c` `25b9249d19910f2b13058bdef1efeac1643cea8efb396aa3d3a48e93534750bc`, `ldtestu.c` `5d29ea9eacbb718e9b83d2a2b84b67c85afd0e2a047b24b34b7ad47301a6c96c`, `build.cmd` `d20ed95e1ae2215920246db86cd0ab0d9f3f4a8c3c5fc3b168396c1a8699a895`, `run.cmd` `deccb5a525f08991242d32bf90edb365e8fe4349c7646d36734730be5dc20443`. They were read before they were committed, so they are named by these values and not by a commit. Built twice from them; the two builds' images differ only in the PE time stamp and checksum.

### Command lines

`build.cmd MSVC600 DDK OUT` runs, with `PATH` set to `MSVC600\VC98\BIN` and `MSVC600\Common\MSDev98\Bin` and `INCLUDE` and `LIB` empty:

```
cl -nologo -c -W3 -WX -Gz -Zp8 -Gy -Oxs -Oy -GF -Zl -GX- -D_X86_=1 -Di386=1 -DSTD_CALL -DCONDITION_HANDLING=1 -DNT_UP=1 -DNT_INST=0 -DWIN32=100 -D_NT1X_=100 -DWINNT=1 -D_WIN32_WINNT=0x0400 -DDEVL=1 -DFPO=1 -DNDEBUG -I"DDK\inc" -I"MSVC600\VC98\INCLUDE" -Fo"OUT\ldtest.obj" ldtest.c

link -nologo -driver -base:0x10000 -entry:DriverEntry@8 -nodefaultlib -release -map ALIGN VERSIONS -out:"OUT\NAME.sys" "OUT\ldtest.obj" "DDK\lib\i386\free\ntoskrnl.lib" "DDK\lib\i386\free\hal.lib"

cl -nologo -c -W3 -WX -Gz -O1 -GF -Zl -GX- -Gs99999 -D_X86_=1 -DWIN32 -D_WIN32_WINNT=0x0400 -DNDEBUG -DWIN32_LEAN_AND_MEAN -I"MSVC600\VC98\INCLUDE" -Fo"OUT\ldtestu.obj" ldtestu.c

link -nologo -entry:mainCRTStartup -nodefaultlib -release -map OPTIONS -out:"OUT\NAME.exe" "OUT\ldtestu.obj" "DDK\lib\i386\free\kernel32.lib" "DDK\lib\i386\free\advapi32.lib"
```

`-Zl` and `-nodefaultlib`: no C run time is linked into either. The driver's `ALIGN` and `VERSIONS` and the program's `OPTIONS` per image are in the table below.

## The PE header fields

Read from the images' bytes. "Default" is what the linker writes when the option is not given.

| Image | Link options | Section / file alignment | OS / image / subsystem version | NT 3.1 | NT 3.5 | NT 3.51 | NT 4.0 SP1 |
|---|---|---|---|---|---|---|---|
| `LDTEST.SYS` | `-align:0x20 -subsystem:native,4.00 -osversion:4.00 -version:4.00` (as the DDK's `makefile.def` links a driver: lines 1300, 1327, 625) | 0x20 / 0x20 | 4.00 / 4.00 / 4.00 | refused, error 193 | loaded | loaded | loaded |
| `LDTEST31.SYS` | `-align:0x20 -subsystem:native,3.10 -osversion:3.10` | 0x20 / 0x20 | 3.10 / 0.00 / 3.10 | refused, error 193 | loaded | loaded | loaded |
| `LDTA4.SYS` | `-align:0x200 -subsystem:native,4.00 -osversion:4.00 -version:4.00` | 0x200 / 0x200 | 4.00 / 4.00 / 4.00 | loaded | loaded | loaded | loaded |
| `LDTA31.SYS` | `-align:0x200 -subsystem:native,3.10 -osversion:3.10` | 0x200 / 0x200 | 3.10 / 0.00 / 3.10 | loaded | loaded | loaded | loaded |
| `LDTP4.SYS` | `-subsystem:native,4.00 -osversion:4.00 -version:4.00` | 0x1000 / 0x200 (default) | 4.00 / 4.00 / 4.00 | loaded | loaded | loaded | loaded |
| `LDTP31.SYS` | `-subsystem:native,3.10 -osversion:3.10` | 0x1000 / 0x200 (default) | 3.10 / 0.00 / 3.10 | loaded | loaded | loaded | loaded |
| `LDTESTU.EXE` | `-subsystem:console,3.10 -osversion:3.10` | 0x1000 / 0x200 | 3.10 / 0.00 / 3.10 | runs | runs | runs | runs |
| `LDTESTU4.EXE` | `-subsystem:console` | 0x1000 / 0x1000 (default) | 4.00 / 0.00 / 4.00 (default) | "not a valid Windows NT application" | runs | runs | runs |
| `LDTU4A.EXE` | `-subsystem:console -opt:nowin98` | 0x1000 / 0x200 | 4.00 / 0.00 / 4.00 | "not a valid Windows NT application" | runs | runs | runs |
| `LDTU31W.EXE` | `-subsystem:console,3.10 -osversion:3.10 -filealign:0x1000` | 0x1000 / 0x1000 | 3.10 / 0.00 / 3.10 | runs | runs | runs | runs |

The linker's defaults, as read: with no `-subsystem` version it marks a driver and a console program 4.00 (OS and subsystem); for a console program marked 4.00 it aligns the file to 0x1000, and for one marked 3.10 to 0x200 (its `-opt:win98` applies only to 4.00). With `-driver` and no `-align`, section alignment 0x1000 and file alignment 0x200.

Which of the two fields `-align:0x20` sets, section or file alignment, NT 3.1 refuses was not separated: the linker sets both. NT 3.1's own drivers on its CD (`BEEP.SYS`, `FLOPPY.SYS`, `NULL.SYS`, read as files) carry section and file alignment 0x200, OS and subsystem version 1.00, linker 2.39; its `NTOSKRNL.EXE` section alignment 0x1000, file alignment 0x200.

So for the NT 3.1 to 4.0 driver: the DDK's `build` must not keep its default `DRIVER_ALIGNMENT` of 0x20 (`makefile.def` sets it only when it is not already defined, line 1326); the subsystem version may stay 4.00. A program meant to run on NT 3.1 must be marked 3.10 or lower. Neither was read with the DDK's `build` itself, only with the command lines above.

## The imports and how each stands on NT 3.1

Read with `scripts\check-imports.ps1 -Path <image> -Report`, and set against the export tables of each system's own `NTOSKRNL.EXE`, `HAL.DLL`, `KERNEL32.DLL` and `ADVAPI32.DLL`, expanded with 7-Zip from `I386\` of each install image, by `tests/guests/nt/checkexports.py` (which reads them with `scripts/gap/pe.py`). Kernel file versions as read: NT 3.1 3.10.5098.1, NT 3.5 3.50.800.1, NT 3.51 3.51.1025.1, NT 4.0 SP1 4.0.1381.1.

The driver, all six images alike:

| Import | NT 3.1 | NT 3.5 | NT 3.51 | NT 4.0 SP1 |
|---|---|---|---|---|
| `ntoskrnl.exe!DbgPrint` | yes | yes | yes | yes |
| `ntoskrnl.exe!IoCompleteRequest` | yes | yes | yes | yes |
| `ntoskrnl.exe!IoCreateDevice` | yes | yes | yes | yes |
| `ntoskrnl.exe!IoCreateSymbolicLink` | yes | yes | yes | yes |
| `ntoskrnl.exe!IoDeleteDevice` | yes | yes | yes | yes |
| `ntoskrnl.exe!IoDeleteSymbolicLink` | yes | yes | yes | yes |
| `ntoskrnl.exe!RtlInitUnicodeString` | yes | yes | yes | yes |

The console program imports `CloseServiceHandle`, `ControlService`, `CreateServiceA`, `DeleteService`, `OpenSCManagerA`, `OpenServiceA`, `QueryServiceStatus` and `StartServiceA` from `advapi32.dll`, and `CloseHandle`, `CreateFileA`, `DeviceIoControl`, `ExitProcess`, `FlushFileBuffers`, `GetCommandLineA`, `GetEnvironmentVariableA`, `GetLastError`, `GetStdHandle`, `SetFilePointer` and `WriteFile` from `kernel32.dll`; all nineteen are exported by all four systems.

Two scratch builds, read as files only and not loaded in any guest:

- The same driver without the `#undef`: it imports `ntoskrnl.exe!IofCompleteRequest` in place of `IoCompleteRequest`; NT 3.1 does not export it, NT 3.5 and later do.
- A driver with one `__try`/`__except`: MSVC 6.0 emits a call to `_except_handler3`, which the link resolves from the DDK's `ntoskrnl.lib` itself, not as an import; the image then imports `ntoskrnl.exe!RtlUnwind`, which all four systems export. So structured exception handling did not add an import NT 3.1 lacks; whether it runs there was not read.

## Per system

Every reading below is an emulator reading in QEMU 11.1.0 (`qemu-system-i386 --version`), installed as `build-and-test.md` says. Common to all: `-machine pc` (i440FX), one processor, `-vga std`, `-net none`, `-rtc base=localtime`, a 500 MB raw disk on IDE 0, the floppy drive, `-action reboot=shutdown -no-shutdown`. The per-system values are in `tests/guests/nt/ntvm.py`, `SYSTEMS`. The test steps in the guest are `tests/guests/nt/loadtest/run.cmd`: copy the driver to `System32\drivers`, create the service with `ldtestu install` (`CreateService`: kernel driver, demand start, `ImagePath` `\SystemRoot\System32\drivers\NAME.SYS`; NT 3.1 has no `sc`, and no `regini` was needed), `net start`, `ldtestu query`, `ldtestu ioctl`, `net stop`, `ldtestu query`, `ldtestu ioctl` again, `ldtestu remove`. The results were read from `A:\RESULT.TXT` and `A:\NET.TXT` on the floppy image after the run, and from screendumps.

### Windows NT 3.1

- **Media:** `winnt3x-4/winnt31-wks-3.10.511.1-floppies`, the 22-floppy set (`docs/references/README.md`, "Install media"). The guest reports "Windows NT Version 3.10".
- **Machine:** `-cpu pentium -m 64`.
- **Installed:** yes, from the floppies. Text-mode Setup driven by `textsetup.py` (Custom Setup, the detected hardware, the whole disk as one partition); GUI-mode Setup driven by hand through screendumps and keys, floppies 9 to 22 fed by `guifloppies.py`; the optional tasks (components, network, printers, applications) cleared; a blank Administrator password; no local account. Setup asked for no product key. The partition was chosen as FAT but was converted to NTFS at the first start: the text-mode answer sends the keys without reading which line is highlighted, and the choice made was NTFS. Two earlier text-mode attempts ended with the QEMU process gone and no message; after QEMU was started detached from the shell that started it, Setup ran through.
- **Read twice:** once by hand on the installed disk, once by `runtest.py` on a fresh copy of the installed disk.
- **Loaded:** `LDTA4`, `LDTA31`, `LDTP4`, `LDTP31` each loaded both times: `net start` reported "The NAME service was started successfully", the service state was 4 (running) with exit code 0. `LDTEST` and `LDTEST31` were refused both times: "System error 193 has occurred. *** is not a valid Windows NT application.", state 1 (stopped), exit code `0xC1`. The first reading also refused an earlier link of `LDTEST` with image version 0.00.
- **IOCTL:** every loaded image: `\\.\LdTest` opened, `DeviceIoControl` returned 4 bytes, value `0x4C445431`, the value the driver returns. Read with `LDTESTU.EXE` each time, and once each with `LDTU31W.EXE` (`LDTP31` in the first reading, `LDTA4` in the second).
- **Unloaded:** every loaded image: `net stop` reported "The NAME service was stopped successfully", state 1 afterwards, and opening `\\.\LdTest` then failed with error 2: the symbolic link the driver's unload routine deletes was gone. The service was then deleted.
- **`net` without networking:** `net start` and `net stop` worked with Setup's network option cleared.
- **Console program:** `LDTESTU4.EXE` and `LDTU4A.EXE` (subsystem 4.00) did not start, both times: "A:\NAME.EXE is not a valid Windows NT application."; `LDTESTU.EXE` and `LDTU31W.EXE` (3.10) ran.

### Windows NT 3.5

- **Media:** `winnt3x-4/winnt35-wks-3.50.807.iso` and its three setup floppies (`docs/references/README.md`). The guest reports "Windows NT Version 3.50".
- **Machine:** `-cpu pentium -m 64`, the CD on an NCR 53C810 SCSI adapter (QEMU's `lsi53c810` with a `scsi-cd`; `ntvm.py --cdbus lsi53c810`), not on IDE. NT 3.5 drives that adapter with its own `NCRC810.SYS`, on its third setup floppy.
- **Text-mode Setup:** from the floppies with the CD, after one change: the floppies held were written by the MS-DOS part of Setup, and their Disk 2 carries a `WINNT.SIF` with `MsDosInitiated = 1`, with which text-mode Setup stops ("Setup is unable to locate the hard drive partition prepared by the MS-DOS portion of Setup"). A copy with `MsDosInitiated = 0` (`floppy.py nosif`) let it run through.
- **With the CD on IDE, GUI-mode Setup did not finish.** It asked for a Product ID and accepted it left empty; none was entered. Then its copying from the CD stopped and did not resume, the CD's read count in QEMU no longer rising: with the CD on IDE 2 (stopped at 10%), with `-icount shift=auto,sleep=on` added (1%), with the CD on IDE 1 (at the start). With no CD drive and the files on a FAT disk made from the CD's `I386` folder (QEMU's `vvfat`), Setup asked for the CD in drive E: (the letter of the CD drive it was installed with); with a second disk placed so that the files took E:, Setup stopped with "Error processing source drive". Each of these four was read once. Whether the stall is in QEMU's IDE emulation or in NT 3.5's `ATAPI.SYS` was not read.
- **Installed:** yes, the fifth way, read once: the CD on the NCR 53C810 adapter from the start, on a fresh disk. Text-mode Setup reported "Found: NCR PCI (53c810)" and copied its files from the CD; GUI-mode Setup copied its files from the CD and ran through. Answers given by hand: a name; the Product ID left empty, as before; a computer name; the locale as offered; the four optional tasks cleared; a blank Administrator password; no local account; the paging file, the time and the display as offered; no Emergency Repair Disk. The copying itself was not watched: screendumps 20 seconds apart, one taken as the optional tasks were cleared and the next at the Administrator dialog, showed no copy gauge.
- **Read once (single), by `runtest.py`,** with the CD drive attached as it was installed: all six driver images loaded (`net start` succeeded, state 4), answered the IOCTL with `0x4C445431` (4 bytes), and unloaded (`net stop` succeeded, state 1, the device no longer opened); `LDTEST` and `LDTEST31`, the 0x20 images NT 3.1 refused, included. All four console programs ran, those marked 4.00 included (`LDTESTU4`, `LDTU4A` and `LDTU31W` each with `LDTA4`).

### Windows NT 3.51

- **Media:** `winnt3x-4/winnt351-wks-3.51.1057.1-en.iso` and its three setup floppies (`docs/references/README.md`). The guest reports "Windows NT Version 3.51".
- **Machine:** `-cpu pentium,-apic -m 64 -icount shift=auto,sleep=on`, the CD on IDE 2. WINUSB 1.4's README gives the `-icount` option. Without `-apic` text-mode Setup stopped, after the second floppy, with `STOP: 0x00000050 (0xFFBC3014,0x00000000,0x00000000,0x00000000) PAGE_FAULT_IN_NONPAGED_AREA`, read four times: `pentium` with `-icount` at 64 MB and at 32 MB, `pentium3` with `-icount`, and `pentium` without it. The NT 3.51 boot floppy carries `HALAPIC.DLL`, which the NT 3.1 and 3.5 floppies do not; that the STOP comes from it was not read.
- **Installed:** yes, text mode by `textsetup.py`, GUI mode by hand as for NT 3.1. Setup asked for no product key.
- **Read once (single), by `runtest.py`:** all six driver images loaded (`net start` succeeded, state 4), answered the IOCTL with `0x4C445431` (4 bytes), and unloaded (`net stop` succeeded, state 1, the device no longer opened); all four console programs ran, those marked 4.00 included.

### Windows NT 4.0

- **Media:** `winnt3x-4/winnt40-wks-4.00.1381-sp1-en.iso` (`docs/media-and-kits.md`), booted from: its CD is bootable, and no floppy was used. Its `I386\SETUPP.INI` carries `Pid = "50036270"`. The guest reports "Windows NT Version 4.0".
- **Machine:** `-cpu pentium -m 64`, the CD on IDE 2. Nothing more was needed: neither the `-apic` nor the `-icount` that NT 3.51 took. Setup installed the uniprocessor kernel, with `halapic.dll` as `hal.dll` (its `repair\setup.log`), on a FAT partition.
- **Installed:** yes, once. Text mode by `textsetup.py --boot d`: the licence agreement paged to its end and accepted with F8, the hardware as detected, the whole disk as one partition, `\WINNT`. GUI mode by hand: Compact, a name, a computer name, a blank Administrator password, no Emergency Repair Disk, the most common components, no network, the time zone and the display as offered. **Setup asked for no product key or CD key**, and none was entered.
- **Read twice, by `runtest.py --shell explorer`,** each time on a fresh copy of the installed disk: all six driver images loaded both times (`net start` succeeded, state 4), answered the IOCTL with `0x4C445431` (4 bytes), and unloaded (`net stop` succeeded, state 1, the device no longer opened). All four console programs ran: in the first reading `LDTESTU4`, `LDTU4A` and `LDTU31W` each with `LDTA4`, and `LDTESTU4` with `LDTEST`; in the second `LDTESTU4` and `LDTU4A` with `LDTP4`, `LDTU31W` with `LDTP31`, and `LDTU4A` with `LDTEST31`.

## Not read

- **`DbgPrint`.** The driver calls it on entry and in unload; no kernel debugger was attached and the serial port was not captured, so its output was not seen.
- **The DDK's `build`.** Only the command lines above were read, not `build` with a `sources` file.
- **Whether section or file alignment** is what NT 3.1 refuses in the 0x20 images.
- **NT 3.5 with its CD on IDE** past GUI-mode Setup's file copying (above).
- **Real machines:** none.
- **Multiprocessor kernels:** every guest had one processor and the uniprocessor kernel.
- **Repeats:** NT 3.1 and NT 4.0 were read twice, NT 3.5 and NT 3.51 once; nothing else was repeated.
