# scripts/settings

The settings check's exemption list, `exemptions.allow` (maintainers: "Exemption list, each justified"). `scripts/check-settings.ps1` holds every value a driver reads to two requirements: its driver's installation file writes it, on every target that file installs on, and `docs/using/` documents it (`AGENTS.md`; `scripts/README.md`, "The settings check"). Each exemption gives the reason for one value of one driver and points to its documentation. The native NT QEMU startup outputs use `docs/testing/`. Each new exemption needs its own row.

## Format

ASCII with CRLF line endings, as every tracked file. One row per line; blank lines and lines starting with `#` are comments. Fields are separated by `|`, with any spaces around it; the last field, the reason, runs to the end of the line and may hold `|` itself.

```
self-written | FOLDER | VALUE | KEY     | SOURCE FILE | DOCS PAGE | reason
targets      | FOLDER | VALUE | TARGETS | DOCS PAGE   | reason
test-build   | FOLDER[:BUILD SUBFOLDER] | VALUE | DOCS PAGE | reason
host-answered | FOLDER | VALUE | SOURCE FILE | DOCS PAGE | reason
program-written | FOLDER | VALUE | PROGRAM SOURCE FILE | DOCS PAGE | reason
other-driver | FOLDER | VALUE | OTHER FOLDER | DOCS PAGE | reason
```

- `FOLDER`: the driver, the folder under `src/` that holds its installation file, with forward slashes, as `src/wdm`. A `self-written` or `program-written` row may name a folder that holds none (a driver the installer installs, as `src/vxd/pfw`); that folder is then a driver, and each value read in it needs a row.
- `VALUE`: the setting's name, `RdcUsb` and the rest, as the source spells it. It is matched without case, as the registry matches it.
- `DOCS PAGE`: the page under `docs/using/` (a `.md` or `.txt` file) that documents the value, as `docs/using/settings.md`. The native NT QEMU startup outputs may name a page under `docs/testing/` in their `self-written` rows. The page must exist and name the value whole.
- The reason: why the exemption holds, in a sentence a maintainer can check.

### self-written: a value the driver writes itself

