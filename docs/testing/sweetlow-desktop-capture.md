# SweetLow Windows 98 SE desktop capture

Single emulator reading for [design record 0184](../design/0184-capture-sweetlow-desktop.md).
Queue job `rigcore-sl1.rigcore.98se-sl` ran the capture from commit
`7615c6572` on Box 3 with QEMU TCG, standard VGA, and a private IDE
overlay of the standalone SweetLow Windows 98 SE base. The capture
sent no keyboard or mouse input and used no RDC package or driver.

The two fresh 640 x 480 frames showed the Windows desktop icons,
`nusb33e.exe` on the right, and the Start button and taskbar, with
no open windows. The first frame showed an arrow with an hourglass
and the second a normal arrow. At least 9073 ms separated the
captures. The 162 changed pixels were confined to the cursor (140)
and the clock (22). Both frames matched the masked desktop candidate
at every pixel outside the cursor and tray masks.

The queue ended in 55 seconds with exit 0 and the receipt reported
PASS. After the ACPI powerdown request, QMP recorded SHUTDOWN with
`guest: true` and reason `guest-shutdown`, and QEMU exited 0. The
read-only `win98-sweetlow-base.qcow2` kept its size of 219873280 bytes,
modification time, and SHA-256
`cbfc326844dcaad0b3e9cc2613220c0f5d3d43657b9bf7dba091eb6d3ba037d9`.
All six artifact SHA-256 values matched the receipt after transfer.

Guarded adoption published `desktop-98se-sl.png`, SHA-256
`996096902a3f44a41bc977826aaed0e5255fdbb68e517e45fa745f1c48e5cc50`.
Host replay classified both live frames and the `setup-desktop.png`
frames from win-matrix r1/98se-sl-damaged, win-matrix r2/98se-sl and
win-next3 r2/98se-sl as `desktop-98se-sl`. The matrix setup and Win+R
guards accepted all five frames. The replay intercepted input on the
host. The post-install keyboard-poller desktop needs its own reading.
