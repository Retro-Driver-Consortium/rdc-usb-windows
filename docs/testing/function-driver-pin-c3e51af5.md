# Function-driver pin c3e51af5

Roadmap task 8.8 and design record 0012, section 11.2. The Windows package
pin in `src/wdm/class.commit` moves from
`ff11b3296a373f40a273272a12ade2299b640ff1` to
`c3e51af5a7af0857bb6e6f9a92b285e980740677`. The former NT host's
`src/nt/class.commit` was retired with that host in `f1b7010e` (task 25.9).

The class build takes the UAS INFs from the pinned commit's `src/class/uas`
directory. An older development pin can still supply them from
`src/basic/uas`. The x86 storage import list follows the five additions in
the function-driver list for the NT disk-class rescan. All five names
already appear for every hosted system in `docs/gap-analysis/winwdm-names.csv`.

The x86 storage image now asks Disk or Scsidisk for a rescan when the
virtual SCSI port starts late on NT 3.51 or 4.0. The pin also brings the
function-driver URB adapter's bus-speed selection for streamless StoreJet
UAS on High Speed links, its negotiated command-size limit, and the
Windows 95 serial close fix during removal. The UAS INF and IOS bridge
INF moved with their sources.

The Windows 95 storage setup repair in the pin is in the function-driver
guest rig. The packaged Windows 95 runtime change includes the serial
driver's close handling. The updated `rdcuaud.inf`, `rdcumidi.inf` and
`rdcumidm.inf` for native Windows are outside the Windows package table.
The hosted packages use their own audio and MIDI INFs. The ordinary
installer declares `INST_CARRIES_UAS=0`, so the standalone UAS outputs
are built outside the base family folders.

## Host build inputs and class outputs

The host used the Windows tree based on `c0a9f541de82` and core pin
`d8c327fc8ff03b784dd09b33924b0e78a22187e4` for both bus drivers. It rebuilt
the BOOT ownership probe at the new class pin. Its `OWN.JSON` named both
pins and the 603569-byte `RDCUMSBV.VXD` had SHA-256
`8768246d708aa68ba0e29cb2d747d3e11549c21c4401c53ed1b385e31c549186`.

The class build made storage, UAS and serial images for x86 and amd64,
the IOS port drivers, and the hosted audio, MIDI, HID and printer
binaries. Compared with the previous pin's staged package, the x86
storage image grew from 133568 to 150464 bytes, the serial image from
70848 to 71456, the audio image from 124256 to 124864 and the MIDI image
from 48512 to 48832. The storage INFs and `rdcumsio.pdr` matched the
previous staged bytes.

## Whole-build and package reading

`scripts/build.ps1` ran on 64-bit Windows 11 Pro (10.0.26300) with
complete BOOT inputs and both package flavours. The build and its
779 self-test cases passed. The standalone `tests/test-checks.ps1` run
passed 780 cases, including the scratch-directory sentinel it owned
while the two runs overlapped. The standalone text and lists checks
passed. The build checked 300 arrival rows and the import lists of
152 release and 153 QEMU binaries. The rebuilt x86 storage image had
56 imports, all within its list.

The completed base downloads had the same file names as the earlier
build at the old pin (Windows `e9b0ad52`). The release tree had 165
files and the QEMU tree had 162. Every packaged INF compared byte
for byte. In both flavours, the updated storage image entered the
98-me and winwdm families and the NT BOOT providers. The rebuilt
Windows 95 and hosted NT audio/MIDI images, hosted serial, printer
and HID images, and family video image were also staged. The W9X
BOOT tree carried the rebuilt ownership probe. The download checks
verified `SHA256.TXT` and both zip inventories against their staged
files. This was a host reading. Guest exercise of the changed drivers
is owed.

The pin was later moved to a1509943. See the
[follow-up pin reading](function-driver-pin-a1509943.md).