A value the driver writes and reads back (a record of what it found at its last start, as xHCI98's `ReadyAtStart`, to be `RdcUsbReadyAtStart`) is not written by the installation. Such a row exempts the value from being written by an installation file, and from nothing else.

- `KEY`: the key the driver writes it under: `driver` (the driver key, `PLUGPLAY_REGKEY_DRIVER`), `hardware` (the hardware key, `PLUGPLAY_REGKEY_DEVICE`), `service` (the service's `Parameters` key) or `machine` (`HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb`). It records where the value lives for the reader of the list and of the docs page; the check cannot read which key a handle in the source is open on.
- `SOURCE FILE`: the C file under `FOLDER` where it is written. The check requires a call in that file that hands the value's name, as a literal or a macro defined as one, to a registry write function (`ZwSetValueKey`, `NtSetValueKey`, `RtlWriteRegistryValue`, `RegSetValueEx`, the VMM's `_RegSetValueEx`, `CM_Write_Registry_Value`, `NdisWriteConfiguration`), directly or through a function or macro of the driver's own that passes its parameter on to one. A counted string is followed as at a read: set once from a name, changed nowhere.

### targets: a value read on some targets only

A value read only on some of the targets its driver's INF installs on (Windows 9x, NT x86, NT amd64: `9x`, `x86`, `amd64`) need be written only on those. Such a row narrows the requirement to them.

- `TARGETS`: a comma-separated list of `9x`, `x86` and `amd64`, each once. At least one INF of the driver must install on one of them.
- `x86-nt5` or `amd64-nt5` in place of `x86` or `amd64` narrows that target further, to NT's 5.x versions (2000, XP, XP x64): the ways its INFs install on NT 6.0 and later need not write it, as for `RdcUsbCmBridgeReq`, which the connection manager reads on 2000, XP and XP x64 alone (roadmap question 334).

### test-build: a value the test build alone reads

A value read only by the test build (the `qemu` flavour, never published) is written by no installation file (maintainers: "Exempt the test values, INF writes the other"). Such a row exempts the value from being written by an installation file, and from nothing else.

- `VALUE` must be a test-build name: `RdcUsbQemu` and the rest, spelt so (`AGENTS.md`: `RdcUsbQemu...` for the test build's values). A row for any other name is malformed.
- The check requires that the release build cannot read the value: every read the check follows of it (`scripts/README.md`, "The settings check") passes through code compiled in the qemu flavour alone (inside `#if defined(XHCI_FLAVOUR_QEMU)`), at the read or at a call on the way to it; there is one such read at least; every spelling of the name is in such code, or is handed whole to a function of the driver's own every way on from which passes through such code; the folder's `sources` names `XHCI_FLAVOUR_QEMU` only in the qemu flavour's branch; and no C source or header defines it. A value that cannot be shown so is not exempted: it is written by its installation file, or the code is changed.

Append `:BUILD SUBFOLDER` to the driver folder when only one of its builds
uses the value, as in `src/wdm/net:ndis5`. All uses must be in that subfolder,
and the check reads its `sources` for the QEMU flavour.

The EHCI driver uses `RDCU_EHCI_FLAVOUR_QEMU` in place of
`XHCI_FLAVOUR_QEMU`, with the same checks of its reads, spellings,
source definitions and `src/wdm/ehci/sources` flavour branch.

### host-answered: a name the driver answers its core from the machine

A driver that embeds rdc-usb-core answers the names the core asks through `OsGetConfig`; most are settings read from the registry, but a name may be one the host answers from the machine itself, read from no key, as `rdcuehci.sys` answers the EHCI core's `RdcUsbAmdSmbusRev` with the revision of the SMBus function it reads from configuration space (design record 0015, section 3.5; roadmap question 265). The check reads every `RdcUsb` name a driver spells as a read, so such a row exempts the name from being written by an installation file, and from nothing else: it is still documented, where the page says that it is not a registry value.

- `SOURCE FILE`: the C file under `FOLDER` that answers the name. The check requires that no registry read it follows is handed the name anywhere in the folder, and that every spelling of the name in the folder is in that file. A name that reaches a registry read is a setting, written by its installation file.

### program-written: a value a user-mode program writes for the driver to answer

An ask the installer or the USB Tree writes for the driver to read and answer (as the connection manager's `RdcUsbCmStatusAsk`) is not written by the installation. Such a row exempts the value from being written by an installation file, and from nothing else (roadmap question 334).

- `PROGRAM SOURCE FILE`: a C file of a user-mode program (`programs.list`) that writes the value. The check requires that file to be a program's, and a call in it that hands the value's name to a registry write function (`RegSetValueEx` and the others), as for a self-written row.

### other-driver: another driver's setting, read here too

A driver may read a setting of another driver of the tree, as the connection manager reads the USB 3 controller driver's `RdcUsbInterruptMode` from the key for every controller. Such a row exempts the value from being written by this driver's installation file, and from nothing else (roadmap question 334).

- `OTHER FOLDER`: the other driver's folder under `src/`, written with forward slashes, not `FOLDER` itself. The check requires an installation file of that driver to write the value.

## What the check requires of the list

- A malformed row stops the check: a row misread would be an exemption nobody granted.
- A value is listed once per driver.
- A row whose value is read nowhere in its driver stops the check: a stale row is removed, not left to accumulate.
- A self-written row whose source file does not write the value, a test-build row whose value the release build can read, a host-answered row whose name reaches a registry read or is spelt outside its source file, a program-written row whose file is no program's or does not write the value, an other-driver row whose other driver's installation file does not write it, and any row whose docs page does not document it, stop the check.
- A value the list does not name gets no exemption.

## The programs

`programs.list` names, by path, the user-mode programs' source under `src/`: the installer (`src/installer`), the installed-system boot-from-USB converter (`src/bootconv`), the USB Tree (`src/tree`), the Windows 95 property-page provider (`src/wdm/pages`), the mark service (`src/wdm/mark`) and its pure half (`src/wdm/rdcu_mark_core.c`, `.h`). A program is not a driver: it has no installation file of its own, and it reads and writes the drivers' settings. So a name a program's source spells is held to this instead of its folder's installation file: a driver's installation file somewhere in the tree writes it, a driver writes it itself (a self-written row above), or the program itself writes it (a registry write function, as for a self-written row) and a driver in the tree reads it, or one program of the list writes it and another, of a different row, hands it to a registry read (the installer writes the mark service's values, which the service reads; roadmap question 706); and `docs/using/` documents it, as every name. The list holds paths and reasons, one a line (`src/<folder or file> | reason`), never a name: it lifts no requirement of any driver, and a program's name that no driver writes or reads, and that no second program reads where another writes it, fails as any other, unless `not-arrived.allow` lists it (below).

## The programs' two lists

`not-arrived.allow` lists the setting names of parts not yet arrived that the programs name (`name | part | reason`), and `data-names.allow` the sites in the programs' source whose registry value names are data, not settings (`file | function | kind | why it is not a setting`, one row for each site). Their format and what the check requires of them are in `scripts/README.md`, "The settings check". Both are comments and rows as above, ASCII with CRLF line endings; neither lets through anything in a driver folder, and a row that no longer matches the source stops the check.

The `class package` part covers names referenced by programs here but
written by a pinned function-driver package outside the source tree.
Diagnostic rows identify the package and design record.
