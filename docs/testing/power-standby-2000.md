# Windows 2000 SP4 standby in QEMU

Tasks 7.1-R and 24.6-R. The native controls used the Windows 2000 SP4 ACPI
fixture (`w2k-halaacpi-flat.qcow2`, SHA-256
`4b391aabfccdaf0956f3fb0816e9f035bf5f99a0862c2f174d6e640435144991`),
i440FX 7.2 with PIIX4 S3 enabled, and the VMware SVGA miniport. No RDC
test controller or driver was loaded.

The controls used QEMU 11.1.0 under TCG and a staged variant of
`tests/guests/power/run_power.py` (SHA-256
`fdb9a6e104a469232297c2a5c5e782315789a540e9aac2b5d2d869b9bb3b3ecb`).
The baseline used the `one` subcommand with `--guest 2000`,
`--acpi-2000`, `--vga vmware-svga`, `--standby fallback`, `--native-s3`
and `--sleep 10`. The exact invocation and fixture media are held only
in the staged run workspace. The three control switches described
below are additions in the staged source.

- `--native-s3` removed the test controller and let PSLEEP request S3
  without running the driver installation or retained-stick steps.
  The host requested a wake after ten seconds in S3, collected
  asynchronous QMP events and captured a CPU reset trace. The guest
  script was set to save PSLEEP's exit code and reset COM1 to 115200
  8N1 before sending its result and end markers. The pass condition
  required `E0 EXIT suspend-s3 0`, `E0 END native-s3` and the QMP
  suspend-to-running transition.
- `--no-resume-vga-init` supplied a zero byte in the SeaBIOS
  `etc/s3-resume-vga-init` fw_cfg entry, keeping the VMware display
  driver and the base's HAL selection.
- `--stock-hal` replaced and verified the overlay's `BOOT.INI`
  selection so it booted the installed ACPI multiprocessor HAL and
  kernel. It kept the VMware display driver.

## Results

- The baseline control (sf-g7-standby-2000-preflight-rf9) entered S3 and
  returned to QMP running on all ten boots. QMP then reported a guest
  reset on all ten, and eight CPU traces recorded a triple fault. The
  guest sent neither completion marker.
- The single control with --no-resume-vga-init
  (sf-g7-standby-2000-preflight-no-vga-init-rf9) skipped the SeaBIOS VGA
  option ROM during resume. QMP recorded the wake, then the guest reset
  with a triple fault and neither marker.
- The single control with --stock-hal
  (sf-g7-standby-2000-preflight-stock-hal-rf9) selected the installed ACPI
  multiprocessor HAL and kernel. QMP recorded the wake and returned to
  running. The guest sent neither marker before the 20-minute timeout.

The two RDC standby legs (kept state and lost-state fallback) were held
because the baseline native control failed. Release 1 leaves standby with
this package's drivers unread on Windows 2000 SP4. A reading on a real
machine follows after release 1.
