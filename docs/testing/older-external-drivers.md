# External USB drivers on the older systems

Design record 0083, parity rows 57 and 58 of record 0077. The purpose is to
separate import resolution, INF acceptance, device start, application open and
the device's function. No one of those stages stands for another.

## Inputs and reproduction

The named imports and image identities are in
[older-external-imports.csv](older-external-imports.csv) and record 0083 section 5.
The libusb binary comes from usb-wdm-free, not the pinned external collection.
The FTDI images come from that collection. All guest driver images are used
unchanged; none is copied into a tracked file.

The rig is `tests/guests/installer/old_external.py`. It takes `--system nt40`
or `--system w95osr2`, `--pkg`, `--base`, `--run`, `--qemu`, `--port`, and for
Windows 95 `--boot95`. `--stage-only` creates its input media without a guest.
The shared dispatcher alone runs its guest mode, on fresh overlays of the
installed NT 4.0 or Windows 95 OSR2 base. The controller is qemu-xhci at 00:05.0;
the function device is usb-serial, USB 0403:6001, on port 1. The serial sink is
`ftdi-output.bin`. Only a successful four-byte application write together with
`RDCU` in that USB sink can establish FTDI data delivery. The DOS/base images
are read only. Each system's job makes separate libusb and FTDI attempts.

NT imports the controller and selected external INF with HOSTCTL and starts
the host. Its log and tree, each install's output, the application output and
its exit status are saved on the floppy. libusb is opened by EXTOPEN through
its driver link. FTDI uses its supplied D2XX DLL, FT_Open and FT_Write.
Those readings exercise the hosted INF forms directly; they do not establish
end-to-end execution of the new installer prompts or uninstall in a guest.

Windows 95 preplaces the hosted controller registration, the INF and images
and lets its own hardware wizard bind the device. libusb uses the new class
registration, *WDMKIT and NTMPDriver. The application attempts its open through
the public WDMKIT gateway; an ordinary application DLL is not adapted. FTDI's
Windows 98 attempt selects ftserial.sys with ftsenum.sys and the original
VCOMM files and port INF. The hosted INF substitutes *WDMKIT for *ntkern and
omits only the unused vendor uninstaller's file lines. EXTOPEN attempts a
COM3 write; the separate USB serial sink distinguishes that from an unrelated
serial port. Failure to bind or reach the application is recorded at that
stage, not as proof that every driver of this kind is impossible.

Other staged image hashes for this reading:

| Image | SHA-256 |
|---|---|
| WDMHOST.SYS | ebf3af98619e0fda8240c4e3402f40745b58a69596c3b5e9533b4b067978d6e1 |
| WINWDM.386 | d40067fae52a3408db1605d26972a639ff356e75bc5fb7972ebd4c79537ed7d3 |
| HOSTCTL.EXE | a57000256a69cee6360ec794e3e5bcc0673622c5157fe3b80ff11f4f492e9bbb |
| rdcuxhci.sys | 73f0191af20d51806b17b4fe0a01b17c293e65fc8d1f67a29dd727f900665ae4 |
| rdcuusbd.sys | 923e10cff871c931da94a81c211d1f9dd98355552421fc2e48a7d01c8878f170 |
| FTD2XX.DLL | 381117c743766e3a696609bb29ca075772aa603cff196e16c3854c06ee1ab254 |
| EXTOPEN.EXE | 58ae9877c0cc6220d9172aaa8f6d81617f8afb8963915f37d22347b3fac929a3 |

## Host checks

The console builds with MSVC 6. The complete host-suite command is
`tests/run-host-tests.ps1` with its MSVC 6, WDK 7.1 and core roots supplied.
`test_ext` passes 58 checks, including a generated-INF roundtrip through the
NT parser, Function=1, the exact selected model, clearing every unrelated id,
target exclusions, changed hashes, class registration, short buffers and
unattended defaults. The existing NT and Windows 95 suites also pass.
`tests/guests/installer/test_old_external.py` passes eleven host cases for media,
selected-id isolation, unchanged images, command-result capture and the USB
serial sink. All four input-media variants fit their floppies and are read
back without a guest. The application probe builds and rejects absent or
unknown command modes with exit 2. Build its Windows 95 form without
EXT_NT_DIRECT; define EXT_NT_DIRECT only for the NT direct-write form. The
binary host case checks that CancelIo and GetOverlappedResult are absent from
the legacy form and present in the NT form. Supply RDCU_EXT_LEGACY_PROBE and
RDCU_EXT_NT_PROBE to run that case; without them it is explicitly skipped.
The observed Windows 95 instance, including its colons and period, is now a
host case of the installer's instance parser.

