# Windows XP SP3 x86 standby through QXL in QEMU

Design [0127](../design/0127-standby-storage-reading.md). The readings
used new overlays over the same XP SP3 x86 base, the i440FX pc machine
and the LOCAL guest queue. The USB keyboard, mouse and BOT stick were
on xHCI root ports 1, 2 and 3. The Win7-only PS/2 install change did
not affect these XP boots.

The package 0.1.1.0 control and the candidate each reported that the
system did not support hibernation under standard VGA. PSLEEP returned
FALSE with error 0 and QMP remained running. The archived G7 XP keep
and fallback readings also failed S3 with the same base path and
device layout. The G7 native XP preflight had PIIX4 S3 explicitly
enabled and used the inbox UHCI controller. It also failed to enter
S3 with standard VGA. The later G7 fix payload contains a successful
Windows 10 routing read.

The QXL fixture uses the XP x86 package identified in the
[power rig instructions](../../tests/guests/power/README.md).
`sk-base-xp2-standby-keep` used QEMU 11.1.0 under WHPX with two
virtual processors and the shipped package 0.1.1.0. The QXL update
returned 0, the qxl service was running, and `powercfg /a` listed S3
and hibernation. QMP saw S3 six seconds after the request and returned
to running after 30 seconds of sleep. COM1 stopped at the sleep request.
Two post-wake screen captures matched pixel for pixel at the XP desktop.
The queue cancelled that run after the stall. It supplied no PSLEEP
return or post-wake storage reading.

`sk-base-xp3-standby-keep` used the same base, package, QEMU and
accelerator with one virtual processor throughout. It entered S3 six
seconds after the request and remained asleep for 30 seconds. QMP
returned to running and PSLEEP reported exit 0 two seconds later.
The wake trace recorded an xHCI reset. The keyboard token, fresh
BOT write and read, and host readback passed. QEMU reported the USB
mouse active, and the screen pixel comparison measured zero changed
pixels before and after standby. The mouse is ungraded.

The BOT handle opened before standby failed its post-wake read with
error 2. The fixture therefore exited 1 on its old-handle check even
though its S3 and wake check passed. This is a single emulator reading
of the shipped package with this topology. The candidate
`sk-fix2-xp-standby-keep` was submitted with the same fixture after the
control result was recorded. Its old BOT handle was kept. See the
[standby storage grid](power-standby-storage-grid.md) for both package
identities and results.
