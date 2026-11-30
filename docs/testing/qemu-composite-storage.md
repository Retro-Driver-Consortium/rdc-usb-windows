# Composite-storage QEMU fixture

Task 11.27, design record 0098. Host-side emulator readings on Windows 11 Pro (10.0.26300).
The [fixture instructions](../../tests/qemu/README.md) give the build
and test commands.

## Common build inputs

| Input | Revision or SHA-256 |
|---|---|
| Project | [usb4-emu](https://github.com/yeokm1/usb4-emu), repository commit `043bd51623e1f1a4e2d343f44d0edd7358accced` for the Windows MSYS2 UCRT64 toolchain instructions |
| QEMU source | QEMU 11.1.2, the project's separate `src/qemu` history, commit `7a1ff11a2c6bdc4f31e148b3c2d464b53c6550c4` |
| Historical fixture patch | `tests/qemu/src/patches/0001-usb-storage-kbd.patch` at repository commit `7cf0587a`, CRLF bytes, SHA-256 `76ecfd15e07254eb1fe9b1660396168ac07daee55fb6b2a23a15becee5bf323e` |
| Applied historical fixture patch | LF scratch copy, SHA-256 `8e045e0c1e946ec8cb633ce6140c799bc8d13e2d089dbf4fd651940c9d5ad55d` |
| Windows install-tree fallback | [`0002-windows-install-tree-copy.patch`](../../tests/qemu/src/patches/0002-windows-install-tree-copy.patch), CRLF SHA-256 `9d1c9e33aa70112cd70a5d4a598cca088f99ccb574e7bcc21085f3a2d3fb1f7c`, LF scratch copy SHA-256 `ce73f787e755d458fe8bbcc5faa32f5dc00176467c68c23539745072edd252ce`. Patched `scripts/symlink-install-tree.py` SHA-256 `0c8618acd2aab9d768d04ba3efe86bf25f063911952b7b641fa1dfbb9a8d77eb`. |
| Firmware | `pc-bios/bios-256k.bin` from the pinned QEMU source, supplied by `-L <qemu-source>/pc-bios`, SHA-256 `ae6f6aa973aaccc143f57aa960fb035fd9de4daee4ad0cd713322f8c259e7650` |

The clean x86_64-softmmu build used UCRT64 GCC 16.2.0 and Meson 1.12.1
with `--disable-download` and local dependencies. The historic source
can be reproduced by applying the fixture patch at `7cf0587a` and
the Windows fallback as LF scratch copies, using the commands in the
fixture instructions and the same local subprojects and wrap lock.
Both patches passed the apply check on a fresh export. All 11667 files
in the resulting source matched the recorded build source byte for byte.

## Build and patch hashes by reading

| Reading | Fixture patch SHA-256 | Executable SHA-256 |
|---|---|---|
| Original composite, StoreJet and xHCI attachment readings | Historical fixture patch above | `8814ca89813c647dc24316398e298a56c40d361f8d32b4309054b28da47e84ea` |
| Expanded composite OHCI qtest before display binding | LF `f5b457a5fdf603c15013c70bcbbb4e01d56703977b89f4471532416a521ad736` | `8814ca89813c647dc24316398e298a56c40d361f8d32b4309054b28da47e84ea` |
| First default and display-bound OHCI runs | CRLF `0adc0f0608f7e65a4a6138c8b1494d7d83678f2406884c8b34d484a4df12330f`, LF `327879fe8c8c6e004c86efacb5a6d4d407fa5603d2d42dfa1602e50f8e8f6b52` | `33bd72d774594b9091c5be546b14543cdac320ed1f08424b9659555d1ed743c7` |
| Tracked qtests and display-bound xHCI attachment smoke | CRLF `4a34e7cdf062562e78c3605423c83ef998a6fb68f50f0ea473e9f1c1a3d8b793`, LF `2e6e36779ff75f03a614a4d2012568ee260870b47672b825e88876fdb32c196c` | `0c165061b33f059a4eb40fd437634fbd270ca933213906b04792431c0d8a9588` |

The original attachment smoke used `qemu-img.exe` with SHA-256
`bf896cbf1494ff0dc422dbc88a1988b78e20456bd56a4621c5f49c10e6e24fc1`.
The display-bound attachment smoke used the rebuilt `qemu-img.exe`
with SHA-256 `5f63177f77103a7c4ae90474b74bb1558b2154334850ddb765caced83127b6c3`.

## Machine and device lines

The direct self-tests use `-machine pc,accel=qtest -nodefaults`
and a writable raw backing file. The common drive line is
`-drive if=none,id=stick,format=raw,file=<raw-disk>`.

| Reading | Controller and device |
|---|---|
| Composite qtest | `-device pci-ohci,id=host` and `-device usb-storage-kbd,bus=host.0,port=1,drive=stick,serial=E0STICK0001` |
| Composite qtest with `--display-bound` | The composite qtest line with `-device VGA,id=e0vga` before the fixture and `,display=e0vga` on the fixture |
| StoreJet OHCI | `-device pci-ohci,id=host` and `-device usb-uas-storejet,bus=host.0,drive=stick` |
| StoreJet xHCI | `-device qemu-xhci,id=host` and `-device usb-uas-storejet,bus=host.0,drive=stick` |

The separate attachment smoke uses `-machine pc,accel=tcg -nodefaults -S`
with `-device qemu-xhci,id=xh,p2=4,p3=0`. It creates a writable qcow2
block node named `e0stk` and passes these arguments to QMP `device_add`.

```json
{"driver":"usb-storage-kbd","id":"e0stick","bus":"xh.0","port":"3","drive":"e0stk","removable":true,"serial":"E0STICK0001","pcap":"<capture-file>"}
```

For the display-bound repetition, add `-device VGA,id=e0vga` to
the machine line and `"display":"e0vga"` to the QMP arguments.

The patch changes the shared `tests/rdc/storejet.py` harness to accept
optional device and disk names, a VGA device ID, and QMP command
arguments. StoreJet uses the existing defaults.

## Readings

Each test invocation below is a single host-side emulator reading.

- The composite OHCI qtest passed at Full Speed. It checked one serial
  and configuration, interfaces 08/06/50 and 03/01/01, and the HID
  report descriptor. Endpoint 83 returned the eight-byte A press
  and release reports in boot protocol. BOT WRITE(10) and READ(10)
  completed with zero residue. The 512-byte read matched both the
  payload and the backing file after shutdown.
- Both StoreJet self-tests passed on the rebuilt executable. The OHCI
  test read BOT and Full Speed UAS, including recovery after halt,
  reconfiguration and reset. The xHCI test passed its SuperSpeed stream
  ordering, independence, unlink and reset cases.
- The xHCI smoke passed for composite attachment and removal on port 3.
  QEMU reported 480 Mb/s and serial `E0STICK0001`. The capture file
  contained a pcap header.

A separate single Full Speed OHCI reading used the expanded qtest
before display binding against the original executable. It passed the
full device descriptor check, boot polling before SET_IDLE, A press and
release in both protocols, GET_REPORT in report protocol, acceptance of a
one-byte SET_REPORT LED output report, and BOT I/O with backing file
readback.

The first display-capable build was read over OHCI with scratch harness
variants for default and display-bound input. Both passed descriptor,
keyboard report and BOT sector readback checks. In the bound case,
unbound QMP input produced PS/2 set 2 make and break bytes while the USB
keyboard transfer stayed pending. Targeting the VGA console returned
the expected reports on endpoint 83. Each scratch variant also passed
when repeated on the same executable.

The tracked harness repeats both OHCI modes. Set `QEMU_SRC`, `qemu`,
`WORK` and `bios` as in the fixture instructions.

```sh
python -B "$QEMU_SRC/tests/rdc/storage_kbd.py" "$qemu" "$WORK/composite" -L "$bios"
python -B "$QEMU_SRC/tests/rdc/storage_kbd.py" "$qemu" "$WORK/composite-bound" -L "$bios" --display-bound
```

Both passed the expanded descriptor, boot and report protocol,
GET_REPORT, SET_REPORT, and backing-file readback checks on the rebuilt
executable. The `--display-bound` run also
passed the PS/2 make and break checks, the pending USB transfer check,
and the VGA-targeted USB report checks. The tracked StoreJet OHCI and
xHCI self-tests also passed on that executable. A separate display-bound
xHCI attachment smoke on the same executable passed on port 3. It read
480 Mb/s, the expected serial, a pcap header, and successful removal.

High Speed composite descriptors and transfers remain to be read.
The Windows 98 SE NUSB matrix leg still owes evidence for binding,
file comparison, host readback and keyboard input.
