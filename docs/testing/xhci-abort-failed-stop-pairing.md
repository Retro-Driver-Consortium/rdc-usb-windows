# Windows pairing for a failed xHCI abort

[Design record 0139](../design/0139-xhci-abort-failed-stop-pairing.md)
covers the Windows side of rdc-usb-core record 0095. The build and host
suite used core checkout 5d804f41 (host contract 0.38) and the
rdc-usb-function-drivers checkout at 0d0e3351. Both were inputs only.
The build host used MSVC 6.0 from the local kits.

## Own VxD build

From the Windows checkout, with RDCU_MSVC6 set to the MSVC600 kit and
$win, $core and $class set to the three checkout roots:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "$win/scripts/build-msbv-own.ps1" -CoreDir $core -ClassDir $class -Out "$win/out/msbv-own-s1fix"
```

The ownership scan reported `ownership scan: no BIOS sector reads`.
The adapter compiled with /W3 /WX and zero compiler warnings.
The standalone builder linked and checked the 612769-byte
`x86\RDCUMSBV.VXD`.

## Host regression

With $msvc naming the MSVC600 kit and RDCU_WDK71 and RDCU_WATCOM set
to the local kits:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "$win/tests/run-host-tests.ps1" -Root $win -CoreDir $core -ClassDir $class -Msvc6 $msvc -Rebuild
```

The new `test_msbv_abort` exercises the real adapter. Each of class
pipe cancel and reset starts with a transfer submitted to the fake core.
Work-form cancel returns RDCU_E_IO and leaves the transfer pending.
The test checks the RDCUCL_E_FAILED result, no pipe reset, one cancelled
class completion, a held pipe, and an orphaned slot retaining its bounce
buffer. The late core callback leaves the class completion count at one
and the slot off the free list. The held pipe refuses further class
submissions. The fixture does not execute xHCI endpoint commands or run
a Windows guest.

The runner reported `OK: test_msbv_abort: 30 checks, 0 failures`.

The same host case built with the pre-change adapter reported
`30 checks, 8 failures`, covering the class answer, completion status
and orphan state for both operations.
