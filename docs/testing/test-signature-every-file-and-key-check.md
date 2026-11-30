# The test signature over every file of `nt-x64\`, and the key check

The readings of design record 0049 (roadmap task 8.6): `scripts/sign-test.ps1` signing what the package's own INFs name, its stops, and the key check `scripts/check-keys.ps1`. Read on the build host, with no guest: neither script runs in a guest, and what a guest shows of the signed package is listed under "Not read". Each reading here is single.

## What was run

| | |
|---|---|
| Commit | `wt/next19` at `6d4090b2`, from `dev` at `d971fedf`, for the whole build; the readings on the build host with `sign-test.ps1` and `check-keys.ps1` as at `8d22b93e` (the quoted-comma split added since `6d4090b2`), every reading of the table made again there |
| Tools | Windows PowerShell 5.1; WDK 7.1's `bin\x86\makecat.exe` and `SignTool.exe` (`-Wdk`); `certutil` |
| Input package | `nt-x64\` and `rdcu-f6-x64.img` of the release flavour made by the whole build at `dceddaaa` (`out\pkg\release`): `rdcuxhci.sys` SHA-256 `e11e7b02794a71c8711eda382fc3fd0a29cafa5c609cb6eb754a6eb47bb7d66e` unsigned, `rdcuxhci.inf` `a67e5c6ffde855336c716be3abcd2d1c91752810263f0331e411d59bb5c52d0c`, `txtsetup.oem`, and the INF-only packages `rdcuflpn.inf`, `rdcucdc.inf`, `rdcurnds.inf` |
| Stand-in | the same `nt-x64\` with `cm\rdcucm.inf` (a copy of `src/wdm/cm/rdcucm-amd64.inf`), `cm\rdcucmf.inx` (of `rdcucmf-amd64.inf`), `cm\rdcucm.sys`, and `cm\tbnet\rdcunet.inf` (of `src/wdm/net/rdcunet-amd64.inf`), `rdcunet.sys`, `rdcunet6.sys`, each image a copy of `rdcuxhci.sys`: a layout for the script to read, not the one tasks 9.14 and 10.1 will choose |
| Test key | made by `sign-test.ps1 -Create` in a scratch folder outside the repository, its password random, made in the harness's process and handed to the script's `Read-Host` by a function of that name, written to no file; the key, its folder and the stand-ins deleted after the readings |

The catalogs' members were read from each catalog's bytes (the `File` attribute of each member, a UTF-16LE string), and each signature with `Get-AuthenticodeSignature` against the test key's thumbprint.

## Results

| Reading | Result |
|---|---|
| `-Create` | exit 0; the two password prompts answered |
| The key check on the folder holding the new `.pfx` and its `.cer` | exit 1: the `.pfx` "holds a key file's name, the start of a PKCS #12 file, a PKCS #12 key bag type"; the `.cer` passed ("1 of 2 file(s)") |
| The same `.pfx` copied as `renamed.bin`, and its Base64 written into a UTF-16 `dump.log` | exit 1: `renamed.bin` "the start of a PKCS #12 file, a PKCS #12 key bag type"; `dump.log` "a Base64 PKCS #12 file" |
| `sign-test.ps1` on the build's `nt-x64\` | exit 0; "names no catalog: none is made for it" for the three INF-only packages; `rdcuxhci.sys` and `rdcuxhci.cat` signed by the key; one catalog, its members `rdcuxhci.inf` and `rdcuxhci.sys`, as the script made it before; the floppy made again; the key check over the package passed; "1 image(s), 1 catalog(s)" |
| On the stand-in | exit 0; four images signed; four catalogs, each signed, with the members `rdcuxhci.inf, rdcuxhci.sys` (`rdcuxhci.cat`), `rdcucm.inf, rdcucm.sys` (`cm\rdcucm.cat`), `rdcucm.sys, rdcucmf.inx` (`cm\rdcucmf.cat`), `rdcunet.inf, rdcunet.sys, rdcunet6.sys` (`cm\tbnet\rdcunet.cat`); the key check over the package, 18 files, passed |
| The stand-in signed a second time | exit 0 |
| The stand-in with `1="Disk, one",rdcucm.sys,,`, a quoted comma and no path | exit 0, `cm\rdcucm.cat` signed |
| Stops, each on a fresh stand-in, with a `Read-Host` that fails if called | each exit 1 with its line and "nothing was signed", no image signed, no catalog made, the password not asked: `rdcunet6.sys` removed ("names rdcunet6.sys in [SourceDisksFiles], which is not in its folder"); `rdcucm.sys=1,sub` ("puts rdcucm.sys in the subfolder 'sub'"); `1=%DiskName%,rdcucm.sys,,amd64` ("gives the path 'amd64' in [SourceDisksNames]"), and the same with the description `"Disk, one"`, its comma inside the quotes; a stray `cm\old.cat` ("is named by no INF in its folder"); `rdcucmf.inx` naming `rdcucm.cat` ("both name the catalog rdcucm.cat"); `CatalogFile=..\rdcucm.cat` ("which is not a plain .cat file name") |
| The current user's `My` and `CA` stores after the runs | no certificate of the test key's thumbprint |

**The checks' self-tests** (`tests/test-checks.ps1`, the key check's section, 18 cases): all 18 passed, inside the whole build's first step ("All 319 cases passed"); on the build host alone first, the same 18 and the run's own folder check, 19 of 19.

**The key check over this repository** at the commit above: on the build host, 1,133 files read, nothing found, the detector's 10 cases passed; on the second machine after the whole build, with its `out\` and the `.log` files of `obj\`, 6,193 files read, nothing found.

**The whole build** at the commit above: on the second machine, `scripts\build.ps1 -CoreDir <rdc-usb-core at its dev>`, exit 0, "BUILD PASSED", its last step the key check; then the text check (1,133 files), the lists check (25 ticked tasks) and the key check alone, each exit 0. The whole build ran the arrival manifest check and rdc-usb-core's host tests. The separate Windows host suites and guest rigs were not run.

## Not read

- **In a guest:** the package signed by this script on Vista SP2 x64 (the `.pfx`-signed package is not read there since question 127) and on 10 x64; on 8.1 x64, whose image is not installed; whether Vista x64 asks before it installs an INF-only package of `nt-x64\` (question 182). These are emulator readings still to make, for the task's tick.
- **The connection manager's and the network's catalogs in a guest**, and whether Windows takes `rdcucmf.cat`, made over `rdcucmf.inx`, for the INF the installer installs from it under its own name: inferred from Windows checking a member by its hash, not read. They wait for tasks 9.14 and 10.1 to put those files in the package.
- **A password reaching a log** is not something the key check can see; it is held by the script's design (record 0012, section 5) and not read again here.
- **Real machines:** none.
