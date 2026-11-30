# Printer transport on Windows 95 OSR2 and NT 4.0

Design record 0077, row 56 and section 2.4; installer record 0082.
The printer front end and simulated USB printer are from
rdc-usb-function-drivers at ff11b3296a373f40a273272a12ade2299b640ff1.
Its `docs/testing/printer-older-systems.md` records the first NT 4.0
run with an earlier image and the Windows 95 OSR2 attempt whose seeded
instance did not match the enumerated printer.

The follow-up runs used the final staged printer image. These are single
emulator transport readings on each system with xHCI and a simulated
USB class 07/01/02 printer. The Windows 95 fixture used the printer's
observed serial instance. Each run exited 0 after the harness ended,
the direct probe succeeded, and the device model recorded GET_DEVICE_ID,
GET_PORT_STATUS, SOFT_RESET, bulk OUT and bulk IN.

| System | Run ID | Result |
|---|---|---|
| Windows 95 OSR2 under WINWDM.386 | `winold-prn-95-r2.winold.winold-prn-w95osr2-r2` | Seven checks passed after the corrected fixture allowed binding |
| NT 4.0 under WDMHOST.SYS | `winold-prn-r2.winold.winold-prn-nt40-r2` | Seven checks passed with the final image |

The saved queue results are the exit-0 DONE JSON records and the
matching run logs, named by the IDs above under guestq/done and
guestq/logs in the saved winold results. SHA-256 of each matching log:

- OSR2: 9a3a60c7f48cf44b5ebee8120993b2149170d00ef9c884feef30f1f8832aca43
- NT 4.0: 4f795a6e253c6fd6f3f8e74f985d109554dc77d7766924236a439cd2dcaf4954

Those saved results give the individual check results. The exact
Windows driver and host build IDs, staged image hash and QEMU
version were not retained with them.

The fixture and probe exercise the hosted transport. Spooler jobs,
port-monitor behavior in a spooler job, physical output, and the
release installer's install, update and uninstall remain unread.