## Single emulator attempts

The NT 4.0 and Windows 95 OSR2 jobs were submitted through the shared queue and
released after deferral. Each image and each emulator observation below is one
reading, not evidence for another system or for other driver versions.

### libusb

- NT 4.0: the host loaded libusb0.sys, DriverEntry answered 0, the selected
  0403:6001 device's AddDevice and start answered 0, and the probe printed
  `LIBUSB OPEN \\.\libusb0-0001`; APPRC.TXT records 0. The host had no USBD.SYS
  file and answered the imports through its own USBD routines.
- Windows 95 OSR2: the loader log records libusb0.sys, the selected device's
  `START_DEVICE 00000000`, and the probe printed
  `LIBUSB GATEWAY OPEN libusb0-0001`. The original Windows 95 batch did not
  capture the application's numerical exit status; this is an observed open,
  not an inferred status value. The image uses the staged USBD.SYS.
- The first Windows 95 medium omitted preplacement of the root-hub INF. The
  observed open above still occurred. The corrected medium preplaces that INF
  explicitly. The additional libusb reading was cancelled while still queued
  once the completed first reading confirmed the successful open.
- NT 3.1, 3.5 and 3.51: imports checked only; runtime not read.

An open establishes the requested direct application path. No libusb transfer
or existing libusb DLL/application compatibility is claimed by this probe.

### FTDI

NT 4.0: the original FTDIBUS.INF was accepted. The host loaded ftdibus.sys;
DriverEntry, AddDevice and start each answered 0. The driver enumerated a
`FTDIBUS\VID_0403+PID_6001+` serial-port child, which has no function driver
because the serial upper driver was not installed in this direct-interface
attempt. The D2XX function attempt stopped before FT_Open at a loader dialog naming
SETUPAPI.dll!CM_Get_Device_ID_ExA. The batch timed out, the application output
was empty and no APPRC file was produced. The USB serial sink was empty. The
queue job ended with exit 2. No NT FTDI data-delivery success is claimed; the
missing user-mode entry point, with its import list, is record 0083 section 6.

Windows 95 OSR2, first maker attempt: the USB device was enumerated, but the
wizard had not bound ftserial.sys by the deadline. The application printed
`COM3 open error 2` and the USB sink was empty. No ftserial DriverEntry is in
that log. The queue job's exit 0 means this batch's outputs were collected;
it does not make that device function a pass. The numerical application exit
was not captured by the first Windows 95 batch.

The second Windows 95 OSR2 attempt prebound the original INF's hosted values
on the observed instances. ftserial.sys mapped successfully: 86 imports,
0 missing. DriverEntry and AddDevice returned 00000000. During start, after
URB function 0000000B, the host logged an unhandled access fault and
`KeBugCheckEx 0000001E C0000005 00000000 00000000 00000000`.
The fault is recorded in [the issue](../issues/older-external-ftdi.md).
The desktop stopped responding; the batch never reached its application.
The sink remained empty and the queue job ended 2. This establishes a runtime
host failure, not an import failure or a working VCOMM/COM path. No COM port
number was discovered; the first attempt's COM3 was only a probe assumption.
The prebound medium also contained an unselected libusb INF; the loader log
explicitly identifies ftserial.sys as the selected image. Future media omit
that unrelated INF. No new installer offer of this Windows 98 stack follows.

The second NT 4.0 attempt used the registered FTDI vendor interface
219d0508-57a8-4ff5-97a1-bd86587c6c7e, observed as WDMIF2. The own direct probe
printed `FTDI direct open WDMIF2` and
`FTDI direct write 1 error 0 bytes 4`; APPRC.TXT records 0. The separate USB
serial sink contains exactly the four bytes `RDCU`. The queue job ended 0.
This single emulator reading establishes a write through the unchanged maker's
bus driver without its D2XX DLL. It does not establish a COM port, vendor DLL
compatibility or receive traffic.

The direct probe for that reading was RDCUEXT.EXE, SHA-256
`f765cef88c6aed0b4a4c14a01d417ad4cb32d83685c688345339328fa282c129`.
Build both current forms with `tests/guests/installer/build_rdcuext.py`, supplying
`--msvc6` and `--out`. Its permitted-import contracts cover the legacy and NT
forms separately. The first readings used the earlier EXTOPEN filename in
the hash table above; the current own output name is RDCUEXT.EXE.

