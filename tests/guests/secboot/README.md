# tests/guests/secboot

The Secure Boot refusal: roadmap task 11.11, "on 8 to 10 with Secure Boot on, a run with the USB drivers ... refused before any change" (`src/installer`, `inst_usb_sb_refused`: the run ends with exit code 1 and says "Cannot continue: Secure Boot is on ... Nothing was changed."). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). A run is built, not read, until a record in `docs/testing/` says what it showed.

The installed Windows images of this project are BIOS installs, which have no Secure Boot. This rig turns one into a UEFI system and starts it on firmware with Secure Boot on, so that Windows itself reads Secure Boot as on and the installer's own check meets it.

`run_secboot.py` imports `tests/guests/matrix/run_matrix.py`: the machine of the profile (`1064pc`: Windows 10 x64; the x64 firmware and the `BOOTX64.EFI` fallback name serve no x86 system), the set-up start, the boots, the poller and the record are matrix's. The profile's set-up line goes into the Run box (`elevated` `runbox`, as `run_e0.py`'s 10), not into the Start menu's search as on Vista and 7.

## The two starts

1. **BIOS, the base's own machine.** `guest/SBLEG.CMD` runs the system's `mbr2gpt /validate /allowFullOS`, then `/convert /allowFullOS`, then copies `bootmgfw.efi` to `\EFI\BOOT\BOOTX64.EFI` on the system partition: a fresh firmware variable store has no boot entry, and its fallback path is the removable-media one. The system partition is mounted as `S:` by `mountvol S: /S`, which works only on a system started by UEFI; when it fails, as on this BIOS start, the partition of the EFI system partition's GPT type on disk 0 is found by PowerShell's `Get-Partition` and given the letter by a `diskpart` script, which takes it away again after. Switched off.
2. **UEFI with Secure Boot.** The same disk overlay on a `q35` machine with SMM, on TCG (WHPX has no system management mode, and QEMU refuses `smm=on` with it; the BIOS start keeps the profile's accelerator), the secure OVMF code (`edk2-x86_64-secure-code.fd`, read-only, `secure=on` flash), and a copy of a variable store with Secure Boot on (`mkvars.py`). The disk and the medium are on a PIIX3 IDE controller (the base's own IDE driver), so that only the firmware, the chipset and the controller's place change: the disk's driver is still the base's own PIIX3 IDE one. The guest reads:
   - `bcdedit /enum {current}`: `winload.efi` (started by UEFI);
   - `UEFISecureBootEnabled` under `HKLM\SYSTEM\CurrentControlSet\Control\SecureBoot\State`: `0x1`;
   - `pnputil /enum-drivers` before and after, the installer of the system's architecture, `RDCUIN64.EXE` on x64, with `/yes /nopause /notray` (the run with the USB drivers; the 32-bit `RDCUINST.EXE` refuses on 64-bit Windows before any other check, also with exit 1), its exit code and words, `rdcuxhci.sys` absent from `drivers`, and `/list` again.

## The variable store

`mkvars.py` makes it from QEMU's empty `edk2-i386-vars.fd` with the virt-firmware Python package (the user fetches it; nothing of it is tracked): its Red Hat platform key and its default Microsoft KEK and db certificates, and Secure Boot on. Windows Boot Manager is signed by a certificate in that db. The run copies the file and never writes the original.

The package must have its 64-bit half (`make_pkg.py --signed`: `nt-x64\` and `RDCUIN64.EXE`); `check_x64_package` stops the run before any guest starts when it has not.

## The check

`evaluate` reads the guest's lines (`mbr2gpt` exit 0 twice, the fallback loader written, started by UEFI, Secure Boot on, the installer's `/list` exit 0, the installer's output without the 32-bit build's WOW64 refusal, install exit 1 (a `PASS` only with the words "Secure Boot is on" beside it: the WOW64 refusal also ends with exit 1), the words "Secure Boot is on" and "Nothing was changed", the driver store unchanged, the driver file absent, `E0 END`). `PASS` when every row passed, `FAIL` when any failed, else `INCOMPLETE`; in `result.json` and `summary.txt`. Not served: Windows 11 refused (no Windows 11 image), and the run with Secure Boot off as a control.

## Running it

```
python tests\guests\secboot\selftest.py
python tests\guests\secboot\mkvars.py --virt-firmware <folder> --template <QEMU>\share\edk2-i386-vars.fd --out <vars.fd>
python tests\guests\secboot\run_secboot.py --guest 1064pc --base <Windows 10 x64 image> --package <make_pkg.py --signed's folder> --e0cm <E0CM.EXE> --work <work folder> --port N --ovmf-code <QEMU>\share\edk2-x86_64-secure-code.fd --ovmf-vars <vars.fd>
```

## Files

| File | What it is |
|---|---|
| `run_secboot.py` | The reading: the two starts' machines, the check |
| `mkvars.py` | The variable store |
| `selftest.py` | Host self-test: the rows, the UEFI machine's arguments, the guest file's labels |
| `guest/SBLEG.CMD` | The two phases (put on the medium as `E0LEG.CMD`) |