## Host route coverage

The external offer, installation and update cases below record the
earlier installer. Setup 0.1.2.0 removed those paths and the external
control-inventory checker. The hosted uninstall and function-driver
readings still describe their respective paths.

The MSVC 6 host suites test_ext_ntw, test_ext_w95w and test_ext_eng compile
the named route functions from rdcu_inst_ntw.c, rdcu_inst_w95w.c and
rdcu_inst_eng.c using stage_ext_routes.py. File, registry and helper calls use in-memory fixtures;
no system files, bindings or registry keys are changed. Audited image digests
are fixture inputs; this does not execute either external image.

The suites drive optional conflicts and invalid selections through planning,
then install through external_install, NT write_driver and Windows 95's helper
callback. They check record-before-write and staging failures without binding.
Uninstall reads the saved record and removes the unchanged external image;
a changed image stays. Windows 95 also leaves a foreign loader's binding and
leaves unrecorded external files alone.

The engine fixture exercises update withdrawal and retry, reads the installed
choices through fn_read, and checks that a blocked or unfit choice is retained
without staging. It clears a barred choice from the console and the window and
checks that a newly selected 98 SE package stages while the previously staged
package stays in DevicePath. It also exercises owned copy replacement, the
copy-failure staging gate, the legacy storage retention report and the plan for
removing an earlier storage row when its payload is absent. The wizard fixture
(test_wizchoices) checks the barred choice's checkbox and group clear and counts
the storage removal in the Summary. Host staging checks the recorded external
file digests against the emitted control inventory hash.

The per-driver journal cases in test_ext_eng used MSVC 6 and an in-memory
registry. Both missing-key statuses allowed an untouched NT CLASS row to
skip withdrawal and an owned legacy CLASS copy to be removed. Denied opens
and failed metadata queries were distinguished from absent or empty keys.
Keys with values reached pre-plan recovery, and keys with subkeys required
withdrawal checks. An unticked 98 SE storage row skipped withdrawal with no
legacy files and reported retention when legacy files were present. Guest
readings for first-run XP RTM and legacy storage uninstall on 98 SE or ME
are tracked by task 11.30-R.

The UAS cases in test_ext_eng passed the function-driver pin's rdcuas.inf
through check_package for 98-me, nt-x86 and nt-x64. The amd64 cases read
missing and empty catalogs, absent and undecorated declarations, and
a wrong decorated filename with rdcuas.cat present. The suite exercised
group_verdicts on current, owned older and foreign bytes with and without
force. It also read a queued WININIT replacement, a conditional UAS
update on the pre-install Summary, a skipped UAS transaction in the log
and summary text, and the reuse decision with either CLASS file missing. A recovery fixture rolled back both UAS CLASS files before
the first-wait refusals and checked the final outcome. The Realtek
retirement cases retried after a read error on either old file.

The earlier host runner took RDCU_EXT_FTDI_INF for serial/ftdi/w2k/ftdibus.inf
from the external repository and commit in record 0083, section 5. The suite
checked its recorded SHA-256, passed its bytes through external_plan and the
installer's INF parser, kept only 0403:6001 and installed through write_driver.
Without the variable it skipped this case and ran the other fixtures. A supplied
file that could not be read or had the wrong hash failed the suite.

## XP floppy selection without an install directory

For task 11.41, the host fixture gave the installer a version 2
copy-only rdcuflpn selection and matching CLASS INF, with no InstallDir.
The earlier engine refused the copy at transaction begin. With the
fix, the fixture observed the directory record, intent and backup in
that order. With the CLASS copy absent and the backup and intent
present, recovery restored the copy, cleared intent and accepted the
earlier selection on readback. The fixture also checked that a first
install records the directory before writing intent.

An unreadable install directory or selection, a malformed selection,
a different path, a mismatched hash in either the saved selection or
the existing copy, a staged selection, and a linked INF did not
establish ownership. A recorded directory elsewhere was refused, an
existing directory covering the copy was reused without a write, and
a 9x selection could not establish a missing directory.

The repair covers NT copy-only CLASS selections. When an older
Intent cannot be validated without InstallDir, recovery stops before
transaction begin. Staged or paired selections, including UAS,
still require a recorded directory. The XP guest repeat remains due
in task 11.41-R.
